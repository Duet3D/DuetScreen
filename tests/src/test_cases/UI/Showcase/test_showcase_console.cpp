/*
 * test_showcase_console.cpp
 *
 * The console: G-code typed and sent, the printer's reply, and G-code found in the reference, filmed for the showcase
 * (test_utils/ShowcaseSuite.h).
 */

#if DUET_SIMULATOR

#  include "test_utils/Dialogs.h"
#  include "test_utils/ShowcaseSuite.h"
#  include <chrono>
#  include <gtest/gtest.h>

/** The console */
class TestShowcaseConsole : public ShowcaseSuite
{
};

/**
 * A G-code typed on the keyboard and sent, and the printer's reply; then one found in the G-code reference by what it
 * does, picked into the console, finished and sent
 */
TEST_F(TestShowcaseConsole, SendGcode)
{
	story("console");
	tap(sidebarButton("console"));
	tap(in("console", "input"));
	type("M115");
	tap(in("console", "enter"));
	wait(std::chrono::seconds(2), 10);
	hold(std::chrono::milliseconds(800));

	// The reference, opened on every G-code (it is searched for what the console's input holds, cleared first),
	// searched for the fans' codes, and the fan's speed picked from those it lists
	tap(in("console", "clear"));
	tap(in("console", "reference"));
	lv_obj_t* reference = TestDialogs::shownNamed("reference_dialog");
	ASSERT_NE(reference, nullptr);
	tap(lv_obj_find_by_name(reference, "search"));
	type("FAN");
	hold(std::chrono::milliseconds(800));
	tap(labelled(lv_obj_find_by_name(reference, "list"), "M106"));
	EXPECT_EQ(TestDialogs::shown(), nullptr);

	tap(in("console", "input"));
	type(" S0.5");
	tap(in("console", "enter"));
	wait(std::chrono::seconds(2), 10);
	end();
}

#endif
