#pragma once

#include <string>
#include <vector>
#include <nlohmann/json.hpp>

using namespace std;

class LLMClient {
public:
    // Hàm thuần ảo giao tiếp với LLM (hỗ trợ cả tin nhắn text-only và multimodal có kèm mảng "images")
    virtual nlohmann::json chat(
        const nlohmann::json& messages, 
        const nlohmann::json& tools = nlohmann::json::array()
    ) = 0;

    // Hàm tiện ích tạo message chỉ có văn bản (Text-only)
    static nlohmann::json createTextMessage(const string& role, const string& content) {
        return {
            {"role", role},
            {"content", content}
        };
    }

    // Hàm tiện ích tạo message đa phương thức (Multimodal: văn bản + danh sách ảnh base64 hoặc đường dẫn file)
    static nlohmann::json createMultimodalMessage(
        const string& role,
        const string& content,
        const vector<string>& images
    ) {
        return {
            {"role", role},
            {"content", content},
            {"images", images}
        };
    }

    virtual ~LLMClient() = default;
};
