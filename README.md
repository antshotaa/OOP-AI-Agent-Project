# OOP AI Agent

Framework C++ cho đồ án Lập trình hướng đối tượng. Agent dùng Ollama `/api/chat` để xử lý văn bản hoặc ảnh, thực thi công cụ, lưu lịch sử hội thoại và ghi quỹ đạo chạy. Benchmark chạy mỗi bài trong thư mục riêng và xuất kết quả JSON.

## Yêu cầu

- CMake 3.25+, Ninja hoặc trình tạo build tương đương.
- GCC 15+ là cấu hình C++26 đã kiểm thử. Có thể cấu hình `-DCMAKE_CXX_STANDARD=23` nếu trình biên dịch hỗ trợ `std::expected` và `resize_and_overwrite`.
- libcurl, nlohmann/json 3.11+ và SQLite3.
- Ollama và một mô hình hỗ trợ tool calling để chạy agent và benchmark. Build và CTest có thể chạy offline sau khi cài thư viện.

### Windows với MSYS2 UCRT64

Trong terminal **MSYS2 UCRT64**, tại thư mục gốc của repo:

```bash
pacman -S --needed mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-cmake mingw-w64-ucrt-x86_64-ninja mingw-w64-ucrt-x86_64-curl mingw-w64-ucrt-x86_64-nlohmann-json mingw-w64-ucrt-x86_64-sqlite3
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

### Linux

Cài GCC 15+ và các gói CMake, Ninja, libcurl, nlohmann/json, SQLite3 từ bản phân phối. Ví dụ với Debian/Ubuntu đã có `g++-15`:

```bash
sudo apt install cmake ninja-build libcurl4-openssl-dev nlohmann-json3-dev libsqlite3-dev
cmake -S . -B build -G Ninja -DCMAKE_CXX_COMPILER=g++-15 -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

## Chạy với Ollama

Khởi động `ollama serve` nếu dịch vụ Ollama chưa chạy, rồi tải mô hình:

```bash
ollama pull qwen2.5:3b
./build/OllamaTest
./build/OllamaTest --prompt "Dùng calculator để tính (15 + 2) * 9."
./build/run_eval
```

Trên Windows có thể dùng `.\build\OllamaTest.exe` và `.\build\run_eval.exe` trong PowerShell với `C:\msys64\ucrt64\bin` trong `PATH`. Chế độ hội thoại kết thúc với `/exit`. Chạy các lệnh từ gốc repo hoặc đặt `AGENT_ASSETS` tới gốc repo. CLI dùng `--image PATH` (tối đa 4 ảnh, 5 MiB/ảnh) cùng `--prompt`. Chọn mô hình vision có tool calling, ví dụ `gemma4:e2b` trên phiên bản Ollama hỗ trợ mô hình này.

| Biến môi trường | Mặc định | Tác dụng |
| --- | --- | --- |
| `OLLAMA_BASE_URL` | `http://127.0.0.1:11434` | URL gốc của Ollama |
| `OLLAMA_MODEL` | `qwen2.5:3b` | Tên model đã pull |
| `OLLAMA_TEMPERATURE` | `0` | Temperature, từ 0 đến 2 |
| `OLLAMA_MAX_TOKENS` | `512` | Giới hạn token sinh mỗi lượt |
| `OLLAMA_TIMEOUT_SECONDS` | `120` | Timeout mỗi HTTP request |
| `AGENT_MAX_STEPS` | `8` | Giới hạn lượt LLM mỗi lần chat |
| `AGENT_LOOP_WARNING` / `AGENT_LOOP_CRITICAL` | `2` / `3` | Số lần lặp hoặc cặp lặp để cảnh báo và dừng |
| `AGENT_TOOL_ALLOW` / `AGENT_TOOL_DENY` | Rỗng | Tên tool phân tách bằng dấu phẩy. Deny được ưu tiên |
| `AGENT_WORKSPACE` | `.agent-workspace` | Workspace và SQLite của chat |
| `AGENT_OUTPUT` | `.agent-runs` | Nơi xuất trajectory và benchmark |
| `AGENT_ASSETS` | `.` | Thư mục chứa prompt, skills và tập benchmark |
| `SEARXNG_BASE_URL` | Rỗng | Bật web search với SearXNG cấu hình `search.formats` có `json` |

Ví dụ cấu hình PowerShell:

```powershell
$env:OLLAMA_MODEL = 'gemma4:e2b'
.\build\OllamaTest.exe --prompt 'Mô tả ảnh này.' --image .\example.png
```

### Công cụ

| Tool | Chức năng |
| --- | --- |
| `calculator` | Số thập phân, ngoặc và bốn phép tính |
| `read_file`, `write_file` | Đọc/ghi đường dẫn tương đối trong workspace, giới hạn 1 MiB |
| `exec` | Chạy `platform`, `echo hello` hoặc `echo ready`. Trả output gộp stdout/stderr và mã thoát |
| `memory_save`, `memory_search` | Lưu và truy vấn ghi chú key/value bằng SQLite |
| `web_search` | Lấy tối đa 5 kết quả qua SearXNG đã cấu hình |
| `current_time` | Trả thời gian UTC theo ISO 8601 |
| `edit_file` | Thay đúng một chuỗi trong tệp workspace |
| `image_info` | Đọc định dạng và kích thước từ header PNG/GIF |

Ba công cụ cuối vận dụng các nhóm công cụ trạng thái phiên, sửa tệp và xử lý ảnh. [Danh mục công cụ OpenClaw](https://docs.openclaw.ai/tools)

Trong một lượt, agent thực thi nhóm lời gọi liên tiếp đầu tiên tới cùng một tool chỉ đọc. Nếu lời gọi đầu là `write_file`, `edit_file` hoặc `memory_save`, agent chỉ chạy lời gọi đó. Những lời gọi còn lại được ghi `skipped: true` trong trajectory để model có thể gửi lại sau khi nhận kết quả.

## Benchmark và tài liệu

`run_eval [TASKS_JSON] [OUTPUT_DIRECTORY]` chạy mặc định `benchmark/tasks.json`, gồm 4 bài dễ, 4 bài trung bình và 2 bài khó. Mỗi bài có lịch sử, workspace và CSDL riêng. Evaluator kiểm tra từ khóa hoặc điều kiện có cấu trúc như số lần gọi tool, nội dung tệp và regex của câu trả lời. Có thêm VLM evaluator cho tập bài tùy chỉnh.

Mỗi đợt tạo `batch-…/results.json` và các tệp `trajectory_<id>.json`. Mã thoát `0` nghĩa là tất cả bài đạt, `1` là có bài trượt và `2` là có lỗi khởi tạo. CTest dùng phản hồi lập sẵn để kiểm tra từng lớp và cách tính success rate. Nếu có Node.js 18+ trên `PATH`, CTest chạy thêm kiểm thử HTTP trên loopback.

- [Báo cáo đồ án](docs/report.md)
- [Bốn sơ đồ Mermaid](docs/architecture.md)
- [Kết quả mới nhất với qwen2.5:3b — 8/10](benchmark/results/qwen2.5-3b-sequenced/results.json)
- [Kết quả của mốc cơ sở — 6/10](benchmark/results/qwen2.5-3b/results.json)
- [Ollama Chat API](https://docs.ollama.com/api/chat)
- [SearXNG Search API](https://docs.searxng.org/dev/search_api.html)
