# HAL 抽象（HTW-ROS-STD-001 §7）

V1.0 设备接口（`ICamera`、`IMotor` 等）在 **`services/provider_service/cxx/include/htwos/provider/hal/`** 中落地；本目录保留与规范 §17 一致的布局占位，后续可将头文件迁移至 `hal/include/htwos/hal/`。

验收原则：**同一契约下真实/仿真 Provider 可替换**，见 `provider_service` 测试与 Capability 路由。