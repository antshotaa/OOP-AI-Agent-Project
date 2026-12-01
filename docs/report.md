# Báo cáo thiết kế OOP AI Agent

## Tổng quan

Chương trình kết nối Ollama từ C++ để thực hiện yêu cầu có hoặc không có công cụ. CLI giữ hội thoại qua nhiều lượt. Harness chạy từng bài trên một workspace mới, chấm kết quả và xuất trajectory để đối chiếu bước chạy, tham số, kết quả, token và thời gian.

| Tầng | Trách nhiệm |
| --- | --- |
| LLM client | Gửi POST `/api/chat` qua libcurl, truyền tham số model và ảnh Base64, phân biệt lỗi HTTP, lỗi kết nối và JSON lỗi |
| Agent | Chọn skill, gọi LLM, xác thực tool calls, thực thi qua registry, cập nhật history, phát sự kiện cho hook |
| Tool và Environment | Đăng ký tool lúc chạy, áp dụng allow/deny, tổ chức thao tác tệp, SQLite và SearXNG |
| Harness và Evaluator | Dựng môi trường từng bài, ghi trajectory, chọn cách chấm và tổng hợp success rate |

```mermaid
flowchart LR
    CLI[CLI hoặc Harness] --> Agent[AgentLoop]
    Agent --> Ollama[OllamaClient]
    Agent --> Registry[ToolRegistry]
    Agent --> Skills[SkillLoader]
    CLI --> Record[Trajectory và Evaluator]
```

[Sơ đồ lớp, hai sơ đồ sequence và sơ đồ thành phần chi tiết](architecture.md)

## Thiết kế hướng đối tượng

- **Strategy.** Harness chọn `KeywordEvaluator`, `FunctionalEvaluator` hoặc `VLMEvaluator` qua interface `Evaluator`. Keyword kiểm tra từ khóa trong câu trả lời. Functional đối chiếu output thực tế, regex và tool calls. VLM yêu cầu model đưa phán quyết về ảnh theo tiêu chí của bài.
- **Template Method.** `AgentLoop::run()` giữ trình tự Observe → Act → Observe và giới hạn bước. Lớp con có thể override `observe()` hoặc `act()` để thay một bước.
- **Registry.** `ToolRegistry` sở hữu các tool qua `std::unique_ptr`, tạo danh sách schema động và tra theo tên. Policy được áp dụng khi công bố schema và khi tra tool để thực thi.
- **Observer / Hook.** `StepHook` là callback do bên gọi cung cấp. `HarnessRunner` dùng callback này để đưa `Step` vào `Trajectory`. Agent có thể chạy trực tiếp từ CLI qua cùng interface.

`NativeEnvironment` dùng workspace do người chạy cấu hình. `SandboxEnvironment` cấp thư mục làm việc và database riêng cho từng bài. Đây là cách cô lập dữ liệu ở tầng ứng dụng. `exec` ánh xạ ba tên chẩn đoán sang lệnh cố định. Với tệp, đường dẫn tương đối được kiểm tra trước khi đọc hoặc ghi. Ghi tệp hoàn tất ở tệp tạm trước khi thay đích.

## Kỹ thuật C++

| Chuẩn | Sử dụng trong mã nguồn |
| --- | --- |
| C++17 | `std::filesystem` cho workspace và skills, `std::optional` cho cảnh báo vòng lặp, structured bindings cho registry và kết quả thống kê, `std::unique_ptr` và `std::function` cho sở hữu và hook |
| C++20 | `std::ranges` cho chọn skill và xác thực chuỗi, `starts_with`/`ends_with` cho metadata và đường dẫn, `contains` trên container cho policy |
| C++23 | `std::expected` cho kết quả phân giải đường dẫn, `resize_and_overwrite` để mã hóa Base64 vào bộ đệm, `std::string::contains` cho keyword |
| C++26 | Thông báo `static_assert` ở dạng biểu thức hằng `std::string_view` trong bộ mã hóa Base64. Bản build C++23 dùng thông báo literal |

