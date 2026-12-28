/*
 * utils.cpp
 *
 *  Created on: 26 Jan 2024
 *      Author: Andy Everitt
 */

#include "Debug.h"

#include "DebugCommands.h"
#include "utils.h"
#include <array>
#include <charconv>
#include <fstream>
#include <sstream>

namespace utils
{

	/**
	 * Executes a command and returns the output as a string.
	 *
	 * @param cmd The command to be executed.
	 * @return The output of the command as a string.
	 */
	std::string exec(const char* cmd)
	{
		ZoneScoped;
		char buffer[128];
		std::string result = "";
		std::string errorText = "";
		FILE* pipe = popen(cmd, "r");
		if (!pipe)
		{
			LOG_ERROR("popen({:s}) failed!", cmd);
			return "";
		}
		while (!feof(pipe))
		{
			if (fgets(buffer, 128, pipe) != NULL)
				result += buffer;
		}
		int status = pclose(pipe);
		if (status != 0)
		{
			errorText = fmt::format("Command failed with status: {:d}", status);
		}
		return result + "\n" + errorText;
	}

	size_t removeCharFromString(std::string& nString, char c)
	{
		ZoneScoped;
		std::string::size_type pos;
		while (1)
		{
			pos = nString.find(c);
			if (pos != std::string::npos)
			{
				nString.erase(pos, 1);
			}
			else
			{
				break;
			}
		}
		return (size_t)nString.size();
	}

	void replaceSubstring(std::string& nString, const std::string& target, const std::string& replacement)
	{
		ZoneScoped;
		size_t position = nString.find(target); // Find the first occurrence of the target substring

		while (position != std::string::npos)
		{
			nString.replace(
				position, target.length(), replacement); // Replace the target substring with the replacement string
			position = nString.find(target, position + replacement.length()); // Find the next occurrence, if any
		}
	}

	std::vector<std::string> splitString(const std::string& str, const std::string& delimiter)
	{
		ZoneScoped;
		std::vector<std::string> tokens;
		size_t prev = 0, pos = 0;
		do
		{
			pos = str.find(delimiter, prev);
			if (pos == std::string::npos)
				pos = str.length();

			std::string token = str.substr(prev, pos - prev);
			if (!token.empty())
				tokens.push_back(token);

			prev = pos + delimiter.length();
		} while (pos < str.length() && prev < str.length());

		return tokens;
	}

	size_t findInstance(std::string_view str, std::string_view target, size_t instance)
	{
		ZoneScoped;
		size_t pos = 0;
		size_t count = 0;
		while (count < instance)
		{
			pos = str.find(target, pos);
			if (pos == std::string::npos)
			{
				return std::string::npos;
			}
			count++;
			pos++;
		}
		return pos;
	}

	std::string formatFloat(double value, int maxDecimals)
	{
		ZoneScoped;
		if (maxDecimals < 0)
		{
			maxDecimals = 0;
		}

		std::array<char, 128> buffer{};
		auto [endPtr, errorCode] =
			std::to_chars(buffer.data(), buffer.data() + buffer.size(), value, std::chars_format::fixed, maxDecimals);

		if (errorCode != std::errc{})
		{
			return "0";
		}

		std::string_view text(buffer.data(), static_cast<size_t>(endPtr - buffer.data()));
		// Only the decimals' trailing zeros go: 100 stays 100
		if (text.find('.') != std::string_view::npos)
		{
			while (text.back() == '0')
			{
				text.remove_suffix(1);
			}
			if (text.back() == '.')
			{
				text.remove_suffix(1);
			}
		}
		if (text == "-0")
		{
			return "0";
		}

		return std::string(text);
	}

	std::string gcodeNumber(double value)
	{
		return formatFloat(value, 4);
	}

	std::string readFileToString(std::filesystem::path file)
	{
		ZoneScoped;
		std::ifstream t(file);
		if (!t.is_open())
		{
			LOG_ERROR("Failed to open file: {:s}", file.string());
			return "";
		}
		std::stringstream buffer;
		buffer << t.rdbuf();
		return buffer.str();
	}

	FolderSize folderSize(const std::filesystem::path& folder)
	{
		FolderSize size;
		std::error_code ec;
		// A folder at a time, so one that can't be read leaves out only what is in it
		for (auto it = std::filesystem::directory_iterator(folder, ec);
			 !ec && it != std::filesystem::directory_iterator();
			 it.increment(ec))
		{
			std::error_code lookError;
			if (it->is_directory(lookError) && !it->is_symlink(lookError))
			{
				const FolderSize below = folderSize(it->path());
				size.bytes += below.bytes;
				size.files += below.files;
			}
			else if (it->is_regular_file(lookError))
			{
				const std::uintmax_t bytes = it->file_size(lookError);
				if (!lookError)
				{
					size.bytes += bytes;
					size.files++;
				}
			}
		}
		return size;
	}

	namespace
	{
		/** The capital of code point `c`, or `c` if it has none here (see toUpper()) */
		char32_t upperOf(char32_t c)
		{
			if (c >= U'a' && c <= U'z')
			{
				return c - 0x20;
			}
			// Latin-1: à-þ, except ÷; ÿ's capital is in Latin Extended-A
			if (c >= 0xE0 && c <= 0xFE && c != 0xF7)
			{
				return c - 0x20;
			}
			if (c == 0xFF)
			{
				return 0x178;
			}
			// Latin Extended-A: pairs of capital then small letter, the small one odd...
			if ((c >= 0x100 && c <= 0x137) || (c >= 0x14A && c <= 0x177))
			{
				return (c % 2 == 1) ? c - 1 : c;
			}
			// ...and from Ĺ to Ň, and Ź to Ž, the small one even
			if ((c >= 0x139 && c <= 0x148) || (c >= 0x179 && c <= 0x17E))
			{
				return (c % 2 == 0) ? c - 1 : c;
			}
			return c;
		}

		/** Append code point `c` to `out` in UTF-8 */
		void appendUtf8(std::string& out, char32_t c)
		{
			if (c < 0x80)
			{
				out += static_cast<char>(c);
			}
			else if (c < 0x800)
			{
				out += static_cast<char>(0xC0 | (c >> 6));
				out += static_cast<char>(0x80 | (c & 0x3F));
			}
			else
			{
				out += static_cast<char>(0xE0 | (c >> 12));
				out += static_cast<char>(0x80 | ((c >> 6) & 0x3F));
				out += static_cast<char>(0x80 | (c & 0x3F));
			}
		}
	} // namespace

	std::string toUpper(std::string_view text)
	{
		std::string out;
		out.reserve(text.size());
		for (size_t i = 0; i < text.size();)
		{
			const auto byte = static_cast<unsigned char>(text[i]);
			// Only one and two byte sequences hold letters toUpper() changes; anything else is copied as it is
			if (byte < 0x80)
			{
				appendUtf8(out, upperOf(byte));
				i++;
			}
			else if ((byte & 0xE0) == 0xC0 && i + 1 < text.size())
			{
				const char32_t c =
					(static_cast<char32_t>(byte & 0x1F) << 6) | (static_cast<unsigned char>(text[i + 1]) & 0x3F);
				appendUtf8(out, upperOf(c));
				i += 2;
			}
			else
			{
				out += text[i];
				i++;
			}
		}
		return out;
	}
} // namespace utils
