#pragma once

#include "tool.h"
#include <map>
#include <memory>
#include <set>

struct ToolPolicy {
    std::set<std::string> allow;
    std::set<std::string> deny;

    bool permits(const std::string& name) const;
};

class ToolRegistry {
public:
    explicit ToolRegistry(ToolPolicy policy = {});
    bool registerTool(std::unique_ptr<Tool> tool);
    Tool* getTool(const std::string& name) const;
    nlohmann::json getToolDefinitions() const;

private:
    ToolPolicy policy_;
    std::map<std::string, std::unique_ptr<Tool>> tools_;
};
