/*
 * test_xml_ui_api.cpp
 *
 * The UI API reference, docs/XML_UI_API.md, its schema, docs/XML_UI.xsd, the built-in themes,
 * docs/XML_UI_THEMES.md, and the object model's fields, docs/XML_UI_OBJECT_MODEL.md, are generated from the code
 * (src/UI/Xml/Api) and the object model schema. These tests check that the committed copies match the code; when one
 * doesn't, the file is rewritten and the test fails, so the change shows in `git diff` to be reviewed and committed.
 * Their pictures are reference images (tests/ref_imgs/xml_ui_api/), compared like every other screenshot: a changed one
 * is written beside it as `_err`, for run_tests.py to review. The tests also lint the built-in bundle.
 *
 * Presenters and global actions are registered for the life of the program, so the reference must be built in a
 * process that has registered only the firmware's own: ctest runs each test in a process of its own. Running the test
 * binary directly, filter to this suite (`--gtest_filter='XmlUiApi.*'`).
 */

#include "UI/Core/Model.h"
#include "UI/Xml/Api/ApiImages.h"
#include "UI/Xml/Api/ApiLint.h"
#include "UI/Xml/Api/ApiLvgl.h"
#include "UI/Xml/Api/ApiMarkdown.h"
#include "UI/Xml/Api/ApiReference.h"
#include "UI/Xml/Api/ApiXsd.h"
#include "test_utils/UiTestSuite.h"
#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fmt/format.h>
#include <fmt/ranges.h>
#include <fstream>
#include <gtest/gtest.h>
#include <set>
#include <sstream>
#include <thread>
#include <unistd.h>

namespace
{
	// Relative to the repository, where tests run
	constexpr const char* REFERENCE_PATH = "docs/XML_UI_API.md";			 // The reference
	constexpr const char* SCHEMA_PATH = "docs/XML_UI.xsd";					 // Its schema
	constexpr const char* LVGL_API_PATH = "libraries/helix-xml/xmls";		 // What the XML engine's own elements take
	constexpr const char* THEMES_PATH = "docs/XML_UI_THEMES.md";			 // The built-in themes
	constexpr const char* OBJECT_MODEL_PATH = "docs/XML_UI_OBJECT_MODEL.md"; // The object model's fields
	constexpr const char* IMAGE_ROOT = "../tests/ref_imgs/";				 // The reference images, from docs/

	/** Object model replies describing the printer the views are pictured with */
	constexpr const char* SAMPLE_PRINTER[] = {
		"tests/object_model/test_bench/model_boards_v.json",
		"tests/object_model/test_bench/model_directories_v.json",
		"tests/object_model/test_bench/model_fans_v.json",
		"tests/object_model/test_bench/model_heat_v.json",
		"tests/object_model/job/model_job_printing_layer_2.json",
		"tests/object_model/test_bench/model_move_vn.json",
		"tests/object_model/test_bench/model_network_v.json",
		"tests/object_model/test_bench/model_sensors_v.json",
		"tests/object_model/test_bench/model_spindles_v.json",
		"tests/object_model/job/model_state_printing.json",
		"tests/object_model/test_bench/model_tools_v.json",
		"tests/object_model/test_bench/model_volumes_v.json",
		"tests/object_model/test_bench/model_all_d99f.json",
		"tests/object_model/rr_filelist/example1.json",
	};

	/** The contents of `path`, or empty if it can't be read */
	std::string readFile(const char* path)
	{
		std::ifstream file(path, std::ios::binary);
		std::stringstream text;
		text << file.rdbuf();
		return text.str();
	}

	/** The field called `name` in `fields`, or nullptr */
	const UI::Xml::Api::Field* findField(const std::vector<UI::Xml::Api::Field>& fields, std::string_view name)
	{
		auto it = std::find_if(fields.begin(), fields.end(), [&](const auto& f) { return f.name == name; });
		return it == fields.end() ? nullptr : &*it;
	}
} // namespace

class XmlUiApi : public UiTestSuite
{
  protected:
	/** Fail, and rewrite the file at `path`, unless it holds `expected` */
	static void expectUpToDate(const char* path, const std::string& expected)
	{
		if (readFile(path) == expected)
		{
			return;
		}
		std::ofstream(path) << expected;
		FAIL() << path << " was out of date and has been rewritten: review the change and commit it";
	}
};

