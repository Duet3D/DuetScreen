/*
 * ToolSource.cpp
 */

#include "ToolSource.h"
#include "Debug.h"
#include "PrinterModel.h"
#include "UI/Core/Model.h"
#include "i18n/i18n.h"
#include <algorithm>
#include <fmt/format.h>
#include <vector>

namespace UI::Xml
{
	void ToolTileRow::fields(FieldVisitor& f)
	{
		f.field("number", number, "The tool's number (actions.tool.show); -1 for a bed's or chamber's heater");
		f.field("heater", heater, "A bed's or chamber's heater's number; -1 for a tool");
		f.field("label", label, "E.g. \"T0\"; a heater's name, e.g. \"Bed\" or \"Chamber 1\"");
		f.field("name", name, "A tool's name, else e.g. \"Tool 0\"; empty for a heater");
		f.field(
			"state", state, "\"active\", \"standby\", \"off\" or \"fault\": its heaters' state, any fault marking it");
		f.field("state_text", stateText, "Its state in words, e.g. \"Standby\"");
		f.field("in_use", inUse, "1 if it is the tool in use");
		f.field("shown", shown, "1 if it is the tool shown in detail");
	}

	ToolSource::ToolSource()
		: DataSource("tool")
	{
	}

	void ToolSource::fields(FieldVisitor& f)
	{
		f.field("current.shown", m_currentShown, "1 if there is a current tool with heaters, else 0");
		f.field("current.label", m_currentLabel, "The current tool, e.g. \"T0:\", or empty if it has no heaters");
		f.field("current.heaters",
				m_currentHeaters,
				"The current tool's heaters' current and target temperatures, e.g. \" 210°C/215°C 60°C/60°C\"");
		f.field("current.fault", m_currentFault, "1 if any of the current tool's heaters has a fault, else 0");
		f.field("shown",
				m_shown,
				"The tool the dashboard's tools widget shows in detail: the one picked (actions.tool.show), else the "
				"tool in use, else the first; -1 for none");
		f.field("following", m_following, "1 while the tool shown follows the tool in use, 0 once one is picked");
		f.field("dialog_open", m_dialogOpen, "1 while the shared tool dialog is open (actions.tool.open_tile)");
		f.field("dialog_tool", m_dialogTool, "The tool the tool dialog shows, or -1 for none");
		f.field("dialog_title", m_dialogTitle, "The tool dialog's title: the tool's name, e.g. \"Tool 0\"");
		f.field("heater_dialog_open",
				m_heaterDialogOpen,
				"1 while the shared dialog of a bed's or chamber's heater is open (actions.tool.open_tile)");
		f.field("heater_dialog", m_heaterDialog, "The heater that dialog shows, or -1 for none");
		f.list("tiles",
			   m_tiles,
			   "A tile per tool, for the tools widget's summary (actions.tool.show); a tile's heaters are its tool's, "
			   "om.tools[{row.number}].heaters");
		f.list("overview",
			   m_overview,
			   "A tile per tool, then per bed's and chamber's heater (a row's `heater`), each opening its full "
			   "control (actions.tool.open_tile with its row.index)");
	}

	void ToolSource::onInit()
	{
		watchObjectModel({"tools", "heat", "state.currentTool", "sensors.analog"});
	}

	void ToolSource::update()
	{
		ZoneScoped;
		MODEL_LOCK();
		showCurrentTool();
		showTools();
	}

	void ToolSource::clear()
	{
		MODEL_LOCK();
		showCurrentTool();
		showTools();
	}

	void ToolSource::show(std::optional<size_t> number)
	{
		MODEL_LOCK();
		// Picking the tool in use is following it again
		m_picked = number != PrinterModel::currentTool() ? number : std::nullopt;
		showTools();
	}

	void ToolSource::openTile(size_t index)
	{
		MODEL_LOCK();
		if (index >= m_overview.size())
		{
			return;
		}
		const ToolTileRow& row = m_overview.row(index);
		if (const int32_t heater = row.heater.get(); heater >= 0)
		{
			openHeater(static_cast<size_t>(heater));
		}
		else if (const int32_t number = row.number.get(); number >= 0)
		{
			openTool(static_cast<size_t>(number));
		}
	}

	void ToolSource::openTool(size_t number)
	{
		const OM::Node& tool = PrinterModel::root()["tools"][number];
		if (!tool.exists())
		{
			return;
		}
		const std::string_view name = tool["name"].text();
		m_dialogTitle.set(name.empty() ? _("temperature.default_tool_name", number) : std::string(name));
		m_dialogTool.set(static_cast<int32_t>(number));
		m_dialogOpen.set(1);
	}

	void ToolSource::openHeater(size_t heater)
	{
		m_heaterDialog.set(static_cast<int32_t>(heater));
		m_heaterDialogOpen.set(1);
	}

