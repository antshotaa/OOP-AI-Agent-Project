#include "memory_tool.h"
#include <fstream>
#include <ctime>
#include <algorithm>
#include <cctype>

using namespace std;

namespace {
    string getCurrentTimestamp() {
        time_t now = time(nullptr);
        char buf[64];
        struct tm timeInfo;
        #ifdef _WIN32
            localtime_s(&timeInfo, &now);
        #else
            localtime_r(&now, &timeInfo);
        #endif
        strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", &timeInfo);
        return string(buf);
    }

    string toLowerStr(const string& s) {
        string res = s;
        transform(res.begin(), res.end(), res.begin(), [](unsigned char c) {
            return static_cast<char>(tolower(c));
        });
        return res;
    }

    nlohmann::json loadMemoryArray(const string& filePath) {
        ifstream inFile(filePath);
        if (!inFile.is_open()) {
            return nlohmann::json::array();
        }
        try {
            nlohmann::json data;
            inFile >> data;
            if (data.is_array()) {
                return data;
            }
        } catch (...) {
            // Nếu file rỗng hoặc lỗi format thì trả về mảng rỗng
        }
        return nlohmann::json::array();
    }

    bool saveMemoryArray(const string& filePath, const nlohmann::json& data) {
        ofstream outFile(filePath);
        if (!outFile.is_open()) {
            return false;
        }
        outFile << data.dump(4);
        return true;
    }
}

// ============================================================================
// 1. MemorySaveTool ("memory_save")
// ============================================================================

MemorySaveTool::MemorySaveTool(const string& filePath) : storageFilePath(filePath) {}

string MemorySaveTool::name() const {
    return "memory_save";
}

string MemorySaveTool::description() const {
    return "Save important facts, user preferences, project notes, or key information into persistent long-term memory. "
           "Use this tool whenever the user asks you to remember something or when you discover key facts to keep across sessions.";
}

nlohmann::json MemorySaveTool::parameters() const {
    return {
        {"type", "object"},
        {"properties", {
            {"key", {
                {"type", "string"},
                {"description", "Short topic or identifier for the memory (e.g., 'user_name', 'project_deadline', 'preferred_language')"}
            }},
            {"content", {
                {"type", "string"},
                {"description", "The detailed information or fact to remember"}
            }},
            {"tags", {
                {"type", "string"},
                {"description", "Optional comma-separated tags for categorization (e.g., 'personal,work')"}
            }}
        }},
        {"required", {"key", "content"}}
    };
}

nlohmann::json MemorySaveTool::exec(nlohmann::json& args) {
    if (!args.contains("content") || !args["content"].is_string()) {
        return {{"error", "Thiếu tham số 'content' hoặc kiểu dữ liệu không hợp lệ."}};
    }

    string content = args.at("content").get<string>();
    if (content.empty()) {
        return {{"error", "Nội dung cần ghi nhớ ('content') không được để trống."}};
    }

    string key = "general";
    if (args.contains("key") && args["key"].is_string() && !args["key"].get<string>().empty()) {
        key = args.at("key").get<string>();
    }

    string tags = "";
    if (args.contains("tags") && args["tags"].is_string()) {
        tags = args.at("tags").get<string>();
    }

    nlohmann::json memories = loadMemoryArray(storageFilePath);
    string timestamp = getCurrentTimestamp();

    // Kiểm tra nếu key đã tồn tại thì cập nhật nội dung mới thay vì tạo trùng lặp
    bool updated = false;
    for (auto& item : memories) {
        if (item.contains("key") && item["key"] == key) {
            item["content"] = content;
            item["tags"] = tags;
            item["updated_at"] = timestamp;
            updated = true;
            break;
        }
    }

    if (!updated) {
        memories.push_back({
            {"key", key},
            {"content", content},
            {"tags", tags},
            {"created_at", timestamp},
            {"updated_at", timestamp}
        });
    }

    if (!saveMemoryArray(storageFilePath, memories)) {
        return {{"error", "Lỗi hệ thống: Không thể ghi dữ liệu vào tệp lưu trữ bộ nhớ."}};
    }

    return {
        {"message", updated ? "Đã cập nhật thông tin trong bộ nhớ dài hạn." : "Đã lưu thông tin mới vào bộ nhớ dài hạn."},
        {"key", key},
        {"saved_content", content},
        {"timestamp", timestamp}
    };
}

// ============================================================================
// 2. MemorySearchTool ("memory_search")
// ============================================================================

MemorySearchTool::MemorySearchTool(const string& filePath) : storageFilePath(filePath) {}

string MemorySearchTool::name() const {
    return "memory_search";
}

string MemorySearchTool::description() const {
    return "Search and retrieve previously saved facts, preferences, or notes from persistent long-term memory. "
           "Use this tool when you need to recall information stored in past interactions.";
}

nlohmann::json MemorySearchTool::parameters() const {
    return {
        {"type", "object"},
        {"properties", {
            {"query", {
                {"type", "string"},
                {"description", "Keyword or phrase to search in saved memories (leave empty to list all saved memories)"}
            }}
        }},
        {"required", {"query"}}
    };
}

nlohmann::json MemorySearchTool::exec(nlohmann::json& args) {
    string query = "";
    if (args.contains("query") && args["query"].is_string()) {
        query = args.at("query").get<string>();
    }

    nlohmann::json memories = loadMemoryArray(storageFilePath);
    if (memories.empty()) {
        return {
            {"message", "Bộ nhớ hiện đang trống, chưa có dữ liệu nào được lưu."},
            {"results", nlohmann::json::array()}
        };
    }

    string lowerQuery = toLowerStr(query);
    nlohmann::json matched = nlohmann::json::array();

    for (const auto& item : memories) {
        if (lowerQuery.empty()) {
            matched.push_back(item);
            continue;
        }

        string key = item.value("key", "");
        string content = item.value("content", "");
        string tags = item.value("tags", "");

        if (toLowerStr(key).find(lowerQuery) != string::npos ||
            toLowerStr(content).find(lowerQuery) != string::npos ||
            toLowerStr(tags).find(lowerQuery) != string::npos) {
            matched.push_back(item);
        }
    }

    return {
        {"message", "Tìm kiếm bộ nhớ hoàn tất."},
        {"count", matched.size()},
        {"results", matched}
    };
}
