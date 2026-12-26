/*****************************************************************************
 * Copyright (c) 2014-2026 OpenRCT2 developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/OpenRCT2/OpenRCT2
 *
 * OpenRCT2 is licensed under the GNU General Public License version 3.
 *****************************************************************************/

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <gtest/gtest.h>
#include <memory>
#include <openrct2/core/BackgroundWorker.hpp>
#include <semaphore>
#include <thread>

using namespace OpenRCT2;
using namespace std::chrono_literals;

class BackgroundWorkerTests : public ::testing::Test
{
protected:
    void OnWork()
    {
        EXPECT_FALSE(_workRan.exchange(true)) << "Work ran twice";
        EXPECT_FALSE(_completionRan) << "Completion ran before the work";
        EXPECT_NE(_mainThreadId, std::this_thread::get_id()) << "Work runs on a wrong thread";
    }

    void OnCompletion()
    {
        EXPECT_TRUE(_workRan) << "Completion ran without the work";
        EXPECT_FALSE(_completionRan.exchange(true)) << "Completion ran twice";
        EXPECT_EQ(_mainThreadId, std::this_thread::get_id()) << "Completion runs on a wrong thread";
    }

    template<typename Pred>
    void PumpDispatchUntil(Pred p)
    {
        const auto deadline = std::chrono::steady_clock::now() + kDispatchTimeout;
        while (!p())
        {
            if (std::chrono::steady_clock::now() >= deadline)
            {
                ADD_FAILURE() << "Dispatch timed out";
                return;
            }

            _worker.dispatchCompleted();
            std::this_thread::sleep_for(1ms);
        }
    }

    void PumpDispatchUntilCompletion()
    {
        EXPECT_FALSE(_completionRan) << "Completion ran before dispatching";

        PumpDispatchUntil([this]() -> bool { return _completionRan; });
    }

    static constexpr std::chrono::seconds kDispatchTimeout = 5s;

    // These are needed in every test
    const std::thread::id _mainThreadId = std::this_thread::get_id();
    std::atomic_bool _workRan = false, _completionRan = false;

    // These are needed in some tests
    std::counting_semaphore<> _workFinished{ 0 };
    std::counting_semaphore<> _workResume{ 0 };

    static constexpr size_t kNumJobsToTest = 100;
    std::array<std::atomic_uint32_t, kNumJobsToTest> _workCounters{};
    std::array<std::atomic_uint32_t, kNumJobsToTest> _completionCounters{};
    std::atomic_size_t _completionCount = 0;

    std::atomic_bool _nestedWorkRan = false, _nestedCompletionRan = false;

    // Keep this last!
    BackgroundWorker _worker;
};

TEST_F(BackgroundWorkerTests, basic_flow)
{
    _worker.addJob([&] { OnWork(); }, [&] { OnCompletion(); });
    PumpDispatchUntilCompletion();
}

TEST_F(BackgroundWorkerTests, completion_waits_for_dispatch)
{
    _worker.addJob(
        [&] {
            OnWork();
            _workFinished.release();
        },
        [&] { OnCompletion(); });

    ASSERT_TRUE(_workFinished.try_acquire_for(kDispatchTimeout));
    EXPECT_FALSE(_completionRan) << "Completion must not run until dispatch";

    PumpDispatchUntilCompletion();
}

TEST_F(BackgroundWorkerTests, with_job_object)
{
    auto job = _worker.addJob([&] { OnWork(); }, [&] { OnCompletion(); });

    ASSERT_TRUE(job.isValid()) << "Job must be valid immediately after queueing";

    PumpDispatchUntilCompletion();

    ASSERT_FALSE(job.isValid()) << "Job must be invalid after completion";
}

TEST_F(BackgroundWorkerTests, completion_with_parameter)
{
    constexpr uint32_t kDesiredWorkResult = 42u;
    uint32_t workResult = 0;

    _worker.addJob(
        [&] {
            OnWork();
            return kDesiredWorkResult;
        },
        [&](uint32_t result) {
            workResult = result;
            OnCompletion();
        });

    PumpDispatchUntilCompletion();
    EXPECT_EQ(workResult, kDesiredWorkResult);
}

TEST_F(BackgroundWorkerTests, no_completion)
{
    // We can only track completion status of this one via the Job object
    auto job = _worker.addJob([&] { OnWork(); });

    EXPECT_TRUE(job.isValid()) << "Job must be valid before dispatching";
    PumpDispatchUntil([&] { return !job.isValid(); });
    EXPECT_TRUE(_workRan) << "Job didn't run";
}

TEST_F(BackgroundWorkerTests, cancel_while_running)
{
    std::weak_ptr<bool> lifetimeTest;
    {
        auto lifetime = std::make_shared<bool>();
        lifetimeTest = lifetime;

        auto job = _worker.addJob(
            [this, lifetime](const std::atomic_bool& token) {
                // Resume the main thread and wait for it to cancel the job
                _workFinished.release();
                EXPECT_TRUE(_workResume.try_acquire_for(kDispatchTimeout));

                EXPECT_TRUE(token) << "Stop token isn't set";
            },
            [lifetime] { ADD_FAILURE() << "Cancelled jobs shouldn't execute completion"; });

        // Wait for the job to start and cancel it
        ASSERT_TRUE(_workFinished.try_acquire_for(kDispatchTimeout));
        job.cancel();
        EXPECT_FALSE(job.isValid()) << "Cancelling the jobs should invalidate the handle immediately";

        _workResume.release();
    }

    // Wait for the job object to be fully released
    PumpDispatchUntil([&] { return lifetimeTest.expired(); });
}

