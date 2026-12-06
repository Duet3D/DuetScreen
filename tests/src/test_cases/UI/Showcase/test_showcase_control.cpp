/*
 * test_showcase_control.cpp
 *
 * The Control page: moving, temperatures, tools, fans, the bed mesh and objects, filmed for the showcase
 * (test_utils/ShowcaseSuite.h).
 */

#if DUET_SIMULATOR

#  include "Simulator/Simulator.h"
#  include "UI/Xml/Data/PrinterModel.h"
#  include "test_utils/Dialogs.h"
#  include "test_utils/ShowcaseSuite.h"
#  include <chrono>
#  include <gtest/gtest.h>

/** The Control page: moving, temperatures, tools, fans, the bed mesh and objects */
class TestShowcaseControl : public ShowcaseSuite
{
  protected:
	/** The Control page's tabs, in control.xml's order (a tab the machine has no part for is hidden, but keeps its
	 * place) */
	static constexpr size_t MOVE = 0;
	static constexpr size_t TOOLS = 1;
	static constexpr size_t BED = 2;
	static constexpr size_t OBJECTS = 3;
	static constexpr size_t FANS = 4;

	/** Open the Control page on tab `tab`, as the user does */
	void openTab(size_t tab)
	{
		tap(sidebarButton("control"));
		if (tab != MOVE)
		{
			tap(tabButton("control", tab));
		}
	}

	/** Answer yes to the question shown, if one is (Confirm before acting is on) */
	void confirm()
	{
		if (TestDialogs::shownNamed("dialog_question") != nullptr)
		{
			tap(TestDialogs::find("yes"));
		}
	}
};

/** Homing, jogging, and an axis' own dialog, on the Move tab */
TEST_F(TestShowcaseControl, MoveTheAxes)
{
	story("move");
	tap(sidebarButton("control"));
	tap(in("move", "home_all"));
	confirm();
	wait(std::chrono::seconds(10));
	for (const char* arrow : {"x_right", "x_right", "y_up"})
	{
		tap(in("move", arrow));
		wait(std::chrono::seconds(1), 8);
	}
	tap(lv_obj_get_child(lv_obj_find_by_name(in("move", "positions"), "list"), 2)); // Z
	ASSERT_NE(TestDialogs::shown(), nullptr);
	typeOnPad("5");
	tap(TestDialogs::find("ok"));
	wait(std::chrono::seconds(5));
	hold(std::chrono::milliseconds(3000));
}

/** Setting a heater's temperature from the Tools tab, by its material, and watching it heat */
TEST_F(TestShowcaseControl, SetATemperature)
{
	story("temperature");
	sendToSimulator("T0");
	wait(std::chrono::seconds(2));
	openTab(TOOLS);
	tap(in("tools", "active"));
	ASSERT_NE(TestDialogs::shown(), nullptr);
	tap(labelled(TestDialogs::shown(), "PETG"));
	if (TestDialogs::shown() != nullptr)
	{
		tap(TestDialogs::find("ok"));
	}
	wait(std::chrono::seconds(45), 50); // Heating, as a time-lapse
	hold(std::chrono::milliseconds(3000));
}

/** Extruding and retracting from the Tools tab, and loading a filament, which asks first */
TEST_F(TestShowcaseControl, ExtrudeAndLoadFilament)
{
	warmUp();
	story("tools");
	openTab(TOOLS);
	tap(labelled(in("tools", "amounts"), "10"));
	tap(in("tools", "extrude"));
	wait(std::chrono::seconds(3), 10);
	tap(in("tools", "retract"));
	wait(std::chrono::seconds(3), 10);

	tap(in("tools", "choose")); // The tool's filament
	tap(labelled(TestDialogs::shown(), "PETG"));
	confirm();
	wait(std::chrono::seconds(20), 20);
	end();
}

/** A CNC's spindle, from the Tools tab: its tool selected, a speed chosen, started, stopped, and run the other way */
TEST_F(TestShowcaseControl, RunASpindle)
{
	connectSimulator(Sim::presets()[3].make()); // The CNC
	settle();
	settle();
	story("spindle");
	openTab(TOOLS);
	tap(in("tools", "select")); // The spindle's tool
	wait(std::chrono::seconds(1), 5);
	tap(lv_obj_get_child(in("tools", "presets"), 2));
	tap(in("tools", "start"));
	confirm();
	wait(std::chrono::seconds(4), 16);
	tap(in("tools", "stop"));
	confirm();
	wait(std::chrono::seconds(2), 10);
	tap(in("tools", "reverse"));
	tap(in("tools", "start"));
	confirm();
	wait(std::chrono::seconds(4), 16);
	end();
}

/** The part cooling fan, set by dragging its slider, then off and full */
TEST_F(TestShowcaseControl, SetAFan)
{
	story("fans");
	openTab(FANS);
	slide(in("fans", "slider"), 0.6);
	tap(in("fans", "off")); // Off and Max share a place: whichever the fan isn't at shows
	tap(in("fans", "max"));
	end();
}

/**
 * The bed probed for a mesh, which is then picked from those saved to show it with its statistics (the tab shows the
 * mesh in use when opened, not one probed while it is open), then another saved mesh shown and loaded
 */
TEST_F(TestShowcaseControl, ProbeTheBed)
{
	sendToSimulator("G28");
	wait(std::chrono::seconds(10));
	story("bed_mesh");
	openTab(BED);
	tap(in("heightmap", "mesh_bed_level"));
	confirm();
	wait(std::chrono::seconds(20), 25);

	tap(in("heightmap", "choice")); // The meshes saved
	tap(labelled(TestDialogs::choiceList(), "heightmap.csv"));
	hold(std::chrono::milliseconds(1500));
	tap(in("heightmap", "choice"));
	tap(labelled(TestDialogs::choiceList(), "warped.csv"));
	tap(in("heightmap", "load"));
	wait(std::chrono::seconds(2), 10);
	end();
}

/** Objects cancelled while printing: one chosen in the list, another on the bed */
TEST_F(TestShowcaseControl, CancelObjects)
{
	printing(std::chrono::seconds(600));
	story("objects");
	openTab(OBJECTS);
	lv_obj_t* list = lv_obj_find_by_name(in("object_cancel", "objects_group"), "list");
	ASSERT_NE(list, nullptr);
	tap(lv_obj_get_child(list, 1)); // Part 2
	tap(in("object_cancel", "cancel"));
	confirm();
	wait(std::chrono::seconds(10), 10);

	lv_obj_t* shapes = in("object_cancel", "objects");
	ASSERT_NE(shapes, nullptr);
	tap(lv_obj_get_child(shapes, 2)); // Part 3
	tap(in("object_cancel", "cancel"));
	confirm();
	wait(std::chrono::seconds(10), 10);
	end();
}

#endif
