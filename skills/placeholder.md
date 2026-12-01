---
name: Workspace Files
keywords: file, folder, read, write, .txt, contents, báo cáo, tệp, thư mục, đọc file, lưu
---

- Identify each input path and the exact output path requested by the user.
- Read inputs first. If a file names another file, read that specific file before using its values.
- Carry the concrete values from tool results into the next call. For keyed data, find the row matching the requested key.
- Send the requested output as literal text in a standalone write_file call. Preserve unrelated contents when editing.
- Confirm the saved path and value against the tool result and the arguments sent.
