/*
 * test_fit.cpp
 *
 * <ds_fit> (src/UI/Widgets/Layout/DsFit.h): what is inside it laid out in the roomiest of its arrangements that fits,
 * chosen again as its size, its content or the font changes.
 */

#include "UI/Widgets/Layout/DsFit.h"
#include "UI/Xml/View/XmlView.h"
#include "helix_xml.h"
#include "test_utils/UiTestSuite.h"
#include <gtest/gtest.h>
#include <memory>
#include <string>

namespace
{
	/*
	 * A row of three boxes, 100 wide each, in a ds_fit whose width the test sets: `wide` shows all three side by side
	 * (300), `two` hides the third (200), `one` shows only the first (100). The row mustn't overflow across; the ds_fit
	 * may scroll down. A label after the ds_fit shows `fit.wide` if it could see it.
	 */
	constexpr const char* ROW = R"(
		<component>
			<styles>
				<style name="box" width="100" height="40" pad_all="0" border_width="0" radius="0"/>
			</styles>
			<view extends="lv_obj" width="400" height="200" style_pad_all="0" flex_flow="column">
				<ds_fit name="fit" arrangements="wide two one" must_fit="row.x" width="300" height="content"
						style_pad_all="0" style_border_width="0">
					<lv_obj name="row" width="100%" height="content" flex_flow="row" style_pad_all="0"
							style_pad_column="0" style_border_width="0">
						<lv_obj name="first"><style name="box"/></lv_obj>
						<lv_obj name="second"><style name="box"/>
							<bind_flag_if cond="fit.one" flag="hidden"/>
						</lv_obj>
						<lv_obj name="third"><style name="box"/>
							<bind_flag_if cond="not fit.wide" flag="hidden"/>
						</lv_obj>
					</lv_obj>
					<lv_label name="inside" bind_text="fit.wide"/>
				</ds_fit>
				<lv_label name="after" text="none"/>
			</view>
		</component>)";
} // namespace

class TestFit : public UiTestSuite
{
  protected:
	TestFit()
	{
		lv_xml_register_component_from_data("test_fit_row", ROW);
		m_view = std::make_unique<UI::Xml::XmlView>("row", screen, "test_fit_row");
		m_view->show();
		settle();
	}

	~TestFit() override
	{
		m_view.reset();
		lv_xml_component_unregister("test_fit_row");
	}

	/** The part called `name` */
	lv_obj_t* part(const char* name) const { return lv_obj_find_by_name(m_view->getRootPtr(), name); }

	/** The ds_fit */
	UI::Xml::DsFit& fit() const { return *UI::Xml::DsFit::of(part("fit")); }

	/** Draw the screen, before which the ds_fit chooses */
	static void settle() { lv_refr_now(nullptr); }

	/** Make the ds_fit `width` wide */
	void resize(int32_t width)
	{
		lv_obj_set_width(part("fit"), width);
		settle();
	}

	/** Whether the part called `name` is shown */
	bool shown(const char* name) const { return !lv_obj_has_flag(part(name), LV_OBJ_FLAG_HIDDEN); }

	std::unique_ptr<UI::Xml::XmlView> m_view;
};

TEST_F(TestFit, TheRoomiestArrangementThatFitsIsUsed)
{
	EXPECT_EQ(fit().chosen(), "wide");
	EXPECT_TRUE(shown("third"));
	EXPECT_EQ(std::string(lv_label_get_text(part("inside"))), "1");

	// Too narrow for three, then two, then even one: the last is used, overflowing as it must
	resize(250);
	EXPECT_EQ(fit().chosen(), "two");
	EXPECT_FALSE(shown("third"));
	EXPECT_TRUE(shown("second"));
	resize(150);
	EXPECT_EQ(fit().chosen(), "one");
	EXPECT_FALSE(shown("second"));
	resize(50);
	EXPECT_EQ(fit().chosen(), "one");

	// Room again: back to the roomiest
	resize(300);
	EXPECT_EQ(fit().chosen(), "wide");
	EXPECT_TRUE(shown("third"));
	EXPECT_EQ(std::string(lv_label_get_text(part("inside"))), "1");
}

