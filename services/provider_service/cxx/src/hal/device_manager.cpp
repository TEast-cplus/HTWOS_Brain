/**
 * @file device_manager.cpp
 * @brief HAL 设备注册与通道内存模型
 * @author wangml
 * @date 2026-12-07
 * @version 2026-12-07_v0.1
 */
#include "htwos/provider/hal/device_manager.hpp"

#include "htwos/provider/errors.hpp"
#include "htwos/provider/types.hpp"

namespace htwos::provider::hal {

void DeviceManager::loadFromBodyManifest(const nlohmann::json& manifest)
{
    std::lock_guard<std::mutex> guard(m_mutex);
    if (!manifest.contains("body_id")) {
        return;
    }
    const auto body_id = manifest["body_id"].get<std::string>();

    auto ingest = [&](const char* array_key, const char* device_class) {
        if (!manifest.contains(array_key)) {
            return;
        }
        for (const auto& item : manifest.at(array_key)) {
            HalDevice device;
            device.device_id = item.at("id").get<std::string>();
            device.device_class = device_class;
            device.body_id = body_id;
            if (item.contains("safety") && item["safety"].is_boolean()) {
                device.safety = item["safety"].get<bool>();
            }
            m_devices[device.device_id] = device;
        }
    };
    ingest("actuators", "actuator");
    ingest("sensors", "sensor");
}

void DeviceManager::resetForTests()
{
    std::lock_guard<std::mutex> guard(m_mutex);
    m_devices.clear();
    m_channels.clear();
    m_driver_fault.clear();
}

std::vector<HalDevice> DeviceManager::listDevices(
    const std::optional<std::string>& body_id) const
{
    std::lock_guard<std::mutex> guard(m_mutex);
    std::vector<HalDevice> result;
    for (const auto& entry : m_devices) {
        if (body_id && entry.second.body_id != *body_id) {
            continue;
        }
        result.push_back(entry.second);
    }
    return result;
}

std::optional<HalDevice> DeviceManager::getDevice(const std::string& device_id) const
{
    std::lock_guard<std::mutex> guard(m_mutex);
    const auto iter = m_devices.find(device_id);
    if (iter == m_devices.end()) {
        return std::nullopt;
    }
    return iter->second;
}

std::string DeviceManager::channelKey(const std::string& device_id,
                                      const std::string& channel_id) const
{
    return device_id + ":" + channel_id;
}

ChannelValue DeviceManager::readChannel(const std::string& device_id,
                                        const std::string& channel_id)
{
    std::lock_guard<std::mutex> guard(m_mutex);
    if (m_devices.find(device_id) == m_devices.end()) {
        throw ProviderServiceError("E-HAL-3501");
    }
    if (m_driver_fault.count(device_id) && m_driver_fault[device_id]) {
        throw ProviderServiceError("E-HAL-3502");
    }
    const auto key = channelKey(device_id, channel_id);
    if (m_channels.count(key)) {
        return m_channels.at(key);
    }
    return ChannelValue{nlohmann::json{{"value", 0}}, monotonicNowNs()};
}

void DeviceManager::writeChannel(const std::string& device_id, const std::string& channel_id,
                                 const nlohmann::json& value)
{
    std::lock_guard<std::mutex> guard(m_mutex);
    if (m_devices.find(device_id) == m_devices.end()) {
        throw ProviderServiceError("E-HAL-3501");
    }
    if (channel_id.empty()) {
        throw ProviderServiceError("E-HAL-3503");
    }
    if (m_driver_fault.count(device_id) && m_driver_fault[device_id]) {
        throw ProviderServiceError("E-HAL-3502");
    }
    m_channels[channelKey(device_id, channel_id)] = ChannelValue{value, monotonicNowNs()};
}

void DeviceManager::injectDriverFault(const std::string& device_id, bool fault)
{
    std::lock_guard<std::mutex> guard(m_mutex);
    m_driver_fault[device_id] = fault;
}

}  // namespace htwos::provider::hal