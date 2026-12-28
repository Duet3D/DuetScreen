/*
 * utils.h
 *
 *  Created on: 26 Jan 2024
 *      Author: Andy Everitt
 */

#ifndef JNI_LOGIC_UTILS_H_
#define JNI_LOGIC_UTILS_H_

#include <cstdarg>
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

#ifndef ARRAY_SIZE
#  define ARRAY_SIZE(arr) (sizeof(arr) / sizeof(arr[0]))
#endif

#define UNUSED(x) (void)(x)

template <class... Ts>
struct overloaded : Ts...
{
	using Ts::operator()...;
};
template <class... Ts>
overloaded(Ts...) -> overloaded<Ts...>;

namespace utils
{
	template <typename T>
	T bound(T value, T min, T max)
	{
		return value < min ? min : (value > max ? max : value);
	}
	std::string exec(const char* cmd);
	size_t removeCharFromString(std::string& nString, char c);
	void replaceSubstring(std::string& nString, const std::string& target, const std::string& replacement);
	std::vector<std::string> splitString(const std::string& str, const std::string& delimiter);
	size_t findInstance(std::string_view str, std::string_view target, size_t instance);
	/** `value` with at most `maxDecimals` decimals and no trailing zeros in them, e.g. 2.50 is "2.5" and 100 "100" */
	std::string formatFloat(double value, int maxDecimals = 6);

	/**
	 * A number as G-code takes it.
	 *
	 * Plain decimals, to 0.0001: never with an exponent, whose E RepRapFirmware reads as the extruder's axis, nor
	 * rounded to six digits, as `{:g}` gives it.
	 *
	 * @param value Number to write
	 * @return Its text, e.g. "1234.567"
	 */
	std::string gcodeNumber(double value);

	/**
	 * `text` (UTF-8) in capitals, e.g. a heading drawn in capitals whatever its translation. Letters of the scripts
	 * the screen's languages use (ASCII, Latin-1 and Latin Extended-A) are changed; any other character, and one
	 * with no capital of its own such as ß, is left as it is.
	 */
	std::string toUpper(std::string_view text);

	std::string readFileToString(std::filesystem::path file);

	/** How much a folder holds (see folderSize()) */
	struct FolderSize
	{
		std::uintmax_t bytes = 0; // Total size of its files
		size_t files = 0;		  // How many files
	};

	/**
	 * The size of the files in `folder` and every folder below it (not through links to folders). What can't be
	 * looked at (a failing SD card), or goes while it is measured, isn't counted; nothing throws.
	 */
	FolderSize folderSize(const std::filesystem::path& folder);
} // namespace utils

#endif /* JNI_LOGIC_UTILS_H_ */