/* Every kind of name is gathered, with its description and type */
TEST_F(XmlUiApi, DescribesEveryKindOfName)
{
	const auto reference = UI::Xml::Api::build();

	// Global data, with list rows and the `index` every row has
	auto jog = std::find_if(reference.sources.begin(),
							reference.sources.end(),
							[](const auto& s) { return findField(s.fields, "source.jog.distance.choices"); });
	ASSERT_NE(jog, reference.sources.end());
	const auto* distances = findField(jog->fields, "source.jog.distance.choices");
	EXPECT_EQ(distances->type, "list");
	EXPECT_NE(findField(distances->rowFields, "row.index"), nullptr);
	EXPECT_NE(findField(distances->rowFields, "row.text"), nullptr);

	// Nested lists: the console presenter's G-codes are a list of a presenter, the object model rows' fields
	EXPECT_NE(findField(reference.omRowFields, "row.value"), nullptr);

	// Every action says what it does
	EXPECT_FALSE(reference.globalActions.empty());
	for (const auto& action : reference.globalActions)
	{
		EXPECT_FALSE(action.description.empty()) << action.name;
	}
	for (const auto& presenter : reference.presenters)
	{
		for (const auto& action : presenter.actions)
		{
			EXPECT_FALSE(action.description.empty()) << presenter.name << ": " << action.name;
		}
	}

	// Presenters know the components that name them
	auto heightmap = std::find_if(
		reference.presenters.begin(), reference.presenters.end(), [](const auto& p) { return p.name == "heightmap"; });
	ASSERT_NE(heightmap, reference.presenters.end());
	EXPECT_FALSE(heightmap->components.empty());

	// Every widget says what it is, and what each attribute does
	EXPECT_FALSE(reference.widgets.empty());
	for (const auto& widget : reference.widgets)
	{
		EXPECT_FALSE(widget.description.empty()) << widget.name;
		for (const auto& attribute : widget.attributes)
		{
			EXPECT_FALSE(attribute.description.empty()) << widget.name << ": " << attribute.name;
		}
	}

	// The theme
	EXPECT_EQ(reference.rootTheme, "base");
	auto card =
		std::find_if(reference.styles.begin(), reference.styles.end(), [](const auto& s) { return s.name == "card"; });
	ASSERT_NE(card, reference.styles.end());
	EXPECT_FALSE(card->definition.empty());
	EXPECT_FALSE(reference.consts.empty());
	EXPECT_NE(std::find(reference.colours.begin(), reference.colours.end(), "primary"), reference.colours.end());
	EXPECT_NE(std::find(reference.fonts.begin(), reference.fonts.end(), "font_header"), reference.fonts.end());
}

/* docs/XML_UI_API.md and docs/XML_UI_THEMES.md match the code, and their pictures the reference images */
TEST_F(XmlUiApi, ReferenceIsUpToDate)
{
	// The printer the views are pictured with: the one the home view screenshots use
	for (const char* file : SAMPLE_PRINTER)
	{
		load_model_data_from_file(file);
	}
	const auto reference = UI::Xml::Api::build();

	// Deliver the events a view causes, then those of the threads it starts (the WiFi scanner posts its networks
	// when its scan, instant in simulation, finishes), so every picture is drawn with everything there
	const auto settle = []
	{
		deliverModelEvents();
		std::this_thread::sleep_for(std::chrono::milliseconds(10));
		deliverModelEvents();
	};
	// The pictures show the release firmware, as the Test preset builds it. A developer build shows more (developer
	// settings, the console's shell), so its pictures differ and aren't compared; its Markdown is the same.
#if DEVELOPER_MODE || DEBUG_BORDERS || ENABLE_CONSOLE_SHELL
	constexpr bool comparePictures = false;
#else
	constexpr bool comparePictures = true;
#endif
	const auto images = UI::Xml::Api::render(reference,
											 settle,
											 [&](const std::string& file)
											 {
												 if (comparePictures)
												 {
													 EXPECT_EQUAL_PICTURE(file.c_str());
												 }
											 });
	EXPECT_FALSE(images.themes.empty());
	EXPECT_FALSE(images.views.empty());

	// Pictures of things that are gone (a changed picture's `_err` is run_tests.py's to clean up)
	const std::set<std::string> drawn(images.files.begin(), images.files.end());
	const std::filesystem::path root = REF_IMGS_PATH;
	for (const auto& entry : std::filesystem::recursive_directory_iterator(root / UI::Xml::Api::IMAGES_DIR))
	{
		const std::string file = std::filesystem::relative(entry.path(), root).generic_string();
		if (comparePictures && entry.is_regular_file() && !file.ends_with("_err.png") && !drawn.contains(file))
		{
			std::filesystem::remove(entry.path());
			ADD_FAILURE() << entry.path().string() << " pictures nothing any more and has been removed: commit that";
		}
	}

	expectUpToDate(REFERENCE_PATH, UI::Xml::Api::toMarkdown(reference, images, IMAGE_ROOT) + "\n");
	expectUpToDate(THEMES_PATH, UI::Xml::Api::toThemesMarkdown(reference, images, IMAGE_ROOT) + "\n");
	expectUpToDate(OBJECT_MODEL_PATH, UI::Xml::Api::toObjectModelMarkdown());
}

