#include "auxiliary_tools.h"

#include <chrono>
#include <cstdint>
#include <ctime>
#include <iomanip>
#include <sstream>
#include <string_view>

using nlohmann::json;

std::string TimeTool::name() const { return "current_time"; }
std::string TimeTool::description() const { return "Return the current UTC date and time in ISO 8601 format."; }
json TimeTool::parameters() const { return {{"type", "object"}, {"properties", json::object()}}; }

json TimeTool::exec(json&) {
    const auto now = std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());
    std::tm utc{};
#ifdef _WIN32
    if (gmtime_s(&utc, &now) != 0) return {{"error", "Cannot obtain UTC time"}};
#else
    if (!gmtime_r(&now, &utc)) return {{"error", "Cannot obtain UTC time"}};
#endif
    std::ostringstream formatted;
    formatted << std::put_time(&utc, "%Y-%m-%dT%H:%M:%SZ");
    return {{"success", true}, {"utc", formatted.str()}};
}

std::string EditFileTool::name() const { return "edit_file"; }
std::string EditFileTool::description() const {
    return "Replace exactly one occurrence of old_text with new_text in a workspace file.";
}
json EditFileTool::parameters() const {
    const json text = {{"type", "string"}};
    return {{"type", "object"}, {"properties", {{"path", text}, {"old_text", text}, {"new_text", text}}},
            {"required", {"path", "old_text", "new_text"}}};
}

json EditFileTool::exec(json& args) {
    const auto path = args.at("path").get<std::string>();
    const auto old = args.at("old_text").get<std::string>();
    if (old.empty()) return {{"error", "old_text must be nonempty"}};
    auto file = files_.readFile(path);
    if (!file.success) return {{"error", file.error}};
    const auto position = file.content.find(old);
    if (position == std::string::npos || file.content.find(old, position + 1) != std::string::npos) {
        return {{"error", "old_text must occur exactly once"}};
    }
    file.content.replace(position, old.size(), args.at("new_text").get_ref<const std::string&>());
    const auto result = files_.writeFile(path, file.content);
    if (!result.success) return {{"error", result.error}};
    return {{"success", true}, {"path", path}};
}

std::string ImageInfoTool::name() const { return "image_info"; }
std::string ImageInfoTool::description() const {
    return "Read format, width, and height from the header of a local PNG or GIF image.";
}
json ImageInfoTool::parameters() const {
    return {{"type", "object"}, {"properties", {{"path", {{"type", "string"}}}}}, {"required", {"path"}}};
}

json ImageInfoTool::exec(json& args) {
    const auto file = files_.readFile(args.at("path").get<std::string>());
    if (!file.success) return {{"error", file.error}};
    const std::string_view data(file.content);
    const auto byte = [data](std::size_t pos) { return static_cast<std::uint32_t>(
        static_cast<unsigned char>(data[pos])); };
    std::uint32_t width = 0;
    std::uint32_t height = 0;
    std::string format;
    if (data.size() >= 33 && data.starts_with("\x89PNG\r\n\x1a\n") && data.substr(12, 4) == "IHDR" &&
        byte(8) == 0 && byte(9) == 0 && byte(10) == 0 && byte(11) == 13) {
        const auto be = [&byte](std::size_t p) {
            return (byte(p) << 24) | (byte(p + 1) << 16) | (byte(p + 2) << 8) | byte(p + 3);
        };
        width = be(16);
        height = be(20);
        format = "png";
    } else if (data.size() >= 13 && (data.starts_with("GIF87a") || data.starts_with("GIF89a"))) {
        width = byte(6) | (byte(7) << 8);
        height = byte(8) | (byte(9) << 8);
        format = "gif";
    }
    if (width == 0 || height == 0) return {{"error", "Invalid or unsupported PNG/GIF header"}};
    return {{"success", true}, {"format", format}, {"width", width}, {"height", height}};
}
