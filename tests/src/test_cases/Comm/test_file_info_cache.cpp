/*
 * test_file_info_cache.cpp
 *
 * The cache of file information and thumbnails (src/Comm/FileInfoCache.h, src/Comm/ThumbnailWriter.h): a file system
 * that won't do what the cache asks of it skips a thumbnail, at worst, and never ends the screen; a thumbnail the
 * printer didn't answer for in time is asked for again, one it can't send isn't.
 */

#include "Comm/Connection.h"
#include "Comm/FileInfoCache.h"
#include "Comm/Gcode.h"
#include "Comm/ThumbnailWriter.h"
#include "ObjectModel/PrinterStatus.h"
#include "test_utils/TestSuite.h"
#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fmt/format.h>
#include <fstream>
#include <gtest/gtest.h>
#include <nlohmann/json.hpp>
#include <string>
#include <thread>

namespace fs = std::filesystem;
using Comm::FileInfoCache;

namespace
{
	/** The file whose thumbnail the tests ask for */
	constexpr const char* file = "0:/gcodes/benchy.gcode";

	/** Where its thumbnail is in the file */
	constexpr uint32_t offset = 1000;

	/** Its thumbnail's data, as the printer sends it: the start of a PNG (the writer doesn't decode a PNG) */
	constexpr std::string_view thumbnailData = "iVBORw0KGgo=";

	/** A PNG thumbnail as the printer describes it */
	Comm::ThumbnailInfo pngThumbnail()
	{
		return {.format = "png", .width = 32, .height = 32, .offset = offset, .size = thumbnailData.size()};
	}

	/** The printer's answer to M36 about `file`: it has one thumbnail */
	std::string fileInfo()
	{
		const Comm::ThumbnailInfo thumbnail = pngThumbnail();
		return nlohmann::json{{"err", 0},
							  {"fileName", file},
							  {"size", 100000},
							  {"lastModified", "2026-01-01T00:00:00"},
							  {"thumbnails",
							   {{{"format", thumbnail.format},
								 {"width", thumbnail.width},
								 {"height", thumbnail.height},
								 {"offset", thumbnail.offset},
								 {"size", thumbnail.size}}}}}
			.dump();
	}

	/** The printer's answer to M36.1 for the whole thumbnail */
	std::string thumbnailPiece()
	{
		return nlohmann::json{{"err", 0}, {"fileName", file}, {"offset", offset}, {"data", thumbnailData}, {"next", 0}}
			.dump();
	}

	/** The M36.1 the screen sends for the thumbnail */
	std::string thumbnailRequest()
	{
		return fmt::format("M36.1 P{:s} S{:d}", Comm::quoted(file), offset);
	}

	/** How many times `printer` has been asked for the thumbnail */
	size_t thumbnailRequests(const ScriptedPrinter& printer)
	{
		return std::ranges::count_if(printer.sent(),
									 [](const std::string& line) { return line.starts_with(thumbnailRequest()); });
	}
} // namespace

class TestFileInfoCache : public TestSuite
{
};

TEST_F(TestFileInfoCache, AThumbnailWhoseFolderCantBeMadeIsntWritten)
{
	// A file where the thumbnail's folder would be
	const fs::path blocker = cacheFolder() / "blocker";
	fs::create_directories(cacheFolder());
	std::ofstream(blocker) << "not a folder";

	Comm::ThumbnailWriter writer;
	EXPECT_FALSE(writer.open(pngThumbnail(), blocker / "thumbnails" / "benchy.png"));
}

