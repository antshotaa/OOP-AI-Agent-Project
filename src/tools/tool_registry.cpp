#include "tool_registry.h"

bool ToolRegistry::registerTool(unique_ptr<Tool> tool){
    if (!tool) return false; 
    for (const unique_ptr<Tool> &t :tools) { // nếu đã có tool rồi thì k thêm nữa
        if (t->name() == tool->name()){
            return false;
        }
    }
    tools.push_back(move(tool));
    return true;
}

void ToolRegistry::allowTool(const string& name) {
    _deniedTools.erase(name);
    _allowedTools.insert(name);
}

void ToolRegistry::denyTool(const string& name) {
    _allowedTools.erase(name);
    _deniedTools.insert(name);
}

void ToolRegistry::clearPolicies() {
    _allowedTools.clear();
    _deniedTools.clear();
}

bool ToolRegistry::isToolAllowed(const string& name) const {
    if (_deniedTools.count(name) > 0) {
        return false;
    }
    if (!_allowedTools.empty() && _allowedTools.count(name) == 0) {
        return false;
    }
    return true;
}

Tool* ToolRegistry::getTool(const string& name){
    if (!isToolAllowed(name)) {
        return nullptr;
    }
    for (const unique_ptr<Tool> &t :tools){ // lấy tool đơn giản
        if (t->name() == name){
            return t.get();
        }
    }
    return NULL;
}

nlohmann::json ToolRegistry::getToolDefinitions() const{
    nlohmann::json definitions = nlohmann::json::array(); // tạo mảng json rỗng để điền thông tin vào
    for (const unique_ptr<Tool>&t: tools){
        if (!isToolAllowed(t->name())) {
            continue;
        }
        definitions.push_back({
            {"type", "function"},
            {"function", {
                {"name", t->name()},
                {"description", t->description()},
                {"parameters", t->parameters()}
            }}
        });
    }
    return definitions;
}