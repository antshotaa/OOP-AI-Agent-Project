#pragma once
#include <string>
#include <vector>
#include <nlohmann/json.hpp>

using namespace std;

enum class LoopStatus {
    None,
    Warning,
    Critical
};

class LoopDetector {
private:
    struct ToolCallRecord {
        string toolName;
        string canonicalArgs;
        string signature;
    };

    int _currentLoop = 0;
    int _warningThreshold = 3;
    int _maxLoop = 5;
    size_t _historyWindow = 20;
    string _lastReason;
    vector<ToolCallRecord> _history;

    static string makeSignature(const string& toolName, const nlohmann::json& args);
    int countGenericRepeat() const;
    int countPingPongCycles() const;

public:
    explicit LoopDetector(int warningThreshold = 3, int criticalThreshold = 5);
    LoopStatus checkLoop(const string& toolName, const nlohmann::json& args);
    bool isLoop(const string& toolName, const nlohmann::json& args);
    void reset();
    string getLastReason() const;
    int getCurrentStreak() const;
};
