#pragma once

#include "tools/file_manager.h"
#include "tools/memory_tool.h"
#include "tools/tool_registry.h"

#include <filesystem>
#include <string_view>

struct ToolSettings {
    ToolPolicy policy;
    std::string searxngUrl;
};

std::filesystem::path createRunDirectory(const std::filesystem::path& parent, std::string_view prefix);

class Environment {
public:
    virtual ~Environment() = default;
    virtual FileManager& files() = 0;
    virtual const ToolRegistry& registry() const = 0;
};

class NativeEnvironment : public Environment {
public:
    NativeEnvironment(const std::filesystem::path& workspace, const ToolSettings& settings);
    FileManager& files() override { return files_; }
    const ToolRegistry& registry() const override { return registry_; }

private:
    FileManager files_;
    MemoryStore memory_;
    ToolRegistry registry_;
};

class SandboxEnvironment : public Environment {
public:
    SandboxEnvironment(const std::filesystem::path& parent, const ToolSettings& settings);
    FileManager& files() override { return workspace_.files(); }
    const ToolRegistry& registry() const override { return workspace_.registry(); }

private:
    NativeEnvironment workspace_;
};
