/*
 * DsChoice.h
 *
 * <ds_choice>: a button showing the option chosen, with a chevron, that opens the shared choice dialog
 * (Prompts::askChoice) when tapped. The option picked reaches a `value_confirmed` action as its index
 * (ActionArgs::value()). Its attributes are in registerXml().
 *
 * With `side_by_side="true"` it shows its options instead as buttons joined in a box (the theme's setting_options and
 * setting_option), the chosen one checked, wherever they fit the room its parent gives it (a setting's row, say);
 * where they don't, it is the button and chevron. Whether they fit is worked out from the options' own titles in the
 * font in use, so it holds for any typeface, UI size, screen shape or translation.
 */

#pragma once

#include "UI/Lvgl/LvContainer.h"
#include "UI/Lvgl/LvLabel.h"
#include "UI/Lvgl/LvObj.h"
#include "UI/Widgets/Buttons/Button.h"
#include <memory>
#include "helix_xml.h"
#include <string>
#include <vector>

namespace UI::Xml
{
	class DsChoice : public LvObj
	{
	  public:
		/** Create a choice inside `parent`, with no options yet */
		DsChoice(const std::string& name, lv_obj_t* parent);

		/** Stop following the parent's size */
		~DsChoice() override;

		DsChoice(const DsChoice&) = delete;
		DsChoice& operator=(const DsChoice&) = delete;

		/** Register `<ds_choice>` with the XML engine */
		static void registerXml();

	  private:
		/** `<ds_choice>` create callback: create the C++ choice, deleted with its widget */
		static void* xmlCreate(lv_xml_parser_state_t* state, const char** attrs);

		/** `<ds_choice>` apply callback: lv_obj attributes, then the choice's own and its bindings */
		static void xmlApply(lv_xml_parser_state_t* state, const char** attrs);

		/** `bind_options` observer: take the subject's options */
		static void optionsObserverCb(lv_observer_t* observer, lv_subject_t* subject);

		/** `bind_selected` observer: show the subject's option chosen */
		static void selectedObserverCb(lv_observer_t* observer, lv_subject_t* subject);

		/** `bind_text` observer: show the subject's text instead of the option chosen */
		static void textObserverCb(lv_observer_t* observer, lv_subject_t* subject);

		/** Tapped: ask for one of the options */
		static void clickedCb(lv_event_t* e);

		/** Show the text to show: `bind_text`'s if bound, else the option chosen, else nothing */
		void showChosen();

		/** Open the choice dialog, marking the option chosen; the one picked is confirmed with `value_confirmed` */
		void ask();

		/** The user picked option `index`: show it, unless a subject says what is chosen, and confirm it */
		void pick(size_t index);

		/** Show the options as buttons side by side from now on, where they fit (`side_by_side`) */
		void showSideBySide();

		/**
		 * Give each option a button, checked if it is the one chosen: the buttons there are take the options' new
		 * text, and only those too many or too few are deleted or made
		 */
		void buildButtons();

		/** Check the button of the option chosen, and only it */
		void checkChosen();

		/** How wide the buttons are side by side, in their box, in the font in use; 0 if there are none */
		int32_t buttonsWidth() const;

		/** How wide it is showing the option chosen and the chevron, rather than the buttons */
		int32_t collapsedWidth() const;

		/**
		 * Side by side, keep its least width at collapsedWidth(), the least it can be whichever it shows, so what it is
		 * in (a ds_setting) knows how narrow it can be. Collapsed, that is its width anyway.
		 */
		void fitMinWidth();

		/** Show the buttons if they fit the parent's width, else the option chosen and the chevron */
		void fit();

		/** The parent's size, or a style (a font, a theme) changed: fit the buttons again */
		static void fitCb(lv_event_t* e);

		/** One of the buttons was tapped: pick its option */
		static void buttonClickedCb(lv_event_t* e);

		LvLabel m_label;						 // The option chosen, or `bind_text`'s text
		LvLabel m_chevron;						 // Says that tapping opens a choice
		std::vector<std::string> m_options;		 // The options, in order
		int32_t m_chosen = -1;					 // Index of the option shown chosen, or -1 for none
		bool m_chosenBound = false;				 // True if `bind_selected` says which is chosen
		bool m_textBound = false;				 // True if `bind_text` says what is shown
		std::string m_text;						 // `bind_text`'s text
		std::string m_title;					 // `title`: the dialog's title, if there is no `title_tag`
		std::string m_titleTag;					 // `title_tag`: the dialog title's translation key, or empty
		lv_obj_t* m_parent;						 // Whose width the buttons must fit; followed while side by side
		int32_t m_collapsedPadding = 0;			 // Its padding either side when it isn't showing the buttons
		std::unique_ptr<LvContainer> m_box;		 // `side_by_side`: the buttons' box; nullptr otherwise
		std::vector<std::unique_ptr<Button>> m_buttons; // `side_by_side`: a button per option, in order
		bool m_showingButtons = false; // Whether the buttons are shown rather than the option chosen (it starts not)
	};
} // namespace UI::Xml
