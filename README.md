# AI Agent Framework in C++

## 1. Introduction

AI Agent Framework is a **C++20** project developed as part of an Object-Oriented Programming (OOP) course.

The project aims to build a simplified AI Agent framework from scratch, inspired by frameworks such as LangChain and OpenClaw.

It connects to locally hosted Large Language Models (LLMs) through the Ollama API (or OpenAI-compatible endpoints such as Kaggle Strata / vLLM). The framework also provides a tool system that allows an AI Agent to request and execute external functions.

Unlike a traditional chatbot that only generates text, an AI Agent can decide when a tool is needed, request its execution, receive the result, and use that result to continue the conversation.

The main objective is to understand the architecture and implementation of an AI Agent using C++ and Object-Oriented Programming principles.

## 2. Features

### Implemented

- **LLM Clients:** `OllamaClient` (`/api/chat`) and `OpenAIClient` (`/v1/chat/completions`, compatible with Kaggle Strata `qwen4-35b-a3b`, OpenAI, vLLM), with multimodal `chatWithImages()` / `chatWithImage()` support.
- **Tool Interface:** Defines a common abstract interface (`Tool`) for all tools.
- **Tool Registry & Policy:** Runtime tool registration with allow/deny policy (`allowTool` / `denyTool`).
- **Calculator Tool:** Evaluates arithmetic expressions.
- **File & Shell & Web Tools:** `read_file`, `write_file`, `exec`, and `web_search` tools with workspace path safety via `FileManager`.
- **Long-Term Memory Tools (SQLite3):** `memory_save`, `memory_search`, and `memory_delete` backed by persistent SQLite3 database (`agent_memory.db`).
- **Agent Loop:** Template Method (`observe()` / `act()`) + Observer `StepHook` (`setStepHook`) for decoupled trajectory observation.
- **Multiple Tool Calls:** Processes multiple tool calls returned in one LLM response.
- **Loop Detection:** Detects both consecutive (`generic repeat`) and alternating (`ping-pong`) repeated tool calls with configurable `warning` and `critical` thresholds, plus `reset()` and `getLastReason()`.
- **System Prompt:** Loads the assistant's base instructions from an external text file.
- **Skill Loader:** Loads Markdown-based Skill files and provides trimmed, case-insensitive keyword-based Skill selection.
- **Skill Injection:** Adds the selected Skill's instructions to the system prompt before sending a request to the LLM.
- **Automatic Error Recovery:** Detects tool execution failures and injects the Error Recovery Skill automatically.
- **Harness and Evaluation:** `HarnessRunner`, `Trajectory` recording (with `StepHook` fallback), Strategy `Evaluator` hierarchy (`PlaceholderEvaluator`, `RuleBasedEvaluator` / `KeywordEvaluator`, `FunctionalEvaluator`, `CompositeEvaluator`), and `benchmark/run_eval.cpp` (10 tasks: 4 simple, 4 medium, 2 hard).
- **Unit & Integration Tests:** CTest-compatible test suite in `tests/test_main.cpp`.
- **UML Documentation:** Mermaid diagrams in `docs/` (`class_diagram.md`, `sequence_diagram_agent.md`, `sequence_diagram_harness.md`, `component_diagram.md`).

### In Progress

- **Tool System**
  - Improve argument validation and edge-case handling across tools.

- **Agent Reliability**
  - Strengthen HTTP, JSON, and context-window management for long conversations.

## 3. Technologies

| Technology | Purpose |
|---|---|
| C++20 | Main programming language |
| Ollama / OpenAI-compatible API | Local & remote LLM runtime |
| Qwen | Language model |
| libcurl | HTTP communication |
| nlohmann/json | JSON processing |
| SQLite3 | Persistent long-term memory database |
| CMake | Build system |
| vcpkg | Windows dependency management |
| Visual Studio Build Tools | MSVC compiler |

## 4. Project Structure

