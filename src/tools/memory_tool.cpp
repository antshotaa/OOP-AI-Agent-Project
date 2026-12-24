#include "memory_tool.h"
#include <sqlite3.h>
#include <ctime>
#include <memory>
#include <string>

using namespace std;

namespace {
    struct SqliteDbDeleter {
        void operator()(sqlite3* db) const {
            if (db != nullptr) sqlite3_close(db);
        }
    };
    struct SqliteStmtDeleter {
        void operator()(sqlite3_stmt* stmt) const {
            if (stmt != nullptr) sqlite3_finalize(stmt);
        }
    };
    using SqliteDbPtr = unique_ptr<sqlite3, SqliteDbDeleter>;
    using SqliteStmtPtr = unique_ptr<sqlite3_stmt, SqliteStmtDeleter>;

    string getCurrentTimestamp() {
        time_t now = time(nullptr);
        char buf[64];
        struct tm timeInfo{};
        #ifdef _WIN32
            localtime_s(&timeInfo, &now);
        #else
            localtime_r(&now, &timeInfo);
        #endif
        strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", &timeInfo);
        return string(buf);
    }

    SqliteDbPtr openAndInitDb(const string& dbPath, string& errorMsg) {
        sqlite3* rawDb = nullptr;
        if (sqlite3_open(dbPath.c_str(), &rawDb) != SQLITE_OK) {
            errorMsg = rawDb ? sqlite3_errmsg(rawDb) : "Không thể mở cơ sở dữ liệu SQLite.";
            if (rawDb) sqlite3_close(rawDb);
            return nullptr;
        }
        SqliteDbPtr db(rawDb);
        const char* createTableSql = R"(
            CREATE TABLE IF NOT EXISTS memories (
                key TEXT PRIMARY KEY,
                content TEXT NOT NULL,
                tags TEXT DEFAULT '',
                created_at TEXT NOT NULL,
                updated_at TEXT NOT NULL
            );
        )";
        char* err = nullptr;
        if (sqlite3_exec(db.get(), createTableSql, nullptr, nullptr, &err) != SQLITE_OK) {
            errorMsg = err ? err : "Lỗi tạo bảng memories.";
            sqlite3_free(err);
            return nullptr;
        }
        return db;
    }

    string safeColumnText(sqlite3_stmt* stmt, int col) {
        const unsigned char* text = sqlite3_column_text(stmt, col);
        return text ? reinterpret_cast<const char*>(text) : "";
    }
}

