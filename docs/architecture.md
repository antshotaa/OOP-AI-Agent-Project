# Sơ đồ kiến trúc

## Sơ đồ lớp

```mermaid
classDiagram
    direction LR
    class LLMClient {
        <<abstract>>
        +chat(messages, tools) json
    }
    class OllamaClient {
        +chat(messages, tools) json
    }
    class AgentLoop {
        +run(history, input, images, hook) RunResult
        #observe(history, tools) json
        #act(name, args) json
    }
    class LoopDetector {
        +observe(name, args) optional~LoopNotice~
    }
    class SkillLoader {
        +loadSkills(directory)
        +selectSkill(task) Skill
    }
    class Skill
    class Step {
        +id
        +thought
        +action
        +toolResult
        +latencyMs
        +tokens
    }
    class Trajectory {
        +record(step)
        +finish(result, elapsed)
        +toJson() json
    }
    class Environment {
        <<abstract>>
        +files() FileManager
        +registry() ToolRegistry
    }
    class NativeEnvironment
    class SandboxEnvironment
    class ToolRegistry {
        +registerTool(tool) bool
        +getTool(name) Tool
        +getToolDefinitions() json
    }
    class ToolPolicy {
        +permits(name) bool
    }
    class Tool {
        <<abstract>>
        +name() string
        +description() string
        +parameters() json
        +mutatesState() bool
        +exec(args) json
    }
    class FileManager {
        +readFile(path) FileResult
        +writeFile(path, content) FileResult
    }
    class MemoryStore
    class Evaluator {
        <<abstract>>
        +evaluate(trajectory, files, criteria) Evaluation
    }
    class KeywordEvaluator
    class FunctionalEvaluator
    class VLMEvaluator
    class HarnessRunner {
        +runBatch(tasks, output) json
    }

    LLMClient <|-- OllamaClient
    AgentLoop --> LLMClient
    AgentLoop --> ToolRegistry
    AgentLoop --> SkillLoader
    AgentLoop ..> LoopDetector
    AgentLoop ..> Step : emits via hook
    SkillLoader *-- Skill
    Trajectory *-- Step
    HarnessRunner ..> AgentLoop : runs and installs hook
    HarnessRunner ..> Trajectory
    HarnessRunner ..> SandboxEnvironment
    HarnessRunner *-- Evaluator
    Evaluator <|-- KeywordEvaluator
    Evaluator <|-- FunctionalEvaluator
    Evaluator <|-- VLMEvaluator
    Evaluator ..> Trajectory
    FunctionalEvaluator ..> FileManager
    VLMEvaluator --> LLMClient
    Environment <|-- NativeEnvironment
    Environment <|-- SandboxEnvironment
    SandboxEnvironment *-- NativeEnvironment
    NativeEnvironment *-- FileManager
    NativeEnvironment *-- MemoryStore
    NativeEnvironment *-- ToolRegistry
    ToolRegistry *-- Tool
    ToolRegistry *-- ToolPolicy
    Tool <|-- Calculator
    Tool <|-- ExecTool
    Tool <|-- ReadFileTool
    Tool <|-- WriteFileTool
    Tool <|-- MemoryTool
    Tool <|-- WebSearchTool
    Tool <|-- EditFileTool
    Tool <|-- TimeTool
    Tool <|-- ImageInfoTool
    MemoryTool --> MemoryStore
    ReadFileTool --> FileManager
    WriteFileTool --> FileManager
    EditFileTool --> FileManager
    ImageInfoTool --> FileManager
```

## Sequence một lần agent chạy

```mermaid
sequenceDiagram
    actor Caller
    participant A as AgentLoop
    participant S as SkillLoader
    participant L as LLMClient
    participant D as LoopDetector
    participant R as ToolRegistry
    participant T as Tool
    participant H as StepHook

    Caller->>A: run(history, input, images, hook)
    A->>S: selectSkill(input)
    S-->>A: skill
    A->>A: Tạo system message và thêm user message
    A->>R: getToolDefinitions()
    loop Tối đa max_steps lượt
        A->>L: observe(history, tools)
        L-->>A: Assistant message, tool calls và tokens
        alt Có tool calls hợp lệ
            loop Từng tool call
                A->>D: observe(name, args)
                alt Đạt ngưỡng critical
                    A->>A: Ghi skipped cho các call còn lại
                else Có thể tiếp tục
                    A->>R: getTool(name)
                    alt Lệnh ghi trong lượt có nhiều tool
                        A->>A: Hoãn lệnh ghi, ghi tool message yêu cầu gửi lại
                    else Tool được phép
                        A->>T: exec(args)
                        T-->>A: Kết quả hoặc lỗi
                    end
                end
                A->>A: Thêm tool message và bật skill phục hồi nếu lỗi
            end
            A->>H: step gồm calls và kết quả
        else Câu trả lời hoặc lỗi
            A->>H: step cuối
            A-->>Caller: RunResult
        end
    end
    opt Đến giới hạn hoặc phát hiện lặp
        A-->>Caller: Trạng thái dừng
    end
```

## Sequence benchmark

```mermaid
sequenceDiagram
    actor Operator
    participant B as run_eval
    participant H as HarnessRunner
    participant E as SandboxEnvironment
    participant A as AgentLoop
    participant T as Trajectory
    participant V as Evaluator
    participant O as JSON files

    Operator->>B: run_eval(tasks, output)
    B->>B: loadTasks()
    B->>H: runBatch(tasks, output)
    loop Từng bài
        H->>E: Tạo workspace và SQLite riêng
        H->>E: Ghi fixtures
        H->>A: run(instruction, step hook)
        loop Từng bước agent
            A->>T: record(step) qua hook
        end
        A-->>H: RunResult
        H->>T: finish(result, elapsed)
        H->>V: evaluate(trajectory, files, criteria)
        V-->>H: pass/fail và lý do
        H->>O: trajectory_<id>.json
    end
    H->>O: results.json
    H-->>B: success rate
    B-->>Operator: In kết quả và mã thoát
```

## Sơ đồ thành phần

```mermaid
flowchart LR
    CLI[OllamaTest CLI] --> Agent[Agent]
    Batch[run_eval] --> Harness[Harness]
    Harness --> Agent
    Harness --> Eval[Evaluators]
    Harness --> Env[Environment]
    CLI --> Env
    Harness --> Logs[Trajectory và báo cáo JSON]
    CLI --> Logs
    Eval --> Logs
    Eval --> Files[FileManager]
    Eval --> Client[LLMClient]
    Agent --> Client
    Agent --> Skills[SkillLoader]
    Agent --> Registry[ToolRegistry và policy]
    Client --> Ollama[Ollama HTTP API]
    Env --> Registry
    Registry --> Tools[Tool implementations]
    Tools --> Files
    Tools --> SQLite[(SQLite)]
    Tools --> Search[SearXNG Search API]
```
