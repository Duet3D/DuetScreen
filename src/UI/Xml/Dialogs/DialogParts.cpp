/*
 * DialogParts.cpp
 */

#include "DialogParts.h"
#include "UI/Styles/Styles.h"
#include "UI/Widgets/WidgetSupport.h"
#include "UI/Widgets/Widgets.h"
#include "UI/Xml/View/Actions.h"
#include "src/xml/parsers/lv_xml_obj_parser.h"
#include <algorithm>
#include <map>

namespace UI::Xml::DialogParts
{
	using namespace WidgetSupport;

	namespace
	{
		/** A part: which it is, and the content it is written in */
		struct Written
		{
			Part part;		   // Which part it is
			lv_obj_t* content; // The content it is written in, wherever it is shown
		};

		/** Every part */
		std::map<lv_obj_t*, Written>& parts()
		{
			static std::map<lv_obj_t*, Written> s_parts;
			return s_parts;
		}

		/** A part is deleted: forget it */
		void deletedCb(lv_event_t* e)
		{
			parts().erase(lv_event_get_target_obj(e));
		}

		/** A part `part` of the content being built, styled `style` */
		lv_obj_t* create(lv_xml_parser_state_t* state, Part part, const lv_style_t* style)
		{
			lv_obj_t* content = parentOf(state);
			lv_obj_t* obj = lv_obj_create(content);
			lv_obj_remove_style_all(obj);
			lv_obj_add_style(obj, style, LV_PART_MAIN);
			lv_obj_remove_flag(obj, LV_OBJ_FLAG_SCROLLABLE);
			// Shown on the card rather than in the content, its actions still look outwards from it
			Actions::setOwner(obj, content);
			parts()[obj] = {.part = part, .content = content};
			lv_obj_add_event_cb(obj, deletedCb, LV_EVENT_DELETE, nullptr);
			return obj;
		}

		/** `<ds_dialog_header>` create callback: a row, between the header's title and its close button */
		void* headerCreate(lv_xml_parser_state_t* state, const char** /* attrs */)
		{
			return create(state, Part::header, Themes::getComponentStyles().dialog_header_items);
		}

		/** `<ds_dialog_footer>` create callback: a row of buttons, the main one last */
		void* footerCreate(lv_xml_parser_state_t* state, const char** /* attrs */)
		{
			return create(state, Part::footer, Themes::getComponentStyles().dialog_footer);
		}

		/** A part's apply callback: lv_obj attributes */
		void xmlApply(lv_xml_parser_state_t* state, const char** attrs)
		{
			lv_xml_obj_apply(state, attrs);
		}
	} // namespace

	void registerXml()
	{
		Widgets::add(
			{.name = "ds_dialog_header",
			 .extends = "lv_obj",
			 .description =
				 "What a dialog step has to say or do about all of it, written in a `<ds_dialog>` or a prompt: a row, "
				 "shown in the card's header between the step's title and the close button while the step shows, "
				 "e.g. the state of what the dialog is about and a button acting on it. Styled `dialog_header_items`.",
			 .example = R"(<ds_dialog_header>
	<lv_label name="in_use" translation_tag="tr.tools.in_use">
		<style name="chip"/>
	</lv_label>
	<ds_button name="select" translation_tag="tr.tools.select">
		<style name="dialog_button"/>
		<style name="action_btn"/>
	</ds_button>
</ds_dialog_header>)"},
			headerCreate,
			xmlApply);
		Widgets::add(
			{.name = "ds_dialog_footer",
			 .extends = "lv_obj",
			 .description =
				 "A dialog step's own buttons, written last in a `<ds_dialog>` or a prompt: a row, right-aligned, its "
				 "main button last (style it `action_btn`). While the step shows they stay at the bottom of the card, "
				 "below its content, which scrolls on its own. Styled `dialog_footer`.",
			 .example = R"(<ds_dialog_footer>
	<ds_button name="cancel" translation_tag="tr.common.cancel">
		<style name="dialog_button"/>
		<action trigger="clicked" name="actions.dialog.close"/>
	</ds_button>
	<ds_button name="ok" translation_tag="tr.common.ok">
		<style name="dialog_button"/>
		<style name="action_btn"/>
		<action trigger="clicked" name="actions.files.confirm"/>
	</ds_button>
</ds_dialog_footer>)"},
			footerCreate,
			xmlApply);
	}

	lv_obj_t* in(lv_obj_t* content, Part part)
	{
		const auto found = std::find_if(parts().begin(),
										parts().end(),
										[content, part](const auto& written)
										{ return written.second.content == content && written.second.part == part; });
		return content != nullptr && found != parts().end() ? found->first : nullptr;
	}
} // namespace UI::Xml::DialogParts
