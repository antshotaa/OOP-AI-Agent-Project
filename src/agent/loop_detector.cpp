#include "loop_detector.h"

bool LoopDetector::isLoop(const string& toolName, const nlohmann::json& args){
    nlohmann::json currentCall = {
        {"name", toolName},
        {"arguments", args}
    };

    if (!_lastCalls.is_array()) {
        _lastCalls = nlohmann::json::array();
    }

    int repeatCount = 0;
    for (const auto& prev : _lastCalls) {
        if (prev == currentCall) {
            ++repeatCount;
        }
    }

    _lastCalls.push_back(currentCall);
    // Keep a bounded window of recent tool calls to detect both A->A and A->B->A->B loops.
    constexpr size_t kWindowSize = 12;
    if (_lastCalls.size() > kWindowSize) {
        _lastCalls.erase(_lastCalls.begin());
    }

    _currentLoop = repeatCount;
    return repeatCount >= _maxLoop;
}
