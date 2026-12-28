#pragma once
// allAtOnce: many slow, independent jobs (circuits finding their rest) on as many threads as there are cores, no more.
#include <algorithm>
#include <atomic>
#include <functional>
#include <thread>
#include <vector>

namespace zurra
{

inline void allAtOnce (int jobs, const std::function<void (int)>& job)
{
    std::atomic<int> next { 0 };
    const auto work = [&] { for (int i = next++; i < jobs; i = next++) job (i); };
    std::vector<std::thread> helpers;
    const int threads = std::min (jobs, (int) std::clamp (std::thread::hardware_concurrency(), 1u, 16u));
    for (int t = 1; t < threads; ++t) helpers.emplace_back (work);
    work();
    for (auto& h : helpers) h.join();
}

} // namespace zurra
