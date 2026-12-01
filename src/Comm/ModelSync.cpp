/*
 * ModelSync.cpp
 */

#include "ModelSync.h"
#include "Configuration.h"
#include "Debug.h"
#include "tracy/Tracy.hpp"
#include <algorithm>
#include <array>
#include <fmt/format.h>
#include <vector>

namespace Comm
{
	namespace
	{
		/** Keys fetched before others when several are due, most needed first; others follow by name */
		constexpr std::array<std::string_view, 13> fetchOrder = {
			"state",
			"move",
			"heat",
			"tools",
			"job",
			"fans",
			"directories",
			"boards",
			"network",
			"sensors",
			"spindles",
			"inputs",
			"volumes",
		};

		/** A key never fetched in detail: it comes with every live model */
		constexpr std::string_view liveOnlyKey = "seqs";

		/** Where `key` comes in fetchOrder; keys not in it come after all of them */
		size_t rank(std::string_view key)
		{
			ZoneScoped;
			return static_cast<size_t>(std::ranges::find(fetchOrder, key) - fetchOrder.begin());
		}
	} // namespace

	ModelSync::ModelSync(ModelLink& link, OM::Tree& tree)
		: m_link(link)
		, m_tree(tree)
	{
		ZoneScoped;
	}

	std::string_view ModelSync::detailFlags(std::string_view key)
	{
		ZoneScoped;
		if (key == "heat")
		{
			return "vo"; // 'o' for heat.bedHeaters and heat.chamberHeaters, obsolete since RepRapFirmware 3.7
		}
		if (key == "move" || key == "job" || key == "state")
		{
			return "vn"; // 'n' for their null fields, which say something (no job file, no current tool, …)
		}
		return "v";
	}

	ModelSync::Clock::time_point ModelSync::nextPoll() const
	{
		return m_lastPoll ? *m_lastPoll + m_pollInterval : Clock::now();
	}

	void ModelSync::tick(Clock::time_point now)
	{
		ZoneScoped;
		if (!m_liveAsked && (!m_lastPoll || now - *m_lastPoll >= m_pollInterval))
		{
			askLive(now);
		}
		fetchNext(); // something may be wanted that wasn't before
	}

	void ModelSync::pollNow()
	{
		ZoneScoped;
		if (!m_liveAsked)
		{
			askLive(Clock::now());
		}
	}

	void ModelSync::askLive(Clock::time_point now)
	{
		ZoneScoped;
		m_liveAsked = true;
		m_lastPoll = now;
		m_link.requestModel("",
							liveFlags,
							[this](std::expected<OM::Node, ReplyError> reply)
							{
								ZoneScopedN("askLive_cb");
								liveArrived(std::move(reply));
							});
	}

	void ModelSync::receiveUnasked(const OM::Patch& patch)
	{
		ZoneScoped;
		m_tree.apply(patch);
		if (patch.root().empty())
		{
			readSeqs(patch.result()["seqs"]);
			fetchNext();
		}
	}

	void ModelSync::liveArrived(std::expected<OM::Node, ReplyError> reply)
	{
		ZoneScoped;
		m_liveAsked = false;
		if (!reply)
		{
			LOG_WARN("No live object model: {:s}", reply.error().message);
			return;
		}
		const auto patch = OM::Patch::fromReply(*reply);
		if (!patch || !patch->root().empty())
		{
			LOG_WARN("The live object model was asked for, but something else came: {:s}", reply->toJson());
			return;
		}
		m_tree.apply(*patch);
		readSeqs(patch->result()["seqs"]);
		m_liveSeen = true;
		m_fetchFailed = false; // the printer answers: fetching may start again
		fetchNext();
	}

	void ModelSync::readSeqs(const OM::Node& seqs)
	{
		ZoneScoped;
		seqs.forEachField(
			[this](std::string_view name, const OM::Node& value)
			{
				if (name == "reply")
				{
					if (m_replySeq != value.integer())
					{
						m_replySeq = value.integer();
						m_link.fetchResponses();
					}
					return;
				}
				m_keys[std::string(name)].seq = value.integer();
			});
	}

