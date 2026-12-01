#include "tool_registry.h"
#include <utility>

bool ToolPolicy::permits(const std::string& name) const {
    return !deny.contains(name) && (allow.empty() || allow.contains(name));
}

ToolRegistry::ToolRegistry(ToolPolicy policy) : policy_(std::move(policy)) {}

bool ToolRegistry::registerTool(std::unique_ptr<Tool> tool) {
    if (!tool) return false;
    const auto name = tool->name();
    return !name.empty() && tools_.try_emplace(name, std::move(tool)).second;
}

Tool* ToolRegistry::getTool(const std::string& name) const {
    const auto& key = name == "Calculator" ? std::string("calculator") : name;
    if (!policy_.permits(key)) return nullptr;
    const auto it = tools_.find(key);
    return it == tools_.end() ? nullptr : it->second.get();
}

nlohmann::json ToolRegistry::getToolDefinitions() const {
    auto definitions = nlohmann::json::array();
    for (const auto& [name, tool] : tools_) {
        if (!policy_.permits(name)) continue;
        definitions.push_back({
            {"type", "function"},
            {"function", {{"name", name}, {"description", tool->description()},
                          {"parameters", tool->parameters()}}}
        });
    }
    return definitions;
}