TEST_F(TestFit, ContentPlacedFromItsEndOverflowsBeyondItsStart)
{
	// The row placed from its end: three boxes in 250 reach 50 beyond its left, which LVGL can't scroll to
	lv_obj_set_style_flex_main_place(part("row"), LV_FLEX_ALIGN_END, LV_PART_MAIN);
	resize(250);
	EXPECT_EQ(fit().chosen(), "two");

	// Room again: back to the roomiest
	resize(300);
	EXPECT_EQ(fit().chosen(), "wide");
}

TEST_F(TestFit, ItChoosesAgainWhenItsContentChanges)
{
	// A part growing (a longer value, another axis) makes the roomiest overflow, though the ds_fit's size is the same
	lv_obj_set_width(part("first"), 150);
	settle();
	EXPECT_EQ(fit().chosen(), "two");
	lv_obj_set_width(part("first"), 100);
	settle();
	EXPECT_EQ(fit().chosen(), "wide");
}

TEST_F(TestFit, ItChoosesAgainWhenItsOwnContentChanges)
{
	// A ds_fit that is its own part, the same size whatever it holds: rows 40 tall (`tall`) or 20 (`short`), in 100
	constexpr const char* ROWS = R"(
		<component>
			<styles>
				<style name="short" height="20"/>
			</styles>
			<view extends="lv_obj" width="400" height="300" style_pad_all="0">
				<ds_fit name="fit" arrangements="tall short" must_fit="fit" width="100%" height="100"
						flex_flow="column" style_pad_all="0" style_pad_row="0" style_border_width="0">
					<lv_obj name="first" width="100%" height="40">
						<bind_style_if name="short" cond="fit.short"/>
					</lv_obj>
					<lv_obj name="second" width="100%" height="40">
						<bind_style_if name="short" cond="fit.short"/>
					</lv_obj>
					<lv_obj name="third" width="100%" height="40" hidden="true">
						<bind_style_if name="short" cond="fit.short"/>
					</lv_obj>
				</ds_fit>
			</view>
		</component>)";
	lv_xml_register_component_from_data("test_fit_rows", ROWS);
	{
		UI::Xml::XmlView view("rows", screen, "test_fit_rows");
		view.show();
		lv_refr_now(nullptr);
		UI::Xml::DsFit& fit = *UI::Xml::DsFit::of(lv_obj_find_by_name(view.getRootPtr(), "fit"));
		lv_obj_t* third = lv_obj_find_by_name(view.getRootPtr(), "third");
		EXPECT_EQ(fit.chosen(), "tall");

		// Another row (another tool, once the printer's are known): three tall ones overflow, so the short ones
		lv_obj_remove_flag(third, LV_OBJ_FLAG_HIDDEN);
		lv_refr_now(nullptr);
		EXPECT_EQ(fit.chosen(), "short");

		// The row gone again (a tool removed): room for the tall ones
		lv_obj_add_flag(third, LV_OBJ_FLAG_HIDDEN);
		lv_refr_now(nullptr);
		EXPECT_EQ(fit.chosen(), "tall");
	}
	lv_xml_component_unregister("test_fit_rows");
}

