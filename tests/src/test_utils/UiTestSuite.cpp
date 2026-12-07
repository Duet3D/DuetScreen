/*
 * UiTestSuite.cpp
 *
 *  Created on: 2025-08-14
 *      Author: Andy Everitt
 */

#include "UiTestSuite.h"
#include "Configuration.h"
#include "Debug.h"
#include "UI/Core/Model.h"
#include "UI/Presenters/Presenters.h"
#include "UI/Styles/Styles.h"
#include "UI/Xml/Runtime/XmlUi.h"
#include "i18n/i18n.h"
#include "test_utils/utils.h"
#include "utils/StorageHelper.h"

UI::Xml::Paths UiTestSuiteInner::xmlPaths()
{
	// The shipped bundle, and no user bundles unless a test asks for them
	return UI::Xml::Paths{.builtin = "assets/ui", .user = {}};
}

UiTestSuiteInner::UiTestSuiteInner()
	: TestSuite()
{
	ZoneScoped;
	/* Run at start of each test */
	LOG_INFO("Setting up UI test");
	lv_init();

	Log::Init();

#if LV_USE_PROFILER && LV_USE_PROFILER_BUILTIN
	/* Disable profiler, to reduce redundant profiler log printing  */
	lv_profiler_builtin_set_enable(false);
#endif

	lv_display_t* display = lv_test_display_create(HOR_RES, VER_RES);
	lv_test_indev_create_all();

#if LV_USE_GESTURE_RECOGNITION
	lv_test_indev_gesture_create();
#endif

#if LV_USE_SYSMON
#  if LV_USE_MEM_MONITOR
	lv_sysmon_hide_memory(NULL);
#  endif
#  if LV_USE_PERF_MONITOR
	lv_sysmon_hide_performance(NULL);
#  endif
#endif

	UI::FontManager::init();

	i18n::init();
	i18n::setLanguage(DEFAULT_LANGUAGE_CODE);

	StorageHelper::setData(ID_UI_ANIMATIONS_ENABLED, false);

	UI::Themes::init(display);
	UI::registerPresenters();
	UI::Xml::init(xmlPaths());
#if DEBUG_BORDERS
	// UI::Themes::showDebugBorders(lv_screen_active(), true);
#endif

	lv_obj_set_style_pad_all(lv_screen_active(), 0, 0);
	lv_obj_set_name(lv_screen_active(), "screen_active");
}

UiTestSuiteInner::~UiTestSuiteInner()
{
	ZoneScoped;
	/* Run at end of each test */
	// Cleanup
	LOG_INFO("Tearing down UI test");
	UI::Xml::deinit();
	lv_deinit();
}

UiTestSuite::UiTestSuite()
	: UiTestSuiteInner()
{
	ZoneScoped;
	screen.setSize(LV_PCT(100), LV_PCT(100));
	screen.setStylePad(0);
	screen.setFlexFlow(LV_FLEX_FLOW_COLUMN_WRAP);
}

void UiTestSuite::deliverModelEvents()
{
	Model::get().startEventLoop();
	Model::get().stopEventLoop();
}

void UiTestSuite::runTimers()
{
	// Under the UI's lock, as the screen's main loop runs them: threads of the screen's change the UI under it
	UI_LOCK();
	for (int i = 0; i < 30; i++)
	{
		lv_tick_inc(20);
		lv_timer_handler();
	}
	lv_obj_update_layout(lv_screen_active());
}
