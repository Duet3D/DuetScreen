/*
 * test_debounced.cpp
 *
 * A function called once a burst of calls has settled (src/UI/Core/Debounced.h).
 */

#include "UI/Core/Debounced.h"
#include "test_utils/UiTestSuite.h"
#include <gtest/gtest.h>
#include <memory>

namespace
{
	/** Let `ms` milliseconds pass, running the timers that come due */
	void pass(uint32_t ms)
	{
		lv_tick_inc(ms);
		lv_timer_handler();
	}
} // namespace

class TestDebounced : public UiTestSuite
{
};

TEST_F(TestDebounced, ABurstOfCallsRunsOnceWhenItSettles)
{
	int runs = 0;
	UI::Debounced debounced(std::chrono::milliseconds(100), [&runs] { runs++; });

	// Each call waits again: hundreds of calls 50 ms apart don't run it
	for (int i = 0; i < 300; i++)
	{
		debounced.call();
		pass(50);
	}
	EXPECT_EQ(runs, 0);

	// Once they stop, it runs, once
	pass(100);
	EXPECT_EQ(runs, 1);
	pass(1000);
	EXPECT_EQ(runs, 1);

	// And again after the next call
	debounced.call();
	pass(100);
	EXPECT_EQ(runs, 2);
}

TEST_F(TestDebounced, ACallWaitingWhenItIsDestroyedDoesntRun)
{
	int runs = 0;
	auto debounced = std::make_unique<UI::Debounced>(std::chrono::milliseconds(100), [&runs] { runs++; });
	debounced->call();
	debounced.reset();
	pass(200);
	EXPECT_EQ(runs, 0);
}
