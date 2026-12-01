#pragma once

#include <expected>
#include <filesystem>
#include <string>

struct FileResult {
    bool success;
    std::string content;
    std::string error;
};

class FileManager {
public:
    explicit FileManager(const std::filesystem::path& workspace);
    FileResult readFile(const std::string& path) const;
    FileResult writeFile(const std::string& path, const std::string& content) const;

private:
    std::expected<std::filesystem::path, std::string> resolve(const std::string& path) const;
    std::filesystem::path workspace_;
};
