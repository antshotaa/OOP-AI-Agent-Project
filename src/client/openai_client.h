#pragma once

#include "llm_client.h"
#include <string>

// OpenAI-compatible client (works with Strata, vLLM, OpenAI, Groq, OpenRouter).
class OpenAIClient : public LLMClient {
private:
    std::string _baseUrl;
    std::string _apiKey;
    std::string _model;
    double _temperature;
    int _maxTokens;

public:
    OpenAIClient(
        std::string baseUrl,
        std::string apiKey,
        std::string model,
        double temperature = 0.7,
        int maxTokens = 2048
    );

    nlohmann::json chat(
        const nlohmann::json& messages,
        const nlohmann::json& tools = nlohmann::json::array()
    ) override;

    nlohmann::json chatWithImage(
        const nlohmann::json& messages,
        const std::string& imageBase64,
        const nlohmann::json& tools = nlohmann::json::array()
    ) override;
};
