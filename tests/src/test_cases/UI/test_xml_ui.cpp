/*
 * test_xml_ui.cpp
 *
 * The runtime-loaded XML UI (src/UI/Xml): bundles, per-item list subjects, presenters and actions, overrides and
 * their fallbacks, reload, theme styles and translations. The Fan screen is the vertical slice; its screenshots are
 * covered by test_home_view.cpp (control_view/fan.png), these tests check behaviour and structure.
 */

#include "Comm/Responses.h"
#include "ObjectModel/Utils.h"
#include "UI/Core/Model.h"
#include "UI/Core/Navigation.h"
#include "UI/Styles/Styles.h"
#include "UI/Styles/Theme.h"
#include "UI/Widgets/Buttons/Button.h"
#include "UI/Widgets/Display/DsGraph.h"
#include "UI/Widgets/Inputs/Slider.h"
#include "UI/Widgets/Layout/DsTabs.h"
#include "UI/Xml/Binding/Globals.h"
#include "UI/Xml/Binding/History.h"
#include "UI/Xml/Data/PrinterModel.h"
#include "UI/Xml/Layout/LayoutStore.h"
#include "UI/Xml/Layout/WidgetCatalogue.h"
#include "UI/Xml/Om/OmList.h"
#include "UI/Xml/Runtime/Services.h"
#include "UI/Xml/Runtime/XmlUi.h"
#include "UI/Xml/View/Actions.h"
#include "UI/Xml/View/XmlView.h"
#include "i18n/i18n.h"
#include "src/widgets/chart/lv_chart_private.h"
#include "test_utils/Dialogs.h"
#include "test_utils/Permissions.h"
#include "test_utils/UiTestSuite.h"
#include "utils/StorageHelper.h"
#include <algorithm>
#include <filesystem>
#include <fmt/ranges.h>
#include <fstream>
#include <gtest/gtest.h>
#include <unistd.h>

namespace fs = std::filesystem;

namespace
{
	// Fan 0 is thermostatic; fans 1 and 2 can be set by hand.
	// One line each: the decoder treats a newline as the end of a message.
	constexpr std::string_view THREE_FANS =
		R"({"key":"fans","flags":"v","result":[{"actualValue":0.3,"requestedValue":0.3,"rpm":1200,"thermostatic":{"lowTemperature":45,"sensors":[1]}},{"actualValue":0.5,"requestedValue":0.5,"rpm":-1,"thermostatic":{"sensors":[]}},{"actualValue":0,"requestedValue":0,"rpm":-1,"thermostatic":{"sensors":[]}}]})";

	constexpr std::string_view ONE_FAN =
		R"({"key":"fans","flags":"v","result":[{"actualValue":0.3,"requestedValue":0.3,"rpm":1200,"thermostatic":{"lowTemperature":45,"sensors":[1]}}]})";

	constexpr std::string_view FAN_1_AT_80 =
		R"({"key":"fans","flags":"v","result":[{"actualValue":0.3,"requestedValue":0.3,"rpm":1200,"thermostatic":{"lowTemperature":45,"sensors":[1]}},{"actualValue":0.8,"requestedValue":0.8,"rpm":-1,"thermostatic":{"sensors":[]}},{"actualValue":0,"requestedValue":0,"rpm":-1,"thermostatic":{"sensors":[]}}]})";

	void writeFile(const fs::path& path, std::string_view text)
	{
		fs::create_directories(path.parent_path());
		std::ofstream(path) << text;
	}

	std::string manifest(std::string_view api = "1.0")
	{
		return fmt::format(R"({{"id": "test", "ui_api": "{:s}", "components": ["components/*.xml"]}})", api);
	}

	/* A screen of tools, each with its own list of heaters: nested lists */
	constexpr std::string_view TOOLS_SCREEN = R"(
		<component presenter="test_tools">
			<view extends="lv_obj" width="100%" height="100%" flex_flow="column">
				<ds_list name="tools" list="om.tools" item="dashboard_tool" width="100%" height="content" flex_flow="column"/>
			</view>
		</component>)";

	constexpr std::string_view TOOL_CARD = R"(
		<component>
			<view extends="lv_obj" width="100%" height="content" flex_flow="column">
				<lv_label name="tool_name" bind_text="row.name|default:tr.temperature.default_tool_name"/>
				<ds_list name="heaters" list="row.heaters" item="tool_heater_row" width="100%" height="content"/>
			</view>
		</component>)";

	/* `row.value` and `row.index` are the heater's, `parent.index` the tool row's, `presenter.title` the presenter's */
	constexpr std::string_view TOOL_HEATER_ROW = R"(
		<component>
			<view extends="lv_obj" width="100%" height="content" flex_flow="row">
				<lv_label name="heater_name"
						  bind_text="om.sensors.analog[{om.heat.heaters[{row.value}].sensor}].name|default:tr.temperature.heater:{row.value}"/>
				<lv_label name="title" bind_text="presenter.title"/>
				<ds_button name="edit" text="Edit">
					<action trigger="clicked" name="presenter.test.heater"/>
				</ds_button>
				<ds_button name="send" text="Send">
					<action trigger="clicked" name="actions.gcode.send" arg="T{parent.index} H{row.index} {presenter.title}"/>
				</ds_button>
			</view>
		</component>)";

	/** One tool with one heater, replacing the test bench's four tools */
	constexpr std::string_view ONE_TOOL =
		R"({"key":"tools","flags":"v","result":[{"active":[200],"heaters":[2],"name":"Solo","number":0,"standby":[150],"state":"active"}]})";

	/** Declares `title` and records which rows `test.heater` came from */
	class RecordingPresenter : public UI::Xml::XmlPresenter
	{
	  public:
		struct Call
		{
			std::string item; // Where the innermost object model row's item is, or empty if none was found
			bool innermost;	  // Whether row() (any type) found that row
			bool operator==(const Call&) const = default;
		};

		RecordingPresenter()
			: XmlPresenter("test_tools")
		{
			action("test.heater",
				   "Record the heater and tool the action came from",
				   [this](const UI::Xml::ActionArgs& args)
				   {
					   auto* row = args.row<UI::Xml::OmRow>();
					   calls.push_back({row ? row->item().str() : std::string(), row != nullptr && args.row() == row});
				   });
		}

		void fields(UI::Xml::FieldVisitor& f) override { f.field("title", m_title, "A presenter subject"); }

		std::vector<Call> calls;

	  private:
		UI::Xml::StringSubject<16> m_title{"hot"};
	};

	/* A graph of the presenter's `samples` history: 2 seconds at 10 samples a second is 20 points */
	constexpr std::string_view HISTORY_SCREEN = R"(
		<component presenter="test_history">
			<view extends="lv_obj" width="100%" height="100%">
				<ds_graph name="graph" history="presenter.samples" seconds="2" y_min="0" y_max="100" bind_y_max="presenter.limit"
						  legend_format="{}°C" width="100%" height="100%"/>
			</view>
		</component>)";

	/** Owns a history, recorded into by the tests, and a limit for the Y axis */
	class HistoryPresenter : public UI::Xml::XmlPresenter
	{
	  public:
		HistoryPresenter()
			: XmlPresenter("test_history")
		{
		}

		void fields(UI::Xml::FieldVisitor& f) override
		{
			f.list("samples", history, "Test history");
			f.field("limit", limit, "Test limit");
		}

		/** Make the history `names.size()` series long, named `names` */
		void setSeries(const std::vector<std::string>& names)
		{
			history.sync(names.size(), [&](UI::Xml::SeriesRow& row, size_t i) { row.name.set(names[i]); });
		}

		UI::Xml::History history{10, 50};
		UI::Xml::IntSubject limit;
	};

	/** A row holding one number */
	class NumberRow : public UI::Xml::Row
	{
	  public:
		void fields(UI::Xml::FieldVisitor& f) override { f.field("value", value, "The number"); }

		UI::Xml::IntSubject value;
	};

	/** Owns a dialog subject and a long list, and records the actions it handles */
	class DialogPresenter : public UI::Xml::XmlPresenter
	{
	  public:
		DialogPresenter()
			: XmlPresenter("test_dialog")
		{
			action("test.ok", "Record ok", [this](const UI::Xml::ActionArgs&) { calls.emplace_back("ok"); });
			action("test.dismissed",
				   "Record dismissed, with what the subject says by then",
				   [this](const UI::Xml::ActionArgs&)
				   { calls.emplace_back("dismissed '" + std::string(dialog.get()) + "'"); });
		}

		void fields(UI::Xml::FieldVisitor& f) override
		{
			f.field("dialog", dialog, "Which dialog is open");
			f.field("busy", busy, "Disables a tab");
			f.field("job", job, "Selects a tab when set");
			f.list("numbers", numbers, "A long list");
		}

		/** Make `numbers` `count` long, each row holding its index */
		void setCount(size_t count)
		{
			numbers.sync(count, [](NumberRow& row, size_t i) { row.value.set(static_cast<int32_t>(i)); });
		}

		/** Make `numbers` hold `values`, one row each */
		void setValues(const std::vector<int32_t>& values)
		{
			numbers.sync(values.size(), [&](NumberRow& row, size_t i) { row.value.set(values[i]); });
		}

		std::vector<std::string> calls;
		UI::Xml::StringSubject<16> dialog;
		UI::Xml::IntSubject busy;
		UI::Xml::StringSubject<16> job;
		UI::Xml::List<NumberRow> numbers;
	};

	/* A dialog, tabs and two windowed lists (a column of rows, and a grid of 100x50 tiles, 3 to a line) */
	constexpr std::string_view DIALOG_SCREEN = R"(
		<component presenter="test_dialog">
			<view extends="lv_obj" width="100%" height="100%" style_pad_all="0">
				<ds_dialog name="dialog" bind_open="presenter.dialog" open_value="ask" title="Ask" width="50%">
					<action trigger="dismissed" name="presenter.test.dismissed"/>
					<ds_button name="ok" text="OK">
						<action trigger="clicked" name="presenter.test.ok"/>
					</ds_button>
					<ds_dialog_footer name="footer">
						<ds_button name="cancel" text="Cancel">
							<action trigger="clicked" name="actions.dialog.close"/>
						</ds_button>
					</ds_dialog_footer>
				</ds_dialog>
				<ds_tabs name="tabs" width="300" height="100">
					<ds_tabs-tab name="first" title="First"/>
					<ds_tabs-tab name="second" title="Second" bind_disabled="presenter.busy"/>
					<ds_tabs-tab name="third" title="Third" select_on="presenter.job"/>
				</ds_tabs>
				<ds_list name="rows" list="presenter.numbers" item="number_item" windowed="true" item_height="50"
						 width="300" height="200" y="100" style_pad_all="0" style_pad_row="0"/>
				<ds_list name="tiles" list="presenter.numbers" item="number_item" windowed="true" item_width="100"
						 item_height="50" flow="row_wrap" width="300" height="100" y="300" style_pad_all="0"
						 style_pad_row="0" style_pad_column="0"/>
			</view>
		</component>)";

	constexpr std::string_view NUMBER_ITEM = R"(
		<component>
			<view extends="lv_obj">
				<lv_label name="value" bind_text="row.value"/>
			</view>
		</component>)";

	/* Keyed lists of the dialog presenter's numbers: the 3s, a key that isn't a field, and a windowed keyed list */
	constexpr std::string_view KEYED_SCREEN = R"(
		<component presenter="test_dialog">
			<view extends="lv_obj" width="100%" height="100%" flex_flow="column">
				<ds_list name="threes" list="presenter.numbers" key="row.value" value="3" item="number_item" height="content"
						 flex_flow="column"/>
				<ds_list name="no_field" list="presenter.numbers" key="row.nothing" value="3" item="number_item" height="content"/>
				<ds_list name="windowed" list="presenter.numbers" key="row.value" value="3" item="number_item" windowed="true"
						 item_height="50" height="100"/>
			</view>
		</component>)";

	/* The dialog presenter's numbers sharing each line: at least 90 wide, 10 apart, in a list 300 wide */
	constexpr std::string_view SHARED_SCREEN = R"(
		<component presenter="test_dialog">
			<view extends="lv_obj" width="100%" height="100%">
				<ds_list name="shared" list="presenter.numbers" item="sized_item" flow="row_wrap" item_min_width="90"
						 width="300" height="content" style_pad_all="0" style_pad_column="10" style_pad_row="10"/>
			</view>
		</component>)";

	/* An item 20 high, or 50 for a row whose value is below 2 */
	constexpr std::string_view SIZED_ITEM = R"(
		<component>
			<view extends="lv_obj" height="content" style_pad_all="0" style_border_width="0" scrollable="false">
				<lv_obj name="short" width="10" height="20"/>
				<lv_obj name="tall" width="10" height="50">
					<bind_flag_if cond="row.value ge 2" flag="hidden"/>
				</lv_obj>
			</view>
		</component>)";

	/* One fan, picked by a prop, with the built-in fan card; and one picked by following a subject, the tool in use */
	constexpr std::string_view ONE_FAN_SCREEN = R"(
		<component>
			<view extends="lv_obj" width="100%" height="100%">
				<fan_pick name="pick" fan="2"/>
				<fan_pick name="followed" follow="om.state.currentTool|int"/>
			</view>
		</component>)";

	/* A fan picked by its number, `fan`, or by following a subject, `follow` */
	constexpr std::string_view FAN_PICK = R"(
		<component>
			<api>
				<prop name="fan" type="string" default=""/>
				<prop name="follow" type="string" default=""/>
			</api>
			<view extends="lv_obj" width="100%" height="content">
				<ds_list name="list" list="om.fans" key="row.index" value="$fan" bind_value="$follow" item="fan_row"
						 width="100%" height="content"/>
			</view>
		</component>)";

	/* Hosts a view that is given the test_history presenter by name */
	constexpr std::string_view HOST_SCREEN = R"(
		<component>
			<view extends="lv_obj" width="100%" height="100%">
				<ds_view name="hosted" view="hosted_limit" presenter="test_history" shown="true"/>
			</view>
		</component>)";

	constexpr std::string_view HOSTED_LIMIT = R"(
		<component>
			<view extends="lv_obj">
				<lv_label name="limit" bind_text="presenter.limit"/>
			</view>
		</component>)";
} // namespace

