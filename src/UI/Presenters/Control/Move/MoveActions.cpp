/*
 * MoveActions.cpp
 */

#include "MoveActions.h"
#include "Debug.h"
#include "Storage.h"
#include "UI/Core/Model.h"
#include "UI/Xml/Data/AxesSource.h"
#include "UI/Xml/Data/DataSources.h"
#include "UI/Xml/Data/JogSource.h"
#include "UI/Xml/Data/PrinterModel.h"
#include "UI/Xml/Data/SettingsSource.h"
#include "UI/Xml/Dialogs/Prompts.h"
#include "UI/Xml/Runtime/Services.h"
#include "UI/Xml/View/Actions.h"
#include "i18n/i18n.h"
#include "utils/StorageHelper.h"
#include "utils/UnitSystem.h"
#include <charconv>
#include <fmt/format.h>
#include <string>
#include <string_view>
#include <vector>

namespace UI::MoveActions
{
	namespace
	{
		/**
		 * The axis letter an action is about: its row of `source.axes.all` or `others`; the chosen other axis if its
		 * `arg` starts with `other`; else its `arg`'s first character
		 */
		char axisOf(const Xml::ActionArgs& args)
		{
			if (const auto* row = args.row<Xml::AxisRow>())
			{
				const auto letter = row->letter.get();
				return letter.empty() ? '\0' : letter.front();
			}
			if (args.arg.starts_with("other"))
			{
				return Xml::AxesSource::chosenAxis().value_or('\0');
			}
			return args.arg.empty() ? '\0' : args.arg.front();
		}

		/** Whether the printer has an axis called `letter` */
		bool hasAxis(char letter)
		{
			MODEL_LOCK();
			return Xml::PrinterModel::axis(letter).exists();
		}

		/** Home the axis called `letter` */
		void home(char letter)
		{
			if (hasAxis(letter))
			{
				Xml::Services::sendGcode(fmt::format("G28 {:s}\n", Xml::PrinterModel::axisGcode(letter)));
			}
		}

		/**
		 * Whether a jog of `actions.move.jog` of the axis called `letter` goes the positive way: its `arg` ends with
		 * the arrow pressed, `forward` (pointing up, or right for X) or `backward`, which jog the other way while the
		 * axis' arrows are swapped, or else with the way itself, `+` or `-`
		 */
		bool jogsPositive(std::string_view arg, char letter)
		{
			if (arg.ends_with("forward"))
			{
				return !Xml::AxesSource::reversed(letter);
			}
			if (arg.ends_with("backward"))
			{
				return Xml::AxesSource::reversed(letter);
			}
			return !arg.ends_with('-');
		}

		/** Jog the axis called `letter` by the chosen distance at the chosen speed, the `positive` way or back */
		void jog(char letter, bool positive)
		{
			const auto distance = Xml::JogSource::distance();
			const auto feedrate = Xml::JogSource::feedrateGcode();
			if (!distance || !feedrate || !hasAxis(letter))
			{
				return;
			}
			// M120/M121 keep the printer's movement mode as it was
			Xml::Services::sendGcode(
				fmt::format("M120\nG91\nG1 {:s}{:g} F{:g}\nM121\n",
							Xml::PrinterModel::axisGcode(letter),
							Units::convertDisplayedDistanceToDuetUnits((positive ? 1.0f : -1.0f) * *distance),
							*feedrate));
		}

		/** Whether the printer is a delta, whose towers home together rather than one axis at a time */
		bool isDelta()
		{
			MODEL_LOCK();
			return Xml::PrinterModel::root()["move"]["kinematics"]["name"].text() == "delta";
		}

		/**
		 * The question asked before homing the axis called `letter`, which homes it if agreed
		 * @param asker The widget asking, which the question goes with; nullptr for none
		 */
		Xml::Prompts::QuestionRequest homeQuestion(char letter, lv_obj_t* asker = nullptr)
		{
			return {.title = _("move.home_generic_confirm.title", letter),
					.text = _("move.home_generic_confirm.text", letter),
					.onYes = [letter]() { home(letter); },
					.asker = asker};
		}