Curl và SQLite được giải phóng bằng RAII, kể cả khi HTTP request, khởi tạo SQLite hoặc chuẩn bị statement bị lỗi. Lỗi tool được đưa vào tool message để model có thể sửa tham số và chạy tiếp.

## Khó khăn và xử lý

- Model có thể trả nhiều tool calls cùng lượt hoặc lặp lại một thao tác. Agent xác thực cả nhóm trước khi nhận yêu cầu thực thi và luôn tạo tool message tương ứng, kể cả khi một call lỗi hoặc bị dừng vì vòng lặp.
- Template của Qwen2.5 chỉ hiển thị `content` từ tool message. JSON bên trong trường này chứa tên tool, đường dẫn khi đọc tệp và biểu thức khi tính để model nối từng kết quả với đúng lời gọi.
- Tool có thể khai báo rằng nó thay đổi trạng thái. Mỗi lượt chỉ chạy nhóm đầu tiên cùng một tool chỉ đọc, hoặc một thao tác ghi nếu đó là lời gọi đầu tiên. Những lời gọi sau được hoãn để model đọc kết quả rồi gửi lại nếu cần.
- Trạng thái từ bài chạy trước có thể làm sai phép đo. Harness cấp workspace và SQLite mới, nạp fixtures rồi dùng history trống cho mỗi bài.
- Câu trả lời đúng từ khóa có thể che giấu thao tác tệp sai. Các bài tác động lên tệp kiểm tra nội dung thực tế và số lần gọi công cụ, song song với việc kiểm tra câu trả lời khi đề bài yêu cầu.

## Benchmark

Bộ dữ liệu gồm 4 bài dễ, 4 bài trung bình và 2 bài khó. Success rate bằng số bài đạt chia tổng số bài. Kết quả kèm breakdown theo độ khó. CTest có kiểm thử độc lập cho lỗi định dạng Ollama, sắp xếp tool messages, chặn lặp, cô lập SQLite và xuất JSON. Khi có Node.js, CTest chạy thêm một kiểm thử HTTP cục bộ cho image Base64 và SearXNG.

Các lượt đo dùng `qwen2.5:3b`, Ollama 0.12.11 chạy cục bộ trên CPU, `temperature=0` và 512 token đầu ra mỗi lượt. Build dùng GCC 15.2.0 ở chế độ C++26 trên Windows. Hai kiểm thử CTest đều đạt. Benchmark giữ nguyên dữ liệu đầu vào và tiêu chí chấm.

### Mốc cơ sở

| Độ khó | Bài đạt | Tổng số bài |
| --- | ---: | ---: |
| Dễ | 4 | 4 |
| Trung bình | 2 | 4 |
| Khó | 0 | 2 |
| **Tổng** | **6** | **10** |

**Success rate 60%.** [Kết quả JSON và các trajectory của lượt đo](../benchmark/results/qwen2.5-3b/)

| Bài trượt | Quan sát từ trajectory | Thay đổi có thể thử |
| --- | --- | --- |
| `medium_inventory` | Model gửi biểu thức với tên biến. Sau khi calculator trả `84`, tệp vẫn chứa `42` dù câu trả lời nói đã lưu `84`. | Chỉ ghi sau khi nhận kết quả tính và dùng `read_file` để xác minh trước khi báo hoàn tất. |
| `medium_diagnostic` | `exec` trả `hello` với mã thoát `0`. Model ghi chuỗi giữ chỗ `$stdout_without_newline` vào `result.txt`. | Dùng trực tiếp giá trị `output`, bỏ khoảng trắng ở hai đầu và đối chiếu đường dẫn với yêu cầu. |
| `hard_shipping` | Model đọc đúng hai tệp nhưng gửi calculator các số khác với dữ liệu. `total.txt` chứa `35`, giá trị dự kiến là `41`. | Trích SKU, số lượng và đơn giá trước khi lập biểu thức. So sánh subtotal với ngưỡng rồi mới cộng phí. |
| `hard_archive` | Model đọc `index.txt`, bỏ qua `batch-b.txt` và gửi biểu thức chứa tên hàm vào calculator. Memory lưu `0` thay cho `17`. | Gọi `read_file` riêng để mở tệp đã chọn trước khi tính và lưu kết quả. |

