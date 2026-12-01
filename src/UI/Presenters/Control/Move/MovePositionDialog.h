/*
 * MovePositionDialog.h
 *
 * Behind move_position_dialog.xml (assets/ui/components/control/move/): asking where to move an axis, on a number pad
 * (NumberPad.h, its id `number`), with the other things to do about the axis beside it: homing it and turning its
 * motors off. Until the axis can move (homed, or the printer allows moves before homing) it says why, and only they
 * can be done. Choosing one asks about it first, as the dialog's next step, if the user has actions confirmed;
 * agreeing leaves the dialog and does it.
 *
 * Opened from code with ask(), as a prompt is (Prompts.h): actions.move.set_position asks it from an axis' tile.
 */

#pragma once

#include "UI/Xml/Binding/Subjects.h"
#include "UI/Xml/Dialogs/NumberPad.h"
#include "UI/Xml/Dialogs/Prompts.h"
#include "UI/Xml/View/XmlPresenter.h"
#include <functional>
#include <string>

namespace UI
{
	class MovePositionDialog : public Xml::XmlPresenter
	{
	  public:
		/** Where to move an axis, and what else can be done about it */
		struct Request
		{
			std::string header{};				   // What is asked for, the dialog's title
			float min = 0.0f;					   // The least position
			float max = 0.0f;					   // The most position
			float value = 0.0f;					   // Where it is now, which the pad starts with
			std::string blocked{};				   // Why it can't move now (OK off), e.g. "Home X first"; empty if it can
			std::string homeTitle{};			   // The homing button's label, e.g. "Home X"
			Xml::Prompts::QuestionRequest home{};  // Asked before homing, which agreeing does
			std::string disableMotorsTitle{};		   // The disable motors button's label, e.g. "Disable X motors"
			Xml::Prompts::QuestionRequest disableMotors{}; // Asked before turning its motors off, which agreeing does
			std::function<void(float)> onMove{};	   // Called with the position the user confirms
			lv_obj_t* asker = nullptr;				   // The widget asking, which the dialog goes with
		};

		/** A dialog asking for nothing yet */
		MovePositionDialog();

		/** Declare the dialog's fields */
		void fields(Xml::FieldVisitor& f) override;

		/** Open the dialog asking `request`. @return false if it couldn't be shown */
		static bool ask(Request request);

	  private:
		/** Ask `request`, answering through `step` */
		void ask(Request request, Xml::PromptStep& step);

		/** Hand back the position typed, if it can be used, and go back */
		void confirm();

		/**
		 * Do what `question` asks about, chosen with `button`: asking it first, as the dialog's next step, if actions
		 * are confirmed; once agreed, leave the dialog, then do it
		 */
		void act(const Xml::Prompts::QuestionRequest& question, lv_obj_t* button);

		/** Whether a position can be used now: the axis can move, and the pad holds one within the limits */
		bool confirmable() const;

		Xml::NumberPad m_pad;				 // The keys, and what they have typed
		Xml::PromptStep* m_step = nullptr;	 // Where the answer goes
		Request m_request;					 // What is asked
		Xml::StringSubject<64> m_blocked;	 // `blocked`
		Xml::StringSubject<64> m_homeTitle;	 // `home_title`
		Xml::StringSubject<64> m_disableMotorsTitle; // `disable_motors_title`
		Xml::IntSubject m_movable{1};			 // `movable`
		Xml::IntSubject m_confirmable;			 // `confirmable`
	};
} // namespace UI
