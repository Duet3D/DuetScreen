/*
 * DsfLink.cpp
 */

#include "DsfLink.h"
#include "Comm/Responses.h"
#include "Configuration.h" // before libhv's TcpClient.h, whose hlog.h defines a DEFAULT_LOG_FILE macro
#include "Debug.h"
#include "ObjectModel/Tree/Json.h"
#include "ObjectModel/Tree/Patch.h"
#include "ObjectModel/Tree/Tree.h"
#include "tracy/Tracy.hpp"
#include <cctype>
#include <fmt/format.h>
#include <hv/WebSocketClient.h>

namespace Comm
{
	namespace
	{
		/** How long a file may take to come or go, seconds */
		constexpr uint16_t fileTransferTimeout = 180;

		/** A handler of a response that tells `handler` whether its HTTP status says it worked */
		HttpRequester::ResponseHandler httpSucceeded(Handler<void> handler)
		{
			return [handler = std::move(handler)](const HttpRequester::Response& response)
			{
				ZoneScopedN("httpSucceeded_cb");
				const auto text = HttpRequester::text(response);
				if (!text)
				{
					handler(std::unexpected(text.error()));
					return;
				}
				handler({});
			};
		}

		/** Show each of `messages` (the object model's, as DSF pushes them) as a response, its type as RRF writes it */
		void showMessages(const OM::Node& messages)
		{
			ZoneScoped;
			for (size_t i = 0; i < messages.size(); i++)
			{
				const OM::Node& message = messages[i];
				// DSF's MessageType: 0 success, 1 warning, 2 error
				const int64_t type = message["type"].integer(0);
				const std::string_view prefix = type == 2 ? "Error: " : type == 1 ? "Warning: " : "";
				showResponse(fmt::format("{:s}{:s}", prefix, message["content"].text()));
			}
		}

		/** `text` with every character a URL path segment can't hold written as %XX */
		std::string escapeSegment(std::string_view text)
		{
			ZoneScoped;
			std::string escaped;
			for (const char c : text)
			{
				const auto byte = static_cast<unsigned char>(c);
				if (std::isalnum(byte) || c == '-' || c == '_' || c == '.' || c == '~' || c == ':')
				{
					escaped += c;
				}
				else
				{
					escaped += fmt::format("%{:02X}", byte);
				}
			}
			return escaped;
		}
	} // namespace

	DsfLink::DsfLink(std::string host, std::string password, HttpRequester::Post post)
		: m_password(std::move(password))
		, m_http(std::move(host), post, maxInFlight)
		, m_post(std::move(post))
		, m_alive(std::make_shared<bool>(true))
		, m_lastHeard(Clock::now())
		, m_lastSent(Clock::now())
	{
		ZoneScoped;
	}

	DsfLink::~DsfLink()
	{
		m_alive.reset();
		if (m_socket)
		{
			m_socket->close();
		}
	}

	void DsfLink::close()
	{
		ZoneScoped;
		if (m_socket)
		{
			m_socket->close();
		}
		m_closed = true;
		m_http.close(m_sessionKey.empty() ? "" : "/machine/disconnect");
		if (m_opened)
		{
			Handler<void> opened = std::move(m_opened);
			m_opened = nullptr;
			opened(std::unexpected(ReplyError{.message = "the connection closed"}));
		}
	}

	void DsfLink::open(Handler<void> handler)
	{
		ZoneScoped;
		LOG_INFO("Connecting to DSF at {:s}", m_http.host());
		hv::QueryParams query;
		if (!m_password.empty())
		{
			query["password"] = m_password;
		}
		m_http.getJson("/machine/connect",
					   std::move(query),
					   [this, handler = std::move(handler)](std::expected<OM::Node, ReplyError> json) mutable
					   {
						   ZoneScopedN("machine_connect_cb");
						   if (!json)
						   {
							   handler(std::unexpected(json.error()));
							   return;
						   }
						   m_sessionKey = (*json)["sessionKey"].text();
						   if (m_sessionKey.empty())
						   {
							   handler(std::unexpected(ReplyError{.message = "DSF gave no session key"}));
							   return;
						   }
						   m_http.setHeader("X-Session-Key", m_sessionKey);
						   openSocket(std::move(handler));
					   });
	}

