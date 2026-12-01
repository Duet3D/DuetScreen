/*
 * Reset.cpp
 *
 * Created: 19/02/2023
 * Author: Loïc G.
 *
 */

#include "Reset.h"
#include "Comm/Connection.h"
#include "Debug.h"
#include "UI/Xml/Runtime/XmlUi.h"
#include "tracy/Tracy.hpp"
#include "utils/NetworkHelper.h"
#include "utils/SystemHelper.h"

#include <cstdlib>
#include <filesystem>
#include <sys/reboot.h>
#include <unistd.h>

#ifdef __cplusplus
extern "C"
{
#endif

	/**
	 * @brief Restart the program
	 */
	void Restart() noexcept
	{
		ZoneScoped;
		Comm::Connection::get().stop(); // the port closed properly, everything waiting told
#if SIMULATION
		exit(EXIT_SUCCESS);
#else
	SystemHelper::restartService(SystemHelper::Services::DUETSCREEN_MONITOR);
#endif
	}

	/**
	 * @brief Reboot the hardware
	 */
	void Reboot() noexcept
	{
		ZoneScoped;
		Comm::Connection::get().stop(); // the port closed properly, everything waiting told
#if !SIMULATION
		reboot(RB_AUTOBOOT);
#endif
	}

	/**
	 * @brief Erase every setting, the WiFi networks the screen has joined and the layouts made or saved on it, then
	 * restart
	 */
	void EraseAndRestart() noexcept
	{
		ZoneScoped;
#if SIMULATION
		constexpr const char* settings = "config.json";
#else
	constexpr const char* settings = "/etc/duetscreen.json";
#endif
		// An error code: this can't throw, and the rest is still erased if the settings can't be
		std::error_code ec;
		if (!std::filesystem::remove(settings, ec))
		{
			LOG_ERROR("Failed to remove {:s}: {:s}", settings, ec ? ec.message() : "it isn't there");
		}
		NetworkHelper::forgetAllNetworks();
		UI::Xml::eraseUserLayouts();

		Restart();
	}

#ifdef __cplusplus
}
#endif
