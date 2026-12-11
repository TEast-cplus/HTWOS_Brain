# Provider 实现（§6）

运行时 Provider 由 **`services/provider_service/cxx`** 管理（注册、健康、状态机、HAL DeviceManager）。

Capability 侧路由见 **`services/capability_service_cpp`** 的 `POST /v1/capabilities/{id}/route`。