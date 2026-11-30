/*
 * DsFit.cpp
 */

#include "DsFit.h"
#include "Debug.h"
#include "UI/Styles/Theme.h"
#include "UI/Widgets/WidgetSupport.h"
#include "UI/Widgets/Widgets.h"
#include "UI/Xml/Binding/Names.h"
#include "src/xml/lv_xml_parser.h"
#include "src/xml/parsers/lv_xml_obj_parser.h"
#include <algorithm>
#include <functional>

namespace UI::Xml
{
	using namespace WidgetSupport;

	namespace
	{
		/** How many times one frame may choose for the ds_fits that ask, before giving up until the next frame */
		constexpr int MAX_ROUNDS = 4;

		/** The words of `text`, separated by spaces */
		std::vector<std::string_view> words(std::string_view text)
		{
			std::vector<std::string_view> result;
			size_t start = 0;
			while (start < text.size())
			{
				const size_t end = std::min(text.find(' ', start), text.size());
				if (end > start)
				{
					result.push_back(text.substr(start, end - start));
				}
				start = end + 1;
			}
			return result;
		}

		/**
		 * How far `obj`'s content reaches beyond its start: its left (`across`) or its top, by where its children are,
		 * so however far it is scrolled. LVGL's own scroll_left and scroll_top say only how far it is scrolled (but for
		 * a right-to-left one's left), as content can't be scrolled to before its start; yet content placed from its
		 * end (flex_main_place end) reaches there when it is longer than its room.
		 */
		int32_t beyondStart(lv_obj_t* obj, bool across)
		{
			lv_area_t coords;
			lv_obj_get_coords(obj, &coords);
			const int32_t start = across ? coords.x1 + lv_obj_get_style_space_left(obj, LV_PART_MAIN)
										 : coords.y1 + lv_obj_get_style_space_top(obj, LV_PART_MAIN);
			int32_t reach = 0;
			const uint32_t count = lv_obj_get_child_count(obj);
			for (uint32_t i = 0; i < count; i++)
			{
				lv_obj_t* child = lv_obj_get_child(obj, static_cast<int32_t>(i));
				if (lv_obj_has_flag_any(child, static_cast<lv_obj_flag_t>(LV_OBJ_FLAG_HIDDEN | LV_OBJ_FLAG_FLOATING)))
				{
					continue;
				}
				lv_area_t area;
				lv_obj_get_coords(child, &area);
				const int32_t childStart = across ? area.x1 - lv_obj_get_style_margin_left(child, LV_PART_MAIN)
												  : area.y1 - lv_obj_get_style_margin_top(child, LV_PART_MAIN);
				reach = std::max(reach, start - childStart);
			}
			return reach;
		}

		/**
		 * How far `obj`'s content reaches beyond it across (`across`) or down, at both ends together, so however far
		 * it is scrolled: scrolling only moves how far it reaches beyond one end to the other. Negative where it is
		 * shorter than its room.
		 */
		int32_t beyond(lv_obj_t* obj, bool across)
		{
			if (across)
			{
				const bool rtl = lv_obj_get_style_base_dir(obj, LV_PART_MAIN) == LV_BASE_DIR_RTL;
				return (rtl ? lv_obj_get_scroll_left(obj) : beyondStart(obj, true)) + lv_obj_get_scroll_right(obj);
			}
			return beyondStart(obj, false) + lv_obj_get_scroll_bottom(obj);
		}

		/**
		 * Whether `obj`, a part of the ds_fit `container`, has content reaching beyond it across (`across`) or down
		 * (`down`). A part that isn't shown, or is inside one that isn't (an arrangement not in use), fits.
		 */
		bool overflows(lv_obj_t* obj, const lv_obj_t* container, bool across, bool down)
		{
			for (const lv_obj_t* shown = obj; shown != nullptr && shown != container; shown = lv_obj_get_parent(shown))
			{
				if (lv_obj_has_flag(shown, LV_OBJ_FLAG_HIDDEN))
				{
					return false;
				}
			}
			if (lv_obj_has_flag(container, LV_OBJ_FLAG_HIDDEN))
			{
				return false;
			}
			return (across && beyond(obj, true) > 0) || (down && beyond(obj, false) > 0);
		}