### Thử nghiệm hoãn mọi lệnh ghi trong lượt gộp

Phiên bản `0146a1b` thêm tên tool và dữ liệu nguồn vào kết quả. Phiên bản này hoãn mọi lệnh ghi cùng lượt với tool khác. `medium_diagnostic` và `hard_shipping` chuyển sang đạt. `medium_memory` trượt vì lệnh lưu liên tục bị hoãn, còn `medium_edit` dừng ở câu trả lời mô tả thao tác sửa tệp. Tổng vẫn là 6/10. [Kết quả và trajectory của thử nghiệm](../benchmark/results/qwen2.5-3b-write-deferral/)

### Kết quả sau khi thực thi theo nhóm

| Độ khó | Mốc cơ sở | Hoãn mọi lệnh ghi trong lượt gộp | Thực thi theo nhóm |
| --- | ---: | ---: | ---: |
| Dễ | 4/4 | 4/4 | 4/4 |
| Trung bình | 2/4 | 1/4 | 4/4 |
| Khó | 0/2 | 1/2 | 0/2 |
| **Tổng** | **6/10 (60%)** | **6/10 (60%)** | **8/10 (80%)** |

Phiên bản `140bfcd` chạy đủ bốn bài trung bình. Ở `medium_inventory`, agent đọc `inventory.txt`, tính `7 * 12` và ghi đúng `84` vào `count.txt`. Trajectory cũng cho thấy một lệnh lưu bộ nhớ dư và câu trả lời nhầm giá trị `84` với số byte. Tiêu chí của bài kiểm tra nội dung tệp.

- `hard_shipping` đọc đúng hai tệp. Khi lập biểu thức, model dùng số khác với dữ liệu. Lệnh ghi `total.txt` bị hoãn và model kết thúc trước khi gửi lại.
- `hard_archive` đọc `index.txt` rồi bỏ qua `batch-b.txt`. Lệnh lưu `audit_total` bị hoãn và cuối cùng truy vấn bộ nhớ trả danh sách trống.

[Kết quả JSON và 10 trajectory của phiên bản đạt 80%](../benchmark/results/qwen2.5-3b-sequenced/)

Kiểm thử HTTP dùng server giả lập cho SearXNG và phần gửi ảnh. Benchmark trên đánh giá các bài văn bản.

## Tự đánh giá theo rubric

| Tiêu chí | Minh chứng |
| --- | --- |
| Thiết kế OOP | Bốn pattern, các interface trừu tượng, sơ đồ Mermaid và hướng phụ thuộc từ harness tới agent |
| Kỹ thuật C++ | Các kỹ thuật và vị trí sử dụng trong bảng trên, tài nguyên quản lý bằng RAII |
| Chức năng | CLI hội thoại và ảnh, registry, recovery skill, hai kiểu vòng lặp, JSON per run |
| Benchmark | 10 bài theo 3 mức, Keyword/Functional evaluator và báo cáo máy đọc được |
| Tài liệu | README có lệnh build/run, tài liệu thiết kế và kịch bản demo bên dưới |

## Kịch bản demo

1. Build và chạy CTest từ gốc repo.
2. Hỏi agent tính biểu thức rồi lưu kết quả bằng `write_file`. Mở tệp trong `.agent-workspace` và đối chiếu với trajectory.
3. Chạy `run_eval`, mở `results.json` và kiểm tra một trajectory của bài có điều kiện.
4. Đổi sang model vision và thử `OllamaTest --prompt "Mô tả ảnh này" --image image.png`.

Mục nộp bài yêu cầu bổ sung link YouTube Unlisted vào báo cáo sau khi đăng video demo.
