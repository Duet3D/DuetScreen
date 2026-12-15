/*
 * RefreshHighlight.h
 *
 * Highlights each area of the screen as it is redrawn, to see what a change redraws and what is redrawn for nothing
 * (Settings > Developer > Highlight refreshed areas).
 */

#pragma once

/**
 * An overlay that outlines and tints each area of the display when it is redrawn, for a moment.
 *
 * Every refresh of the display has the next of a few colours, so an area redrawn all the time flickers. What is
 * highlighted is what the UI asked to be redrawn, joined as LVGL joins it; the redraws that remove highlights are the
 * overlay's own and aren't highlighted. They do cost time, so don't measure how fast the screen draws with it shown.
 * While it isn't shown nothing is followed, so it costs nothing.
 *
 * Call these on the UI thread, or holding `UI_LOCK`.
 */
namespace UI::RefreshHighlight
{
	/**
	 * Start or stop highlighting the areas redrawn on the default display.
	 *
	 * @param shown Whether to highlight them; stopping removes the highlights there are
	 */
	void show(bool shown);

	/**
	 * Tell whether the areas redrawn are highlighted.
	 *
	 * @return `true` from `show(true)` until `show(false)`, or until the display is deleted
	 */
	[[nodiscard]] bool isShown();
} // namespace UI::RefreshHighlight
