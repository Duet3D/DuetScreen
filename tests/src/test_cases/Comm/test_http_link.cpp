/*
 * test_http_link.cpp
 *
 * Talking to a standalone Duet over the network (src/Comm/Links/HttpLink.h), played by a local server that answers
 * as RepRapFirmware does: the session and G-code.
 */

#include "Comm/Links/HttpLink.h"
#include "test_utils/LocalServer.h"
#include <chrono>
#include <expected>
#include <fmt/format.h>
#include <gtest/gtest.h>
#include <hv/HttpServer.h>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

namespace
{
	using LocalServer::freePort;
	using LocalServer::Tasks;

	/**
	 * RepRapFirmware, as far as the tests need it. G-code sent is answered only when the test says so, as when the
	 * Duet is busy and slow to answer.
	 */
	class FakeRrf
	{
	  public:
		/** Listen on a free port */
		FakeRrf()
			: m_port(freePort())
		{
			m_service.GET("/rr_connect",
						  [](HttpRequest*, HttpResponse* response)
						  { return response->String(R"({"err":0,"sessionKey":1,"isEmulated":false})"); });
			m_service.GET("/rr_gcode",
						  [this](const HttpContextPtr& context)
						  {
							  std::lock_guard lock(m_mutex);
							  m_codes.push_back(context->param("gcode"));
							  m_waiting.push_back(context);
							  return HTTP_STATUS_UNFINISHED; // answered by answer()
						  });
			m_server.registerHttpService(&m_service);
			m_server.setPort(m_port);
			m_server.setThreadNum(1);
			m_server.start();
		}

		/** Stop listening, once every code has been answered */
		~FakeRrf()
		{
			answer();
			m_server.stop();
		}

		/** Where it listens, as a link is given it */
		std::string host() const { return fmt::format("127.0.0.1:{:d}", m_port); }

		/** The G-code received, oldest first */
		std::vector<std::string> codes()
		{
			std::lock_guard lock(m_mutex);
			return m_codes;
		}

		/** Answer the codes received and not yet answered */
		void answer()
		{
			std::lock_guard lock(m_mutex);
			for (const HttpContextPtr& context : m_waiting)
			{
				context->send(R"({"buff":255})", APPLICATION_JSON);
			}
			m_waiting.clear();
		}

	  private:
		int m_port;							   // The port it listens on
		hv::HttpService m_service;			   // Answers its rr_ requests
		hv::HttpServer m_server;			   // Serves them
		std::mutex m_mutex;					   // Guards the codes: the server runs on a thread of its own
		std::vector<std::string> m_codes;	   // The G-code received, oldest first
		std::vector<HttpContextPtr> m_waiting; // The requests of codes not yet answered
	};
} // namespace

class TestHttpLink : public testing::Test
{
  protected:
	/** Open `link` as the connection does */
	void open(Comm::HttpLink& link)
	{
		std::optional<std::expected<Comm::HttpLink::Session, Comm::ReplyError>> opened;
		link.open([&opened](std::expected<Comm::HttpLink::Session, Comm::ReplyError> result) { opened = result; });
		tasks.runUntil([&opened] { return opened.has_value(); });
		ASSERT_TRUE(opened);
		ASSERT_TRUE(*opened) << opened->error().message;
	}

	/** Post the link's tasks here, as the connection does to its thread */
	Comm::HttpRequester::Post post()
	{
		return [this](std::function<void()> task) { tasks.post(std::move(task)); };
	}

	Tasks tasks; // The connection's thread
};

TEST_F(TestHttpLink, GcodeArrivesInTheOrderSent)
{
	FakeRrf rrf;
	Comm::HttpLink link(rrf.host(), "", post(), [](OM::Node&) {});
	open(link);

	// A relative move, then a move back to absolute: sent together, they would race on two connections
	link.sendGcode("G91 G1 Z10");
	link.sendGcode("G90");
	tasks.runUntil([&rrf] { return !rrf.codes().empty(); }, std::chrono::seconds(2));
	tasks.runUntil([&rrf] { return rrf.codes().size() > 1; }, std::chrono::milliseconds(300));
	EXPECT_EQ(rrf.codes(), std::vector<std::string>{"G91 G1 Z10"}) << "the second waits until the first is taken";

	rrf.answer();
	tasks.runUntil([&rrf] { return rrf.codes().size() > 1; }, std::chrono::seconds(2));
	EXPECT_EQ(rrf.codes(), (std::vector<std::string>{"G91 G1 Z10", "G90"}));
}
