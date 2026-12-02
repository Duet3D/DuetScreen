/*
 * DsChoice.cpp
 */

#include "DsChoice.h"
#include "UI/Styles/Styles.h"
#include "UI/Widgets/WidgetSupport.h"
#include "UI/Widgets/Widgets.h"
#include "UI/Xml/Dialogs/Prompts.h"
#include "UI/Xml/Runtime/Translations.h"
#include "UI/Xml/View/Actions.h"
#include "src/xml/parsers/lv_xml_obj_parser.h"
#include <algorithm>
#include <charconv>
#include <fmt/format.h>

namespace UI::Xml
{
	using namespace WidgetSupport;

	DsChoice::DsChoice(const std::string& name, lv_obj_t* parent)
		: LvObj(lv_button_create, name, parent)
		, m_label("label", getRoot())
		, m_chevron("chevron", getRoot())
		, m_parent(parent)
	{
		setUserData(this);
		setFlexFlow(LV_FLEX_FLOW_ROW);
		setFlexAlign(LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

		// The label takes the room the chevron leaves, but never less than its text, so a choice sized to its
		// content fits the text on one line
		m_label.setSize(LV_SIZE_CONTENT, LV_SIZE_CONTENT);
		m_label.setFlexGrow(1);
		m_label.setMinWidth(LV_SIZE_CONTENT);
		m_label.setLongMode(LV_LABEL_LONG_MODE_DOTS);
		m_label.setText("");

		m_chevron.setText(LV_SYMBOL_RIGHT);
		m_chevron.addStyle(Themes::getLvglStyles().text_muted);

		lv_obj_add_event_cb(getRootPtr(), clickedCb, LV_EVENT_CLICKED, this);
	}

	DsChoice::~DsChoice()
	{
		if (m_box && m_parent != nullptr)
		{
			lv_obj_remove_event_cb_with_user_data(m_parent, fitCb, this);
		}
	}

	void DsChoice::registerXml()
	{
		Widgets::add(
			{.name = "ds_choice",
			 .extends = "lv_obj",
			 .description =
				 "A button showing the option chosen, with a chevron. Tapping it opens the choice dialog, with the "
				 "option chosen marked; the option picked reaches a `value_confirmed` action as its index "
				 "(ActionArgs::value()). It shows what `bind_selected` says is chosen, so the action sets that "
				 "subject; without `bind_selected` it shows the option picked.",
			 .example = R"(<ds_choice title_tag="tr.settings.language" bind_options="source.settings.language_options"
		   bind_selected="source.settings.language" width="300">
	<action trigger="value_confirmed" name="actions.settings.set" arg="language"/>
</ds_choice>)",
			 .attributes = {{"bind_options",
							 "Follow a text subject holding the options, one per line",
							 AttributeKind::Subject},
							{"bind_selected",
							 "Follow an int subject for the index of the option chosen; -1 for none",
							 AttributeKind::Subject},
							{"bind_text",
							 "Follow a text subject shown instead of the option chosen, e.g. the filament loaded",
							 AttributeKind::Subject},
							{"side_by_side",
							 "\"true\" to show the options as buttons joined side by side, the chosen one checked, "
							 "wherever they fit the room the parent gives them; else the option chosen and a chevron "
							 "(default false)"},
							{"title", "The choice dialog's title, if there is no `title_tag`"},
							{"title_tag", "Translation key for the choice dialog's title", AttributeKind::Translation}},
			 .exampleSubjects = {{"source.settings.language_options", "string", "English (UK)\nDeutsch\nFrançais"},
								 {"source.settings.language", "int", "0"}}},
			xmlCreate,
			xmlApply);
	}

	void* DsChoice::xmlCreate(lv_xml_parser_state_t* state, const char** attrs)
	{
		auto* choice = new DsChoice(attrOr(attrs, "name", "choice"), parentOf(state));
		deleteWith(choice->getRootPtr(), choice);
		return choice->getRootPtr();
	}

	void DsChoice::xmlApply(lv_xml_parser_state_t* state, const char** attrs)
	{
		lv_xml_obj_apply(state, attrs);

		lv_obj_t* root = itemOf(state);
		auto* choice = static_cast<DsChoice*>(LvObj::fromPtr(root));
		if (const char* title = lv_xml_get_value_of(attrs, "title"))
		{
			choice->m_title = title;
		}
		if (const char* tag = lv_xml_get_value_of(attrs, "title_tag"))
		{
			choice->m_titleTag = tag;
		}
		if (lv_xml_to_bool(attrOr(attrs, "side_by_side", "false")))
		{
			choice->showSideBySide();
		}

		// The options come first, so the option chosen can be found among them
		if (lv_subject_t* subject = findSubject(state, attrs, "bind_options"))
		{
			lv_subject_add_observer_obj(subject, optionsObserverCb, root, choice);
		}
		if (lv_subject_t* subject = findSubject(state, attrs, "bind_selected"))
		{
			choice->m_chosenBound = true;
			lv_subject_add_observer_obj(subject, selectedObserverCb, root, choice);
		}
		if (lv_subject_t* subject = findSubject(state, attrs, "bind_text"))
		{
			choice->m_textBound = true;
			lv_subject_add_observer_obj(subject, textObserverCb, root, choice);
		}
	}

