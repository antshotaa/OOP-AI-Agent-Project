#include <string>
#include <vector>
#include <fstream>
#include <filesystem>
#include <nlohmann/json.hpp>
#include <iostream>
#include <curl/curl.h>
#include "ollama_client.h"
#include "../tools/tool_registry.h"
#include "../tools/calc_tool.h"

using namespace std;
namespace fs = filesystem;

OllamaClient::OllamaClient(
    string url, 
    string m, 
    double temp, 
    int tok
){
    _base_url = url;
    _model = m;
    _temperature = temp;
    _max_tokens = tok;
}

OllamaClient::OllamaClient(){
    _base_url = "http://localhost:11434"; 

    // linh hoạt model mỗi khi chuyển môi trường giữa máy cá nhân và kaggle (vì kaggle là linux)
    #ifdef _WIN32
        _model = "qwen2.5:3b"; 
    #else
        _model = "qwen3.8:27b";
    #endif

    _temperature = 0.7; // số này tùy chỉnh
    _max_tokens = 2048; // tùy
}

string OllamaClient::getUrl(){
    return _base_url;
}

string OllamaClient::getModel(){
    return _model;
}

double OllamaClient::getTemp(){
    return _temperature;
}

int OllamaClient::getTokens(){
    return _max_tokens;
}

size_t WriteCallback( // libcurl bắt phải có hàm này để viết response
    void* contents,   
    size_t size,
    size_t nmemb,
    void* userp
) {
    size_t totalSize = size * nmemb;

    char* data = static_cast<char*>(contents);
    string* response = static_cast<string*>(userp);

    response->append(data, totalSize);

    return totalSize;
}

string OllamaClient::encodeImageToBase64(const string& imagePath) {
    ifstream file(imagePath, ios::binary);
    if (!file.is_open()) {
        return "";
    }

    vector<unsigned char> buffer(
        (istreambuf_iterator<char>(file)),
        istreambuf_iterator<char>()
    );

    if (buffer.empty()) {
        return "";
    }

    static const string base64_chars =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZ"
        "abcdefghijklmnopqrstuvwxyz"
        "0123456789+/";

    string encoded;
    encoded.reserve(((buffer.size() + 2) / 3) * 4);

    int val = 0;
    int valb = -6;
    for (unsigned char c : buffer) {
        val = (val << 8) + c;
        valb += 8;
        while (valb >= 0) {
            encoded.push_back(base64_chars[(val >> valb) & 0x3F]);
            valb -= 6;
        }
    }
    if (valb > -6) {
        encoded.push_back(base64_chars[((val << 8) >> (valb + 8)) & 0x3F]);
    }
    while (encoded.size() % 4) {
        encoded.push_back('=');
    }

    return encoded;
}

nlohmann::json OllamaClient::prepareMessages(const nlohmann::json& messages) const {
    if (!messages.is_array()) {
        return messages;
    }

    nlohmann::json normalized = nlohmann::json::array();

    for (const auto& msg : messages) {
        nlohmann::json item = msg;

        // Hỗ trợ trường hợp truyền "image_path" đơn lẻ -> tự chuyển sang mảng "images" base64
        if (item.contains("image_path") && item["image_path"].is_string()) {
            string path = item["image_path"].get<string>();
            string b64 = encodeImageToBase64(path);
            if (!b64.empty()) {
                if (!item.contains("images") || !item["images"].is_array()) {
                    item["images"] = nlohmann::json::array();
                }
                item["images"].push_back(b64);
            }
            item.erase("image_path");
        }

        // Nếu có mảng "images", kiểm tra xem phần tử là đường dẫn file thật hay chuỗi base64 sẵn
        if (item.contains("images") && item["images"].is_array()) {
            nlohmann::json encodedImages = nlohmann::json::array();
            for (const auto& img : item["images"]) {
                if (!img.is_string()) continue;
                string imgStr = img.get<string>();

                // Nếu là đường dẫn tồn tại trên ổ cứng thì tự động mã hóa base64
                error_code ec;
                if (fs::exists(imgStr, ec) && fs::is_regular_file(imgStr, ec)) {
                    string b64 = encodeImageToBase64(imgStr);
                    if (!b64.empty()) {
                        encodedImages.push_back(b64);
                    }
                } else {
                    // Đã là chuỗi base64 sẵn
                    encodedImages.push_back(imgStr);
                }
            }

            if (!encodedImages.empty()) {
                item["images"] = encodedImages;
            } else {
                item.erase("images");
            }
        }

        normalized.push_back(item);
    }

    return normalized;
}

nlohmann::json OllamaClient::chat( // nói chuyện với AI (hỗ trợ cả text-only và multimodal)
    const nlohmann::json& messages,
    const nlohmann::json& tools
){
    string answer;
    nlohmann::json request;

    // Chuẩn hóa tin nhắn (xử lý tự động ảnh base64 nếu là multimodal, giữ nguyên nếu là text-only)
    nlohmann::json formattedMessages = prepareMessages(messages);

    // setup mẫu request mình cần gửi để AI hiểu dc yêu cầu
    request["model"] = _model;
    request["messages"] = formattedMessages;
    request["stream"] = false;
    if (!tools.empty()) {
        request["tools"] = tools;
    }
    request["options"]["temperature"] = _temperature;
    request["options"]["num_predict"] = _max_tokens;
    string body = request.dump();

    // bắt đầu gửi request 
    CURL* curl = curl_easy_init();

    if (curl == NULL) {
        return {{"error", "Không thể khởi tạo CURL."}};
    }

    string url = _base_url + "/api/chat";
    struct curl_slist* headers = nullptr;
    headers = curl_slist_append(headers, "Content-Type: application/json");

    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
    curl_easy_setopt(curl, CURLOPT_POST, 1L);
    curl_easy_setopt(curl, CURLOPT_POSTFIELDS, body.c_str());
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 10L);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 300L);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, WriteCallback);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &answer);

    CURLcode res = curl_easy_perform(curl);

    curl_slist_free_all(headers);

    if (res != CURLE_OK) { // check exception
        cerr << "Request failed: "
            << curl_easy_strerror(res) << endl;

        curl_easy_cleanup(curl);
        return {{"error", curl_easy_strerror(res)}};
    }

    curl_easy_cleanup(curl);

    // đã có câu trả lời từ AI
    try {
        nlohmann::json response = nlohmann::json::parse(answer);
        return response;
    }
    catch (const nlohmann::json::parse_error& e) {
        return {
            {"error", string("JSON parse error: ") + e.what()}
        };
    }
}

nlohmann::json OllamaClient::chatWithImages(
    const string& prompt,
    const vector<string>& imagePaths,
    const nlohmann::json& history,
    const nlohmann::json& tools
) {
    nlohmann::json messages = history.is_array() ? history : nlohmann::json::array();

    if (imagePaths.empty()) {
        messages.push_back(createTextMessage("user", prompt));
    } else {
        vector<string> base64List;
        for (const auto& path : imagePaths) {
            string b64 = encodeImageToBase64(path);
            if (!b64.empty()) {
                base64List.push_back(b64);
            }
        }
        if (base64List.empty()) {
            return {{"error", "Không thể đọc hoặc mã hóa các tệp hình ảnh được cung cấp."}};
        }
        messages.push_back(createMultimodalMessage("user", prompt, base64List));
    }

    return chat(messages, tools);
}