	void ModelSync::fetchNext()
	{
		ZoneScoped;
		if (m_fetching || !m_liveSeen || m_fetchFailed)
		{
			return;
		}
		if (m_wantsVersion != m_tree.wantsVersion())
		{
			m_wantsVersion = m_tree.wantsVersion();
			const std::set<std::string> wanted = m_tree.wantedKeys();
			m_wanted.assign(wanted.begin(), wanted.end());
		}
		std::vector<std::string> due;
		for (const std::string& key : m_wanted)
		{
			if (key == liveOnlyKey)
			{
				continue;
			}
			const KeyState& state = m_keys[key];
			if (!state.fetched || (state.seq && *state.seq != *state.fetched))
			{
				due.push_back(key);
			}
		}
		if (due.empty())
		{
			return;
		}
		const auto next = std::ranges::min_element(due,
												   [](const std::string& a, const std::string& b)
												   { return std::pair(rank(a), a) < std::pair(rank(b), b); });
		m_fetchSeq = m_keys[*next].seq;
		fetch(*next, *next, 0);
	}

	void ModelSync::fetch(const std::string& key, const std::string& path, size_t from)
	{
		ZoneScoped;
		ZoneText(path.data(), path.size());
		m_fetching = true;
		std::string flags(detailFlags(key));
		if (from > 0)
		{
			flags += fmt::format("a{:d}", from);
		}
		LOG_DBG("Fetching {:s} ({:s})", path, flags);
		m_link.requestModel(path,
							flags,
							[this, key, path](std::expected<OM::Node, ReplyError> reply)
							{
								ZoneScopedN("fetch_cb");
								fetchArrived(key, path, std::move(reply));
							});
	}

	void ModelSync::fetchArrived(const std::string& key,
								 const std::string& path,
								 std::expected<OM::Node, ReplyError> reply)
	{
		ZoneScoped;
		if (!reply)
		{
			LOG_WARN("Fetching {:s} failed: {:s}", path, reply.error().message);
			fetchFailed();
			return;
		}
		if (m_move)
		{
			moreAxesArrived(key, *reply);
			return;
		}
		if (path == "move" && (*reply)["result"]["axes"].size() >= MAX_REPORTED_AXES)
		{
			// `move` holds the first MAX_REPORTED_AXES axes only: there may be more, which it is applied with
			const size_t sent = (*reply)["result"]["axes"].size();
			m_move = std::move(*reply);
			fetch(key, "move.axes", sent);
			return;
		}
		const auto patch = OM::Patch::fromReply(*reply);
		if (!patch || patch->root().str() != path)
		{
			LOG_WARN("{:s} was asked for, but something else came: {:s}", path, reply->toJson());
			fetchFailed();
			return;
		}
		m_tree.apply(*patch);

		if (patch->partial() && patch->next() > 0)
		{
			fetch(key, path, patch->next()); // the firmware split the array: fetch on from where it stopped
			return;
		}
		fetchDone(key);
	}

	void ModelSync::moreAxesArrived(const std::string& key, OM::Node& reply)
	{
		ZoneScoped;
		if (reply["key"].text() != "move.axes" || !reply["result"].isArray())
		{
			LOG_WARN("move.axes was asked for, but something else came: {:s}", reply.toJson());
			fetchFailed();
			return;
		}
		OM::Node& axes = m_move->field("result").field("axes");
		OM::Node& sent = reply.field("result");
		const size_t first = axes.size(); // the parts come in order, each where the last stopped
		for (size_t i = 0; i < sent.size(); i++)
		{
			axes.item(first + i) = std::move(sent.item(i));
		}
		if (const int64_t next = reply["next"].integer(0); next > 0)
		{
			fetch(key, "move.axes", static_cast<size_t>(next)); // the firmware split them: fetch on
			return;
		}

		// Every axis is in: `move` is applied whole, as one change
		const auto patch = OM::Patch::fromReply(*m_move);
		m_move.reset();
		if (!patch || patch->root().str() != "move")
		{
			LOG_WARN("move was asked for, but something else came");
			fetchFailed();
			return;
		}
		m_tree.apply(*patch);
		fetchDone(key);
	}

	void ModelSync::fetchFailed()
	{
		ZoneScoped;
		// Tried again once the next live model has arrived
		m_move.reset();
		m_fetching = false;
		m_fetchFailed = true;
	}

	void ModelSync::fetchDone(const std::string& key)
	{
		ZoneScoped;
		m_keys[key].fetched = m_fetchSeq.value_or(0);
		m_fetching = false;
		fetchNext();
	}
} // namespace Comm
