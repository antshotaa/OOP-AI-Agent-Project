#include "memory_tool.h"

#include <sqlite3.h>
#include <stdexcept>

using nlohmann::json;

namespace {
using Statement = std::unique_ptr<sqlite3_stmt, decltype(&sqlite3_finalize)>;

Statement prepare(sqlite3* db, const char* sql) {
    sqlite3_stmt* raw = nullptr;
    const auto status = sqlite3_prepare_v2(db, sql, -1, &raw, nullptr);
    Statement statement(raw, sqlite3_finalize);
    if (status != SQLITE_OK) throw std::runtime_error(sqlite3_errmsg(db));
    return statement;
}

void bind(sqlite3_stmt* statement, int index, const std::string& text) {
    if (sqlite3_bind_text(statement, index, text.data(), static_cast<int>(text.size()),
                          SQLITE_TRANSIENT) != SQLITE_OK) {
        throw std::runtime_error("Cannot bind memory parameter");
    }
}

std::string column(sqlite3_stmt* statement, int index) {
    const auto* data = sqlite3_column_text(statement, index);
    if (!data) throw std::runtime_error("Invalid memory record");
    return {reinterpret_cast<const char*>(data),
            static_cast<std::size_t>(sqlite3_column_bytes(statement, index))};
}
}

void MemoryStore::CloseDb::operator()(sqlite3* db) const noexcept { sqlite3_close(db); }
MemoryStore::~MemoryStore() = default;

MemoryStore::MemoryStore(const std::filesystem::path& path) {
    const auto utf8Path = path.u8string();
    sqlite3* raw = nullptr;
    const auto status = sqlite3_open_v2(reinterpret_cast<const char*>(utf8Path.c_str()), &raw,
                                        SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE, nullptr);
    database_.reset(raw);
    if (status != SQLITE_OK) throw std::runtime_error(raw ? sqlite3_errmsg(raw) : "Cannot open memory store");
    sqlite3_busy_timeout(raw, 3000);
    if (sqlite3_exec(raw, "CREATE TABLE IF NOT EXISTS memory (key TEXT PRIMARY KEY, value TEXT NOT NULL)",
                     nullptr, nullptr, nullptr) != SQLITE_OK) {
        throw std::runtime_error(sqlite3_errmsg(raw));
    }
}

void MemoryStore::save(const std::string& key, const std::string& value) {
    if (key.empty() || key.size() > 128 || value.size() > 4096) {
        throw std::invalid_argument("Memory key must be 1-128 bytes and value at most 4096 bytes");
    }
    auto statement = prepare(database_.get(),
        "INSERT INTO memory(key,value) VALUES (?1,?2) "
        "ON CONFLICT(key) DO UPDATE SET value=excluded.value");
    bind(statement.get(), 1, key);
    bind(statement.get(), 2, value);
    if (sqlite3_step(statement.get()) != SQLITE_DONE) throw std::runtime_error(sqlite3_errmsg(database_.get()));
}

json MemoryStore::search(const std::string& query) const {
    if (query.empty() || query.size() > 128) throw std::invalid_argument("Query must be 1-128 bytes");
    auto statement = prepare(database_.get(),
        "SELECT key,value FROM memory WHERE instr(lower(key),lower(?1)) > 0 "
        "OR instr(lower(value),lower(?1)) > 0 ORDER BY key LIMIT 10");
    bind(statement.get(), 1, query);
    auto results = json::array();
    int status = sqlite3_step(statement.get());
    for (; status == SQLITE_ROW; status = sqlite3_step(statement.get())) {
        results.push_back({{"key", column(statement.get(), 0)}, {"value", column(statement.get(), 1)}});
    }
    if (status != SQLITE_DONE) throw std::runtime_error(sqlite3_errmsg(database_.get()));
    return results;
}

std::string MemoryTool::name() const { return mode_ == Mode::Save ? "memory_save" : "memory_search"; }
std::string MemoryTool::description() const {
    return mode_ == Mode::Save ? "Save or update a key/value note in local persistent memory."
                               : "Find up to 10 local memory notes by substring of key or value.";
}

json MemoryTool::parameters() const {
    const json text = {{"type", "string"}};
    if (mode_ == Mode::Save) {
        return {{"type", "object"}, {"properties", {{"key", text}, {"value", text}}},
                {"required", {"key", "value"}}};
    }
    return {{"type", "object"}, {"properties", {{"query", text}}}, {"required", {"query"}}};
}

json MemoryTool::exec(json& args) {
    if (mode_ == Mode::Search) {
        return {{"success", true}, {"results", store_.search(args.at("query").get<std::string>())}};
    }
    const auto& key = args.at("key").get_ref<const std::string&>();
    store_.save(key, args.at("value").get_ref<const std::string&>());
    return {{"success", true}, {"key", key}};
}
