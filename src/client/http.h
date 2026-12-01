#pragma once

#include <optional>
#include <string>

namespace http {
struct Response {
    long status;
    std::string body;
};

Response request(const std::string& url, long timeoutSeconds,
                 const std::optional<std::string>& postBody = std::nullopt);
std::string escape(const std::string& value);
std::string endpoint(std::string baseUrl, const std::string& path);
}