TEST_F(TestFit, ItFitsTheRoomItIsShownIn)
{
	// A ds_fit as tall as its rows, 40 tall (`tall`) or 20 (`short`), in a box as tall as what it holds, in a box 100
	// tall: the room it is shown in, as a dialog's body is
	constexpr const char* ROOM = R"(
		<component>
			<styles>
				<style name="tall" height="40"/>
				<style name="short" height="20"/>
			</styles>
			<view extends="lv_obj" width="400" height="300" style_pad_all="0">
				<lv_obj name="box" width="100%" height="100" style_pad_all="0" style_border_width="0">
					<lv_obj name="around" width="100%" height="content" style_pad_all="0" style_border_width="0">
						<ds_fit name="fit" arrangements="tall short" must_fit="room.y" width="100%" height="content"
								flex_flow="column" style_pad_all="0" style_pad_row="0" style_border_width="0">
							<lv_obj name="first" width="100%">
								<style name="tall"/>
								<bind_style_if name="short" cond="fit.short"/>
							</lv_obj>
							<lv_obj name="second" width="100%">
								<style name="tall"/>
								<bind_style_if name="short" cond="fit.short"/>
							</lv_obj>
							<lv_obj name="third" width="100%" hidden="true">
								<style name="tall"/>
								<bind_style_if name="short" cond="fit.short"/>
							</lv_obj>
						</ds_fit>
					</lv_obj>
				</lv_obj>
			</view>
		</component>)";
	lv_xml_register_component_from_data("test_fit_room", ROOM);
	{
		UI::Xml::XmlView view("room", screen, "test_fit_room");
		view.show();
		lv_refr_now(nullptr);
		UI::Xml::DsFit& fit = *UI::Xml::DsFit::of(lv_obj_find_by_name(view.getRootPtr(), "fit"));
		lv_obj_t* box = lv_obj_find_by_name(view.getRootPtr(), "box");
		lv_obj_t* third = lv_obj_find_by_name(view.getRootPtr(), "third");
		EXPECT_EQ(fit.chosen(), "tall") << "two tall rows fit the box";

		// Three tall rows would make the box scroll, though nothing around the ds_fit is any shorter than it
		lv_obj_remove_flag(third, LV_OBJ_FLAG_HIDDEN);
		lv_refr_now(nullptr);
		EXPECT_EQ(fit.chosen(), "short");
		EXPECT_LE(lv_obj_get_scroll_bottom(box), 0) << "nothing to scroll";

		// The room taller (a screen turned, say): the tall rows again
		lv_obj_set_height(box, 150);
		lv_refr_now(nullptr);
		EXPECT_EQ(fit.chosen(), "tall");
	}
	lv_xml_component_unregister("test_fit_room");
}

TEST_F(TestFit, EveryPartSoNamedMustFit)
{
	// Two rows called `row`, as a list's items are alike, 200 wide: two boxes 100 wide each (`wide`) or one (`one`);
	// the second row's first box can grow
	constexpr const char* ROWS = R"(
		<component>
			<styles>
				<style name="box" width="100" height="40" pad_all="0" border_width="0" radius="0"/>
				<style name="row" width="200" height="content" pad_all="0" pad_column="0" border_width="0"/>
			</styles>
			<view extends="lv_obj" width="400" height="300" style_pad_all="0">
				<ds_fit name="fit" arrangements="wide one" must_fit="row.x" width="100%" height="content"
						flex_flow="column" style_pad_all="0" style_border_width="0">
					<lv_obj name="row" flex_flow="row"><style name="row"/>
						<lv_obj><style name="box"/></lv_obj>
						<lv_obj><style name="box"/><bind_flag_if cond="fit.one" flag="hidden"/></lv_obj>
					</lv_obj>
					<lv_obj name="row" flex_flow="row"><style name="row"/>
						<lv_obj name="growing"><style name="box"/></lv_obj>
						<lv_obj><style name="box"/><bind_flag_if cond="fit.one" flag="hidden"/></lv_obj>
					</lv_obj>
				</ds_fit>
			</view>
		</component>)";
	lv_xml_register_component_from_data("test_fit_named_rows", ROWS);
	{
		UI::Xml::XmlView view("rows", screen, "test_fit_named_rows");
		view.show();
		lv_refr_now(nullptr);
		UI::Xml::DsFit& fit = *UI::Xml::DsFit::of(lv_obj_find_by_name(view.getRootPtr(), "fit"));
		EXPECT_EQ(fit.chosen(), "wide");

		// Only the second row overflowing is enough, and it is followed as the first one is
		lv_obj_set_width(lv_obj_find_by_name(view.getRootPtr(), "growing"), 150);
		lv_refr_now(nullptr);
		EXPECT_EQ(fit.chosen(), "one");
		lv_obj_set_width(lv_obj_find_by_name(view.getRootPtr(), "growing"), 100);
		lv_refr_now(nullptr);
		EXPECT_EQ(fit.chosen(), "wide");
	}
	lv_xml_component_unregister("test_fit_named_rows");
}

