/*
 * test_upgrade_helper.cpp
 *
 * Checking an update archive before installing it (src/utils/UpgradeHelper.h), as the screen's update service does,
 * an install from a USB drive that fails, and listing a folder on a USB drive (OM::FileSystem::ListLocalFolder).
 */

#include "ObjectModel/Files.h"
#include "test_utils/Permissions.h"
#include "test_utils/TestSuite.h"
#include "utils/UpgradeHelper.h"
#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <fstream>
#include <future>
#include <gtest/gtest.h>
#include <string>
#include <string_view>
#include <utility>
#include <zlib.h>

using UpgradeHelper::UpdateCheck;
using Verdict = UpgradeHelper::UpdateCheck::Verdict;

class TestUpgradeHelper : public TestSuite
{
  protected:
	/** An update archive as scripts/create_upgrade.py makes one, for system `buildroot` (none if empty) */
	std::filesystem::path update(const std::string& buildroot)
	{
		std::vector<std::pair<std::string, std::string>> files = {
			{"pre-update", "#!/bin/sh\n"},
			{"post-update", "#!/bin/sh\nsync\n"},
			{"etc/assets/ui/components/" + std::string(120, 'x') + ".xml", "<component/>"},
			{"usr/bin/DuetScreen", std::string(3000, 'b')},
		};
		if (!buildroot.empty())
		{
			files.emplace_back("buildroot_version", buildroot + "\n");
		}
		const std::filesystem::path path = folder() / "DuetScreen.tar.gz";
		writeArchive(path, files);
		return path;
	}

	/** Write a tar header alone, saying what follows it is `size`: the 12 bytes of the field, as they are */
	static void writeHeader(gzFile archive, std::string_view name, char type, std::string_view size)
	{
		std::array<char, 512> header{};
		std::ranges::copy(name, header.begin());
		std::ranges::copy(size, header.begin() + 124);
		header[156] = type;
		std::fill_n(header.begin() + 148, 8, ' ');
		unsigned sum = 0;
		for (char c : header)
		{
			sum += static_cast<unsigned char>(c);
		}
		std::snprintf(header.data() + 148, 8, "%06o", sum);
		gzwrite(archive, header.data(), header.size());
	}

	/** A folder of the test's own */
	static std::filesystem::path folder()
	{
		const std::filesystem::path path = cacheFolder() / "upgrade";
		std::filesystem::create_directories(path);
		return path;
	}
};

TEST_F(TestUpgradeHelper, AnUpdateForTheSameSystemIsInstallable)
{
	const UpdateCheck check = UpgradeHelper::checkUpdate(update("2025.02.1"), "2025.02.1");
	EXPECT_EQ(check.verdict, Verdict::Installable);
	EXPECT_TRUE(check.installable());
	EXPECT_EQ(check.updateBuildrootVersion, "2025.02.1") << "its line ending left out";
	EXPECT_EQ(check.installedBuildrootVersion, "2025.02.1");
}

TEST_F(TestUpgradeHelper, AnUpdateForAnotherPatchIsInstallableWithAWarning)
{
	const UpdateCheck check = UpgradeHelper::checkUpdate(update("2025.02.2"), "2025.02.1");
	EXPECT_EQ(check.verdict, Verdict::PatchDiffers);
	EXPECT_TRUE(check.installable());
}

TEST_F(TestUpgradeHelper, AnUpdateForAnotherSystemIsNot)
{
	EXPECT_EQ(UpgradeHelper::checkUpdate(update("2025.05.1"), "2025.02.1").verdict, Verdict::WrongSystem);
	EXPECT_EQ(UpgradeHelper::checkUpdate(update("2026.02"), "2025.02.1").verdict, Verdict::WrongSystem);
	EXPECT_FALSE(UpgradeHelper::checkUpdate(update("2025.05.1"), "2025.02.1").installable());
}

TEST_F(TestUpgradeHelper, WithoutAVersionOnEitherSideTheSystemIsntChecked)
{
	// As the update service: an assets-only update (create_upgrade.py --skip-binary), or a screen with no version file
	EXPECT_EQ(UpgradeHelper::checkUpdate(update(""), "2025.02.1").verdict, Verdict::Installable);
	EXPECT_EQ(UpgradeHelper::checkUpdate(update("2025.05.1"), "").verdict, Verdict::Installable);
}

TEST_F(TestUpgradeHelper, AnythingElseIsNotAnUpdate)
{
	// An archive without the update's scripts
	const std::filesystem::path other = folder() / "photos.tar.gz";
	writeArchive(other, {{"holiday.jpg", "jpeg"}});
	EXPECT_EQ(UpgradeHelper::checkUpdate(other, "2025.02.1").verdict, Verdict::NotAnUpdate);

	// Not an archive at all
	const std::filesystem::path text = folder() / "notes.tar.gz";
	std::ofstream(text) << "not an archive";
	EXPECT_EQ(UpgradeHelper::checkUpdate(text, "2025.02.1").verdict, Verdict::NotAnUpdate);

	// Cut short, as a copy that didn't finish
	const std::filesystem::path whole = update("2025.02.1");
	const std::filesystem::path cut = folder() / "cut.tar.gz";
	std::filesystem::copy_file(whole, cut);
	std::filesystem::resize_file(cut, std::filesystem::file_size(whole) / 2);
	EXPECT_EQ(UpgradeHelper::checkUpdate(cut, "2025.02.1").verdict, Verdict::NotAnUpdate);

	EXPECT_EQ(UpgradeHelper::checkUpdate(folder() / "missing.tar.gz", "2025.02.1").verdict, Verdict::NotAnUpdate);
}

