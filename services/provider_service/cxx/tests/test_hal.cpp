/**
 * @file test_hal.cpp
 * @brief Unified HAL 通道与错误码测试
 * @author wangml
 * @date 2026-12-07
 */
#include <gtest/gtest.h>

#include <nlohmann/json.hpp>

#include "htwos/provider/errors.hpp"
#include "htwos/provider/hal/device_manager.hpp"

using namespace htwos::provider::hal;

TEST(HalDeviceManager, ReadWriteRoundTrip)
{
    DeviceManager device_manager;
    device_manager.loadFromBodyManifest(
        {{"body_id", "b1"},
         {"sensors", nlohmann::json::array({{{"id", "imu"}, {"class", "imu"}}})},
         {"actuators", nlohmann::json::array()}});
    device_manager.writeChannel("imu", "accel", nlohmann::json{{"x", 1.0}});
    const auto value = device_manager.readChannel("imu", "accel");
    EXPECT_EQ(value.value["x"], 1.0);
}

TEST(HalDeviceManager, UnknownDevice3501)
{
    DeviceManager device_manager;
    EXPECT_THROW(device_manager.readChannel("missing", "ch"),
                 htwos::provider::ProviderServiceError);
}

TEST(HalDeviceManager, DriverFault3502)
{
    DeviceManager device_manager;
    device_manager.loadFromBodyManifest(
        {{"body_id", "b1"},
         {"sensors", nlohmann::json::array({{{"id", "cam"}, {"class", "camera"}}})},
         {"actuators", nlohmann::json::array()}});
    device_manager.injectDriverFault("cam", true);
    EXPECT_THROW(device_manager.readChannel("cam", "frame"),
                 htwos::provider::ProviderServiceError);
}