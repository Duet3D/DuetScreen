/*
 * test_dialogs.cpp
 *
 * The dialog surface (src/UI/Xml/Dialogs/DialogHost.h): one dialog at a time, anything opened from it a step of it;
 * the ways out (close, back, tapping outside), blocking steps, alerts set aside, dialogs going with their views, flush
 * steps; prompts asked from code (Prompts.h), handing their answers back; and room for the on-screen keyboard.
 */

#include "UI/Styles/UiSize.h"
#include "UI/Widgets/Layout/DsFit.h"
#include "UI/Xml/Dialogs/Prompts.h"
#include "UI/Xml/Runtime/XmlUi.h"
#include "UI/Xml/View/XmlPresenter.h"
#include "UI/Xml/View/XmlView.h"
#include "test_utils/Dialogs.h"
#include "test_utils/UiTestSuite.h"
#include <filesystem>
#include <fmt/format.h>
#include <fstream>
#include <gtest/gtest.h>
#include <iterator>
#include <string>
#include <string_view>
#include <unistd.h>
#include <vector>

namespace fs = std::filesystem;

namespace
{
	/** Opens the test dialogs, and records what they raise */
	class DialogsPresenter : public UI::Xml::XmlPresenter
	{
	  public:
		DialogsPresenter()
			: XmlPresenter("test_dialogs")
		{
			for (const char* name : {"a", "b", "alert"})
			{
				action(fmt::format("test.dismissed_{:s}", name),
					   "Record that the dialog was dismissed, and close it",
					   [this, name = std::string(name)](const UI::Xml::ActionArgs&)
					   {
						   calls.push_back("dismissed " + name);
						   subject(name).set(0);
					   });
			}
		}

		void fields(UI::Xml::FieldVisitor& f) override
		{
			f.field("a", a, "Opens dialog A");
			f.field("b", b, "Opens dialog B");
			f.field("alert", alert, "Opens the alert");
			f.field("b_blocking", bBlocking, "Opens the blocking dialog");
			f.field("untitled", untitled, "Opens the blocking dialog without a title");
			f.field("form", form, "Opens the form; open from the start");
			f.field("flush", flush, "Opens the flush dialog");
			f.field("headed", headed, "Opens the dialog with widgets in its header");
			f.field("long_headed", longHeaded, "Opens the dialog with widgets in its header and a title of its own");
			f.field("long_title", longTitle, "That dialog's title");
			f.field("wide", wide, "1 to show a wide widget in its header");
			f.field("untitled_headed", untitledHeaded, "Opens the blocking dialog with widgets in its header only");
			f.field("two_footers", twoFooters, "Opens the dialog with two footers");
			f.field("tall_headed", tallHeaded, "Opens the dialog taller than the room, with widgets in its header");
		}

		/** The subject opening the dialog called `name` */
		UI::Xml::IntSubject& subject(const std::string& name) { return name == "a" ? a : name == "b" ? b : alert; }

		UI::Xml::IntSubject a;
		UI::Xml::IntSubject b;
		UI::Xml::IntSubject alert;
		UI::Xml::IntSubject bBlocking;
		UI::Xml::IntSubject untitled;
		UI::Xml::IntSubject form{1};
		UI::Xml::IntSubject flush;
		UI::Xml::IntSubject headed;
		UI::Xml::IntSubject longHeaded;
		UI::Xml::StringSubject<128> longTitle{
			"A title far too long to share its line with the widgets of the header beside it"};
		UI::Xml::IntSubject wide;
		UI::Xml::IntSubject untitledHeaded;
		UI::Xml::IntSubject twoFooters;
		UI::Xml::IntSubject tallHeaded;
		std::vector<std::string> calls;
	};

