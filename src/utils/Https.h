/*
 * Https.h
 *
 * Fetching a file from a server on the internet that has to be the one asked for.
 */

#pragma once

#include <chrono>
#include <ctime>
#include <expected>
#include <filesystem>
#include <string>
#include <string_view>

/** Fetching a file over HTTPS, only from a server that proves who it is. */
namespace Https
{
	/** The certificate authorities trusted, in the assets, as the screen's system has none of its own. */
	[[nodiscard]] std::filesystem::path authorities();

	/** How a file is fetched. */
	struct Options
	{
		std::chrono::seconds timeout{5};			   ///< Longest each request may take
		std::filesystem::path trusted = authorities(); ///< Certificate authorities trusted, a PEM file
		std::time_t now = std::time(nullptr);		   ///< Time certificates must be valid at
	};

	/**
	 * Fetch what is at a URL, following redirects.
	 *
	 * Every server on the way must be reached over HTTPS and show a certificate for its name, issued by an authority
	 * trusted and valid now. While the screen's clock isn't set (it has no battery, and is set from the network a
	 * while after it is joined), a certificate's dates can't be judged and aren't.
	 *
	 * It waits for the answer: call it away from the UI's thread.
	 *
	 * @param url URL to fetch, `https://…`
	 * @param options How to fetch it
	 * @return What the server answered, or why it can't be had
	 */
	[[nodiscard]] std::expected<std::string, std::string> get(std::string url, const Options& options = {});

	/**
	 * The SHA-256 of some data.
	 *
	 * @param data Data to hash
	 * @return The hash in lowercase hexadecimal; empty if it can't be worked out
	 */
	[[nodiscard]] std::string sha256(std::string_view data);
} // namespace Https
