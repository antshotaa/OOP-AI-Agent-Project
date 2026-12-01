#include "http.h"

#include <algorithm>
#include <curl/curl.h>
#include <memory>
#include <stdexcept>

namespace {
using Handle = std::unique_ptr<CURL, decltype(&curl_easy_cleanup)>;

Handle openHandle() {
    static const struct CurlRuntime {
        CurlRuntime() {
            if (curl_global_init(CURL_GLOBAL_DEFAULT) != CURLE_OK) {
                throw std::runtime_error("Cannot initialize libcurl");
            }
        }
        ~CurlRuntime() { curl_global_cleanup(); }
    } runtime;

    Handle handle(curl_easy_init(), curl_easy_cleanup);
    if (!handle) throw std::runtime_error("Cannot initialize HTTP request");
    return handle;
}

size_t appendBody(char* data, size_t size, size_t count, void* user) noexcept {
    auto& body = *static_cast<std::string*>(user);
    const auto length = size * count;
    constexpr size_t limit = 8 * 1024 * 1024;
    if (length > limit - body.size()) return 0;
    try {
        body.append(data, length);
        return length;
    } catch (...) {
        return 0;
    }
}
}

http::Response http::request(const std::string& url, long timeoutSeconds,
                             const std::optional<std::string>& postBody) {
    Response result{};
    auto handle = openHandle();
    std::unique_ptr<curl_slist, decltype(&curl_slist_free_all)> headers(nullptr, curl_slist_free_all);
    curl_easy_setopt(handle.get(), CURLOPT_URL, url.c_str());
#if LIBCURL_VERSION_NUM >= 0x075500
    curl_easy_setopt(handle.get(), CURLOPT_PROTOCOLS_STR, "http,https");
#else
    curl_easy_setopt(handle.get(), CURLOPT_PROTOCOLS, CURLPROTO_HTTP | CURLPROTO_HTTPS);
#endif
    curl_easy_setopt(handle.get(), CURLOPT_CONNECTTIMEOUT, std::min(10L, timeoutSeconds));
    curl_easy_setopt(handle.get(), CURLOPT_TIMEOUT, timeoutSeconds);
    curl_easy_setopt(handle.get(), CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(handle.get(), CURLOPT_WRITEFUNCTION, appendBody);
    curl_easy_setopt(handle.get(), CURLOPT_WRITEDATA, &result.body);
    if (postBody) {
        headers.reset(curl_slist_append(nullptr, "Content-Type: application/json"));
        if (!headers) throw std::runtime_error("Cannot allocate HTTP headers");
        curl_easy_setopt(handle.get(), CURLOPT_HTTPHEADER, headers.get());
        curl_easy_setopt(handle.get(), CURLOPT_POSTFIELDS, postBody->data());
        curl_easy_setopt(handle.get(), CURLOPT_POSTFIELDSIZE_LARGE, static_cast<curl_off_t>(postBody->size()));
    }
    const auto status = curl_easy_perform(handle.get());
    if (status != CURLE_OK) throw std::runtime_error(curl_easy_strerror(status));
    curl_easy_getinfo(handle.get(), CURLINFO_RESPONSE_CODE, &result.status);
    return result;
}

std::string http::escape(const std::string& value) {
    auto handle = openHandle();
    std::unique_ptr<char, decltype(&curl_free)> encoded(
        curl_easy_escape(handle.get(), value.data(), static_cast<int>(value.size())), curl_free);
    if (!encoded) throw std::runtime_error("Cannot encode query");
    return encoded.get();
}

std::string http::endpoint(std::string baseUrl, const std::string& path) {
    while (baseUrl.ends_with('/')) baseUrl.pop_back();
    if ((!baseUrl.starts_with("http://") && !baseUrl.starts_with("https://")) ||
        baseUrl.find_first_of("?#") != std::string::npos) {
        throw std::invalid_argument("Base URL must be an HTTP(S) URL without a query or fragment");
    }
    return baseUrl + path;
}
