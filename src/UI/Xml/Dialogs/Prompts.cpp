/*
 * Prompts.cpp
 */

#include "Prompts.h"
#include "DialogHost.h"
#include "PromptPresenters.h"
#include "PromptStep.h"
#include "Storage.h"
#include "utils/StorageHelper.h"
#include <memory>

namespace UI::Xml::Prompts
{
	namespace
	{
		/** The surface a prompt from `asker` opens on: the asker's screen's, else the screen shown */
		DialogHost& hostFor(lv_obj_t* asker)
		{
			return DialogHost::of(asker != nullptr ? asker : lv_screen_active());
		}
	} // namespace

	bool open(const std::string& component,
			  std::shared_ptr<XmlPresenter> presenter,
			  const std::string& title,
			  DialogStep::Size size,
			  lv_obj_t* asker,
			  const std::function<void(PromptStep&)>& ask,
			  std::function<void()> onDismissed)
	{
		DialogHost& host = hostFor(asker);
		auto step = std::make_unique<PromptStep>(host, component, std::move(presenter), title, std::move(size), asker);
		step->setOnDismissed(std::move(onDismissed));
		ask(*step);
		host.open(std::move(step));
		return true;
	}

	bool askNumber(NumberRequest request)
	{
		const std::string title = request.header;
		lv_obj_t* asker = request.asker;
		// Presets go beside the pad
		const char* width = request.presets.empty() ? "460" : "680";
		auto prompt = std::make_shared<NumberPrompt>();
		return open("dialog_number",
					prompt,
					title,
					{.width = width, .height = "content"},
					asker,
					[&](PromptStep& step) { prompt->ask(std::move(request), step); });
	}

	bool askText(TextRequest request)
	{
		const std::string title = request.header;
		lv_obj_t* asker = request.asker;
		auto prompt = std::make_shared<NumberPrompt>();
		return open("dialog_number",
					prompt,
					title,
					{.width = "460", .height = "content"},
					asker,
					[&](PromptStep& step) { prompt->ask(std::move(request), step); });
	}

	bool askChoice(ChoiceRequest request)
	{
		const std::string title = request.title;
		lv_obj_t* asker = request.asker;
		auto onDismissed = std::move(request.onDismissed);
		auto prompt = std::make_shared<ChoicePrompt>();
		return open(
			"dialog_choice",
			prompt,
			title,
			{.width = "50%", .height = "content"},
			asker,
			[&](PromptStep& step) { prompt->ask(std::move(request), step); },
			std::move(onDismissed));
	}

	bool askQuestion(QuestionRequest request)
	{
		const std::string title = request.title;
		lv_obj_t* asker = request.asker;
		auto onNo = request.onNo;
		auto prompt = std::make_shared<QuestionPrompt>();
		return open(
			"dialog_question",
			prompt,
			title,
			{.width = "60%", .height = "content"},
			asker,
			[&](PromptStep& step) { prompt->ask(std::move(request), step); },
			std::move(onNo));
	}

	bool confirm(QuestionRequest request)
	{
		if (!StorageHelper::getData(ID_SHOW_CONFIRMATION_DIALOGS))
		{
			if (request.onYes)
			{
				request.onYes();
			}
			return true;
		}
		return askQuestion(std::move(request));
	}
} // namespace UI::Xml::Prompts