	/*
	 * The surface, two dialogs, a blocking one, a flush one, four with widgets in their headers, one with two footers
	 * and an alert
	 */
	constexpr std::string_view DIALOGS_SCREEN = R"(
		<component presenter="test_dialogs">
			<view extends="lv_obj" width="100%" height="100%" style_pad_all="0">
				<ds_dialog_host name="dialogs" width="100%" height="100%"/>
				<ds_dialog name="a" bind_open="presenter.a" title="Dialog A">
					<action trigger="dismissed" name="presenter.test.dismissed_a"/>
					<lv_label name="text" text="A"/>
				</ds_dialog>
				<ds_dialog name="b" bind_open="presenter.b" title="Dialog B" width="50%">
					<action trigger="dismissed" name="presenter.test.dismissed_b"/>
					<lv_label name="text" text="B"/>
				</ds_dialog>
				<ds_dialog name="blocking" bind_open="presenter.b_blocking" title="Must answer" blocking="true">
					<lv_label name="text" text="Blocking"/>
				</ds_dialog>
				<ds_dialog name="untitled" bind_open="presenter.untitled" blocking="true">
					<lv_label name="text" text="Untitled"/>
				</ds_dialog>
				<ds_dialog name="flush" bind_open="presenter.flush" title="Flush" flush="true">
					<lv_obj name="rows" width="100%" height="40"/>
					<ds_dialog_footer name="footer">
						<ds_button name="flush_done" text="Done"/>
					</ds_dialog_footer>
				</ds_dialog>
				<ds_dialog name="headed" bind_open="presenter.headed" title="Headed">
					<ds_dialog_header name="header_part">
						<ds_button name="act" text="Act"/>
					</ds_dialog_header>
					<lv_label name="text" text="Headed"/>
				</ds_dialog>
				<ds_dialog name="long_headed" bind_open="presenter.long_headed" bind_title="presenter.long_title">
					<ds_dialog_header name="header_part">
						<ds_button name="long_act" text="Act"/>
						<ds_button name="wide" text="Wide" width="560">
							<bind_flag_if_eq subject="presenter.wide" flag="hidden" ref_value="0"/>
						</ds_button>
					</ds_dialog_header>
					<lv_label name="text" text="Long"/>
				</ds_dialog>
				<ds_dialog name="untitled_headed" bind_open="presenter.untitled_headed" blocking="true">
					<ds_dialog_header name="header_part">
						<ds_button name="untitled_act" text="Act"/>
					</ds_dialog_header>
					<lv_label name="text" text="Untitled"/>
				</ds_dialog>
				<ds_dialog name="two_footers" bind_open="presenter.two_footers" title="Two footers">
					<ds_dialog_footer name="first_footer">
						<ds_button name="first_done" text="First"/>
					</ds_dialog_footer>
					<lv_label name="text" text="Two footers"/>
					<ds_dialog_footer name="second_footer">
						<ds_button name="second_done" text="Second"/>
					</ds_dialog_footer>
				</ds_dialog>
				<ds_dialog name="tall_headed" bind_open="presenter.tall_headed" bind_title="presenter.long_title">
					<ds_dialog_header name="header_part">
						<ds_button name="tall_act" text="Act"/>
					</ds_dialog_header>
					<lv_obj name="rows" width="100%" height="2000"/>
					<ds_dialog_footer name="footer">
						<ds_button name="tall_done" text="Done"/>
					</ds_dialog_footer>
				</ds_dialog>
				<ds_dialog name="alert" bind_open="presenter.alert" title="Alert" alert="true">
					<action trigger="dismissed" name="presenter.test.dismissed_alert"/>
					<lv_label name="text" text="Alert"/>
					<ds_dialog_footer name="footer">
						<ds_button name="done" text="Done"/>
					</ds_dialog_footer>
				</ds_dialog>
				<ds_keyboard name="keyboard" hidden="true" width="100%" height="50%" align="bottom_mid" floating="true"/>
			</view>
		</component>)";

	/* A dialog on its own, with no surface: it opens in the screen's */
	constexpr std::string_view LONE_SCREEN = R"(
		<component presenter="test_dialogs">
			<view extends="lv_obj" width="0" height="0">
				<ds_dialog name="lone" bind_open="presenter.a" title="Lone">
					<lv_label name="text" text="Lone"/>
				</ds_dialog>
			</view>
		</component>)";

	/* A dialog of many text boxes, open from the start, the last far below the room left by the keyboard */
	constexpr std::string_view FORM_SCREEN = R"(
		<component presenter="test_dialogs">
			<view extends="lv_obj" width="100%" height="100%" style_pad_all="0">
				<ds_dialog_host name="dialogs" width="100%" height="100%"/>
				<ds_dialog name="form" bind_open="presenter.form" title="Form" flex_flow="column">
					<ds_textarea name="box_0" one_line="true" width="100%"/>
					<ds_textarea name="box_1" one_line="true" width="100%"/>
					<ds_textarea name="box_2" one_line="true" width="100%"/>
					<ds_textarea name="box_3" one_line="true" width="100%"/>
					<ds_textarea name="box_4" one_line="true" width="100%"/>
					<ds_textarea name="box_5" one_line="true" width="100%"/>
					<ds_textarea name="box_6" one_line="true" width="100%"/>
					<ds_textarea name="box_7" one_line="true" width="100%"/>
					<ds_textarea name="box_8" one_line="true" width="100%"/>
					<ds_textarea name="box_9" one_line="true" width="100%"/>
					<ds_textarea name="box_10" one_line="true" width="100%"/>
					<ds_textarea name="box_11" one_line="true" width="100%"/>
					<ds_textarea name="box_12" one_line="true" width="100%"/>
					<ds_textarea name="box_13" one_line="true" width="100%"/>
					<ds_textarea name="box_14" one_line="true" width="100%"/>
					<ds_textarea name="box_15" one_line="true" width="100%"/>
					<ds_textarea name="box_16" one_line="true" width="100%"/>
					<ds_textarea name="box_17" one_line="true" width="100%"/>
					<ds_textarea name="box_18" one_line="true" width="100%"/>
					<ds_textarea name="box_19" one_line="true" width="100%"/>
					<ds_textarea name="box_20" one_line="true" width="100%"/>
					<ds_textarea name="box_21" one_line="true" width="100%"/>
					<ds_textarea name="box_22" one_line="true" width="100%"/>
					<ds_textarea name="box_23" one_line="true" width="100%"/>
					<ds_dialog_footer name="footer">
						<ds_button name="done" text="Done"/>
					</ds_dialog_footer>
				</ds_dialog>
				<ds_keyboard name="keyboard" hidden="true" width="100%" height="50%" align="bottom_mid" floating="true"/>
			</view>
		</component>)";
} // namespace

