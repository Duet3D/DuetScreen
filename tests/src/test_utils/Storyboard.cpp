/*
 * Storyboard.cpp
 */

#include "Storyboard.h"
#include "UI/Lvgl/LvObj.h"
#include "test_utils/Touch.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <fmt/format.h>
#include <fstream>
#include <gtest/gtest.h>

namespace
{
	constexpr const char* FOLDER_VARIABLE = "DUETSCREEN_SHOWCASE"; // Names the folder storyboards are filmed into

	constexpr int32_t FINGER_SIZE = 52;									  // The finger's diameter, in pixels
	constexpr int32_t PRESSED_SIZE = 42;								  // Its diameter, pressed
	constexpr lv_color_t FINGER_COLOUR = LV_COLOR_MAKE(0xE9, 0x1E, 0x63); // A pink seen on every theme's colours
	constexpr int GLIDE_FRAMES = 9;					// The most frames the finger takes to glide somewhere
	constexpr double GLIDE_PIXELS_PER_FRAME = 45.0; // How far it glides in a frame, on average
	constexpr int PRESS_FRAMES = 3;					// Frames a tap is held down
	constexpr int DRAG_FRAMES = 18;					// Frames a drag takes
	constexpr int FLICK_FRAMES = 6;					// Frames a flick takes
	constexpr int THROW_FRAMES = 30;				// Frames what a flick throws is filmed for, to its stop
} // namespace

Storyboard::Storyboard(std::string name)
	: m_name(std::move(name))
{
	if (filmed())
	{
		m_folder = std::filesystem::path(std::getenv(FOLDER_VARIABLE)) / m_name;
		std::filesystem::remove_all(m_folder);
		std::filesystem::create_directories(m_folder);
	}

	// The finger: a ring over everything, taking no touches, hidden until it first goes somewhere
	m_finger = lv_obj_create(lv_layer_sys());
	lv_obj_remove_style_all(m_finger);
	lv_obj_remove_flag(m_finger, LV_OBJ_FLAG_CLICKABLE);
	lv_obj_add_flag(m_finger, LV_OBJ_FLAG_HIDDEN);
	lv_obj_set_style_radius(m_finger, LV_RADIUS_CIRCLE, 0);
	lv_obj_set_style_bg_color(m_finger, FINGER_COLOUR, 0);
	lv_obj_set_style_border_color(m_finger, FINGER_COLOUR, 0);
	lv_obj_set_style_border_width(m_finger, 4, 0);
	lv_obj_set_style_outline_color(m_finger, lv_color_white(), 0);
	lv_obj_set_style_outline_width(m_finger, 2, 0);
	lv_obj_set_style_outline_opa(m_finger, LV_OPA_80, 0);
	placeFinger({0, 0}, false);
}

Storyboard::~Storyboard()
{
	lv_obj_delete(m_finger);
	if (m_folder.empty())
	{
		return;
	}
	std::ofstream timing(m_folder / "frames.json");
	timing << "{\n  \"frames\": [\n";
	for (size_t i = 0; i < m_frames.size(); i++)
	{
		timing << fmt::format("    {{\"file\": \"{:s}\", \"ms\": {:d}}}{:s}\n",
							  m_frames[i].first,
							  m_frames[i].second,
							  i + 1 < m_frames.size() ? "," : "");
	}
	timing << "  ]\n}\n";
	EXPECT_TRUE(timing.good()) << (m_folder / "frames.json").string();
}

bool Storyboard::filmed()
{
	const char* folder = std::getenv(FOLDER_VARIABLE);
	return folder != nullptr && *folder != '\0';
}

void Storyboard::runFrame()
{
	// Under the UI's lock, as the screen's main loop runs them: threads of the screen's change the UI under it
	UI_LOCK();
	lv_tick_inc(static_cast<uint32_t>(FRAME.count()));
	lv_timer_handler();
}

void Storyboard::play(std::chrono::milliseconds time)
{
	for (std::chrono::milliseconds played{0}; played < time; played += FRAME)
	{
		runFrame();
		film(FRAME);
	}
}

