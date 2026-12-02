/*
 * Debounced.h
 *
 * Calls a function once a burst of calls has settled: each call() waits again, and the function runs once, when
 * `quiet` has passed with no further call. For work too slow to do for each of many events that arrive together,
 * such as measuring a folder as each of hundreds of files' thumbnails is written into it. It runs on the UI thread
 * (an LVGL timer), and stops when it is destroyed, so a member can't outlive its owner.
 *
 *     Debounced m_measure{std::chrono::milliseconds(500), [this] { measure(); }};
 *     ...
 *     m_measure.call(); // measure() runs 500 ms after the last of these
 */

#pragma once

#include "lvgl.h"
#include <chrono>
#include <functional>

namespace UI
{
	class Debounced
	{
	  public:
		/** Run `callback` once `quiet` has passed after the last call() */
		Debounced(std::chrono::milliseconds quiet, std::function<void()> callback);

		/** Stop: a call waiting doesn't run */
		~Debounced();

		Debounced(const Debounced&) = delete;
		Debounced& operator=(const Debounced&) = delete;

		/** Run the callback once `quiet` has passed with no further call */
		void call();

	  private:
		/** Timer callback: the calls have settled */
		static void settled(lv_timer_t* timer);

		std::chrono::milliseconds m_quiet; // How long to wait after the last call
		std::function<void()> m_callback;  // What to run
		lv_timer_t* m_timer = nullptr;	   // Waits for the calls to settle; made by the first call()
	};
} // namespace UI
