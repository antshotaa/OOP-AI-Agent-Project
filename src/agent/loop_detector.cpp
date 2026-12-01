#include "loop_detector.h"
#include <stdexcept>

LoopDetector::LoopDetector(LoopThresholds thresholds) : thresholds_(thresholds) {
    if (thresholds_.warning < 2 || thresholds_.critical <= thresholds_.warning ||
        thresholds_.critical > 100) {
        throw std::invalid_argument("Loop thresholds require 2 <= warning < critical <= 100");
    }
}

std::optional<LoopNotice> LoopDetector::observe(const std::string& toolName, const nlohmann::json& args) {
    recent_.push_back({toolName, args});
    if (recent_.size() > thresholds_.critical * 2) recent_.pop_front();

    const auto n = recent_.size();
    unsigned repetitions = 1;
    while (repetitions < n && recent_[n - 1 - repetitions] == recent_.back()) ++repetitions;
    if (repetitions >= thresholds_.warning) {
        return LoopNotice{"repeat", repetitions >= thresholds_.critical};
    }

    if (n >= 4 && !(recent_[n - 1] == recent_[n - 2])) {
        unsigned pairs = 1;
        while (2 * (pairs + 1) <= n && recent_[n - 1 - 2 * pairs] == recent_[n - 1] &&
               recent_[n - 2 - 2 * pairs] == recent_[n - 2]) {
            ++pairs;
        }
        if (pairs >= thresholds_.warning) {
            return LoopNotice{"ping-pong", pairs >= thresholds_.critical};
        }
    }
    return std::nullopt;
}
