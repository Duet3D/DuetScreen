/*
 * test_network_helper.cpp
 *
 * What the log says of the commands sent to wpa_supplicant (src/utils/NetworkHelper.h).
 */

#include "utils/NetworkHelper.h"
#include <gtest/gtest.h>

TEST(NetworkHelper, ANetworksPasswordIsntLogged)
{
	EXPECT_EQ(NetworkHelper::commandToLog(R"(SET_NETWORK 0 psk "secret")"), "SET_NETWORK 0 psk ...");
	EXPECT_EQ(NetworkHelper::commandToLog(R"(SET_NETWORK 12 psk "with spaces in it")"), "SET_NETWORK 12 psk ...");
	EXPECT_EQ(NetworkHelper::commandToLog(R"(SET_NETWORK 0 sae_password "secret")"), "SET_NETWORK 0 sae_password ...")
		<< "nor one of another kind";
}

TEST(NetworkHelper, OtherCommandsAreLoggedWhole)
{
	for (const char* command :
		 {"", "STATUS", "ADD_NETWORK", "SELECT_NETWORK 3", "REMOVE_NETWORK all", "SET_NETWORK", "SET_NETWORK 0 psk"})
	{
		EXPECT_EQ(NetworkHelper::commandToLog(command), command);
	}
}
