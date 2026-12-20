# Sequence Diagram: Single Agent Run

```mermaid
sequenceDiagram
    actor User
    participant AgentLoop
    participant SkillLoader
    participant LLMClient
    participant LoopDetector
    participant ToolRegistry
    participant Tool

    User->>AgentLoop: run(history, userInput)
    AgentLoop->>SkillLoader: selectSkill(userInput)
    SkillLoader-->>AgentLoop: Skill* (optional)
    loop step = 0 .. maxSteps - 1
        AgentLoop->>ToolRegistry: getToolDefinitions()
        ToolRegistry-->>AgentLoop: tools JSON
        AgentLoop->>LLMClient: observe(history, tools)
        LLMClient-->>AgentLoop: response JSON
        alt response has tool_calls
            AgentLoop->>LoopDetector: checkLoop(toolName, args)
            alt Critical loop
                AgentLoop-->>User: Abort message
            else Safe / Warning
                AgentLoop->>ToolRegistry: getTool(toolName)
                ToolRegistry-->>AgentLoop: Tool*
                AgentLoop->>Tool: act() -> exec(args)
                Tool-->>AgentLoop: result JSON
                opt stepHook set
                    AgentLoop-->>AgentLoop: _stepHook(AgentStepEvent)
                end
                opt tool failed
                    AgentLoop->>SkillLoader: findSkill("Error Recovery")
                end
            end
        else final text content
            AgentLoop-->>User: finalAnswer
        end
    end
```
