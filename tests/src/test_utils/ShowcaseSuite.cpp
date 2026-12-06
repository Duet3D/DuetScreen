/*
 * ShowcaseSuite.cpp
 */

#include "ShowcaseSuite.h"

#if DUET_SIMULATOR

#  include "Storage.h"
#  include "UI/Core/Navigation.h"
#  include "UI/Widgets/Inputs/Slider.h"
#  include "UI/Widgets/Layout/DsLayout.h"
#  include "UI/Widgets/Layout/TabView.h"
#  include "UI/Xml/Data/DataSources.h"
#  include "UI/Xml/Data/SettingsSource.h"
#  include "UI/Xml/Data/TemperatureSource.h"
#  include "UI/Xml/Layout/LayoutEditor.h"
#  include "UI/Xml/Runtime/XmlUi.h"
#  include "lvgl/src/widgets/buttonmatrix/lv_buttonmatrix_private.h"
#  include "test_utils/Dialogs.h"
#  include "test_utils/Touch.h"
#  include "utils/StorageHelper.h"
#  include <algorithm>
#  include <cmath>
#  include <cstdlib>
#  include <fmt/format.h>
#  include <optional>
#  include <stdexcept>
#  include <string>
#  include <thread>
#  include <unistd.h>

namespace fs = std::filesystem;

namespace
{
	/** The keys of the keyboard `keyboard` shows now, in order: their texts, less the ends of rows */
	std::vector<std::string> keysOf(lv_obj_t* keyboard)
	{
		std::vector<std::string> keys;
		for (const char* const* key = lv_buttonmatrix_get_map(keyboard); **key != '\0'; key++)
		{
			if (std::string_view(*key) != "\n")
			{
				keys.emplace_back(*key);
			}
		}
		return keys;
	}

	/** The middle of the key whose text is `text` on `keyboard`, as it is shown now; nullopt if it shows none */
	std::optional<lv_point_t> keyOn(lv_obj_t* keyboard, std::string_view text)
	{
		const std::vector<std::string> keys = keysOf(keyboard);
		const auto key = std::find(keys.begin(), keys.end(), text);
		if (key == keys.end())
		{
			return std::nullopt;
		}
		// Each key's area, from LVGL's own record of where it drew them, is relative to the keyboard
		const auto* matrix = reinterpret_cast<const lv_buttonmatrix_t*>(keyboard);
		const lv_area_t& area = matrix->button_areas[key - keys.begin()];
		lv_area_t on;
		lv_obj_get_coords(keyboard, &on);
		return lv_point_t{on.x1 + (area.x1 + area.x2) / 2, on.y1 + (area.y1 + area.y2) / 2};
	}
} // namespace

ShowcaseSuite::ShowcaseSuite()
{
	m_userDir = fs::temp_directory_path() / fmt::format("duetscreen-showcase-{:d}", getpid());
	fs::remove_all(m_userDir);
	UI::Xml::deinit();
	UI::Xml::init(UI::Xml::Paths{.builtin = "assets/ui", .user = m_userDir});
	m_home = std::make_unique<UI::Xml::XmlView>("home", lv_screen_active(), "home");
	m_home->show();

	// Moving as it can: dialogs and pages slide in
	StorageHelper::setData(ID_UI_ANIMATIONS_ENABLED, true);
	lv_indev_set_scroll_limit(lv_test_indev_get_indev(LV_INDEV_TYPE_POINTER), SCROLL_LIMIT);
	// So nothing covers the screen
	auto* settings = UI::Xml::DataSources::find<UI::Xml::SettingsSource>();
	EXPECT_TRUE(settings != nullptr && settings->set("connected_message", 0));
	connectSimulator();
	settle();
	settle(); // What the views asked for once connected: the jobs, their information and thumbnails
}

ShowcaseSuite::~ShowcaseSuite()
{
	m_board.reset();
	lv_test_mouse_release();
	TestTouch::read();
	UI::Xml::LayoutEditor::get().cancel();
	m_home.reset();
	fs::remove_all(m_userDir);
}

void ShowcaseSuite::story(const char* name)
{
	m_board = std::make_unique<Storyboard>(name);
}

void ShowcaseSuite::settle()
{
	pollSimulator();
	deliverModelEvents();
	if (m_board)
	{
		m_board->playUntilStill(std::chrono::milliseconds(500));
	}
	else
	{
		runTimers();
	}
}

void ShowcaseSuite::waitUnfilmed(const std::function<bool()>& done)
{
	for (int i = 0; i < 250 && !done(); i++)
	{
		std::this_thread::sleep_for(std::chrono::milliseconds(20));
		pollSimulator();
		deliverModelEvents();
		runTimers();
	}
}