TEST_F(TestFileInfoCache, AThumbnailCopiedWhosePartFileCantBeRemovedIsKept)
{
	// Known by its id, the printer's thumbnails are kept in a folder of their own, not the temporary one
	ScriptedPrinter& printer = connectScriptedPrinter();
	OM::SetPrinterUniqueId("TEST-PRINTER");
	FileInfoCache::get().requestThumbnail(file, FileInfoCache::ThumbnailSize::large);
	ASSERT_TRUE(printer.answer(fmt::format("M36 {:s}", Comm::quoted(file)), fileInfo()));

	// The thumbnail is written, as it arrives, into a folder it then can't be moved out of, only copied out of
	const fs::path folder = cacheFolder() / "thumbnails" / "0\\%3A" / "gcodes";
	ASSERT_TRUE(fs::is_directory(folder));
	fs::permissions(folder, fs::perms::owner_write, fs::perm_options::remove);
	EXPECT_TRUE(printer.answer(thumbnailRequest(), thumbnailPiece()));
	fs::permissions(folder, fs::perms::owner_write, fs::perm_options::add);

	EXPECT_TRUE(FileInfoCache::get().thumbnail(file, FileInfoCache::ThumbnailSize::large));
	OM::SetPrinterUniqueId("");
}

TEST_F(TestFileInfoCache, AThumbnailNotAnsweredInTimeIsAskedForAgain)
{
	ScriptedPrinter& printer = connectScriptedPrinter();
	printer.setReplyTimeout(std::chrono::milliseconds(20));
	FileInfoCache::get().requestThumbnail(file, FileInfoCache::ThumbnailSize::large);
	ASSERT_TRUE(printer.answer(fmt::format("M36 {:s}", Comm::quoted(file)), fileInfo()));
	ASSERT_EQ(thumbnailRequests(printer), 1u);

	// The printer is busy (printing, say), and doesn't answer in time
	std::this_thread::sleep_for(std::chrono::milliseconds(40));
	Comm::Connection::get().process();
	EXPECT_TRUE(printer.answer(thumbnailRequest(), thumbnailPiece()));
	EXPECT_FALSE(FileInfoCache::get().thumbnail(file, FileInfoCache::ThumbnailSize::large)) << "too late";

	// Wanted again, it is asked for again, and kept this time
	FileInfoCache::get().requestThumbnail(file, FileInfoCache::ThumbnailSize::large);
	Comm::Connection::get().process();
	ASSERT_EQ(thumbnailRequests(printer), 2u);
	EXPECT_TRUE(printer.answer(thumbnailRequest(), thumbnailPiece()));
	EXPECT_TRUE(FileInfoCache::get().thumbnail(file, FileInfoCache::ThumbnailSize::large));
}

TEST_F(TestFileInfoCache, AThumbnailThePrinterCantSendIsntAskedForAgain)
{
	ScriptedPrinter& printer = connectScriptedPrinter();
	FileInfoCache::get().requestThumbnail(file, FileInfoCache::ThumbnailSize::large);
	ASSERT_TRUE(printer.answer(fmt::format("M36 {:s}", Comm::quoted(file)), fileInfo()));
	ASSERT_TRUE(printer.answer(thumbnailRequest(), R"({"err":1})"));

	// It would fail again: the file has changed since its information was read, say
	FileInfoCache::get().requestThumbnail(file, FileInfoCache::ThumbnailSize::large);
	Comm::Connection::get().process();
	EXPECT_EQ(thumbnailRequests(printer), 1u);
}

TEST_F(TestFileInfoCache, AKeptFileThatCantBeLookedAtIsLeftOutAndTheRestRead)
{
	// What is kept about the printer, and a file that can't be looked at (a link to itself: ELOOP), as a file on a
	// failing SD card can't (EIO)
	const fs::path folder = cacheFolder() / "kept" / "TEST-PRINTER";
	fs::create_directories(folder);
	std::ofstream(folder / "benchy.json") << fileInfo();
	fs::create_symlink("loop.json", folder / "loop.json");

	OM::SetPrinterUniqueId("TEST-PRINTER");
	std::optional<Comm::FileInfo> info;
	EXPECT_NO_THROW(info = FileInfoCache::get().find(file));
	EXPECT_TRUE(info);
	OM::SetPrinterUniqueId("");
}
