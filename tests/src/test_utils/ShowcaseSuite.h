/*
 * ShowcaseSuite.h
 *
 * What the showcase's storyboards (tests/src/test_cases/UI/Showcase/) share: the home screen, as the application shows
 * it, connected to the simulated Duet, with the UI's animations on, and a finger to use it with, filmed as a storyboard
 * (Storyboard.h). Each touch is filmed as it is made; what it set moving is played out. What a test does before it
 * starts its storyboard (story()) isn't filmed, such as starting a job to show. Run as any other test, nothing is filmed
 * and each storyboard checks that its story works; scripts/generate_gifs.py films them and makes the GIFs.
 */

#pragma once

#if DUET_SIMULATOR

#  include "UI/Xml/View/XmlView.h"
#  include "test_utils/Storyboard.h"
#  include "test_utils/UiTestSuite.h"
#  include <chrono>
#  include <filesystem>
#  include <functional>
#  include <memory>
#  include <string_view>

class ShowcaseSuite : public UiTestSuite
{
  protected:
	/** How far the finger moves before what it touches scrolls, in pixels: the pointer is set to it */
	static constexpr int32_t SCROLL_LIMIT = 10;

	/** The home screen, connected to the simulated Duet; customising saves in a user bundle folder of the test's own */
	ShowcaseSuite();

	/** Ends the storyboard, lets go of the screen, and removes the user bundle folder */
	~ShowcaseSuite() override;

	/** Start filming the storyboard `name` */
	void story(const char* name);

	// The printer and the UI's time

	/** Let the simulated Duet answer, the views hear of it, and the UI's time run (half a second) until it is still */
	void settle();

	/**
	 * Let `time` pass for the simulated Duet (heating, moving, printing), in `frames` steps each filmed as a frame, the
	 * temperature graph sampling every second as the screen does. It ends on the last step, so waits one after another
	 * film as one time-lapse.
	 */
	void wait(std::chrono::seconds time, int frames = 25);

	/**
	 * Wait, for 5 s at most, until `done`, while a thread of the screen's works (a WiFi scan); the UI's timers run, but
	 * nothing is filmed, so the GIF goes straight to what was waited for
	 */
	void waitUnfilmed(const std::function<bool()>& done);

	/** Heat the hot end and the bed for a minute */
	void warmUp();

	/** Start printing the simulated Duet's benchy.gcode, and let it heat and print for `time` */
	void printing(std::chrono::seconds time = std::chrono::seconds(600));

	/** Show the screen as it is for `time`, so what a step did can be seen */
	void hold(std::chrono::milliseconds time = std::chrono::milliseconds(300));

	/** Hold the last frame long enough for the end to be seen */
	void end() { hold(std::chrono::milliseconds(3000)); }

	// The finger

	/** The middle of `obj` on the screen; throws if there is no `obj` */
	static lv_point_t middleOf(lv_obj_t* obj);

	/** Tap `obj` in its middle, settle, and hold the result; throws if there is no `obj` to tap */
	void tap(lv_obj_t* obj);

	/** Tap `point`, settle, and hold the result */
	void tap(lv_point_t point);

	/** Tap `obj`, without settling: for what the tap starts that the test follows (an upload); throws if there's none */
	void press(lv_obj_t* obj);

	/** Tap `point`, without settling */
	void press(lv_point_t point);

	/** Drag from `from` to `to`, settle, and hold the result */
	void drag(lv_point_t from, lv_point_t to);

	/**
	 * Drag the knob of `slider` (a <ds_slider> or <ds_hue_slider>) from where it is to `to` of the way along its track
	 * (0 to 1); throws if there is no `slider`
	 */
	void slide(lv_obj_t* slider, double to);

	/**
	 * Scroll `obj` into view as the user does, on the nearest list around it that scrolls: flicked while it is far off,
	 * then swiped, the list following the finger, until `obj` shows
	 */
	void scrollTo(lv_obj_t* obj);

	/** Type `text` on the keyboard shown, a key at a time, switching between its small letters and capitals */
	void type(std::string_view text);

	/** Tap the key whose text is `key` on the keyboard shown, such as LV_SYMBOL_BACKSPACE, switching as type() does */
	void typeKey(std::string_view key);

	/** Type `keys` on the number pad shown, a key at a time ('-' is the sign key) */
	void typeOnPad(std::string_view keys);

	/** Tap the close button in the header of the dialog shown */
	void closeDialog();

	// Finding what to touch

	/** The widget called `name` in the view registered as `view`, or nullptr; throws if there is no such view */
	static lv_obj_t* in(std::string_view view, const char* name);

	/** The sidebar's button for page `page` */
	static lv_obj_t* sidebarButton(const char* page);

	/** The button of tab `index` of the tabs called `tabs` in view `view` */
	static lv_obj_t* tabButton(std::string_view view, size_t index);

	/** The placed widget `id` in the layout of `slot`, or nullptr */
	static lv_obj_t* placed(const char* slot, const char* id);

	/** The customising toolbar's button called `name` */
	static lv_obj_t* toolbarButton(const char* name);

	/** The label in `root` showing `text`, or nullptr */
	static lv_obj_t* labelWithText(lv_obj_t* root, std::string_view text);

	/** What shows the label `text` in `root`: the label's parent, as a button's or a row's; throws if there is none */
	static lv_obj_t* labelled(lv_obj_t* root, std::string_view text);

	/**
	 * The widget called `name` in the nearest of the widgets `obj` is in that has one, such as a row's control beside
	 * its title; nullptr if none has
	 */
	static lv_obj_t* partBeside(lv_obj_t* obj, const char* name);

	std::filesystem::path m_userDir;		  //!< The user bundle folder customising saves in
	std::unique_ptr<UI::Xml::XmlView> m_home; //!< The home screen
	std::unique_ptr<Storyboard> m_board;	  //!< The storyboard being filmed
};

#endif
