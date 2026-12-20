#pragma once

#include <string>
#include <nlohmann/json.hpp>

using namespace std;

class LLMClient {
public:
    // hàm thuẩn ảo, đại khái là để bắt buộc các lớp con kế thừa lớp này phải khai báo và cài đặt 1 hàm chat() riêng của lớp đấy, không khai báo thì lỗi
    virtual nlohmann::json chat(
        const nlohmann::json& messages, 
        const nlohmann::json& tools = nlohmann::json::array()
    ) = 0;

    // Multimodal helper: attaches a base64-encoded image to the latest user message.
    virtual nlohmann::json chatWithImage(
        const nlohmann::json& messages,
        const std::string& imageBase64,
        const nlohmann::json& tools = nlohmann::json::array()
    ) {
        nlohmann::json copy = messages;
        if (copy.is_array() && !copy.empty() && copy.back().is_object()) {
            copy.back()["images"] = nlohmann::json::array({imageBase64});
        }
        return chat(copy, tools);
    }

    virtual ~LLMClient() = default;
};
