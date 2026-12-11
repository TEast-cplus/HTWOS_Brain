# Provider Service（Provider Manager + Unified HAL）

C++20 实现，映射《Robot OS V1.0 核心契约设计规范》**第四章 Provider 契约**与 **§4.8 HAL 职责边界**。

- 可执行文件：`services/provider_service/cxx` → `provider_service`（默认端口 **8401**）
- 文档：`docs/API.md`、`CHANGELOG.md`、`docs/TEST_SCOPE.md`
- Body Manifest 样例：`data/body_manifests/`

```powershell
cd services/provider_service/cxx
.\scripts\build.ps1
.\build\provider_service.exe --port 8401
```