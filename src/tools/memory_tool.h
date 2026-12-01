#pragma once

#include "tool.h"
#include <filesystem>
#include <memory>

struct sqlite3;

class MemoryStore {
public:
    explicit MemoryStore(const std::filesystem::path& path);
    ~MemoryStore();

    void save(const std::string& key, const std::string& value);
    nlohmann::json search(const std::string& query) const;

private:
    struct CloseDb { void operator()(sqlite3* db) const noexcept; };
    std::unique_ptr<sqlite3, CloseDb> database_;
};

class MemoryTool : public Tool {
public:
    enum class Mode { Save, Search };

    MemoryTool(MemoryStore& store, Mode mode) : store_(store), mode_(mode) {}
    std::string name() const override;
    std::string description() const override;
    nlohmann::json parameters() const override;
    nlohmann::json exec(nlohmann::json& args) override;
    bool mutatesState() const override { return mode_ == Mode::Save; }

private:
    MemoryStore& store_;
    Mode mode_;
};
