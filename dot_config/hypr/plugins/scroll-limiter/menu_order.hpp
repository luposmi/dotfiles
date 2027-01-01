#pragma once

#include <algorithm>
#include <cstddef>
#include <string>
#include <vector>

// The menus from the lowest to the highest, after the shell has sent the open ones. Those that it does not name
// anymore are closing, and can still be seen: each stays below all that were above it, or else right above the others
// that it was above, so that one that has just opened is higher.
inline std::vector<std::string> nextMenuOrder(const std::vector<std::string>& before, const std::vector<std::string>& open) {
    std::vector<std::string> order;
    for (const auto& menu : open) {
        std::erase(order, menu); // Named twice: the last one counts
        order.push_back(menu);
    }
    const auto place = [&](const std::string& menu) { return std::size_t(std::ranges::find(order, menu) - order.begin()); };
    for (std::size_t i = before.size(); i-- > 0;) {
        if (place(before[i]) < order.size())
            continue;
        auto lowest = order.size();
        for (std::size_t above = i + 1; above < before.size(); ++above)
            lowest = std::min(lowest, place(before[above]));
        if (lowest == order.size()) {
            lowest = 0;
            for (std::size_t below = 0; below < i; ++below)
                if (place(before[below]) < order.size())
                    lowest = std::max(lowest, place(before[below]) + 1);
        }
        order.insert(order.begin() + lowest, before[i]);
    }
    return order;
}
