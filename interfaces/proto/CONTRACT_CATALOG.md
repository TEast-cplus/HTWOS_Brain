# Robot OS V1.0 — Service / RPC Catalog

权威副本；与 `docs/Robot_OS_V1.0_Protobuf_/robot_os_v1_proto/CONTRACT_CATALOG.md` 保持同步。

All methods are defined in the `.proto` files under `htwos/**/v1/`.

| Logical module | gRPC service | RPCs |
|---|---|---|
| M1 Task Runtime | `htwos.task.v1.TaskService` | `CreateTask`, `GetTask`, `CancelTask`, `PauseTask`, `ResumeTask`, `ListTasks`, `WatchTaskEvents` |
| M2 Agent Runtime | `htwos.agent.v1.AgentService` | `StartAgent`, `GetAgentStatus`, `RequestReplan`, `UpdateAgentContext`, `StopAgent`, `WatchAgentEvents` |
| M3 Embodied Execution | `htwos.embodied.v1.EmbodiedExecutionService` | `StartBehavior`, `UpdateBehaviorGoal`, `StopBehavior`, `GetWorldState`, `WatchWorldState`, `WatchExecutionFeedback` |
| M4 Skill Runtime | `htwos.skill.v1.SkillService` | `RegisterSkill`, `GetSkill`, `ListSkills`, `ExecuteSkill`, `GetSkillStatus`, `CancelSkill`, `PauseSkill`, `ResumeSkill`, `WatchSkillEvents` |
| M5 Capability Runtime | `htwos.capability.v1.CapabilityService` | `RegisterCapability`, `RegisterProvider`, `ResolveCapability`, `InvokeCapability`, `InvokeCapabilityStream`, `GetInvocation`, `CancelInvocation`, `GetProviderHealth` |
| M6 Model Runtime | `htwos.model.v1.ModelService` | `RegisterModel`, `GetModelManifest`, `GetModelInstance`, `ListModels`, `LoadModel`, `UnloadModel`, `Infer`, `InferStream`, `StreamInference`, `GetInferenceJob`, `CancelInference`, `WatchModelEvents` |
| M7 Action & Safety Runtime | `htwos.action.v1.ActionService` | `SubmitAction`, `GetActionStatus`, `CancelAction`, `GetSafetyState`, `WatchActionEvents` |
| M8 Device & HAL Runtime | `htwos.device.v1.DeviceService` | `ListDevices`, `GetDevice`, `StartSensorStream`, `StopSensorStream`, `ReadSensorSnapshot`, `ApplyActuatorOutput`, `GetSafetyTelemetry`, `WatchDeviceEvents` |
| Shared support | `htwos.events.v1.EventBusService` | `PublishEvent`, `SubscribeEvents` |