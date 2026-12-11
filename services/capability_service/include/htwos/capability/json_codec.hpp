/**
 * @file json_codec.hpp
 * @brief Capability API JSON 编解码
 * @author wangml
 * @date 2026-12-07
 * @version 2026-12-07_v0.2
 */
#ifndef HTWOS_CAPABILITY_JSON_CODEC_HPP_H
#define HTWOS_CAPABILITY_JSON_CODEC_HPP_H

#include <nlohmann/json.hpp>
#include <optional>
#include <string>

#include "htwos/capability/router.hpp"
#include "htwos/capability/types.hpp"

namespace htwos::capability::json_codec {

nlohmann::json toJson(const CapabilityManifest& manifest);
nlohmann::json toJson(const CapabilitySummary& summary);
nlohmann::json toJson(const InvocationRecord& record,
                      bool include_caller_fields);
nlohmann::json toJson(const RouteResult& route);

nlohmann::json serviceHealth(int capability_count, int active_invocations);

std::optional<CapabilityManifest>
manifestFromRegisterBody(const nlohmann::json& body);
UpdateHealthRequest updateHealthFromJson(const nlohmann::json& body);
InvokeRequest invokeRequestFromJson(const nlohmann::json& body);
RouteRequest routeRequestFromJson(const nlohmann::json& body);

} // namespace htwos::capability::json_codec

#endif // HTWOS_CAPABILITY_JSON_CODEC_HPP_H