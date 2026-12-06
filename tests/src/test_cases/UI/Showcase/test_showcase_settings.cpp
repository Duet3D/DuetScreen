/*
 * test_showcase_settings.cpp
 *
 * Settings: themes, light and dark, icons, the screen turned to portrait, the UI drawn larger, and joining a WiFi
 * network, filmed for the showcase (test_utils/ShowcaseSuite.h).
 */

#if DUET_SIMULATOR

#  include "test_utils/Dialogs.h"
#  include "test_utils/ShowcaseSuite.h"
#  include <chrono>
#  include <gtest/gtest.h>

/** Settings */
class TestShowcaseSettings : public ShowcaseSuite
{
  protected:
	/** Open Settings on its Display category */
	void openDisplay()
	{
		tap(sidebarButton("settings"));
		tap(tabButton("settings", 1));
	}

	/** Choose `option` for the setting whose row is `row` in Settings, from its list */
	void choose(const char* row, std::string_view option)
	{
		lv_obj_t* choice = lv_obj_find_by_name(in("settings", row), "choice");
		scrollTo(choice);
		tap(choice);
		tap(labelled(TestDialogs::choiceList(), option));
	}
};

/**
 * The look: a theme chosen, the theme's colours changed on the Colours page, then an icon set and font
 */
TEST_F(TestShowcaseSettings, ChangeTheLook)
{
	story("themes");
	openDisplay();
	choose("theme", "3D");
	// tap(lv_obj_find_by_name(in("settings", "dark_mode"), "switch"));
	hold(std::chrono::milliseconds(700));

	lv_obj_t* colours = lv_obj_find_by_name(in("settings_display", "colours"), "open");
	scrollTo(colours);
	tap(colours);
	slide(lv_obj_find_by_name(in("settings_colours", "primary_hue"), "slider"), 0.55);
	slide(lv_obj_find_by_name(in("settings_colours", "secondary_hue"), "slider"), 0.9);
	hold(std::chrono::milliseconds(700));
	tap(lv_obj_find_by_name(in("settings", "display_pages"), "back"));

	choose("icons", "Filled");
	choose("font", "GoogleSansCode");
	tap(sidebarButton("home"));
	end();
}

/**
 * The screen turned a quarter turn (Settings > Display > Rotation), then its pages used in portrait. Choosing the
 * rotation rotates LVGL's display, which LVGL's test display can't, so the storyboard starts as the screen turns: all
 * the UI sees of a rotation is the display's new resolution, which the test display is given.
 */
TEST_F(TestShowcaseSettings, TurnToPortrait)
{
	story("portrait");
	hold(std::chrono::milliseconds(1000));
	lv_display_set_resolution(nullptr, 600, 1024);
	settle();
	hold(std::chrono::milliseconds(1000));
	tap(sidebarButton("control"));
	tap(tabButton("control", 1)); // Tools
	tap(sidebarButton("files"));
	tap(tabButton("files", 1)); // Jobs
	tap(sidebarButton("home"));
	end();
}

/** The UI drawn larger: Settings > Display > Size, then the dashboard and Control at that size */
TEST_F(TestShowcaseSettings, MakeItLarger)
{
	story("large");
	openDisplay();
	choose("ui_size", "Large");
	settle();
	hold(std::chrono::milliseconds(1000));
	tap(sidebarButton("home"));
	tap(sidebarButton("control"));
	end();
}

/** A WiFi network joined from Settings > Connection: found by the scan, opened, its password typed if it needs one */
TEST_F(TestShowcaseSettings, JoinAWifiNetwork)
{
	story("wifi");
	tap(sidebarButton("settings"));
	tap(tabButton("settings", 3)); // Connection
	// The scan runs on a thread of its own
	lv_obj_t* networks = in("settings_wifi", "list");
	ASSERT_NE(networks, nullptr);
	waitUnfilmed([networks] { return lv_obj_get_child_count(networks) > 0; });
	ASSERT_GT(lv_obj_get_child_count(networks), 0u);
	hold(std::chrono::milliseconds(700));

	lv_obj_t* network = lv_obj_get_child(networks, -1);
	scrollTo(network);
	tap(network);
	ASSERT_NE(TestDialogs::shown(), nullptr);
	// A network the screen doesn't know asks for its password; one it knows joins as it is
	lv_obj_t* password = TestDialogs::find("password_input");
	if (password != nullptr && !lv_obj_has_flag(TestDialogs::find("password"), LV_OBJ_FLAG_HIDDEN))
	{
		tap(password);
		type("printer");
	}
	hold(std::chrono::milliseconds(700));
	tap(TestDialogs::find("join"));
	wait(std::chrono::seconds(2), 10);
	end();
}

#endif