void ShowcaseSuite::wait(std::chrono::seconds time, int frames)
{
	auto* temperatures = UI::Xml::DataSources::find<UI::Xml::TemperatureSource>();
	const std::chrono::milliseconds step = std::chrono::duration_cast<std::chrono::milliseconds>(time) / frames;
	std::chrono::milliseconds unsampled{0};
	for (int frame = 0; frame < frames; frame++)
	{
		simulate(step);
		deliverModelEvents();
		for (unsampled += step; unsampled >= std::chrono::seconds(1); unsampled -= std::chrono::seconds(1))
		{
			temperatures->sample();
		}
		if (m_board)
		{
			m_board->play(Storyboard::FRAME);
		}
		else
		{
			runTimers();
		}
	}
}

void ShowcaseSuite::warmUp()
{
	sendToSimulator("T0\nM104 S210\nM140 S60");
	wait(std::chrono::seconds(60));
}

void ShowcaseSuite::printing(std::chrono::seconds time)
{
	sendToSimulator("M32 \"benchy.gcode\"");
	wait(time);
}

void ShowcaseSuite::hold(std::chrono::milliseconds time)
{
	if (m_board)
	{
		m_board->hold(time);
	}
}

lv_point_t ShowcaseSuite::middleOf(lv_obj_t* obj)
{
	if (obj == nullptr)
	{
		throw std::runtime_error("nothing there to touch");
	}
	return TestTouch::middleOf(obj);
}

void ShowcaseSuite::tap(lv_obj_t* obj)
{
	tap(middleOf(obj));
}

void ShowcaseSuite::tap(lv_point_t point)
{
	press(point);
	settle();
	hold();
}

void ShowcaseSuite::press(lv_obj_t* obj)
{
	press(middleOf(obj));
}

void ShowcaseSuite::press(lv_point_t point)
{
	if (m_board)
	{
		m_board->tap(point);
	}
	else
	{
		TestTouch::tap(point);
	}
}

void ShowcaseSuite::drag(lv_point_t from, lv_point_t to)
{
	if (m_board)
	{
		m_board->drag(from, to);
	}
	else
	{
		TestTouch::drag(from, to);
	}
	settle();
	hold();
}

void ShowcaseSuite::slide(lv_obj_t* slider, double to)
{
	if (slider == nullptr)
	{
		throw std::runtime_error("no slider to slide");
	}
	// The LVGL slider in the <ds_slider>, between its - and + buttons; its knob is where its value is along it
	lv_obj_t* bar = static_cast<UI::Slider&>(*UI::LvObj::fromPtr(slider)).getLvSlider().getRootPtr();
	lv_area_t track;
	lv_obj_get_coords(bar, &track);
	const int32_t min = lv_slider_get_min_value(bar);
	const int32_t max = lv_slider_get_max_value(bar);
	const double from = max > min ? static_cast<double>(lv_slider_get_value(bar) - min) / (max - min) : 0.0;
	const auto along = [&track](double fraction)
	{ return track.x1 + static_cast<int32_t>(std::lround(fraction * (lv_area_get_width(&track) - 1))); };
	const int32_t y = (track.y1 + track.y2) / 2;
	drag({along(from), y}, {along(to), y});
}

void ShowcaseSuite::scrollTo(lv_obj_t* obj)
{
	if (obj == nullptr)
	{
		throw std::runtime_error("nothing to scroll to");
	}
	lv_obj_t* list = lv_obj_get_parent(obj);
	while (list != nullptr && !(lv_obj_has_flag(list, LV_OBJ_FLAG_SCROLLABLE) &&
								lv_obj_get_scroll_top(list) + lv_obj_get_scroll_bottom(list) > 0))
	{
		list = lv_obj_get_parent(list);
	}
	constexpr int32_t MARGIN = 24;		// Kept clear of the list's edges, by `obj` and by the finger
	constexpr int32_t CLOSE_ENOUGH = 8; // Pixels short of in view that need no swipe
	for (int swipe = 0; list != nullptr && swipe < 12; swipe++)
	{
		// What of the list shows: clipped by everything it is in, and by the screen
		lv_area_t shown;
		lv_obj_get_coords(list, &shown);
		const auto clipTo = [&shown](const lv_area_t& clip)
		{
			shown = {std::max(shown.x1, clip.x1),
					 std::max(shown.y1, clip.y1),
					 std::min(shown.x2, clip.x2),
					 std::min(shown.y2, clip.y2)};
		};
		for (lv_obj_t* in = lv_obj_get_parent(list); in != nullptr; in = lv_obj_get_parent(in))
		{
			lv_area_t clip;
			lv_obj_get_coords(in, &clip);
			clipTo(clip);
		}
		clipTo(
			{0, 0, lv_display_get_horizontal_resolution(nullptr) - 1, lv_display_get_vertical_resolution(nullptr) - 1});
		lv_area_t at;
		lv_obj_get_coords(obj, &at);
		// How far the list's content must move up (or, negative, down), as far as it can. Scrolled past its end, as a
		// swipe can leave it while it springs back, it can't go further that way.
		int32_t by = 0;
		if (at.y2 > shown.y2 - MARGIN)
		{
			by = std::min(at.y2 - (shown.y2 - MARGIN), std::max(lv_obj_get_scroll_bottom(list), int32_t{0}));
		}
		else if (at.y1 < shown.y1 + MARGIN)
		{
			by = -std::min(shown.y1 + MARGIN - at.y1, std::max(lv_obj_get_scroll_top(list), int32_t{0}));
		}
		if (std::abs(by) < CLOSE_ENOUGH) // Near enough in view: not worth a swipe
		{
			return;
		}
		const int32_t longest = lv_area_get_height(&shown) - 2 * MARGIN - SCROLL_LIMIT;
		const bool far = std::abs(by) > 2 * longest;
		by = std::clamp(by, -longest, longest);
		// The list only follows the finger once it has moved SCROLL_LIMIT
		const int32_t reach = by + (by > 0 ? SCROLL_LIMIT : -SCROLL_LIMIT);
		const int32_t x = (shown.x1 + shown.x2) / 2;
		const int32_t y = by > 0 ? shown.y2 - MARGIN : shown.y1 + MARGIN;
		if (far && m_board)
		{
			m_board->flick({x, y}, {x, y - reach});
		}
		else
		{
			drag({x, y}, {x, y - reach});
		}
	}
}

