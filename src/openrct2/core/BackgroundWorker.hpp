/*****************************************************************************
 * Copyright (c) 2014-2026 OpenRCT2 developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/OpenRCT2/OpenRCT2
 *
 * OpenRCT2 is licensed under the GNU General Public License version 3.
 *****************************************************************************/

#pragma once

#include <array>
#include <atomic>
#include <condition_variable>
#include <cstddef>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <thread>
#include <type_traits>
#include <utility>
#include <vector>

namespace OpenRCT2
{
    namespace Detail
    {
        template<typename TFn, typename TWantsToken>
        struct ResultType;

        template<typename TFn>
        struct ResultType<TFn, std::true_type>
        {
            using type = std::invoke_result_t<TFn, const std::atomic_bool&>;
        };

        template<typename TFn>
        struct ResultType<TFn, std::false_type>
        {
            using type = std::invoke_result_t<TFn>;
        };

        class JobBase
        {
        public:
            virtual ~JobBase() = default;

            virtual void run() = 0;
            virtual void dispatch() = 0;

            void cancel()
            {
                _stopSource.store(true, std::memory_order_relaxed);
                _valid.store(false, std::memory_order_relaxed);
            }

            bool isCompleted() const
            {
                return _completed.load(std::memory_order_acquire);
            }

            bool isValid() const
            {
                return _valid.load(std::memory_order_acquire);
            }

        protected:
            std::atomic_bool _valid{ true };
            std::atomic_bool _completed{ false };
            std::atomic_bool _stopSource{ false };
        };

        template<typename Result>
        class JobImpl final : public JobBase
        {
        public:
            using WorkFunc = std::function<Result(const std::atomic_bool&)>;
            using CompletionFunc = std::function<void(Result)>;

            JobImpl(WorkFunc work, CompletionFunc completion)
                : _workFn(std::move(work))
                , _completionFn(std::move(completion))
            {
            }

            void run() override
            {
                if (!_stopSource.load(std::memory_order_relaxed))
                {
                    _result.emplace(_workFn(_stopSource));
                    _completed.store(true, std::memory_order_release);
                }
            }

            void dispatch() override
            {
                if (!_stopSource.load(std::memory_order_relaxed))
                {
                    _completionFn(std::move(_result.value()));
                    _valid.store(false, std::memory_order_release);
                }
            }

        private:
            WorkFunc _workFn;
            CompletionFunc _completionFn;
            std::optional<Result> _result;
        };

        template<>
        class JobImpl<void> final : public JobBase
        {
        public:
            using WorkFunc = std::function<void(const std::atomic_bool&)>;
            using CompletionFunc = std::function<void()>;

            JobImpl(WorkFunc work, CompletionFunc completion)
                : _workFn(std::move(work))
                , _completionFn(std::move(completion))
            {
            }

            void run() override
            {
                if (!_stopSource.load(std::memory_order_relaxed))
                {
                    _workFn(_stopSource);
                    _completed.store(true, std::memory_order_release);
                }
            }

            void dispatch() override
            {
                if (!_stopSource.load(std::memory_order_relaxed))
                {
                    if (_completionFn)
                    {
                        _completionFn();
                    }
                    _valid.store(false);
                }
            }

        private:
            WorkFunc _workFn;
            CompletionFunc _completionFn;
        };

    } // namespace Detail

    class BackgroundWorker
    {
    public:
        class Job
        {
        public:
            Job() = default;
            explicit Job(const std::shared_ptr<Detail::JobBase>& job)
                : _jobRef(job)
            {
            }

            bool isValid() const
            {
                auto job = _jobRef.lock();
                return job && job->isValid();
            }

            void cancel()
            {
                if (auto job = _jobRef.lock())
                {
                    job->cancel();
                }
                _jobRef.reset();
            }

        private:
            std::weak_ptr<Detail::JobBase> _jobRef;
        };

    public:
        BackgroundWorker();
        ~BackgroundWorker();

        template<typename WorkF, typename CompletionF = std::nullptr_t>
        Job addJob(WorkF&& work, CompletionF&& completion = nullptr)
        {
            using WorkFunc = std::decay_t<WorkF>;
            using CompletionFunc = std::decay_t<CompletionF>;

            constexpr bool kEpectsToken = std::is_invocable_v<WorkFunc, const std::atomic_bool&>;
            static_assert(
                kEpectsToken || std::is_invocable_v<WorkFunc>, "Work function must be callable with or without stop_token");

            using Result = Detail::ResultType<WorkFunc, std::integral_constant<bool, kEpectsToken>>::type;

            auto wrappedFunc = [wf = std::forward<WorkF>(work)](const std::atomic_bool& token) {
                if constexpr (std::is_invocable_v<WorkFunc, const std::atomic_bool&>)
                {
                    return wf(token);
                }
                else
                {
                    return wf();
                }
            };

            if constexpr (std::is_void_v<Result>)
            {
                static_assert(
                    std::is_same_v<CompletionFunc, std::nullptr_t> || std::is_invocable_v<CompletionFunc>,
                    "Completion function must take no arguments for void work");
            }
            else
            {
                static_assert(
                    !std::is_same_v<CompletionFunc, std::nullptr_t>,
                    "Work returning a value needs a completion function to receive it");
                static_assert(std::is_invocable_v<CompletionFunc, Result>, "Completion function must match work result type");
            }

            auto job = std::make_shared<Detail::JobImpl<Result>>(std::move(wrappedFunc), std::forward<CompletionF>(completion));
            {
                std::lock_guard lock(_mtx);
                _jobs.push_back(job);
                _pending.push_back(job);
            }
            _cv.notify_one();

            return Job(job);
        }

        void dispatchCompleted();

        // NOTE: We don't want to use all available threads, this is for background work only.
        // Adjust the number of threads if needed.
        static constexpr size_t kMaxConcurrentJobs = 2u;

    private:
        void processJobs(size_t threadIndex);

        std::mutex _mtx;
        std::array<std::thread, kMaxConcurrentJobs> _workThreads;
        std::condition_variable _cv;
        std::vector<std::shared_ptr<Detail::JobBase>> _jobs;
        std::deque<std::shared_ptr<Detail::JobBase>> _pending;
        bool _shouldStop = false;
    };

} // namespace OpenRCT2
