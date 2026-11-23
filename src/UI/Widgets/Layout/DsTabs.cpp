/*
 * DsTabs.cpp
 */

#include "DsTabs.h"
#include "UI/Widgets/WidgetSupport.h"
#include "UI/Widgets/Widgets.h"
#include "UI/Xml/Runtime/Translations.h"
#include "i18n/i18n.h"
#include "src/xml/lv_xml_base_types.h"
#include "src/xml/parsers/lv_xml_obj_parser.h"

namespace UI::Xml
{
	using namespace WidgetSupport;

	namespace
	{
		/** The DsTabs that `tab`, a tab's content area, belongs to, and its index; tabs is nullptr if none */
		std::pair<DsTabs*, size_t> tabOf(lv_obj_t* tab)
		{
			lv_obj_t* content = lv_obj_get_parent(tab);
			lv_obj_t* root = content ? lv_obj_get_parent(content) : nullptr;
			auto* tabs = root ? dynamic_cast<DsTabs*>(LvObj::fromPtr(root)) : nullptr;
			if (tabs == nullptr)
			{
				return {nullptr, 0};
			}
			for (size_t i = 0; i < tabs->getTabCount(); i++)
			{
				if (tabs->getTab(i)->getRootPtr() == tab)
				{
					return {tabs, i};
				}
			}
			return {nullptr, 0};
		}
	} // namespace

	DsTabs::DsTabs(const std::string& name, lv_obj_t* parent)
		: TabView(name, parent)
	{
	}

