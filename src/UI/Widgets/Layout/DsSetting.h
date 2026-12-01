/*
 * DsSetting.h
 *
 * <ds_setting>: one setting, a row: its title, with a badge after it if it has one (e.g. "Advanced"), and under it a
 * hint if it has one, then whatever changes it (its children, at the end of the row, or under the title with
 * `title_over`). Tapping the row anywhere works its control, as tapping the control would, if that
 * is a switch, a button or a choice. Its attributes are in registerXml().
 */

#pragma once

#include "UI/Lvgl/LvContainer.h"
#include "UI/Lvgl/LvLabel.h"
#include "helix_xml.h"
#include <string>

namespace UI::Xml
{
	class DsSetting : public LvContainer
	{
	  public:
		/** Create a setting, with no title or control yet, inside `parent` */
		DsSetting(const std::string& name, lv_obj_t* parent);

		/** Register `<ds_setting>` with the XML engine */
		static void registerXml();

		/**
		 * The control that tapping the row works: the first child shown after the title that is a switch (or anything
		 * else checkable), a button or a choice; nullptr if there is none
		 */
		lv_obj_t* control() const;

		/**
		 * Put the control under the title (and hint), at its start, rather than at the end of the row: for settings
		 * side by side, a few in a row, each as wide as its title or its control
		 */
		void setTitleOver(bool over);

	  private:
		/** `<ds_setting>` create callback: create the C++ setting, deleted with its widget */
		static void* xmlCreate(lv_xml_parser_state_t* state, const char** attrs);

		/** `<ds_setting>` apply callback: lv_obj attributes, then the title and hint */
		static void xmlApply(lv_xml_parser_state_t* state, const char** attrs);

		/** `bind_title` observer: show the subject's text as the title */
		static void titleObserverCb(lv_observer_t* observer, lv_subject_t* subject);


		/** `bind_hint` observer: show the subject's text as the hint, or no hint if it is empty */
		static void hintObserverCb(lv_observer_t* observer, lv_subject_t* subject);

		/** Translate the title and hint again after a language change */
		static void languageChangedCb(lv_event_t* e);

		/** Pressed: look pressed only if tapping works a control */
		static void pressedCb(lv_event_t* e);

		/** Tapped (not on its control): work the control, as tapping it would */
		static void clickedCb(lv_event_t* e);

		/** Show `title` as the title */
		void setTitle(std::string_view title);

		/** How wide `label`'s longest word is, in its font; 0 if it is hidden */
		static int32_t longestWord(const LvLabel& label);

		/**
		 * Keep the title and hint at least as wide as their longest word (and TEXT_MIN_WIDTH), so they wrap only
		 * between words: run when either changes, or their font does
		 */
		void fitTextMinWidth();

		/**
		 * Keep the setting at least as wide as it can wrap to, and no wider: its text's least (the longest word) or
		 * its widest control, whichever is wider, and its padding. A setting sharing a row with others narrows to that,
		 * its control going under its title if need be, but never cuts either off.
		 */
		void fitMinWidth();

		/** The title's line changed width: measure the title against it again */
		static void headingSizeChangedCb(lv_event_t* e);

		/** Its children were laid out again, perhaps another size: fit its least width again */
		static void layoutChangedCb(lv_event_t* e);

		/** The title's or hint's style changed, perhaps its font: fit the text's least width again */
		static void textStyleChangedCb(lv_event_t* e);

		/** Show `hint` under the title, or no hint if it is empty */
		void setHint(std::string_view hint);

		/** Show `badge`, in capitals, after the title, or no badge if it is empty */
		void setBadge(std::string_view badge);

		/** Size the title for where it is: over the control (setTitleOver()), or beside it, with or without a badge */
		void fitTitle();

		LvContainer m_text{"titles", getRoot()};  // The title over the hint, taking the room the control leaves
		LvContainer m_heading{"heading", m_text}; // The title and its badge
		LvLabel m_title{"title", m_heading};	  // What the setting is
		LvLabel m_badge{"badge", m_heading};	  // What sort of setting it is, e.g. "Advanced", if that needs saying
		LvLabel m_hint{"hint", m_text};			  // More about it, if it needs saying
		std::string m_titleTag;					  // `title_tag`, or empty if the title isn't translated
		std::string m_hintTag;					  // `hint_tag`, or empty if the hint isn't translated
		std::string m_badgeTag;					  // `badge_tag`, or empty if the badge isn't translated
		bool m_titleOver = false;				  // Whether the control is under the title (setTitleOver())
	};
} // namespace UI::Xml
