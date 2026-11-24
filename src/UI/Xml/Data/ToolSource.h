/*
 * ToolSource.h
 *
 * Publishes a summary of the current tool, as the status bar shows it: its heaters' temperatures in one line, and
 * whether one has a fault; and, for the tools lists (tools_overview.xml), the tool shown in detail a tile per tool and per bed's or chamber's heater,
 * and which tool or bed's or chamber's heater the shared dialogs show (modals/tool_dialogs.xml). The tool shown follows
 * the tool in use until someone picks another (actions.tool.show). The tools themselves are the
 * object model's, `om.tools`.
 *
 * The names it publishes are declared in fields(), and listed in the UI API reference (docs/XML_UI_API.md).
 */

#pragma once

#include "DataSource.h"
#include "UI/Xml/Binding/List.h"
#include "UI/Xml/Binding/Subjects.h"
#include <optional>

namespace UI::Xml
{
	/** One tool, or one bed's or chamber's heater, as a tile (dashboard_tool_tile.xml) */
	class ToolTileRow : public Row
	{
	  public:
		/** Declare the row's fields */
		void fields(FieldVisitor& f) override;

		IntSubject number{-1};		// The tool's number; -1 for a heater's tile
		IntSubject heater{-1};		// A bed's or chamber's heater's number; -1 for a tool's tile
		StringSubject<64> label;	// E.g. "T0"; a heater's name, e.g. "Bed" or "Chamber 1"
		StringSubject<64> name;		// A tool's name, else "Tool 0"; empty for a heater
		StringSubject<16> state;	// "active", "standby", "off" or "fault": its heaters' (any fault marks it)
		StringSubject<32> stateText; // `state` in words, e.g. "Standby"
		IntSubject inUse;			// 1 if it is the tool in use
		IntSubject shown;			// 1 if it is the tool shown in detail
	};

	/** Publishes `source.tool.*` */
	class ToolSource : public DataSource
	{
	  public:
		/** Create the source. Nothing is published until DataSources::start(). */
		ToolSource();

		/** Declare the current tool's summary */
		void fields(FieldVisitor& f) override;

		/** Show the current tool again */
		void update() override;

		/** Show no current tool */
		void clear() override;

		/** Show tool `number` in detail; the tool in use, or nullopt, follows the tool in use again */
		void show(std::optional<size_t> number);

		/**
		 * Open the full control of the tile `index` of `overview` in its shared dialog (modals/tool_dialogs.xml): a
		 * tool's card, or a bed's or chamber's heater's row
		 */
		void openTile(size_t index);

	  protected:
		/** Follow the tools, their heaters, the current tool and the sensors' names */
		void onInit() override;

	  private:
		/** Show the current tool's heaters, as the status bar does (the model lock held) */
		void showCurrentTool();

		/** Show the tool shown in detail and the tiles (the model lock held) */
		void showTools();

		/** Fill `row` as tool `number`'s tile, `shown` the tool shown in detail (the model lock held) */
		static void fillTool(ToolTileRow& row, size_t number, std::optional<size_t> shown);

		/** Show a tile per tool, then per bed's and chamber's heater (the model lock held) */
		void showOverview(const std::vector<size_t>& tools, std::optional<size_t> shown);

		/** Open the shared tool dialog for tool `number`, if there is one (the model lock held) */
		void openTool(size_t number);

		/** Open the shared dialog of a bed's or chamber's heater, numbered `heater` */
		void openHeater(size_t heater);

		IntSubject m_currentShown;			 // 1 if there is a current tool with heaters
		StringSubject<16> m_currentLabel;	 // e.g. "T0:"
		StringSubject<96> m_currentHeaters; // e.g. " 210°C/215°C 60°C/60°C"
		IntSubject m_currentFault;			 // 1 if one of its heaters has a fault

		std::optional<size_t> m_picked;	 // The tool picked to show; nullopt to follow the tool in use
		IntSubject m_shown{-1};			 // `shown`: the tool shown in detail, or -1 for none
		IntSubject m_following{1};		 // `following`: 1 while the tool shown is the tool in use, followed
		IntSubject m_dialogOpen;			 // `dialog_open`: 1 while the tool dialog is open
		IntSubject m_dialogTool{-1};		 // `dialog_tool`: the tool it shows
		StringSubject<64> m_dialogTitle;	 // `dialog_title`: its name
		IntSubject m_heaterDialogOpen;		 // `heater_dialog_open`: 1 while the heater dialog is open
		IntSubject m_heaterDialog{-1};		 // `heater_dialog`: the heater it shows
		List<ToolTileRow> m_tiles;		 // `tiles`
		List<ToolTileRow> m_overview;	 // `overview`: the tools' tiles, then the beds' and chambers'
	};
} // namespace UI::Xml
