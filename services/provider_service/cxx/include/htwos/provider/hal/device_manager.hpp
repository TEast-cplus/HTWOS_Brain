/**
 * @file device_manager.hpp
 * @brief Unified HAL 设备与通道 MVP（§4.8，不含真实驱动）
 * @author wangml
 * @date 2026-12-07
 * @version 2026-12-07_v0.1
 */
#ifndef HTWOS_PROVIDER_HAL_DEVICE_MANAGER_HPP_H
#define HTWOS_PROVIDER_HAL_DEVICE_MANAGER_HPP_H

#include <mutex>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

#include <nlohmann/json.hpp>

namespace htwos::provider::hal {

struct HalDevice {
    std::string device_id;
    std::string device_class;
    std::string body_id;
    bool safety = false;
};

struct ChannelValue {
    nlohmann::json value;
    std::int64_t monotonic_ns = 0;
};

/**
 * @class DeviceManager
 * @brief 从 Body Manifest 注册设备，内存模拟通道读写
 */
class DeviceManager {
 public:
    void loadFromBodyManifest(const nlohmann::json& manifest);
    void resetForTests();

    std::vector<HalDevice> listDevices(const std::optional<std::string>& body_id) const;
    std::optional<HalDevice> getDevice(const std::string& device_id) const;

    ChannelValue readChannel(const std::string& device_id, const std::string& channel_id);
    void writeChannel(const std::string& device_id, const std::string& channel_id,
                      const nlohmann::json& value);

    /** 测试用：注入驱动故障以验证 E-HAL-3502 */
    void injectDriverFault(const std::string& device_id, bool fault);

 private:
    std::string channelKey(const std::string& device_id, const std::string& channel_id) const;

    mutable std::mutex m_mutex;
    std::unordered_map<std::string, HalDevice> m_devices;
    std::unordered_map<std::string, ChannelValue> m_channels;
    std::unordered_map<std::string, bool> m_driver_fault;
};

}  // namespace htwos::provider::hal

#endif  // HTWOS_PROVIDER_HAL_DEVICE_MANAGER_HPP_H