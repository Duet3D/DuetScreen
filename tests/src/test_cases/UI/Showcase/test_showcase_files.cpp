/*
 * test_showcase_files.cpp
 *
 * The Files page: jobs, macros and USB drives, filmed for the showcase (test_utils/ShowcaseSuite.h).
 */

#if DUET_SIMULATOR

#  include "Comm/Connection.h"
#  include "Simulator/Simulator.h"
#  include "UI/Core/Model.h"
#  include "UI/Xml/Data/PrinterModel.h"
#  include "test_utils/Dialogs.h"
#  include "test_utils/ShowcaseSuite.h"
#  include "utils/UpgradeHelper.h"
#  include <chrono>
#  include <filesystem>
#  include <fmt/format.h>
#  include <fstream>
#  include <gtest/gtest.h>
#  include <string>
#  include <thread>

/** The Files page: jobs, macros and USB drives */
class TestShowcaseFiles : public ShowcaseSuite
{
  protected:
	/** The Files page's tabs, in files.xml's order */
	static constexpr size_t MACROS = 0;
	static constexpr size_t JOBS = 1;
	static constexpr size_t USB = 2;

	/** Open the Files page on tab `tab`, as the user does */
	void openTab(size_t tab)
	{
		tap(sidebarButton("files"));
		if (tab != MACROS)
		{
			tap(tabButton("files", tab));
		}
	}
};

/** A file on a USB drive plugged into the screen, uploaded to the printer with its progress shown */
TEST_F(TestShowcaseFiles, UploadFromAUsbDrive)
{
	story("usb_upload");
	const std::filesystem::path drive = plugInUsbDrive();
	std::string contents;
	for (int i = 0; contents.size() < 40 * 1024; i++)
	{
		contents += fmt::format("G1 X{:d} Y{:d}\n", i % 200, i % 150);
	}
	std::ofstream(drive / "gear.gcode") << contents;
	std::ofstream(drive / "bracket.gcode") << contents.substr(0, 1024);
	// Dated alike, so the pictures don't change from day to day
	for (const auto& entry : std::filesystem::directory_iterator(drive))
	{
		using namespace std::chrono;
		std::filesystem::last_write_time(entry.path(),
										 clock_cast<file_clock>(sys_days{2025y / March / 18} + 18h + 21min));
	}
	deliverModelEvents(); // The drive plugged in

	openTab(USB);
	tap(lv_obj_get_parent(
		labelWithText(in("files_usb", "rows") ? in("files_usb", "rows") : in("files_usb", "tiles"), "gear.gcode")));
	ASSERT_NE(TestDialogs::shownNamed("usb_dialog"), nullptr);
	press(TestDialogs::find("upload"));

	// Read through on a thread of its own, then sent a piece at a time, a frame filmed after each. Given 30 s, as the
	// thread is slower while every storyboard is filmed at once
	const auto giveUp = std::chrono::steady_clock::now() + std::chrono::seconds(30);
	while (TestDialogs::text("upload_text") != "gear.gcode is now in Jobs" && std::chrono::steady_clock::now() < giveUp)
	{
		std::this_thread::sleep_for(std::chrono::milliseconds(1));
		Comm::Connection::get().process();
		Sim::Simulator::get().process();
		Comm::Connection::get().process();
		deliverModelEvents();
		m_board->play(Storyboard::FRAME);
	}
	settle();
	EXPECT_EQ(TestDialogs::text("upload_text"), "gear.gcode is now in Jobs");
	hold(std::chrono::milliseconds(3000));
}

/**
 * A release's update on a USB drive, checked and installed from the drive's files. A drive with both of a release's
 * updates: DuetScreen.tar.gz, for the system on the microSD card, and nand_update.tar.gz, for the internal flash. It
 * ends as a screen does before it restarts: the simulation says it succeeded instead, which isn't filmed.
 */
TEST_F(TestShowcaseFiles, InstallAnUpdateFromAUsbDrive)
{
	story("usb_update");
	const std::filesystem::path drive = plugInUsbDrive();
	writeArchive(drive / "DuetScreen.tar.gz",
				 {{"pre-update", "#!/bin/sh\n"}, {"post-update", "#!/bin/sh\n"}, {"usr/bin/DuetScreen", "elf"}});
	writeArchive(drive / "nand_update.tar.gz",
				 {{"zImage", "kernel"}, {"rootfs.ubi", "ubi"}, {"post-update", "#!/bin/sh\n"}});
	// Dated alike, so the pictures don't change from day to day
	for (const auto& entry : std::filesystem::directory_iterator(drive))
	{
		using namespace std::chrono;
		std::filesystem::last_write_time(entry.path(),
										 clock_cast<file_clock>(sys_days{2025y / March / 18} + 18h + 21min));
	}
	deliverModelEvents(); // The drive plugged in

	bool updated = false;
	Model::get().addEventListener<EventType::UpdateResult>([&updated](const UpgradeHelper::UpgradeInfo&)
														   { updated = true; });

	openTab(USB);
	tap(lv_obj_get_parent(labelWithText(in("files_usb", "rows") ? in("files_usb", "rows") : in("files_usb", "tiles"),
										"DuetScreen.tar.gz")));
	ASSERT_NE(TestDialogs::shownNamed("usb_dialog"), nullptr);
	// Checked on a thread of its own, quicker than a frame
	waitUnfilmed([] { return !lv_obj_has_state(TestDialogs::find("install"), LV_STATE_DISABLED); });
	settle();
	EXPECT_EQ(TestDialogs::text("update_text"), "An update for this screen: installing it restarts the screen.");
	hold(std::chrono::milliseconds(1500));

	tap(TestDialogs::find("install"));
	ASSERT_NE(TestDialogs::shownNamed("usb_install_dialog"), nullptr);
	end();

	m_board.reset(); // What the simulation does next isn't filmed
	waitUnfilmed([&updated] { return updated; });
	EXPECT_TRUE(updated);
	EXPECT_TRUE(std::filesystem::exists(drive / "upgraded"));
}

/** The jobs: shown as tiles or a list, sorted by date, searched for by name, and one opened to start */
TEST_F(TestShowcaseFiles, BrowseAndSearchJobs)
{
	story("files");
	openTab(JOBS);
	tap(in("files_jobs", "tiles_mode"));
	tap(in("files_jobs", "list_mode"));
	tap(lv_obj_find_by_name(in("files_jobs", "sort"), "option_1")); // By date
	tap(in("files_jobs", "search"));
	type("cube");
	hold(std::chrono::milliseconds(700));
	tap(labelled(in("files_jobs", "rows"), "calibration cube.gcode"));
	ASSERT_NE(TestDialogs::shownNamed("file_dialog"), nullptr);
	hold(std::chrono::milliseconds(1000));
	tap(TestDialogs::find("cancel"));
	end();
}

/** A macro run from the Files page */
TEST_F(TestShowcaseFiles, RunAMacro)
{
	story("macros");
	openTab(MACROS);
	tap(labelled(in("files_macros", "rows"), "Clean nozzle.g"));
	ASSERT_NE(TestDialogs::shownNamed("file_dialog"), nullptr);
	tap(TestDialogs::find("ok"));
	wait(std::chrono::seconds(3), 10);
	end();
}

#endif
