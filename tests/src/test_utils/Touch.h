/*
 * Touch.h
 *
 * Touching the screen as the user does, for tests: through LVGL's test pointer, so a tap or a drag goes where the
 * finger would and reaches whatever is there, with its press, its movement and its release.
 */

#pragma once

#include "UI/Lvgl/LvObj.h"
#include "lvgl/lvgl.h"
#include <cmath>
#include <functional>

namespace TestTouch
{
	/** Let the pointer report where it is, and lay the screen out */
	inline void read()
	{
		UI_LOCK(); // as the screen's main loop reads it: threads of the screen's change the UI under it
		lv_indev_read(lv_test_indev_get_indev(LV_INDEV_TYPE_POINTER));
		lv_obj_update_layout(lv_screen_active());
	}

	/** The middle of `obj` on the screen */
	inline lv_point_t middleOf(lv_obj_t* obj)
	{
		lv_area_t area;
		lv_obj_get_coords(obj, &area);
		return {(area.x1 + area.x2) / 2, (area.y1 + area.y2) / 2};
	}

	/** How far along a movement of `steps` steps a finger is at `step`: slow, faster, then slow again */
	inline double easeInOut(int step, int steps)
	{
		const double t = static_cast<double>(step) / steps;
		return t * t * (3 - 2 * t);
	}

	/** How a drag ends */
	enum class Ending
	{
		Stop,  //!< Slowing to a stop before letting go, so what it scrolls stops where it is let go
		Flick, //!< Speeding up to the end and letting go at speed, so what it scrolls is thrown on
	};

	/**
	 * Touch `from`, drag to `to` in `steps` small steps, and let go; `onStep`, if given, is told where the finger is
	 * after each step (to film it). As a finger does, it starts slowly, and ends as `ending` says.
	 */
	inline void drag(lv_point_t from,
					 lv_point_t to,
					 int steps = 10,
					 const std::function<void(lv_point_t)>& onStep = nullptr,
					 Ending ending = Ending::Stop)
	{
		lv_test_mouse_move_to(from.x, from.y);
		lv_test_mouse_press();
		read();
		for (int step = 1; step <= steps; step++)
		{
			const double t = static_cast<double>(step) / steps;
			const double along = ending == Ending::Stop ? easeInOut(step, steps) : t * t;
			const lv_point_t at{from.x + static_cast<int32_t>(std::lround((to.x - from.x) * along)),
								from.y + static_cast<int32_t>(std::lround((to.y - from.y) * along))};
			lv_test_mouse_move_to(at.x, at.y);
			read();
			if (onStep)
			{
				onStep(at);
			}
		}
		lv_test_mouse_release();
		read();
	}

	/** Tap `point` */
	inline void tap(lv_point_t point)
	{
		drag(point, point);
	}
} // namespace TestTouch
