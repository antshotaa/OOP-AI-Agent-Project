#pragma once

#include "llm_client.h"

class OllamaClient : public LLMClient {
public:
    OllamaClient(std::string url = "http://127.0.0.1:11434", std::string model = "qwen2.5:3b",
                 double temperature = 0.0, int maxTokens = 512, long timeoutSeconds = 120);

    nlohmann::json chat(const nlohmann::json& messages,
                        const nlohmann::json& tools = nlohmann::json::array()) override;
    const std::string& getModel() const { return model_; }

private:
    std::string endpoint_;
    std::string model_;
    double temperature_;
    int maxTokens_;
    long timeoutSeconds_;
};
