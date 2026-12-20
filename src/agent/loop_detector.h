#pragma once

#include <string>
#include <nlohmann/json.hpp>
using namespace std;

enum class LoopStatus {
    None,
    Warning,
    Critical
};

class LoopDetector{
private:
    int _currentLoop = 0;
    int _warningThreshold = 3;
    int _maxLoop = 5;
    nlohmann::json _lastCalls = nlohmann::json::array();
public:
    explicit LoopDetector(int warningThreshold = 3, int criticalThreshold = 5);
    LoopStatus checkLoop(const string& toolName, const nlohmann::json& args);
    bool isLoop(const string& toolName, const nlohmann::json& args);
};