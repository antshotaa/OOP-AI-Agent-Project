#include "loop_detector.h"
#include <algorithm>

using namespace std;

LoopDetector::LoopDetector(int warningThreshold, int criticalThreshold)
    : _warningThreshold(max(1, warningThreshold)),
      _maxLoop(max(warningThreshold, criticalThreshold)) {}

string LoopDetector::makeSignature(const string& toolName, const nlohmann::json& args) {
    // dump() trong nlohmann::json tự sắp xếp key theo thứ tự alphabet nên so sánh rất chuẩn
    return toolName + "|" + args.dump();
}

int LoopDetector::countGenericRepeat() const {
    if (_history.empty()) return 0;
    const string& latestSig = _history.back().signature;
    int count = 0;
    for (auto it = _history.rbegin(); it != _history.rend(); ++it) {
        if (it->signature == latestSig) {
            count++;
        } else {
            break;
        }
    }
    return count;
}

int LoopDetector::countPingPongCycles() const {
    size_t n = _history.size();
    if (n < 4) return 0;
    const string& sigB = _history[n - 1].signature;
    const string& sigA = _history[n - 2].signature;
    if (sigA == sigB) return 0;

    int pairMatches = 0;
    for (size_t i = n; i >= 2; i -= 2) {
        if (_history[i - 1].signature == sigB && _history[i - 2].signature == sigA) {
            pairMatches++;
        } else {
            break;
        }
    }
    // Trả về số lượt lặp hiệu dụng của chu kỳ A <-> B
    return pairMatches;
}

LoopStatus LoopDetector::checkLoop(const string& toolName, const nlohmann::json& args) {
    string canonical = args.dump();
    string sig = makeSignature(toolName, args);
    _history.push_back({toolName, canonical, sig});

    if (_history.size() > _historyWindow) {
        _history.erase(_history.begin());
    }

    int genericRepeat = countGenericRepeat();
    int pingPongPairs = countPingPongCycles();

    // Chu kỳ ping-pong A->B lặp lại liên tiếp từ 2 lần trở lên cũng là dấu hiệu lặp vô hạn
    int pingPongEffective = (pingPongPairs >= 2) ? (pingPongPairs * 2 - 1) : 0;
    _currentLoop = max(genericRepeat, pingPongEffective);

    if (genericRepeat >= _maxLoop) {
        _lastReason = "Critical generic repeat: tool '" + toolName + "' called " +
                      to_string(genericRepeat) + " times consecutively with identical arguments.";
        return LoopStatus::Critical;
    }
    if (pingPongEffective >= _maxLoop) {
        _lastReason = "Critical ping-pong loop detected involving tool '" + toolName +
                      "' (" + to_string(pingPongPairs) + " alternating cycles).";
        return LoopStatus::Critical;
    }
    if (genericRepeat >= _warningThreshold) {
        _lastReason = "Warning generic repeat: tool '" + toolName + "' repeated " +
                      to_string(genericRepeat) + " times.";
        return LoopStatus::Warning;
    }
    if (pingPongEffective >= _warningThreshold) {
        _lastReason = "Warning ping-pong loop detected involving tool '" + toolName + "'.";
        return LoopStatus::Warning;
    }

    _lastReason.clear();
    return LoopStatus::None;
}

bool LoopDetector::isLoop(const string& toolName, const nlohmann::json& args) {
    return checkLoop(toolName, args) == LoopStatus::Critical;
}

void LoopDetector::reset() {
    _history.clear();
    _currentLoop = 0;
    _lastReason.clear();
}

string LoopDetector::getLastReason() const {
    return _lastReason;
}

int LoopDetector::getCurrentStreak() const {
    return _currentLoop;
}
