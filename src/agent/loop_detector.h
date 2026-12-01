#pragma once

#include <deque>
#include <optional>
#include <string>
#include <nlohmann/json.hpp>

struct LoopThresholds {
    unsigned warning = 2;
    unsigned critical = 3;
};

struct LoopNotice {
    std::string pattern;
    bool critical;
};

class LoopDetector {
public:
    explicit LoopDetector(LoopThresholds thresholds = {});
    std::optional<LoopNotice> observe(const std::string& toolName, const nlohmann::json& args);

private:
    struct Call {
        std::string toolName;
        nlohmann::json args;
        bool operator==(const Call&) const = default;
    };

    LoopThresholds thresholds_;
    std::deque<Call> recent_;
};