		/**
		 * The question asked before homing every axis (G28), which homes them if agreed
		 * @param asker The widget asking, which the question goes with; nullptr for none
		 */
		Xml::Prompts::QuestionRequest homeAllQuestion(lv_obj_t* asker = nullptr)
		{
			return {.title = _("move.home_all_confirm.title"),
					.text = _("move.home_all_confirm.text"),
					.onYes = []() { Xml::Services::sendGcode("G28"); },
					.asker = asker};
		}

		/**
		 * The axis whose motors `actions.move.disable_motors` turns off: its row's, the chosen other axis', or the one
		 * its `arg` names by its letter alone; '\0', every motor, for any other `arg` (none, `all`, `XY`, …) or a
		 * letter the printer has no axis called
		 */
		char motorsAxisOf(const Xml::ActionArgs& args)
		{
			const bool oneAxis =
				args.row<Xml::AxisRow>() != nullptr || args.arg.starts_with("other") || args.arg.size() == 1;
			const char letter = oneAxis ? axisOf(args) : '\0';
			return letter != '\0' && hasAxis(letter) ? letter : '\0';
		}

		/**
		 * The question asked before disabling the motors of the axis called `letter` (M18 X), or all of them (M18) if
		 * it is '\0', which disables them if agreed
		 * @param asker The widget asking, which the question goes with; nullptr for none
		 */
		Xml::Prompts::QuestionRequest disableMotorsQuestion(char letter, lv_obj_t* asker = nullptr)
		{
			if (letter == '\0')
			{
				return {.title = _("move.disable_motors_confirm.title"),
						.text = _("move.disable_motors_confirm.text"),
						.onYes = []() { Xml::Services::sendGcode("M18"); },
						.asker = asker};
			}
			return {.title = _("move.disable_axis_motors_confirm.title", letter),
					.text = _("move.disable_axis_motors_confirm.text", letter),
					.onYes =
						[letter]()
					{
						if (hasAxis(letter))
						{
							Xml::Services::sendGcode(fmt::format("M18 {:s}\n", Xml::PrinterModel::axisGcode(letter)));
						}
					},
					.asker = asker};
		}

		/** A number pad's button, `title`, doing what `question` asks about, asked first as the pad's next step */
		Xml::Prompts::NumberAction padAction(std::string title, Xml::Prompts::QuestionRequest question)
		{
			return {.title = std::move(title),
					.confirmTitle = std::move(question.title),
					.confirmText = std::move(question.text),
					.onChoose = std::move(question.onYes)};
		}

		/**
		 * Ask for a position for the axis called `letter`, and move there at the chosen jog speed. Homing the axis
		 * (on a delta, every axis: its towers home together) and turning its motors off are offered too; until the
		 * axis can move (homed, or moves before homing allowed), only they can be done.
		 * @param asker The widget asking, which the prompt goes with; nullptr for none
		 */
		void askPosition(char letter, lv_obj_t* asker)
		{
			const auto feedrate = Xml::JogSource::feedrateGcode();
			const bool machine = StorageHelper::getData(ID_MOVE_MACHINE_POSITION_MODE);
			const bool delta = isDelta();
			std::vector<Xml::Prompts::NumberAction> actions;
			actions.push_back(delta ? padAction(_("move.home_all"), homeAllQuestion())
									: padAction(_("move.axis_home", std::string(1, letter)), homeQuestion(letter)));
			actions.push_back(padAction(_("move.axis_motors_off", letter), disableMotorsQuestion(letter)));
			Xml::Prompts::NumberRequest request;
			{
				MODEL_LOCK();
				const OM::Node& axis = Xml::PrinterModel::axis(letter);
				if (!axis.exists() || !feedrate)
				{
					return;
				}
				const auto position = static_cast<float>(axis[machine ? "machinePosition" : "userPosition"].number());
				const bool movable = axis["homed"].boolean() || !Xml::PrinterModel::noMovesBeforeHoming();
				request = {.header = _("move.set_position", letter),
						   .min = static_cast<float>(axis["min"].number()),
						   .max = static_cast<float>(axis["max"].number()),
						   .value = Units::convertDistanceToCurrentDisplayedUnit(position),
						   .actions = std::move(actions),
						   .blocked = movable ? std::string()
									  : delta ? _("move.home_all_first")
											  : _("move.home_first", letter),
						   .onConfirm =
							   [letter, machine, feedrate](float value)
						   {
							   Xml::Services::sendGcode(fmt::format("M120\nG90\n{:s}G1 {:s}{:g} F{:g}\nM121\n",
																	machine ? "G53 " : "",
																	Xml::PrinterModel::axisGcode(letter),
																	Units::convertDisplayedDistanceToDuetUnits(value),
																	*feedrate));
						   },
						   .asker = asker};
			}
			Xml::Prompts::askNumber(std::move(request));
		}

