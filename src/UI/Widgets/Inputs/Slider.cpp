/*
 * Slider.cpp
 *
 *  Created on: 2025-07-10
 *      Author: Andy Everitt
 */

#include "Slider.h"
#include "Debug.h"
#include "UI/Core/Navigation.h"
#include "UI/Styles/Styles.h"
#include "UI/Styles/UiSize.h"
#include "i18n/i18n.h"
#include <algorithm>

#define BUTTON_SIZE 50

namespace UI
{
	namespace
	{
		/** The gap between the value and its unit, at the Standard size (see UiSize::px()) */
		constexpr lv_coord_t UNIT_GAP = 4;

		/**
		 * The least the track is, at the Standard size, so it can always be dragged: the slider is never narrower than
		 * this and its buttons and value need (Slider::fitMinWidth())
		 */
		constexpr lv_coord_t TRACK_MIN_WIDTH = 60;

		/**
		 * The arc's largest and least width and height in the arc shape, at the Standard size: it takes the room its
		 * buttons leave, up to the largest; the least has room for the value inside it
		 */
		constexpr lv_coord_t ARC_MAX_SIZE = 150;
		constexpr lv_coord_t ARC_MIN_SIZE = 110;
	} // namespace

	Slider::Slider(const std::string& name, LvObj& parent)
		: LvContainer(name, parent)
	{
		init();
	}

	Slider::Slider(const std::string& name, lv_obj_t* parent)
		: LvContainer(name, parent)
	{
		init();
	}

