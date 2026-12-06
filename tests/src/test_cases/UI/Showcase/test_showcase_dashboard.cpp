/*
 * test_showcase_dashboard.cpp
 *
 * The dashboard: customising it and saving layouts, starting and following a job and its controls, the printer's
 * questions, and the E-stop, filmed for the showcase (test_utils/ShowcaseSuite.h).
 */

#if DUET_SIMULATOR

#  include "Simulator/Simulator.h"
#  include "UI/Widgets/Layout/DsLayout.h"
#  include "UI/Xml/Data/PrinterModel.h"
#  include "UI/Xml/Layout/LayoutEditor.h"
#  include "test_utils/Dialogs.h"
#  include "test_utils/ShowcaseSuite.h"
#  include "test_utils/Touch.h"
#  include <chrono>
#  include <gtest/gtest.h>
#  include <string>
#  include <utility>

/** The dashboard: customising it and saving layouts, a job and its controls, the printer's questions, the E-stop */
class TestShowcaseDashboard : public ShowcaseSuite
{
  protected:
	/** Open Settings > Display and start customising, as its Customise layout button does */
	void startCustomising()
	{
		tap(sidebarButton("settings"));
		tap(tabButton("settings", 1)); // Display
		lv_obj_t* customise = lv_obj_find_by_name(in("settings", "customise"), "button");
		scrollTo(customise);
		tap(customise);
		ASSERT_TRUE(UI::Xml::LayoutEditor::get().isEditing());
	}

	/** The resize handle `handle` (handle_s, handle_e, ...) of the placed widget `id` on the dashboard, once selected
	 */
	static lv_obj_t* handleOf(const std::string& id, const char* handle)
	{
		lv_obj_t* widget = placed("dashboard", id.c_str());
		lv_obj_t* overlay =
			widget != nullptr ? lv_obj_find_by_name(lv_obj_get_parent(widget), "customise_overlay") : nullptr;
		return overlay != nullptr ? lv_obj_find_by_name(overlay, handle) : nullptr;
	}

	/** The dashboard's area, on the screen, that its layout places widgets in */
	static lv_area_t dashboardArea()
	{
		lv_area_t area;
		lv_obj_get_content_coords(UI::Xml::DsLayout::find("dashboard")->getContainer(), &area);
		return area;
	}

	/** Start printing benchy.gcode from the dashboard's job widget, as the user does */
	void startBenchy()
	{
		tap(labelled(in("dashboard", "job"), "benchy.gcode"));
		ASSERT_NE(TestDialogs::shownNamed("file_dialog"), nullptr);
		tap(TestDialogs::find("ok"));
	}
};

/**
 * Customising the dashboard of a tool changer: the temperature graph removed, the tools given its room and then
 * narrowed, arranging themselves for the room they have, and heater gauges from the widget pool put beside them
 */
TEST_F(TestShowcaseDashboard, CustomiseTheDashboard)
{
	connectSimulator(Sim::presets()[2].make()); // The tool changer: four tools, a bed and a chamber
	settle();
	settle();
	warmUp();
	story("customise");
	startCustomising();
	const lv_area_t area = dashboardArea();

	tap(placed("dashboard", "temperature_graph"));
	tap(toolbarButton("remove"));
	ASSERT_EQ(placed("dashboard", "temperature_graph"), nullptr);

	// The tools stretched down over the graph's room, then narrowed to half: they arrange themselves to fit
	tap(placed("dashboard", "tools"));
	drag(middleOf(handleOf("tools", "handle_s")), {area.x1 + 274, area.y1 + 561});
	hold(std::chrono::milliseconds(700));
	const lv_point_t edge = middleOf(handleOf("tools", "handle_e"));
	drag(edge, {area.x1 + 270, edge.y});
	hold(std::chrono::milliseconds(700));

	// Heater gauges, from the widget pool, in the room left beside them
	tap(lv_point_t{area.x1 + 410, area.y1 + 140});
	tap(lv_obj_find_by_name(UI::Xml::DsLayout::find("dashboard")->getContainer(), "customise_place"));
	lv_obj_t* gauges = labelWithText(lv_obj_find_by_name(lv_screen_active(), "catalogue_dialog"), "Heater gauges");
	ASSERT_NE(gauges, nullptr);
	scrollTo(gauges);
	tap(lv_obj_get_parent(gauges));
	const std::string added = UI::Xml::LayoutEditor::get().selection().item;
	ASSERT_NE(placed("dashboard", added.c_str()), nullptr);
	drag(middleOf(placed("dashboard", added.c_str())), {area.x1 + 275 + 136, area.y1 + 138});
	drag(middleOf(handleOf(added, "handle_s")), {middleOf(handleOf(added, "handle_s")).x, area.y1 + 561});

	tap(toolbarButton("done"));
	EXPECT_FALSE(UI::Xml::LayoutEditor::get().isEditing());
	end();
}

/** Starting a print from the dashboard, and following it as the printer heats and prints */
TEST_F(TestShowcaseDashboard, StartAPrint)
{
	story("start_print");
	tap(lv_obj_get_parent(labelWithText(in("dashboard", "job"), "benchy.gcode")));
	ASSERT_NE(TestDialogs::shownNamed("file_dialog"), nullptr);
	// Straight into a time-lapse: the job's status slides in as the printer heats, then 20 minutes of printing
	press(middleOf(TestDialogs::find("ok")));
	for (const auto time : {std::chrono::seconds(30), std::chrono::seconds(240), std::chrono::seconds(900)})
	{
		wait(time);
	}
	hold(std::chrono::milliseconds(3000));
	EXPECT_EQ(UI::Xml::PrinterModel::root().at("state.status").text(), "processing");
}

