# Sequence Diagram: HarnessRunner Batch Evaluation

```mermaid
sequenceDiagram
    actor CLI as run_eval
    participant Runner as HarnessRunner
    participant Agent as AgentLoop
    participant Eval as Evaluator
    participant Traj as Trajectory

    CLI->>Runner: loadTasks("benchmark/tasks.json")
    Runner-->>CLI: vector<BenchmarkTask>
    CLI->>Runner: runAll(tasks, evaluator, trajectoryDir)
    loop For each BenchmarkTask
        Runner->>Agent: setStepHook(lambda)
        Runner->>Agent: run(freshHistory, task.prompt)
        Agent-->>Runner: finalAnswer + hookEvents
        Runner->>Traj: Trajectory::fromHistory(...)
        Traj-->>Runner: Trajectory
        Runner->>Eval: evaluate(task, trajectory)
        Eval-->>Runner: EvalResult
        opt trajectoryDir not empty
            Runner->>Traj: saveToFile(task_id.json)
        end
    end
    Runner-->>CLI: BenchmarkSummary
    CLI->>CLI: printSummary() & saveReport()
```
