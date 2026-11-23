/*
 * WidgetSupport.h
 *
 * Helpers shared by the C++ widgets made available to XML. An attribute that is a length in pixels is read with
 * lv_xml_to_length(), so it is drawn at the UI's size like every other length (see UI/Styles/UiSize.h).
 */

#pragma once

#include "Debug.h"
#include "helix_xml.h"
#include "src/xml/lv_xml_base_types.h"
#include "src/xml/lv_xml_parser.h"
#include "src/xml/lv_xml_utils.h"

namespace UI::Xml::WidgetSupport
{
	/** The value of attribute `name`, or `fallback` if it isn't set */
	inline const char* attrOr(const char** attrs, const char* name, const char* fallback)
	{
		const char* value = lv_xml_get_value_of(attrs, name);
		return value ? value : fallback;
	}

	/** The subject named by attribute `attr` (e.g. `bind_value`), or nullptr if the attribute isn't set or names none */
	inline lv_subject_t* findSubject(lv_xml_parser_state_t* state, const char** attrs, const char* attr)
	{
		const char* name = lv_xml_get_value_of(attrs, attr);
		if (name == nullptr || name[0] == '\0')
		{
			return nullptr;
		}
		lv_subject_t* subject = lv_xml_find_subject(&state->scope, name);
		if (subject == nullptr)
		{
			LOG_WARN("{:s}=\"{:s}\": no such subject", attr, name);
		}
		return subject;
	}

	/** The widget the XML parser is creating children for */
	inline lv_obj_t* parentOf(lv_xml_parser_state_t* state)
	{
		return static_cast<lv_obj_t*>(lv_xml_state_get_parent(state));
	}

	/** The widget the XML parser is applying attributes to */
	inline lv_obj_t* itemOf(lv_xml_parser_state_t* state)
	{
		return static_cast<lv_obj_t*>(lv_xml_state_get_item(state));
	}

	/** LV_EVENT_DELETE callback of deleteWith(): delete the `T` that is the event's user data */
	template <typename T>
	void deleteOwnerCb(lv_event_t* e)
	{
		delete static_cast<T*>(lv_event_get_user_data(e));
	}

	/** Delete the heap-allocated `owner` when LVGL deletes `root` */
	template <typename T>
	void deleteWith(lv_obj_t* root, T* owner)
	{
		lv_obj_add_event_cb(root, deleteOwnerCb<T>, LV_EVENT_DELETE, owner);
	}

	/** The `T` that deleteWith() gave `root`, or nullptr if it has none */
	template <typename T>
	T* ownerOf(lv_obj_t* root)
	{
		const uint32_t count = lv_obj_get_event_count(root);
		for (uint32_t i = 0; i < count; i++)
		{
			lv_event_dsc_t* dsc = lv_obj_get_event_dsc(root, i);
			if (lv_event_dsc_get_cb(dsc) == deleteOwnerCb<T>)
			{
				return static_cast<T*>(lv_event_dsc_get_user_data(dsc));
			}
		}
		return nullptr;
	}
} // namespace UI::Xml::WidgetSupport