		/** The G-code that selects workplace `number`, 1-9: G54 to G59, then G59.1 to G59.3 */
		std::string workplaceGcode(int number)
		{
			return number <= 6 ? fmt::format("G{:d}", 53 + number) : fmt::format("G59.{:d}", number - 6);
		}

		/**
		 * The current position as work zero, in the workplace in use, for the axes `letters` (G10 L20): the workplace
		 * offsets change, so the position becomes 0
		 */
		void setWorkZero(const std::string& letters)
		{
			std::string axes;
			int workplace = 1;
			{
				MODEL_LOCK();
				workplace = static_cast<int>(Xml::PrinterModel::root()["move"]["workplaceNumber"].number()) + 1;
				for (const char letter : letters)
				{
					if (Xml::PrinterModel::axis(letter).exists())
					{
						axes += fmt::format(" {:s}0", Xml::PrinterModel::axisGcode(letter));
					}
				}
			}
			if (!axes.empty())
			{
				Xml::Services::sendGcode(fmt::format("G10 L20 P{:d}{:s}\n", workplace, axes));
			}
		}

		/** `actions.move.zero` */
		void zeroAction(const Xml::ActionArgs& args)
		{
			std::string letters;
			if (args.arg == "all")
			{
				MODEL_LOCK();
				for (const size_t number : Xml::PrinterModel::visibleAxes())
				{
					const std::string_view letter = Xml::PrinterModel::root()["move"]["axes"][number]["letter"].text();
					if (!letter.empty())
					{
						letters += letter.front();
					}
				}
			}
			else if (const char letter = axisOf(args))
			{
				letters = std::string(1, letter);
			}
			if (letters.empty())
			{
				return;
			}
			Xml::Prompts::confirm({.title = _("move.zero_confirm.title"),
								   .text = _("move.zero_confirm.text", letters),
								   .onYes = [letters]() { setWorkZero(letters); },
								   .asker = args.target});
		}

		/** `actions.move.home` */
		void homeAction(const Xml::ActionArgs& args)
		{
			if (args.arg == "all")
			{
				Xml::Prompts::confirm(homeAllQuestion(args.target));
			}
			else if (args.arg == "XY")
			{
				Xml::Prompts::confirm({.title = _("move.home_xy_confirm.title"),
									   .text = _("move.home_xy_confirm.text"),
									   .onYes =
										   []()
									   {
										   home('X');
										   home('Y');
									   },
									   .asker = args.target});
			}
			else if (const char letter = axisOf(args))
			{
				Xml::Prompts::confirm(homeQuestion(letter, args.target));
			}
		}
	} // namespace

