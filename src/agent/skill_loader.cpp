#include "skill_loader.h"
#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>

using namespace std;
namespace fs = std::filesystem;

namespace {

string trimCopy(const string& s) {
    size_t start = 0;
    while (start < s.size() && isspace(static_cast<unsigned char>(s[start]))) {
        ++start;
    }
    size_t end = s.size();
    while (end > start && isspace(static_cast<unsigned char>(s[end - 1]))) {
        --end;
    }
    return s.substr(start, end - start);
}

string toLowerCopy(const string& s) {
    string out = s;
    transform(out.begin(), out.end(), out.begin(), [](unsigned char ch) {
        return static_cast<char>(tolower(ch));
    });
    return out;
}

} // namespace

void SkillLoader::loadSkills(const string& directory) { // đọc và nạp skill vào bộ nhớ (cụ thể là vào vector skills)
    _skills.clear();
    if (!fs::exists(directory) || !fs::is_directory(directory)) {
        cout << "ERROR: Đường dẫn không hợp lệ." << endl;
        return;
    }

    // trong thư mục có đường dẫn directory sẽ có các file .md các skills, mỗi entry là một file đấy
    // sau đó thì duyệt qua từng file để nạp skill
    for (const auto& entry : fs::directory_iterator(directory)) { 
        if (!entry.is_regular_file()) continue;
        if (entry.path().extension() != ".md") continue;

        ifstream file(entry.path());
        if (!file.is_open()) continue;

        Skill skill;
        skill.name = entry.path().stem().string();

        string line;
        bool readingContent = true;

        while (getline(file, line)) {
            if (!line.empty() && line.back() == '\r') {
                line.pop_back();
            }
            if (line == "---") {
                readingContent = !readingContent; 
                // mỗi dòng --- phân biệt một loại content khác nhau
                // ta lật biến readingContent để phân biệt 2 loại content trong file .md
                // đó là metadata (name và keywords) và các chỉ dẫn (skill)
                
                continue;
            }

            if (!readingContent) { // đọc metadata trước
                if (line.find("name: ") == 0) {
                    skill.name = trimCopy(line.substr(6));
                }
                else if (line.find("keywords: ") == 0) {
                    stringstream ss(line.substr(10));
                    string keyword;

                    while (getline(ss, keyword, ',')) {
                        string cleaned = toLowerCopy(trimCopy(keyword));
                        if (!cleaned.empty()) {
                            skill.keywords.push_back(cleaned);
                        }
                    }
                }
            }
            else {
                skill.content += line + '\n';
            }
        }

        _skills.push_back(skill);
    }
}

const Skill* SkillLoader::selectSkill(const string& userInput) const {
    const Skill* bestSkill = nullptr;
    int maxKeywordCount = 0;
    const string loweredInput = toLowerCopy(userInput);

    for (const auto& skill : _skills) {
        int keywordCount = 0;
        for (const string& keyword : skill.keywords) {
            if (!keyword.empty() && loweredInput.find(keyword) != string::npos) {
                keywordCount++;
            }
        }
        if (maxKeywordCount < keywordCount) {
            maxKeywordCount = keywordCount;
            bestSkill = &skill;
        }
    }

    return bestSkill;
}

const Skill* SkillLoader::findSkill(const string& name) const {
    for (const auto& skill : _skills) {
        if (skill.name == name) {
            return &skill;
        }
    }

    return nullptr;
}