/* docs/XML_UI.xsd matches the code; if not, it is rewritten for review */
TEST_F(XmlUiApi, SchemaIsUpToDate)
{
	std::string error;
	const auto lvgl = UI::Xml::Api::readLvglApi(LVGL_API_PATH, error);
	ASSERT_TRUE(lvgl.has_value()) << error;
	expectUpToDate(SCHEMA_PATH, UI::Xml::Api::toXsd(UI::Xml::Api::build(), *lvgl));
}

/* Every name the built-in bundle uses is one the UI provides where it is used */
TEST_F(XmlUiApi, BuiltInBundleUsesOnlyNamesTheUiProvides)
{
	const auto issues = UI::Xml::Api::lint(UI::Xml::Api::build());
	for (const auto& issue : issues)
	{
		ADD_FAILURE() << UI::Xml::Api::toString(issue);
	}
}

/* A global action's name says where to look: `actions.<group>.<action>` is added in `<Group>Actions.cpp` */
TEST_F(XmlUiApi, GlobalActionsAreAddedInTheirGroupsFile)
{
	const auto reference = UI::Xml::Api::build();
	ASSERT_FALSE(reference.globalActions.empty());
	for (const auto& action : reference.globalActions)
	{
		ASSERT_TRUE(action.name.starts_with("actions.")) << action.name;
		const std::string rest = action.name.substr(std::string_view("actions.").size());
		const std::string group = rest.substr(0, rest.find('.'));
		std::string stem = std::filesystem::path(action.file).stem().string();
		std::transform(stem.begin(), stem.end(), stem.begin(), [](unsigned char c) { return std::tolower(c); });
		EXPECT_NE(rest.find('.'), std::string::npos) << action.name << " has no group";
		EXPECT_EQ(stem, group + "actions") << action.name << " is added in " << action.file;
	}
}

/* A data source's names say where to look: `source.<name>.<field>` is published by `<Name>Source.cpp` */
TEST_F(XmlUiApi, DataSourcesAreDefinedInTheirNamesFile)
{
	const auto reference = UI::Xml::Api::build();
	ASSERT_FALSE(reference.sources.empty());
	for (const auto& source : reference.sources)
	{
		std::string stem = std::filesystem::path(source.file).stem().string();
		std::transform(stem.begin(), stem.end(), stem.begin(), [](unsigned char c) { return std::tolower(c); });
		EXPECT_EQ(stem, source.name + "source") << source.name << " is defined in " << source.file;
		for (const auto& field : source.fields)
		{
			EXPECT_TRUE(field.name.starts_with("source." + source.name + ".")) << field.name;
		}
	}
}

