#pragma once

#include "tool.h"

class WebSearchTool : public Tool {
public:
    explicit WebSearchTool(std::string baseUrl);
    std::string name() const override;
    std::string description() const override;
    nlohmann::json parameters() const override;
    nlohmann::json exec(nlohmann::json& args) override;

private:
    std::string endpoint_;
};
