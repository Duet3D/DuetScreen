/*
 * DsSetting.cpp
 */

#include "DsSetting.h"
#include "UI/Styles/Styles.h"
#include "UI/Styles/UiSize.h"
#include "UI/Widgets/WidgetSupport.h"
#include "UI/Widgets/Widgets.h"
#include "UI/Xml/Runtime/Translations.h"
#include "src/xml/parsers/lv_xml_obj_parser.h"
#include "utils/utils.h"
#include <algorithm>
#include <string>

namespace UI::Xml
{
	using namespace WidgetSupport;

	namespace
	{
		/** The gap between the title and its badge, at the Standard size (see UiSize::px()) */
		constexpr lv_coord_t BADGE_GAP = 8;

		/**
		 * The least room the title and hint keep, at the Standard size, a short word or two a line, and never less than
		 * their longest word (fitTextMinWidth()): a control that would leave them less goes on a line of its own, under
		 * them, rather than squeezing them (on a narrow page, or at a larger UI size)
		 */
		constexpr lv_coord_t TEXT_MIN_WIDTH = 72;
	} // namespace

	DsSetting::DsSetting(const std::string& name, lv_obj_t* parent)
		: LvContainer(name, parent)
	{
		addStyle(Themes::getComponentStyles().setting_row);
		addStyle(Themes::getLvglStyles().pressed, LV_STATE_PRESSED);
		setHeight(LV_SIZE_CONTENT);
		setFlag(LV_OBJ_FLAG_SCROLLABLE, false);

		// The text passes taps on to the row
		m_text.setSize(LV_SIZE_CONTENT, LV_SIZE_CONTENT);
		m_text.setMinWidth(UiSize::px(TEXT_MIN_WIDTH));
		m_text.setStylePad(0);
		m_text.setFlexFlow(LV_FLEX_FLOW_COLUMN);
		m_text.setFlag(LV_OBJ_FLAG_CLICKABLE, false);
		m_text.setFlag(LV_OBJ_FLAG_SCROLLABLE, false);

		// A badge follows the title (see setBadge()); its width is fitTitle()'s
		m_heading.setHeight(LV_SIZE_CONTENT);
		m_heading.setStylePad(0);
		m_heading.setStylePad(UiSize::px(BADGE_GAP), 0, Padding::COLUMN);
		m_heading.setFlexFlow(LV_FLEX_FLOW_ROW);
		m_heading.setFlexAlign(LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
		m_heading.setFlag(LV_OBJ_FLAG_CLICKABLE, false);
		m_heading.setFlag(LV_OBJ_FLAG_SCROLLABLE, false);

		// The control beside the text, or under it if they don't fit side by side (see TEXT_MIN_WIDTH)
		setTitleOver(false);

		m_title.setLongMode(LV_LABEL_LONG_MODE_WRAP);
		m_title.addStyle(Themes::getComponentStyles().setting_title);
		m_title.setText("");

		m_badge.addStyle(Themes::getComponentStyles().setting_badge);
		setBadge("");

		m_hint.setWidth(LV_PCT(100));
		m_hint.setLongMode(LV_LABEL_LONG_MODE_WRAP);
		m_hint.addStyle(Themes::getComponentStyles().setting_hint);
		setHint("");

		lv_obj_add_event_cb(getRootPtr(), pressedCb, LV_EVENT_PRESSED, this);
		lv_obj_add_event_cb(getRootPtr(), clickedCb, LV_EVENT_CLICKED, this);
		lv_obj_add_event_cb(getRootPtr(), languageChangedCb, LV_EVENT_TRANSLATION_LANGUAGE_CHANGED, this);
		// Another typeface or size changes how wide the words are
		lv_obj_add_event_cb(m_title.getRootPtr(), textStyleChangedCb, LV_EVENT_STYLE_CHANGED, this);
		lv_obj_add_event_cb(m_hint.getRootPtr(), textStyleChangedCb, LV_EVENT_STYLE_CHANGED, this);
		// A title as wide as its text, up to the whole line (with a badge), measures itself against the line's width
		// when it is laid out: LVGL doesn't measure it again when the line widens, so it would stay wrapped as narrow
		// as the line was on an earlier pass
		lv_obj_add_event_cb(m_heading.getRootPtr(), headingSizeChangedCb, LV_EVENT_SIZE_CHANGED, this);
		// Its least width follows its text's and its controls' (fitMinWidth())
		lv_obj_add_event_cb(getRootPtr(), layoutChangedCb, LV_EVENT_LAYOUT_CHANGED, this);
	}

	void DsSetting::registerXml()
	{
		Widgets::add(
			{.name = "ds_setting",
			 .extends = "lv_obj",
			 .description =
				 "One setting, a row: its title, a hint under it if it has one, then its control, the children written "
				 "inside it, at the end of the row. Tapping the row anywhere works the control as tapping it would, if "
				 "it is a switch, a button or a `<ds_choice>`. In a group, an `lv_obj` with the `setting_group` style "
				 "under a label with the `setting_group_title` style. In a dialog's list, add the `dialog_row` style.",
			 .example = R"(<ds_setting title_tag="tr.settings.show_confirmation_dialogs"
			hint="Ask first before actions that change the machine">
	<ds_toggle>
		<bind_state_if_eq subject="source.settings.confirmations" state="checked" ref_value="1"/>
		<action trigger="value_changed" name="actions.settings.set" arg="confirmations"/>
	</ds_toggle>
</ds_setting>)",
			 .attributes =
				 {{"title", "The setting's title, if there is no `title_tag` or `bind_title`"},
				  {"title_tag", "Translation key for the title; follows language changes", AttributeKind::Translation},
				  {"bind_title", "Follow a text subject for the title", AttributeKind::Subject},
				  {"hint",
				   "A line under the title saying more about the setting, if there is no `hint_tag` or `bind_hint`"},
				  {"hint_tag", "Translation key for the hint; follows language changes", AttributeKind::Translation},
				  {"badge",
				   "A word after the title saying what sort of setting it is, e.g. \"Advanced\", if there is no "
				   "`badge_tag`"},
				  {"badge_tag", "Translation key for the badge; follows language changes", AttributeKind::Translation},
				  {"bind_hint",
				   "Follow a text subject for the hint, e.g. how something went; no hint while it is empty",
				   AttributeKind::Subject},
				  {"title_over",
				   "\"true\" to put the control under the title rather than at the end of the row: for a few "
				   "settings side by side in a row, each as wide as its title or its control needs (default false)"}},
			 .exampleSubjects = {{"source.settings.confirmations", "int", "1"}}},
			xmlCreate,
			xmlApply);
	}