	void DsfLink::openSocket(Handler<void> handler)
	{
		ZoneScoped;
		m_opened = std::move(handler);
		m_socket = std::make_unique<hv::WebSocketClient>();
		// Its events arrive on libhv's thread: everything else happens on the connection's
		const auto onThread = [this, alive = std::weak_ptr<bool>(m_alive)](std::function<void()> task)
		{
			ZoneScopedN("socketEvent_cb"); // on libhv's thread
			m_post(
				[alive, task = std::move(task)]
				{
					ZoneScopedN("socketTask_cb");
					if (alive.lock())
					{
						task();
					}
				});
		};
		m_socket->onmessage = [this, onThread](const std::string& message)
		{ onThread([this, message] { messageArrived(message); }); };
		m_socket->onclose = [this, onThread] { onThread([this] { socketClosed(); }); };
		const std::string url = fmt::format("ws://{:s}/machine?sessionKey={:s}", m_http.host(), m_sessionKey);
		if (m_socket->open(url.c_str()) != 0)
		{
			LOG_ERROR("Couldn't open {:s}", url);
			m_closed = true;
		}
	}

	void DsfLink::messageArrived(const std::string& message)
	{
		ZoneScoped;
		ZoneValue(message.size());
		m_lastHeard = Clock::now();
		if (message.starts_with("PONG"))
		{
			return;
		}
		auto json = OM::parseJson(message);
		if (!json)
		{
			LOG_WARN("DSF sent something that isn't JSON: {:s}", json.error().message);
		}
		else
		{
			showMessages((*json)["messages"]);
			OM::Tree::get().apply(m_modelReceived ? OM::Patch::liveModel(*json) : OM::Patch::wholeModel(*json));
			m_modelReceived = true;
		}
		sendOnSocket("OK\n"); // DSF sends the next change once this one is taken
		if (m_opened && m_modelReceived)
		{
			Handler<void> opened = std::move(m_opened);
			m_opened = nullptr;
			opened({});
		}
	}

	void DsfLink::socketClosed()
	{
		ZoneScoped;
		LOG_WARN("DSF closed the socket");
		m_closed = true;
		if (m_opened)
		{
			Handler<void> opened = std::move(m_opened);
			m_opened = nullptr;
			opened(std::unexpected(ReplyError{.message = "DSF closed the socket"}));
		}
	}

	void DsfLink::sendOnSocket(const std::string& text)
	{
		ZoneScoped;
		if (m_socket && !m_closed)
		{
			m_socket->send(text);
			m_lastSent = Clock::now();
		}
	}

	std::string DsfLink::filePath(std::string_view prefix, std::string_view file)
	{
		ZoneScoped;
		return std::string(prefix) + escapeSegment(file);
	}

	void DsfLink::requestModel(std::string_view, std::string_view, ModelHandler handler)
	{
		ZoneScoped;
		handler(std::unexpected(ReplyError{.message = "DSF pushes the object model: it isn't asked for"}));
	}

	void DsfLink::sendGcode(std::string_view gcode)
	{
		ZoneScoped;
		// Queued and answered at once, its response coming in the model's messages: answered once it has run, a code
		// could wait on the next (a macro's alert, M291, waits for its answer, M292)
		hv::QueryParams query;
		query["async"] = "true";
		m_http.send({.method = HTTP_POST,
					 .path = "/machine/code",
					 .query = std::move(query),
					 .timeout = HTTP_TIMEOUT,
					 .lane = HttpRequester::Lane::ordered,
					 .body = std::string(gcode)},
					[gcode = std::string(gcode)](const HttpRequester::Response& response)
					{
						ZoneScopedN("sendGcode_cb");
						if (const auto reply = HttpRequester::text(response); !reply)
						{
							LOG_ERROR("Failed to send \"{:s}\": {:s}", gcode, reply.error().message);
						}
					});
	}

	void DsfLink::emergencyStop()
	{
		ZoneScoped;
		m_http.send({.method = HTTP_POST,
					 .path = "/machine/code",
					 .timeout = HTTP_TIMEOUT,
					 .lane = HttpRequester::Lane::urgent,
					 .body = "M112\nM999"},
					[](const HttpRequester::Response& response)
					{
						ZoneScopedN("emergencyStop_cb");
						if (const auto reply = HttpRequester::text(response); !reply)
						{
							LOG_ERROR("The emergency stop wasn't taken: {:s}", reply.error().message);
						}
					});
	}

