#include "image.h"

#include <climits>
#include <fstream>
#include <stdexcept>

namespace {
constexpr std::string_view alphabet =
    "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
#if defined(__cpp_static_assert) && __cpp_static_assert >= 202306L
constexpr auto base64Diagnostic = std::string_view{"Base64 encodes 8-bit bytes"};
static_assert(CHAR_BIT == 8, base64Diagnostic);
#else
static_assert(CHAR_BIT == 8, "Base64 encodes 8-bit bytes");
#endif
}

std::string encodeBase64(std::string_view data) {
    std::string result;
    result.resize_and_overwrite(((data.size() + 2) / 3) * 4, [data](char* out, std::size_t) noexcept {
        std::size_t written = 0;
        for (std::size_t offset = 0; offset < data.size(); offset += 3) {
            const auto remaining = data.size() - offset;
            const auto first = static_cast<unsigned char>(data[offset]);
            const auto second = remaining > 1 ? static_cast<unsigned char>(data[offset + 1]) : 0u;
            const auto third = remaining > 2 ? static_cast<unsigned char>(data[offset + 2]) : 0u;
            out[written++] = alphabet[first >> 2];
            out[written++] = alphabet[((first & 3) << 4) | (second >> 4)];
            out[written++] = remaining > 1 ? alphabet[((second & 15) << 2) | (third >> 6)] : '=';
            out[written++] = remaining > 2 ? alphabet[third & 63] : '=';
        }
        return written;
    });
    return result;
}

std::string loadImageBase64(const std::filesystem::path& path) {
    constexpr std::size_t limit = 5 * 1024 * 1024;
    const auto size = std::filesystem::file_size(path);
    if (size == 0 || size > limit) throw std::runtime_error("Image size must be between 1 byte and 5 MiB");
    std::ifstream input(path, std::ios::binary);
    std::string data(static_cast<std::size_t>(size), '\0');
    if (!input.read(data.data(), static_cast<std::streamsize>(data.size()))) {
        throw std::runtime_error("Cannot read the input image");
    }
    return encodeBase64(data);
}