void Storyboard::playUntilStill(std::chrono::milliseconds longest)
{
	int still = 0; // Frames in a row like the one before
	for (std::chrono::milliseconds played{0}; played < longest && !(filmed() && still >= 2); played += FRAME)
	{
		runFrame();
		still = film(FRAME) ? 0 : still + 1;
	}
}

void Storyboard::hold(std::chrono::milliseconds time)
{
	film(time);
}

void Storyboard::moveFinger(lv_point_t point)
{
	if (!m_fingerShown)
	{
		m_fingerShown = true;
		lv_obj_remove_flag(m_finger, LV_OBJ_FLAG_HIDDEN);
		placeFinger(point, false);
		play(FRAME * 6);
		return;
	}
	// Further takes longer: from a key to the next on a keyboard is quicker than across the screen
	const lv_point_t from = m_fingerAt;
	const double distance = std::hypot(point.x - from.x, point.y - from.y);
	const int frames = std::clamp(static_cast<int>(std::lround(distance / GLIDE_PIXELS_PER_FRAME)), 2, GLIDE_FRAMES);
	for (int frame = 1; frame <= frames; frame++)
	{
		const double along = TestTouch::easeInOut(frame, frames);
		placeFinger({from.x + static_cast<int32_t>(std::lround((point.x - from.x) * along)),
					 from.y + static_cast<int32_t>(std::lround((point.y - from.y) * along))},
					false);
		play(FRAME);
	}
}

void Storyboard::tap(lv_point_t point)
{
	moveFinger(point);
	touch(point, point, PRESS_FRAMES, TestTouch::Ending::Stop);
}

void Storyboard::drag(lv_point_t from, lv_point_t to)
{
	moveFinger(from);
	placeFinger(from, true);
	play(FRAME * 2);
	touch(from, to, DRAG_FRAMES, TestTouch::Ending::Stop);
	play(FRAME * 2);
}

void Storyboard::flick(lv_point_t from, lv_point_t to)
{
	moveFinger(from);
	placeFinger(from, true);
	play(FRAME);
	touch(from, to, FLICK_FRAMES, TestTouch::Ending::Flick);
	play(FRAME * THROW_FRAMES);
}

void Storyboard::touch(lv_point_t from, lv_point_t to, int frames, TestTouch::Ending ending)
{
	// While the finger is down only its own steps are read: the pointer's timer, run as each frame plays, would read it
	// standing still between them, and LVGL would take a flick to have stopped before it let go
	lv_timer_t* reader = lv_indev_get_read_timer(lv_test_indev_get_indev(LV_INDEV_TYPE_POINTER));
	lv_timer_pause(reader);
	placeFinger(from, true);
	TestTouch::drag(
		from,
		to,
		frames,
		[this](lv_point_t at)
		{
			placeFinger(at, true);
			play(FRAME);
		},
		ending);
	lv_timer_resume(reader);
	placeFinger(to, false);
}

bool Storyboard::film(std::chrono::milliseconds time)
{
	if (m_folder.empty())
	{
		return false;
	}
	Picture picture;
	{
		UI_LOCK();
		picture = drawDisplay();
	}
	const int ms = static_cast<int>(time.count());
	if (!m_frames.empty() && picture.rgb == m_last.rgb)
	{
		m_frames.back().second += ms;
		return false;
	}
	const std::string file = fmt::format("{:04d}.png", m_frames.size() + 1);
	EXPECT_TRUE(writePicture(picture, m_folder / file)) << (m_folder / file).string();
	m_frames.emplace_back(file, ms);
	m_last = std::move(picture);
	return true;
}

void Storyboard::placeFinger(lv_point_t point, bool pressed)
{
	m_fingerAt = point;
	const int32_t size = pressed ? PRESSED_SIZE : FINGER_SIZE;
	lv_obj_set_size(m_finger, size, size);
	lv_obj_set_pos(m_finger, point.x - size / 2, point.y - size / 2);
	lv_obj_set_style_bg_opa(m_finger, pressed ? LV_OPA_70 : LV_OPA_40, 0);
}