	void DsfLink::listFiles(std::string_view dir, size_t first, Handler<FileList> handler)
	{
		ZoneScoped;
		if (first > 0)
		{
			handler(FileList{.dir = std::string(dir), .first = first, .files = {}, .next = 0}); // DSF lists it whole
			return;
		}
		m_http.getJson(filePath("/machine/directory/", dir),
					   {},
					   [handler = std::move(handler), dir = std::string(dir)](std::expected<OM::Node, ReplyError> json)
					   {
						   ZoneScopedN("listFiles_cb");
						   handler(json.and_then([&dir](const OM::Node& list) { return FileList::read(list, dir); }));
					   });
	}

	void DsfLink::fileInfo(std::string_view file, Handler<FileInfo> handler)
	{
		ZoneScoped;
		m_http.getJson(filePath("/machine/fileinfo/", file),
					   {},
					   [handler = std::move(handler)](std::expected<OM::Node, ReplyError> json)
					   {
						   ZoneScopedN("fileInfo_cb");
						   handler(json.and_then([](const OM::Node& info) { return FileInfo::read(info); }));
					   });
	}

	void DsfLink::thumbnail(std::string_view file, uint32_t offset, Handler<FileChunk> handler)
	{
		ZoneScoped;
		// DSF sends a file's thumbnails only with its information, all of them whole: the one at `offset` is answered
		hv::QueryParams query;
		query["readThumbnailContent"] = "true";
		m_http.getJson(
			filePath("/machine/fileinfo/", file),
			std::move(query),
			[handler = std::move(handler), file = std::string(file), offset](std::expected<OM::Node, ReplyError> json)
			{
				ZoneScopedN("thumbnail_cb");
				if (!json)
				{
					handler(std::unexpected(json.error()));
					return;
				}
				const OM::Node& thumbnails = (*json)["thumbnails"];
				for (size_t i = 0; i < thumbnails.size(); i++)
				{
					const OM::Node& thumbnail = thumbnails[i];
					if (thumbnail["offset"].integer(-1) == static_cast<int64_t>(offset))
					{
						handler(FileChunk{.fileName = file,
										  .offset = offset,
										  .data = std::string(thumbnail["data"].text()),
										  .next = 0});
						return;
					}
				}
				handler(
					std::unexpected(ReplyError{.message = fmt::format("{:s} has no thumbnail at {:d}", file, offset)}));
			});
	}

	void DsfLink::readFile(std::string_view file, Handler<std::string> handler)
	{
		ZoneScoped;
		m_http.send({.path = filePath("/machine/file/", file),
					 .timeout = fileTransferTimeout,
					 .lane = HttpRequester::Lane::slow},
					[handler = std::move(handler)](const HttpRequester::Response& response)
					{
						ZoneScopedN("readFile_cb");
						handler(HttpRequester::text(response));
					});
	}

	void DsfLink::writeFile(std::string_view file, FileContents contents, Progress progress, Handler<void> handler)
	{
		ZoneScoped;
		m_http.send({.method = HTTP_PUT,
					 .path = filePath("/machine/file/", file),
					 .timeout = fileTransferTimeout,
					 .lane = HttpRequester::Lane::slow,
					 .upload = std::move(contents),
					 .progress = std::move(progress)},
					httpSucceeded(std::move(handler)));
	}

	void DsfLink::deleteFile(std::string_view file, Handler<void> handler)
	{
		ZoneScoped;
		m_http.send({.method = HTTP_DELETE, .path = filePath("/machine/file/", file), .timeout = HTTP_TIMEOUT},
					httpSucceeded(std::move(handler)));
	}

	void DsfLink::tick(Clock::time_point now)
	{
		ZoneScoped;
		if (m_modelReceived && now - m_lastSent > pingInterval)
		{
			sendOnSocket("PING\n");
		}
	}

	std::optional<DsfLink::Clock::time_point> DsfLink::nextDue() const
	{
		if (!m_modelReceived)
		{
			return std::nullopt;
		}
		return m_lastSent + pingInterval;
	}
} // namespace Comm
