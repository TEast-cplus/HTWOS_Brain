# provider_service（C++）

```powershell
.\scripts\build.ps1
.\build\provider_service.exe --port 8401
```

代码风格见仓库 `rules/hantewin-cpp-*.mdc`；本目录提供 `.clang-format`（4 空格、列宽 78、函数 Allman 花括号）。

环境变量：

- `HTWOS_BODY_MANIFEST_DIR`：Body Manifest 目录（默认 `data/body_manifests`）