/* A user bundle's mistakes are found, each where it is made */
TEST_F(XmlUiApi, LintFindsNamesTheUiDoesNotProvide)
{
	namespace fs = std::filesystem;
	const fs::path userDir = fs::temp_directory_path() / fmt::format("duetscreen-xml-ui-api-{:d}", getpid());
	fs::remove_all(userDir);
	fs::create_directories(userDir / "test" / "components");
	fs::create_directories(userDir / "test" / "widgets");
	std::ofstream(userDir / "test" / "manifest.json")
		<< R"({"id": "test", "ui_api": "1.0", "components": ["components/*.xml"], "widgets": ["widgets/*.json"]})";

	// A screen, nothing uses it, so it is a view of its own, with the heightmap presenter. Constants (a number, quoted
	// text, a translation key) bind where a name is expected.
	std::ofstream(userDir / "test" / "components" / "lint_screen.xml") << R"(<component presenter="heightmap">
	<view extends="lv_obj">
		<lv_label bind_text="presenter.no_such_subject"/>
		<style name="no_such_style"/>
		<ds_button translation_tag="tr.no.such.key">
			<action name="presenter.no.such_action"/>
			<action name="presenter.heightmap.mode" trigger="clickd"/>
		</ds_button>
		<ds_list list="om.fans" item="lint_fan"/>
		<lint_dialog open="presenter.no_such_open"/>
		<no_such_widget/>
		<lv_obj style_radius="#no_such_const" style_pad_all="#pad"/>
		<bind_flag_if cond="source.machine.printing and no_such_operand" flag="hidden"/>
		<ds_list list="om.fans" key="row.numbr" value="2" item="lint_plain"/>
		<ds_view name="catalogue" view="lint_catalogue" presenter="customise" shown="true"/>
		<ds_list list="om.fans" key="row.index" value="2" item="lint_plain"/>
		<lv_label translation_tag="fan.max"/>
		<lv_label bind_text="om.fans[0].name|default:fine_tune.fan"/>
		<ds_button><action name="heightmap.mode"/></ds_button>
		<lv_bar bind_value="40"/>
		<lv_label bind_text="'Any text'"/>
		<lv_label bind_text="tr.fan.title"/>
		<lv_label bind_text="tr.no.such.title"/>
		<ds_list list="om.fans" item="lint_fan_speed" item.speed="row.rpmz" item.flex_grow="1"/>
	</view>
</component>)";

	// A list item given a prop by its list (`item.speed`): the name is checked in the item's row
	std::ofstream(userDir / "test" / "components" / "lint_fan_speed.xml") << R"(<component>
	<api><prop name="speed" type="string" default="0"/></api>
	<view extends="lv_obj">
		<lv_label bind_text="$speed"/>
	</view>
</component>)";

	// A view with the customise presenter, whose catalogue's rows each have a list of widgets
	std::ofstream(userDir / "test" / "components" / "lint_catalogue.xml") << R"(<component>
	<view extends="lv_obj">
		<ds_list list="presenter.catalogue" key="row.widgets" value="2" item="lint_plain"/>
	</view>
</component>)";

	// An item using no names, for the keyed lists
	std::ofstream(userDir / "test" / "components" / "lint_plain.xml") << R"(<component>
	<view extends="lv_obj"/>
</component>)";

	// A list item: its row's names are `row.*`; a name without a prefix is wrong, with a suggestion if it can be found
	std::ofstream(userDir / "test" / "components" / "lint_fan.xml") << R"(<component>
	<view extends="lv_obj">
		<lv_label bind_text="row.rpm"/>
		<lv_label bind_text="row.rpmx"/>
		<ds_button><action name="actions.gcode.send" arg="M106 P{row.index} S{event.value} X{nothing}"/></ds_button>
		<lv_label bind_text="rpm"/>
	</view>
</component>)";

	// A component with a prop: the value given where it is used is checked there
	std::ofstream(userDir / "test" / "components" / "lint_dialog.xml") << R"(<component>
	<api><prop name="open" type="string"/></api>
	<view extends="ds_dialog" bind_open="$open">
		<lv_label bind_text="$missing_prop"/>
	</view>
</component>)";

	// A placed widget: it can use its shape, and it is checked with each option of its choice settings, which here
	// make a font's name, one of them wrong
	std::ofstream(userDir / "test" / "components" / "lint_sized.xml") << R"(<component>
	<api><prop name="size" type="string" default="normal"/></api>
	<view extends="lv_obj">
		<lv_label style_text_font="font_${size}"><bind_flag_if cond="size.portrait" flag="hidden"/></lv_label>
	</view>
</component>)";
	// A widget as wide as what it shows mustn't hide what it shows by its shape
	std::ofstream(userDir / "test" / "components" / "lint_shrink.xml") << R"(<component>
	<view extends="lv_obj" width="content">
		<lv_label text="Long"><bind_flag_if cond="size.portrait" flag="hidden"/></lv_label>
	</view>
</component>)";

	// A ds_fit's names are for what is inside it, and the parts it must fit must be there. A component used inside it
	// names a part as it is used; what its own actions are called (`$action`) is no part, and no prop of the ds_fit's.
	// A list's items are inside it too, each naming its parts (`cell`). `room` is the room it is shown in, no part
	std::ofstream(userDir / "test" / "components" / "lint_fit.xml") << R"(<component>
	<view extends="lv_obj">
		<ds_fit name="fit" arrangements="wide narrow" must_fit="row.x fit choice cell.x room.y nowhere">
			<lv_obj name="row"><bind_flag_if cond="fit.narrow" flag="hidden"/></lv_obj>
			<option_button name="choice" action="actions.gcode.send" arg="G28"/>
			<lv_label text="Ok"><bind_flag_if cond="fit.tiny" flag="hidden"/></lv_label>
			<ds_list list="om.fans" item="lint_fit_item"/>
		</ds_fit>
		<lv_label text="After"><bind_flag_if cond="fit.wide" flag="hidden"/></lv_label>
	</view>
</component>)";
	std::ofstream(userDir / "test" / "components" / "lint_fit_item.xml") << R"(<component>
	<view extends="lv_obj">
		<lv_obj name="cell"/>
	</view>
</component>)";
	std::ofstream(userDir / "test" / "widgets" / "lint_shrink.json")
		<< R"({"component": "lint_shrink", "slots": ["dashboard"]})";
	std::ofstream(userDir / "test" / "widgets" / "lint_sized.json")
		<< R"({"component": "lint_sized", "slots": ["dashboard"],
		"settings": [{"name": "size", "kind": "choice", "default": "normal",
					  "options": [{"value": "normal", "title": "Normal"}, {"value": "giant", "title": "Giant"}]}]})";

	UI::Xml::deinit();
	UI::Xml::init(UI::Xml::Paths{.builtin = "assets/ui", .user = userDir});
	const auto issues = UI::Xml::Api::lint(UI::Xml::Api::build());
	fs::remove_all(userDir);

	std::vector<std::string> found;
	for (const auto& issue : issues)
	{
		if (issue.file.find("lint_") != std::string::npos)
		{
			found.push_back(fmt::format(
				"{:s}:{:d}: {:s}", std::filesystem::path(issue.file).filename().string(), issue.line, issue.message));
		}
	}
	const std::vector<std::string> expected = {
		"lint_catalogue.xml:3: `row.widgets` is a list, so it can't be a key (in lint_screen › lint_catalogue)",
		"lint_dialog.xml:3: no subject `presenter.no_such_open` (in lint_screen › lint_dialog)",
		"lint_dialog.xml:4: no prop `missing_prop` (in lint_screen › lint_dialog)",
		"lint_fan.xml:4: no subject `row.rpmx` (in lint_screen › lint_fan)",
		"lint_fan.xml:5: `nothing`: names are written with where they come from (row., parent., presenter., size., "
		"fit., source., om.) (in lint_screen › lint_fan)",
		"lint_fan.xml:6: `rpm`: names are written with where they come from (row., parent., presenter., size., "
		"fit., source., om.); here, `row.rpm` (in lint_screen › lint_fan)",
		"lint_fan_speed.xml:4: no subject `row.rpmz` (in lint_screen › lint_fan_speed)",
		"lint_fit.xml:3: must_fit: nothing inside it is called `nowhere` (in lint_fit)",
		"lint_fit.xml:6: no subject `fit.tiny` (in lint_fit)",
		"lint_fit.xml:9: no subject `fit.wide` (in lint_fit)",
		"lint_screen.xml:3: no subject `presenter.no_such_subject` (in lint_screen)",
		"lint_screen.xml:4: no style `no_such_style` (in lint_screen)",
		"lint_screen.xml:5: no translation `tr.no.such.key` (in lint_screen)",
		"lint_screen.xml:6: no action `presenter.no.such_action` (in lint_screen)",
		"lint_screen.xml:7: no trigger `clickd` (in lint_screen)",
		"lint_screen.xml:11: <no_such_widget> is no widget, component or binding (in lint_screen)",
		"lint_screen.xml:12: no const or colour `#no_such_const` (in lint_screen)",
		"lint_screen.xml:13: `no_such_operand`: names are written with where they come from (row., parent., "
		"presenter., size., fit., source., om.) (in lint_screen)",
		"lint_screen.xml:14: rows of `om.fans` have no field `row.numbr` (in lint_screen)",
		"lint_screen.xml:17: `fan.max`: translation keys are written `tr.<key>` (in lint_screen)",
		"lint_screen.xml:18: `fine_tune.fan`: translation keys are written `tr.<key>` (in lint_screen)",
		"lint_screen.xml:19: `heightmap.mode`: actions are written `presenter.<action>` or `actions.<group>.<action>` "
		"(in lint_screen)",
		"lint_screen.xml:23: no translation `tr.no.such.title` (in lint_screen)",
		"lint_shrink.xml:3: `size.portrait` in a view whose root is `content` wide: its size follows what it shows, so "
		"it can't decide what it shows; size the root by where it is (in widget lint_shrink › lint_shrink)",
		"lint_sized.xml:4: no font `font_giant` (in widget lint_sized › lint_sized)",
	};
	EXPECT_EQ(found, expected) << fmt::format("{}", fmt::join(found, "\n"));
}

/* Object model names are checked against the schema: absolute ones, including those indexed by a subject, and inside
 * an object model list, names relative to the item, looked up innermost item first */
TEST_F(XmlUiApi, LintChecksObjectModelNames)
{
	namespace fs = std::filesystem;
	const fs::path userDir = fs::temp_directory_path() / fmt::format("duetscreen-xml-ui-om-{:d}", getpid());
	fs::remove_all(userDir);
	fs::create_directories(userDir / "test" / "components");
	std::ofstream(userDir / "test" / "manifest.json")
		<< R"({"id": "test", "ui_api": "1.0", "components": ["components/*.xml"]})";

	std::ofstream(userDir / "test" / "components" / "lint_om_screen.xml") << R"(<component>
	<view extends="lv_obj">
		<lv_label bind_text="om.heat.heaters[1].current|fixed:1"/>
		<lv_label bind_text="om.heat.heaters[1].curent"/>
		<lv_label bind_text="om.heat.heaters[1].current|nonsense"/>
		<lv_label bind_text="om.heat.heaters[{no_such_index}].current"/>
		<bind_flag_if cond="om.state.currentTool|int lt 0 or om.state.curentTool|int lt 0" flag="hidden"/>
		<ds_list list="om.heat.heaters[1].current" item="lint_om_tool"/>
		<ds_list list="om.tools" item="lint_om_tool"/>
		<lv_label bind_text="om.heat.heaters[{om.state.currentTool}].currnt"/>
	</view>
</component>)";

	// A tool: its fields, its heaters as a list, and in a heater row, the tool's `active` by the row's index; the
	// heater row's own `row.active` is the heater number's, which has none
	std::ofstream(userDir / "test" / "components" / "lint_om_tool.xml") << R"(<component>
	<view extends="lv_obj">
		<lv_label bind_text="row.name"/>
		<lv_label bind_text="row.nme"/>
		<ds_list list="row.heaters" item="lint_om_tool_heater"/>
	</view>
</component>)";
	std::ofstream(userDir / "test" / "components" / "lint_om_tool_heater.xml") << R"(<component>
	<view extends="lv_obj">
		<lv_label bind_text="row.value|int"/>
		<lv_label bind_text="parent.active[{row.index}]"/>
		<lv_label bind_text="om.heat.heaters[{row.value}].state|translate:tr.temperature.status"/>
		<lv_label bind_text="row.active[{row.index}]"/>
	</view>
</component>)";

	UI::Xml::deinit();
	UI::Xml::init(UI::Xml::Paths{.builtin = "assets/ui", .user = userDir});
	const auto issues = UI::Xml::Api::lint(UI::Xml::Api::build());
	fs::remove_all(userDir);

	std::vector<std::string> found;
	for (const auto& issue : issues)
	{
		if (issue.file.find("lint_om") != std::string::npos)
		{
			found.push_back(fmt::format(
				"{:s}:{:d}: {:s}", std::filesystem::path(issue.file).filename().string(), issue.line, issue.message));
		}
	}
	const std::vector<std::string> expected = {
		"lint_om_screen.xml:4: no subject `om.heat.heaters[1].curent` (in lint_om_screen)",
		"lint_om_screen.xml:5: `om.heat.heaters[1].current|nonsense`: no converter `nonsense` (in lint_om_screen)",
		"lint_om_screen.xml:6: `no_such_index`: names are written with where they come from (row., parent., "
		"presenter., size., fit., source., om.) (in lint_om_screen)",
		"lint_om_screen.xml:7: no subject `om.state.curentTool|int` (in lint_om_screen)",
		"lint_om_screen.xml:8: no list `om.heat.heaters[1].current` (in lint_om_screen)",
		"lint_om_screen.xml:10: no subject `om.heat.heaters[{om.state.currentTool}].currnt` (in lint_om_screen)",
		"lint_om_tool.xml:4: no subject `row.nme` (in lint_om_screen › lint_om_tool)",
		"lint_om_tool_heater.xml:6: no subject `row.active[{row.index}]` (in lint_om_screen › lint_om_tool › "
		"lint_om_tool_heater)",
	};
	EXPECT_EQ(found, expected) << fmt::format("{}", fmt::join(found, "\n"));
}
