#pragma once

#include "llm_client.h"
#include <string>
#include <vector>

using namespace std;

class OllamaClient : public LLMClient {
private:
    string _base_url;    // url để kết nối với ollama api
    string _model;       // model ollama kèm với version
    double _temperature; // dùng làm yếu tố ngẫu nhiên trong câu trả lời của AI
    int _max_tokens;     // max_tokens càng nhỏ thì câu trả lời của AI càng ngắn

    // Hàm phụ trợ chuẩn hóa danh sách messages (tự động chuyển đường dẫn file ảnh sang base64 nếu cần)
    nlohmann::json prepareMessages(const nlohmann::json& messages) const;

public: 
    OllamaClient();
    OllamaClient(string url, string m, double temp, int tok);

    nlohmann::json chat(
        const nlohmann::json& messages,
        const nlohmann::json& tools = nlohmann::json::array()
    ) override;

    // Hàm đọc file ảnh từ ổ cứng và mã hóa sang chuỗi Base64 phục vụ Multimodal
    static string encodeImageToBase64(const string& imagePath);

    // Hàm gọi chat trực tiếp cho cả Text-only và Multimodal (truyền kèm danh sách đường dẫn ảnh)
    nlohmann::json chatWithImages(
        const string& prompt,
        const vector<string>& imagePaths = {},
        const nlohmann::json& history = nlohmann::json::array(),
        const nlohmann::json& tools = nlohmann::json::array()
    );

    string getUrl();
    string getModel();
    double getTemp();
    int getTokens();
};
