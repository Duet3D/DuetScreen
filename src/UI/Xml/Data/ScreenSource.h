/*
 * ScreenSource.h
 *
 * Publishes the screen's shape: whether it is portrait, as it is when it is rotated by 90° or 270°
 * (source.settings.rotation). The home screen moves the sidebar to the bottom by it: the shell's layout decides the
 * pages' size, so it can't follow a size of its own. Everything else fits itself to its own size (`size.*`, see
 * View/SizeScope.h), which is what matters to it, whatever the screen's shape.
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
