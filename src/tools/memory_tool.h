#pragma once

#include "tool.h"
#include <string>
#include <nlohmann/json.hpp>

using namespace std;

// Tool lưu trữ ký ức dài hạn của Agent vào file JSON (memory_save)
class MemorySaveTool : public Tool {
private:
    string storageFilePath;

public:
    explicit MemorySaveTool(const string& filePath = "agent_memory.json");

    string name() const override;
    string description() const override;
    nlohmann::json exec(nlohmann::json& args) override;
    nlohmann::json parameters() const override;

    ~MemorySaveTool() override = default;
};

// Tool truy xuất lại ký ức đã lưu (memory_search) giúp AI nhớ thông tin qua nhiều phiên
class MemorySearchTool : public Tool {
private:
    string storageFilePath;

public:
    explicit MemorySearchTool(const string& filePath = "agent_memory.json");

    string name() const override;
    string description() const override;
    nlohmann::json exec(nlohmann::json& args) override;
    nlohmann::json parameters() const override;

    ~MemorySearchTool() override = default;
};
