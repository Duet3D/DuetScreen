/*
 * test_upgrade_helper.cpp
 *
 * Checking an update archive before installing it (src/utils/UpgradeHelper.h), as the screen's update service does,
 * an install from a USB drive that fails, and listing a folder on a USB drive (OM::FileSystem::ListLocalFolder).
 */

#include "ObjectModel/Files.h"
#include "test_utils/HttpsServer.h"
#include "test_utils/Permissions.h"
#include "test_utils/TestSuite.h"
#include "utils/Https.h"
#include "utils/UpgradeHelper.h"
#include "utils/utils.h"
#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <expected>
#include <fstream>
#include <future>
#include <gtest/gtest.h>
#include <memory>
#include <nlohmann/json.hpp>
#include <string>

using UpgradeHelper::UpdateCheck;
using Verdict = UpgradeHelper::UpdateCheck::Verdict;

class TestUpgradeHelper : public TestSuite
{
  protected:
	/**
	 * Have `service` play GitHub: a release whose update is `contents`, with the hash `digest` (none if empty)
	 * @param server Told where it is, once it is started
	 */
	static void release(hv::HttpService& service,
						const std::unique_ptr<HttpsServer>& server,
						const std::string& contents,
						const std::string& digest)
	{
		service.GET("/releases",
					[&server, digest](HttpRequest*, HttpResponse* response)
					{
						nlohmann::json asset = {{"name", "DuetScreen.tar.gz"},
												{"browser_download_url", server->url("/download")}};
						asset["digest"] = digest.empty() ? nlohmann::json() : nlohmann::json(digest);
						const nlohmann::json releases = {{{"tag_name", "v9.0.0"}, {"assets", {asset}}}};
						return response->String(releases.dump());
					});
		service.GET("/download",
					[contents](HttpRequest*, HttpResponse* response) { return response->String(contents); });
	}

	/** Download the update a release holds, `contents` with the hash `digest`, to `to` */
	static std::expected<void, std::string> download(const std::string& contents,
													 const std::string& digest,
													 const std::filesystem::path& to = folder() / "got.tar.gz")
	{
		hv::HttpService service;
		std::unique_ptr<HttpsServer> server;
		release(service, server, contents, digest);
		server = std::make_unique<HttpsServer>(service, folder() / "github");
		return UpgradeHelper::downloadLatestRelease(
			to, {.releases = server->url("/releases"), .trusted = server->certificate()});
	}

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

TEST_F(TestUpgradeHelper, AReleaseIsDownloadedOnlyIfItIsWhole)
{
	const std::string contents = utils::readFileToString(update(""));
	const std::string digest = "sha256:" + Https::sha256(contents);
	const auto whole = download(contents, digest);
	ASSERT_TRUE(whole) << whole.error();
	EXPECT_EQ(utils::readFileToString(folder() / "got.tar.gz"), contents);
	EXPECT_TRUE(download(contents, "")) << "a release GitHub gives no hash of";

	const auto changed = download(contents + "x", digest);
	ASSERT_FALSE(changed);
	EXPECT_NE(changed.error().find("isn't what was released"), std::string::npos) << changed.error();
	const auto cut = download(contents.substr(0, contents.size() / 2), "");
	ASSERT_FALSE(cut);
	EXPECT_NE(cut.error().find("isn't an update"), std::string::npos) << cut.error();
}

TEST_F(TestUpgradeHelper, ADownloadThatDoesntFitFailsSayingSo)
{
	// /dev/full takes no bytes, as a full disk
	const auto downloaded = download(utils::readFileToString(update("")), "", "/dev/full");
	ASSERT_FALSE(downloaded);
	EXPECT_NE(downloaded.error().find("couldn't be written"), std::string::npos) << downloaded.error();
}

TEST_F(TestUpgradeHelper, AnUpdateFromGithubDoesntHoldUpTheScreen)
{
	// GitHub doesn't answer until the test says so, then has no releases
	std::promise<void> answer;
	hv::HttpService service;
	service.GET("/releases",
				[ready = answer.get_future().share()](HttpRequest*, HttpResponse* response)
				{
					ready.wait_for(std::chrono::seconds(10));
					return response->String("[]");
				});
	const HttpsServer server(service, folder() / "github");
	const UpgradeHelper::ReleaseSource source{.releases = server.url("/releases"), .trusted = server.certificate()};

	std::promise<std::string> why;
	std::future<std::string> failed = why.get_future();
	EXPECT_TRUE(
		UpgradeHelper::installFromGithub([&why](std::string reason) { why.set_value(std::move(reason)); }, source));
	EXPECT_EQ(failed.wait_for(std::chrono::seconds(0)), std::future_status::timeout) << "it waited for the answer";
	EXPECT_FALSE(UpgradeHelper::installFromGithub(nullptr, source)) << "one at a time";

	answer.set_value();
	ASSERT_EQ(failed.wait_for(std::chrono::seconds(10)), std::future_status::ready);
	EXPECT_NE(failed.get().find("can't be found"), std::string::npos);
}
