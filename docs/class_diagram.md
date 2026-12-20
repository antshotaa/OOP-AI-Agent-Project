# Class Diagram

```mermaid
classDiagram
    class LLMClient {
        <<abstract>>
        +chat(messages, tools) json*
        +chatWithImage(messages, imageBase64, tools) json
    }
    class OllamaClient {
        -_base_url: string
        -_model: string
        +chat(messages, tools) json
    }
    class OpenAIClient {
        -_baseUrl: string
        -_apiKey: string
        -_model: string
        +chat(messages, tools) json
        +chatWithImage(messages, imageBase64, tools) json
    }
    LLMClient <|-- OllamaClient
    LLMClient <|-- OpenAIClient

    class Tool {
        <<abstract>>
        +name() string*
        +description() string*
        +exec(args) json*
        +parameters() json*
    }
    class Calculator
    class ReadFileTool
    class WriteFileTool
    class ExecTool
    class WebSearchTool
    Tool <|-- Calculator
    Tool <|-- ReadFileTool
    Tool <|-- WriteFileTool
    Tool <|-- ExecTool
    Tool <|-- WebSearchTool

    class FileManager {
        -_workspace: path
        +readFile(path) FileResult
        +writeFile(path, contents) FileResult
    }
    ReadFileTool --> FileManager
    WriteFileTool --> FileManager

    class ToolRegistry {
        -tools: vector~unique_ptr~Tool~~
        -_allowedTools: unordered_set~string~
        -_deniedTools: unordered_set~string~
        +registerTool(tool) bool
        +allowTool(name) void
        +denyTool(name) void
        +getTool(name) Tool*
        +getToolDefinitions() json
    }
    ToolRegistry o-- Tool

    class SkillLoader {
        -_skills: vector~Skill~
        +loadSkills(directory) void
        +selectSkill(task) Skill*
        +findSkill(name) Skill*
    }

    class LoopDetector {
        -_warningThreshold: int
        -_maxLoop: int
        +checkLoop(toolName, args) LoopStatus
        +isLoop(toolName, args) bool
    }

    class AgentLoop {
        #_client: LLMClient&
        #_registry: ToolRegistry&
        #_skillLoader: SkillLoader&
        #_stepHook: StepHook
        #observe(history, tools) json
        #act(toolName, arguments) json
        +setStepHook(hook) void
        +run(history, userInput) string
    }
    AgentLoop --> LLMClient
    AgentLoop --> ToolRegistry
    AgentLoop --> SkillLoader
    AgentLoop ..> LoopDetector

    class Evaluator {
        <<abstract>>
        +name() string*
        +evaluate(task, trajectory) EvalResult*
    }
    class PlaceholderEvaluator
    class RuleBasedEvaluator
    class FunctionalEvaluator
    class CompositeEvaluator {
        -_evaluators: vector~unique_ptr~Evaluator~~
        +addEvaluator(evaluator) void
    }
    Evaluator <|-- PlaceholderEvaluator
    Evaluator <|-- RuleBasedEvaluator
    Evaluator <|-- FunctionalEvaluator
    Evaluator <|-- CompositeEvaluator
    CompositeEvaluator o-- Evaluator

    class Trajectory {
        +taskId: string
        +prompt: string
        +finalAnswer: string
        +toolCalls: vector~ToolCallRecord~
        +latencyMs: long long
        +fromHistory(...) Trajectory
        +saveToFile(path) bool
    }

    class HarnessRunner {
        -_client: LLMClient&
        -_registry: ToolRegistry&
        -_skillLoader: SkillLoader&
        +loadTasks(path) vector~BenchmarkTask~
        +runTask(task, evaluator) TaskRunReport
        +runAll(tasks, evaluator, dir) BenchmarkSummary
    }
    HarnessRunner ..> AgentLoop : creates & injects stepHook
    HarnessRunner --> Evaluator
    HarnessRunner --> Trajectory
```