TEST_F(TestUpgradeHelper, AnArchiveThatLiesAboutASizeIsNotAnUpdate)
{
	// Sizes in base-256: one that wraps around to 0 once rounded up to whole blocks, one too large for 64 bits, one
	// that is only far too large, and in octal more text than a version or a name can be
	const std::string wraps = "\x80" + std::string(3, '\0') + std::string(8, '\xff');
	const std::string tooLarge = "\x80\x01" + std::string(10, '\0');
	const std::string huge = "\x80" + std::string(3, '\0') + "\x7f" + std::string(7, '\0');
	const std::string longText = "00001000000"; // 256 KiB
	for (const auto& [name, type] : {std::pair{"buildroot_version", '0'}, std::pair{"././@LongLink", 'L'}})
	{
		for (const std::string& size : {wraps, tooLarge, huge, longText})
		{
			const std::filesystem::path path = folder() / "lies.tar.gz";
			gzFile archive = gzopen(path.c_str(), "wb");
			ASSERT_NE(archive, nullptr);
			writeHeader(archive, "pre-update", '0', "00000000000");
			writeHeader(archive, name, type, size);
			const std::string rest(300 * 1024, '\0'); // The longer text's data, then the end
			gzwrite(archive, rest.data(), static_cast<unsigned>(rest.size()));
			gzclose(archive);
			EXPECT_EQ(UpgradeHelper::checkUpdate(path, "2025.02.1").verdict, Verdict::NotAnUpdate)
				<< name << ", size " << testing::PrintToString(size);
		}
	}
}

TEST_F(TestUpgradeHelper, OnlyTarGzFilesLookLikeUpdates)
{
	EXPECT_TRUE(UpgradeHelper::looksLikeUpdate("DuetScreen.tar.gz"));
	EXPECT_TRUE(UpgradeHelper::looksLikeUpdate("DuetScreen-v1.2.tar.gz"));
	EXPECT_FALSE(UpgradeHelper::looksLikeUpdate(".tar.gz"));
	EXPECT_FALSE(UpgradeHelper::looksLikeUpdate("benchy.gcode"));
	EXPECT_FALSE(UpgradeHelper::looksLikeUpdate("DuetScreen.tar"));
}

TEST_F(TestUpgradeHelper, AFolderOnADriveIsListedWithSizesAndDates)
{
	const std::filesystem::path drive = plugInUsbDrive();
	std::ofstream(drive / "benchy.gcode") << std::string(1500, 'g');
	std::ofstream(drive / ".hidden") << "x";
	std::ofstream(drive / "._benchy.gcode") << "macOS";
	std::filesystem::create_directories(drive / "parts");
	std::filesystem::create_directories(drive / "System Volume Information");

	auto items = OM::FileSystem::ListLocalFolder(drive.string());
	ASSERT_TRUE(items) << items.error();
	OM::FileSystem::SortFilesBy(*items, OM::FileSystem::SortBy::NAME, false);
	ASSERT_EQ(items->size(), 2u) << "hidden files and System Volume Information left out";
	const OM::FileSystem::ItemPtr& file =
		(*items)[0]->GetType() == OM::FileSystem::FileSystemItemType::file ? (*items)[0] : (*items)[1];
	EXPECT_EQ(file->GetName(), "benchy.gcode");
	EXPECT_EQ(file->GetPath(), (drive / "benchy.gcode").string());
	EXPECT_EQ(file->GetSize(), 1500u);
	EXPECT_EQ(file->GetDate().size(), 19u)
		<< "as the printer gives dates, e.g. 2025-03-18T18:21:58: " << file->GetDate();

	EXPECT_FALSE(OM::FileSystem::ListLocalFolder((drive / "missing").string()));
}

TEST_F(TestUpgradeHelper, AnUpdateThatCantBeCopiedFromTheDriveFailsSayingSo)
{
	// It can be found but not read (EACCES), as one on a drive pulled out while it is copied can't (EIO)
	const std::filesystem::path drive = plugInUsbDrive();
	const std::filesystem::path file = drive / "DuetScreen.tar.gz";
	std::filesystem::copy_file(update(""), file);
	const PermissionsApply permissionsApply;
	std::filesystem::permissions(file, std::filesystem::perms::none);

	std::promise<std::string> why;
	UpgradeHelper::installFromUsb(file.string(), [&why](std::string reason) { why.set_value(std::move(reason)); });
	std::future<std::string> failed = why.get_future();
	ASSERT_EQ(failed.wait_for(std::chrono::seconds(10)), std::future_status::ready);
	EXPECT_NE(failed.get().find("couldn't be copied"), std::string::npos);
	std::filesystem::permissions(file, std::filesystem::perms::owner_all);
}
