#pragma once
#include "tool.h"
#include <memory>
#include <unordered_set>
#include <vector>

class ToolRegistry {
private:
    vector<unique_ptr<Tool>> tools;
    std::unordered_set<string> _allowedTools;
    std::unordered_set<string> _deniedTools;

public:
    bool registerTool(unique_ptr<Tool> tool);
    void allowTool(const string& name);
    void denyTool(const string& name);
    void clearPolicies();
    bool isToolAllowed(const string& name) const;

    Tool* getTool(const string& name);
    nlohmann::json getToolDefinitions() const;
};