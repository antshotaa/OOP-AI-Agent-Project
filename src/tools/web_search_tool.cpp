#include "web_search_tool.h"
#include "client/http.h"

#include <stdexcept>
#include <utility>

using nlohmann::json;

WebSearchTool::WebSearchTool(std::string baseUrl)
    : endpoint_(http::endpoint(std::move(baseUrl), "/search")) {}

std::string WebSearchTool::name() const { return "web_search"; }
std::string WebSearchTool::description() const {
    return "Search public information by keyword. Returns up to five titles, URLs, and snippets.";
}

json WebSearchTool::parameters() const {
    return {{"type", "object"}, {"properties", {{"query", {{"type", "string"}}}}},
            {"required", {"query"}}};
}

json WebSearchTool::exec(json& args) {
    const auto query = args.at("query").get<std::string>();
    if (query.empty() || query.size() > 300) throw std::invalid_argument("Query must be 1-300 bytes");

    auto response = http::request(endpoint_ + "?format=json&categories=general&q=" + http::escape(query), 15);
    if (response.status != 200) throw std::runtime_error("SearXNG HTTP " + std::to_string(response.status));
    const auto data = json::parse(response.body);
    const auto& rows = data.at("results");
    if (!rows.is_array()) throw std::runtime_error("SearXNG returned invalid results");
    auto results = json::array();
    for (const auto& row : rows) {
        if (!row.is_object() || !row.contains("url") || !row["url"].is_string()) continue;
        const auto url = row["url"].get<std::string>();
        if (!url.starts_with("https://") && !url.starts_with("http://")) continue;
        const auto stringField = [&row](const char* key, std::size_t limit) {
            const auto found = row.find(key);
            return found != row.end() && found->is_string()
                ? found->get_ref<const std::string&>().substr(0, limit) : "";
        };
        results.push_back({{"title", stringField("title", 256)}, {"url", url.substr(0, 2048)},
                           {"snippet", stringField("content", 512)}});
        if (results.size() == 5) break;
    }
    return {{"success", true}, {"results", std::move(results)}};
}
