/*
 * DsFit.h
 *
 * <ds_fit>: a container that lays out what is inside it in the roomiest of several arrangements that fits. XML never
 * compares sizes: it lists the arrangements, roomiest first, and names the parts that mustn't overflow; the parts
 * themselves say how much room they need (their minimum sizes, their content).
 *
 *     <ds_fit arrangements="full compact stacked" must_fit="jog_card jog side.x" width="100%" height="100%">
 *         <move_jog_choices name="jog_choices">
 *             <bind_flag_if cond="not fit.full" flag="hidden"/>
 *         </move_jog_choices>
 *         <lv_obj name="side">
 *             <bind_style_if name="side_compact" cond="fit.compact"/>
 *             <bind_style_if name="side_stacked" cond="fit.stacked"/>
 *         </lv_obj>
 *     </ds_fit>
 *
 * Names: `fit.<arrangement>` is 1 while that arrangement is used, else 0. They are the ds_fit's own, for what is
 * inside it (and the components that builds): a ds_fit inside another hides the outer one's.
 *
 * Choosing: each arrangement is tried in turn, roomiest first, and the first in which no part overflows is used; if
 * none fits, the last is. A part overflows where its content reaches beyond it (it would scroll, or is cut off),
 * at its end or at its start (content placed from its end, longer than its room): in both directions, or only across (`name.x`) or down (`name.y`) for a part meant to scroll the other way. A part is
 * found by its name among what is inside the ds_fit, or is the ds_fit itself. A part that is hidden, or is inside
 * something hidden (an arrangement not in use), fits.
 *
 * The room it is shown in is the part called `room` (`room.x`, `room.y`): the nearest of the ds_fit and the
 * containers around it that isn't as tall (or, across, as wide) as its content, e.g. a dialog's body, which a content
 * as tall as itself makes scroll once it reaches the room left on the screen. So a ds_fit as tall as what it holds,
 * such as a number pad in a dialog, can arrange it to fit the screen without knowing what it is shown in.
 *
 * While it, or something it is inside, is hidden, it waits: it chooses once it is shown.
 *
 * Trying is done before the screen is drawn (the display's LV_EVENT_REFR_START), laying the screen out for each
 * arrangement tried, so only the one chosen is ever drawn. It is done again, from the roomiest, when the ds_fit
 * changes size, the theme, the typeface, the UI size or the language changes, or a part's content changes (another
 * axis, a longer value, a tool more or fewer), the ds_fit's own included; what trying itself changes doesn't count.
 * Its size and the parts are compared with how they were when it chose once the screen is laid out, before it is
 * drawn: laid out again but no different (scrolled, say), it doesn't choose again.
 *
 * Text that wraps never overflows, so a part holding some must keep it from wrapping too narrow with a minimum
 * width of its own; the theme's setting rows do.
 *
 * Its attributes are in registerXml().
 */

#pragma once

