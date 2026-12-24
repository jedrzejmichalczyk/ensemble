// Many hands make light work: things that do not depend on each other are made side by side. In a browser there is one hand.
#pragma once
#include <algorithm>
#include <atomic>
#include <thread>
#include <vector>
#include "engine/host.h"

namespace engine {

template <typename Work>
void manyHands(size_t count, const Work& work) {        // calls work(0) .. work(count - 1), in any order
    std::atomic<size_t> next{0};
    auto run = [&] { for (size_t i; (i = next++) < count;) work(i); };
    std::vector<std::thread> hands;
    if (!kBrowser) for (size_t i = 1; i < std::min<size_t>(std::clamp(std::thread::hardware_concurrency(), 1u, 8u), count); ++i) hands.emplace_back(run);
    run();
    for (auto& t : hands) t.join();
}

}  // namespace engine
