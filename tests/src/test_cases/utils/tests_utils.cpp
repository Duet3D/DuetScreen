#include <gtest/gtest.h>
#include <string>

#include "Debug.h"
#include "test_utils/Permissions.h"
#include "utils/utils.h"
#include <filesystem>
#include <fmt/format.h>
#include <fstream>
#include <unistd.h>

TEST(Utils, BoundInt)
{
	EXPECT_EQ(utils::bound(5, 0, 10), 5);
	EXPECT_EQ(utils::bound(-1, 0, 10), 0);
	EXPECT_EQ(utils::bound(42, 0, 10), 10);
}

TEST(Utils, ReplaceSubstring)
{
	std::string s = "foo_bar_bar";
	utils::replaceSubstring(s, "bar", "baz");
	EXPECT_EQ(s, std::string("foo_baz_baz"));
}

TEST(Utils, SplitString)
{
	auto parts = utils::splitString("a,b,,c", ",");
	ASSERT_EQ(parts.size(), 3u);
	EXPECT_EQ(parts[0], std::string("a"));
	EXPECT_EQ(parts[1], std::string("b"));
	EXPECT_EQ(parts[2], std::string("c"));
}

TEST(Utils, FindInstance)
{
	size_t pos = utils::findInstance("abc abc abc", "abc", 2);
	// The second instance should begin at index 4 (0-based): "abc abc ..."
	EXPECT_EQ(pos, 5u); // function returns pos+1 after counting
}

TEST(Utils, Format)
{
	EXPECT_EQ(fmt::format("Hello, {:s}", "World"), "Hello, World");
	EXPECT_EQ(fmt::format("The answer is {:d}", 42), "The answer is 42");
	EXPECT_EQ(fmt::format("Pi is approximately {:.2f}", 3.14159), "Pi is approximately 3.14");
	EXPECT_EQ(fmt::format("Float: {:g}", 3.14000), "Float: 3.14");
	EXPECT_EQ(fmt::format("Float: {:g}", 3.00000), "Float: 3");
	EXPECT_EQ(fmt::format("Float: {:g}", 3.00012), "Float: 3.00012");
	EXPECT_EQ(fmt::format("Float: {:.2g}", 3.0123), "Float: 3");
	EXPECT_EQ(fmt::format("Float: {:.3g}", 3.0123), "Float: 3.01");
	EXPECT_EQ(fmt::format("Reorder: {2:s}, {0:d}, {1:.1f}", 42, 3.14, "Hello"), "Reorder: Hello, 42, 3.1");
	EXPECT_EQ(fmt::format("Multiple: {0:s}, {0:s}, {0:s}", "Echo"), "Multiple: Echo, Echo, Echo");
	EXPECT_EQ(fmt::format("Named arg: {name:s}, {value:d}", fmt::arg("name", "Count"), fmt::arg("value", 5)),
			  "Named arg: Count, 5");
}

TEST(Utils, FormatFloat)
{
	EXPECT_EQ(utils::formatFloat(100.0, 0), "100");
	EXPECT_EQ(utils::formatFloat(120.0), "120");
	EXPECT_EQ(utils::formatFloat(0.1), "0.1");
	EXPECT_EQ(utils::formatFloat(2.50, 2), "2.5");
	EXPECT_EQ(utils::formatFloat(3.0, 2), "3");
	EXPECT_EQ(utils::formatFloat(0.0, 0), "0");
	EXPECT_EQ(utils::formatFloat(1.26, 1), "1.3");
}

TEST(Utils, GcodeNumbersHaveEveryDigitAndNoExponent)
{
	EXPECT_EQ(utils::gcodeNumber(1234.567), "1234.567");
	EXPECT_EQ(utils::gcodeNumber(1234567.0f), "1234567");
	EXPECT_EQ(utils::gcodeNumber(0.00002), "0");
	EXPECT_EQ(utils::gcodeNumber(-0.05f), "-0.05") << "a float's own error isn't shown";
	EXPECT_EQ(utils::gcodeNumber(6000), "6000");
}

TEST(Utils, ToUpper)
{
	EXPECT_EQ(utils::toUpper("Language and keyboard"), "LANGUAGE AND KEYBOARD");
	EXPECT_EQ(utils::toUpper("Écran d'accueil"), "ÉCRAN D'ACCUEIL");
	EXPECT_EQ(utils::toUpper("Gesichert, äöü"), "GESICHERT, ÄÖÜ");
	EXPECT_EQ(utils::toUpper("Configuração"), "CONFIGURAÇÃO");
	EXPECT_EQ(utils::toUpper("niño, œuvre, łódź"), "NIÑO, ŒUVRE, ŁÓDŹ");
	EXPECT_EQ(utils::toUpper("Straße 2 °C"), "STRAßE 2 °C") << "ß has no capital here";
	EXPECT_EQ(utils::toUpper("日本"), "日本") << "other scripts are left as they are";
}

TEST(Utils, FolderSizeCountsWhatCanBeLookedAt)
{
	namespace fs = std::filesystem;
	const fs::path folder = fs::temp_directory_path() / fmt::format("duetscreen-folder-size-{:d}", getpid());
	fs::remove_all(folder);
	fs::create_directories(folder / "below");
	fs::create_directories(folder / "unread");
	std::ofstream(folder / "three") << "abc";
	std::ofstream(folder / "below" / "five") << "abcde";
	std::ofstream(folder / "unread" / "seven") << "abcdefg";
	// A link to itself can't be looked at (ELOOP), nor can a folder that can't be read (EACCES), as files on a
	// failing SD card can't (EIO)
	fs::create_symlink("loop", folder / "loop");
	const PermissionsApply permissionsApply;
	fs::permissions(folder / "unread", fs::perms::none);

	utils::FolderSize size;
	EXPECT_NO_THROW(size = utils::folderSize(folder));
	EXPECT_EQ(size.bytes, 8u);
	EXPECT_EQ(size.files, 2u);

	// A folder that isn't there holds nothing
	EXPECT_EQ(utils::folderSize(folder / "none").files, 0u);

	fs::permissions(folder / "unread", fs::perms::owner_all);
	fs::remove_all(folder);
}
