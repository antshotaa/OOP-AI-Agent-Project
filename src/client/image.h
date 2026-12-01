#pragma once

#include <filesystem>
#include <string>
#include <string_view>

std::string encodeBase64(std::string_view data);
std::string loadImageBase64(const std::filesystem::path& path);