class TestXmlUi : public UiTestSuite
{
  protected:
	TestXmlUi()
	{
		UI::Xml::Presenters::add<RecordingPresenter>("test_tools");
		UI::Xml::Presenters::add<HistoryPresenter>("test_history");
		UI::Xml::Presenters::add<DialogPresenter>("test_dialog");
		m_userDir = fs::temp_directory_path() / fmt::format("duetscreen-xml-ui-{:d}", getpid());
		fs::remove_all(m_userDir);
		UI::Xml::Services::setGcodeSender([this](std::string_view gcode) { m_sent.emplace_back(gcode); });
	}

	~TestXmlUi() override
	{
		m_views.clear();
		fs::remove_all(m_userDir);
	}

	/** Restart the XML UI with a user bundle folder */
	void restartWithUserBundles()
	{
		m_views.clear();
		UI::Xml::deinit();
		UI::Xml::init(UI::Xml::Paths{.builtin = "assets/ui", .user = m_userDir});
		UI::Xml::Services::setGcodeSender([this](std::string_view gcode) { m_sent.emplace_back(gcode); });
	}

	fs::path bundleFile(std::string_view relative) const { return m_userDir / "test" / relative; }

	UI::Xml::XmlView& makeView(const std::string& component = "fans")
	{
		m_views.push_back(
			std::make_unique<UI::Xml::XmlView>(fmt::format("view{:d}", m_views.size()), screen, component));
		return *m_views.back();
	}

	static lv_obj_t* find(UI::LvObj& root, const char* name) { return lv_obj_find_by_name(root.getRootPtr(), name); }
	static lv_obj_t* find(lv_obj_t* root, const char* name) { return lv_obj_find_by_name(root, name); }

	/** The list of the fans you set (the fans tab lists every fan in each group, showing those it is for) */
	static lv_obj_t* fanList(UI::LvObj& view) { return find(view, "list"); }
	static lv_obj_t* fanCard(UI::LvObj& view, int32_t index) { return lv_obj_get_child(fanList(view), index); }

	/** Fan `index`'s row in the group of the fans the firmware runs */
	static lv_obj_t* automaticFanCard(UI::LvObj& view, int32_t index)
	{
		return lv_obj_get_child(lv_obj_find_by_name(find(view, "automatic"), "list"), index);
	}

	/** Install the tools screen as a user bundle and fill the model from the test bench */
	UI::Xml::XmlView& makeToolsView()
	{
		writeFile(bundleFile("manifest.json"), manifest());
		writeFile(bundleFile("components/tools_screen.xml"), TOOLS_SCREEN);
		writeFile(bundleFile("components/dashboard_tool.xml"), TOOL_CARD);
		writeFile(bundleFile("components/tool_heater_row.xml"), TOOL_HEATER_ROW);
		restartWithUserBundles();
		EXPECT_TRUE(UI::Xml::getIssues().empty());

		load_model_data_from_file("tests/object_model/test_bench/model_sensors_v.json");
		load_model_data_from_file("tests/object_model/test_bench/model_heat_v.json");
		load_model_data_from_file("tests/object_model/test_bench/model_tools_v.json");
		auto& view = makeView("tools_screen");
		deliverModelEvents();
		return view;
	}

	static lv_obj_t* toolCard(UI::LvObj& view, int32_t index) { return lv_obj_get_child(find(view, "tools"), index); }

	static lv_obj_t* heaterRow(UI::LvObj& view, int32_t tool, int32_t heater)
	{
		return lv_obj_get_child(find(toolCard(view, tool), "heaters"), heater);
	}

	static std::string_view text(lv_obj_t* parent, const char* name) { return lv_label_get_text(find(parent, name)); }

	static UI::Slider& slider(lv_obj_t* card)
	{
		return static_cast<UI::Slider&>(*UI::LvObj::fromPtr(find(card, "slider")));
	}

	/** Install the history screen as a user bundle */
	void installHistoryScreen()
	{
		writeFile(bundleFile("manifest.json"), manifest());
		writeFile(bundleFile("components/history_screen.xml"), HISTORY_SCREEN);
		restartWithUserBundles();
		EXPECT_TRUE(UI::Xml::getIssues().empty());
	}

	static UI::Xml::DsGraph& graph(UI::LvObj& view)
	{
		return static_cast<UI::Xml::DsGraph&>(*UI::LvObj::fromPtr(find(view, "graph")));
	}

	/** The newest `count` values a graph shows for a series, oldest first */
	static std::vector<int32_t> shown(UI::Graph& graph, size_t series, uint32_t count)
	{
		lv_obj_t* chart = find(graph, "chart");
		lv_chart_series_t* ser = graph.getSeries(series)->series;
		const uint32_t points = lv_chart_get_point_count(chart);
		const uint32_t start = lv_chart_get_x_start_point(chart, ser); // The oldest point
		const int32_t* y = lv_chart_get_series_y_array(chart, ser);
		std::vector<int32_t> values;
		for (uint32_t i = points - count; i < points; i++)
		{
			values.push_back(y[(start + i) % points]);
		}
		return values;
	}

	/** Install the dialog and host screens as a user bundle */
	void installDialogScreens()
	{
		writeFile(bundleFile("manifest.json"), manifest());
		writeFile(bundleFile("components/dialog_screen.xml"), DIALOG_SCREEN);
		writeFile(bundleFile("components/number_item.xml"), NUMBER_ITEM);
		writeFile(bundleFile("components/host_screen.xml"), HOST_SCREEN);
		writeFile(bundleFile("components/hosted_limit.xml"), HOSTED_LIMIT);
		restartWithUserBundles();
		EXPECT_TRUE(UI::Xml::getIssues().empty());
	}

	/** Install the keyed list screens as a user bundle */
	void installKeyedScreens()
	{
		writeFile(bundleFile("manifest.json"), manifest());
		writeFile(bundleFile("components/keyed_screen.xml"), KEYED_SCREEN);
		writeFile(bundleFile("components/number_item.xml"), NUMBER_ITEM);
		writeFile(bundleFile("components/one_fan_screen.xml"), ONE_FAN_SCREEN);
		writeFile(bundleFile("components/fan_pick.xml"), FAN_PICK);
		writeFile(bundleFile("components/shared_screen.xml"), SHARED_SCREEN);
		writeFile(bundleFile("components/sized_item.xml"), SIZED_ITEM);
		restartWithUserBundles();
	}

	/**
	 * The names of a list's shown items, which are their rows' indices, in the order shown (a keyed list keeps the
	 * items of rows that don't match, hidden)
	 */
	static std::vector<std::string> itemNames(lv_obj_t* list)
	{
		std::vector<std::string> names;
		for (uint32_t i = 0; i < lv_obj_get_child_count(list); i++)
		{
			lv_obj_t* item = lv_obj_get_child(list, static_cast<int32_t>(i));
			if (!lv_obj_has_flag(item, LV_OBJ_FLAG_HIDDEN))
			{
				names.emplace_back(lv_obj_get_name(item));
			}
		}
		return names;
	}

	/** The values shown by a windowed list's items, in row order */
	static std::vector<int32_t> builtRows(lv_obj_t* list)
	{
		std::vector<int32_t> rows;
		for (uint32_t i = 0; i < lv_obj_get_child_count(list); i++)
		{
			lv_obj_t* label = find(lv_obj_get_child(list, static_cast<int32_t>(i)), "value");
			if (label != nullptr)
			{
				rows.push_back(std::stoi(lv_label_get_text(label)));
			}
		}
		std::sort(rows.begin(), rows.end());
		return rows;
	}

	fs::path m_userDir;
	std::vector<std::string> m_sent;
	std::vector<std::unique_ptr<UI::Xml::XmlView>> m_views;
};

TEST_F(TestXmlUi, BuiltinBundleLoadsCleanly)
{
	EXPECT_TRUE(UI::Xml::getIssues().empty());

	const auto* screen = UI::Xml::findComponent("heightmap");
	ASSERT_NE(screen, nullptr);
	EXPECT_EQ(screen->presenter, "heightmap");
	EXPECT_EQ(screen->bundle, "duetscreen");

	const auto* card = UI::Xml::findComponent("fan_row");
	ASSERT_NE(card, nullptr);
	EXPECT_TRUE(card->presenter.empty());
}

TEST_F(TestXmlUi, ViewHasItsPresenterAndTranslatedText)
{
	auto& heightmap = makeView("heightmap");
	ASSERT_NE(heightmap.getPresenter(), nullptr);
	EXPECT_EQ(heightmap.getPresenter()->getName(), "heightmap");

	auto& view = makeView();
	lv_obj_t* title = find(view, "title");
	ASSERT_NE(title, nullptr);
	// A group's title is in capitals (setting_group_title)
	std::string expected = _("fan.controllable");
	std::transform(expected.begin(), expected.end(), expected.begin(), [](unsigned char c) { return std::toupper(c); });
	EXPECT_EQ(lv_label_get_text(title), expected);
}

