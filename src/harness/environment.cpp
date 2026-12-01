#include "environment.h"

#include "tools/auxiliary_tools.h"
#include "tools/calc_tool.h"
#include "tools/exec_tool.h"
#include "tools/read_file_tool.h"
#include "tools/web_search_tool.h"
#include "tools/write_file_tool.h"

#include <random>
#include <stdexcept>

namespace fs = std::filesystem;

namespace {
fs::path ensureDirectory(const fs::path& path) {
    fs::create_directories(path);
    return fs::canonical(path);
}
}

fs::path createRunDirectory(const fs::path& parent, std::string_view prefix) {
    fs::create_directories(parent);
    std::random_device random;
    for (int attempt = 0; attempt < 32; ++attempt) {
        const auto dir = parent / (std::string(prefix) + std::to_string(random()));
        if (fs::create_directory(dir)) return fs::canonical(dir);
    }
    throw std::runtime_error("Cannot allocate a fresh run directory");
}

NativeEnvironment::NativeEnvironment(const fs::path& workspace, const ToolSettings& settings)
    : files_(ensureDirectory(workspace)), memory_(workspace / ".agent-memory.sqlite"),
      registry_(settings.policy) {
    registry_.registerTool(std::make_unique<Calculator>());
    registry_.registerTool(std::make_unique<ReadFileTool>(files_));
    registry_.registerTool(std::make_unique<WriteFileTool>(files_));
    registry_.registerTool(std::make_unique<ExecTool>());
    registry_.registerTool(std::make_unique<MemoryTool>(memory_, MemoryTool::Mode::Save));
    registry_.registerTool(std::make_unique<MemoryTool>(memory_, MemoryTool::Mode::Search));
    registry_.registerTool(std::make_unique<TimeTool>());
    registry_.registerTool(std::make_unique<EditFileTool>(files_));
    registry_.registerTool(std::make_unique<ImageInfoTool>(files_));
    if (!settings.searxngUrl.empty()) {
        registry_.registerTool(std::make_unique<WebSearchTool>(settings.searxngUrl));
    }
}

SandboxEnvironment::SandboxEnvironment(const fs::path& parent, const ToolSettings& settings)
    : workspace_(createRunDirectory(parent, "work-"), settings) {}
