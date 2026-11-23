/*
 * SizeScope.cpp
 */

#include "SizeScope.h"
#include "UI/Styles/UiSize.h"
#include "UI/Xml/Binding/Names.h"

namespace UI::Xml
{
	SizeScope::SizeScope()
		: m_scope(nullptr)
	{
		ScopeBinder binder(m_scope, Names::SIZE);
		fields(binder);
	}

	SizeScope::~SizeScope()
	{
		unfollow();
	}

	void SizeScope::fields(FieldVisitor& f)
	{
		f.field("width",
				m_width,
				"How wide the view is (a page, a placed widget, a dialog), in pixels at the Standard size, so the "
				"same at every UI size. Compare it with the width what the view shows needs");
		f.field("height", m_height, "How tall the view is, as `size.width`");
		f.field("portrait", m_portrait, "1 if the view is taller than it is wide, else 0");
	}

	void SizeScope::follow(lv_obj_t* box)
	{
		unfollow();
		m_box = box;
		lv_obj_add_event_cb(box, sizeChangedCb, LV_EVENT_SIZE_CHANGED, this);
		lv_obj_add_event_cb(box, boxDeletedCb, LV_EVENT_DELETE, this);
		measure();
	}

	void SizeScope::unfollow()
	{
		if (m_box != nullptr)
		{
			lv_obj_remove_event_cb_with_user_data(m_box, sizeChangedCb, this);
			lv_obj_remove_event_cb_with_user_data(m_box, boxDeletedCb, this);
			m_box = nullptr;
		}
	}

	void SizeScope::sizeChangedCb(lv_event_t* e)
	{
		static_cast<SizeScope*>(lv_event_get_user_data(e))->measure();
	}

	void SizeScope::boxDeletedCb(lv_event_t* e)
	{
		// The sizes stay as they were: nothing is left to measure, or to stop following
		static_cast<SizeScope*>(lv_event_get_user_data(e))->m_box = nullptr;
	}

	void SizeScope::measure()
	{
		if (m_box == nullptr)
		{
			return;
		}
		const int32_t width = lv_obj_get_width(m_box);
		const int32_t height = lv_obj_get_height(m_box);
		m_width.set(UiSize::toStandard(width));
		m_height.set(UiSize::toStandard(height));
		m_portrait.set(height > width ? 1 : 0);
	}
} // namespace UI::Xml