/**
 * Layouts saved under a name, while customising: the dashboard without its graph saved, put back as it was, then loaded
 * again
 */
TEST_F(TestShowcaseDashboard, SaveAndLoadLayouts)
{
	startCustomising();
	story("customise_layouts");
	tap(placed("dashboard", "temperature_graph"));
	tap(toolbarButton("remove"));

	tap(toolbarButton("save"));
	lv_obj_t* save = TestDialogs::shownNamed("save_dialog");
	ASSERT_NE(save, nullptr);
	tap(lv_obj_find_by_name(save, "name"));
	type("Workshop");
	tap(TestDialogs::find("ok"));

	tap(toolbarButton("reset"));
	if (TestDialogs::find("yes") != nullptr) // Confirm before acting is on
	{
		tap(TestDialogs::find("yes"));
	}
	ASSERT_NE(placed("dashboard", "temperature_graph"), nullptr);

	tap(toolbarButton("load"));
	tap(partBeside(labelWithText(TestDialogs::shownNamed("load_dialog"), "Workshop"), "load"));
	if (TestDialogs::find("yes") != nullptr)
	{
		tap(TestDialogs::find("yes"));
	}
	EXPECT_EQ(placed("dashboard", "temperature_graph"), nullptr);
	tap(toolbarButton("done"));
	end();
}

/**
 * What the job status offers while printing: the speed factor, babystepping, pausing, resuming, and cancelling once
 * paused
 */
TEST_F(TestShowcaseDashboard, ControlAJob)
{
	startBenchy();
	wait(std::chrono::seconds(300));
	story("job_controls");
	tap(in("dashboard_job_status", "speed_override"));
	tap(labelled(TestDialogs::shown(), "125%"));
	closeDialog();

	tap(in("dashboard_job_status", "z_offset_override"));
	for (int nudge = 0; nudge < 2; nudge++)
	{
		tap(TestDialogs::find("increment"));
	}
	closeDialog();

	tap(in("dashboard_job_status", "pause"));
	wait(std::chrono::seconds(10), 12);
	EXPECT_EQ(UI::Xml::PrinterModel::root().at("state.status").text(), "paused");
	tap(in("dashboard_job_status", "resume"));
	wait(std::chrono::seconds(20), 12);

	// Cancelled once paused again: it asks first
	tap(in("dashboard_job_status", "pause"));
	wait(std::chrono::seconds(10), 12);
	tap(in("dashboard_job_status", "cancel"));
	tap(TestDialogs::find("yes"));
	wait(std::chrono::seconds(5), 12);
	end();
}

/** The printer asking (M291): one of a few choices, then a number on its own number pad */
TEST_F(TestShowcaseDashboard, AnswerThePrinter)
{
	story("alerts");
	sendToSimulator(R"(M291 R"Filament" P"Which filament is loaded?" S4 K{"PLA","PETG","ABS"})");
	settle();
	hold(std::chrono::milliseconds(800));
	tap(labelled(lv_obj_find_by_name(TestDialogs::host().root(), "choices"), "PETG"));

	sendToSimulator(R"(M291 R"First layer" P"First layer height, in mm" S6 L0.1 H0.4 F0.2)");
	settle();
	hold(std::chrono::milliseconds(800));
	typeOnPad("0.25"); // Typed over the 0.2 offered
	tap(TestDialogs::find("ok"));
	end();
}

/** The E-stop: tapped, it says to drag it; dragged all the way, the printer stops */
TEST_F(TestShowcaseDashboard, EmergencyStop)
{
	warmUp();
	story("estop");
	lv_obj_t* estop = sidebarButton("estop");
	tap(estop);
	tap(lv_obj_find_by_name(in("notifications", "response"), "close"));
	const lv_point_t middle = middleOf(estop);
	drag(middle, {middle.x + 160, middle.y - 140});
	wait(std::chrono::seconds(3), 12);
	end();
}

/**
 * A G-code button added to the status bar from the widget pool, while customising, and labelled in its settings; then
 * tapped: the printer homes, as Move shows
 */
TEST_F(TestShowcaseDashboard, AddAButton)
{
	startCustomising();
	story("customise_buttons");
	tap(UI::Xml::DsLayout::find("status_bar")->getContainer());
	tap(toolbarButton("add"));
	tap(labelled(lv_obj_find_by_name(lv_screen_active(), "catalogue_dialog"), "G-code button"));
	const std::string added = UI::Xml::LayoutEditor::get().selection().item;

	// Its label, typed in its settings over the G-code it sends
	tap(toolbarButton("configure"));
	lv_obj_t* settings = TestDialogs::shownNamed("settings_dialog");
	ASSERT_NE(settings, nullptr);
	// Tapped at its right end, so the cursor is after what it holds
	lv_obj_t* label = lv_obj_find_by_name(lv_obj_get_child(lv_obj_find_by_name(settings, "list"), 0), "text");
	ASSERT_NE(label, nullptr);
	lv_area_t box;
	lv_obj_get_coords(label, &box);
	tap(lv_point_t{box.x2 - 12, (box.y1 + box.y2) / 2});
	for (int key = 0; key < 3; key++) // "G28"
	{
		typeKey(LV_SYMBOL_BACKSPACE);
	}
	type("Home");
	ASSERT_STREQ(lv_textarea_get_text(label), "Home");
	tap(TestDialogs::find("done"));
	tap(toolbarButton("done"));
	ASSERT_NE(placed("status_bar", added.c_str()), nullptr);

	tap(sidebarButton("control")); // Homed

	tap(placed("status_bar", added.c_str())); // G28
	if (TestDialogs::shownNamed("dialog_question") != nullptr)
	{
		tap(TestDialogs::find("yes"));
	}
	wait(std::chrono::seconds(10), 20);
	end();
}

#endif
