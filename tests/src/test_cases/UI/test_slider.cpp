/*
 * test_slider.cpp
 *
 *  Created on: 2025-10-22
 *      Author: Andy Everitt
 */

#include "Debug.h"
#include "UI/Widgets/Inputs/Slider.h"
#include "test_utils/UiTestSuite.h"
#include <cstddef>
#include <gtest/gtest.h>
#include <memory>
#include <new>

using namespace UI;

class TestSlider : public UiTestSuite
{
  public:
	TestSlider() {}
};

TEST_F(TestSlider, CreateSlider)
{
	Slider slider("test_slider", screen);
	slider.setLabel("Header");
	slider.setRange(0.0f, 100.0f);
	slider.setValue(50.0f);
	slider.setIncrementValue(5.0f);

	EXPECT_FLOAT_EQ(slider.getValue(), 50.0f);
	EXPECT_FLOAT_EQ(slider.getMin(), 0.0f);
	EXPECT_FLOAT_EQ(slider.getMax(), 100.0f);

	slider.setSize(LV_PCT(50), LV_SIZE_CONTENT);

	EXPECT_EQUAL_SCREENSHOT("slider/basic.png");
}

TEST_F(TestSlider, ItHasAValueAndARangeBeforeTheyAreSet)
{
	// Made where something else was before, as in memory used again: what was there isn't its value or range
	alignas(Slider) std::byte memory[sizeof(Slider)];
	volatile std::byte* bytes = memory;
	for (size_t i = 0; i < sizeof(memory); i++)
	{
		bytes[i] = std::byte{0x42};
	}
	auto* slider = new (memory) Slider("test_slider", screen);
	EXPECT_FLOAT_EQ(slider->getValue(), 0.0f);
	EXPECT_FLOAT_EQ(slider->getMin(), 0.0f);
	EXPECT_FLOAT_EQ(slider->getMax(), 100.0f);
	std::destroy_at(slider);
}
