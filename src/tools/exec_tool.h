#pragma once

#include "tool.h"

class ExecTool : public Tool {
public:
    std::string name() const override;
    std::string description() const override;
    nlohmann::json parameters() const override;
    nlohmann::json exec(nlohmann::json& args) override;
};
