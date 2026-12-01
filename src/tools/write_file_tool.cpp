#include "write_file_tool.h"

WriteFileTool::WriteFileTool(FileManager &fileManager) :
    _fileManager(fileManager)
{
    
}

string WriteFileTool::name() const{
    return "write_file";
}

string WriteFileTool::description() const {
    return "Write exact text to a workspace file in a standalone call. Returns the destination and the number of bytes written.";
}

nlohmann::json WriteFileTool::parameters() const{
    return {
        {"type", "object"},
        {"properties", {
            {"path", {
                {"type", "string"},
                {"description", "Exact relative destination path requested by the user"}
            }},
            {"contents", {
                {"type", "string"},
                {"description", "Literal text to write, using actual values from any prior tool results"}
            }}
        }},
        {"required", {"path", "contents"}}
    };
}

nlohmann::json WriteFileTool::exec(nlohmann::json &args){
    nlohmann::json result = {
        {"success", true},
        {"content", ""},
        {"error", ""}
    };
    string path = args.at("path");
    string contents = args.at("contents");
    FileResult fileResult = _fileManager.writeFile(path, contents);
    result["success"] = fileResult.success;
    result["content"] = fileResult.content;
    result["error"] = fileResult.error;
    if (fileResult.success) {
        result["path"] = path;
        result["bytes_written"] = contents.size();
    }
    return result;
}
