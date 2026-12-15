/*
 * test_refresh_highlight.cpp
 *
 * Highlighting the areas of the screen as they are redrawn (src/UI/Core/RefreshHighlight.h).
 */

#include "UI/Core/RefreshHighlight.h"
#include "test_utils/Touch.h"
#include "test_utils/UiTestSuite.h"
#include <algorithm>
#include <array>
#include <gtest/gtest.h>
#include <optional>
#include <vector>

namespace
{
	/** Longer than a highlight is shown for, in ms. */
	constexpr uint32_t LONG_ENOUGH = 2000;

	/** What the display shows: its pixels row by row, HOR_RES to a row. */
	using Pixels = std::vector<uint32_t>;

	/** Let @p ms milliseconds pass a frame at a time, running the timers that come due: the display's, which redraws
	 * it, too. */
	void pass(uint32_t ms)
	{
		constexpr uint32_t FRAME = 10;
		for (uint32_t passed = 0; passed < ms; passed += FRAME)
		{
			lv_tick_inc(FRAME);
			lv_timer_handler();
		}
	}

	/** What is on the display now, without redrawing any of it. */
	Pixels shown()
	{
		const lv_draw_buf_t* buffer = lv_display_get_buf_active(nullptr);
		Pixels pixels;
		pixels.reserve(size_t{HOR_RES} * VER_RES);
		for (uint32_t y = 0; y < VER_RES; y++)
		{
			const auto* row = reinterpret_cast<const uint32_t*>(buffer->data + size_t{y} * buffer->header.stride);
			std::transform(
				row, row + HOR_RES, std::back_inserter(pixels), [](uint32_t pixel) { return pixel & 0xFFFFFF; });
		}
		return pixels;
	}

	/** The pixel of @p pixels at @p x, @p y. */
	uint32_t at(const Pixels& pixels, int32_t x, int32_t y)
	{
		return pixels[static_cast<size_t>(y) * HOR_RES + static_cast<size_t>(x)];
	}

	/** The smallest area holding every pixel in which @p a and @p b differ, or nothing if they are the same. */
	std::optional<std::array<int32_t, 4>> differing(const Pixels& a, const Pixels& b)
	{
		std::optional<std::array<int32_t, 4>> area;
		for (int32_t y = 0; y < VER_RES; y++)
		{
			for (int32_t x = 0; x < HOR_RES; x++)
			{
				if (at(a, x, y) == at(b, x, y))
				{
					continue;
				}
				if (!area)
				{
					area = {x, y, x, y};
				}
				*area = {
					std::min((*area)[0], x), std::min((*area)[1], y), std::max((*area)[2], x), std::max((*area)[3], y)};
			}
		}
		return area;
	}
} // namespace

class TestRefreshHighlight : public UiTestSuite
{
  protected:
	TestRefreshHighlight()
	{
		box = lv_obj_create(screen.getRootPtr());
		lv_obj_remove_style_all(box);
		lv_obj_add_flag(box, LV_OBJ_FLAG_IGNORE_LAYOUT);
		lv_obj_set_pos(box, 200, 100);
		lv_obj_set_size(box, 120, 80);
		lv_obj_set_style_bg_opa(box, LV_OPA_COVER, 0);
		lv_obj_set_style_bg_color(box, lv_color_hex(0x808080), 0);
		pass(LONG_ENOUGH);
		before = shown();
	}

	/** Turn highlighting on, and wait for the highlight of that itself to go. */
	static void turnOn()
	{
		UI::RefreshHighlight::show(true);
		pass(LONG_ENOUGH);
	}

	lv_obj_t* box = nullptr;								  ///< What the tests redraw
	const std::array<int32_t, 4> boxArea{200, 100, 319, 179}; ///< Where it is: left, top, right and bottom
	Pixels before;											  ///< The display with nothing highlighted
};

TEST_F(TestRefreshHighlight, AnAreaIsHighlightedWhenItIsRedrawnAndThenShownAsItWas)
{
	turnOn();
	EXPECT_TRUE(UI::RefreshHighlight::isShown());
	EXPECT_EQ(differing(before, shown()), std::nullopt) << "nothing is redrawn, so nothing is highlighted";

	lv_obj_invalidate(box);
	pass(20);
	const Pixels highlighted = shown();
	EXPECT_EQ(differing(before, highlighted), std::optional(boxArea)) << "the area redrawn, and nothing else";
	EXPECT_NE(at(highlighted, 260, 140), at(before, 260, 140)) << "it is tinted, not only outlined";
	EXPECT_NE(at(highlighted, 200, 140), at(highlighted, 260, 140)) << "and outlined";

	pass(LONG_ENOUGH);
	EXPECT_EQ(differing(before, shown()), std::nullopt);
}

TEST_F(TestRefreshHighlight, RemovingAHighlightIsNotHighlighted)
{
	turnOn();
	lv_obj_invalidate(box);
	pass(LONG_ENOUGH);

	// Removing it redraws its area: were that highlighted too, the display would be redrawn for ever
	int renders = 0;
	lv_display_add_event_cb(
		lv_display_get_default(),
		[](lv_event_t* e) { (*static_cast<int*>(lv_event_get_user_data(e)))++; },
		LV_EVENT_RENDER_START,
		&renders);
	pass(LONG_ENOUGH);
	EXPECT_EQ(renders, 0);
	lv_obj_invalidate(box);
	pass(LONG_ENOUGH);
	EXPECT_EQ(renders, 2) << "drawn highlighted, then without";
}

