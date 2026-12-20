#include "openai_client.h"

#include <curl/curl.h>
#include <iostream>

namespace {

size_t openAiWriteCallback(void* contents, size_t size, size_t nmemb, void* userp) {
    const size_t totalSize = size * nmemb;
    auto* response = static_cast<std::string*>(userp);
    response->append(static_cast<char*>(contents), totalSize);
    return totalSize;
}

std::string normalizeChatCompletionsUrl(std::string baseUrl) {
    while (!baseUrl.empty() && baseUrl.back() == '/') {
        baseUrl.pop_back();
    }
    const std::string suffix = "/v1/chat/completions";
    if (baseUrl.size() >= suffix.size() &&
        baseUrl.compare(baseUrl.size() - suffix.size(), suffix.size(), suffix) == 0) {
        return baseUrl;
    }
    if (baseUrl.size() >= 3 && baseUrl.compare(baseUrl.size() - 3, 3, "/v1") == 0) {
        return baseUrl + "/chat/completions";
    }
    return baseUrl + suffix;
}

// Convert Ollama-style history/tool messages to OpenAI-compatible format.
nlohmann::json toOpenAIMessages(const nlohmann::json& messages) {
    nlohmann::json out = nlohmann::json::array();
    if (!messages.is_array()) {
        return out;
    }

    for (const auto& msg : messages) {
        if (!msg.is_object()) {
            continue;
        }
        nlohmann::json converted = msg;
        if (converted.contains("images") && converted["images"].is_array() &&
            !converted["images"].empty() && converted.contains("content") &&
            converted["content"].is_string()) {
            nlohmann::json parts = nlohmann::json::array();
            parts.push_back({{"type", "text"}, {"text", converted["content"].get<std::string>()}});
            for (const auto& img : converted["images"]) {
                if (img.is_string()) {
                    parts.push_back({
                        {"type", "image_url"},
                        {"image_url", {{"url", "data:image/png;base64," + img.get<std::string>()}}}
                    });
                }
            }
            converted["content"] = parts;
            converted.erase("images");
        }
        out.push_back(std::move(converted));
    }
    return out;
}

// Normalize OpenAI response into the {"message": {...}} shape expected by AgentLoop.
nlohmann::json normalizeOpenAIResponse(const nlohmann::json& raw) {
    if (!raw.is_object()) {
        return {{"error", "Invalid JSON response from OpenAI-compatible endpoint."}};
    }
    if (raw.contains("error")) {
        if (raw["error"].is_string()) {
            return {{"error", raw["error"].get<std::string>()}};
        }
        if (raw["error"].is_object() && raw["error"].contains("message") &&
            raw["error"]["message"].is_string()) {
            return {{"error", raw["error"]["message"].get<std::string>()}};
        }
        return {{"error", raw["error"].dump()}};
    }
    if (!raw.contains("choices") || !raw["choices"].is_array() || raw["choices"].empty() ||
        !raw["choices"][0].is_object() || !raw["choices"][0].contains("message") ||
        !raw["choices"][0]["message"].is_object()) {
        return {{"error", "OpenAI response missing choices[0].message."}};
    }

    nlohmann::json msg = raw["choices"][0]["message"];
    if (msg.contains("tool_calls") && msg["tool_calls"].is_array()) {
        for (auto& tc : msg["tool_calls"]) {
            if (tc.is_object() && tc.contains("function") && tc["function"].is_object()) {
                auto& fn = tc["function"];
                if (fn.contains("arguments") && fn["arguments"].is_string()) {
                    try {
                        fn["arguments"] = nlohmann::json::parse(fn["arguments"].get<std::string>());
                    } catch (...) {
                        fn["arguments"] = nlohmann::json::object();
                    }
                }
            }
        }
    }

    return {{"message", std::move(msg)}};
}

} // namespace

OpenAIClient::OpenAIClient(
    std::string baseUrl,
    std::string apiKey,
    std::string model,
    double temperature,
    int maxTokens
) :
    _baseUrl(std::move(baseUrl)),
    _apiKey(std::move(apiKey)),
    _model(std::move(model)),
    _temperature(temperature),
    _maxTokens(maxTokens)
{
}

nlohmann::json OpenAIClient::chat(
    const nlohmann::json& messages,
    const nlohmann::json& tools
) {
    nlohmann::json request = {
        {"model", _model},
        {"messages", toOpenAIMessages(messages)},
        {"temperature", _temperature},
        {"max_tokens", _maxTokens},
        {"stream", false}
    };

    if (tools.is_array() && !tools.empty()) {
        request["tools"] = tools;
    }

    const std::string body = request.dump();
    std::string answer;

    CURL* curl = curl_easy_init();
    if (!curl) {
        return {{"error", "Failed to initialize CURL."}};
    }

    struct curl_slist* headers = nullptr;
    headers = curl_slist_append(headers, "Content-Type: application/json");
    if (!_apiKey.empty()) {
        const std::string authHeader = "Authorization: Bearer " + _apiKey;
        headers = curl_slist_append(headers, authHeader.c_str());
    }

    const std::string url = normalizeChatCompletionsUrl(_baseUrl);
    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
    curl_easy_setopt(curl, CURLOPT_POST, 1L);
    curl_easy_setopt(curl, CURLOPT_POSTFIELDS, body.c_str());
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 15L);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 300L);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, openAiWriteCallback);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &answer);

    const CURLcode res = curl_easy_perform(curl);
    curl_slist_free_all(headers);

    if (res != CURLE_OK) {
        const std::string err = curl_easy_strerror(res);
        curl_easy_cleanup(curl);
        return {{"error", err}};
    }

    curl_easy_cleanup(curl);

    try {
        return normalizeOpenAIResponse(nlohmann::json::parse(answer));
    } catch (const nlohmann::json::parse_error& e) {
        return {{"error", std::string("JSON parse error: ") + e.what()}};
    }
}

nlohmann::json OpenAIClient::chatWithImage(
    const nlohmann::json& messages,
    const std::string& imageBase64,
    const nlohmann::json& tools
) {
    nlohmann::json copy = messages;
    if (copy.is_array() && !copy.empty() && copy.back().is_object()) {
        copy.back()["images"] = nlohmann::json::array({imageBase64});
    }
    return chat(copy, tools);
}
