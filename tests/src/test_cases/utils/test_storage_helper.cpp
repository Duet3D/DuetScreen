/*
 * test_storage_helper.cpp
 *
 * The settings file (src/utils/StorageHelper.h): what is stored is kept whole, and a file that doesn't hold settings
 * is no crash.
 */

#include "Storage.h"
#include "test_utils/Permissions.h"
#include "test_utils/TestSuite.h"
#include "utils/StorageHelper.h"
#include "utils/utils.h"
#include <filesystem>
#include <fstream>
#include <gtest/gtest.h>
#include <string>

class TestStorageHelper : public TestSuite
{
  protected:
	/** Have the settings read from a file holding `text`, which must be possible */
	static void loadText(std::string_view text)
	{
		std::ofstream(configFile()) << text;
		ASSERT_TRUE(StorageHelper::load()) << text;
	}
};

TEST_F(TestStorageHelper, AFileThatDoesntHoldSettingsGivesTheDefaults)
{
	for (const char* text : {"", "{\"duet\": {", "null", "[1, 2]", "5", "\"text\""})
	{
		loadText(text);
		EXPECT_EQ(StorageHelper::getData(ID_DUET_PASSWORD), "") << text;

		// Settings are stored again
		StorageHelper::setData(ID_DUET_PASSWORD, std::string_view("secret"));
		ASSERT_TRUE(StorageHelper::load()) << text;
		EXPECT_EQ(StorageHelper::getData(ID_DUET_PASSWORD), "secret") << text;
	}
}

TEST_F(TestStorageHelper, AGroupOfSettingsThatIsSomethingElseIsReplacedWhenOneIsStored)
{
	loadText(R"({"duet": 5, "ui": {"theme": "industrial"}})");
	EXPECT_EQ(StorageHelper::getData(ID_DUET_PASSWORD), "");
	StorageHelper::setData(ID_DUET_PASSWORD, std::string_view("secret"));
	EXPECT_EQ(StorageHelper::getData(ID_DUET_PASSWORD), "secret");
	EXPECT_NE(utils::readFileToString(configFile()).find("industrial"), std::string::npos) << "the rest is kept";
}

TEST_F(TestStorageHelper, TheOldFileIsKeptUntilTheNewOneIsWhole)
{
	// A power cut can't be tried here, but what makes it safe can: the file is replaced, never written over. Another
	// name for the old file still holds what it did
	loadText(R"({"duet": {"password": "old"}})");
	std::filesystem::path old = configFile();
	old += ".old";
	std::filesystem::remove(old);
	std::filesystem::create_hard_link(configFile(), old);
	StorageHelper::setData(ID_DUET_PASSWORD, std::string_view("new"));
	EXPECT_NE(utils::readFileToString(old).find("\"old\""), std::string::npos) << "written over in place";
	EXPECT_NE(utils::readFileToString(configFile()).find("\"new\""), std::string::npos);
	std::filesystem::path temporary = configFile();
	temporary += ".tmp";
	EXPECT_FALSE(std::filesystem::exists(temporary));
	std::filesystem::remove(old);
}

TEST_F(TestStorageHelper, SettingsThatCantBeSavedSaySoAndKeepTheFile)
{
	const std::filesystem::path folder = cacheFolder() / "settings";
	std::filesystem::create_directories(folder);
	const std::filesystem::path file = folder / "settings.json";
	std::ofstream(file) << R"({"duet": {"password": "old"}})";
	ASSERT_TRUE(StorageHelper::setConfigFile(file.string()));
	{
		const PermissionsApply permissionsApply;
		std::filesystem::permissions(folder, std::filesystem::perms::owner_read | std::filesystem::perms::owner_exec);
		EXPECT_FALSE(StorageHelper::save());
		std::filesystem::permissions(folder, std::filesystem::perms::owner_all);
	}
	EXPECT_NE(utils::readFileToString(file).find("\"old\""), std::string::npos);
	StorageHelper::setConfigFile(configFile().string());
}
