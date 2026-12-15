/*
 * RefreshHighlight.cpp
 */

#include "RefreshHighlight.h"
#include "UI/Lvgl/LvObj.h"
#include "UI/Widgets/WidgetSupport.h"
#include "lvgl/src/lvgl_private.h" // LV_INV_BUF_SIZE, lv_area_join(), lv_layer_t::_clip_area
#include <algorithm>
#include <array>
#include <chrono>
#include <vector>

namespace UI::RefreshHighlight
{
	namespace
	{
		/** How long an area stays highlighted after it is redrawn. */
		constexpr std::chrono::milliseconds SHOWN_FOR{400};

		/** How often highlights shown for long enough are looked for. */
		constexpr std::chrono::milliseconds CLEAR_PERIOD{50};

		/** Most highlights shown at once; until some go, further areas redrawn aren't highlighted. */
		constexpr size_t MAX_HIGHLIGHTS = 256;

		/** Width of a highlight's outline, inside the area, in pixels. */
		constexpr int32_t OUTLINE_WIDTH = 2;

		/** Opacity of a highlight's tint, through which what was drawn can still be read. */
		constexpr lv_opa_t TINT_OPA = LV_OPA_20;

		/** Colours of the highlights, one for each refresh of the display in turn. */
		constexpr std::array COLOURS{
			LV_PALETTE_RED, LV_PALETTE_GREEN, LV_PALETTE_BLUE, LV_PALETTE_AMBER, LV_PALETTE_PURPLE, LV_PALETTE_CYAN};

		/** An area that was redrawn. */
		struct Highlight
		{
			lv_area_t area;		 ///< Where, on the display
			lv_palette_t colour; ///< Colour of the refresh that redrew it
			uint32_t shownAt;	 ///< LVGL's tick when it was redrawn
		};

		/**
		 * The widget that draws the highlights, over everything else on the display.
		 *
		 * LVGL owns it: it is deleted with its widget.
		 */
		class Overlay : public LvObj
		{
		  public:
			/**
			 * Cover @p display and follow what is redrawn on it.
			 *
			 * @param display Display to highlight the areas of
			 */
			explicit Overlay(lv_display_t* display);

			/** Stop following the display. */
			~Overlay() override;

		  private:
			/**
			 * Note an area the UI asked to be redrawn.
			 *
			 * @param area Area, on the display
			 */
			void request(const lv_area_t& area);

			/** Join the areas asked for where redrawing both at once draws less, as LVGL does. */
			void joinRequests();

			/** Highlight the areas asked for: the display is about to draw them. */
			void highlightRequests();

			/** Have the areas highlighted for long enough drawn again without their highlights. */
			void clearExpired();

			/**
			 * Draw the highlights.
			 *
			 * @param layer Layer being drawn
			 */
			void draw(lv_layer_t* layer) const;

			/**
			 * Follow the display's redrawing.
			 *
			 * @param e Event of the display, with the overlay as its user data
			 */
			static void displayEventCb(lv_event_t* e);

			lv_display_t* m_display;			 ///< Display followed
			lv_timer_t* m_clearTimer = nullptr;	 ///< Runs clearExpired() while there are highlights
			std::vector<lv_area_t> m_requests;	 ///< Areas asked for since the display last drew
			std::vector<Highlight> m_highlights; ///< Highlights shown, oldest first
			size_t m_nextColour = 0;			 ///< Index in COLOURS of the next refresh's colour
			bool m_rendering = false;			 ///< Whether the display is drawing
			bool m_clearing = false;			 ///< Whether the overlay is asking for areas to be redrawn itself
		};

		/** The overlay, or `nullptr` while there is none. */
		Overlay* s_overlay = nullptr;

		Overlay::Overlay(lv_display_t* display)
			: LvObj(lv_obj_create, "refresh_highlight", lv_display_get_layer_sys(display))
			, m_display(display)
		{
			// Never allocated while drawing
			m_requests.reserve(LV_INV_BUF_SIZE);
			m_highlights.reserve(MAX_HIGHLIGHTS);

			lv_obj_t* root = getRootPtr();
			lv_obj_remove_style_all(root);
			setSize(LV_PCT(100), LV_PCT(100));
			// Touches go to what is under it
			setFlag(LV_OBJ_FLAG_CLICKABLE, false);
			setFlag(LV_OBJ_FLAG_SCROLLABLE, false);
			addEventCallback([](lv_event_t* e)
							 { static_cast<Overlay*>(lv_event_get_user_data(e))->draw(lv_event_get_layer(e)); },
							 LV_EVENT_DRAW_MAIN,
							 this);
			Xml::WidgetSupport::deleteWith(root, this);

			m_clearTimer = lv_timer_create([](lv_timer_t* timer)
										   { static_cast<Overlay*>(lv_timer_get_user_data(timer))->clearExpired(); },
										   static_cast<uint32_t>(CLEAR_PERIOD.count()),
										   this);
			lv_timer_pause(m_clearTimer);
			for (const lv_event_code_t code : {LV_EVENT_INVALIDATE_AREA, LV_EVENT_RENDER_START, LV_EVENT_RENDER_READY})
			{
				lv_display_add_event_cb(m_display, displayEventCb, code, this);
			}
		}

