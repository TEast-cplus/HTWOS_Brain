# skill_service（C++20）

与 Python 版语义对齐的 Skill 契约管理面实现，依据《Robot OS V1.0 核心契约设计规范》**§2.6**。

## 依赖

- CMake ≥ 3.20
- C++20 编译器（MSVC 2022、Clang 17+、GCC 11+）
- 构建时通过 FetchContent 拉取：`nlohmann_json`、`cpp-httplib`、`googletest`

## 代码规范

遵循仓库 [`rules/hantewin-cpp-*.mdc`](../../../rules/)（与 `provider_service/cxx` 一致）：

- `.clang-format`：4 空格、78 列、函数 Allman 花括号
- 文件头 `@file` / `@brief` / `@author wangml` / 修改记录表
- 函数小驼峰、私有成员 `m_` 前缀、include guard `HTWOS_SKILL_*_H`

格式化：

```powershell
.\scripts\format.ps1   # 需本机 clang-format
```

## 构建

```powershell
$env:Path = [System.Environment]::GetEnvironmentVariable("Path","Machine") + ";" + [System.Environment]::GetEnvironmentVariable("Path","User")
cd e:\HTWOS_brain\services\skill_service\cxx
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

## 运行

```powershell
$env:HTWOS_SKILL_MANIFEST_DIR = "e:\HTWOS_brain\services\skill_service\data\manifests"
.\build\Release\skill_service.exe --port 8302
```

默认读取 `../data/manifests`（与 Python 版共用 Manifest）。

## 目录

| 路径 | 说明 |
|---|---|
| `include/htwos/skill/` | 契约类型、Registry、Runtime、HTTP |
| `src/` | 实现与 `main` |
| `tests/` | GTest（状态机、Registry、Runtime） |

HTTP 接口与 Python 版一致，详见 [`../docs/API.md`](../docs/API.md)。