TEST_F(BackgroundWorkerTests, cancel_before_completion)
{
    std::weak_ptr<bool> lifetimeTest;
    {
        auto lifetime = std::make_shared<bool>();
        lifetimeTest = lifetime;

        auto job = _worker.addJob(
            [this, lifetime]() { _workFinished.release(); },
            [lifetime] { ADD_FAILURE() << "Cancelled jobs shouldn't execute completion"; });

        // Wait for the job to start and cancel it
        ASSERT_TRUE(_workFinished.try_acquire_for(kDispatchTimeout));
        job.cancel();
        EXPECT_FALSE(job.isValid()) << "Cancelling the jobs should invalidate the handle immediately";
    }

    // Wait for the job object to be fully released
    PumpDispatchUntil([&] { return lifetimeTest.expired(); });
}

TEST_F(BackgroundWorkerTests, cancel_before_start)
{
    // "Clog" the queue with jobs first, so the one we add and cancel doesn't get the chance to start
    for (size_t i = 0; i < BackgroundWorker::kMaxConcurrentJobs; i++)
    {
        _worker.addJob([this] {
            _workFinished.release();
            EXPECT_TRUE(_workResume.try_acquire_for(kDispatchTimeout));
        });
    }

    for (size_t i = 0; i < BackgroundWorker::kMaxConcurrentJobs; i++)
    {
        ASSERT_TRUE(_workFinished.try_acquire_for(kDispatchTimeout));
    }

    std::weak_ptr<bool> lifetimeTest;
    {
        auto lifetime = std::make_shared<bool>();
        lifetimeTest = lifetime;

        auto job = _worker.addJob(
            [lifetime] { ADD_FAILURE() << "Jobs cancelled before start should not run"; },
            [lifetime] { ADD_FAILURE() << "Job object should be completely destroyed after completion"; });
        job.cancel();

        _workResume.release(BackgroundWorker::kMaxConcurrentJobs);
    }

    // Wait for the job object to be fully released
    PumpDispatchUntil([&] { return lifetimeTest.expired(); });
}

TEST_F(BackgroundWorkerTests, destroy_worker_with_jobs)
{
    std::weak_ptr<bool> lifetimeTest;
    {
        BackgroundWorker canaryWorker;
        auto lifetime = std::make_shared<bool>();
        lifetimeTest = lifetime;

        canaryWorker.addJob(
            [lifetime] {
                // Do nothing
            },
            [lifetime] { ADD_FAILURE() << "Completion shouldn't run when tearing down the worker"; });
    }
    EXPECT_TRUE(lifetimeTest.expired()) << "All job objects should be released on destruction";
}

TEST_F(BackgroundWorkerTests, stress_test_jobs)
{
    for (size_t i = 0; i < kNumJobsToTest; ++i)
    {
        _worker.addJob(
            [i, this] {
                EXPECT_NE(_mainThreadId, std::this_thread::get_id()) << "Work runs on a wrong thread";
                _workCounters[i]++;
            },
            [i, this] {
                EXPECT_EQ(_mainThreadId, std::this_thread::get_id()) << "Completion runs on a wrong thread";
                _completionCounters[i]++;
                _completionCount++;
            });
    }

    PumpDispatchUntil([&] { return _completionCount == kNumJobsToTest; });

    // Give duplicate completions a chance to show up
    for (size_t i = 0; i < 10; i++)
    {
        _worker.dispatchCompleted();
        std::this_thread::sleep_for(1ms);
    }

    EXPECT_EQ(_completionCount, kNumJobsToTest);
    EXPECT_TRUE(std::all_of(_workCounters.begin(), _workCounters.end(), [](const auto& v) { return v == 1; }))
        << "Work count is incorrect";
    EXPECT_TRUE(std::all_of(_completionCounters.begin(), _completionCounters.end(), [](const auto& v) { return v == 1; }))
        << "Completion count is incorrect";
}

TEST_F(BackgroundWorkerTests, add_job_from_work)
{
    _worker.addJob(
        [this] {
            OnWork();

            // Nested job
            _worker.addJob(
                [this] {
                    EXPECT_NE(_mainThreadId, std::this_thread::get_id()) << "Nested work runs on the wrong thread";
                    _nestedWorkRan = true;
                },
                [this] {
                    EXPECT_EQ(_mainThreadId, std::this_thread::get_id()) << "Nested completion runs on the wrong thread";
                    EXPECT_FALSE(_nestedCompletionRan.exchange(true)) << "Nested completion ran twice";
                });
        },
        [this] { OnCompletion(); });

    PumpDispatchUntilCompletion();
    PumpDispatchUntil([this]() -> bool { return _nestedCompletionRan; });
    EXPECT_TRUE(_nestedWorkRan) << "Nested job didn't run";
}

TEST_F(BackgroundWorkerTests, add_job_from_completion)
{
    _worker.addJob(
        [this] { OnWork(); },
        [this] {
            OnCompletion();

            // Nested job
            _worker.addJob(
                [this] {
                    EXPECT_NE(_mainThreadId, std::this_thread::get_id()) << "Nested work runs on the wrong thread";
                    _nestedWorkRan = true;
                },
                [this] {
                    EXPECT_EQ(_mainThreadId, std::this_thread::get_id()) << "Nested completion runs on the wrong thread";
                    EXPECT_FALSE(_nestedCompletionRan.exchange(true)) << "Nested completion ran twice";
                });
        });

    PumpDispatchUntilCompletion();
    PumpDispatchUntil([this]() -> bool { return _nestedCompletionRan; });
    EXPECT_TRUE(_nestedWorkRan) << "Nested job didn't run";
}