	void Slider::init()
	{
		ZoneScoped;
		UI_LOCK();
		setFlexFlow(LV_FLEX_FLOW_COLUMN);
		setFlexAlign(LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER);

		setStylePad(0, LV_PART_MAIN, Padding::ROW);

		m_header.setSize(LV_PCT(100), LV_SIZE_CONTENT);
		m_header.setStylePad(0);

		m_label.hide(); // will be shown if `setLabel()` is called
		m_label.setSize(LV_PCT(100), LV_SIZE_CONTENT);

		m_reset.setText(_("slider.reset"));
		m_reset.setAlign(LV_ALIGN_RIGHT_MID, 0, 0);
		m_reset.setVisible(false);

		m_sliderCont.setSize(LV_PCT(100), LV_SIZE_CONTENT);
		m_sliderCont.setFlexFlow(LV_FLEX_FLOW_ROW);
		m_sliderCont.setFlexAlign(LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

		m_decrement.addStyle(Themes::getComponentStyles().slider_buttons); // sets the size
		m_increment.addStyle(Themes::getComponentStyles().slider_buttons); // sets the size
		m_increment.setStyleTextAlign(LV_TEXT_ALIGN_CENTER);
		m_decrement.setIcon("decrement.png");
		m_increment.setIcon("increment.png");

		m_valueCont.setSize(LV_SIZE_CONTENT, LV_SIZE_CONTENT);
		m_valueCont.setStylePad(0);
		m_valueCont.setStylePad(UiSize::px(UNIT_GAP), 0, Padding::COLUMN);
		m_valueCont.setFlexFlow(LV_FLEX_FLOW_ROW);
		m_valueCont.setFlexAlign(LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
		m_valueCont.setFlag(LV_OBJ_FLAG_SCROLLABLE, false);

		m_input.setSize(LV_SIZE_CONTENT, LV_SIZE_CONTENT);
		m_input.setMinWidth(UiSize::px(50));

		m_unit.addStyle(Themes::getLvglStyles().text_muted);
		m_unit.setText(""); // A label starts as "Text"
		m_unit.hide();

		m_trackMinWidth = UiSize::px(TRACK_MIN_WIDTH);
		m_slider.setMinHeight(LV_SIZE_CONTENT);
		m_slider.setMinWidth(m_trackMinWidth);
		m_slider.setFlexGrow(1);

		// The arc shape's track, hidden until it is chosen: as wide as there is room for, between its least and
		// largest, and as tall as it is wide
		m_arc.setSize(UiSize::px(ARC_MAX_SIZE), UiSize::px(ARC_MAX_SIZE));
		m_arc.setMinWidth(UiSize::px(ARC_MIN_SIZE));
		m_arc.setMaxWidth(UiSize::px(ARC_MAX_SIZE));
		m_arc.setFlexGrow(1);
		m_arc.setBgAngles(135, 45);
		m_arc.hide();
		m_arc.addEventCallback(
			[this](lv_event_t*)
			{
				if (m_arc.getHeight() != m_arc.getWidth())
				{
					m_arc.setHeight(m_arc.getWidth());
				}
			},
			LV_EVENT_SIZE_CHANGED);

		m_sliderCont.addEventCallback([this](lv_event_t*) { m_slider.setExtClickArea(m_sliderCont.getHeight() / 4); },
									  LV_EVENT_SIZE_CHANGED);
		for (lv_obj_t* part : {m_decrement.getRootPtr(), m_increment.getRootPtr(), m_valueCont.getRootPtr()})
		{
			lv_obj_add_event_cb(part, partSizeChangedCb, LV_EVENT_SIZE_CHANGED, this);
		}
		m_sliderCont.setStylePad(UiSize::px(20), 0, Padding::COLUMN);

		m_decrement.addEventCallback(
			[](lv_event_t* e)
			{
				UI_LOCK();
				lv_event_code_t code = lv_event_get_code(e);
				Slider* slider = static_cast<Slider*>(lv_event_get_user_data(e));

				if (code == LV_EVENT_PRESSED || (code == LV_EVENT_LONG_PRESSED_REPEAT && slider->m_longPressEnabled))
				{
					slider->setValue(slider->getValue() - slider->m_incrementValue);
					slider->sendEvent(LV_EVENT_VALUE_CHANGED, &slider->m_value);
				}
			},
			LV_EVENT_ALL,
			this);

		m_increment.addEventCallback(
			[](lv_event_t* e)
			{
				UI_LOCK();
				lv_event_code_t code = lv_event_get_code(e);
				Slider* slider = static_cast<Slider*>(lv_event_get_user_data(e));

				if (code == LV_EVENT_PRESSED || (code == LV_EVENT_LONG_PRESSED_REPEAT && slider->m_longPressEnabled))
				{
					slider->setValue(slider->getValue() + slider->m_incrementValue);
					slider->sendEvent(LV_EVENT_VALUE_CHANGED, &slider->m_value);
				}
			},
			LV_EVENT_ALL,
			this);

		m_reset.addClickedCallback(
			[](lv_event_t* e)
			{
				Slider& slider = *static_cast<Slider*>(lv_event_get_user_data(e));
				slider.setValue(slider.m_defaultValue);
				slider.sendEvent(LV_EVENT_VALUE_CHANGED, &slider.m_value);
			},
			this);

		setRange(0, 100);
		setLimits(std::nullopt, std::nullopt);

		m_input.setOneLine(true);
		m_input.setCursorClickPos(false);
		m_input.setStyleTextAlign(LV_TEXT_ALIGN_CENTER);
		updateText();

		m_slider.addEventCallback(onValueChanged, LV_EVENT_ALL, this);
		m_arc.addEventCallback(onValueChanged, LV_EVENT_ALL, this);
		m_input.addEventCallback(onInputEvent, LV_EVENT_ALL, this);
	}

	void Slider::onShow() {}

	void Slider::setLimits(std::optional<float> lowest, std::optional<float> highest)
	{
		ZoneScoped;
		UI_LOCK();
		m_lowest = lowest;
		m_highest = highest;
		m_input.setAcceptedChars(this->lowest() < 0 ? "-0123456789." : "0123456789.");
		setValue(m_value);
	}

	void Slider::setLabel(std::string_view text)
	{
		ZoneScoped;
		UI_LOCK();
		m_label.setFlag(LV_OBJ_FLAG_HIDDEN, text.empty() || !m_labelShown);
		m_label.setText(text);
	}

	void Slider::setLabelShown(bool shown)
	{
		m_labelShown = shown;
		m_label.setFlag(LV_OBJ_FLAG_HIDDEN, getLabelText().empty() || !m_labelShown);
	}

	void Slider::setIncrementValue(float value)
	{
		ZoneScoped;
		UI_LOCK();
		m_incrementValue = value;
		setTrackMax(static_cast<int32_t>((m_max - m_min) / m_incrementValue));
	}

	void Slider::setRange(float min, float max)
	{
		ZoneScoped;
		UI_LOCK();
		m_min = min;
		m_max = max;
		boundValue(m_value);
		setTrackMax(static_cast<int32_t>((m_max - m_min) / m_incrementValue));
		setValue(m_value);
	}

	void Slider::setValue(float value)
	{
		ZoneScoped;
		UI_LOCK();
		boundValue(value);
		m_value = value;
		setTrack(normaliseValue(value));

		if (!m_input.hasState(LV_STATE_FOCUSED))
		{
			updateText();
		}

		if (m_valueChangedCallback && m_sendMode != SendMode::DISABLED)
		{
			m_valueChangedCallback(getValue());
		}

		if (hasDefaultValue())
		{
			m_reset.setVisible(getValue() != m_defaultValue);
		}
	}

	void Slider::setDefaultValue(float value)
	{
		ZoneScoped;
		UI_LOCK();
		m_defaultValue = value;
		m_reset.setVisible(hasDefaultValue() && getValue() != m_defaultValue);
	}

	void Slider::setDisplayDecimals(int decimals)
	{
		ZoneScoped;
		UI_LOCK();
		m_displayDecimals = decimals;
		updateText();
	}

	void Slider::onValueChanged(lv_event_t* e)
	{
		ZoneScoped;
		UI_LOCK();
		lv_event_code_t code = lv_event_get_code(e);
		Slider* slider = static_cast<Slider*>(lv_event_get_user_data(e));

		switch (code)
		{
		case LV_EVENT_FOCUSED:
			slider->m_focused = true;
			break;
		case LV_EVENT_VALUE_CHANGED:
		{
			// The track dragged, the bar or the arc: the other follows
			slider->setTrack(slider->trackValue());
			slider->m_value = static_cast<float>(slider->trackValue() - slider->m_slider.getMinValue()) /
								  static_cast<float>(slider->m_slider.getMaxValue() - slider->m_slider.getMinValue()) *
								  (slider->getMax() - slider->getMin()) +
							  slider->getMin();
			if (slider->boundValue(slider->m_value))
			{
				slider->setValue(slider->m_value);
			}
			if (slider->m_sendMode == SendMode::VALUE_CHANGED && slider->m_valueChangedCallback)
			{
				slider->m_valueChangedCallback(slider->getValue());
			}
			if (!slider->m_input.hasState(LV_STATE_FOCUSED))
			{
				slider->updateText();
			}
			if (slider->hasDefaultValue())
			{
				slider->m_reset.setVisible(slider->getValue() != slider->m_defaultValue);
			}
			slider->sendEvent(LV_EVENT_VALUE_CHANGED, &slider->m_value);
			break;
		}
		case LV_EVENT_RELEASED:
			slider->m_focused = false;
			if (slider->m_valueChangedCallback && slider->m_sendMode != SendMode::DISABLED)
			{
				slider->m_valueChangedCallback(slider->getValue());
			}
			slider->updateText();
			break;
		default:
			break;
		}
	}

	void Slider::onInputEvent(lv_event_t* e)
	{
		ZoneScoped;
		UI_LOCK();
		lv_event_code_t code = lv_event_get_code(e);
		Slider* slider = static_cast<Slider*>(lv_event_get_user_data(e));
		switch (code)
		{
		case LV_EVENT_CLICKED:
		{
			slider->m_focused = true;
			if (slider->askForValue())
			{
				slider->getInput().sendEvent(LV_EVENT_DEFOCUSED, nullptr); // stop cursor blinking
			}
			if (slider->m_focusedCallback)
			{
				slider->m_focusedCallback(true);
			}
			break;
		}
		case LV_EVENT_DEFOCUSED:
		{
			slider->m_focused = false;
			if (slider->m_focusedCallback)
			{
				slider->m_focusedCallback(false);
			}
			slider->updateText();
			break;
		}
		case LV_EVENT_READY:
		{
			float value = static_cast<float>(atof(slider->m_input.getText().data()));
			slider->setValue(value);
			break;
		}
		case LV_EVENT_VALUE_CHANGED:
		{
			if (!slider->m_input.hasState(LV_STATE_FOCUSED))
			{
				/*
				Ignore changes while input is not focused (ie slider being dragged) to prevent flicker.

				Because the input box has accepted chars set, a `LV_EVENT_VALUE_CHANGED` event is generated for every
				char. This means that when the `Slider::setValue()` udpates the input box text, it generates multiple
				events which should be ignored to prevent flicker.

				ie: If the user types "123", events are generated for '1', '12', and '123'. We only actually want to
				update the slider bar if the input is focused by the user and not when we update the text
				programmatically.
				*/
				break;
			}
			float value = static_cast<float>(atof(slider->m_input.getText().data()));
			if (value > slider->highest())
			{
				slider->m_input.setText(fmt::format("{:g}", slider->highest()));
			}
			slider->boundValue(value);
			slider->m_value = value;
			slider->setTrack(slider->normaliseValue(value));
			break;
		}
		default:
			break;
		}
	}

	bool Slider::boundValue(float& value)
	{
		ZoneScoped;
		UI_LOCK();
		const float original = value;
		value = std::clamp(value, lowest(), highest());
		m_decrement.setDisabled(value <= lowest());
		m_increment.setDisabled(value >= highest());
		return original != value;
	}

	int32_t Slider::normaliseValue(float value) const
	{
		ZoneScoped;
		if (value < getMin())
		{
			return m_slider.getMinValue();
		}
		else if (value > getMax())
		{
			return m_slider.getMaxValue();
		}
		else
		{
			const int32_t slider_min = m_slider.getMinValue();
			const int32_t slider_max = m_slider.getMaxValue();
			const int32_t slider_range = slider_max - slider_min;
			return static_cast<int32_t>((static_cast<float>(slider_range) * (value - getMin())) /
										(getMax() - getMin())) +
				   slider_min;
		}
	}

	void Slider::setUnit(std::string_view unit)
	{
		ZoneScoped;
		UI_LOCK();
		m_unit.setText(unit);
		m_unit.setVisible(!unit.empty());
	}

	void Slider::updateText()
	{
		ZoneScoped;
		UI_LOCK();
		m_input.setText(utils::formatFloat(getValue(), m_displayDecimals));
	}
	void Slider::fitMinWidth()
	{
		lv_obj_t* row = m_sliderCont.getRootPtr();
		int32_t needed =
			lv_obj_get_style_space_left(row, LV_PART_MAIN) + lv_obj_get_style_space_right(row, LV_PART_MAIN);
		int32_t shown = 0;
		// The value is in the row beside the bar, or inside the arc
		lv_obj_t* value = m_arcShape ? nullptr : m_valueCont.getRootPtr();
		for (lv_obj_t* part :
			 {m_decrement.getRootPtr(), m_slider.getRootPtr(), m_arc.getRootPtr(), m_increment.getRootPtr(), value})
		{
			if (part == nullptr || lv_obj_has_flag(part, LV_OBJ_FLAG_HIDDEN))
			{
				continue;
			}
			// The bar's track and the arc take whatever is left, but never less than their least
			if (part == m_slider.getRootPtr())
			{
				needed += m_trackMinWidth;
			}
			else if (part == m_arc.getRootPtr())
			{
				needed += UiSize::px(ARC_MIN_SIZE);
			}
			else
			{
				needed += lv_obj_get_width(part);
			}
			shown++;
		}
		needed += std::max(shown - 1, 0) * lv_obj_get_style_pad_column(row, LV_PART_MAIN);
		lv_obj_t* root = getRootPtr();
		needed += lv_obj_get_style_space_left(root, LV_PART_MAIN) + lv_obj_get_style_space_right(root, LV_PART_MAIN);
		if (lv_obj_get_style_min_width(root, LV_PART_MAIN) != needed)
		{
			lv_obj_set_style_min_width(root, needed, LV_PART_MAIN);
		}
	}

	void Slider::partSizeChangedCb(lv_event_t* e)
	{
		static_cast<Slider*>(lv_event_get_user_data(e))->fitMinWidth();
	}
	void Slider::setTrack(int32_t position)
	{
		m_slider.setValue(position);
		m_arc.setValue(position);
	}

	void Slider::setTrackMax(int32_t maximum)
	{
		m_slider.setMaxValue(maximum);
		m_arc.setRange(m_slider.getMinValue(), maximum);
	}

	int32_t Slider::trackValue() const
	{
		return m_arcShape ? m_arc.getValue() : m_slider.getValue();
	}

	void Slider::setArcShape(bool arc)
	{
		ZoneScoped;
		UI_LOCK();
		if (arc == m_arcShape)
		{
			return;
		}
		m_arcShape = arc;
		m_slider.setVisible(!arc);
		m_arc.setVisible(arc);
		// The value goes inside the arc, in its middle; with the bar, back to the end of the row
		if (arc)
		{
			m_valueCont.setParent(m_arc);
			m_valueCont.setAlign(LV_ALIGN_CENTER, 0, 0);
		}
		else
		{
			m_valueCont.setParent(m_sliderCont);
			m_valueCont.setAlign(LV_ALIGN_DEFAULT, 0, 0);
		}
		fitMinWidth();
	}

	void Slider::setTrackMinWidth(lv_coord_t width)
	{
		ZoneScoped;
		UI_LOCK();
		m_trackMinWidth = width;
		m_slider.setMinWidth(width);
		fitMinWidth();
	}
} // namespace UI
