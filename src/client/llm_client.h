#pragma once

#include <nlohmann/json.hpp>

class LLMClient {
public:
    virtual ~LLMClient() = default;

    // User messages may include an images array of Base64 strings.
    virtual nlohmann::json chat(const nlohmann::json& messages,
                                const nlohmann::json& tools = nlohmann::json::array()) = 0;
};