#include "UI/Xml/Binding/Scope.h"
#include "UI/Xml/Binding/Subjects.h"
#include "helix_xml.h"
#include <array>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace UI::Xml
{
	class DsFit
	{
	  public:
		/** What `must_fit` calls the room the ds_fit is shown in (see room()), rather than a part inside it */
		static constexpr std::string_view ROOM = "room";

		/** Lay out `container`'s content in the roomiest of its arrangements that fits */
		explicit DsFit(lv_obj_t* container);

		/** Stop following the display, the theme, the language and the parts */
		~DsFit();

		DsFit(const DsFit&) = delete;
		DsFit& operator=(const DsFit&) = delete;

		/** Register `<ds_fit>` with the XML engine */
		static void registerXml();

		/** The arrangement in use, or empty before the first is chosen */
		std::string_view chosen() const;

		/** Choose again now, rather than before the screen is next drawn, e.g. in a test; not while it is hidden */
		void fitNow();

		/** The ds_fit whose widget is `container`, or nullptr */
		static DsFit* of(const lv_obj_t* container);

		/**
		 * Whether it will choose again before the screen is next drawn, e.g. in a test that it has settled; as the
		 * screen is laid out now
		 */
		bool waiting() const;

	  private:
		/** One way of laying the content out */
		struct Arrangement
		{
			std::string name;		  // As `fit.<name>` names it
			IntSubject used{0};		  // `fit.<name>`: 1 while it is used
		};

		/** A part that mustn't overflow */
		struct Part
		{
			std::string name;	 // Its name, among what is inside the ds_fit (or the ds_fit's own)
			bool across = true;	 // It mustn't overflow across
			bool down = true;	 // It mustn't overflow down
			bool room = false;	 // It is the room the ds_fit is shown in (`room`), not one found by its name
		};

		/** `<ds_fit>` create callback: a plain container, and the ds_fit, deleted with it */
		static void* xmlCreate(lv_xml_parser_state_t* state, const char** attrs);

		/**
		 * `<ds_fit>` apply callback: lv_obj attributes, then `arrangements` and `must_fit`, whose names it gives the
		 * elements inside it
		 */
		static void xmlApply(lv_xml_parser_state_t* state, const char** attrs);

		/** Take the arrangements, roomiest first, and publish their names for what is built inside */
		void setArrangements(std::string_view names, lv_xml_parser_state_t* state);

		/** Take the parts that mustn't overflow */
		void setMustFit(std::string_view names);

		/** Choose again before the screen is next drawn */
		void requestFit();

		/** Use arrangement `index`: its name 1, every other 0 */
		void use(size_t index);

		/** Whether it is shown: neither it nor anything it is inside is hidden */
		bool shown() const;

		/** Whether no part overflows as the screen is laid out now */
		bool fits();

		/** The parts called `name`: the ds_fit itself, or every one inside it so named (none if there is none) */
		std::vector<lv_obj_t*> find(std::string_view name) const;

		/**
		 * The room it is shown in, down (`down`) or across: the nearest of the ds_fit and the containers around it
		 * that isn't as tall (or as wide) as its content
		 */
		lv_obj_t* room(bool down) const;

		/** What `part` is: the room it is shown in, each way it mustn't overflow, or the parts so called */
		std::vector<lv_obj_t*> objectsOf(const Part& part) const;

		/** The nearest ds_fit it is inside, or nullptr */
		DsFit* outer() const;

		/**
		 * Let the ds_fits directly inside it (each in turn arranging those inside it) choose for the arrangement it is
		 * trying: it is judged as it would be laid out, and once it has chosen, all inside it has too. Otherwise one
		 * inside could choose afterwards, change its size, and make it choose again, and so on every frame.
		 */
		void fitInner();

		/**
		 * Whether every ds_fit directly inside it that is shown uses its least roomy arrangement: as small as it gets,
		 * so if this doesn't fit as it is, arranging them can't make it fit
		 */
		bool innerAtLeastRoomy() const;

		/** Follow each part's content, so a change to it chooses again */
		void watchParts();

		/**
		 * Its size and how far its content reaches beyond it across and down, as overflow is judged: totals, which
		 * scrolling doesn't change
		 */
		using Extent = std::array<int32_t, 4>;

		/** `obj`'s Extent now */
		static Extent extentOf(lv_obj_t* obj);

		/** Whether the ds_fit or a watched part is any different now from when it last chose */
		bool changedSinceChosen() const;

		/** Remember the ds_fit's and the watched parts' extents as it has chosen */
		void remember();

		/** If its size or a part may have changed since it chose: lay its screen out, and choose again if either did */
		void checkChanged();

		/** The display is about to draw: choose for every ds_fit that asked to, or whose size or parts changed */
		static void refrStartCb(lv_event_t* e);

		/**
		 * The ds_fit changed size, or its or a part's content was laid out again or changed: check before the screen
		 * is drawn whether all is as it was when it last chose (see checkChanged())
		 */
		static void changedCb(lv_event_t* e);

		/** The language changed: titles changed length, so choose again */
		static void languageChangedCb(lv_event_t* e);

		/** A watched part is being deleted: stop watching it */
		static void partDeletedCb(lv_event_t* e);

		lv_obj_t* m_container;							   // The ds_fit widget
		std::unique_ptr<Scope> m_names;				   // `fit.*`, for what is inside it
		std::vector<std::unique_ptr<Arrangement>> m_arrangements; // Roomiest first
		std::vector<Part> m_parts;						   // The parts that mustn't overflow
		std::vector<lv_obj_t*> m_watched;				   // The parts whose content is followed
		std::vector<Extent> m_extents; // Its own, then each watched part's, as it last chose; empty before it has
		size_t m_chosen = SIZE_MAX;						   // Index of the arrangement in use; SIZE_MAX before one is
		bool m_pending = false;							   // Whether to choose before the screen is next drawn
		bool m_fitting = false;							   // While choosing: what it changes isn't a reason to choose
		bool m_toCheck = false;							   // Its size or parts may have changed since it chose
		size_t m_themeListener;							   // Our id with the theme (see Themes::addThemeListener)

		static std::vector<DsFit*> s_live; // Every ds_fit, for refrStartCb()
	};
} // namespace UI::Xml