TEST_F(TestRefreshHighlight, ASmallAreaRedrawnAllTheTimeDoesNotKeepALargeOneHighlighted)
{
	turnOn();
	lv_obj_invalidate(lv_screen_active());
	for (uint32_t passed = 0; passed < LONG_ENOUGH; passed += 10)
	{
		lv_obj_invalidate(box);
		pass(10);
	}
	EXPECT_EQ(differing(before, shown()), std::optional(boxArea));
}

TEST_F(TestRefreshHighlight, EachRefreshHasAnotherColour)
{
	turnOn();
	lv_obj_invalidate(box);
	pass(20);
	const uint32_t first = at(shown(), 200, 100);
	lv_obj_invalidate(box);
	pass(20);
	EXPECT_NE(at(shown(), 200, 100), first) << "so one that is redrawn all the time flickers";
}

TEST_F(TestRefreshHighlight, AreasRedrawnTogetherAreOneHighlight)
{
	turnOn();
	const lv_area_t inside{240, 120, 280, 160};
	lv_obj_invalidate_area(box, &inside);
	lv_obj_invalidate(box);
	pass(20);
	const Pixels highlighted = shown();
	EXPECT_EQ(at(highlighted, 240, 140), at(highlighted, 230, 140)) << "no outline inside the area";
}

TEST_F(TestRefreshHighlight, MoreRefreshesThanCanBeShownLeaveNothingBehind)
{
	turnOn();
	// Faster than highlights go, each somewhere else
	for (int32_t i = 0; i < 600; i++)
	{
		const lv_area_t area{i, i % 500, i + 20, i % 500 + 20};
		lv_obj_invalidate_area(lv_screen_active(), &area);
		lv_refr_now(nullptr);
	}
	EXPECT_NE(differing(before, shown()), std::nullopt);
	pass(LONG_ENOUGH);
	EXPECT_EQ(differing(before, shown()), std::nullopt);
}

TEST_F(TestRefreshHighlight, TurningItOffRemovesTheHighlights)
{
	turnOn();
	lv_obj_invalidate(box);
	pass(20);
	UI::RefreshHighlight::show(false);
	EXPECT_FALSE(UI::RefreshHighlight::isShown());
	pass(20);
	EXPECT_EQ(differing(before, shown()), std::nullopt);
	lv_obj_invalidate(box);
	pass(20);
	EXPECT_EQ(differing(before, shown()), std::nullopt);
}

TEST_F(TestRefreshHighlight, TouchesReachWhatIsUnderIt)
{
	turnOn();
	int clicks = 0;
	lv_obj_add_event_cb(
		box, [](lv_event_t* e) { (*static_cast<int*>(lv_event_get_user_data(e)))++; }, LV_EVENT_CLICKED, &clicks);
	TestTouch::tap(TestTouch::middleOf(box));
	EXPECT_EQ(clicks, 1);
}

/* The screen and the simulator draw an area in strips as high as a small buffer holds, and not into what is shown */
TEST_F(TestRefreshHighlight, AnAreaDrawnInStripsIsOneHighlight)
{
	lv_display_t* display = lv_display_get_default();
	lv_draw_buf_t* whole = lv_display_get_buf_active(display);
	static Pixels flushed;
	flushed = before;
	alignas(LV_DRAW_BUF_ALIGN) static std::array<uint8_t, size_t{HOR_RES} * 4 * 8> strip;
	const lv_display_flush_cb_t flush = [](lv_display_t* disp, const lv_area_t* area, uint8_t* drawn)
	{
		const int32_t width = lv_area_get_width(area);
		const uint32_t stride = lv_draw_buf_width_to_stride(width, lv_display_get_color_format(disp));
		for (int32_t y = area->y1; y <= area->y2; y++)
		{
			const auto* row = reinterpret_cast<const uint32_t*>(drawn + static_cast<size_t>(y - area->y1) * stride);
			std::transform(row,
						   row + width,
						   flushed.begin() + y * HOR_RES + area->x1,
						   [](uint32_t pixel) { return pixel & 0xFFFFFF; });
		}
		lv_display_flush_ready(disp);
	};
	lv_display_set_flush_cb(display, flush);
	lv_display_set_buffers(display, strip.data(), nullptr, strip.size(), LV_DISPLAY_RENDER_MODE_PARTIAL);

	turnOn();
	EXPECT_EQ(differing(before, flushed), std::nullopt);
	lv_obj_invalidate(box);
	pass(20);
	EXPECT_EQ(differing(before, flushed), std::optional(boxArea));
	for (int32_t y = 110; y < 170; y++)
	{
		ASSERT_EQ(at(flushed, 260, y), at(flushed, 260, 110)) << "no outline between strips, at " << y;
	}
	pass(LONG_ENOUGH);
	EXPECT_EQ(differing(before, flushed), std::nullopt);

	// The test display frees its own buffer
	lv_display_set_draw_buffers(display, whole, nullptr);
	lv_display_set_render_mode(display, LV_DISPLAY_RENDER_MODE_DIRECT);
}
