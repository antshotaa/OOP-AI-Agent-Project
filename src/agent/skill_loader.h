#pragma once

#include <filesystem>
#include <string>
#include <vector>

using namespace std;

struct Skill {
    string name;
    vector<string> keywords;
    string content;
};

class SkillLoader {
private:
    vector<Skill> _skills;

public:
    void loadSkills(const std::filesystem::path& directory);
    const Skill* selectSkill(const string& task) const;
    const Skill* findSkill(const string& name) const;
};