TEST_F(TestXmlUi, EachCardBindsToItsOwnFan)
{
	auto& view = makeView();
	load_model_data(THREE_FANS);
	deliverModelEvents();

	ASSERT_EQ(lv_obj_get_child_count(fanList(view)), 3u);

	// Attributes the engine doesn't know are only logged, and LVGL logging is off in this build, so check that the
	// layout attributes in the bundle actually reached the widgets
	EXPECT_EQ(lv_obj_get_style_flex_flow(fanCard(view, 1), LV_PART_MAIN), LV_FLEX_FLOW_ROW_WRAP);
	EXPECT_EQ(lv_obj_get_style_flex_cross_place(fanCard(view, 1), LV_PART_MAIN), LV_FLEX_ALIGN_CENTER);

	// A thermostatic fan is in the automatic group, showing its speed, set by the firmware, instead of a slider:
	// bindings in fan_row.xml, not C++
	const auto hidden = [&](int32_t fan, const char* name)
	{ return lv_obj_has_flag(lv_obj_find_by_name(fanCard(view, fan), name), LV_OBJ_FLAG_HIDDEN); };
	EXPECT_TRUE(lv_obj_has_flag(fanCard(view, 0), LV_OBJ_FLAG_HIDDEN)) << "not one you set";
	lv_obj_t* automatic = automaticFanCard(view, 0);
	EXPECT_FALSE(lv_obj_has_flag(automatic, LV_OBJ_FLAG_HIDDEN));
	EXPECT_TRUE(lv_obj_has_flag(lv_obj_find_by_name(automatic, "controls"), LV_OBJ_FLAG_HIDDEN));
	EXPECT_FALSE(lv_obj_has_flag(lv_obj_find_by_name(automatic, "reading"), LV_OBJ_FLAG_HIDDEN));
	EXPECT_TRUE(lv_obj_has_flag(automaticFanCard(view, 1), LV_OBJ_FLAG_HIDDEN)) << "one you set";
	EXPECT_EQUAL_SCREENSHOT("xml_ui/fans_in_groups.png");
	EXPECT_FALSE(hidden(1, "controls"));
	EXPECT_TRUE(hidden(1, "reading"));

	const auto title = [&](int32_t fan)
	{ return std::string(lv_label_get_text(lv_obj_find_by_name(fanCard(view, fan), "title"))); };
	EXPECT_EQ(title(1), _("fan.header", 1));
	EXPECT_EQ(title(2), _("fan.header", 2));
	EXPECT_FLOAT_EQ(slider(fanCard(view, 1)).getValue(), 50.0f);
	EXPECT_FLOAT_EQ(slider(fanCard(view, 2)).getValue(), 0.0f);

	// Updating the model updates only that card
	load_model_data(FAN_1_AT_80);
	deliverModelEvents();
	EXPECT_FLOAT_EQ(slider(fanCard(view, 1)).getValue(), 80.0f);
	EXPECT_FLOAT_EQ(slider(fanCard(view, 2)).getValue(), 0.0f);
}

TEST_F(TestXmlUi, ConsoleLogWidgetScrollsWhenDragged)
{
	auto& view = makeView("console_log");
	for (int i = 0; i < 40; i++)
	{
		Model::get().post<EventType::Response>(ResponseType::INFO, fmt::format("response {:d}", i));
	}
	deliverModelEvents();
	lv_obj_t* output = find(view, "output");
	ASSERT_NE(output, nullptr);
	lv_obj_update_layout(lv_screen_active());
	const int32_t before = lv_obj_get_scroll_y(output);
	ASSERT_GT(before, 0) << "it follows the newest line";

	// Dragged down, it shows earlier lines
	lv_indev_t* mouse = lv_test_indev_get_indev(LV_INDEV_TYPE_POINTER);
	lv_area_t area;
	lv_obj_get_coords(output, &area);
	const lv_point_t from{(area.x1 + area.x2) / 2, (area.y1 + area.y2) / 2};
	lv_test_mouse_move_to(from.x, from.y);
	lv_test_mouse_press();
	lv_indev_read(mouse);
	for (int step = 1; step <= 10; step++)
	{
		lv_test_mouse_move_to(from.x, from.y + 15 * step);
		lv_indev_read(mouse);
	}
	lv_test_mouse_release();
	lv_indev_read(mouse);
	lv_timer_handler();
	EXPECT_LT(lv_obj_get_scroll_y(output), before);
}

TEST_F(TestXmlUi, TwoViewsShareOneModel)
{
	auto& a = makeView();
	auto& b = makeView();
	load_model_data(THREE_FANS);
	deliverModelEvents();

	ASSERT_EQ(lv_obj_get_child_count(fanList(a)), 3u);
	ASSERT_EQ(lv_obj_get_child_count(fanList(b)), 3u);
	EXPECT_EQ(std::string(lv_label_get_text(lv_obj_find_by_name(fanCard(a, 2), "title"))), _("fan.header", 2));
	EXPECT_EQ(std::string(lv_label_get_text(lv_obj_find_by_name(fanCard(b, 2), "title"))), _("fan.header", 2));
}

TEST_F(TestXmlUi, ListGrowsAndShrinksAtTheEnd)
{
	auto& view = makeView();
	load_model_data(ONE_FAN);
	deliverModelEvents();
	ASSERT_EQ(lv_obj_get_child_count(fanList(view)), 1u);
	lv_obj_t* first = fanCard(view, 0);

	load_model_data(THREE_FANS);
	deliverModelEvents();
	ASSERT_EQ(lv_obj_get_child_count(fanList(view)), 3u);
	EXPECT_EQ(fanCard(view, 0), first) << "existing cards are kept when the list grows";

	load_model_data(ONE_FAN);
	deliverModelEvents();
	ASSERT_EQ(lv_obj_get_child_count(fanList(view)), 1u);
	EXPECT_EQ(fanCard(view, 0), first);

	// Disconnecting empties the list: the connection forgets the object model
	OM::RemoveAll();
	Model::get().post<EventType::Disconnected>();
	deliverModelEvents();
	EXPECT_EQ(lv_obj_get_child_count(fanList(view)), 0u);
}

TEST_F(TestXmlUi, FanButtonsActOnTheirRowsFan)
{
	auto& view = makeView();
	load_model_data(THREE_FANS);
	deliverModelEvents();

	lv_obj_send_event(find(fanCard(view, 1), "max"), LV_EVENT_CLICKED, nullptr);
	lv_obj_send_event(find(fanCard(view, 2), "max"), LV_EVENT_CLICKED, nullptr);
	lv_obj_send_event(find(fanCard(view, 1), "off"), LV_EVENT_CLICKED, nullptr);
	// Already off: nothing to send
	lv_obj_send_event(find(fanCard(view, 2), "off"), LV_EVENT_CLICKED, nullptr);

	EXPECT_EQ(m_sent, (std::vector<std::string>{"M106 P1 S255\n", "M106 P2 S255\n", "M106 P1 S0\n"}));
}

TEST_F(TestXmlUi, SliderEditsSendButBindingUpdatesDont)
{
	auto& view = makeView();
	load_model_data(THREE_FANS);
	deliverModelEvents();
	EXPECT_TRUE(m_sent.empty()) << "showing the model's values is not an edit";

	slider(fanCard(view, 2)).setValue(40.0f);
	EXPECT_EQ(m_sent, (std::vector<std::string>{"M106 P2 S102\n"}));

	m_sent.clear();
	load_model_data(FAN_1_AT_80);
	deliverModelEvents();
	EXPECT_FLOAT_EQ(slider(fanCard(view, 1)).getValue(), 80.0f);
	EXPECT_TRUE(m_sent.empty());
}

TEST_F(TestXmlUi, UserBundleOverridesAComponent)
{
	writeFile(bundleFile("manifest.json"), manifest());
	writeFile(bundleFile("components/fan_row.xml"), R"(
		<component>
			<view extends="lv_obj" width="100%" height="content">
				<lv_label name="custom" bind_text="row.name|default:tr.fine_tune.fan"/>
				<ds_button name="home" text="Home">
					<action trigger="clicked" name="actions.gcode.send" arg="G28 ; from {row.name|default:tr.fine_tune.fan} at {row.index}"/>
				</ds_button>
			</view>
		</component>)");
	restartWithUserBundles();

	EXPECT_TRUE(UI::Xml::getIssues().empty());
	EXPECT_EQ(UI::Xml::findComponent("fan_row")->bundle, "test");

	auto& view = makeView();
	load_model_data(THREE_FANS);
	deliverModelEvents();

	// The built-in screen now uses the user's card, and thermostatic fans are no longer hidden
	ASSERT_EQ(lv_obj_get_child_count(fanList(view)), 3u);
	lv_obj_t* label = find(fanCard(view, 0), "custom");
	ASSERT_NE(label, nullptr);
	EXPECT_STREQ(lv_label_get_text(label), _("fine_tune.fan", 0).c_str());
	EXPECT_EQ(find(fanCard(view, 0), "slider"), nullptr);

	// A global action with placeholders filled from the row
	lv_obj_send_event(find(fanCard(view, 2), "home"), LV_EVENT_CLICKED, nullptr);
	EXPECT_EQ(m_sent, (std::vector<std::string>{"G28 ; from Fan 2 at 2\n"}));
}

TEST_F(TestXmlUi, BrokenOverrideFallsBackToBuiltin)
{
	writeFile(bundleFile("manifest.json"), manifest());
	writeFile(bundleFile("components/fan_row.xml"), "<component>\n<view>\n<lv_label>\n</view>\n</component>\n");
	restartWithUserBundles();

	ASSERT_EQ(UI::Xml::getIssues().size(), 1u);
	EXPECT_EQ(UI::Xml::getIssues()[0].file.filename(), "fan_row.xml");
	EXPECT_NE(UI::Xml::getIssues()[0].message.find("line 4"), std::string::npos) << UI::Xml::getIssues()[0].message;
	EXPECT_EQ(UI::Xml::findComponent("fan_row")->bundle, "duetscreen");

	auto& view = makeView();
	load_model_data(THREE_FANS);
	deliverModelEvents();
	EXPECT_NE(find(fanCard(view, 1), "slider"), nullptr);
}

TEST_F(TestXmlUi, OverrideNamingAnUnknownPresenterIsRejected)
{
	writeFile(bundleFile("manifest.json"), manifest());
	writeFile(bundleFile("components/heightmap.xml"),
			  R"(<component presenter="nope"><view extends="lv_obj"/></component>)");
	restartWithUserBundles();

	ASSERT_EQ(UI::Xml::getIssues().size(), 1u);
	EXPECT_NE(UI::Xml::getIssues()[0].message.find("unknown presenter 'nope'"), std::string::npos);
	EXPECT_EQ(UI::Xml::findComponent("heightmap")->presenter, "heightmap");
}

TEST_F(TestXmlUi, BundleForAnotherUiApiIsNotLoaded)
{
	writeFile(bundleFile("manifest.json"), manifest("2.0"));
	writeFile(bundleFile("components/fan_row.xml"), R"(<component><view extends="lv_obj"/></component>)");
	restartWithUserBundles();

	ASSERT_EQ(UI::Xml::getIssues().size(), 1u);
	EXPECT_NE(UI::Xml::getIssues()[0].message.find("needs UI API 2.0"), std::string::npos);
	EXPECT_EQ(UI::Xml::findComponent("fan_row")->bundle, "duetscreen");
}

