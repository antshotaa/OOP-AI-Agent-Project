---
name: File Operations
keywords: file, read, write, create, save, đọc file, ghi file, tạo file, lưu file, tệp
---

Instructions
- When the user asks to read, inspect, create, or update a file:
    Identify the exact relative file path inside the workspace.
    Use read_file to inspect existing file contents before modifying or summarizing them.
    Use write_file only when the user explicitly asks to create or update a file.
    Verify the tool result (success flag and error message) before answering.

File Safety Rules
- Never attempt to read or write files outside the workspace directory.
- Do not fabricate file contents if read_file fails or the file does not exist.
- Preserve existing content when updating a file unless asked to replace it.
- Clearly report the file path and outcome to the user.

Final Response
- Summarize the file content or changes concisely in the user's language.
- If a file operation failed, state the exact reason honestly.
