/*
 * test_dsf_link.cpp
 *
 * Talking to a Duet with an SBC (src/Comm/Links/DsfLink.h), played by a local server that answers as DSF does: the
 * session, the object model pushed over the WebSocket, and what DSF says in the model's messages.
 */

#include "Comm/Links/DsfLink.h"
#include "Comm/Responses.h"
#include "UI/Core/Model.h"
#include "test_utils/LocalServer.h"
#include "test_utils/TestSuite.h"
#include <expected>
#include <fmt/format.h>
#include <gtest/gtest.h>
#include <hv/WebSocketServer.h>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace
{
	using LocalServer::freePort;
	using LocalServer::Tasks;

	/** DSF, as far as the tests need it */
	class FakeDsf
	{
	  public:
		/** Listen on a free port */
		FakeDsf()
			: m_port(freePort())
		{
			m_http.GET("/machine/connect",
					   [](HttpRequest*, HttpResponse* response)
					   { return response->String(R"({"sessionKey":"key"})"); });
			m_socket.onopen = [this](const WebSocketChannelPtr& channel, const HttpRequestPtr&)
			{
				{
					std::lock_guard lock(m_mutex);
					m_channel = channel;
				}
				channel->send(R"({"state":{"status":"idle"}})"); // the whole model, first
			};
			m_server.registerHttpService(&m_http);
			m_server.registerWebSocketService(&m_socket);
			m_server.setPort(m_port);
			m_server.setThreadNum(1);
			m_server.start();
		}

		/** Stop listening */
		~FakeDsf() { m_server.stop(); }

		/** Where it listens, as a link is given it */
		std::string host() const { return fmt::format("127.0.0.1:{:d}", m_port); }

		/** Push `json`, a change to the object model, over the WebSocket */
		void push(const std::string& json)
		{
			std::lock_guard lock(m_mutex);
			ASSERT_TRUE(m_channel) << "no WebSocket is open";
			m_channel->send(json);
		}

	  private:
		int m_port;					   // The port it listens on
		hv::HttpService m_http;		   // Answers its HTTP endpoints
		hv::WebSocketService m_socket; // Pushes the object model
		hv::WebSocketServer m_server;  // Serves both
		std::mutex m_mutex;			   // Guards m_channel: the server runs on a thread of its own
		WebSocketChannelPtr m_channel; // The WebSocket open, once there is one
	};

	/** The responses shown (Comm::showResponse()), as they arrive on the model's event thread */
	struct Shown
	{
		std::mutex mutex;											 // Guards `responses`
		std::vector<std::pair<ResponseType, std::string>> responses; // Each one's type and text, oldest first

		/** How many have been shown */
		size_t count()
		{
			std::lock_guard lock(mutex);
			return responses.size();
		}
	};
} // namespace

class TestDsfLink : public TestSuite
{
  protected:
	/** Open `link`, the WebSocket included, as the connection does */
	void open(Comm::DsfLink& link)
	{
		std::optional<std::expected<void, Comm::ReplyError>> opened;
		link.open([&opened](std::expected<void, Comm::ReplyError> result) { opened = result; });
		tasks.runUntil([&opened] { return opened.has_value(); });
		ASSERT_TRUE(opened);
		ASSERT_TRUE(*opened) << opened->error().message;
	}

	/** Keep the responses shown from now on in `shown`, as the model's event thread delivers them */
	std::shared_ptr<Shown> watchResponses()
	{
		auto shown = std::make_shared<Shown>();
		Model::get().addEventListener<EventType::Response>(
			[weak = std::weak_ptr<Shown>(shown)](ResponseType type, const std::string& text)
			{
				if (const auto shown = weak.lock())
				{
					std::lock_guard lock(shown->mutex);
					shown->responses.emplace_back(type, text);
				}
			});
		Model::get().startEventLoop();
		return shown;
	}

	/** Post the link's tasks here, as the connection does to its thread */
	Comm::HttpRequester::Post post()
	{
		return [this](std::function<void()> task) { tasks.post(std::move(task)); };
	}

	Tasks tasks; // The connection's thread
};

TEST_F(TestDsfLink, MessagesInTheModelAreShownAsResponses)
{
	FakeDsf dsf;
	Comm::DsfLink link(dsf.host(), "", post());
	open(link);
	const auto shown = watchResponses();

	// What DSF says, other than a code's reply (M118 in a macro, or a code's reply when it runs on its own), comes
	// in the model's messages, with its type apart from its text
	dsf.push(R"({"messages":[{"content":"Hello\n","time":"2026-12-01T19:46:20","type":0},
		{"content":"M98: Macro file nope.g not found\n","time":"2026-12-01T19:46:33","type":2},
		{"content":"Careful","time":"2026-12-01T19:46:34","type":1}]})");
	tasks.runUntil([&shown] { return shown->count() >= 3; });
	Model::get().stopEventLoop();

	std::lock_guard lock(shown->mutex);
	EXPECT_EQ(shown->responses,
			  (std::vector<std::pair<ResponseType, std::string>>{
				  {ResponseType::INFO, "Hello"},
				  {ResponseType::ERROR, "Error: M98: Macro file nope.g not found"},
				  {ResponseType::WARNING, "Warning: Careful"},
			  }));
}
