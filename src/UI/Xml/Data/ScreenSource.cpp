/*
 * ScreenSource.cpp
 */

#include "ScreenSource.h"
#include "UI/Xml/Layout/LayoutEditor.h"
#include "UI/Xml/Layout/LayoutStore.h"

namespace UI::Xml
{
	ScreenSource::ScreenSource()
		: DataSource("screen")
	{
	}

	ScreenSource::~ScreenSource()
	{
		if (m_display != nullptr)
		{
			lv_display_remove_event_cb_with_user_data(m_display, resolutionChangedCb, this);
		}
	}

	void ScreenSource::fields(FieldVisitor& f)
	{
		f.field("portrait",
				m_portrait,
				"1 if the screen is taller than it is wide (rotated by 90° or 270°), else 0. For the home screen's "
				"layout: a view fits itself to its own size, size.*");
	}

	void ScreenSource::onInit()
	{
		m_display = lv_display_get_default();
		if (m_display != nullptr)
		{
			lv_display_add_event_cb(m_display, resolutionChangedCb, LV_EVENT_RESOLUTION_CHANGED, this);
		}
	}

	void ScreenSource::update()
	{
		const bool portrait = m_display != nullptr && lv_display_get_vertical_resolution(m_display) >
														  lv_display_get_horizontal_resolution(m_display);
		m_portrait.set(portrait ? 1 : 0);

		const Orientation orientation = portrait ? Orientation::Portrait : Orientation::Landscape;
		if (orientation != Layouts::orientation())
		{
			// The drafts are of the other shape's layouts
			LayoutEditor::get().cancel();
			Layouts::setOrientation(orientation);
		}
	}

	void ScreenSource::resolutionChangedCb(lv_event_t* e)
	{
		static_cast<ScreenSource*>(lv_event_get_user_data(e))->update();
	}
} // namespace UI::Xml
