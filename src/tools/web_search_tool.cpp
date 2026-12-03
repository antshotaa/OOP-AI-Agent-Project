#include "web_search_tool.h"
#include <curl/curl.h>
#include <algorithm>
#include <regex>

using namespace std;

namespace {

size_t webSearchWriteCallback(void* contents, size_t size, size_t nmemb, void* userp) {
    size_t totalSize = size * nmemb;
    auto* response = static_cast<string*>(userp);
    response->append(static_cast<char*>(contents), totalSize);
    return totalSize;
}

string encodeQuery(const string& value, string& errorOut) {
    CURL* curl = curl_easy_init();
    if (!curl) {
        errorOut = "Không thể khởi tạo CURL để encode URL.";
        return "";
    }
    char* encoded = curl_easy_escape(curl, value.c_str(), static_cast<int>(value.length()));
    string result = encoded ? string(encoded) : value;
    if (encoded) {
        curl_free(encoded);
    }
    curl_easy_cleanup(curl);
    return result;
}

string stripHtmlTags(const string& input) {
    string cleaned = regex_replace(input, regex("<[^>]*>"), "");
    // Decode common HTML entities
    cleaned = regex_replace(cleaned, regex("&amp;"), "&");
    cleaned = regex_replace(cleaned, regex("&quot;"), "\"");
    cleaned = regex_replace(cleaned, regex("&#x27;|&#39;"), "'");
    cleaned = regex_replace(cleaned, regex("&lt;"), "<");
    cleaned = regex_replace(cleaned, regex("&gt;"), ">");
    cleaned = regex_replace(cleaned, regex("&nbsp;"), " ");
    cleaned = regex_replace(cleaned, regex("\\s+"), " ");
    size_t first = cleaned.find_first_not_of(" \t\r\n");
    if (first == string::npos) return "";
    size_t last = cleaned.find_last_not_of(" \t\r\n");
    return cleaned.substr(first, last - first + 1);
}

void collectDuckDuckGoTopics(
    const nlohmann::json& topics,
    nlohmann::json& results,
    int maxResults
) {
    if (!topics.is_array()) return;

    for (const auto& item : topics) {
        if (static_cast<int>(results.size()) >= maxResults) break;

        if (item.contains("Topics") && item["Topics"].is_array()) {
            collectDuckDuckGoTopics(item["Topics"], results, maxResults);
            continue;
        }

        if (item.contains("Text") && item["Text"].is_string()) {
            string text = item["Text"].get<string>();
            string url = item.value("FirstURL", "");
            if (!text.empty()) {
                results.push_back({
                    {"title", text.substr(0, min<size_t>(text.size(), 80))},
                    {"url", url},
                    {"snippet", text}
                });
            }
        }
    }
}

} // namespace

WebSearchTool::WebSearchTool(string searxngBaseUrl, int defaultMaxResults)
    : _searxngBaseUrl(move(searxngBaseUrl)),
      _defaultMaxResults(max(1, defaultMaxResults)) {}

string WebSearchTool::name() const {
    return "web_search";
}

string WebSearchTool::description() const {
    return "Search the web for up-to-date information, facts, or external references using DuckDuckGo or SearXNG. "
           "Returns a list of relevant results with title, url, and snippet.";
}

nlohmann::json WebSearchTool::parameters() const {
    return {
        {"type", "object"},
        {"properties", {
            {"query", {
                {"type", "string"},
                {"description", "The search query string"}
            }},
            {"max_results", {
                {"type", "integer"},
                {"description", "Maximum number of search results to return (default: 5, max: 10)"}
            }}
        }},
        {"required", {"query"}}
    };
}

string WebSearchTool::httpGet(const string& url, string& errorOut) const {
    CURL* curl = curl_easy_init();
    if (!curl) {
        errorOut = "Không thể khởi tạo CURL.";
        return "";
    }

    string response;
    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 10L);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 20L);
    curl_easy_setopt(curl, CURLOPT_USERAGENT, "OOP-AI-Agent/1.0");
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, webSearchWriteCallback);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &response);

    CURLcode res = curl_easy_perform(curl);
    if (res != CURLE_OK) {
        errorOut = string("HTTP request failed: ") + curl_easy_strerror(res);
        curl_easy_cleanup(curl);
        return "";
    }

    long httpCode = 0;
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &httpCode);
    curl_easy_cleanup(curl);

    if (httpCode >= 400) {
        errorOut = "HTTP error code: " + to_string(httpCode);
        return "";
    }

    return response;
}

nlohmann::json WebSearchTool::searchSearXNG(const string& query, int maxResults, string& errorOut) const {
    string encoded = encodeQuery(query, errorOut);
    if (!errorOut.empty()) {
        return nlohmann::json::array();
    }

    string base = _searxngBaseUrl;
    if (!base.empty() && base.back() == '/') {
        base.pop_back();
    }
    string url = base + "/search?q=" + encoded + "&format=json";

    string body = httpGet(url, errorOut);
    if (!errorOut.empty()) {
        return nlohmann::json::array();
    }

    try {
        nlohmann::json parsed = nlohmann::json::parse(body);
        nlohmann::json results = nlohmann::json::array();
        if (parsed.contains("results") && parsed["results"].is_array()) {
            for (const auto& item : parsed["results"]) {
                if (static_cast<int>(results.size()) >= maxResults) break;
                results.push_back({
                    {"title", item.value("title", "")},
                    {"url", item.value("url", "")},
                    {"snippet", item.value("content", "")}
                });
            }
        }
        return results;
    } catch (const nlohmann::json::parse_error& e) {
        errorOut = string("Lỗi parse JSON từ SearXNG: ") + e.what();
        return nlohmann::json::array();
    }
}

