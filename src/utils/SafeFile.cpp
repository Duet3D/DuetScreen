/*
 * SafeFile.cpp
 */

#include "SafeFile.h"
#include "Debug.h"
#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <fmt/format.h>
#include <system_error>
#include <unistd.h>

namespace utils
{
	namespace
	{
		/** Write all of `text` to `path` and flush it to the card */
		bool writeAndSync(const std::filesystem::path& path, std::string_view text, std::string& error)
		{
			const int fd = ::open(path.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0644);
			if (fd < 0)
			{
				error = fmt::format("can't write {:s}: {:s}", path.string(), std::strerror(errno));
				return false;
			}
			size_t written = 0;
			while (written < text.size())
			{
				const ssize_t n = ::write(fd, text.data() + written, text.size() - written);
				if (n < 0)
				{
					if (errno == EINTR)
					{
						continue;
					}
					error = fmt::format("can't write {:s}: {:s}", path.string(), std::strerror(errno));
					::close(fd);
					return false;
				}
				written += static_cast<size_t>(n);
			}
			const bool synced = ::fsync(fd) == 0;
			if (::close(fd) != 0 || !synced)
			{
				error = fmt::format("can't save {:s}: {:s}", path.string(), std::strerror(errno));
				return false;
			}
			return true;
		}
	} // namespace

	bool replaceFile(const std::filesystem::path& file, std::string_view text, std::string& error)
	{
		ZoneScoped;
		std::filesystem::path temporary = file;
		temporary += ".tmp";
		std::error_code ec;
		if (!writeAndSync(temporary, text, error))
		{
			std::filesystem::remove(temporary, ec); // Not half a file left on a full card
			return false;
		}
		std::filesystem::rename(temporary, file, ec);
		if (ec == std::errc::device_or_resource_busy)
		{
			LOG_WARN("{:s} is mounted by itself, so it is written in place", file.string());
			std::filesystem::remove(temporary, ec);
			return writeAndSync(file, text, error);
		}
		if (ec)
		{
			error = fmt::format("can't replace {:s}: {:s}", file.string(), ec.message());
			std::filesystem::remove(temporary, ec);
			return false;
		}
		syncFolder(file.parent_path());
		return true;
	}

	void syncFolder(const std::filesystem::path& folder)
	{
		const int fd = ::open(folder.empty() ? "." : folder.c_str(), O_RDONLY | O_DIRECTORY);
		if (fd >= 0)
		{
			::fsync(fd);
			::close(fd);
		}
	}
} // namespace utils
