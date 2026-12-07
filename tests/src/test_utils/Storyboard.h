/*
 * Storyboard.h
 *
 * An animated picture of the UI being used, for the docs, filmed as a test uses the screen. The UI's time runs a frame
 * (FRAME) at a time, so what moves (a dialog opening, a page sliding in, a list scrolling) moves in the picture too, and
 * a finger, a ring over the screen, glides to what is touched, presses it and lets go, or drags it.
 *
 * Only filmed when the environment variable DUETSCREEN_SHOWCASE names a folder: then each frame that differs from the
 * one before is written to <folder>/<name>/NNNN.png, and how long each shows to <folder>/<name>/frames.json, for
 * scripts/generate_gifs.py to make docs/images/showcase/<name>.gif of. Otherwise the UI runs just the same, unfilmed,
 * so the test that tells the story checks it as any other test does.
 */

#pragma once

#include "lvgl/lvgl.h"
#include "test_utils/Touch.h"
#include "test_utils/utils.h"
#include <chrono>
#include <cstddef>
#include <filesystem>
#include <string>
#include <utility>
#include <vector>

class Storyboard
{
  public:
	/** How long a frame of the UI's time is: 25 frames a second */
	static constexpr std::chrono::milliseconds FRAME{40};

	/** The storyboard `name`; if filmed, its folder is emptied first */
	explicit Storyboard(std::string name);

	/** Removes the finger; if filmed, writes how long each frame shows */
	~Storyboard();

	Storyboard(const Storyboard&) = delete;
	Storyboard& operator=(const Storyboard&) = delete;

	/** Whether storyboards are filmed: DUETSCREEN_SHOWCASE names the folder they go in */
	static bool filmed();

	/** Run the UI's time for `time`, a frame at a time, filming each */
	void play(std::chrono::milliseconds time);

	/**
	 * Run the UI's time, a frame at a time, filming each, until the screen is still (if filmed) or for `longest` at
	 * most: what a tap set moving, played out without filming it standing still
	 */
	void playUntilStill(std::chrono::milliseconds longest);

	/** Show the screen as it is for `time` more: the last frame, for longer */
	void hold(std::chrono::milliseconds time);

	/** Glide the finger to `point`, filming its way there; the first time, it appears there */
	void moveFinger(lv_point_t point);

	/** Glide the finger to `point` and tap it: pressed, then let go */
	void tap(lv_point_t point);

	/** Glide the finger to `from`, press, drag to `to`, the finger and what it drags filmed on the way, and let go */
	void drag(lv_point_t from, lv_point_t to);

	/**
	 * Glide the finger to `from`, press, and flick towards `to`, letting go at speed: what it scrolls is thrown on,
	 * filmed until it stops
	 */
	void flick(lv_point_t from, lv_point_t to);

  private:
	/** Run the UI's time on by a frame */
	static void runFrame();

	/**
	 * Film the screen as the next frame, shown for `time`; a frame like the last makes the last show longer
	 * @return whether the frame differed from the last (false if not filmed)
	 */
	bool film(std::chrono::milliseconds time);

	/** Press the finger at `from`, move it to `to` over `frames` frames, filming each, and let go as `ending` says */
	void touch(lv_point_t from, lv_point_t to, int frames, TestTouch::Ending ending);

	/** Put the finger at `point`, drawn pressed or not */
	void placeFinger(lv_point_t point, bool pressed);

	std::string m_name;							//!< The storyboard's folder, under DUETSCREEN_SHOWCASE
	std::filesystem::path m_folder;				//!< Where its frames go; empty if it isn't filmed
	lv_obj_t* m_finger = nullptr;				//!< The finger's ring, on the system layer, over everything
	bool m_fingerShown = false;					//!< Whether the finger has been anywhere yet
	lv_point_t m_fingerAt{0, 0};				//!< Where the finger is
	Picture m_last;								//!< The last frame filmed, to tell a frame like it
	std::vector<std::pair<std::string, int>> m_frames; //!< Each frame's file, and how long it shows in ms
};