		/**
		 * Whether `obj` is as tall (`down`) or as wide as its content: of no set size nor a share of what it is in, not
		 * grown or stretched by the layout it is in, and not held to a largest size
		 */
		bool followsContent(const lv_obj_t* obj, bool down)
		{
			const int32_t size =
				down ? lv_obj_get_style_height(obj, LV_PART_MAIN) : lv_obj_get_style_width(obj, LV_PART_MAIN);
			const int32_t largest =
				down ? lv_obj_get_style_max_height(obj, LV_PART_MAIN) : lv_obj_get_style_max_width(obj, LV_PART_MAIN);
			const lv_obj_t* parent = lv_obj_get_parent(obj);
			if (size != LV_SIZE_CONTENT || largest != LV_COORD_MAX || parent == nullptr)
			{
				return false;
			}
			switch (lv_obj_get_style_layout(parent, LV_PART_MAIN))
			{
			case LV_LAYOUT_FLEX:
			{
				// Grown along the flex's direction
				const bool column = (lv_obj_get_style_flex_flow(parent, LV_PART_MAIN) & LV_FLEX_COLUMN) != 0;
				return column != down || lv_obj_get_style_flex_grow(obj, LV_PART_MAIN) == 0;
			}
			case LV_LAYOUT_GRID:
				return (down ? lv_obj_get_style_grid_cell_y_align(obj, LV_PART_MAIN)
							 : lv_obj_get_style_grid_cell_x_align(obj, LV_PART_MAIN)) != LV_GRID_ALIGN_STRETCH;
			default:
				return true;
			}
		}

		/** The display whose refresh is followed, so ds_fits choose before it draws; nullptr before any is */
		lv_display_t* s_followed = nullptr;
	} // namespace

	std::vector<DsFit*> DsFit::s_live;

	DsFit::DsFit(lv_obj_t* container)
		: m_container(container)
		, m_themeListener(Themes::addThemeListener([this] { requestFit(); }))
	{
		s_live.push_back(this);
		// Its size, and its content (it is a part, often): laid out again, or what is directly inside it resized or
		// hidden
		lv_obj_add_event_cb(container, changedCb, LV_EVENT_SIZE_CHANGED, this);
		lv_obj_add_event_cb(container, changedCb, LV_EVENT_LAYOUT_CHANGED, this);
		lv_obj_add_event_cb(container, changedCb, LV_EVENT_CHILD_CHANGED, this);
		lv_obj_add_event_cb(container, languageChangedCb, LV_EVENT_TRANSLATION_LANGUAGE_CHANGED, this);
		// The display may have been made again since (a test's): follow the one there is now
		lv_display_t* display = lv_display_get_default();
		if (display != nullptr && display != s_followed)
		{
			lv_display_add_event_cb(display, refrStartCb, LV_EVENT_REFR_START, nullptr);
			s_followed = display;
		}
	}

	DsFit::~DsFit()
	{
		Themes::removeThemeListener(m_themeListener);
		for (lv_obj_t* part : m_watched)
		{
			lv_obj_remove_event_cb_with_user_data(part, changedCb, this);
			lv_obj_remove_event_cb_with_user_data(part, partDeletedCb, this);
		}
		std::erase(s_live, this);
	}

