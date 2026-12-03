#pragma once

#include "tool.h"
#include <string>
#include <vector>
#include <nlohmann/json.hpp>

using namespace std;

class WebSearchTool : public Tool {
private:
    string _searxngBaseUrl;
    int _defaultMaxResults;

    string httpGet(const string& url, string& errorOut) const;
    nlohmann::json searchSearXNG(const string& query, int maxResults, string& errorOut) const;
    nlohmann::json searchDuckDuckGoApi(const string& query, int maxResults, string& errorOut) const;
    nlohmann::json searchDuckDuckGoHtml(const string& query, int maxResults, string& errorOut) const;

public:
    explicit WebSearchTool(string searxngBaseUrl = "", int defaultMaxResults = 5);

    string name() const override;
    string description() const override;
    nlohmann::json exec(nlohmann::json& args) override;
    nlohmann::json parameters() const override;

    ~WebSearchTool() override = default;
};
