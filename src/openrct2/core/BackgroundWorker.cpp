/*****************************************************************************
 * Copyright (c) 2014-2026 OpenRCT2 developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/OpenRCT2/OpenRCT2
 *
 * OpenRCT2 is licensed under the GNU General Public License version 3.
 *****************************************************************************/

#include "BackgroundWorker.hpp"

#include "../platform/Platform.h"

#include <algorithm>
#include <format>
#include <sfl/small_vector.hpp>

namespace OpenRCT2
{
    BackgroundWorker::BackgroundWorker()
    {
        const size_t threadsAvailable = std::clamp<size_t>(std::thread::hardware_concurrency(), 1u, kMaxConcurrentJobs);
        for (size_t i = 0u; i < threadsAvailable; ++i)
        {
            _workThreads[i] = std::thread(&BackgroundWorker::processJobs, this, i);
        }
    }

    BackgroundWorker::~BackgroundWorker()
    {
        {
            std::lock_guard lock(_mtx);
            _shouldStop = true;
            for (auto& job : _jobs)
            {
                job->cancel();
            }
        }
        _cv.notify_all();
        for (auto& thread : _workThreads)
        {
            if (thread.joinable())
            {
                thread.join();
            }
        }
    }

    void BackgroundWorker::dispatchCompleted()
    {
        // Moving discarded jobs to a local variable lets them destruct outside of the lock
        sfl::small_vector<std::shared_ptr<Detail::JobBase>, 1> completed, discarded;

        {
            std::lock_guard lock(_mtx);

            auto output = _jobs.begin();
            for (auto input = _jobs.begin(); input != _jobs.end(); ++input)
            {
                if (!(*input)->isValid())
                {
                    discarded.push_back(std::move(*input));
                }
                else if ((*input)->isCompleted())
                {
                    completed.push_back(std::move(*input));
                }
                else
                {
                    // Compact the vector
                    if (input != output)
                    {
                        *output = std::move(*input);
                    }
                    ++output;
                }
            }
            _jobs.erase(output, _jobs.end());
        }

        for (auto& job : completed)
        {
            job->dispatch();
        }
    }

    void BackgroundWorker::processJobs(size_t threadIndex)
    {
        Platform::SetThreadName(std::format("BG Worker #{}", threadIndex + 1).c_str());

        while (true)
        {
            std::shared_ptr<Detail::JobBase> job;
            {
                std::unique_lock lock(_mtx);
                _cv.wait(lock, [this] { return !_pending.empty() || _shouldStop; });

                if (_shouldStop)
                {
                    break;
                }

                job = std::move(_pending.front());
                _pending.pop_front();
            }
            job->run();
        }
    }
} // namespace OpenRCT2