	void DsFit::registerXml()
	{
		Widgets::add(
			{.name = "ds_fit",
			 .extends = "lv_obj",
			 .description =
				 "Lays what is inside it out in the roomiest of its arrangements that fits: `fit.<arrangement>` is 1 "
				 "while that one is used, for bind_flag_if and bind_style_if inside it. Each is tried in turn, "
				 "roomiest first, and the first in which no part named in `must_fit` overflows (its content reaching "
				 "beyond it) is used; if none fits, the last. It chooses again when its size, the theme, the font, "
				 "the language or a part's content changes. See src/UI/Widgets/Layout/DsFit.h.",
			 .example = R"(<ds_fit arrangements="wide narrow" must_fit="row.x" width="100%" height="content">
	<lv_obj name="row" width="100%" height="content" flex_flow="row">
		<lv_label text="Every part on one line"/>
		<lv_label text="when there is room">
			<bind_flag_if cond="fit.narrow" flag="hidden"/>
		</lv_label>
	</lv_obj>
</ds_fit>)",
			 .attributes =
				 {{"arrangements",
				   "The arrangements' names, roomiest first, separated by spaces; each is `fit.<name>` "
				   "inside it"},
				  {"must_fit",
				   "The names of the parts that mustn't overflow, separated by spaces: inside it, or its own "
				   "name; a name checks every part so called, e.g. each item of a list. `name.x` only across, "
				   "`name.y` only down, for a part meant to scroll the other way. `room` is the room it is shown "
				   "in: the nearest of it and what it is inside that isn't as tall (or as wide) as its content, "
				   "e.g. a dialog's body, so a ds_fit as tall as what it holds can fit the screen"}}},
			xmlCreate,
			xmlApply);
	}

	void* DsFit::xmlCreate(lv_xml_parser_state_t* state, const char** attrs)
	{
		LV_UNUSED(attrs);
		lv_obj_t* container = lv_obj_create(parentOf(state));
		deleteWith(container, new DsFit(container));
		return container;
	}

	void DsFit::xmlApply(lv_xml_parser_state_t* state, const char** attrs)
	{
		lv_xml_obj_apply(state, attrs);
		DsFit* fit = of(itemOf(state));
		if (fit == nullptr)
		{
			return;
		}
		if (const char* arrangements = lv_xml_get_value_of(attrs, "arrangements"))
		{
			fit->setArrangements(arrangements, state);
		}
		if (const char* mustFit = lv_xml_get_value_of(attrs, "must_fit"))
		{
			fit->setMustFit(mustFit);
		}
	}

	void DsFit::setArrangements(std::string_view names, lv_xml_parser_state_t* state)
	{
		if (m_names)
		{
			return; // A component's <view extends="ds_fit"> is applied again with its instance's attributes
		}
		m_names = std::make_unique<Scope>(lv_xml_subject_ctx_get_active());
		for (const auto name : words(names))
		{
			auto arrangement = std::make_unique<Arrangement>();
			arrangement->name = name;
			m_names->add(std::string(Names::FIT) + std::string(name), arrangement->used);
			m_arrangements.push_back(std::move(arrangement));
		}
		if (m_arrangements.empty())
		{
			LOG_WARN("<ds_fit arrangements=\"{:s}\">: no arrangement", names);
			return;
		}
		// Built in the roomiest, until it is tried
		use(0);
		lv_xml_state_set_children_subject_ctx(state, m_names->context());
		requestFit();
	}

	void DsFit::setMustFit(std::string_view names)
	{
		m_parts.clear();
		for (const auto word : words(names))
		{
			Part part{.name = std::string(word)};
			if (word.ends_with(".x"))
			{
				part = {.name = std::string(word.substr(0, word.size() - 2)), .across = true, .down = false};
			}
			else if (word.ends_with(".y"))
			{
				part = {.name = std::string(word.substr(0, word.size() - 2)), .across = false, .down = true};
			}
			part.room = part.name == ROOM;
			m_parts.push_back(std::move(part));
		}
		requestFit();
	}

	std::string_view DsFit::chosen() const
	{
		return m_chosen < m_arrangements.size() ? std::string_view(m_arrangements[m_chosen]->name) : std::string_view();
	}

	void DsFit::requestFit()
	{
		if (m_fitting || m_arrangements.empty())
		{
			return;
		}
		m_pending = true;
		lv_obj_invalidate(m_container); // So the display draws, and chooses first
	}

	void DsFit::use(size_t index)
	{
		m_chosen = index;
		for (size_t i = 0; i < m_arrangements.size(); i++)
		{
			m_arrangements[i]->used.set(i == index ? 1 : 0);
		}
	}

	std::vector<lv_obj_t*> DsFit::find(std::string_view name) const
	{
		const char* own = lv_obj_get_name(m_container);
		if (own != nullptr && name == own)
		{
			return {m_container};
		}
		std::vector<lv_obj_t*> found;
		const std::function<void(lv_obj_t*)> collect = [&](lv_obj_t* parent)
		{
			for (uint32_t i = 0; i < lv_obj_get_child_count(parent); i++)
			{
				lv_obj_t* child = lv_obj_get_child(parent, static_cast<int32_t>(i));
				const char* childName = lv_obj_get_name(child);
				if (childName != nullptr && name == childName)
				{
					found.push_back(child);
				}
				collect(child);
			}
		};
		collect(m_container);
		return found;
	}

	lv_obj_t* DsFit::room(bool down) const
	{
		lv_obj_t* obj = m_container;
		while (followsContent(obj, down))
		{
			obj = lv_obj_get_parent(obj);
		}
		return obj;
	}

	std::vector<lv_obj_t*> DsFit::objectsOf(const Part& part) const
	{
		if (!part.room)
		{
			return find(part.name);
		}
		std::vector<lv_obj_t*> rooms;
		if (part.down)
		{
			rooms.push_back(room(true));
		}
		if (part.across && (rooms.empty() || room(false) != rooms.front()))
		{
			rooms.push_back(room(false));
		}
		return rooms;
	}

	bool DsFit::fits()
	{
		for (const auto& part : m_parts)
		{
			// The room: each way it mustn't overflow, what is that way
			if (part.room)
			{
				if ((part.down && overflows(room(true), m_container, false, true)) ||
					(part.across && overflows(room(false), m_container, true, false)))
				{
					return false;
				}
				continue;
			}
			const auto objs = find(part.name);
			if (objs.empty())
			{
				LOG_WARN("<ds_fit must_fit>: no part called '{:s}'", part.name);
				continue;
			}
			for (lv_obj_t* obj : objs)
			{
				if (overflows(obj, m_container, part.across, part.down))
				{
					return false;
				}
			}
		}
		return true;
	}

	DsFit* DsFit::outer() const
	{
		for (const lv_obj_t* obj = lv_obj_get_parent(m_container); obj != nullptr; obj = lv_obj_get_parent(obj))
		{
			if (DsFit* fit = of(obj))
			{
				return fit;
			}
		}
		return nullptr;
	}

	void DsFit::fitInner()
	{
		std::vector<DsFit*> inner;
		std::copy_if(s_live.begin(),
					 s_live.end(),
					 std::back_inserter(inner),
					 [this](const DsFit* fit) { return fit->outer() == this; });
		for (DsFit* fit : inner)
		{
			// Each arranges those inside it in turn, as it tries its own arrangements
			if (std::find(s_live.begin(), s_live.end(), fit) != s_live.end())
			{
				fit->fitNow();
			}
		}
	}

	bool DsFit::innerAtLeastRoomy() const
	{
		return std::all_of(
			s_live.begin(),
			s_live.end(),
			[this](const DsFit* fit)
			{ return fit->outer() != this || !fit->shown() || fit->m_chosen + 1 == fit->m_arrangements.size(); });
	}

	bool DsFit::waiting() const
	{
		return m_pending || (m_toCheck && shown() && changedSinceChosen());
	}

	DsFit* DsFit::of(const lv_obj_t* container)
	{
		const auto it = std::find_if(
			s_live.begin(), s_live.end(), [container](const DsFit* fit) { return fit->m_container == container; });
		return it == s_live.end() ? nullptr : *it;
	}

	bool DsFit::shown() const
	{
		for (const lv_obj_t* obj = m_container; obj != nullptr; obj = lv_obj_get_parent(obj))
		{
			if (lv_obj_has_flag(obj, LV_OBJ_FLAG_HIDDEN))
			{
				return false;
			}
		}
		return true;
	}

	void DsFit::fitNow()
	{
		if (m_arrangements.empty() || !shown())
		{
			return; // Hidden, its sizes aren't kept up to date: it chooses once it is shown
		}
		m_pending = false;
		m_fitting = true;
		lv_obj_t* screen = lv_obj_get_screen(m_container);
		const size_t before = m_chosen;
		size_t chosen = m_arrangements.size() - 1;
		for (size_t i = 0; i < m_arrangements.size(); i++)
		{
			use(i);
			lv_obj_update_layout(screen);
			// Overflowing with those inside it already as small as they get, it can't fit: no need to arrange them
			if (!fits() && innerAtLeastRoomy())
			{
				continue;
			}
			// Judged as it would be: the ds_fits inside it arranged for this arrangement too
			fitInner();
			if (fits())
			{
				chosen = i;
				break;
			}
		}
		if (chosen != m_chosen)
		{
			use(chosen);
			lv_obj_update_layout(screen);
			fitInner();
		}
		watchParts();
		remember();
		m_toCheck = false; // What trying changed: as it is now, which it remembers
		m_fitting = false;
		if (chosen != before)
		{
			LOG_VERBOSE("<ds_fit {:s}>: {:s}",
						lv_obj_get_name(m_container) ? lv_obj_get_name(m_container) : "",
						this->chosen());
		}
	}

	void DsFit::watchParts()
	{
		for (const auto& part : m_parts)
		{
			for (lv_obj_t* obj : objectsOf(part))
			{
				if (obj == m_container || std::find(m_watched.begin(), m_watched.end(), obj) != m_watched.end())
				{
					continue;
				}
				// Laid out again (a flex or grid part), what is directly inside it resized or hidden (any part), or
				// resized itself (the room it is shown in, say, which the ds_fit's own size needn't follow)
				lv_obj_add_event_cb(obj, changedCb, LV_EVENT_LAYOUT_CHANGED, this);
				lv_obj_add_event_cb(obj, changedCb, LV_EVENT_CHILD_CHANGED, this);
				lv_obj_add_event_cb(obj, changedCb, LV_EVENT_SIZE_CHANGED, this);
				lv_obj_add_event_cb(obj, partDeletedCb, LV_EVENT_DELETE, this);
				m_watched.push_back(obj);
			}
		}
	}

	void DsFit::checkChanged()
	{
		if (!m_toCheck || !shown())
		{
			return; // Hidden, it is checked once it is shown
		}
		m_toCheck = false;
		// Laid out as it will be drawn, so its extents are final
		lv_obj_update_layout(lv_obj_get_screen(m_container));
		if (changedSinceChosen())
		{
			requestFit();
		}
	}

	void DsFit::refrStartCb(lv_event_t* e)
	{
		// Lay the screen out first, as drawing will: a ds_fit resized since asks to choose as it is laid out, so it
		// chooses before this frame is drawn rather than after
		auto* display = static_cast<lv_display_t*>(lv_event_get_current_target(e));
		lv_obj_update_layout(lv_display_get_screen_active(display));
		for (int round = 0; round < MAX_ROUNDS; round++)
		{
			// Those whose size or parts may have changed ask if they did (laying out may make or delete a ds_fit)
			for (DsFit* fit : std::vector<DsFit*>(s_live))
			{
				if (std::find(s_live.begin(), s_live.end(), fit) != s_live.end())
				{
					fit->checkChanged();
				}
			}
			// A ds_fit choosing can make another ask (one inside it changing size): those are done next round
			const std::vector<DsFit*> asking = []
			{
				std::vector<DsFit*> result;
				// A hidden one waits until it is shown
				std::copy_if(s_live.begin(),
							 s_live.end(),
							 std::back_inserter(result),
							 [](const DsFit* f) { return f->m_pending && f->shown(); });
				return result;
			}();
			if (asking.empty())
			{
				return;
			}
			for (DsFit* fit : asking)
			{
				// One chosen earlier this round may have deleted it
				if (std::find(s_live.begin(), s_live.end(), fit) != s_live.end() && fit->m_pending)
				{
					fit->fitNow();
				}
			}
		}
		std::string asking;
		for (const DsFit* fit : s_live)
		{
			if (fit->m_pending && fit->shown())
			{
				const char* name = lv_obj_get_name(fit->m_container);
				asking += fmt::format(" {:s} ({:s})", name ? name : "?", fit->chosen());
			}
		}
		LOG_WARN("<ds_fit>: still choosing after {:d} rounds, the rest next frame:{:s}", MAX_ROUNDS, asking);
	}

	DsFit::Extent DsFit::extentOf(lv_obj_t* obj)
	{
		// Scrolling moves how far the content reaches beyond one side to the other, so only the totals count: a list
		// scrolled is no different, and mustn't make it choose again (every frame of a scroll)
		return {lv_obj_get_width(obj), lv_obj_get_height(obj), beyond(obj, true), beyond(obj, false)};
	}

	bool DsFit::changedSinceChosen() const
	{
		if (m_extents.size() != m_watched.size() + 1 || extentOf(m_container) != m_extents.front())
		{
			return true;
		}
		for (size_t i = 0; i < m_watched.size(); i++)
		{
			if (extentOf(m_watched[i]) != m_extents[i + 1])
			{
				return true;
			}
		}
		return false;
	}

	void DsFit::remember()
	{
		m_extents.clear();
		m_extents.push_back(extentOf(m_container));
		for (lv_obj_t* part : m_watched)
		{
			m_extents.push_back(extentOf(part));
		}
	}

	void DsFit::changedCb(lv_event_t* e)
	{
		// Checked before the screen is drawn, not now: what is inside may be part way through being laid out (a child
		// just hidden, its siblings not yet moved up), and may end just as it was when it chose (another ds_fit trying
		// its arrangements, say)
		static_cast<DsFit*>(lv_event_get_user_data(e))->m_toCheck = true;
	}

	void DsFit::languageChangedCb(lv_event_t* e)
	{
		static_cast<DsFit*>(lv_event_get_user_data(e))->requestFit();
	}

	void DsFit::partDeletedCb(lv_event_t* e)
	{
		auto* fit = static_cast<DsFit*>(lv_event_get_user_data(e));
		std::erase(fit->m_watched, static_cast<lv_obj_t*>(lv_event_get_current_target(e)));
		fit->m_extents.clear(); // No longer matching the parts watched: a change, so it chooses again
		fit->m_toCheck = true;
	}
} // namespace UI::Xml
