#pragma once

#include "UI/Widgets/Display/Icon.h"
#include "UI/Lvgl/LvLabel.h"
#include "UI/Core/View.h"
#include "lvgl/lvgl.h"

namespace UI
{
	class Button : public LvObj
	{
	  public:
		Button(const std::string& name, LvObj& parent);
		Button(const std::string& name, LvObj& parent, std::string_view text);
		Button(const std::string& name, LvObj& parent, std::string_view text, layout_t layout);
		/** For widgets built by the XML engine, whose parent has no C++ wrapper */
		Button(const std::string& name, lv_obj_t* parent, std::string_view text);

		void setText(std::string_view text);
		std::string_view getText() const { return m_text; }
		void addClickedCallback(lv_event_cb_t event_cb, void* user_data);
		void addClickedCallback(std::function<void(lv_event_t*)> event_cb);
		void setIcon(std::string_view icon_path);
		void setFixedIcon(const std::string& icon_path);
		void clearIcon();
		/**
		 * Put the icon before the text, `iconSize` square, both in a row from the start (true); or over the text, as
		 * wide as the button, both centred (false, as a button starts)
		 */
		void setIconBeforeText(bool before, lv_coord_t iconSize = 0);
		/**
		 * Keep the text to one line (true): text too wide for the button ends in "…" rather than wrapping onto the
		 * next. False, as a button starts, lets it wrap.
		 */
		void setOneLine(bool oneLine);
		void setCheckable(bool checkable);
		void setChecked(const bool checked);
		bool getChecked() const;
		void setDisabled(bool disabled);

		LvLabel& getLabel() { return m_label; }
		lv_obj_t* getButton() const { return getRootPtr(); }
		Icon& getIcon() { return m_icon; }

	  private:
		void init(std::string_view text);
		void updateIconVisibility();

		/**
		 * Size the label to the button: as wide as its text if the button is sized to its content, else the button's
		 * width; one line high if setOneLine(), else as tall as its text or the button allows
		 */
		void fitLabel();

		Icon m_icon;
		LvLabel m_label;
		std::string m_text;		// The text given to setText(), whole (getText())
		bool m_oneLine = false; // Whether the text is kept to one line (setOneLine())
	};
} // namespace UI
