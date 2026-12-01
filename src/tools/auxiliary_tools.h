#pragma once

#include "file_manager.h"
#include "tool.h"

class TimeTool : public Tool {
public:
    std::string name() const override;
    std::string description() const override;
    nlohmann::json parameters() const override;
    nlohmann::json exec(nlohmann::json& args) override;
};

class EditFileTool : public Tool {
public:
    explicit EditFileTool(FileManager& files) : files_(files) {}
    std::string name() const override;
    std::string description() const override;
    nlohmann::json parameters() const override;
    nlohmann::json exec(nlohmann::json& args) override;
    bool mutatesState() const override { return true; }

private:
    FileManager& files_;
};

class ImageInfoTool : public Tool {
public:
    explicit ImageInfoTool(const FileManager& files) : files_(files) {}
    std::string name() const override;
    std::string description() const override;
    nlohmann::json parameters() const override;
    nlohmann::json exec(nlohmann::json& args) override;

private:
    const FileManager& files_;
};