TEST_F(TestFit, ItsNamesAreOnlyForWhatIsInsideIt)
{
	// The label after it was built outside it: `fit.wide` was no name there, so it keeps its own text
	EXPECT_EQ(std::string(lv_label_get_text(part("after"))), "none");
	EXPECT_EQ(lv_xml_subject_ctx_find(lv_xml_subject_ctx_get_active(), "fit.wide"), nullptr);
}

TEST_F(TestFit, HiddenItWaitsUntilItIsShown)
{
	lv_obj_add_flag(m_view->getRootPtr(), LV_OBJ_FLAG_HIDDEN);
	resize(150);
	EXPECT_EQ(fit().chosen(), "wide") << "hidden, its sizes aren't kept up to date";
	lv_obj_remove_flag(m_view->getRootPtr(), LV_OBJ_FLAG_HIDDEN);
	settle();
	EXPECT_EQ(fit().chosen(), "one");
}

TEST_F(TestFit, ChoosingDoesNotLoop)
{
	// Each try changes the parts' layout, which would ask to choose again: one frame chooses once, then nothing asks
	resize(250);
	EXPECT_EQ(fit().chosen(), "two");
	for (int i = 0; i < 5; i++)
	{
		settle();
	}
	EXPECT_EQ(fit().chosen(), "two");
	lv_obj_invalidate(m_view->getRootPtr());
	settle();
	EXPECT_EQ(fit().chosen(), "two");
}

TEST_F(TestFit, ScrollingAPartDoesNotMakeItChooseAgain)
{
	// A list taller than its room, which scrolls down, in a ds_fit that only minds it overflowing across
	constexpr const char* LIST = R"(
		<component>
			<view extends="lv_obj" width="400" height="300" style_pad_all="0">
				<ds_fit name="fit" arrangements="wide narrow" must_fit="list.x" width="100%" height="100%"
						style_pad_all="0">
					<lv_obj name="list" width="100%" height="100%" flex_flow="column" scroll_dir="ver">
						<lv_obj width="100%" height="200"/>
						<lv_obj width="100%" height="200"/>
						<lv_obj width="100%" height="200"/>
					</lv_obj>
				</ds_fit>
			</view>
		</component>)";
	lv_xml_register_component_from_data("test_fit_list", LIST);
	{
		UI::Xml::XmlView view("list", screen, "test_fit_list");
		view.show();
		lv_refr_now(nullptr);
		lv_obj_t* list = lv_obj_find_by_name(view.getRootPtr(), "list");
		UI::Xml::DsFit& fit = *UI::Xml::DsFit::of(lv_obj_find_by_name(view.getRootPtr(), "fit"));
		EXPECT_EQ(fit.chosen(), "wide");

		// Each step of a scroll lays the list out again: nothing it is judged by changed, so it doesn't choose again
		// (trying each arrangement every frame of a scroll was too slow for the screen to follow a finger)
		for (int step = 0; step < 5; step++)
		{
			lv_obj_scroll_by(list, 0, -40, LV_ANIM_OFF);
			lv_obj_update_layout(lv_screen_active());
			EXPECT_GT(lv_obj_get_scroll_top(list), 0) << "it scrolled";
			EXPECT_FALSE(fit.waiting()) << "scrolled " << (step + 1) * 40;
			lv_refr_now(nullptr);
		}
		EXPECT_EQ(fit.chosen(), "wide");
	}
	lv_xml_component_unregister("test_fit_list");
}
