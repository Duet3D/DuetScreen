/*
 * test_i18n.cpp
 *
 *  Created on: 2025-10-15
 *      Author: Andy Everitt
 */

#include "Debug.h"
#include "i18n/i18n.h"
#include "test_utils/TestSuite.h"
#include <filesystem>
#include <fmt/format.h>
#include <gtest/gtest.h>
#include <unistd.h>

class TestI18n : public TestSuite
{
  public:
	TestI18n() {}
};

TEST_F(TestI18n, ALanguageFileThatCantBeLookedAtIsLeftOut)
{
	// A link to itself can't be looked at (ELOOP), as a file on a failing SD card can't (EIO)
	const std::filesystem::path loop = fmt::format("assets/i18n/loop-{:d}.json", getpid());
	std::filesystem::create_symlink(loop.filename(), loop);
	EXPECT_NO_THROW(i18n::refreshLanguageFiles());
	std::filesystem::remove(loop);
	EXPECT_TRUE(i18n::getAvailableLanguages().contains("en-GB"));
	EXPECT_FALSE(i18n::getAvailableLanguages().contains(loop.stem().string()));
}