void ShowcaseSuite::type(std::string_view text)
{
	for (const char c : text)
	{
		typeKey(std::string(1, c));
	}
}

void ShowcaseSuite::typeKey(std::string_view key)
{
	lv_obj_t* keyboard = lv_obj_find_by_name(lv_screen_active(), "keyboard");
	if (keyboard == nullptr || lv_obj_has_flag(keyboard, LV_OBJ_FLAG_HIDDEN))
	{
		throw std::runtime_error("no keyboard is shown to type on");
	}
	std::optional<lv_point_t> at = keyOn(keyboard, key);
	if (!at)
	{
		// The other letters: capitals or small ones
		for (const char* shift : {"ABC", "abc"})
		{
			if (const auto switchKey = keyOn(keyboard, shift))
			{
				press(*switchKey);
				settle();
				break;
			}
		}
		at = keyOn(keyboard, key);
	}
	if (!at)
	{
		throw std::runtime_error(fmt::format("the keyboard has no key {:s}", key));
	}
	press(*at);
	settle();
}

void ShowcaseSuite::typeOnPad(std::string_view keys)
{
	for (const char key : keys)
	{
		press(middleOf(TestDialogs::find(TestDialogs::padKey(key).c_str())));
		settle();
	}
}

void ShowcaseSuite::closeDialog()
{
	tap(lv_obj_find_by_name(TestDialogs::host().root(), "close"));
}

lv_obj_t* ShowcaseSuite::in(std::string_view view, const char* name)
{
	UI::LvObj* found = UI::findView(view);
	if (found == nullptr)
	{
		throw std::runtime_error(fmt::format("home has no {:s}", view));
	}
	return lv_obj_find_by_name(found->getRootPtr(), name);
}

lv_obj_t* ShowcaseSuite::sidebarButton(const char* page)
{
	return lv_obj_find_by_name(in("sidebar", page), "button");
}

lv_obj_t* ShowcaseSuite::tabButton(std::string_view view, size_t index)
{
	auto& tabs = static_cast<UI::TabView&>(*UI::LvObj::fromPtr(in(view, "tabs")));
	return tabs.getTabButton(index)->getRootPtr();
}

lv_obj_t* ShowcaseSuite::placed(const char* slot, const char* id)
{
	const auto* layout = UI::Xml::DsLayout::find(slot);
	return layout != nullptr ? layout->findItem(id) : nullptr;
}

lv_obj_t* ShowcaseSuite::toolbarButton(const char* name)
{
	return lv_obj_find_by_name(in("customise", "toolbar"), name);
}

lv_obj_t* ShowcaseSuite::labelWithText(lv_obj_t* root, std::string_view text)
{
	for (uint32_t i = 0; root != nullptr && i < lv_obj_get_child_count(root); i++)
	{
		lv_obj_t* child = lv_obj_get_child(root, static_cast<int32_t>(i));
		if (lv_obj_check_type(child, &lv_label_class) && std::string_view(lv_label_get_text(child)) == text)
		{
			return child;
		}
		if (lv_obj_t* found = labelWithText(child, text))
		{
			return found;
		}
	}
	return nullptr;
}

lv_obj_t* ShowcaseSuite::labelled(lv_obj_t* root, std::string_view text)
{
	lv_obj_t* label = labelWithText(root, text);
	if (label == nullptr)
	{
		throw std::runtime_error(fmt::format("nothing shows \"{:s}\"", text));
	}
	return lv_obj_get_parent(label);
}

lv_obj_t* ShowcaseSuite::partBeside(lv_obj_t* obj, const char* name)
{
	for (lv_obj_t* in = obj != nullptr ? lv_obj_get_parent(obj) : nullptr; in != nullptr; in = lv_obj_get_parent(in))
	{
		if (lv_obj_t* found = lv_obj_find_by_name(in, name))
		{
			return found;
		}
	}
	return nullptr;
}

#endif