	void DsTabs::registerXml()
	{
		Widgets::add(
			{.name = "ds_tabs",
			 .extends = "lv_obj",
			 .description = "Tab buttons beside the selected tab's content: a row over it, or a column down "
							"its side (`side`). Each tab is a `<ds_tabs-tab>` inside it; the first starts "
							"selected.",
			 .example = R"(<ds_tabs width="100%" height="200">
	<ds_tabs-tab name="macros" title_tag="tr.file.macros">
		<lv_label text="The first tab's content"/>
	</ds_tabs-tab>
	<ds_tabs-tab name="jobs" title_tag="tr.file.jobs" bind_disabled="source.machine.job_active">
		<lv_label text="The second tab's content"/>
	</ds_tabs-tab>
</ds_tabs>)",
			 .attributes = {{"side",
							 "Where the tab buttons are: top (the default), bottom, left or right. Down a "
							 "side, each tab is a row as wide as the column, its icon before its title"},
							{"top_if",
							 "A condition, as `cond=` is: while it holds, the tab buttons are over the content "
							 "instead of at `side`, e.g. `top_if=\"fit.top\"` in a <ds_fit> that puts them there "
							 "where the content and a column of tabs don't both fit (`content_min_width`)",
							 AttributeKind::Condition},
							{"content_min_width",
							 "The least width the tabs' content needs, so a tab view with its bar down a side is as "
							 "wide as both need, and overflows a narrower place"},
							{"tab_max_width",
							 "The widest a tab may be, in pixels; a title too long for it ends in \"…\". Down "
							 "a side, the column is as wide as its widest tab, so no wider than this"}}},
			xmlCreate,
			xmlApply);
		Widgets::add(
			{.name = "ds_tabs-tab",
			 .extends = "lv_obj",
			 .description = "One tab of a `<ds_tabs>`, written inside it. Its content is the tab's page; the "
							"lv_obj attributes apply to that page.",
			 .attributes = {{"title", "The tab button's text, if there is no `title_tag`"},
							{"icon",
							 "Icon file from the icon set shown on the tab button, e.g. \"settings_display.png\""},
							{"end",
							 "\"true\" to put the tab, and those after it, at the far end of the tab bar, e.g. the "
							 "bottom of a bar down a side"},
							{"title_tag", "Translation key for the tab button's text", AttributeKind::Translation},
							{"bind_disabled",
							 "Disable the tab's button while this int subject is non-zero",
							 AttributeKind::Subject},
							{"bind_shown",
							 "Show the tab only while this int subject is non-zero, e.g. a tab for a part the "
							 "machine may not have: `bind_shown=\"om.fans|count\"`. Hiding the selected tab selects "
							 "the next one",
							 AttributeKind::Subject},
							{"select_on",
							 "Select the tab whenever this subject changes to a non-empty text or non-zero "
							 "int, e.g. the status tab when a job starts: `select_on=\"om.job.file.fileName\"`",
							 AttributeKind::Subject}}},
			xmlCreateTab,
			xmlApplyTab);
	}

	void* DsTabs::xmlCreate(lv_xml_parser_state_t* state, const char** attrs)
	{
		auto* tabs = new DsTabs(attrOr(attrs, "name", "tabs"), parentOf(state));
		deleteWith(tabs->getRootPtr(), tabs);
		return tabs->getRootPtr();
	}

	void DsTabs::xmlApply(lv_xml_parser_state_t* state, const char** attrs)
	{
		lv_xml_obj_apply(state, attrs);

		// Before the tabs are added, so each tab's button is styled for the side as it is added
		auto* tabs = static_cast<DsTabs*>(LvObj::fromPtr(itemOf(state)));
		if (const char* side = lv_xml_get_value_of(attrs, "side"))
		{
			if (lv_streq(side, "top"))
			{
				tabs->m_side = LV_DIR_TOP;
			}
			else if (lv_streq(side, "bottom"))
			{
				tabs->m_side = LV_DIR_BOTTOM;
			}
			else if (lv_streq(side, "left"))
			{
				tabs->m_side = LV_DIR_LEFT;
			}
			else if (lv_streq(side, "right"))
			{
				tabs->m_side = LV_DIR_RIGHT;
			}
			else
			{
				LOG_WARN("<ds_tabs side=\"{:s}\">: not top, bottom, left or right", side);
			}
			tabs->setTabBarPosition(tabs->m_side);
		}
		followCondition(state, attrs, "top_if", tabs->getRootPtr(), topIfChanged, tabs);
		if (const char* width = lv_xml_get_value_of(attrs, "tab_max_width"))
		{
			tabs->setTabMaxWidth(lv_xml_to_length(width));
		}
		if (const char* width = lv_xml_get_value_of(attrs, "content_min_width"))
		{
			tabs->setContentMinWidth(lv_xml_to_length(width));
		}
	}

	void DsTabs::topIfChanged(void* tabs, bool holds)
	{
		auto* self = static_cast<DsTabs*>(tabs);
		self->setTabBarPosition(holds ? LV_DIR_TOP : self->m_side);
	}

	void* DsTabs::xmlCreateTab(lv_xml_parser_state_t* state, const char** attrs)
	{
		auto* tabs = dynamic_cast<DsTabs*>(LvObj::fromPtr(parentOf(state)));
		if (tabs == nullptr)
		{
			LOG_WARN("<ds_tabs-tab> must be inside <ds_tabs>");
			return lv_obj_create(parentOf(state));
		}

		std::string title;
		if (const char* tag = lv_xml_get_value_of(attrs, "title_tag"))
		{
			title = Xml::Translations::translate(tag);
		}
		else
		{
			title = attrOr(attrs, "title", "");
		}
		return tabs->addTab(title).getRootPtr();
	}

	void DsTabs::xmlApplyTab(lv_xml_parser_state_t* state, const char** attrs)
	{
		lv_xml_obj_apply(state, attrs);

		lv_obj_t* tab = itemOf(state);
		const auto [tabs, index] = tabOf(tab);
		if (tabs == nullptr)
		{
			return;
		}
		if (const char* icon = lv_xml_get_value_of(attrs, "icon"))
		{
			tabs->setTabIcon(index, icon);
		}
		if (const char* end = lv_xml_get_value_of(attrs, "end"); end != nullptr && lv_xml_to_bool(end))
		{
			tabs->pinToEnd(index);
		}
		if (lv_subject_t* subject = findSubject(state, attrs, "bind_disabled"))
		{
			auto* ref = new TabRef{tabs, index};
			deleteWith(tab, ref);
			lv_subject_add_observer_obj(subject, disabledObserverCb, tab, ref);
		}
		if (lv_subject_t* subject = findSubject(state, attrs, "bind_shown"))
		{
			auto* ref = new TabRef{tabs, index};
			deleteWith(tab, ref);
			lv_subject_add_observer_obj(subject, shownObserverCb, tab, ref);
		}
		if (lv_subject_t* subject = findSubject(state, attrs, "select_on"))
		{
			auto* ref = new TabRef{tabs, index};
			deleteWith(tab, ref);
			lv_subject_add_observer_obj(subject, selectObserverCb, tab, ref);
		}
	}

	void DsTabs::selectObserverCb(lv_observer_t* observer, lv_subject_t* subject)
	{
		auto* ref = static_cast<TabRef*>(lv_observer_get_user_data(observer));
		if (!ref->armed)
		{
			ref->armed = true;
			return;
		}
		const bool set = subject->type == LV_SUBJECT_TYPE_STRING ? lv_subject_get_string(subject)[0] != '\0'
																 : lv_subject_get_int(subject) != 0;
		if (set)
		{
			ref->tabs->setActiveTab(ref->index);
		}
	}

	void DsTabs::disabledObserverCb(lv_observer_t* observer, lv_subject_t* subject)
	{
		const auto* ref = static_cast<const TabRef*>(lv_observer_get_user_data(observer));
		ref->tabs->disableTab(ref->index, lv_subject_get_int(subject) != 0);
	}

	void DsTabs::shownObserverCb(lv_observer_t* observer, lv_subject_t* subject)
	{
		const auto* ref = static_cast<const TabRef*>(lv_observer_get_user_data(observer));
		ref->tabs->showTab(ref->index, lv_subject_get_int(subject) != 0);
	}
} // namespace UI::Xml