		Overlay::~Overlay()
		{
			lv_display_remove_event_cb_with_user_data(m_display, displayEventCb, this);
			lv_timer_delete(m_clearTimer);
			s_overlay = nullptr;
		}

		void Overlay::request(const lv_area_t& area)
		{
			if (std::ranges::any_of(m_requests,
									[&area](const lv_area_t& asked) { return lv_area_is_in(&area, &asked, 0); }))
			{
				return;
			}
			if (m_requests.size() >= LV_INV_BUF_SIZE)
			{
				// With more than it has room for, LVGL redraws the whole display
				m_requests.clear();
				m_requests.push_back({0,
									  0,
									  lv_display_get_horizontal_resolution(m_display) - 1,
									  lv_display_get_vertical_resolution(m_display) - 1});
				return;
			}
			m_requests.push_back(area);
		}

		void Overlay::joinRequests()
		{
			for (size_t into = 0; into < m_requests.size(); into++)
			{
				for (size_t from = 0; from < m_requests.size();)
				{
					lv_area_t joined;
					lv_area_join(&joined, &m_requests[into], &m_requests[from]);
					if (from == into || !lv_area_is_on(&m_requests[into], &m_requests[from]) ||
						lv_area_get_size(&joined) >=
							lv_area_get_size(&m_requests[into]) + lv_area_get_size(&m_requests[from]))
					{
						from++;
						continue;
					}
					m_requests[into] = joined;
					m_requests.erase(m_requests.begin() + static_cast<std::ptrdiff_t>(from));
					if (from < into)
					{
						into--;
					}
				}
			}
		}

		void Overlay::highlightRequests()
		{
			if (m_requests.empty())
			{
				return; // Only highlights are being removed
			}
			joinRequests();
			const lv_palette_t colour = COLOURS[m_nextColour];
			m_nextColour = (m_nextColour + 1) % COLOURS.size();
			for (const lv_area_t& area : m_requests)
			{
				// Those inside it are drawn over
				std::erase_if(m_highlights,
							  [&area](const Highlight& shown) { return lv_area_is_in(&shown.area, &area, 0); });
				if (m_highlights.size() < MAX_HIGHLIGHTS)
				{
					m_highlights.push_back({.area = area, .colour = colour, .shownAt = lv_tick_get()});
				}
			}
			m_requests.clear();
			lv_timer_resume(m_clearTimer);
		}

		void Overlay::clearExpired()
		{
			m_clearing = true;
			std::erase_if(m_highlights,
						  [this](const Highlight& shown)
						  {
							  if (lv_tick_elaps(shown.shownAt) < SHOWN_FOR.count())
							  {
								  return false;
							  }
							  lv_obj_invalidate_area(getRootPtr(), &shown.area);
							  return true;
						  });
			m_clearing = false;
			if (m_highlights.empty())
			{
				lv_timer_pause(m_clearTimer);
			}
		}

		void Overlay::draw(lv_layer_t* layer) const
		{
			lv_draw_rect_dsc_t rect;
			lv_draw_rect_dsc_init(&rect);
			rect.bg_opa = TINT_OPA;
			rect.border_width = OUTLINE_WIDTH;
			for (const Highlight& highlight : m_highlights)
			{
				if (!lv_area_is_on(&highlight.area, &layer->_clip_area))
				{
					continue;
				}
				rect.bg_color = lv_palette_main(highlight.colour);
				rect.border_color = rect.bg_color;
				lv_draw_rect(layer, &rect, &highlight.area);
			}
		}

		void Overlay::displayEventCb(lv_event_t* e)
		{
			auto& overlay = *static_cast<Overlay*>(lv_event_get_user_data(e));
			switch (lv_event_get_code(e))
			{
			case LV_EVENT_INVALIDATE_AREA:
				// LVGL also sends it while drawing, with an area that isn't redrawn, to ask how high a strip may be
				if (!overlay.m_rendering && !overlay.m_clearing)
				{
					overlay.request(*static_cast<const lv_area_t*>(lv_event_get_param(e)));
				}
				break;
			case LV_EVENT_RENDER_START:
				overlay.m_rendering = true;
				overlay.highlightRequests();
				break;
			case LV_EVENT_RENDER_READY:
				overlay.m_rendering = false;
				break;
			default:
				break;
			}
		}
	} // namespace

	void show(bool shown)
	{
		if (shown == isShown())
		{
			return;
		}
		if (!shown)
		{
			lv_obj_delete(s_overlay->getRootPtr()); // Deletes the overlay, and has what it covered redrawn
			return;
		}
		if (lv_display_t* display = lv_display_get_default())
		{
			s_overlay = new Overlay(display);
		}
	}

	bool isShown()
	{
		return s_overlay != nullptr;
	}
} // namespace UI::RefreshHighlight