```text
Agent_25120015/
│
├── src/
│   ├── agent/
│   │   ├── agent_loop.h
│   │   ├── agent_loop.cpp
│   │   ├── loop_detector.h
│   │   ├── loop_detector.cpp
│   │   ├── skill_loader.h
│   │   └── skill_loader.cpp
│   │
│   ├── client/
│   │   ├── llm_client.h
│   │   ├── ollama_client.h
│   │   ├── ollama_client.cpp
│   │   ├── openai_client.h
│   │   └── openai_client.cpp
│   │
│   ├── tools/
│   │   ├── tool.h
│   │   ├── tool_registry.h
│   │   ├── tool_registry.cpp
│   │   ├── calc_tool.h
│   │   ├── calc_tool.cpp
│   │   ├── file_manager.h
│   │   ├── read_file_tool.h
│   │   ├── write_file_tool.h
│   │   ├── exec_tool.h
│   │   ├── exec_tool.cpp
│   │   ├── web_search_tool.h
│   │   ├── memory_tool.h
│   │   └── memory_tool.cpp
│   │
│   ├── harness/
│   │   ├── harness_runner.h
│   │   ├── harness_runner.cpp
│   │   ├── evaluator.h
│   │   ├── evaluator.cpp
│   │   ├── functional_evaluator.cpp
│   │   ├── rule_based_evaluator.cpp
│   │   ├── trajectory.h
│   │   └── trajectory.cpp
│   │
│   └── main.cpp
│
├── skills/
│   ├── error_recovery.md
│   ├── task_planner.md
│   └── placeholder.md
│
├── benchmark/
│   ├── run_eval.cpp
│   └── tasks.json
│
├── tests/
│   └── test_main.cpp
│
├── docs/
│   ├── class_diagram.md
│   ├── sequence_diagram_agent.md
│   ├── sequence_diagram_harness.md
│   └── component_diagram.md
│
├── system_prompt.txt
├── skill_format_instructions.txt
├── CMakeLists.txt
├── README.md
└── .gitignore
```

### Main Components

- **LLMClient / OllamaClient / OpenAIClient:** Abstract interface and concrete clients for communicating with Ollama and OpenAI-compatible APIs (supports text and multimodal image input).
- **Tool:** Abstract interface implemented by individual tools.
- **ToolRegistry:** Owns registered tools, enforces allow/deny policies, and provides tool definitions to the LLM.
- **MemoryTool (SQLite3):** Provides persistent long-term memory (`memory_save`, `memory_search`, `memory_delete`).
- **AgentLoop:** Manages the interaction cycle between the user, LLM, and tools with Observer `StepHook`.
- **LoopDetector:** Detects consecutive (`generic repeat`) and alternating (`ping-pong`) repeated tool calls.
- **SkillLoader:** Loads Skill files and selects a Skill based on the user's request.
- **Harness:** Runs benchmark tasks, records trajectories, and evaluates Agent behavior using pluggable evaluators.

## 5. Requirements

- Windows 10 or later, or a compatible Linux environment.
- **C++20** compiler (MSVC 2022, GCC 11+, or Clang 13+).
- CMake 3.20 or later.
- Git.
- Ollama (or OpenAI-compatible API endpoint).
- libcurl.
- nlohmann/json.
- SQLite3.

## 6. Installation and Setup

### Step 1: Clone the repository

```bash
git clone <YOUR_REPOSITORY_URL>
cd Agent_25120015
```

### Step 2: Install dependencies

#### Windows

Install Visual Studio 2022 Build Tools with the C++ workload, CMake, and vcpkg.

Install the required libraries:

```powershell
vcpkg install curl:x64-windows
vcpkg install nlohmann-json:x64-windows
vcpkg install sqlite3:x64-windows
```

The current Windows CMake configuration expects vcpkg at:

```text
C:/vcpkg
```

If vcpkg is installed elsewhere, update the toolchain path in `CMakeLists.txt`.

#### Linux / Kaggle

Install the required packages:

```bash
sudo apt-get update
sudo apt-get install -y build-essential cmake libcurl4-openssl-dev nlohmann-json3-dev libsqlite3-dev
```

### Step 3: Install and configure Ollama

Install Ollama from:

https://ollama.com/

The default model is selected in `OllamaClient` according to the operating system:

