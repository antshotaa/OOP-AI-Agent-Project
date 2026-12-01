#include "file_manager.h"
#include "path_utf8.h"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <random>
#include <stdexcept>

namespace fs = std::filesystem;

namespace {
constexpr std::size_t maxFileSize = 1024 * 1024;

class StagedWrite {
public:
    explicit StagedWrite(const fs::path& parent) {
        std::random_device random;
        for (int attempt = 0; attempt < 32; ++attempt) {
            const auto candidate = parent / (".agent-write-" + std::to_string(random()));
            if (fs::create_directory(candidate)) {
                directory_ = candidate;
                return;
            }
        }
        throw std::runtime_error("Cannot create temporary write directory");
    }

    StagedWrite(const StagedWrite&) = delete;
    StagedWrite& operator=(const StagedWrite&) = delete;

    ~StagedWrite() {
        std::error_code ignored;
        fs::remove(path(), ignored);
        fs::remove(directory_, ignored);
    }

    fs::path path() const { return directory_ / "contents"; }

private:
    fs::path directory_;
};

bool allowedComponent(std::string component) {
    if (component.empty() || component.front() == '.' || component.ends_with('.') ||
        component.ends_with(' ') || component.find_first_of(":\\<>\"|?*") != std::string::npos ||
        std::ranges::any_of(component, [](unsigned char ch) { return ch < 32; })) {
        return false;
    }
#ifdef _WIN32
    component = component.substr(0, component.find('.'));
    while (component.ends_with(' ')) component.pop_back();
    std::ranges::transform(component, component.begin(),
                           [](unsigned char ch) { return static_cast<char>(std::toupper(ch)); });
    if (component == "CON" || component == "PRN" || component == "AUX" || component == "NUL" ||
        ((component.starts_with("COM") || component.starts_with("LPT")) &&
         (component.size() == 4 || component.ends_with("¹") ||
          component.ends_with("²") || component.ends_with("³")))) {
        return false;
    }
#endif
    return true;
}
}

FileManager::FileManager(const fs::path& workspace) : workspace_(fs::canonical(workspace)) {
    if (!fs::is_directory(workspace_)) throw std::invalid_argument("Workspace must be a directory");
}

std::expected<fs::path, std::string> FileManager::resolve(const std::string& path) const {
    const auto relative = pathFromUtf8(path);
    if (relative.empty() || relative.has_root_path()) {
        return std::unexpected("Use a relative file path inside the workspace");
    }
    auto current = workspace_;
    for (const auto& part : relative) {
        if (!allowedComponent(pathToUtf8(part))) return std::unexpected("Invalid workspace path");
        current /= part;
        if (fs::is_symlink(fs::symlink_status(current))) {
            return std::unexpected("Symbolic links are excluded from the workspace");
        }
    }
    const auto resolved = fs::weakly_canonical(current);
    const auto within = resolved.lexically_relative(workspace_);
    if (within.empty() || within == "." || within.has_root_path() || *within.begin() == "..") {
        return std::unexpected("Path resolves outside the workspace");
    }
    if (fs::exists(resolved) &&
        (!fs::is_regular_file(resolved) || fs::hard_link_count(resolved) > 1)) {
        return std::unexpected("Use a regular, unlinked workspace file");
    }
    return resolved;
}

FileResult FileManager::readFile(const std::string& path) const {
    try {
        const auto resolved = resolve(path);
        if (!resolved) return {false, "", resolved.error()};
        std::ifstream input(*resolved, std::ios::binary);
        if (!input) return {false, "", "Cannot open file for reading"};
        std::string content(maxFileSize + 1, '\0');
        input.read(content.data(), static_cast<std::streamsize>(content.size()));
        if (input.bad()) return {false, "", "Failed to read file"};
        const auto size = static_cast<std::size_t>(input.gcount());
        if (size > maxFileSize) return {false, "", "File exceeds 1 MiB"};
        content.resize(size);
        return {true, std::move(content), ""};
    } catch (const fs::filesystem_error& error) {
        return {false, "", error.code().message()};
    }
}

FileResult FileManager::writeFile(const std::string& path, const std::string& content) const {
    if (content.size() > maxFileSize) return {false, "", "Content exceeds 1 MiB"};
    try {
        const auto resolved = resolve(path);
        if (!resolved) return {false, "", resolved.error()};
        fs::create_directories(resolved->parent_path());
        const StagedWrite staging(resolved->parent_path());
        std::ofstream output(staging.path(), std::ios::binary);
        if (!output) return {false, "", "Cannot open file for writing"};
        output.write(content.data(), static_cast<std::streamsize>(content.size()));
        output.close();
        if (!output) return {false, "", "Failed to write file"};
        fs::rename(staging.path(), *resolved);
        return {true, "File written successfully", ""};
    } catch (const fs::filesystem_error& error) {
        return {false, "", error.code().message()};
    }
}