	void DsChoice::optionsObserverCb(lv_observer_t* observer, lv_subject_t* subject)
	{
		auto& choice = *static_cast<DsChoice*>(lv_observer_get_user_data(observer));
		choice.m_options.clear();
		const std::string_view options = lv_subject_get_string(subject);
		size_t start = 0;
		while (start < options.size())
		{
			const size_t end = std::min(options.find('\n', start), options.size());
			choice.m_options.emplace_back(options.substr(start, end - start));
			start = end + 1;
		}
		choice.showChosen();
		choice.buildButtons();
	}

	void DsChoice::selectedObserverCb(lv_observer_t* observer, lv_subject_t* subject)
	{
		auto& choice = *static_cast<DsChoice*>(lv_observer_get_user_data(observer));
		choice.m_chosen = lv_subject_get_int(subject);
		choice.showChosen();
		choice.checkChosen();
	}

	void DsChoice::textObserverCb(lv_observer_t* observer, lv_subject_t* subject)
	{
		auto& choice = *static_cast<DsChoice*>(lv_observer_get_user_data(observer));
		choice.m_text = lv_subject_get_string(subject);
		choice.showChosen();
	}

	void DsChoice::clickedCb(lv_event_t* e)
	{
		static_cast<DsChoice*>(lv_event_get_user_data(e))->ask();
	}

	void DsChoice::showChosen()
	{
		if (m_textBound)
		{
			m_label.setText(m_text);
		}
		else if (m_chosen >= 0 && static_cast<size_t>(m_chosen) < m_options.size())
		{
			m_label.setText(m_options[static_cast<size_t>(m_chosen)]);
		}
		else
		{
			m_label.setText("");
		}
		fitMinWidth();
	}

	void DsChoice::ask()
	{
		Prompts::ChoiceRequest request{.title = m_titleTag.empty() ? m_title : Translations::translate(m_titleTag),
									   .chosen = std::to_string(m_chosen),
									   .onChoose =
										   [this](const std::string& value)
									   {
										   size_t index = 0;
										   const auto [ptr, ec] =
											   std::from_chars(value.data(), value.data() + value.size(), index);
										   if (ec == std::errc() && index < m_options.size())
										   {
											   pick(index);
										   }
									   },
									   .asker = getRootPtr()};
		request.choices.reserve(m_options.size());
		for (size_t i = 0; i < m_options.size(); i++)
		{
			request.choices.push_back({.value = std::to_string(i), .title = m_options[i]});
		}
		Prompts::askChoice(std::move(request));
	}

	void DsChoice::pick(size_t index)
	{
		if (!m_chosenBound)
		{
			m_chosen = static_cast<int32_t>(index);
			showChosen();
			checkChosen();
		}
		float value = static_cast<float>(index);
		lv_obj_send_event(getRootPtr(), Actions::valueConfirmedEvent(), &value);
	}
	void DsChoice::showSideBySide()
	{
		if (m_box)
		{
			return;
		}
		m_box = std::make_unique<LvContainer>("options", getRoot());
		m_box->addStyle(Themes::getComponentStyles().setting_options);
		m_box->setFlag(LV_OBJ_FLAG_SCROLLABLE, false);
		m_box->hide();
		// The buttons fit the room the parent gives the choice, whatever the choice's own size
		if (m_parent != nullptr)
		{
			lv_obj_add_event_cb(m_parent, fitCb, LV_EVENT_SIZE_CHANGED, this);
		}
		lv_obj_add_event_cb(getRootPtr(), fitCb, LV_EVENT_STYLE_CHANGED, this);
		buildButtons();
	}

	void DsChoice::buildButtons()
	{
		if (!m_box)
		{
			return;
		}
		// Renamed rather than made again, so the option just tapped (whose action may change the options' text, as
		// the file browser's sort arrow does) keeps its button, and the focus
		for (size_t i = 0; i < std::min(m_options.size(), m_buttons.size()); i++)
		{
			m_buttons[i]->setText(m_options[i]);
		}
		// Deleting a button with the focus moves it on, which may lay the screen out and so call fit(): each is out of
		// m_buttons before it goes, so fit() sees only buttons there are
		while (m_buttons.size() > m_options.size())
		{
			const std::unique_ptr<Button> gone = std::move(m_buttons.back());
			m_buttons.pop_back();
		}
		for (size_t i = m_buttons.size(); i < m_options.size(); i++)
		{
			auto button = std::make_unique<Button>(fmt::format("option_{:d}", i), *m_box, m_options[i]);
			button->addStyle(Themes::getComponentStyles().setting_option);
			lv_obj_add_event_cb(button->getRootPtr(), buttonClickedCb, LV_EVENT_CLICKED, this);
			m_buttons.push_back(std::move(button));
		}
		checkChosen();
		fit();
	}

