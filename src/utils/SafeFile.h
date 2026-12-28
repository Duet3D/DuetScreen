/*
 * SafeFile.h
 *
 * Writing files the screen can't do without, so that a power cut leaves the old contents or the new ones.
 */

#pragma once

#include <filesystem>
#include <string>
#include <string_view>

namespace utils
{
	/**
	 * Replace what a file holds, whole or not at all.
	 *
	 * The text is written to a temporary file beside it (`<file>.tmp`) and flushed to the card, then renamed over it,
	 * so a power cut, or a full card, never leaves part of a file. A file that can't be renamed over, as one mounted
	 * by itself, is written in place instead.
	 *
	 * @param file File to replace, made if it isn't there; its folder must be
	 * @param text What it is to hold
	 * @param[out] error What went wrong, if `false` is returned
	 * @return Whether the file holds @p text
	 */
	[[nodiscard]] bool replaceFile(const std::filesystem::path& file, std::string_view text, std::string& error);

	/**
	 * Flush a folder's entries (a file made, renamed or deleted in it) to the card.
	 *
	 * @param folder Folder to flush; empty for the working folder, as a bare file name's parent is
	 */
	void syncFolder(const std::filesystem::path& folder);
} // namespace utils