TEST_F(TestXmlUi, AManifestWithAFieldOfTheWrongTypeIsReportedNotLoaded)
{
	// A manifest edited by hand may have any field of any type
	const std::vector<std::pair<std::string_view, std::string_view>> manifests = {
		{R"({"id": 3, "ui_api": "1.0", "components": ["components/*.xml"]})", "\"id\" must be text"},
		{R"({"id": "test", "ui_api": 1, "components": ["components/*.xml"]})", "\"ui_api\" must be text"},
		{R"({"id": "test", "ui_api": "1.0", "components": "components/*.xml"})",
		 "\"components\" must be a list of file patterns"},
		{R"({"id": "test", "ui_api": "1.0", "layouts": [3]})", "\"layouts\" must be a list of file patterns"},
	};
	for (const auto& [text, issue] : manifests)
	{
		writeFile(bundleFile("manifest.json"), text);
		writeFile(bundleFile("components/fan_row.xml"), R"(<component><view extends="lv_obj"/></component>)");
		restartWithUserBundles();

		ASSERT_EQ(UI::Xml::getIssues().size(), 1u) << text;
		EXPECT_NE(UI::Xml::getIssues()[0].message.find(issue), std::string::npos)
			<< text << ": " << UI::Xml::getIssues()[0].message;
		EXPECT_EQ(UI::Xml::findComponent("fan_row")->bundle, "duetscreen") << text;
	}
}

TEST_F(TestXmlUi, DoubleStarFolderFindsComponentsInEveryFolderBelow)
{
	writeFile(bundleFile("manifest.json"), R"({"id": "test", "ui_api": "1.0", "components": ["components/**/*.xml"]})");
	writeFile(bundleFile("components/fan_row.xml"), R"(<component><view extends="lv_obj"/></component>)");
	writeFile(bundleFile("components/control/fans/fans.xml"), R"(<component><view extends="lv_obj"/></component>)");
	writeFile(bundleFile("components/control/fans/notes.txt"), "not a component");
	restartWithUserBundles();

	EXPECT_TRUE(UI::Xml::getIssues().empty());
	EXPECT_EQ(UI::Xml::findComponent("fan_row")->bundle, "test");
	EXPECT_EQ(UI::Xml::findComponent("fans")->bundle, "test");
	EXPECT_EQ(UI::Xml::findComponent("notes"), nullptr);
}

TEST_F(TestXmlUi, FilesAndFoldersThatCantBeLookedAtAreReportedAndTheRestLoaded)
{
	// Links to themselves can't be looked at (ELOOP), nor can a folder that can't be read (EACCES), as files on a
	// failing SD card can't (EIO)
	writeFile(bundleFile("manifest.json"), R"({"id": "test", "ui_api": "1.0", "components": ["components/**/*.xml"]})");
	writeFile(bundleFile("components/fan_row.xml"), R"(<component><view extends="lv_obj"/></component>)");
	writeFile(bundleFile("components/unread/fans.xml"), R"(<component><view extends="lv_obj"/></component>)");
	fs::create_symlink("loop.xml", bundleFile("components/loop.xml"));
	const PermissionsApply permissionsApply;
	fs::permissions(bundleFile("components/unread"), fs::perms::none);
	fs::create_symlink("loop", m_userDir / "loop");
	fs::create_directories(m_userDir / UI::Xml::Layouts::LOCAL_BUNDLE);
	fs::create_symlink("manifest.json", m_userDir / UI::Xml::Layouts::LOCAL_BUNDLE / "manifest.json");

	EXPECT_NO_THROW(restartWithUserBundles());
	fs::permissions(bundleFile("components/unread"), fs::perms::owner_all);

	std::vector<std::string> reported;
	for (const auto& issue : UI::Xml::getIssues())
	{
		reported.push_back(issue.file.lexically_relative(m_userDir).string());
		EXPECT_NE(issue.message.find("can't be looked at"), std::string::npos) << issue.message;
	}
	std::ranges::sort(reported);
	EXPECT_EQ(reported,
			  (std::vector<std::string>{
				  "local/manifest.json", "loop", "test/components/loop.xml", "test/components/unread"}));
	EXPECT_EQ(UI::Xml::findComponent("fan_row")->bundle, "test");
}

TEST_F(TestXmlUi, TwoComponentsOfOneNameInABundleAreReported)
{
	writeFile(bundleFile("manifest.json"), R"({"id": "test", "ui_api": "1.0", "components": ["components/**/*.xml"]})");
	writeFile(bundleFile("components/a/fan_row.xml"),
			  R"(<component><view extends="lv_obj"><lv_label name="first"/></view></component>)");
	writeFile(bundleFile("components/b/fan_row.xml"),
			  R"(<component><view extends="lv_obj"><lv_label name="second"/></view></component>)");
	restartWithUserBundles();

	// The first (in path order) is used; the second is reported, naming the first
	ASSERT_EQ(UI::Xml::getIssues().size(), 1u);
	EXPECT_EQ(UI::Xml::getIssues()[0].file, bundleFile("components/b/fan_row.xml"));
	EXPECT_NE(UI::Xml::getIssues()[0].message.find("same name as"), std::string::npos);
	EXPECT_NE(UI::Xml::getIssues()[0].message.find("components/a/fan_row.xml"), std::string::npos);
	EXPECT_EQ(UI::Xml::findComponent("fan_row")->source, bundleFile("components/a/fan_row.xml"));
}

TEST_F(TestXmlUi, ReloadRebuildsLiveViewsAndKeepsThePresenter)
{
	writeFile(bundleFile("manifest.json"), manifest());
	writeFile(bundleFile("components/fan_row.xml"),
			  R"(<component><view extends="lv_obj" height="content"><lv_label name="v1"/></view></component>)");
	restartWithUserBundles();

	auto& view = makeView();
	load_model_data(THREE_FANS);
	deliverModelEvents();
	ASSERT_NE(find(fanCard(view, 0), "v1"), nullptr);
	auto* presenter = view.getPresenter();
	const int32_t index = lv_obj_get_index(view.getRootPtr());

	writeFile(bundleFile("components/fan_row.xml"),
			  R"(<component><view extends="lv_obj" height="content"><lv_label name="v2"/></view></component>)");
	UI::Xml::reload();

	EXPECT_EQ(view.getPresenter(), presenter);
	EXPECT_EQ(lv_obj_get_index(view.getRootPtr()), index);
	ASSERT_EQ(lv_obj_get_child_count(fanList(view)), 3u) << "the rebuilt list starts populated from the model";
	EXPECT_EQ(find(fanCard(view, 0), "v1"), nullptr);
	EXPECT_NE(find(fanCard(view, 0), "v2"), nullptr);
}

TEST_F(TestXmlUi, ThemeStylesAreSharedNotCopied)
{
	auto& view = makeView();
	auto& card = const_cast<UI::Themes::Style&>(UI::Themes::getLvglStyles().card);

	lv_style_value_t original{};
	const bool hadColor = card.getProp(LV_STYLE_BG_COLOR, &original) == LV_STYLE_RES_FOUND;

	// What a theme switch does: rewrite the shared style in place and report it
	card.setProp(LV_STYLE_BG_COLOR, lv_style_value_t{.color = lv_color_hex(0x123456)});
	lv_obj_report_style_change(card);
	EXPECT_EQ(lv_color_to_u32(lv_obj_get_style_bg_color(view.getRootPtr(), LV_PART_MAIN)),
			  lv_color_to_u32(lv_color_hex(0x123456)));

	if (hadColor)
	{
		card.setProp(LV_STYLE_BG_COLOR, original);
	}
	else
	{
		lv_style_remove_prop(card, LV_STYLE_BG_COLOR);
	}
	lv_obj_report_style_change(card);
}

TEST_F(TestXmlUi, MissingComponentShowsAPlaceholder)
{
	auto& view = makeView("no_such_component");
	EXPECT_EQ(view.getPresenter(), nullptr);
	ASSERT_EQ(lv_obj_get_child_count(view.getRootPtr()), 1u);
	EXPECT_NE(std::string_view(lv_label_get_text(lv_obj_get_child(view.getRootPtr(), 0))).find("no_such_component"),
			  std::string_view::npos);
}

TEST_F(TestXmlUi, NestedListsShowEachRowsOwnChildren)
{
	auto& view = makeToolsView();

	// Test bench: T0 (heater 2), no T1, T2 (heaters 0 and 3), T3 (none), T4 (heater 2); a row per item, nulls too
	const std::vector<size_t> heaterCounts = {1, 0, 2, 0, 1};
	ASSERT_EQ(lv_obj_get_child_count(find(view, "tools")), heaterCounts.size());
	for (size_t tool = 0; tool < heaterCounts.size(); tool++)
	{
		lv_obj_t* card = toolCard(view, static_cast<int32_t>(tool));
		if (UI::Xml::PrinterModel::tool(tool).exists())
		{
			EXPECT_EQ(text(card, "tool_name"), UI::Xml::PrinterModel::toolName(tool));
		}
		ASSERT_EQ(lv_obj_get_child_count(find(card, "heaters")), heaterCounts[tool]) << "tool " << tool;

		for (size_t h = 0; h < heaterCounts[tool]; h++)
		{
			lv_obj_t* row = heaterRow(view, static_cast<int32_t>(tool), static_cast<int32_t>(h));
			const size_t heater = UI::Xml::PrinterModel::toolHeater(tool, h).value();
			const std::string expected = UI::Xml::PrinterModel::heaterName(heater);
			EXPECT_EQ(text(row, "heater_name"), expected) << "the heater's own name, not the tool's";
			EXPECT_EQ(text(row, "title"), "hot") << "names the rows don't have come from the presenter";
		}
	}
}

TEST_F(TestXmlUi, BedsAndChambersAreNamedAndTheirActionsKnowWhichTheyAre)
{
	// Bed 0 on heater 0, whose sensor is named; no bed 1; chamber 0 on heater 3, whose sensor isn't
	load_model_data(
		R"({"key":"heat","flags":"v","result":{"bedHeaters":[0,-1],"chamberHeaters":[3],"heaters":[{"active":60,"standby":0,"state":"off","current":20,"sensor":0},null,null,{"active":40,"standby":0,"state":"active","current":30,"sensor":3}]}})");
	load_model_data(
		R"({"key":"sensors","flags":"v","result":{"analog":[{"name":"Bed plate"},null,null,{"name":""}]}})");
	auto& view = makeView("dashboard_tools");
	deliverModelEvents();

	// The beds' and chambers' rows (tools_beds.xml), heater rows as the Control page's
	lv_obj_t* beds = find(view, "beds");
	ASSERT_NE(beds, nullptr);
	ASSERT_EQ(lv_obj_get_child_count(beds), 2u);
	EXPECT_EQ(text(lv_obj_get_child(beds, 0), "label"), "Bed plate") << "its sensor's name";
	EXPECT_TRUE(lv_obj_has_flag(lv_obj_get_child(beds, 1), LV_OBJ_FLAG_HIDDEN)) << "no heater, so no bed 1";
	lv_obj_t* chamber = lv_obj_get_child(find(view, "chambers"), 0);
	EXPECT_EQ(text(chamber, "label"), "Chamber 0") << "its sensor has no name: its number";
	EXPECT_EQ(text(find(chamber, "active"), "value"), "40°") << "the chamber's heater's own target";

	// The heater actions tell a bed from a chamber, and which, by where their row's item is
	lv_obj_send_event(find(lv_obj_get_child(beds, 0), "state"), LV_EVENT_CLICKED, nullptr);
	lv_obj_send_event(find(chamber, "state"), LV_EVENT_CLICKED, nullptr);
	EXPECT_EQ(m_sent, (std::vector<std::string>{"M140 P0 S60\n", "M141 P0 S-273.15\n"}));
}

TEST_F(TestXmlUi, ActionsFindEveryEnclosingRow)
{
	auto& view = makeToolsView();
	auto* presenter = dynamic_cast<RecordingPresenter*>(view.getPresenter());
	ASSERT_NE(presenter, nullptr);

	lv_obj_send_event(find(heaterRow(view, 2, 1), "edit"), LV_EVENT_CLICKED, nullptr);
	lv_obj_send_event(find(heaterRow(view, 4, 0), "edit"), LV_EVENT_CLICKED, nullptr);
	EXPECT_EQ(presenter->calls,
			  (std::vector<RecordingPresenter::Call>{{.item = "tools[2].heaters[1]", .innermost = true},
													 {.item = "tools[4].heaters[0]", .innermost = true}}));

	// Placeholders resolve like bindings: the heater's index, the tool's number, the presenter's title
	lv_obj_send_event(find(heaterRow(view, 2, 1), "send"), LV_EVENT_CLICKED, nullptr);
	EXPECT_EQ(m_sent, (std::vector<std::string>{"T2 H1 hot\n"}));
}

TEST_F(TestXmlUi, NestedListFollowsItsRowsLength)
{
	auto& view = makeToolsView();
	ASSERT_EQ(lv_obj_get_child_count(find(toolCard(view, 2), "heaters")), 2u);
	lv_obj_t* firstCard = toolCard(view, 0);

	load_model_data(ONE_TOOL);
	deliverModelEvents();

	ASSERT_EQ(lv_obj_get_child_count(find(view, "tools")), 1u);
	EXPECT_EQ(toolCard(view, 0), firstCard) << "the remaining card is kept";
	EXPECT_EQ(text(firstCard, "tool_name"), "Solo");
	ASSERT_EQ(lv_obj_get_child_count(find(firstCard, "heaters")), 1u);
}

namespace
{
	/** A style property's value, or -1 if the style doesn't set it */
	int32_t styleNum(const UI::Themes::Style& style, lv_style_prop_t prop)
	{
		lv_style_value_t v{};
		return style.getProp(prop, &v) == LV_STYLE_RES_FOUND ? v.num : -1;
	}

	/** A style colour property as 0xRRGGBB, or -1 if the style doesn't set it */
	int64_t styleColor(const UI::Themes::Style& style, lv_style_prop_t prop)
	{
		lv_style_value_t v{};
		return style.getProp(prop, &v) == LV_STYLE_RES_FOUND ? (lv_color_to_u32(v.color) & 0xFFFFFF) : -1;
	}

	uint32_t rgb(lv_color_t color)
	{
		return lv_color_to_u32(color) & 0xFFFFFF;
	}

	constexpr std::string_view THEME_MANIFEST =
		R"({"id": "test", "ui_api": "1.0", "components": ["components/*.xml"], "themes": ["themes/*.xml"]})";
} // namespace

TEST_F(TestXmlUi, UserThemeExtendsABuiltinTheme)
{
	writeFile(bundleFile("manifest.json"), THEME_MANIFEST);
	writeFile(bundleFile("themes/midnight.xml"), R"(
		<theme name="midnight" extends="duetscreen">
			<palette primary_hue="300"/>
			<consts><const name="radius" value="9"/></consts>
			<styles><style name="card" border_width="0"/></styles>
		</theme>)");
	restartWithUserBundles();
	EXPECT_TRUE(UI::Xml::getIssues().empty());

	UI::Themes::Theme* theme = UI::Themes::getThemeByName("midnight");
	ASSERT_NE(theme, nullptr);
	EXPECT_EQ(UI::Themes::getThemeByName("base"), nullptr) << "abstract themes can't be chosen";
	theme->resetPalette();
	theme->setThemeActive();
	const auto colors = theme->getColors();
	const auto& lvgl = UI::Themes::getLvglStyles();
	const auto& components = UI::Themes::getComponentStyles();

	// The parent's styles, built with the child's palette and consts
	EXPECT_EQ(styleColor(lvgl.btn, LV_STYLE_BG_COLOR), rgb(colors.bg_light));
	EXPECT_EQ(styleColor(lvgl.action_btn, LV_STYLE_BG_COLOR), rgb(colors.primary));
	EXPECT_EQ(styleNum(lvgl.card, LV_STYLE_RADIUS), 9);
	// ...then the child's changes
	EXPECT_EQ(styleNum(lvgl.card, LV_STYLE_BORDER_WIDTH), 0);
	// A copy made in the parent sees the card as the parent left it: the child's change came later
	EXPECT_EQ(styleNum(components.tool_list_tool, LV_STYLE_BORDER_WIDTH), 1);
	EXPECT_EQ(styleNum(components.tool_list_tool, LV_STYLE_RADIUS), 9);
}

TEST_F(TestXmlUi, ThemeProblemsAreReported)
{
	writeFile(bundleFile("manifest.json"), THEME_MANIFEST);
	writeFile(bundleFile("themes/broken.xml"), R"(<theme name="broken" extends="duetscreen">
		<styles>
			<style name="no_such_style" radius="1"/>
			<style name="card" bg_color="#no_such_colour"/>
		</styles>
	</theme>)");
	writeFile(bundleFile("themes/orphan.xml"), R"(<theme name="orphan" extends="nope"/>)");
	writeFile(bundleFile("themes/malformed.xml"), "<theme name=\"m\">\n<styles>\n</theme>");
	restartWithUserBundles();

	std::vector<std::string> messages;
	for (const auto& issue : UI::Xml::getIssues())
	{
		messages.push_back(issue.file.filename().string() + ": " + issue.message);
	}
	auto has = [&](std::string_view text)
	{
		return std::any_of(
			messages.begin(), messages.end(), [&](const std::string& m) { return m.find(text) != std::string::npos; });
	};
	EXPECT_TRUE(has("broken.xml: line 3: unknown style 'no_such_style'"))
		<< fmt::format("{}", fmt::join(messages, "\n"));
	EXPECT_TRUE(has("broken.xml: line 4: bg_color: unknown colour or const '#no_such_colour'"));
	EXPECT_TRUE(has("orphan.xml: theme 'nope' not found"));
	EXPECT_TRUE(has("malformed.xml: line 3"));

	// The built-in themes still load and the active one is unaffected
	EXPECT_NE(UI::Themes::getCurrentTheme(), nullptr);
	EXPECT_EQ(UI::Themes::getCurrentTheme()->getName(), "duetscreen");
}

TEST_F(TestXmlUi, ComponentsCanUseThemeColours)
{
	writeFile(bundleFile("manifest.json"), THEME_MANIFEST);
	writeFile(bundleFile("components/swatch.xml"),
			  R"(<component><view extends="lv_obj" style_bg_color="#primary" style_radius="#radius"/></component>)");
	restartWithUserBundles();
	ASSERT_TRUE(UI::Xml::getIssues().empty());

	auto& view = makeView("swatch");
	EXPECT_EQ(rgb(lv_obj_get_style_bg_color(view.getRootPtr(), LV_PART_MAIN)),
			  rgb(UI::Themes::getCurrentTheme()->getColors().primary));
	EXPECT_EQ(lv_obj_get_style_radius(view.getRootPtr(), LV_PART_MAIN), 6);

	// Switching theme recolours the view
	UI::Themes::Theme* grey = UI::Themes::getThemeByName("grey");
	ASSERT_NE(grey, nullptr);
	grey->setThemeActive();
	EXPECT_EQ(rgb(lv_obj_get_style_bg_color(view.getRootPtr(), LV_PART_MAIN)), rgb(grey->getColors().primary));
}

TEST_F(TestXmlUi, GraphStartsWithTheHistoryRecordedBeforeIt)
{
	installHistoryScreen();
	auto presenter = std::make_shared<HistoryPresenter>();
	presenter->setSeries({"A"});
	for (int32_t value : {1, 2, 3})
	{
		presenter->history.record([&](UI::Xml::SeriesRow&, size_t) { return value; });
	}

	auto& view =
		*m_views.emplace_back(std::make_unique<UI::Xml::XmlView>("history", screen, "history_screen", presenter));
	auto& g = graph(view);
	ASSERT_EQ(g.getSeriesCount(), 1u);
	EXPECT_EQ(g.getSeries(0)->legendItem->getName(), "A");
	EXPECT_EQ(lv_chart_get_point_count(find(g, "chart")), 20u) << "2 seconds at 10 samples a second";
	EXPECT_EQ(g.getXRange().min, -2);
	EXPECT_EQ(shown(g, 0, 3), (std::vector<int32_t>{1, 2, 3}));
}

TEST_F(TestXmlUi, GraphFollowsSeriesAndSamples)
{
	installHistoryScreen();
	auto presenter = std::make_shared<HistoryPresenter>();
	auto& view =
		*m_views.emplace_back(std::make_unique<UI::Xml::XmlView>("history", screen, "history_screen", presenter));
	auto& g = graph(view);
	EXPECT_EQ(g.getSeriesCount(), 0u);

	// Added series show up; a value is added to every series
	presenter->setSeries({"A", "B"});
	ASSERT_EQ(g.getSeriesCount(), 2u);
	presenter->history.record([](UI::Xml::SeriesRow&, size_t i) { return static_cast<int32_t>(10 + i); });
	EXPECT_EQ(shown(g, 0, 1), (std::vector<int32_t>{10}));
	EXPECT_EQ(shown(g, 1, 1), (std::vector<int32_t>{11}));

	// Renamed series update their legend
	presenter->setSeries({"A", "Bed"});
	EXPECT_EQ(g.getSeries(1)->legendItem->getName(), "Bed");

	// Removed series go
	presenter->setSeries({"A"});
	EXPECT_EQ(g.getSeriesCount(), 1u);

	// The Y axis reaches the bound limit, but never drops below y_max
	presenter->limit.set(250);
	EXPECT_EQ(g.getYRange().max, 250);
	presenter->limit.set(50);
	EXPECT_EQ(g.getYRange().max, 100);
}

TEST_F(TestXmlUi, GraphColoursSeriesFromTheThemeAndItsLegendShowsAndHidesThem)
{
	installHistoryScreen();
	auto presenter = std::make_shared<HistoryPresenter>();
	presenter->setSeries({"A", "B"});
	auto& view =
		*m_views.emplace_back(std::make_unique<UI::Xml::XmlView>("history", screen, "history_screen", presenter));
	auto& g = graph(view);
	ASSERT_EQ(g.getSeriesCount(), 2u);

	// The theme's series colours in turn, the first in the primary hue
	const auto colors = UI::Themes::getCurrentTheme()->getColors();
	lv_obj_t* chart = find(g, "chart");
	EXPECT_EQ(rgb(lv_chart_get_series_color(chart, g.getSeries(0)->series)), rgb(colors.series[0]));
	EXPECT_EQ(rgb(lv_chart_get_series_color(chart, g.getSeries(1)->series)), rgb(colors.series[1]));
	EXPECT_NEAR(colors.series[0].getH(), colors.primary.getH(), 0.5f);

	// ...which follow the theme
	UI::Themes::Theme* neon = UI::Themes::getThemeByName("neon");
	ASSERT_NE(neon, nullptr);
	neon->setThemeActive();
	EXPECT_EQ(rgb(lv_chart_get_series_color(chart, g.getSeries(0)->series)), rgb(neon->getColors().series[0]));
	UI::Themes::getThemeByName("duetscreen")->setThemeActive();

	// The legend shows each series' latest value
	presenter->history.record([](UI::Xml::SeriesRow&, size_t i) { return static_cast<int32_t>(20 + i); });
	EXPECT_EQ(g.getSeries(1)->legendItem->getValue(), "21°C");

	// Tapping an entry hides its series, and tapping it again shows it
	lv_obj_t* entry = g.getSeries(1)->legendItem->getRootPtr();
	lv_obj_send_event(entry, LV_EVENT_CLICKED, nullptr);
	EXPECT_FALSE(g.isSeriesShown(1));
	EXPECT_TRUE(g.isSeriesShown(0));
	EXPECT_TRUE(g.getSeries(1)->series->hidden);
	lv_obj_send_event(entry, LV_EVENT_CLICKED, nullptr);
	EXPECT_TRUE(g.isSeriesShown(1));
	EXPECT_FALSE(g.getSeries(1)->series->hidden);
}

TEST_F(TestXmlUi, GraphLegendIsShownHiddenOrFitted)
{
	writeFile(bundleFile("manifest.json"), manifest());
	// Each 300 pixels wide, too narrow for a legend that needs 400 to fit
	writeFile(bundleFile("components/legends.xml"), R"(
		<component>
			<view extends="lv_obj" width="100%" height="100%" flex_flow="column">
				<ds_graph name="auto" legend_min_width="400" width="300" height="100"/>
				<ds_graph name="shown" legend="shown" legend_min_width="400" width="300" height="100"/>
				<ds_graph name="hidden" legend="hidden" width="300" height="100"/>
			</view>
		</component>)");
	restartWithUserBundles();
	auto& view = makeView("legends");
	lv_obj_update_layout(view.getRootPtr());

	auto legendShown = [&](const char* graph)
	{ return !lv_obj_has_flag(find(find(view, graph), "legend"), LV_OBJ_FLAG_HIDDEN); };
	EXPECT_FALSE(legendShown("auto")) << "too narrow";
	EXPECT_TRUE(legendShown("shown"));
	EXPECT_FALSE(legendShown("hidden"));
}

TEST_F(TestXmlUi, GraphOutlivesItsHistory)
{
	writeFile(bundleFile("manifest.json"), manifest());
	writeFile(bundleFile("components/global_history.xml"), R"(
		<component>
			<view extends="lv_obj" width="100%" height="100%">
				<ds_graph name="graph" history="source.test.samples"/>
			</view>
		</component>)");
	restartWithUserBundles();
	auto history = std::make_unique<UI::Xml::History>(10, 50);
	history->sync(1, [](UI::Xml::SeriesRow& row, size_t) { row.name.set("A"); });
	UI::Xml::Globals::add("source.test.samples", *history);

	auto& view = makeView("global_history");
	ASSERT_EQ(graph(view).getSeriesCount(), 1u);

	UI::Xml::Globals::remove("source.test.samples");
	history.reset();
	EXPECT_EQ(graph(view).getSeriesCount(), 0u) << "the graph lets go of a destroyed history";
	m_views.clear(); // Deleting the graph afterwards must not touch the history
}

TEST_F(TestXmlUi, ViewCanBeGivenAPresenterByName)
{
	installDialogScreens();
	auto& host = makeView("host_screen");
	auto* hosted = UI::findView<UI::Xml::XmlView>("hosted");
	ASSERT_NE(hosted, nullptr);
	ASSERT_NE(hosted->getPresenter(), nullptr);
	EXPECT_EQ(hosted->getPresenter()->getName(), "test_history");

	auto& presenter = static_cast<HistoryPresenter&>(*hosted->getPresenter());
	presenter.limit.set(42);
	EXPECT_EQ(text(host.getRootPtr(), "limit"), "42") << "the component shows the given presenter's names";
}

TEST_F(TestXmlUi, ReloadRebuildsHostedViewsWithTheirHost)
{
	installDialogScreens();
	auto& host = makeView("host_screen");
	ASSERT_NE(UI::findView("hosted"), nullptr);

	UI::Xml::reload(); // Used to free the hosted view while it rebuilt itself

	auto* hosted = UI::findView<UI::Xml::XmlView>("hosted");
	ASSERT_NE(hosted, nullptr);
	EXPECT_EQ(lv_obj_get_parent(hosted->getRootPtr()), host.getRootPtr()) << "built afresh inside the new host";
}

TEST_F(TestXmlUi, TabDisabledWhileItsSubjectIsSet)
{
	installDialogScreens();
	auto& view = makeView("dialog_screen");
	auto& tabs = static_cast<UI::Xml::DsTabs&>(*UI::LvObj::fromPtr(find(view, "tabs")));
	auto& presenter = static_cast<DialogPresenter&>(*view.getPresenter());
	ASSERT_EQ(tabs.getTabCount(), 3u);
	EXPECT_EQ(tabs.getTabButton(1)->getText(), "Second");
	EXPECT_FALSE(tabs.getTabButton(1)->hasState(LV_STATE_DISABLED));

	presenter.busy.set(1);
	EXPECT_TRUE(tabs.getTabButton(1)->hasState(LV_STATE_DISABLED));
	EXPECT_FALSE(tabs.getTabButton(0)->hasState(LV_STATE_DISABLED));
	presenter.busy.set(0);
	EXPECT_FALSE(tabs.getTabButton(1)->hasState(LV_STATE_DISABLED));
}

TEST_F(TestXmlUi, DialogFollowsItsSubject)
{
	installDialogScreens();
	auto& view = makeView("dialog_screen");
	auto& presenter = static_cast<DialogPresenter&>(*view.getPresenter());
	lv_obj_t* dialog = find(view, "dialog");
	ASSERT_NE(dialog, nullptr) << "its content stays in its view while closed";
	EXPECT_TRUE(lv_obj_has_flag(dialog, LV_OBJ_FLAG_HIDDEN));

	// Its subject opens and closes it, raising nothing
	presenter.dialog.set("ask");
	EXPECT_EQ(TestDialogs::shown(), dialog);
	presenter.dialog.set("other");
	EXPECT_EQ(TestDialogs::shown(), nullptr) << "open_value must match";
	EXPECT_TRUE(presenter.calls.empty());

	// Actions in it reach the view it was written in, wherever it shows
	presenter.dialog.set("ask");
	lv_obj_send_event(find(dialog, "ok"), LV_EVENT_CLICKED, nullptr);
	EXPECT_EQ(presenter.calls, (std::vector<std::string>{"ok"}));

	// Closed by the user, it empties its subject, then says so
	TestDialogs::tapHeader("close");
	EXPECT_EQ(presenter.calls, (std::vector<std::string>{"ok", "dismissed ''"}));
	EXPECT_EQ(presenter.dialog.get(), "");
	EXPECT_EQ(TestDialogs::shown(), nullptr);
	EXPECT_EQ(lv_obj_get_parent(dialog), view.getRootPtr()) << "back where it is written";

	// A button in its footer closes it as the user would
	presenter.dialog.set("ask");
	lv_obj_send_event(TestDialogs::find("cancel"), LV_EVENT_CLICKED, nullptr);
	EXPECT_EQ(presenter.calls, (std::vector<std::string>{"ok", "dismissed ''", "dismissed ''"}));
	EXPECT_EQ(presenter.dialog.get(), "");
	EXPECT_EQ(TestDialogs::shown(), nullptr);
}

TEST_F(TestXmlUi, DialogOutlivesItsSurface)
{
	installDialogScreens();
	auto& view = makeView("dialog_screen");
	auto& presenter = static_cast<DialogPresenter&>(*view.getPresenter());
	presenter.dialog.set("ask");
	lv_obj_t* dialog = TestDialogs::shown();
	ASSERT_NE(dialog, nullptr);

	// The surface goes: the dialog goes home, and opens on a new surface next time
	lv_obj_delete(TestDialogs::host().root());
	EXPECT_EQ(lv_obj_get_parent(dialog), view.getRootPtr());
	presenter.dialog.set("");
	presenter.dialog.set("ask");
	EXPECT_EQ(TestDialogs::shown(), dialog);
}

TEST_F(TestXmlUi, WindowedListBuildsOnlyRowsOnScreen)
{
	installDialogScreens();
	auto& view = makeView("dialog_screen");
	auto& presenter = static_cast<DialogPresenter&>(*view.getPresenter());
	lv_obj_t* rows = find(view, "rows");
	lv_obj_t* tiles = find(view, "tiles");

	presenter.setCount(100);
	EXPECT_EQ(builtRows(rows), (std::vector<int32_t>{0, 1, 2, 3, 4})) << "200px high, 50px rows";
	EXPECT_EQ(builtRows(tiles), (std::vector<int32_t>{0, 1, 2, 3, 4, 5, 6, 7, 8})) << "3 tiles a line, 2 lines";
	lv_obj_t* row2 = find(rows, "2");
	ASSERT_NE(row2, nullptr);
	lv_obj_update_layout(row2);
	EXPECT_EQ(lv_obj_get_y(row2), 100);
	EXPECT_EQ(lv_obj_get_height(row2), 50);
	EXPECT_EQ(lv_obj_get_width(row2), 300) << "no item_width: the list's width";
	EXPECT_EQ(lv_obj_get_x(find(tiles, "5")), 200);

	// Scrolling adds the rows coming on screen; the ones that left go when it stops
	lv_obj_scroll_to_y(rows, 1000, LV_ANIM_OFF);
	EXPECT_NE(find(rows, "20"), nullptr);
	lv_obj_send_event(rows, LV_EVENT_SCROLL_END, nullptr);
	EXPECT_EQ(builtRows(rows), (std::vector<int32_t>{20, 21, 22, 23, 24}));

	// Rows removed from the list go at once
	presenter.setCount(3);
	EXPECT_EQ(builtRows(rows), (std::vector<int32_t>{0, 1, 2}));
	EXPECT_EQ(builtRows(tiles), (std::vector<int32_t>{0, 1, 2}));
}

TEST_F(TestXmlUi, TabSelectedWhenItsSubjectIsSet)
{
	installDialogScreens();
	auto& view = makeView("dialog_screen");
	auto& tabs = static_cast<UI::Xml::DsTabs&>(*UI::LvObj::fromPtr(find(view, "tabs")));
	auto& presenter = static_cast<DialogPresenter&>(*view.getPresenter());
	EXPECT_EQ(tabs.getActiveTabIndex(), 0u);

	presenter.job.set("a.gcode");
	EXPECT_EQ(tabs.getActiveTabIndex(), 2u);

	tabs.setActiveTab(0);
	presenter.job.set("");
	EXPECT_EQ(tabs.getActiveTabIndex(), 0u) << "clearing it selects nothing";
	presenter.job.set("b.gcode");
	EXPECT_EQ(tabs.getActiveTabIndex(), 2u) << "each time it is set";
}

TEST_F(TestXmlUi, ReloadDropsWidgetsBeforeTheirComponentStyles)
{
	// A component's own styles are freed when it is loaded again, so its widgets must already be gone
	writeFile(bundleFile("manifest.json"), manifest());
	writeFile(bundleFile("components/styled_screen.xml"), R"(
		<component>
			<styles>
				<style name="marked" bg_color="0xff0000" bg_opa="100%" border_width="3"/>
			</styles>
			<view extends="lv_obj" width="100%" height="100%">
				<lv_obj name="box" width="100" height="100">
					<style name="marked"/>
				</lv_obj>
			</view>
		</component>)");
	restartWithUserBundles();
	auto& view = makeView("styled_screen");
	for (int i = 0; i < 3; i++)
	{
		UI::Xml::reload();
		lv_refr_now(nullptr);
	}
	lv_obj_t* box = find(view, "box");
	ASSERT_NE(box, nullptr);
	EXPECT_EQ(lv_obj_get_style_border_width(box, LV_PART_MAIN), 3);
}

TEST_F(TestXmlUi, FlashingButtonCanBeDeleted)
{
	// The flash animation must end with the button, not carry on with a deleted one
	writeFile(bundleFile("manifest.json"), manifest());
	writeFile(bundleFile("components/flash_screen.xml"), R"(
		<component presenter="test_dialog">
			<view extends="lv_obj" width="100%" height="100%">
				<ds_button name="flasher" text="Flash" flash_on="busy"/>
			</view>
		</component>)");
	restartWithUserBundles();
	auto& view = makeView("flash_screen");
	static_cast<DialogPresenter&>(*view.getPresenter()).busy.set(1);
	lv_tick_inc(100);
	lv_timer_handler();

	m_views.clear();
	for (int i = 0; i < 10; i++)
	{
		lv_tick_inc(100);
		lv_timer_handler();
	}
}

TEST_F(TestXmlUi, ABadgeShowsWhenItsSubjectChangesUntilTheButtonIsTappedOrChecked)
{
	writeFile(bundleFile("manifest.json"), manifest());
	writeFile(bundleFile("components/badge_screen.xml"), R"(
		<component presenter="test_dialog">
			<view extends="lv_obj" width="100%" height="100%">
				<ds_button name="badged" text="Console" badge_on="presenter.busy"/>
			</view>
		</component>)");
	restartWithUserBundles();
	auto& view = makeView("badge_screen");
	auto& busy = static_cast<DialogPresenter&>(*view.getPresenter()).busy;
	lv_obj_t* button = find(view, "badged");
	ASSERT_NE(button, nullptr);
	lv_obj_t* badge = lv_obj_find_by_name(button, "badge");
	ASSERT_NE(badge, nullptr);
	EXPECT_TRUE(lv_obj_has_flag(badge, LV_OBJ_FLAG_HIDDEN)) << "Nothing new yet: its starting value isn't a change";

	busy.set(busy.get() + 1);
	EXPECT_FALSE(lv_obj_has_flag(badge, LV_OBJ_FLAG_HIDDEN));
	lv_obj_update_layout(button);
	lv_area_t dot;
	lv_area_t edge;
	lv_obj_get_coords(badge, &dot);
	lv_obj_get_coords(button, &edge);
	// In the button's top right corner, inside it
	EXPECT_GT(dot.x1, (edge.x1 + edge.x2) / 2);
	EXPECT_LE(dot.x2, edge.x2);
	EXPECT_GE(dot.y1, edge.y1);
	EXPECT_LT(dot.y1, (edge.y1 + edge.y2) / 2);

	// Tapped: seen
	lv_obj_send_event(button, LV_EVENT_CLICKED, nullptr);
	EXPECT_TRUE(lv_obj_has_flag(badge, LV_OBJ_FLAG_HIDDEN));

	// Checked (its page open): seen, and nothing new while it stays checked
	busy.set(busy.get() + 1);
	lv_obj_add_state(button, LV_STATE_CHECKED);
	EXPECT_TRUE(lv_obj_has_flag(badge, LV_OBJ_FLAG_HIDDEN));
	busy.set(busy.get() + 1);
	EXPECT_TRUE(lv_obj_has_flag(badge, LV_OBJ_FLAG_HIDDEN));
}

TEST_F(TestXmlUi, AButtonCanBeDeletedAsItsBadgeFadesIn)
{
	// The badge's fade must end with the button, not carry on with a deleted one
	StorageHelper::setData(ID_UI_ANIMATIONS_ENABLED, true);
	writeFile(bundleFile("manifest.json"), manifest());
	writeFile(bundleFile("components/badge_screen.xml"), R"(
		<component presenter="test_dialog">
			<view extends="lv_obj" width="100%" height="100%">
				<ds_button name="badged" text="Console" badge_on="presenter.busy"/>
			</view>
		</component>)");
	restartWithUserBundles();
	auto& view = makeView("badge_screen");
	static_cast<DialogPresenter&>(*view.getPresenter()).busy.set(1);
	lv_tick_inc(50);
	lv_timer_handler();

	m_views.clear();
	for (int i = 0; i < 10; i++)
	{
		lv_tick_inc(100);
		lv_timer_handler();
	}
}

TEST_F(TestXmlUi, UnknownStylePropertyIsOnlyWarnedAbout)
{
	// A misspelt property in bind_style_prop used to end the program: it is skipped, and the rest is built
	writeFile(bundleFile("manifest.json"), manifest());
	writeFile(bundleFile("components/style_prop_screen.xml"), R"(
		<component presenter="test_dialog">
			<view extends="lv_obj" width="100%" height="100%">
				<lv_obj name="moved">
					<bind_style_prop prop="no_such_property" subject="presenter.busy"/>
				</lv_obj>
				<lv_label name="after" text="Built"/>
			</view>
		</component>)");
	restartWithUserBundles();
	auto& view = makeView("style_prop_screen");
	EXPECT_NE(lv_obj_find_by_name(view.getRootPtr(), "after"), nullptr);
}

TEST_F(TestXmlUi, KeyedListShowsOnlyTheRowsWhoseKeyMatches)
{
	installKeyedScreens();
	auto& view = makeView("keyed_screen");
	auto& presenter = static_cast<DialogPresenter&>(*view.getPresenter());
	lv_obj_t* threes = find(view, "threes");

	presenter.setValues({1, 2, 3, 4});
	EXPECT_EQ(itemNames(threes), (std::vector<std::string>{"2"}));
	EXPECT_EQ(text(threes, "value"), "3");

	presenter.setValues({3, 1, 3});
	EXPECT_EQ(itemNames(threes), (std::vector<std::string>{"0", "2"})) << "every match, in the rows' order";

	// A key that isn't a field of the rows, or a keyed list that is windowed, shows nothing
	EXPECT_EQ(lv_obj_get_child_count(find(view, "no_field")), 0u);
	EXPECT_EQ(lv_obj_get_child_count(find(view, "windowed")), 0u);
}

TEST_F(TestXmlUi, ListItemsShareEachLineEquallyInWidthAndHeight)
{
	installKeyedScreens();
	auto& view = makeView("shared_screen");
	auto& presenter = static_cast<DialogPresenter&>(*view.getPresenter());
	lv_obj_t* shared = find(view, "shared");
	const auto item = [&](int32_t i) { return lv_obj_get_child(shared, i); };

	// Three fit on a line at 90 each (290 with the gaps), so each is 93: the five fill the first line, and the last two
	// are as wide, in the same columns, rather than stretched
	presenter.setCount(5);
	lv_obj_update_layout(shared);
	for (int32_t i = 0; i < 5; i++)
	{
		EXPECT_EQ(lv_obj_get_width(item(i)), 93) << "item " << i;
	}
	EXPECT_EQ(lv_obj_get_x(item(2)), 206);
	EXPECT_EQ(lv_obj_get_y(item(3)), lv_obj_get_y(item(0)) + lv_obj_get_height(item(0)) + 10) << "the next line";
	EXPECT_EQ(lv_obj_get_x(item(4)), lv_obj_get_x(item(1))) << "the same columns";

	// Narrower, two to a line, sharing it again; rows added later are sized too
	lv_obj_set_width(shared, 200);
	presenter.setCount(6);
	lv_obj_update_layout(shared);
	for (int32_t i = 0; i < 6; i++)
	{
		EXPECT_EQ(lv_obj_get_width(item(i)), 95) << "item " << i;
	}
	EXPECT_EQ(lv_obj_get_y(item(2)), lv_obj_get_y(item(0)) + lv_obj_get_height(item(0)) + 10);

	// Narrower than one item's least: one to a line, the list's width
	lv_obj_set_width(shared, 60);
	lv_obj_update_layout(shared);
	EXPECT_EQ(lv_obj_get_width(item(0)), 60);

	// A line's items are as tall as its tallest, each line its own: the 0 makes the first line 50, the second is 20
	lv_obj_set_width(shared, 300);
	presenter.setValues({5, 0, 5, 5, 5});
	lv_obj_update_layout(shared);
	for (int32_t i = 0; i < 3; i++)
	{
		EXPECT_EQ(lv_obj_get_height(item(i)), 50) << "item " << i;
	}
	EXPECT_EQ(lv_obj_get_height(item(3)), 20);
	EXPECT_EQ(lv_obj_get_height(item(4)), 20);

	// The tall one gone, its line is as short as the rest again
	presenter.setValues({5, 5, 5, 5, 5});
	lv_obj_update_layout(shared);
	for (int32_t i = 0; i < 5; i++)
	{
		EXPECT_EQ(lv_obj_get_height(item(i)), 20) << "item " << i;
	}
}

TEST_F(TestXmlUi, ListLinesAboveTheScreenAreAsTallAsTheirItems)
{
	installKeyedScreens();
	auto& view = makeView("shared_screen");
	auto& presenter = static_cast<DialogPresenter&>(*view.getPresenter());
	lv_obj_t* shared = find(view, "shared");
	const auto item = [&](int32_t i) { return lv_obj_get_child(shared, i); };
	presenter.setValues({0, 5, 5, 5, 5});

	// Scrolled out of sight above the screen's top, where its items' coordinates are negative: the first line is as
	// tall as its tallest item still, the second as its own (an item's height measured to the screen's top instead
	// made lines of centred items taller and shorter in turn, so the layout never finished)
	lv_obj_set_y(shared, -200);
	lv_obj_update_layout(shared);
	for (int32_t i = 0; i < 3; i++)
	{
		EXPECT_EQ(lv_obj_get_height(item(i)), 50) << "item " << i;
	}
	EXPECT_EQ(lv_obj_get_height(item(3)), 20);
	EXPECT_EQ(lv_obj_get_height(item(4)), 20);
	lv_area_t last;
	lv_obj_get_coords(item(4), &last);
	EXPECT_LT(last.y2, 0) << "every line above the screen";
}

TEST_F(TestXmlUi, KeyedListFollowsKeysThatChange)
{
	installKeyedScreens();
	auto& view = makeView("keyed_screen");
	auto& presenter = static_cast<DialogPresenter&>(*view.getPresenter());
	lv_obj_t* threes = find(view, "threes");

	presenter.setValues({1, 2, 3});
	EXPECT_EQ(itemNames(threes), (std::vector<std::string>{"2"}));

	// Removing the first item refills the rows by position: the 3 moves to row 1, and row 2 goes
	presenter.setValues({2, 3});
	EXPECT_EQ(itemNames(threes), (std::vector<std::string>{"1"}));
	EXPECT_EQ(text(threes, "value"), "3");

	// No row matching, none is shown; the item is kept, hidden, and shown again when its row matches again, not built
	// again (showing another tool, say, is quick)
	lv_obj_t* item = lv_obj_get_child(threes, 0);
	presenter.setValues({1, 2});
	EXPECT_TRUE(itemNames(threes).empty());
	presenter.setValues({2, 3});
	EXPECT_EQ(itemNames(threes), (std::vector<std::string>{"1"}));
	EXPECT_EQ(lv_obj_get_child(threes, 0), item) << "the same item";

	// A row before a shown one starting to match goes before it
	presenter.setValues({1, 3});
	presenter.setValues({3, 3});
	EXPECT_EQ(itemNames(threes), (std::vector<std::string>{"0", "1"}));

	presenter.setValues({});
	EXPECT_EQ(lv_obj_get_child_count(threes), 0u);
}

TEST_F(TestXmlUi, KeyedListShowsOneFanWithItsActions)
{
	installKeyedScreens();
	auto& view = makeView("one_fan_screen");
	lv_obj_t* list = find(find(view, "pick"), "list");
	load_model_data(THREE_FANS);
	deliverModelEvents();

	ASSERT_EQ(lv_obj_get_child_count(list), 1u);
	EXPECT_EQ(std::string(lv_label_get_text(lv_obj_find_by_name(lv_obj_get_child(list, 0), "title"))),
			  _("fan.header", 2));
	lv_obj_send_event(find(lv_obj_get_child(list, 0), "max"), LV_EVENT_CLICKED, nullptr);
	EXPECT_EQ(m_sent, (std::vector<std::string>{"M106 P2 S255\n"}));

	// The fan's card goes with the fan, and comes back with it
	load_model_data(ONE_FAN);
	deliverModelEvents();
	EXPECT_EQ(lv_obj_get_child_count(list), 0u);
	load_model_data(THREE_FANS);
	deliverModelEvents();
	EXPECT_EQ(lv_obj_get_child_count(list), 1u);
}

TEST_F(TestXmlUi, KeyedListGivenNoValueFollowsItsBoundValue)
{
	installKeyedScreens();
	auto& view = makeView("one_fan_screen");
	lv_obj_t* list = find(find(view, "followed"), "list");
	load_model_data(THREE_FANS);
	load_model_data(R"({"key":"","flags":"d99f","result":{"state":{"currentTool":1}}})"
					"\n");
	deliverModelEvents();

	// The prop left `value` empty: the fan whose number the subject holds is shown, following it
	EXPECT_EQ(itemNames(list), (std::vector<std::string>{"1"}));
	load_model_data(R"({"key":"","flags":"d99f","result":{"state":{"currentTool":2}}})"
					"\n");
	deliverModelEvents();
	EXPECT_EQ(itemNames(list), (std::vector<std::string>{"2"}));
}

TEST_F(TestXmlUi, UserBundleAddsWidgetsAndLayouts)
{
	writeFile(bundleFile("manifest.json"),
			  R"({"id": "test", "ui_api": "1.0", "components": ["components/*.xml"], "widgets": ["widgets/*.json"],
				  "layouts": ["layouts/*.json"]})");
	writeFile(
		bundleFile("components/my_label.xml"),
		R"(<component><api><prop name="text" type="string"/></api><view extends="lv_label" text="$text"/></component>)");
	writeFile(
		bundleFile("widgets/label.json"),
		R"({"component": "my_label", "slots": ["mine"], "settings": [{"name": "text", "kind": "text", "default": "Hi"}]})");
	writeFile(bundleFile("widgets/broken.json"), R"({"slots": []})");
	writeFile(bundleFile("layouts/mine.json"),
			  R"({"format": 1, "slot": "mine", "kind": "strip", "items": [{"id": "a", "widget": "label"}]})");
	restartWithUserBundles();

	const auto* widget = UI::Xml::WidgetCatalogue::find("label");
	ASSERT_NE(widget, nullptr);
	EXPECT_EQ(widget->component, "my_label");
	EXPECT_EQ(widget->bundle, "test");
	EXPECT_EQ(UI::Xml::WidgetCatalogue::find("broken"), nullptr);
	ASSERT_NE(UI::Xml::Layouts::find("mine"), nullptr);
	EXPECT_EQ(UI::Xml::Layouts::find("mine")->items[0].widget, "label");

	const auto& issues = UI::Xml::getIssues();
	ASSERT_EQ(issues.size(), 1u);
	EXPECT_EQ(issues[0].file.filename(), "broken.json");
	EXPECT_EQ(issues[0].message, "\"slots\" must list the layout slots it can be placed in");
}

TEST_F(TestXmlUi, BrokenLayoutFallsBackToTheCopySavedBeforeIt)
{
	const fs::path local = m_userDir / "local";
	writeFile(local / "manifest.json", R"({"id": "local", "ui_api": "1.0", "layouts": ["layouts/*.json"]})");
	writeFile(local / "layouts/sidebar.json", "{ half a file");
	writeFile(local / "layouts/sidebar.json.bak",
			  R"({"format": 1, "slot": "sidebar", "kind": "strip", "items": [{"id": "estop", "widget": "estop"}]})");
	restartWithUserBundles();

	const auto& issues = UI::Xml::getIssues();
	ASSERT_GE(issues.size(), 1u);
	EXPECT_EQ(issues[0].file.filename(), "sidebar.json");
	EXPECT_EQ(issues[0].message, "isn't valid JSON; the copy saved before it is used");
}

TEST_F(TestXmlUi, SafeModeLoadsOnlyTheBuiltinBundle)
{
	writeFile(bundleFile("manifest.json"), manifest());
	writeFile(bundleFile("components/fan_row.xml"), "<component><view extends=\"lv_obj\"/></component>");
	writeFile(m_userDir / "SAFE_MODE", "");
	restartWithUserBundles();

	EXPECT_EQ(UI::Xml::findComponent("fan_row")->bundle, "duetscreen");
	const auto& issues = UI::Xml::getIssues();
	ASSERT_EQ(issues.size(), 1u);
	EXPECT_EQ(issues[0].message, "safe mode: only the built-in UI is loaded");
}

TEST_F(TestXmlUi, ConstantsBindWhereANameIsExpected)
{
	writeFile(bundleFile("manifest.json"), manifest());
	writeFile(bundleFile("components/constants_screen.xml"), R"(
		<component>
			<view extends="lv_obj" width="100%" height="100%" flex_flow="column">
				<lv_label name="text" bind_text="'Hot end: 5 °C'"/>
				<lv_label name="translated" bind_text="tr.fan.title"/>
				<lv_bar name="bar" bind_value="40" min_value="0" max_value="100"/>
				<lv_label name="number" bind_text="-12"/>
			</view>
		</component>)");
	restartWithUserBundles();
	EXPECT_TRUE(UI::Xml::getIssues().empty());

	auto& view = makeView("constants_screen");
	EXPECT_STREQ(lv_label_get_text(find(view, "text")), "Hot end: 5 °C");
	EXPECT_EQ(lv_label_get_text(find(view, "translated")), _("fan.title"));
	EXPECT_EQ(lv_bar_get_value(find(view, "bar")), 40);
	EXPECT_STREQ(lv_label_get_text(find(view, "number")), "-12");

	// A translation follows the language
	const std::string english = _("fan.title");
	ASSERT_TRUE(i18n::setLanguage("de-DE"));
	EXPECT_EQ(lv_label_get_text(find(view, "translated")), _("fan.title"));
	EXPECT_NE(lv_label_get_text(find(view, "translated")), english);
	ASSERT_TRUE(i18n::setLanguage("en-GB"));
	EXPECT_EQ(lv_label_get_text(find(view, "translated")), english);
}

TEST_F(TestXmlUi, ItemAttributesReachEveryItemAsPropsOrRootAttributes)
{
	writeFile(bundleFile("manifest.json"), manifest());
	writeFile(bundleFile("components/items_screen.xml"), R"(
		<component>
			<view extends="lv_obj" width="100%" height="100%" flex_flow="column">
				<ds_list name="fans" list="om.fans" key="" value="" item="fan_line" item.speed="row.actualValue|percent"
						 item.prefix="'Fan'" item.height="40" width="100%" height="content" flex_flow="column"/>
			</view>
		</component>)");
	writeFile(bundleFile("components/fan_line.xml"), R"(
		<component>
			<api>
				<prop name="speed" type="string" default="0"/>
				<prop name="prefix" type="string" default="''"/>
			</api>
			<view extends="lv_obj" width="100%" height="content" flex_flow="row">
				<lv_label name="prefix" bind_text="$prefix"/>
				<lv_label name="speed" bind_text="$speed"/>
			</view>
		</component>)");
	restartWithUserBundles();
	EXPECT_TRUE(UI::Xml::getIssues().empty());

	auto& view = makeView("items_screen");
	load_model_data(THREE_FANS);
	deliverModelEvents();

	// An empty key shows every row; each item has the props, named in its own row, and the root attribute
	lv_obj_t* fans = find(view, "fans");
	ASSERT_EQ(lv_obj_get_child_count(fans), 3u);
	lv_obj_t* second = lv_obj_get_child(fans, 1);
	EXPECT_EQ(text(second, "prefix"), "Fan");
	EXPECT_EQ(text(second, "speed"), "50");
	EXPECT_EQ(text(lv_obj_get_child(fans, 0), "speed"), "30");
	EXPECT_EQ(lv_obj_get_style_height(second, LV_PART_MAIN), 40);
}

TEST_F(TestXmlUi, ListFlowPlacesItemsInARowOrAPageAtATime)
{
	writeFile(bundleFile("manifest.json"), manifest());
	writeFile(bundleFile("components/flow_screen.xml"), R"(
		<component>
			<view extends="lv_obj" width="100%" height="100%" flex_flow="column">
				<ds_list name="row" list="om.fans" item="fan_line" flow="row" width="400" height="100"/>
				<ds_list name="pages" list="om.fans" item="fan_line" item.speed="row.actualValue|percent" flow="pages"
						 width="400" height="200" style_pad_all="0"/>
			</view>
		</component>)");
	writeFile(bundleFile("components/fan_line.xml"), R"(
		<component>
			<api><prop name="speed" type="string" default="0"/></api>
			<view extends="lv_obj" width="100%" height="content">
				<lv_label name="speed" bind_text="$speed"/>
			</view>
		</component>)");
	restartWithUserBundles();
	EXPECT_TRUE(UI::Xml::getIssues().empty());

	auto& view = makeView("flow_screen");
	load_model_data(THREE_FANS);
	deliverModelEvents();
	lv_obj_update_layout(view.getRootPtr());

	EXPECT_EQ(lv_obj_get_style_flex_flow(find(view, "row"), LV_PART_MAIN), LV_FLEX_FLOW_ROW);

	// Three items filling the list but for the dots, which come after them
	lv_obj_t* pages = find(view, "pages");
	ASSERT_EQ(lv_obj_get_child_count(pages), 4u);
	lv_obj_t* dots = lv_obj_get_child(pages, 3);
	ASSERT_EQ(lv_obj_get_child_count(dots), 3u);
	EXPECT_FALSE(lv_obj_has_flag(dots, LV_OBJ_FLAG_HIDDEN));
	lv_obj_t* first = lv_obj_get_child(pages, 0);
	EXPECT_EQ(lv_obj_get_width(first), 400);
	EXPECT_LT(lv_obj_get_height(first), 200);
	EXPECT_GT(lv_obj_get_height(first), 150);
	EXPECT_TRUE(lv_obj_has_state(lv_obj_get_child(dots, 0), LV_STATE_CHECKED));

	// Tapping the third dot shows the third item, and marks its dot
	lv_obj_send_event(lv_obj_get_child(dots, 2), LV_EVENT_CLICKED, nullptr);
	for (int i = 0; i < 20; i++)
	{
		lv_tick_inc(50);
		lv_timer_handler();
	}
	EXPECT_EQ(lv_obj_get_scroll_x(pages), 2 * (400 + lv_obj_get_style_pad_column(pages, LV_PART_MAIN)));
	EXPECT_TRUE(lv_obj_has_state(lv_obj_get_child(dots, 2), LV_STATE_CHECKED));
	EXPECT_FALSE(lv_obj_has_state(lv_obj_get_child(dots, 0), LV_STATE_CHECKED));
	EXPECT_EQ(text(lv_obj_get_child(pages, 2), "speed"), "0");

	// One item has the whole list, and no dots
	load_model_data(ONE_FAN);
	deliverModelEvents();
	lv_obj_update_layout(view.getRootPtr());
	ASSERT_EQ(lv_obj_get_child_count(pages), 2u);
	EXPECT_TRUE(lv_obj_has_flag(dots, LV_OBJ_FLAG_HIDDEN));
	EXPECT_EQ(lv_obj_get_height(lv_obj_get_child(pages, 0)), 200);
}

TEST_F(TestXmlUi, ActionsCanComeFromPropsAndAnEmptyOneIsNone)
{
	writeFile(bundleFile("manifest.json"), manifest());
	writeFile(bundleFile("components/prop_actions_screen.xml"), R"(
		<component>
			<view extends="lv_obj" width="100%" height="100%" flex_flow="column">
				<prop_action_button name="sends" tap_action="actions.gcode.send" tap_arg="G28"/>
				<prop_action_button name="nothing"/>
			</view>
		</component>)");
	writeFile(bundleFile("components/prop_action_button.xml"), R"(
		<component>
			<api>
				<prop name="tap_action" type="string" default=""/>
				<prop name="tap_arg" type="string" default=""/>
			</api>
			<view extends="ds_button" text="Go">
				<action trigger="clicked" name="$tap_action" arg="$tap_arg"/>
			</view>
		</component>)");
	restartWithUserBundles();
	EXPECT_TRUE(UI::Xml::getIssues().empty());

	auto& view = makeView("prop_actions_screen");
	lv_obj_send_event(find(view, "nothing"), LV_EVENT_CLICKED, nullptr);
	EXPECT_TRUE(m_sent.empty());
	lv_obj_send_event(find(view, "sends"), LV_EVENT_CLICKED, nullptr);
	EXPECT_EQ(m_sent, std::vector<std::string>{"G28\n"});
}

TEST_F(TestXmlUi, HeaterAndFanActionsWorkFromAnyHeaterOrFanTheyAreGiven)
{
	writeFile(bundleFile("manifest.json"), manifest());
	writeFile(bundleFile("components/heater_actions_screen.xml"), R"(
		<component>
			<view extends="lv_obj" width="100%" height="100%" flex_flow="column">
				<ds_list name="heaters" list="om.heat.heaters" item="heater_target_button" width="100%" height="content"/>
				<ds_button name="fan" text="Fan 1">
					<action trigger="value_confirmed" name="actions.fan.set_speed" arg="1"/>
				</ds_button>
				<ds_button name="thermostatic" text="Fan 0">
					<action trigger="value_confirmed" name="actions.fan.set_speed" arg="0"/>
				</ds_button>
			</view>
		</component>)");
	writeFile(bundleFile("components/heater_target_button.xml"), R"(
		<component>
			<view extends="ds_button" text="Heater">
				<action trigger="value_confirmed" name="actions.heater.set_target"/>
			</view>
		</component>)");
	restartWithUserBundles();
	EXPECT_TRUE(UI::Xml::getIssues().empty());

	load_model_data_from_file("tests/object_model/test_bench/model_sensors_v.json");
	load_model_data_from_file("tests/object_model/test_bench/model_heat_v.json");
	load_model_data_from_file("tests/object_model/test_bench/model_tools_v.json");
	load_model_data(THREE_FANS);
	auto& view = makeView("heater_actions_screen");
	deliverModelEvents();

	// A row of the heaters acts on what the heater heats: heater 0 is bed 0, 2 tool 0's, 3 chamber 1
	const auto confirm = [](lv_obj_t* obj, float value)
	{ lv_obj_send_event(obj, UI::Xml::Actions::valueConfirmedEvent(), &value); };
	lv_obj_t* heaters = find(view, "heaters");
	confirm(lv_obj_get_child(heaters, 0), 60);
	confirm(lv_obj_get_child(heaters, 2), 210);
	confirm(lv_obj_get_child(heaters, 3), 40);

	// A fan by its number; a thermostatic one can't be set
	confirm(find(view, "fan"), 80);
	confirm(find(view, "thermostatic"), 80);

	const std::vector<std::string> expected = {"M140 P0 S60\n", "M568 P0 S210\n", "M141 P1 S40\n", "M106 P1 S204\n"};
	EXPECT_EQ(m_sent, expected);
}

TEST_F(TestXmlUi, EachSlotsButtonRunsItsTapAndHoldActions)
{
	writeFile(bundleFile("manifest.json"), manifest());
	writeFile(bundleFile("components/buttons_screen.xml"), R"(
		<component>
			<view extends="lv_obj" width="100%" height="100%" flex_flow="column">
				<dashboard_button name="dashboard" label="Home" tap_action="actions.gcode.send" tap_arg="G28"
								  hold_action="actions.gcode.send" hold_arg="G28 Z" width="180" height="89"/>
				<sidebar_button name="sidebar" label="Level" icon="move.png" tap_action="actions.gcode.send"
								tap_arg="G29" width="100" height="100"/>
				<status_bar_button name="status" label="Off" hold_action="actions.gcode.send" hold_arg="M18"/>
			</view>
		</component>)");
	restartWithUserBundles();
	EXPECT_TRUE(UI::Xml::getIssues().empty());

	auto& view = makeView("buttons_screen");
	const auto button = [&](const char* name) { return find(find(view, name), "button"); };
	lv_obj_send_event(button("dashboard"), LV_EVENT_SHORT_CLICKED, nullptr);
	lv_obj_send_event(button("dashboard"), LV_EVENT_LONG_PRESSED, nullptr);
	lv_obj_send_event(button("sidebar"), LV_EVENT_SHORT_CLICKED, nullptr);
	lv_obj_send_event(button("status"), LV_EVENT_SHORT_CLICKED, nullptr); // It has no tap action
	lv_obj_send_event(button("status"), LV_EVENT_LONG_PRESSED, nullptr);
	const std::vector<std::string> expected = {"G28\n", "G28 Z\n", "G29\n", "M18\n"};
	EXPECT_EQ(m_sent, expected);
}
