#include "skill_loader.h"
#include "path_utf8.h"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <stdexcept>

namespace fs = std::filesystem;

namespace {
std::string trim(std::string value) {
    const auto first = value.find_first_not_of(" \t\r");
    if (first == std::string::npos) return {};
    return value.substr(first, value.find_last_not_of(" \t\r") - first + 1);
}

std::string lowerAscii(std::string value) {
    std::ranges::transform(value, value.begin(),
                           [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
    return value;
}
}

void SkillLoader::loadSkills(const fs::path& directory) {
    std::vector<fs::path> files;
    for (const auto& entry : fs::directory_iterator(directory)) {
        if (entry.is_regular_file() && entry.path().extension() == ".md") files.push_back(entry.path());
    }
    std::ranges::sort(files);
    std::vector<Skill> loaded;
    for (const auto& path : files) {
        std::ifstream file(path);
        if (!file) throw std::runtime_error("Cannot open a skill file");
        Skill skill{pathToUtf8(path.stem()), {}, {}};
        std::string line;
        if (std::getline(file, line)) {
            if (trim(line) == "---") {
                bool closed = false;
                while (std::getline(file, line)) {
                    line = trim(line);
                    if (line == "---") {
                        closed = true;
                        break;
                    }
                    if (line.starts_with("name:")) skill.name = trim(line.substr(5));
                    if (line.starts_with("keywords:")) {
                        std::istringstream keywords(line.substr(9));
                        for (std::string keyword; std::getline(keywords, keyword, ',');) {
                            keyword = lowerAscii(trim(keyword));
                            if (!keyword.empty()) skill.keywords.push_back(std::move(keyword));
                        }
                    }
                }
                if (!closed) throw std::runtime_error("Skill front matter is missing its closing delimiter");
            } else {
                skill.content = line + '\n';
            }
        }
        while (std::getline(file, line)) skill.content += line + '\n';
        if (file.bad()) throw std::runtime_error("Cannot read a skill file");
        if (!skill.name.empty() && !skill.content.empty()) loaded.push_back(std::move(skill));
    }
    _skills = std::move(loaded);
}

const Skill* SkillLoader::selectSkill(const std::string& userInput) const {
    const auto input = lowerAscii(userInput);
    const Skill* selected = nullptr;
    std::size_t highest = 0;
    for (const auto& skill : _skills) {
        const auto matches = static_cast<std::size_t>(std::ranges::count_if(skill.keywords,
            [&input](const auto& keyword) { return input.contains(keyword); }));
        if (matches > highest) {
            highest = matches;
            selected = &skill;
        }
    }
    return selected;
}

const Skill* SkillLoader::findSkill(const std::string& name) const {
    const auto found = std::ranges::find(_skills, name, &Skill::name);
    return found == _skills.end() ? nullptr : &*found;
}
