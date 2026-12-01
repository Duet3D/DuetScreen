/*
 * Debounced.cpp
 */

#include "Debounced.h"

namespace UI
{
	Debounced::Debounced(std::chrono::milliseconds quiet, std::function<void()> callback)
		: m_quiet(quiet)
		, m_callback(std::move(callback))
	{
	}

	Debounced::~Debounced()
	{
		if (m_timer != nullptr && lv_is_initialized())
		{
			lv_timer_delete(m_timer);
		}
	}

	void Debounced::call()
	{
		if (m_timer == nullptr)
		{
			m_timer = lv_timer_create(settled, static_cast<uint32_t>(m_quiet.count()), this);
		}
		lv_timer_reset(m_timer);
		lv_timer_resume(m_timer);
	}

	void Debounced::settled(lv_timer_t* timer)
	{
		auto* self = static_cast<Debounced*>(lv_timer_get_user_data(timer));
		lv_timer_pause(timer);
		self->m_callback();
	}
} // namespace UI
