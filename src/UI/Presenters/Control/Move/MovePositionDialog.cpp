/*
 * MovePositionDialog.cpp
 */

#include "MovePositionDialog.h"
#include "UI/Xml/Dialogs/PromptStep.h"
#include <memory>

namespace UI
{
	MovePositionDialog::MovePositionDialog()
		: XmlPresenter("move_position_dialog")
		, m_pad(*this, "number")
	{
		m_pad.setOnChange([this] { m_confirmable.set(confirmable() ? 1 : 0); });
		action("home",
			   "Home the axis (on a delta, every axis): ask first as the dialog's next step, if actions are confirmed; "
			   "once agreed, go back without moving, then home",
			   [this](const Xml::ActionArgs& args) { act(m_request.home, args.target); });
		action("disable_motors",
			   "Turn the axis' motors off: ask first as the dialog's next step, if actions are confirmed; once agreed, "
			   "go back without moving, then turn them off",
			   [this](const Xml::ActionArgs& args) { act(m_request.disableMotors, args.target); });
		action("confirm",
			   "Move to the position typed, if it can be used, and go back",
			   [this](const Xml::ActionArgs&) { confirm(); });
		action("cancel",
			   "Go back without moving, as the back button does",
			   [this](const Xml::ActionArgs&)
			   {
				   if (m_step != nullptr)
				   {
					   m_step->cancel();
				   }
			   });
	}

	void MovePositionDialog::fields(Xml::FieldVisitor& f)
	{
		m_pad.fields(f);
		f.field(
			"movable", m_movable, "1 if the axis can move now: it is homed, or the printer allows moves before homing");
		f.field("blocked", m_blocked, "Why the axis can't move now, e.g. \"Home X first\"; empty if it can");
		f.field("home_title", m_homeTitle, "The homing button's label, e.g. \"Home X\", or \"Home all\" on a delta");
		f.field("disable_motors_title",
				m_disableMotorsTitle,
				"The disable motors button's label, e.g. \"Disable X motors\"");
		f.field("confirmable",
				m_confirmable,
				"1 if the position typed can be used: the axis can move, and it is within the limits");
	}

	bool MovePositionDialog::ask(Request request)
	{
		const std::string title = request.header;
		lv_obj_t* asker = request.asker;
		// The other things to do go beside the pad, as a number prompt's presets do
		auto dialog = std::make_shared<MovePositionDialog>();
		return Xml::Prompts::open("move_position_dialog",
								  dialog,
								  title,
								  {.width = "680", .height = "content"},
								  asker,
								  [&](Xml::PromptStep& step) { dialog->ask(std::move(request), step); });
	}

	void MovePositionDialog::ask(Request request, Xml::PromptStep& step)
	{
		m_step = &step;
		m_request = std::move(request);
		m_movable.set(m_request.blocked.empty() ? 1 : 0);
		m_blocked.set(m_request.blocked);
		m_homeTitle.set(m_request.homeTitle);
		m_disableMotorsTitle.set(m_request.disableMotorsTitle);
		// Tells the pad's onChange, which sets `confirmable`
		m_pad.askNumber(m_request.min, m_request.max, m_request.value);
		m_confirmable.set(confirmable() ? 1 : 0);
	}

	bool MovePositionDialog::confirmable() const
	{
		return m_request.blocked.empty() && m_pad.confirmable();
	}

	void MovePositionDialog::confirm()
	{
		if (m_step == nullptr || !confirmable())
		{
			return;
		}
		m_step->finish(
			[onMove = m_request.onMove, value = m_pad.value()]()
			{
				if (onMove)
				{
					onMove(value);
				}
			});
	}

	void MovePositionDialog::act(const Xml::Prompts::QuestionRequest& question, lv_obj_t* button)
	{
		// The dialog leaves only once it is agreed: the question is its next step, which going back returns from. The
		// question goes with the button, and so with the dialog.
		const auto doIt = [this, onYes = question.onYes]()
		{
			if (m_step != nullptr)
			{
				m_step->finish(onYes);
			}
		};
		Xml::Prompts::confirm({.title = question.title, .text = question.text, .onYes = doIt, .asker = button});
	}
} // namespace UI