	lv_obj_t* DsSetting::control() const
	{
		const uint32_t count = lv_obj_get_child_count(getRootPtr());
		for (uint32_t i = 0; i < count; i++)
		{
			lv_obj_t* child = lv_obj_get_child(getRootPtr(), static_cast<int32_t>(i));
			if (child == m_text.getRootPtr() || lv_obj_has_flag(child, LV_OBJ_FLAG_HIDDEN))
			{
				continue;
			}
			if (lv_obj_has_flag(child, LV_OBJ_FLAG_CHECKABLE) || lv_obj_check_type(child, &lv_button_class))
			{
				return child;
			}
		}
		return nullptr;
	}

	void DsSetting::setTitleOver(bool over)
	{
		if (over)
		{
			setFlexFlow(LV_FLEX_FLOW_COLUMN);
			setFlexAlign(LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
			m_text.setFlexGrow(0);
		}
		else
		{
			setFlexFlow(LV_FLEX_FLOW_ROW_WRAP);
			setFlexAlign(LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
			m_text.setFlexGrow(1);
		}
		m_titleOver = over;
		fitTitle();
	}

	void* DsSetting::xmlCreate(lv_xml_parser_state_t* state, const char** attrs)
	{
		auto* setting = new DsSetting(attrOr(attrs, "name", "setting"), parentOf(state));
		deleteWith(setting->getRootPtr(), setting);
		return setting->getRootPtr();
	}

	void DsSetting::xmlApply(lv_xml_parser_state_t* state, const char** attrs)
	{
		lv_xml_obj_apply(state, attrs);

		auto* setting = static_cast<DsSetting*>(LvObj::fromPtr(itemOf(state)));
		if (const char* over = lv_xml_get_value_of(attrs, "title_over"))
		{
			setting->setTitleOver(lv_xml_to_bool(over));
		}
		if (const char* tag = lv_xml_get_value_of(attrs, "title_tag"))
		{
			setting->m_titleTag = tag;
			setting->setTitle(Translations::translate(tag));
		}
		else if (const char* title = lv_xml_get_value_of(attrs, "title"))
		{
			setting->setTitle(title);
		}
		if (lv_subject_t* subject = findSubject(state, attrs, "bind_title"))
		{
			lv_subject_add_observer_obj(subject, titleObserverCb, setting->getRootPtr(), setting);
		}

		if (const char* tag = lv_xml_get_value_of(attrs, "hint_tag"))
		{
			setting->m_hintTag = tag;
			setting->setHint(Translations::translate(tag));
		}
		else if (const char* hint = lv_xml_get_value_of(attrs, "hint"))
		{
			setting->setHint(hint);
		}
		if (const char* tag = lv_xml_get_value_of(attrs, "badge_tag"))
		{
			setting->m_badgeTag = tag;
			setting->setBadge(Translations::translate(tag));
		}
		else if (const char* badge = lv_xml_get_value_of(attrs, "badge"))
		{
			setting->setBadge(badge);
		}
		if (lv_subject_t* subject = findSubject(state, attrs, "bind_hint"))
		{
			lv_subject_add_observer_obj(subject, hintObserverCb, setting->getRootPtr(), setting);
		}
	}

	void DsSetting::hintObserverCb(lv_observer_t* observer, lv_subject_t* subject)
	{
		auto* setting = static_cast<DsSetting*>(lv_observer_get_user_data(observer));
		setting->setHint(lv_subject_get_string(subject));
	}

	void DsSetting::titleObserverCb(lv_observer_t* observer, lv_subject_t* subject)
	{
		auto* setting = static_cast<DsSetting*>(lv_observer_get_user_data(observer));
		setting->setTitle(lv_subject_get_string(subject));
	}

	void DsSetting::languageChangedCb(lv_event_t* e)
	{
		auto* setting = static_cast<DsSetting*>(lv_event_get_user_data(e));
		if (!setting->m_titleTag.empty())
		{
			setting->setTitle(Translations::translate(setting->m_titleTag));
		}
		if (!setting->m_hintTag.empty())
		{
			setting->setHint(Translations::translate(setting->m_hintTag));
		}
		if (!setting->m_badgeTag.empty())
		{
			setting->setBadge(Translations::translate(setting->m_badgeTag));
		}
	}

	void DsSetting::pressedCb(lv_event_t* e)
	{
		const auto* setting = static_cast<DsSetting*>(lv_event_get_user_data(e));
		if (setting->control() == nullptr)
		{
			lv_obj_remove_state(setting->getRootPtr(), LV_STATE_PRESSED);
		}
	}

	void DsSetting::clickedCb(lv_event_t* e)
	{
		const auto* setting = static_cast<DsSetting*>(lv_event_get_user_data(e));
		lv_obj_t* control = setting->control();
		if (control == nullptr || lv_obj_has_state(control, LV_STATE_DISABLED))
		{
			return;
		}
		if (lv_obj_has_flag(control, LV_OBJ_FLAG_CHECKABLE))
		{
			// As a tap on the control: LVGL turns it over when it is released, then says it changed
			if (lv_obj_has_state(control, LV_STATE_CHECKED))
			{
				lv_obj_remove_state(control, LV_STATE_CHECKED);
			}
			else
			{
				lv_obj_add_state(control, LV_STATE_CHECKED);
			}
			lv_obj_send_event(control, LV_EVENT_VALUE_CHANGED, nullptr);
		}
		else
		{
			lv_obj_send_event(control, LV_EVENT_CLICKED, nullptr);
		}
	}

	void DsSetting::setBadge(std::string_view badge)
	{
		m_badge.setText(utils::toUpper(badge));
		m_badge.setFlag(LV_OBJ_FLAG_HIDDEN, badge.empty());
		fitTitle();
	}

	void DsSetting::fitTitle()
	{
		if (m_titleOver)
		{
			// Over its control, the title is as wide as its text, never wrapping, and so the setting is: a share of a
			// row is never less than that
			m_heading.setWidth(LV_SIZE_CONTENT);
			m_title.setWidth(LV_SIZE_CONTENT);
			m_title.removeLocalStyleProp(LV_STYLE_MAX_WIDTH);
			return;
		}
		m_heading.setWidth(LV_PCT(100));
		// Alone, the title takes the whole line and wraps in it; with a badge, it is as wide as its text, up to the
		// whole line, so the badge sits right after it
		if (m_badge.hasFlag(LV_OBJ_FLAG_HIDDEN))
		{
			m_title.setWidth(LV_PCT(100));
			m_title.removeLocalStyleProp(LV_STYLE_MAX_WIDTH);
		}
		else
		{
			m_title.setWidth(LV_SIZE_CONTENT);
			m_title.setMaxWidth(LV_PCT(100));
		}
	}

	void DsSetting::setTitle(std::string_view title)
	{
		m_title.setText(title);
		fitTextMinWidth();
	}

	void DsSetting::setHint(std::string_view hint)
	{
		m_hint.setText(hint);
		m_hint.setFlag(LV_OBJ_FLAG_HIDDEN, hint.empty());
		fitTextMinWidth();
	}

	int32_t DsSetting::longestWord(const LvLabel& label)
	{
		lv_obj_t* obj = label.getRootPtr();
		if (lv_obj_has_flag(obj, LV_OBJ_FLAG_HIDDEN))
		{
			return 0;
		}
		const lv_font_t* font = lv_obj_get_style_text_font(obj, LV_PART_MAIN);
		const int32_t letterSpace = lv_obj_get_style_text_letter_space(obj, LV_PART_MAIN);
		const std::string_view text = lv_label_get_text(obj);
		int32_t longest = 0;
		size_t start = 0;
		while (start < text.size())
		{
			size_t end = text.find_first_of(" \n", start);
			if (end == std::string_view::npos)
			{
				end = text.size();
			}
			if (end > start)
			{
				const std::string word(text.substr(start, end - start));
				lv_point_t size;
				lv_text_get_size(&size, word.c_str(), font, letterSpace, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
				longest = std::max(longest, size.x);
			}
			start = end + 1;
		}
		return longest;
	}

	void DsSetting::fitTextMinWidth()
	{
		const int32_t width = std::max({UiSize::px(TEXT_MIN_WIDTH), longestWord(m_title), longestWord(m_hint)});
		if (lv_obj_get_style_min_width(m_text.getRootPtr(), LV_PART_MAIN) != width)
		{
			m_text.setMinWidth(width);
		}
	}

	void DsSetting::fitMinWidth()
	{
		lv_obj_t* root = getRootPtr();
		// The text's least: its longest word; over the control, all of the title, which doesn't wrap there
		int32_t widest = m_titleOver ? lv_obj_get_width(m_text.getRootPtr())
									 : lv_obj_get_style_min_width(m_text.getRootPtr(), LV_PART_MAIN);
		const uint32_t count = lv_obj_get_child_count(root);
		for (uint32_t i = 0; i < count; i++)
		{
			lv_obj_t* child = lv_obj_get_child(root, static_cast<int32_t>(i));
			if (child == m_text.getRootPtr() || lv_obj_has_flag(child, LV_OBJ_FLAG_HIDDEN) ||
				lv_obj_has_flag(child, LV_OBJ_FLAG_FLOATING))
			{
				continue;
			}
			// A control that fits itself to its room (a slider, a choice side by side) says how narrow it can be
			// with its least width; one sized as a share of the setting is no wider than that either; any other
			// is as wide as it is
			const int32_t min = lv_obj_get_style_min_width(child, LV_PART_MAIN);
			const bool minSet = min > 0 && !LV_COORD_IS_PCT(min) && min != LV_SIZE_CONTENT;
			int32_t least = lv_obj_get_width(child);
			if (minSet)
			{
				least = min;
			}
			else if (LV_COORD_IS_PCT(lv_obj_get_style_width(child, LV_PART_MAIN)))
			{
				least = 0;
			}
			widest = std::max(widest, least);
		}
		const int32_t needed =
			widest + lv_obj_get_style_space_left(root, LV_PART_MAIN) + lv_obj_get_style_space_right(root, LV_PART_MAIN);
		if (lv_obj_get_style_min_width(root, LV_PART_MAIN) != needed)
		{
			lv_obj_set_style_min_width(root, needed, LV_PART_MAIN);
		}
	}

	void DsSetting::headingSizeChangedCb(lv_event_t* e)
	{
		// The label caches its size: setting no text measures its text again, keeping it
		lv_label_set_text(static_cast<DsSetting*>(lv_event_get_user_data(e))->m_title.getRootPtr(), nullptr);
	}

	void DsSetting::layoutChangedCb(lv_event_t* e)
	{
		static_cast<DsSetting*>(lv_event_get_user_data(e))->fitMinWidth();
	}

	void DsSetting::textStyleChangedCb(lv_event_t* e)
	{
		static_cast<DsSetting*>(lv_event_get_user_data(e))->fitTextMinWidth();
	}
} // namespace UI::Xml
