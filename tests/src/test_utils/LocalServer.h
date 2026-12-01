/*
 * LocalServer.h
 *
 * For tests of the network links (src/Comm/Links), which talk to a printer played by a local server (libhv's): a
 * port to serve on, and the connection's thread, played by the test.
 */

#pragma once

#include <arpa/inet.h>
#include <chrono>
#include <deque>
#include <functional>
#include <mutex>
#include <netinet/in.h>
#include <sys/socket.h>
#include <thread>
#include <unistd.h>

namespace LocalServer
{
	/** A local TCP port nothing listens on now, as the system picks one */
	inline int freePort()
	{
		const int fd = ::socket(AF_INET, SOCK_STREAM, 0);
		sockaddr_in address{};
		address.sin_family = AF_INET;
		address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
		address.sin_port = 0;
		::bind(fd, reinterpret_cast<sockaddr*>(&address), sizeof(address));
		socklen_t length = sizeof(address);
		::getsockname(fd, reinterpret_cast<sockaddr*>(&address), &length);
		::close(fd);
		return ntohs(address.sin_port);
	}

	/** The connection's thread, played by the test: tasks posted to it run when it pumps them */
	class Tasks
	{
	  public:
		/** Post `task` (from any thread) */
		void post(std::function<void()> task)
		{
			std::lock_guard lock(m_mutex);
			m_tasks.push_back(std::move(task));
		}

		/** Run the tasks posted until `done`, for at most `limit` */
		void runUntil(const std::function<bool()>& done, std::chrono::milliseconds limit = std::chrono::seconds(10))
		{
			const auto until = std::chrono::steady_clock::now() + limit;
			while (!done() && std::chrono::steady_clock::now() < until)
			{
				std::deque<std::function<void()>> tasks;
				{
					std::lock_guard lock(m_mutex);
					tasks.swap(m_tasks);
				}
				for (auto& task : tasks)
				{
					task();
				}
				std::this_thread::sleep_for(std::chrono::milliseconds(5));
			}
		}

	  private:
		std::mutex m_mutex;						   // Guards the tasks
		std::deque<std::function<void()>> m_tasks; // Posted, not yet run
	};
} // namespace LocalServer