	void ToolSource::showTools()
	{
		const OM::Node& tools = PrinterModel::root()["tools"];
		// A picked tool is shown while it exists; else the tool in use, else the first
		if (m_picked && !tools[*m_picked].exists())
		{
			m_picked.reset();
		}
		const auto current = PrinterModel::currentTool();
		std::optional<size_t> shown = m_picked ? m_picked : current;
		std::vector<size_t> numbers;
		for (size_t number = 0; number < tools.size(); ++number)
		{
			const OM::Node& tool = tools[number];
			if (!tool.exists())
			{
				continue;
			}
			numbers.push_back(number);
		}
		if (!shown && !numbers.empty())
		{
			shown = numbers.front();
		}
		m_shown.set(shown ? static_cast<int32_t>(*shown) : -1);
		m_following.set(m_picked ? 0 : 1);
		m_tiles.sync(numbers.size(), [&](ToolTileRow& row, size_t i) { fillTool(row, numbers[i], shown); });
		showOverview(numbers, shown);
	}

	void ToolSource::fillTool(ToolTileRow& row, size_t number, std::optional<size_t> shown)
	{
		const OM::Node& tool = PrinterModel::tool(number);
		const std::string_view name = tool["name"].text();
		row.number.set(static_cast<int32_t>(number));
		row.heater.set(-1);
		row.label.set(fmt::format("T{:d}", number));
		row.name.set(name.empty() ? _("temperature.default_tool_name", number) : std::string(name));
		row.inUse.set(PrinterModel::currentTool() == number ? 1 : 0);
		row.shown.set(shown == number ? 1 : 0);
		// Any fault marks the tool; else its state, as its heaters follow it
		std::string state(tool["state"].text());
		const OM::Node& heaters = tool["heaters"];
		for (size_t slot = 0; slot < heaters.size(); ++slot)
		{
			if (const auto heater = PrinterModel::toolHeater(number, slot);
				heater && PrinterModel::heaterState(*heater) == "fault")
			{
				state = "fault";
			}
		}
		if (state.empty())
		{
			state = "off";
		}
		row.state.set(state);
		row.stateText.set(_("temperature.status." + state));
	}

	void ToolSource::showOverview(const std::vector<size_t>& tools, std::optional<size_t> shown)
	{
		// The beds' and chambers' heaters, each named for its sensor, else for what it heats: "Bed 0", "Chamber 1"
		struct Heated
		{
			size_t heater;
			std::string name;
		};
		std::vector<Heated> heated;
		const auto add = [&](const std::vector<PrinterModel::HeatedPlace>& places, const char* nameKey)
		{
			for (const auto& place : places)
			{
				const int64_t sensor = PrinterModel::heater(place.heater)["sensor"].integer(-1);
				const std::string_view name =
					sensor >= 0 ? PrinterModel::root()["sensors"]["analog"][static_cast<size_t>(sensor)]["name"].text()
								: "";
				heated.push_back({place.heater, name.empty() ? _(nameKey, place.number) : std::string(name)});
			}
		};
		add(PrinterModel::beds(), "temperature.bed_number");
		add(PrinterModel::chambers(), "temperature.chamber_number");
		m_overview.sync(tools.size() + heated.size(),
						[&](ToolTileRow& row, size_t i)
						{
							if (i < tools.size())
							{
								fillTool(row, tools[i], shown);
								return;
							}
							const Heated& place = heated[i - tools.size()];
							const std::string state = PrinterModel::heaterState(place.heater);
							row.number.set(-1);
							row.heater.set(static_cast<int32_t>(place.heater));
							row.label.set(place.name);
							row.name.set("");
							row.inUse.set(0);
							row.shown.set(0);
							row.state.set(state);
							row.stateText.set(_("temperature.status." + state));
						});
	}

	void ToolSource::showCurrentTool()
	{
		const auto current = PrinterModel::currentTool();
		const OM::Node& heaterNumbers = current ? PrinterModel::tool(*current)["heaters"] : OM::Node::missing();
		if (heaterNumbers.size() == 0)
		{
			m_currentShown.set(0);
			m_currentLabel.set("");
			m_currentHeaters.set("");
			m_currentFault.set(0);
			return;
		}
		std::string heaters;
		bool fault = false;
		for (size_t slot = 0; slot < heaterNumbers.size(); ++slot)
		{
			if (const auto number = PrinterModel::toolHeater(*current, slot))
			{
				heaters += fmt::format(" {:g}°C/{:d}°C",
									   static_cast<float>(PrinterModel::heater(*number)["current"].number()),
									   PrinterModel::heaterTarget(*number));
				fault |= PrinterModel::heaterState(*number) == "fault";
			}
		}
		m_currentShown.set(1);
		m_currentLabel.set(fmt::format("T{:d}:", *current));
		m_currentHeaters.set(heaters);
		m_currentFault.set(fault ? 1 : 0);
	}
} // namespace UI::Xml
