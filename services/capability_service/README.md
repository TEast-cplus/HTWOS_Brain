# capability_service_cpp

《Robot OS V1.0》**第三章 Capability** 的 C++20 主实现（SVC-401/402 MVP）。HTTP JSON API；路径与 §8 接口清单对齐。

- 契约参考：`docs/_contract_extract.txt` 第三章 Capability（Manifest、QoS、错误码 E-CAP-*）
- 接口文档：`docs/capability_service/API.md`
- 目录布局贴近 `contract/capability/`（`types` + `store` + HTTP 门面）

## 代码规范

遵循 [`rules/hantewin-cpp-*.mdc`](../../rules/)（与 `provider_service/cxx` 一致）：文件头、
`HTWOS_CAPABILITY_*_H` guard、小驼峰方法、`m_` 成员、Doxygen 注释、
`.clang-format`（4 空格 / 78 列 / Allman 花括号）。

```powershell
.\scripts\format.ps1
```

## 构建

需 **CMake ≥ 3.20**、支持 C++20 的编译器（MSVC / GCC / Clang），构建时自动拉取 `nlohmann/json`、`cpp-httplib`、`doctest`。

```powershell
cd services/capability_service_cpp
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

## 运行

```powershell
$env:CAPABILITY_HTTP_PORT="8077"
.\build\Release\capability_service_cpp.exe
```

## 测试

```powershell
.\build\Release\capability_service_tests.exe
```

用例覆盖与 Python 套件同范围的 HTTP 场景（健康检查、调用、404、幂等、不健康阻断）及 Store 单元测试。