class DialogSurface : public UiTestSuite
{
  protected:
	DialogSurface()
	{
		UI::Xml::Presenters::add<DialogsPresenter>("test_dialogs");
		m_userDir = fs::temp_directory_path() / fmt::format("duetscreen-dialogs-{:d}", getpid());
		fs::remove_all(m_userDir);
		fs::create_directories(m_userDir / "test" / "components");
		std::ofstream(m_userDir / "test" / "manifest.json")
			<< R"({"id": "test", "ui_api": "1.0", "components": ["components/*.xml"]})";
		std::ofstream(m_userDir / "test" / "components" / "dialogs_screen.xml") << DIALOGS_SCREEN;
		std::ofstream(m_userDir / "test" / "components" / "form_screen.xml") << FORM_SCREEN;
		std::ofstream(m_userDir / "test" / "components" / "lone_screen.xml") << LONE_SCREEN;
		UI::Xml::deinit();
		UI::Xml::init(UI::Xml::Paths{.builtin = "assets/ui", .user = m_userDir});
	}

	~DialogSurface() override
	{
		m_view.reset();
		fs::remove_all(m_userDir);
	}

	/** Show `component` filling the screen */
	UI::Xml::XmlView& show(const char* component)
	{
		m_view = std::make_unique<UI::Xml::XmlView>(component, lv_screen_active(), component);
		m_view->setSize(lv_pct(100), lv_pct(100));
		m_view->show();
		runTimers();
		return *m_view;
	}

	/** The dialogs screen's presenter */
	DialogsPresenter& presenter() const { return static_cast<DialogsPresenter&>(*m_view->getPresenter()); }

	/** The surface's widget called `name` (its backdrop, card, header buttons) */
	static lv_obj_t* chrome(const char* name) { return lv_obj_find_by_name(TestDialogs::host().root(), name); }

	/** Whether the surface's widget called `name` shows */
	static bool chromeShows(const char* name) { return !lv_obj_has_flag(chrome(name), LV_OBJ_FLAG_HIDDEN); }

	fs::path m_userDir;
	std::unique_ptr<UI::Xml::XmlView> m_view;
};

TEST_F(DialogSurface, ADialogOpenedFromAnotherIsItsNextStep)
{
	show("dialogs_screen");
	presenter().a.set(1);
	ASSERT_NE(TestDialogs::shownNamed("a"), nullptr);
	EXPECT_EQ(TestDialogs::title(), "Dialog A");
	EXPECT_FALSE(chromeShows("back")) << "the first step has no back button";
	EXPECT_TRUE(chromeShows("close"));

	// B opens while A is open: it is A's next step, coming from A
	presenter().b.set(1);
	ASSERT_NE(TestDialogs::shownNamed("b"), nullptr);
	EXPECT_EQ(TestDialogs::host().shownSteps(), 2u);
	EXPECT_EQ(TestDialogs::title(), "Dialog B");
	EXPECT_EQ(std::string(lv_label_get_text(chrome("from"))), "Dialog A");
	EXPECT_TRUE(chromeShows("back"));

	// Back: B is dismissed, A shows again as it was
	TestDialogs::tapHeader("back");
	EXPECT_NE(TestDialogs::shownNamed("a"), nullptr);
	EXPECT_EQ(presenter().calls, (std::vector<std::string>{"dismissed b"}));
	EXPECT_EQ(presenter().b.get(), 0);

	// Close: the whole dialog
	presenter().b.set(1);
	TestDialogs::tapHeader("close");
	EXPECT_EQ(TestDialogs::shown(), nullptr);
	EXPECT_EQ(presenter().calls, (std::vector<std::string>{"dismissed b", "dismissed b", "dismissed a"}));
	EXPECT_TRUE(lv_obj_has_flag(TestDialogs::host().root(), LV_OBJ_FLAG_HIDDEN));
}

TEST_F(DialogSurface, AFlushStepsContentReachesTheCardsEdges)
{
	show("dialogs_screen");
	const auto inset = []
	{
		lv_obj_update_layout(lv_screen_active());
		lv_area_t body;
		lv_area_t content;
		lv_obj_get_coords(chrome("body"), &body);
		lv_obj_get_coords(lv_obj_get_child(TestDialogs::shown(), 0), &content);
		return content.x1 - body.x1;
	};

	// The flush step's rows fill the body, which has no padding, nor has the step; its footer keeps a gap over it
	presenter().flush.set(1);
	ASSERT_NE(TestDialogs::shownNamed("flush"), nullptr);
	EXPECT_EQ(inset(), 0);
	EXPECT_EQ(lv_obj_get_style_pad_top(chrome("body"), LV_PART_MAIN), 0);
	EXPECT_GT(lv_obj_get_style_pad_top(chrome("footer"), LV_PART_MAIN), 0);

	// A step opened from it has the body's padding again, and going back is flush once more
	presenter().b.set(1);
	ASSERT_NE(TestDialogs::shownNamed("b"), nullptr);
	EXPECT_GT(inset(), 0);
	TestDialogs::tapHeader("back");
	ASSERT_NE(TestDialogs::shownNamed("flush"), nullptr);
	EXPECT_EQ(inset(), 0);
}

TEST_F(DialogSurface, AStepsHeaderWidgetsShowInTheHeaderWhileItIsShown)
{
	show("dialogs_screen");
	presenter().headed.set(1);
	ASSERT_NE(TestDialogs::shownNamed("headed"), nullptr);
	lv_obj_t* headed = TestDialogs::shown();
	lv_obj_t* act = TestDialogs::find("act");
	ASSERT_NE(act, nullptr);
	EXPECT_EQ(lv_obj_get_parent(lv_obj_get_parent(act)), chrome("header_items")) << "beside the title";
	EXPECT_TRUE(chromeShows("header_items"));
	lv_obj_update_layout(lv_screen_active());
	lv_area_t title;
	lv_area_t button;
	lv_area_t close;
	lv_obj_get_coords(chrome("title"), &title);
	lv_obj_get_coords(act, &button);
	lv_obj_get_coords(chrome("close"), &close);
	EXPECT_LT(title.x2, button.x1);
	EXPECT_LT(button.x2, close.x1) << "before the close button";

	// A step opened from it has none: they go back into the step, and come back with it
	presenter().b.set(1);
	EXPECT_FALSE(chromeShows("header_items"));
	EXPECT_EQ(lv_obj_get_parent(lv_obj_get_parent(act)), headed);
	TestDialogs::tapHeader("back");
	EXPECT_EQ(lv_obj_get_parent(lv_obj_get_parent(act)), chrome("header_items"));

	// Closed, they are back where they were written
	TestDialogs::tapHeader("close");
	EXPECT_EQ(lv_obj_get_parent(lv_obj_get_parent(act)), headed);
	EXPECT_EQ(lv_obj_get_index(lv_obj_get_parent(act)), 0);
}

TEST_F(DialogSurface, HeaderWidgetsStayInTheContentOfAChromeWithNoPlaceForThem)
{
	// An untitled blocking step has a header only for its widgets
	show("dialogs_screen");
	presenter().untitledHeaded.set(1);
	lv_refr_now(nullptr);
	ASSERT_NE(TestDialogs::shownNamed("untitled_headed"), nullptr);
	EXPECT_TRUE(chromeShows("header"));
	EXPECT_EQ(lv_obj_get_parent(lv_obj_get_parent(TestDialogs::find("untitled_act"))), chrome("header_items"));
	presenter().untitledHeaded.set(0);
	m_view.reset();

	// A chrome of the user's, written before steps had widgets for the header: there is no header to show
	std::ifstream builtin("assets/ui/components/dialogs/dialog_host.xml");
	std::string xml((std::istreambuf_iterator<char>(builtin)), std::istreambuf_iterator<char>());
	const size_t start = xml.find("<lv_obj name=\"header_items\"");
	ASSERT_NE(start, std::string::npos);
	xml.erase(start, xml.find("</lv_obj>", start) + std::string_view("</lv_obj>").size() - start);
	std::ofstream(m_userDir / "test" / "components" / "dialog_host.xml") << xml;
	UI::Xml::deinit();
	UI::Xml::init(UI::Xml::Paths{.builtin = "assets/ui", .user = m_userDir});
	ASSERT_EQ(UI::Xml::findComponent("dialog_host")->bundle, "test");

	show("dialogs_screen");
	presenter().untitledHeaded.set(1);
	lv_refr_now(nullptr);
	ASSERT_NE(TestDialogs::shownNamed("untitled_headed"), nullptr);
	EXPECT_EQ(chrome("header_items"), nullptr);
	EXPECT_FALSE(chromeShows("header")) << "nothing to show in it";
	lv_obj_t* part = lv_obj_get_parent(TestDialogs::find("untitled_act"));
	EXPECT_EQ(lv_obj_get_parent(part), TestDialogs::shownNamed("untitled_headed")) << "left in the content";
	presenter().untitledHeaded.set(0);
}

TEST_F(DialogSurface, OfTwoPartsOfAKindTheFirstWrittenIsShown)
{
	show("dialogs_screen");
	presenter().twoFooters.set(1);
	lv_refr_now(nullptr);
	lv_obj_t* content = TestDialogs::shownNamed("two_footers");
	ASSERT_NE(content, nullptr);
	EXPECT_EQ(lv_obj_get_parent(lv_obj_get_parent(TestDialogs::find("first_done"))), chrome("footer"));
	EXPECT_EQ(lv_obj_get_parent(lv_obj_get_parent(TestDialogs::find("second_done"))), content) << "left in the content";
	UI::closeDialogs();
}

TEST_F(DialogSurface, ATitleTooLongForTheHeaderWidgetsBesideItHasThemUnderIt)
{
	show("dialogs_screen");
	const auto arrangement = [] { return std::string(UI::Xml::DsFit::of(chrome("heading"))->chosen()); };
	const auto coords = [](lv_obj_t* obj)
	{
		lv_area_t area;
		lv_obj_get_coords(obj, &area);
		return area;
	};

	// A title that fits on a line beside them
	presenter().headed.set(1);
	lv_refr_now(nullptr);
	EXPECT_EQ(arrangement(), "beside");
	UI::closeDialogs();

	// One that doesn't wraps across the header, the widgets on a line under it, at its end; the close button stays
	presenter().longHeaded.set(1);
	lv_refr_now(nullptr);
	ASSERT_NE(TestDialogs::shownNamed("long_headed"), nullptr);
	EXPECT_EQ(arrangement(), "under");
	const lv_area_t title = coords(chrome("title"));
	const lv_area_t act = coords(TestDialogs::find("long_act"));
	const lv_area_t close = coords(chrome("close"));
	EXPECT_GT(lv_area_get_height(&title),
			  lv_font_get_line_height(lv_obj_get_style_text_font(chrome("title"), LV_PART_MAIN)))
		<< "wrapped";
	EXPECT_GT(act.y1, title.y2) << "under the title";
	EXPECT_LT(act.x2, close.x1) << "before the close button";
	EXPECT_LT(title.x2, close.x1);
	EXPECT_LE(coords(chrome("header")).x2, coords(chrome("card")).x2) << "nothing reaches beyond the card";
	const int32_t tall = lv_obj_get_height(chrome("header"));
	UI::closeDialogs();

	// A dialog after it whose title fits beside them has them beside it again, in a header no taller than it needs
	presenter().headed.set(1);
	lv_refr_now(nullptr);
	EXPECT_EQ(arrangement(), "beside");
	EXPECT_LT(lv_obj_get_height(chrome("header")), tall);
	UI::closeDialogs();

	// While a dialog is open: its title becoming short enough has them beside it again
	presenter().longHeaded.set(1);
	lv_refr_now(nullptr);
	EXPECT_EQ(arrangement(), "under");
	presenter().longTitle.set("Short");
	lv_refr_now(nullptr);
	EXPECT_EQ(arrangement(), "beside");

	// A title on one line, too long to fit beside them, becoming short enough
	std::string oneLine = "A title";
	lv_point_t size{};
	const lv_font_t* font = lv_obj_get_style_text_font(chrome("title"), LV_PART_MAIN);
	while (size.x < lv_obj_get_width(chrome("heading")) - 20)
	{
		oneLine += "x";
		lv_text_get_size(&size, oneLine.c_str(), font, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
	}
	presenter().longTitle.set(oneLine.c_str());
	lv_refr_now(nullptr);
	EXPECT_EQ(arrangement(), "under");
	EXPECT_EQ(lv_obj_get_height(chrome("title")), lv_font_get_line_height(font)) << "on one line";
	presenter().longTitle.set("Short");
	lv_refr_now(nullptr);
	EXPECT_EQ(arrangement(), "beside");

	// And its widgets: grown too wide to fit beside the title (not under it), then narrow again
	presenter().wide.set(1);
	lv_refr_now(nullptr);
	EXPECT_EQ(arrangement(), "under");
	presenter().wide.set(0);
	lv_refr_now(nullptr);
	EXPECT_EQ(arrangement(), "beside");
	UI::closeDialogs();
}

TEST_F(DialogSurface, ATallCardFitsTheRoomWhateverItsHeaderHoldsAndShowsItsFooter)
{
	show("dialogs_screen");
	const auto arrangement = [] { return std::string(UI::Xml::DsFit::of(chrome("heading"))->chosen()); };
	const auto coords = [](lv_obj_t* obj)
	{
		lv_area_t area;
		lv_obj_get_coords(obj, &area);
		return area;
	};
	// The card within the room, and its body, scrolled, ending above its footer, which shows
	const auto expectFits = [&coords](const char* when)
	{
		const lv_area_t room = coords(chrome("backdrop"));
		const lv_area_t card = coords(chrome("card"));
		const lv_area_t body = coords(chrome("body"));
		const lv_area_t done = coords(TestDialogs::find("tall_done"));
		EXPECT_LE(card.y2, room.y2) << when << ": the card fits the room";
		EXPECT_LE(body.y2, done.y1) << when << ": the body ends above the footer";
		EXPECT_LE(done.y2, card.y2 - lv_obj_get_style_border_width(chrome("card"), LV_PART_MAIN))
			<< when << ": its footer shows";
	};

	// The header was last laid out with the widgets beside the title
	presenter().headed.set(1);
	lv_refr_now(nullptr);
	ASSERT_EQ(arrangement(), "beside");
	UI::closeDialogs();

	// A tall dialog whose title has them under it: the taller header leaves the body less room
	presenter().tallHeaded.set(1);
	lv_refr_now(nullptr);
	ASSERT_NE(TestDialogs::shownNamed("tall_headed"), nullptr);
	ASSERT_EQ(arrangement(), "under");
	expectFits("opened");

	// Its title becoming short enough to have them beside it again: the body has that room back
	const int32_t body = lv_obj_get_height(chrome("body"));
	presenter().longTitle.set("Short");
	lv_refr_now(nullptr);
	ASSERT_EQ(arrangement(), "beside");
	expectFits("title shortened");
	EXPECT_GT(lv_obj_get_height(chrome("body")), body) << "the body has the room back";

	// And long again, while it is open
	presenter().longTitle.set("A title far too long to share its line with the widgets of the header beside it");
	lv_refr_now(nullptr);
	ASSERT_EQ(arrangement(), "under");
	expectFits("title lengthened");
	UI::closeDialogs();
}

TEST_F(DialogSurface, ClosingAStepByItsSubjectTakesTheStepsAboveIt)
{
	show("dialogs_screen");
	presenter().a.set(1);
	presenter().b.set(1);

	// B closed by its own subject: back to A, nothing dismissed
	presenter().b.set(0);
	EXPECT_NE(TestDialogs::shownNamed("a"), nullptr);
	EXPECT_TRUE(presenter().calls.empty());

	// A closed by its subject takes B with it, which is told
	presenter().b.set(1);
	presenter().a.set(0);
	EXPECT_EQ(TestDialogs::shown(), nullptr);
	EXPECT_EQ(presenter().calls, (std::vector<std::string>{"dismissed b"}));
}

TEST_F(DialogSurface, TappingOutsideClosesTheDialogUnlessAStepIsBlocking)
{
	show("dialogs_screen");
	presenter().a.set(1);
	presenter().b.set(1);
	lv_obj_send_event(chrome("backdrop"), LV_EVENT_CLICKED, nullptr);
	EXPECT_EQ(TestDialogs::shown(), nullptr);

	// A blocking step: no close or back button, and tapping outside does nothing
	presenter().calls.clear();
	presenter().a.set(1);
	presenter().bBlocking.set(1);
	ASSERT_NE(TestDialogs::shownNamed("blocking"), nullptr);
	EXPECT_FALSE(chromeShows("close"));
	EXPECT_FALSE(chromeShows("back"));
	lv_obj_send_event(chrome("backdrop"), LV_EVENT_CLICKED, nullptr);
	EXPECT_NE(TestDialogs::shownNamed("blocking"), nullptr);
	EXPECT_TRUE(presenter().calls.empty());
	presenter().bBlocking.set(0);
	presenter().a.set(0);

	// A blocking dialog without a title has nothing for its header to show: no header
	presenter().untitled.set(1);
	ASSERT_NE(TestDialogs::shownNamed("untitled"), nullptr);
	EXPECT_FALSE(chromeShows("header"));
	presenter().untitled.set(0);
}

TEST_F(DialogSurface, AnAlertSetsTheDialogAsideUntilItIsAnswered)
{
	show("dialogs_screen");
	presenter().a.set(1);
	presenter().b.set(1);
	presenter().alert.set(1);
	ASSERT_NE(TestDialogs::shownNamed("alert"), nullptr);
	EXPECT_EQ(TestDialogs::host().shownSteps(), 1u);
	EXPECT_FALSE(chromeShows("back"));

	// Closing the alert brings the dialog back as it was, untold
	TestDialogs::tapHeader("close");
	EXPECT_NE(TestDialogs::shownNamed("b"), nullptr);
	EXPECT_EQ(TestDialogs::host().shownSteps(), 2u);
	EXPECT_EQ(presenter().calls, (std::vector<std::string>{"dismissed alert"}));

	// Navigation closing the user's dialog leaves an alert
	presenter().alert.set(1);
	UI::closeDialogs();
	EXPECT_NE(TestDialogs::shownNamed("alert"), nullptr);
	presenter().alert.set(0);
	EXPECT_EQ(TestDialogs::shown(), nullptr);
}

TEST_F(DialogSurface, ADialogGoesWithItsView)
{
	show("dialogs_screen");
	presenter().a.set(1);
	auto lone = std::make_unique<UI::Xml::XmlView>("lone_screen", lv_screen_active(), "lone_screen");
	lone->show();
	static_cast<DialogsPresenter&>(*lone->getPresenter()).a.set(1);
	ASSERT_NE(TestDialogs::shownNamed("lone"), nullptr);
	EXPECT_EQ(TestDialogs::host().shownSteps(), 2u);

	// The lone dialog's view goes: so does its step, and the dialog under it shows again
	lone.reset();
	EXPECT_NE(TestDialogs::shownNamed("a"), nullptr);
	EXPECT_EQ(TestDialogs::host().shownSteps(), 1u);
}

TEST_F(DialogSurface, ADialogOpenFromTheStartOpensOnceTheViewIsBuilt)
{
	show("form_screen");
	ASSERT_NE(TestDialogs::shownNamed("form"), nullptr);
	EXPECT_EQ(TestDialogs::title(), "Form");
}

TEST_F(DialogSurface, PromptsHandTheirAnswerBackOnceGone)
{
	show("dialogs_screen");

	// A number, typed and confirmed
	std::vector<float> numbers;
	UI::Xml::Prompts::askNumber(
		{.header = "Speed", .min = 0, .max = 100, .value = 50, .onConfirm = [&](float v) { numbers.push_back(v); }});
	ASSERT_NE(TestDialogs::shownNamed("dialog_number"), nullptr);
	EXPECT_EQ(TestDialogs::title(), "Speed");
	EXPECT_EQ(TestDialogs::text("range"), "0 to 100");
	TestDialogs::enterOnPad("75");
	EXPECT_EQ(numbers, std::vector<float>{75});
	EXPECT_EQ(TestDialogs::shown(), nullptr);

	// A choice, asked from a dialog: its next step, choosing goes back to the dialog
	presenter().a.set(1);
	std::string chosen;
	UI::Xml::Prompts::askChoice({.title = "Colour",
								 .choices = {{.value = "r", .title = "Red"}, {.value = "g", .title = "Green"}},
								 .chosen = "g",
								 .onChoose = [&](const std::string& v) { chosen = v; }});
	ASSERT_NE(TestDialogs::shownNamed("dialog_choice"), nullptr);
	EXPECT_EQ(TestDialogs::host().shownSteps(), 2u);
	ASSERT_EQ(TestDialogs::choiceCount(), 2u);
	EXPECT_EQ(TestDialogs::chosenIndex(), 1);
	TestDialogs::choose(0);
	EXPECT_EQ(chosen, "r");
	EXPECT_NE(TestDialogs::shownNamed("a"), nullptr);

	// A question left without answering: no
	int yes = 0;
	int no = 0;
	UI::Xml::Prompts::askQuestion(
		{.title = "Sure?", .text = "Really?", .onYes = [&] { yes++; }, .onNo = [&] { no++; }});
	TestDialogs::tapHeader("back");
	EXPECT_EQ(no, 1);
	EXPECT_EQ(yes, 0);
	EXPECT_NE(TestDialogs::shownNamed("a"), nullptr);
	presenter().a.set(0);
	runTimers(); // The prompts gone are deleted after the event that answered them
}

TEST_F(DialogSurface, TheNumberPadTypesLikeACalculator)
{
	show("dialogs_screen");
	std::vector<float> numbers;
	const auto ask = [&](float min)
	{
		UI::Xml::Prompts::askNumber({.header = "Speed",
									 .min = min,
									 .max = 100,
									 .value = 50,
									 .onConfirm = [&](float v) { numbers.push_back(v); }});
		ASSERT_NE(TestDialogs::shownNamed("dialog_number"), nullptr);
	};
	const auto typed = [] { return TestDialogs::text("text"); };
	const auto okEnabled = [] { return !lv_obj_has_state(TestDialogs::find("ok"), LV_STATE_DISABLED); };

	// Backspace takes the last character, of the value it starts with too
	ask(0);
	EXPECT_EQ(typed(), "50");
	TestDialogs::tap("backspace");
	EXPECT_EQ(typed(), "5");
	TestDialogs::tap("cancel");

	// The first key replaces the value it starts with; then keys add to it
	ask(0);
	EXPECT_EQ(typed(), "50");
	TestDialogs::typeOnPad("7");
	EXPECT_EQ(typed(), "7");
	TestDialogs::typeOnPad("2.5.");
	EXPECT_EQ(typed(), "72.5") << "one dot at most";

	// Backspace takes the last key; the sign does nothing for a number that can't be negative
	TestDialogs::tap("backspace");
	EXPECT_EQ(typed(), "72.");
	EXPECT_TRUE(lv_obj_has_state(TestDialogs::find("sign"), LV_STATE_DISABLED));
	TestDialogs::tap("sign");
	EXPECT_EQ(typed(), "72.");

	// OK only for a number within the limits
	EXPECT_TRUE(okEnabled());
	TestDialogs::typeOnPad("9");
	TestDialogs::tap("clear");
	EXPECT_EQ(typed(), "");
	EXPECT_TRUE(okEnabled()) << "nothing typed is 0";
	TestDialogs::typeOnPad("101");
	EXPECT_FALSE(okEnabled());
	TestDialogs::tap("ok");
	EXPECT_NE(TestDialogs::shownNamed("dialog_number"), nullptr);

	// Cancel goes back, handing nothing back
	TestDialogs::tap("cancel");
	EXPECT_EQ(TestDialogs::shown(), nullptr);
	runTimers();
	EXPECT_TRUE(numbers.empty());

	// A number that may be negative: the sign key works
	ask(-50);
	TestDialogs::enterOnPad("25-");
	EXPECT_EQ(numbers, std::vector<float>{-25});
	runTimers();
}

TEST_F(DialogSurface, APromptGoesWithItsAsker)
{
	show("dialogs_screen");
	lv_obj_t* asker = lv_obj_create(m_view->getRootPtr());
	int answers = 0;
	UI::Xml::Prompts::askNumber(
		{.header = "Speed", .min = 0, .max = 100, .onConfirm = [&](float) { answers++; }, .asker = asker});
	ASSERT_NE(TestDialogs::shownNamed("dialog_number"), nullptr);
	lv_obj_delete(asker);
	EXPECT_EQ(TestDialogs::shown(), nullptr);
	runTimers();
	EXPECT_EQ(answers, 0);
}

TEST_F(DialogSurface, ATallDialogScrollsWithinTheRoomAndKeepsItsFooterInView)
{
	show("form_screen");
	lv_area_t room;
	lv_area_t card;
	lv_area_t footer;
	lv_obj_get_coords(chrome("backdrop"), &room);
	lv_obj_get_coords(chrome("card"), &card);
	ASSERT_NE(TestDialogs::find("done"), nullptr);
	lv_obj_get_coords(TestDialogs::find("done"), &footer);
	EXPECT_GE(card.y1, room.y1);
	EXPECT_LE(card.y2, room.y2) << "the card fits the room";
	EXPECT_LE(footer.y2, card.y2) << "its footer shows";
	EXPECT_TRUE(lv_obj_has_flag(chrome("body"), LV_OBJ_FLAG_SCROLLABLE));
	EXPECT_GT(lv_obj_get_scroll_bottom(chrome("body")), 0) << "the rest scrolls";
}

TEST_F(DialogSurface, TheCardKeepsAboveTheKeyboardAndShowsTheBoxTypedIn)
{
	show("form_screen");
	lv_obj_t* last = TestDialogs::find("box_23");
	ASSERT_NE(last, nullptr);
	lv_obj_send_event(last, LV_EVENT_FOCUSED, nullptr);
	runTimers();

	lv_obj_t* keyboard = lv_obj_find_by_name(m_view->getRootPtr(), "keyboard");
	ASSERT_FALSE(lv_obj_has_flag(keyboard, LV_OBJ_FLAG_HIDDEN));
	lv_area_t keys;
	lv_area_t card;
	lv_area_t body;
	lv_area_t box;
	lv_obj_get_coords(keyboard, &keys);
	lv_obj_get_coords(chrome("card"), &card);
	lv_obj_get_coords(chrome("body"), &body);
	lv_obj_get_coords(last, &box);
	EXPECT_LT(card.y2, keys.y1) << "the card keeps above the keyboard";
	EXPECT_LE(body.y2, card.y2) << "its body within it, scrolling";
	EXPECT_GE(box.y1, body.y1) << "the box is scrolled into view";
	EXPECT_LE(box.y2, body.y2);

	// The keyboard going gives the room back
	lv_obj_send_event(last, LV_EVENT_READY, nullptr);
	runTimers();
	lv_obj_get_coords(chrome("card"), &card);
	EXPECT_GT(card.y2, keys.y1);
}

TEST_F(DialogSurface, ScrollingTheCardKeepsTheKeyboardButTappingOutsidePutsItAway)
{
	// With an input group, as the screen has: a press outside the box only tells the box it was left
	lv_group_t* group = lv_group_create();
	lv_group_set_default(group);
	lv_indev_t* mouse = lv_test_indev_get_indev(LV_INDEV_TYPE_POINTER);
	lv_indev_set_group(mouse, group);
	show("form_screen");
	lv_obj_t* keyboard = lv_obj_find_by_name(m_view->getRootPtr(), "keyboard");

	const auto drag = [mouse](lv_point_t from, lv_point_t to)
	{
		lv_test_mouse_move_to(from.x, from.y);
		lv_test_mouse_press();
		lv_indev_read(mouse);
		for (int step = 1; step <= 10; step++)
		{
			lv_test_mouse_move_to(from.x + (to.x - from.x) * step / 10, from.y + (to.y - from.y) * step / 10);
			lv_indev_read(mouse);
		}
		lv_test_mouse_release();
		lv_indev_read(mouse);
		runTimers();
	};
	const auto middleOf = [](lv_obj_t* obj)
	{
		lv_area_t area;
		lv_obj_get_coords(obj, &area);
		return lv_point_t{(area.x1 + area.x2) / 2, (area.y1 + area.y2) / 2};
	};

	// Tapping the box brings up the keyboard
	const lv_point_t box = middleOf(TestDialogs::find("box_0"));
	drag(box, box);
	ASSERT_FALSE(lv_obj_has_flag(keyboard, LV_OBJ_FLAG_HIDDEN));

	// Dragging the card's contents up scrolls them, and the keyboard stays
	lv_area_t body;
	lv_obj_get_coords(chrome("body"), &body);
	const int32_t scrolled = lv_obj_get_scroll_y(chrome("body"));
	drag({body.x1 + 8, body.y2 - 8}, {body.x1 + 8, body.y1 + 8});
	EXPECT_GT(lv_obj_get_scroll_y(chrome("body")), scrolled);
	EXPECT_FALSE(lv_obj_has_flag(keyboard, LV_OBJ_FLAG_HIDDEN));

	// Tapping another box hands the keyboard on: it stays up, and the card stays where it is scrolled to
	const int32_t at = lv_obj_get_scroll_y(chrome("body"));
	lv_obj_t* other = nullptr;
	for (int i = 23; i >= 0 && other == nullptr; i--)
	{
		lv_obj_t* box = TestDialogs::find(fmt::format("box_{:d}", i).c_str());
		lv_area_t area;
		lv_obj_get_coords(box, &area);
		if (area.y1 >= body.y1 && area.y2 <= body.y2)
		{
			other = box; // The lowest box in view
		}
	}
	ASSERT_NE(other, nullptr);
	const lv_point_t next = middleOf(other);
	drag(next, next);
	EXPECT_FALSE(lv_obj_has_flag(keyboard, LV_OBJ_FLAG_HIDDEN));
	EXPECT_EQ(lv_keyboard_get_textarea(keyboard), other);
	EXPECT_EQ(lv_obj_get_scroll_y(chrome("body")), at);

	// A tap on the card's title, outside the box, puts it away
	const lv_point_t title = middleOf(chrome("title"));
	drag(title, title);
	EXPECT_TRUE(lv_obj_has_flag(keyboard, LV_OBJ_FLAG_HIDDEN));

	lv_indev_set_group(mouse, nullptr);
	lv_group_set_default(nullptr);
	m_view.reset();
	lv_group_delete(group);
}

TEST_F(DialogSurface, ALongPresetWrapsSoItsValueShows)
{
	// A material named at length, beside the pad: its row is no wider for it
	show("dialogs_screen");
	UI::Xml::Prompts::askNumber(
		{.header = "Nozzle",
		 .min = 0,
		 .max = 280,
		 .presets = {{.title = "Prusament PETG Carbon Fiber Blend", .value = 240}, {.title = "PLA", .value = 210}},
		 .onConfirm = [](float) {}});
	lv_refr_now(nullptr);
	lv_refr_now(nullptr);
	lv_obj_t* row = lv_obj_get_child(TestDialogs::find("presets"), 0);
	ASSERT_NE(row, nullptr);
	EXPECT_EQ(lv_obj_get_scroll_right(row), 0) << "nothing reaches beyond the row";

	// The value whole, at the row's end; the title in what is left, on as many lines as it needs
	lv_area_t rowArea;
	lv_area_t valueArea;
	lv_obj_get_content_coords(row, &rowArea);
	lv_obj_get_coords(lv_obj_find_by_name(row, "value"), &valueArea);
	EXPECT_EQ(valueArea.x2, rowArea.x2);
	lv_obj_t* title = lv_obj_find_by_name(row, "title");
	lv_obj_t* shortTitle = lv_obj_find_by_name(lv_obj_get_child(TestDialogs::find("presets"), 1), "title");
	EXPECT_GT(lv_obj_get_height(title), lv_obj_get_height(shortTitle)) << "wrapped";
	UI::closeDialogs();
	runTimers();
}

TEST_F(DialogSurface, TheNumberPadShowsTheEndOfANumberLongerThanItsRoom)
{
	// A pad that steps, its − and + beside the readout: as many digits as can be typed are longer than they leave
	show("dialogs_screen");
	UI::Xml::Prompts::askNumber({.header = "Nozzle", .min = 0, .max = 280, .step = 5, .onConfirm = [](float) {}});
	lv_refr_now(nullptr);
	lv_obj_t* readout = TestDialogs::find("readout");
	lv_obj_t* typed = TestDialogs::find("typed");
	const auto right = [](lv_obj_t* obj)
	{
		lv_area_t area;
		lv_obj_get_coords(obj, &area);
		return area.x2;
	};
	const auto contentRight = [](lv_obj_t* obj)
	{
		lv_area_t area;
		lv_obj_get_content_coords(obj, &area);
		return area.x2;
	};

	// As many digits as can be typed: the limits stay in the readout, and the last typed shows, the first cut off
	TestDialogs::typeOnPad("12345678901234567890");
	lv_refr_now(nullptr);
	lv_refr_now(nullptr);
	EXPECT_EQ(lv_obj_get_scroll_right(readout), 0) << "nothing pushed beyond the readout";
	EXPECT_LE(right(TestDialogs::find("range")), contentRight(readout));
	EXPECT_LE(right(TestDialogs::find("text")), contentRight(typed)) << "its end shows";
	lv_area_t textArea;
	lv_area_t typedArea;
	lv_obj_get_coords(TestDialogs::find("text"), &textArea);
	lv_obj_get_content_coords(typed, &typedArea);
	EXPECT_LT(textArea.x1, typedArea.x1) << "its start is cut off";

	// Cleared, a number shows whole again, at the readout's start
	lv_obj_send_event(TestDialogs::find("clear"), LV_EVENT_CLICKED, nullptr);
	TestDialogs::typeOnPad("25");
	lv_refr_now(nullptr);
	lv_refr_now(nullptr);
	lv_obj_get_coords(TestDialogs::find("text"), &textArea);
	lv_obj_get_content_coords(typed, &typedArea);
	EXPECT_EQ(textArea.x1, typedArea.x1) << "whole";
	lv_area_t rangeArea;
	lv_obj_get_coords(TestDialogs::find("range"), &rangeArea);
	EXPECT_LT(right(typed), rangeArea.x1 - lv_obj_get_width(typed)) << "whole, at the start, not grown to the limits";
	UI::closeDialogs();
	runTimers();
}

TEST_F(DialogSurface, ACardsWidthInPixelsIsDrawnAtTheUiSize)
{
	// The number prompt's card is 460 wide at the Standard size: 125% of that at the Large size, as the pad in it is
	const auto cardWidth = [this](const char* size)
	{
		m_view.reset();
		UI::UiSize::set(size);
		runTimers();
		show("dialogs_screen");
		UI::Xml::Prompts::askNumber({.header = "Speed", .min = 0, .max = 100, .onConfirm = [](float) {}});
		lv_obj_update_layout(lv_screen_active());
		const int32_t width = lv_obj_get_width(chrome("card"));
		UI::closeDialogs();
		runTimers();
		return width;
	};
	EXPECT_EQ(cardWidth("standard"), 460);
	EXPECT_EQ(cardWidth("large"), 575);
	UI::UiSize::set("standard"); // For the tests after this one in the same process
	runTimers();
}
