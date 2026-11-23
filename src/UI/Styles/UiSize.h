/*
 * UiSize.h
 *
 * How large the whole UI is drawn: the user's choice (Settings > Display > Size, source.settings.ui_size), so the
 * buttons and text can be made larger, e.g. to be easier to hit and read from further away.
 *
 * Everything is designed at the Standard size, in pixels, and drawn at the size in use:
 *   - every length the XML gives (themes and components alike: sizes, paddings, widths of borders, …) is scaled by
 *     helix-xml's length scale as it is read (lv_xml_set_length_scale(), see libraries/helix-xml/README.md)
 *   - the theme's fonts are made at their scaled size (Themes::setTypeface())
 *   - a length in C++ goes through px()
 * Percentages, `content` and `fr()` are shares of the room there is, so they are never scaled.
 *
 * A larger size also makes the UI simpler, with nothing more to write: a view's size (`size.*`, see
 * UI/Xml/View/SizeScope.h) is in Standard pixels (toStandard()), so the same screen is fewer of them at a larger size,
 * and the thresholds views compare it with hide, stack or shrink what doesn't fit.
 *
 * The sizes offered are SIZES: adding one is a line there and a translation of its name. The choice is stored by id,
 * so sizes can be added or reordered without changing what anyone chose.
 */

#pragma once

#include <array>
#include <cstdint>
#include <string_view>

namespace UI::UiSize
{
	/** One size the UI can be drawn at */
	struct Size
	{
		std::string_view id;	   // Stored as the user's choice; never change one
		std::string_view nameKey;  // Translation key of its name, as Settings offers it
		int32_t percent;		   // How large everything is drawn, in percent of the Standard size
	};

	/** The sizes offered, smallest first. The first is the default. */
	inline constexpr std::array SIZES = {
		Size{.id = "standard", .nameKey = "settings.ui_size_options.standard", .percent = 100},
		Size{.id = "large", .nameKey = "settings.ui_size_options.large", .percent = 125},
	};

	/** The size in use */
	const Size& current();

	/** The index of the size in use in SIZES */
	size_t currentIndex();

	/**
	 * Draw the UI at the stored size from now on (an unknown id is the default). Called by Xml::init(), before the
	 * bundles are read.
	 */
	void apply();

	/**
	 * Make `id` the size in use, and store it: the UI is built again at that size (Xml::reload()) once the event being
	 * handled is done, as the button that chose it is rebuilt too.
	 * @return false, changing nothing, if no size has that id
	 */
	bool set(std::string_view id);

	/** `standard` pixels, as long as they are drawn at the size in use (a length in C++, see the file comment) */
	int32_t px(int32_t standard);

	/** How many Standard pixels `pixels` on the screen are at the size in use (the inverse of px()), rounded */
	int32_t toStandard(int32_t pixels);
} // namespace UI::UiSize