nlohmann::json WebSearchTool::searchDuckDuckGoApi(const string& query, int maxResults, string& errorOut) const {
    string encoded = encodeQuery(query, errorOut);
    if (!errorOut.empty()) {
        return nlohmann::json::array();
    }

    string url = "https://api.duckduckgo.com/?q=" + encoded + "&format=json&no_html=1&skip_disambig=1";
    string body = httpGet(url, errorOut);
    if (!errorOut.empty()) {
        return nlohmann::json::array();
    }

    try {
        nlohmann::json parsed = nlohmann::json::parse(body);
        nlohmann::json results = nlohmann::json::array();

        string answer = parsed.value("Answer", "");
        if (!answer.empty()) {
            results.push_back({
                {"title", "Direct Answer"},
                {"url", parsed.value("AbstractURL", "")},
                {"snippet", answer}
            });
        }

        string abstractText = parsed.value("AbstractText", "");
        if (!abstractText.empty() && static_cast<int>(results.size()) < maxResults) {
            results.push_back({
                {"title", parsed.value("Heading", query)},
                {"url", parsed.value("AbstractURL", "")},
                {"snippet", abstractText}
            });
        }

        if (parsed.contains("RelatedTopics") && static_cast<int>(results.size()) < maxResults) {
            collectDuckDuckGoTopics(parsed["RelatedTopics"], results, maxResults);
        }

        return results;
    } catch (const nlohmann::json::parse_error& e) {
        errorOut = string("Lỗi parse JSON từ DuckDuckGo API: ") + e.what();
        return nlohmann::json::array();
    }
}

nlohmann::json WebSearchTool::searchDuckDuckGoHtml(const string& query, int maxResults, string& errorOut) const {
    string encoded = encodeQuery(query, errorOut);
    if (!errorOut.empty()) {
        return nlohmann::json::array();
    }

    string url = "https://html.duckduckgo.com/html/?q=" + encoded;
    string html = httpGet(url, errorOut);
    if (!errorOut.empty()) {
        return nlohmann::json::array();
    }

    nlohmann::json results = nlohmann::json::array();
    regex linkRegex("<a[^>]*class=\"result__a\"[^>]*href=\"([^\"]*)\"[^>]*>([\\s\\S]*?)</a>");
    regex snippetRegex("<a[^>]*class=\"result__snippet\"[^>]*>([\\s\\S]*?)</a>");

    auto linksBegin = sregex_iterator(html.begin(), html.end(), linkRegex);
    auto linksEnd = sregex_iterator();

    vector<string> snippets;
    for (auto it = sregex_iterator(html.begin(), html.end(), snippetRegex); it != sregex_iterator(); ++it) {
        snippets.push_back(stripHtmlTags((*it)[1].str()));
    }

    int idx = 0;
    for (auto it = linksBegin; it != linksEnd && static_cast<int>(results.size()) < maxResults; ++it, ++idx) {
        string href = (*it)[1].str();
        string title = stripHtmlTags((*it)[2].str());
        string snippet = (idx < static_cast<int>(snippets.size())) ? snippets[idx] : "";

        if (!title.empty() || !href.empty()) {
            results.push_back({
                {"title", title},
                {"url", href},
                {"snippet", snippet}
            });
        }
    }

    return results;
}

nlohmann::json WebSearchTool::exec(nlohmann::json& args) {
    if (!args.contains("query") || !args["query"].is_string()) {
        return {
            {"success", false},
            {"error", "Thiếu tham số 'query' hoặc kiểu dữ liệu không phải chuỗi."}
        };
    }

    string query = args.at("query").get<string>();
    if (query.empty()) {
        return {
            {"success", false},
            {"error", "Tham số 'query' không được để trống."}
        };
    }

    int maxResults = _defaultMaxResults;
    if (args.contains("max_results") && args["max_results"].is_number_integer()) {
        maxResults = clamp(args["max_results"].get<int>(), 1, 10);
    }

    string errorOut;
    if (!_searxngBaseUrl.empty()) {
        nlohmann::json results = searchSearXNG(query, maxResults, errorOut);
        if (!errorOut.empty()) {
            return {{"success", false}, {"error", errorOut}};
        }
        return {
            {"success", true},
            {"query", query},
            {"source", "searxng"},
            {"results", results}
        };
    }

    nlohmann::json results = searchDuckDuckGoApi(query, maxResults, errorOut);
    if (errorOut.empty() && !results.empty()) {
        return {
            {"success", true},
            {"query", query},
            {"source", "duckduckgo_api"},
            {"results", results}
        };
    }

    // Fallback to DuckDuckGo HTML lite when Instant Answer API returns no results
    string htmlError;
    nlohmann::json htmlResults = searchDuckDuckGoHtml(query, maxResults, htmlError);
    if (!htmlError.empty() && !errorOut.empty()) {
        return {{"success", false}, {"error", errorOut + " | " + htmlError}};
    }
    if (!htmlError.empty()) {
        return {{"success", false}, {"error", htmlError}};
    }

    return {
        {"success", true},
        {"query", query},
        {"source", "duckduckgo_html"},
        {"results", htmlResults}
    };
}