- Windows: `qwen2.5:3b`
- Linux: `qwen3.8:27b`

Pull the model configured for your environment. For example:

```bash
ollama pull qwen2.5:3b
```

Or, on Linux:

```bash
ollama pull qwen3.8:27b
```

Start the Ollama service if it is not already running:

```bash
ollama serve
```

The default API endpoint is:

```text
http://localhost:11434
```

### Step 4: Configure and build

#### Windows

```powershell
cmake -S . -B build-vcpkg -DVCPKG_TARGET_TRIPLET=x64-windows
cmake --build build-vcpkg --config Debug
```

The executable is generated at:

```text
build-vcpkg/Debug/OllamaTest.exe
```

#### Linux / Kaggle

```bash
cmake -S . -B build
cmake --build build --parallel 2
```

The executable is generated at:

```text
build/OllamaTest
```

### Step 5: Run the application

Run the executable from the project root directory. This is important because the application loads `system_prompt.txt` and the `skills/` directory using relative paths.

Windows:

```powershell
.\build-vcpkg\Debug\OllamaTest.exe
```

Linux:

```bash
./build/OllamaTest
```

### Step 6: Run Benchmark Evaluation & Tests

Run the benchmark harness (add `--mock` to test offline without Ollama, or `--openai` for Strata/Kaggle):

```powershell
.\build-vcpkg\Debug\run_eval.exe --mock
.\build-vcpkg\Debug\run_eval.exe --openai --url https://<ngrok-url> --key <api-key> --model qwen4-35b-a3b
.\build-vcpkg\Debug\run_eval.exe
```

Run the unit and integration test suite:

```powershell
.\build-vcpkg\Debug\run_tests.exe
ctest --test-dir build-vcpkg -C Debug --output-on-failure
```

## 7. Usage

After launching the application, select an option from the terminal menu:

```text
1. Trò chuyện với AI
2. Thoát
```

Enter a message when prompted. The Agent sends the request to the LLM and executes registered tools when requested.

### Example: Calculator

User input:

```text
Calculate 123 * 456
```

The LLM may request the Calculator tool with arguments similar to:

```json
{
    "expression": "123*456"
}
```

The Agent executes the tool and sends its result back to the LLM so it can generate a final response.

### Example: Skill Selection

The project stores Skills as Markdown files in the `skills/` directory.

Each Skill contains metadata and instructions:

```markdown
---
name: Task Planner
keywords: plan, planning, task, organize
---

Instructions
- Understand the user's goal.
- Break complex tasks into manageable steps.
- Use tools only when necessary.
```

The Skill Loader uses the metadata to select a relevant Skill. The selected instructions are added to the system prompt before the LLM request. When a tool execution fails, the **Error Recovery** Skill is automatically injected into the system prompt.

## 8. Object-Oriented Programming Concepts

### Encapsulation

Each component manages its own data and operations. For example, `OllamaClient` handles API communication, `Calculator` handles arithmetic evaluation, and `MemoryTool` encapsulates SQLite3 persistence.

### Inheritance

Concrete tools inherit from the abstract `Tool` interface. Concrete LLM clients inherit from `LLMClient`. Concrete evaluators inherit from `Evaluator`.

### Polymorphism

The `ToolRegistry` stores tools through `unique_ptr<Tool>`. The Agent executes different tools through the common interface without depending on their concrete implementations. Similarly, `HarnessRunner` accepts any `Evaluator` strategy.

### Abstraction

The project separates responsibilities into independent components:

- LLM communication (`LLMClient`).
- Tool definitions, execution, and policy (`Tool`, `ToolRegistry`).
- Agent orchestration (`AgentLoop`, `LoopDetector`, `SkillLoader`).
- Evaluation infrastructure (`HarnessRunner`, `Trajectory`, `Evaluator`).

## 9. Current Limitations and Future Improvements

- Strengthen HTTP, JSON, and context-window management for long conversations.
- Improve argument validation and edge-case handling across tools.
- Expand benchmark task suite with memory and web-search evaluations.

## 10. License

This project was developed for educational purposes as part of an Object-Oriented Programming course.
