/*
 * test_duet_password.cpp
 *
 * The Duet's password stays in the settings file (src/utils/StorageHelper.h): it isn't logged, nor backed up.
 */

#include "Debug.h"
#include "Storage.h"
#include "test_utils/TestSuite.h"
#include "utils/StorageHelper.h"
#include <fstream>
#include <gtest/gtest.h>
#include <memory>
#include <spdlog/sinks/ostream_sink.h>
#include <sstream>
#include <string>

class TestDuetPassword : public TestSuite
{
  protected:
	/** Have the settings read from a file holding `text`, which must be possible */
	static void loadText(std::string_view text)
	{
		std::ofstream(configFile()) << text;
		ASSERT_TRUE(StorageHelper::load()) << text;
	}
};

TEST_F(TestDuetPassword, TheDuetsPasswordIsInTheFileButNotInWhatIsShared)
{
	loadText(R"({"duet": {"hostname": "192.168.1.50", "password": "secret"}, "ui": {"theme": "industrial"}})");
	const std::string shared = StorageHelper::dumpToShare();
	EXPECT_EQ(shared.find("password"), std::string::npos) << shared;
	EXPECT_EQ(shared.find("secret"), std::string::npos) << shared;
	EXPECT_NE(shared.find("192.168.1.50"), std::string::npos) << shared;
	EXPECT_NE(shared.find("industrial"), std::string::npos) << shared;
	EXPECT_EQ(StorageHelper::getData(ID_DUET_PASSWORD), "secret") << "the screen still has it";

	// Without a password, or with no Duet's settings at all, there is nothing to leave out
	loadText(R"({"ui": {"theme": "industrial"}})");
	EXPECT_NE(StorageHelper::dumpToShare().find("industrial"), std::string::npos);
	loadText(R"({"duet": 5})");
	EXPECT_NE(StorageHelper::dumpToShare().find("5"), std::string::npos);
}

TEST_F(TestDuetPassword, TheDuetsPasswordIsntLogged)
{
	loadText("{}");
	std::ostringstream log;
	const auto sink = std::make_shared<spdlog::sinks::ostream_sink_mt>(log);
	sink->set_level(spdlog::level::trace);
	spdlog::logger& logger = *Log::Logger();
	const spdlog::level::level_enum level = logger.level();
	logger.sinks().push_back(sink);
	logger.set_level(spdlog::level::trace);
	StorageHelper::setData(ID_DUET_PASSWORD, std::string_view("secret"));
	logger.flush();
	logger.set_level(level);
	logger.sinks().pop_back();
	EXPECT_NE(log.str().find("Saving"), std::string::npos) << "the log is listened to: " << log.str();
	EXPECT_EQ(log.str().find("secret"), std::string::npos) << log.str();
}
