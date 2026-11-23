/*
 * ScreenSource.h
 *
 * Publishes the screen's shape for every view: whether it is portrait, as it is when it is rotated by 90° or 270°
 * (source.settings.rotation). The home screen moves the sidebar to the bottom by it, and a page lays itself out
 * for a tall, narrow screen by it, with `bind_style_if` and `bind_flag_if`:
 *
 *     <!-- Side by side, or one above the other on a portrait screen -->
 *     <lv_obj name="columns" flex_flow="row">
 *         <bind_style_if name="page_stacked" cond="source.screen.portrait eq 1"/>
 *     </lv_obj>
 *
 * A widget placed by a layout uses its own place's shape instead (`widget.portrait`, see Layout/PlacementScope.h):
 * the screen's shape says nothing about the room a widget has.
 *
 * Free layouts can have a layout for each shape of screen (see Layout/LayoutStore.h): this source tells the layout
 * store which to show, after cancelling any customising going on.
 *
 * The names it publishes are declared in fields(), and listed in the UI API reference (docs/XML_UI_API.md).
 */

#pragma once

#include "DataSource.h"
#include "UI/Xml/Binding/Subjects.h"
#include "lvgl.h"

namespace UI::Xml
{
	/** Publishes `source.screen.*` */
	class ScreenSource : public DataSource
	{
	  public:
		/** Create the source. Nothing is published until DataSources::start(). */
		ScreenSource();

		/** Stop following the display */
		~ScreenSource() override;

		ScreenSource(const ScreenSource&) = delete;
		ScreenSource& operator=(const ScreenSource&) = delete;

		/** Declare `source.screen.*` */
		void fields(FieldVisitor& f) override;

		/** Show the display's shape, and the layouts made for it */
		void update() override;

		/** The screen doesn't depend on the printer */
		void clear() override {}

	  protected:
		/** Follow the display's resolution, which rotating it changes */
		void onInit() override;

	  private:
		/** The display's resolution changed: it was rotated */
		static void resolutionChangedCb(lv_event_t* e);

		lv_display_t* m_display = nullptr; // The display followed; nullptr before onInit()
		IntSubject m_portrait;			   // `portrait`
	};
} // namespace UI::Xml