	void DsChoice::checkChosen()
	{
		for (size_t i = 0; i < m_buttons.size(); i++)
		{
			m_buttons[i]->setState(LV_STATE_CHECKED, static_cast<int32_t>(i) == m_chosen);
		}
	}

	int32_t DsChoice::buttonsWidth() const
	{
		if (!m_box || m_buttons.empty())
		{
			return 0;
		}
		lv_obj_t* box = m_box->getRootPtr();
		int32_t width =
			lv_obj_get_style_space_left(box, LV_PART_MAIN) + lv_obj_get_style_space_right(box, LV_PART_MAIN);
		width += static_cast<int32_t>(m_buttons.size() - 1) * lv_obj_get_style_pad_column(box, LV_PART_MAIN);
		for (size_t i = 0; i < m_buttons.size(); i++)
		{
			lv_obj_t* button = m_buttons[i]->getRootPtr();
			const lv_font_t* font = lv_obj_get_style_text_font(button, LV_PART_MAIN);
			const int32_t letterSpace = lv_obj_get_style_text_letter_space(button, LV_PART_MAIN);
			lv_point_t text{};
			// The button's own text: while the buttons are being changed, the options may be more or fewer
			const std::string label(m_buttons[i]->getText());
			lv_text_get_size(&text, label.c_str(), font, letterSpace, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
			const int32_t natural = text.x + lv_obj_get_style_space_left(button, LV_PART_MAIN) +
									lv_obj_get_style_space_right(button, LV_PART_MAIN);
			width += std::max(natural, lv_obj_get_style_min_width(button, LV_PART_MAIN));
		}
		return width;
	}

	int32_t DsChoice::collapsedWidth() const
	{
		auto textWidth = [](const LvLabel& label, const std::string& text)
		{
			lv_obj_t* obj = label.getRootPtr();
			lv_point_t size{};
			lv_text_get_size(&size,
							 text.c_str(),
							 lv_obj_get_style_text_font(obj, LV_PART_MAIN),
							 lv_obj_get_style_text_letter_space(obj, LV_PART_MAIN),
							 0,
							 LV_COORD_MAX,
							 LV_TEXT_FLAG_NONE);
			return size.x;
		};
		return textWidth(m_label, lv_label_get_text(m_label.getRootPtr())) +
			   lv_obj_get_style_pad_column(getRootPtr(), LV_PART_MAIN) +
			   textWidth(m_chevron, lv_label_get_text(m_chevron.getRootPtr())) + m_collapsedPadding;
	}

	void DsChoice::fitMinWidth()
	{
		// Only a choice that may show its buttons side by side changes width with its room
		if (!m_box)
		{
			return;
		}
		lv_obj_t* root = getRootPtr();
		// Its padding as it is when collapsed: side by side, the box has none around it
		if (!m_showingButtons)
		{
			m_collapsedPadding =
				lv_obj_get_style_space_left(root, LV_PART_MAIN) + lv_obj_get_style_space_right(root, LV_PART_MAIN);
		}
		if (const int32_t least = collapsedWidth(); lv_obj_get_style_min_width(root, LV_PART_MAIN) != least)
		{
			lv_obj_set_style_min_width(root, least, LV_PART_MAIN);
		}
	}

	void DsChoice::fit()
	{
		if (!m_box || m_parent == nullptr)
		{
			return;
		}
		lv_obj_t* root = getRootPtr();
		fitMinWidth();
		const int32_t needed = buttonsWidth() + lv_obj_get_style_space_left(root, LV_PART_MAIN) +
							   lv_obj_get_style_space_right(root, LV_PART_MAIN);
		const bool buttons = !m_buttons.empty() && needed <= lv_obj_get_content_width(m_parent);
		if (buttons == m_showingButtons)
		{
			return; // Already so; and changing it below changes styles, which call this again
		}
		m_showingButtons = buttons;
		// The box is where the choice is, with none of the choice's own padding around it
		if (buttons)
		{
			addStyle(Themes::getLvglStyles().pad_zero);
		}
		else
		{
			removeStyle(Themes::getLvglStyles().pad_zero);
		}
		m_box->setVisible(buttons);
		m_label.setVisible(!buttons);
		m_chevron.setVisible(!buttons);
		// Side by side, a tap is on an option's button: the choice itself opens nothing
		setFlag(LV_OBJ_FLAG_CLICKABLE, !buttons);
	}

	void DsChoice::fitCb(lv_event_t* e)
	{
		static_cast<DsChoice*>(lv_event_get_user_data(e))->fit();
	}

	void DsChoice::buttonClickedCb(lv_event_t* e)
	{
		auto& choice = *static_cast<DsChoice*>(lv_event_get_user_data(e));
		const auto* target = static_cast<lv_obj_t*>(lv_event_get_current_target(e));
		for (size_t i = 0; i < choice.m_buttons.size(); i++)
		{
			if (choice.m_buttons[i]->getRootPtr() == target)
			{
				choice.pick(i);
				return;
			}
		}
	}
} // namespace UI::Xml