	void registerAll()
	{
		// Shown and chosen in the Move tab (move_coordinates.xml), so declared with the moves it changes
		Xml::Settings::add({.name = "machine_position_mode",
							.description = "1 if positions are shown in, and moves to a position use, machine "
										   "coordinates (G53), ignoring the workplace's offsets",
							.read = [] { return StorageHelper::getData(ID_MOVE_MACHINE_POSITION_MODE) ? 1 : 0; },
							.write =
								[](int32_t on)
							{
								StorageHelper::setData(ID_MOVE_MACHINE_POSITION_MODE, on != 0);
								Xml::DataSources::updateAll(); // The positions shown change
							},
							// For a choice where there is no room for both buttons (move_compact_settings.xml)
							.options =
								[]
							{
								return Xml::Settings::lines(
									{_("move.coordinates_options.workplace"), _("move.coordinates_options.machine")});
							}});

		Xml::Actions::addGlobal(
			"move.jog",
			"Jog by the chosen distance at the chosen speed (source.jog). `arg` is the axis and "
			"the way, `X+`, `Z-`, …, or the arrow pressed, `Y forward` (pointing up, or right for "
			"X) or `Y backward`, which jogs the way its `source.axes.<axis>.forward_sign` or "
			"`backward_sign` says; `other…` for the axis chosen from source.axes.others; from a row "
			"of `source.axes.all` or `others`, just the way or the arrow.",
			"tr.actions.move_jog",
			[](const Xml::ActionArgs& args)
			{
				if (const char letter = axisOf(args))
				{
					jog(letter, jogsPositive(args.arg, letter));
				}
			});
		Xml::Actions::addGlobal("move.reverse_jog",
								"Swap an axis' arrows, so forward (up, or right for X) jogs it backwards, or put them "
								"back: from a <ds_choice> of its `directions` in a row of `source.axes.all` or "
								"`others`, the index picked (1 swaps them). Kept as a setting of the screen.",
								[](const Xml::ActionArgs& args)
								{
									const auto picked = args.edited();
									if (args.row<Xml::AxisRow>() != nullptr && picked)
									{
										Xml::AxesSource::reverse(axisOf(args), *picked >= 1);
									}
								});
		Xml::Actions::addGlobal("move.home",
								"Home: `arg` is `X`, `Y`, `Z`, `XY` or `all`, or raise it from a row of "
								"`source.axes.all` or `others`. Asks first if confirmations are on.",
								"tr.actions.move_home",
								homeAction);
		Xml::Actions::addGlobal("move.set_position",
								"Ask for a position and move there, offering to home the axis (on a delta, every "
								"axis) and turn its motors off too (only they until it can move). `arg` is the axis "
								"letter, or raise it from a row of `source.axes.all` or `others`.",
								[](const Xml::ActionArgs& args)
								{
									if (const char letter = axisOf(args))
									{
										askPosition(letter, args.target);
									}
								});
		Xml::Actions::addGlobal("move.choose_axis",
								"Choose the axis other than X, Y and Z that is jogged: raise it from a row of "
								"`source.axes.others`, or `arg` is its letter, or without either from a <ds_choice> "
								"of `source.axes.others_options` (the index picked)",
								[](const Xml::ActionArgs& args)
								{
									const auto picked = args.edited();
									if (args.row<Xml::AxisRow>() == nullptr && args.arg.empty() && picked &&
										*picked >= 0)
									{
										Xml::AxesSource::chooseOther(static_cast<size_t>(*picked));
										return;
									}
									Xml::AxesSource::choose(axisOf(args));
								});
		Xml::Actions::addGlobal("move.open_homing",
								"Open the shared homing dialog: home all, each axis, motors off",
								"tr.actions.move_open_homing",
								[](const Xml::ActionArgs&) { Xml::AxesSource::openHoming(); });
		Xml::Actions::addGlobal("move.open_work_zero",
								"Open the shared work zero dialog, for a CNC: the workplace in use, and zeroing axes",
								"tr.actions.move_open_work_zero",
								[](const Xml::ActionArgs&) { Xml::AxesSource::openWorkZero(); });
		Xml::Actions::addGlobal("move.zero",
								"Make the current position work zero in the workplace in use (G10 L20): `arg` is the "
								"axis letter or `all`, or raise it from a row of `source.axes.all` or `others`. Asks "
								"first if confirmations are on.",
								"tr.actions.move_zero",
								zeroAction);
		Xml::Actions::addGlobal("move.workplace",
								"Use workplace `arg`, 1-9: G54 to G59, then G59.1 to G59.3",
								"tr.actions.move_workplace",
								[](const Xml::ActionArgs& args)
								{
									int number = 0;
									std::from_chars(args.arg.data(), args.arg.data() + args.arg.size(), number);
									if (number >= 1 && number <= 9)
									{
										Xml::Services::sendGcode(workplaceGcode(number));
									}
								});
		Xml::Actions::addGlobal("move.disable_motors",
								"Disable the motors (M18): one axis' if `arg` is its letter alone or it is raised "
								"from a row of `source.axes.all` or `others`; all of them for any other `arg`, e.g. "
								"none or `all`. Asks first if confirmations are on.",
								"tr.actions.move_disable_motors",
								[](const Xml::ActionArgs& args)
								{ Xml::Prompts::confirm(disableMotorsQuestion(motorsAxisOf(args), args.target)); });
	}
} // namespace UI::MoveActions
