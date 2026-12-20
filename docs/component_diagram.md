# Component Diagram

```mermaid
flowchart LR
    Main["main.cpp (Interactive CLI)"] --> Core
    EvalCLI["benchmark/run_eval.cpp"] --> Harness
    Tests["tests/test_main.cpp"] --> Core
    Tests --> Harness

    subgraph Core["agent_core"]
        Agent["agent/ (AgentLoop, LoopDetector, SkillLoader)"]
        Client["client/ (LLMClient, OllamaClient, OpenAIClient)"]
        Tools["tools/ (Tool, ToolRegistry, Calculator, File, Exec, WebSearch)"]
        Harness["harness/ (HarnessRunner, Trajectory, Evaluator)"]
    end

    Agent --> Client
    Agent --> Tools
    Harness ..> Agent : "Observer stepHook"
    Client --> ExtLLM["Ollama / Strata / OpenAI API"]
    Tools --> ExtSys["Workspace FS / Shell / Web"]
```
