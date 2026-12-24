#pragma once
#include "tool.h"
#include <string>
#include <nlohmann/json.hpp>

using namespace std;

class MemorySaveTool : public Tool {
private:
    string dbFilePath;
public:
    explicit MemorySaveTool(const string& filePath = "agent_memory.db");
    string name() const override;
    string description() const override;
    nlohmann::json exec(nlohmann::json& args) override;
    nlohmann::json parameters() const override;
    ~MemorySaveTool() override = default;
};

class MemorySearchTool : public Tool {
private:
    string dbFilePath;
public:
    explicit MemorySearchTool(const string& filePath = "agent_memory.db");
    string name() const override;
    string description() const override;
    nlohmann::json exec(nlohmann::json& args) override;
    nlohmann::json parameters() const override;
    ~MemorySearchTool() override = default;
};

class MemoryDeleteTool : public Tool {
private:
    string dbFilePath;
public:
    explicit MemoryDeleteTool(const string& filePath = "agent_memory.db");
    string name() const override;
    string description() const override;
    nlohmann::json exec(nlohmann::json& args) override;
    nlohmann::json parameters() const override;
    ~MemoryDeleteTool() override = default;
};
