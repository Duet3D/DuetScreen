/*
 * test_showcase_tour.cpp
 *
 * A tour of the screen, filmed for the showcase (test_utils/ShowcaseSuite.h): every page and its tabs, in turn, while a
 * job prints, for the top of the README.
 */

#if DUET_SIMULATOR

#  include "test_utils/ShowcaseSuite.h"
#  include <chrono>
#  include <gtest/gtest.h>

/** A tour of the screen */
class TestShowcaseTour : public ShowcaseSuite
{
  protected:
	/** Tap `obj`, and show the page it opens long enough to be seen */
	void visit(lv_obj_t* obj)
	{
		tap(obj);
		hold(std::chrono::milliseconds(800));
	}
};

/**
 * Every page in turn while a job prints: the dashboard, each of Control's tabs, the Files page's macros and USB drive,
 * the console, and Settings' categories, then home
 */
TEST_F(TestShowcaseTour, EveryPage)
{
	// Before filming: a mesh in use, a reply in the console, and a job printing, so every page has something to show
	sendToSimulator(R"(G29 S1 P"warped.csv")");
	tap(sidebarButton("console"));
	tap(in("console", "input"));
	type("M115");
	tap(in("console", "enter"));
	tap(sidebarButton("home"));
	printing(std::chrono::seconds(600));
	story("tour");
	hold(std::chrono::milliseconds(1500)); // The dashboard, following the job

	visit(sidebarButton("control"));		  // Move
	for (const size_t tab : {1u, 2u, 3u, 4u}) // Tools, Bed, Objects, Fans
	{
		visit(tabButton("control", tab));
	}

	visit(sidebarButton("files")); // Macros
	visit(tabButton("files", 2));  // USB drive: jobs can't be started while one prints, so Jobs is passed over

	visit(sidebarButton("console"));

	visit(sidebarButton("settings"));		  // General
	for (const size_t tab : {1u, 2u, 3u, 4u}) // Display, Notifications, Connection, System
	{
		visit(tabButton("settings", tab));
	}

	visit(sidebarButton("home"));
	end();
}

#endif
