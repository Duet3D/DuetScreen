/*
 * NetworkHelper.h
 *
 *  Created on: 2025-01-30
 *      Author: Andy Everitt
 */

#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

struct WiFiNetwork
{
	std::string ssid;
	int32_t signal_level = 0; ///< dBm
	int32_t id = -1;
	bool connected = false;
	bool secured = false; ///< True if joining it takes a password (WEP, WPA or WPA3)

	bool isKnown() const { return id != -1; }

	void clear()
	{
		ssid.clear();
		signal_level = 0;
		id = -1;
		connected = false;
		secured = false;
	}
};

namespace NetworkHelper
{
	/// Result of a connection attempt.
	enum class ConnectResult
	{
		Success,
		AuthFailure,	 ///< Wrong password or authentication rejected
		Timeout,		 ///< Association did not complete within the deadline
		NetworkNotFound, ///< SSID not found in known networks
		Error,			 ///< Generic / unexpected failure
	};

	/// Return a human-readable key suffix for ConnectResult (for i18n lookup).
	[[nodiscard]] constexpr std::string_view connectResultKey(ConnectResult r) noexcept
	{
		switch (r)
		{
		case ConnectResult::Success:
			return "success";
		case ConnectResult::AuthFailure:
			return "auth_failure";
		case ConnectResult::Timeout:
			return "timeout";
		case ConnectResult::NetworkNotFound:
			return "network_not_found";
		case ConnectResult::Error:
			return "error";
		}
		return "error";
	}

	/// Enable or disable the WiFi interface.
	/// When enabling, the blocking work (bringing the link up, starting
	/// wpa_supplicant, polling for readiness) runs on an internal thread so
	/// the caller is never blocked.  The optional @p callback is invoked from
	/// the worker thread once the operation completes (`true` on success).
	/// If an enable is already in progress, no new attempt is started and
	/// @p callback is invoked when the in-progress attempt completes.
	/// Disabling is fast and runs synchronously; the callback (if any) is
	/// still invoked before returning.
	void enable(bool enable, std::function<void(bool /*success*/)> callback = nullptr);

	/// Check whether wpa_supplicant reports wpa_state=COMPLETED.
	[[nodiscard]] bool isEnabled();

	void reconfigure();

	[[nodiscard]] std::string getIpAddress();
	[[nodiscard]] std::vector<WiFiNetwork> getKnownWiFiNetworks();
	[[nodiscard]] std::vector<WiFiNetwork> scanWiFiNetworks();

	/// Connect to a known network by SSID. Returns the outcome.
	[[nodiscard]] ConnectResult connect(std::string_view ssid);

	/// Join a network with its password, or, for an open network, an empty one. Returns the outcome.
	[[nodiscard]] ConnectResult connect(std::string_view ssid, std::string_view password);

	[[nodiscard]] bool isNetworkKnown(std::string_view ssid);

	void disconnect();
	void reconnect();
	void forgetNetwork(std::string_view ssid);

	/// Forget every network the screen has joined, as erasing every setting does.
	void forgetAllNetworks();

	/// A wpa_supplicant command as the log may show it: without the value a SET_NETWORK gives, as it can be a password.
	[[nodiscard]] std::string commandToLog(std::string_view command);
} // namespace NetworkHelper