MemorySaveTool::MemorySaveTool(const string& filePath) : dbFilePath(filePath) {}
string MemorySaveTool::name() const { return "memory_save"; }
string MemorySaveTool::description() const {
    return "Save or update important facts, user preferences, project notes, or key information into persistent SQLite long-term memory.";
}
nlohmann::json MemorySaveTool::parameters() const {
    return {
        {"type", "object"},
        {"properties", {
            {"key", {{"type", "string"}, {"description", "Short topic or unique identifier for the memory"}}},
            {"content", {{"type", "string"}, {"description", "The detailed information or fact to remember"}}},
            {"tags", {{"type", "string"}, {"description", "Optional comma-separated tags for categorization"}}}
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
    string key = (args.contains("key") && args["key"].is_string() && !args["key"].get<string>().empty())
        ? args.at("key").get<string>() : "general";
    string tags = (args.contains("tags") && args["tags"].is_string()) ? args.at("tags").get<string>() : "";
    string errorMsg;
    SqliteDbPtr db = openAndInitDb(dbFilePath, errorMsg);
    if (!db) return {{"error", "Lỗi SQLite: " + errorMsg}};
    string timestamp = getCurrentTimestamp();
    const char* sql = R"(
        INSERT INTO memories (key, content, tags, created_at, updated_at)
        VALUES (?, ?, ?, ?, ?)
        ON CONFLICT(key) DO UPDATE SET
            content = excluded.content,
            tags = excluded.tags,
            updated_at = excluded.updated_at;
    )";
    sqlite3_stmt* rawStmt = nullptr;
    if (sqlite3_prepare_v2(db.get(), sql, -1, &rawStmt, nullptr) != SQLITE_OK) {
        return {{"error", string("Lỗi prepare SQL: ") + sqlite3_errmsg(db.get())}};
    }
    SqliteStmtPtr stmt(rawStmt);
    sqlite3_bind_text(stmt.get(), 1, key.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt.get(), 2, content.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt.get(), 3, tags.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt.get(), 4, timestamp.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt.get(), 5, timestamp.c_str(), -1, SQLITE_TRANSIENT);
    if (sqlite3_step(stmt.get()) != SQLITE_DONE) {
        return {{"error", string("Lỗi ghi dữ liệu SQLite: ") + sqlite3_errmsg(db.get())}};
    }
    return {
        {"message", "Đã lưu thông tin vào bộ nhớ dài hạn (SQLite3)."},
        {"database", dbFilePath},
        {"key", key},
        {"saved_content", content},
        {"tags", tags},
        {"timestamp", timestamp}
    };
}

MemorySearchTool::MemorySearchTool(const string& filePath) : dbFilePath(filePath) {}
string MemorySearchTool::name() const { return "memory_search"; }
string MemorySearchTool::description() const {
    return "Search and retrieve previously saved facts, preferences, or notes from persistent SQLite long-term memory.";
}
nlohmann::json MemorySearchTool::parameters() const {
    return {
        {"type", "object"},
        {"properties", {
            {"query", {{"type", "string"}, {"description", "Keyword or phrase to search in saved memories (leave empty to list all)"}}}
        }},
        {"required", {"query"}}
    };
}
nlohmann::json MemorySearchTool::exec(nlohmann::json& args) {
    string query = (args.contains("query") && args["query"].is_string()) ? args.at("query").get<string>() : "";
    string errorMsg;
    SqliteDbPtr db = openAndInitDb(dbFilePath, errorMsg);
    if (!db) return {{"error", "Lỗi SQLite: " + errorMsg}};
    const char* sqlAll = "SELECT key, content, tags, created_at, updated_at FROM memories ORDER BY updated_at DESC;";
    const char* sqlLike = R"(
        SELECT key, content, tags, created_at, updated_at
        FROM memories
        WHERE LOWER(key) LIKE LOWER(?) OR LOWER(content) LIKE LOWER(?) OR LOWER(tags) LIKE LOWER(?)
        ORDER BY updated_at DESC;
    )";
    sqlite3_stmt* rawStmt = nullptr;
    const char* chosenSql = query.empty() ? sqlAll : sqlLike;
    if (sqlite3_prepare_v2(db.get(), chosenSql, -1, &rawStmt, nullptr) != SQLITE_OK) {
        return {{"error", string("Lỗi prepare SQL: ") + sqlite3_errmsg(db.get())}};
    }
    SqliteStmtPtr stmt(rawStmt);
    if (!query.empty()) {
        string pattern = "%" + query + "%";
        sqlite3_bind_text(stmt.get(), 1, pattern.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt.get(), 2, pattern.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt.get(), 3, pattern.c_str(), -1, SQLITE_TRANSIENT);
    }
    nlohmann::json results = nlohmann::json::array();
    while (sqlite3_step(stmt.get()) == SQLITE_ROW) {
        results.push_back({
            {"key", safeColumnText(stmt.get(), 0)},
            {"content", safeColumnText(stmt.get(), 1)},
            {"tags", safeColumnText(stmt.get(), 2)},
            {"created_at", safeColumnText(stmt.get(), 3)},
            {"updated_at", safeColumnText(stmt.get(), 4)}
        });
    }
    return {
        {"message", results.empty() ? "Không tìm thấy ký ức phù hợp." : "Tìm kiếm bộ nhớ SQLite hoàn tất."},
        {"count", results.size()},
        {"results", results}
    };
}

MemoryDeleteTool::MemoryDeleteTool(const string& filePath) : dbFilePath(filePath) {}
string MemoryDeleteTool::name() const { return "memory_delete"; }
string MemoryDeleteTool::description() const {
    return "Delete a specific memory entry from persistent SQLite long-term memory by its key.";
}
nlohmann::json MemoryDeleteTool::parameters() const {
    return {
        {"type", "object"},
        {"properties", {
            {"key", {{"type", "string"}, {"description", "The exact key of the memory entry to delete"}}}
        }},
        {"required", {"key"}}
    };
}
nlohmann::json MemoryDeleteTool::exec(nlohmann::json& args) {
    if (!args.contains("key") || !args["key"].is_string() || args["key"].get<string>().empty()) {
        return {{"error", "Thiếu tham số 'key' hợp lệ cần xóa."}};
    }
    string key = args.at("key").get<string>();
    string errorMsg;
    SqliteDbPtr db = openAndInitDb(dbFilePath, errorMsg);
    if (!db) return {{"error", "Lỗi SQLite: " + errorMsg}};
    const char* sql = "DELETE FROM memories WHERE key = ?;";
    sqlite3_stmt* rawStmt = nullptr;
    if (sqlite3_prepare_v2(db.get(), sql, -1, &rawStmt, nullptr) != SQLITE_OK) {
        return {{"error", string("Lỗi prepare SQL: ") + sqlite3_errmsg(db.get())}};
    }
    SqliteStmtPtr stmt(rawStmt);
    sqlite3_bind_text(stmt.get(), 1, key.c_str(), -1, SQLITE_TRANSIENT);
    if (sqlite3_step(stmt.get()) != SQLITE_DONE) {
        return {{"error", string("Lỗi xóa dữ liệu SQLite: ") + sqlite3_errmsg(db.get())}};
    }
    int deletedRows = sqlite3_changes(db.get());
    return {
        {"message", deletedRows > 0 ? "Đã xóa ký ức thành công." : "Không tìm thấy key cần xóa trong bộ nhớ."},
        {"key", key},
        {"deleted", deletedRows > 0}
    };
}
