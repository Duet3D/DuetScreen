/*
 * DialogParts.cpp
 */

#include "DialogParts.h"
#include "UI/Styles/Styles.h"
#include "UI/Widgets/WidgetSupport.h"
#include "UI/Widgets/Widgets.h"
#include "UI/Xml/View/Actions.h"
#include "src/xml/parsers/lv_xml_obj_parser.h"
#include <map>

namespace UI::Xml::DialogParts
{
	using namespace WidgetSupport;

	namespace
	{
		/** Every part, and which it is */
		std::map<lv_obj_t*, Part>& parts()
		{
			static std::map<lv_obj_t*, Part> s_parts;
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
			parts()[obj] = part;
			lv_obj_add_event_cb(obj, deletedCb, LV_EVENT_DELETE, nullptr);
			return obj;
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
		const uint32_t count = content != nullptr ? lv_obj_get_child_count(content) : 0;
		for (uint32_t i = 0; i < count; i++)
		{
			lv_obj_t* child = lv_obj_get_child(content, static_cast<int32_t>(i));
			if (const auto found = parts().find(child); found != parts().end() && found->second == part)
			{
				return child;
			}
		}
		return nullptr;
	}
} // namespace UI::Xml::DialogParts
