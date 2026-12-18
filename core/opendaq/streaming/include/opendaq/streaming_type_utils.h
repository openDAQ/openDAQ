/*
 * Copyright 2022-2026 openDAQ d.o.o.
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#pragma once
#include <opendaq/streaming_type_ptr.h>
#include <opendaq/add_device_config_ptr.h>
#include <opendaq/server_capability_ptr.h>
#include <opendaq/logger_component_ptr.h>
#include <opendaq/custom_log.h>
#include <coretypes/dictobject_factory.h>
#include <coretypes/json_serializer_factory.h>
#include <coretypes/json_deserializer_factory.h>
#include <algorithm>
#include <string>
#include <vector>

BEGIN_NAMESPACE_OPENDAQ

/*!
 * @brief The values of the `StreamingType` selection that are not Streaming type IDs.
 */
namespace streaming_selection
{
/*!
 * @brief Selects no streaming.
 */
inline constexpr const char* None = "None";

/*!
 * @brief Selects the Streaming type automatically.
 */
inline constexpr const char* Auto = "Auto";

/*!
 * @brief Connects the linked Streaming type with the settings and credentials of the device.
 */
inline constexpr const char* Inherit = "Inherit";

/*!
 * @brief Checks whether an ID is one of the selection values that are not Streaming type IDs.
 * @param id The ID
 */
inline bool isPseudoTypeId(const StringPtr& id)
{
    return id == None || id == Auto || id == Inherit;
}
}

/*!
 * @brief Checks whether a Streaming type ID is reserved.
 * @param id The Streaming type ID
 *
 * Add streaming options can't list a Streaming type with a reserved ID.
 * An empty ID is reserved.
 * An ID that contains `.` or `'` is reserved.
 * `StreamingType`, `StreamingTopology`, `NestedStreamingReuse`, `NestedStreamingFallback`, `None`, `Auto` and `Inherit` are reserved.
 */
inline bool isStreamingTypeIdReserved(const StringPtr& id)
{
    const std::string value = id;
    return value.empty() || value == "StreamingType" || value == "StreamingTopology" || value == "NestedStreamingReuse" ||
           value == "NestedStreamingFallback" || streaming_selection::isPseudoTypeId(id) ||
           value.find_first_of(".'") != std::string::npos;
}

/*!
 * @brief Gets the streaming types whose IDs are not reserved.
 * @param streamingTypes The streaming types, keyed by ID
 * @param loggerComponent The logger component that warnings are written to
 *
 * A warning is logged for each reserved ID.
 */
inline DictPtr<IString, IStreamingType> getListableStreamingTypes(const DictPtr<IString, IStreamingType>& streamingTypes,
                                                                  const LoggerComponentPtr& loggerComponent)
{
    auto listableTypes = Dict<IString, IStreamingType>();
    for (const auto& [id, streamingType] : streamingTypes)
        if (isStreamingTypeIdReserved(id))
        {
            LOG_W(R"(Streaming type ID "{}" is reserved)", id);
        }
        else
            listableTypes.set(id, streamingType);

    return listableTypes;
}

/*!
 * @brief Gets the connection string prefix a server capability is matched to types by.
 * @param capability The server capability
 *
 * The prefix is the capability's prefix when it is set.
 * Otherwise, it is the prefix of the capability's connection string.
 * The result is empty when neither gives a prefix.
 */
inline StringPtr getServerCapabilityPrefix(const ServerCapabilityPtr& capability)
{
    const StringPtr prefix = capability.getPrefix();
    if (prefix.getLength() > 0)
        return prefix;

    const std::string connectionString = capability.getConnectionString();
    const auto end = connectionString.find("://");
    return (end == std::string::npos) ? "" : connectionString.substr(0, end);
}

/*!
 * @brief Whether a server capability is of protocol type Streaming or ConfigurationAndStreaming.
 * @param capability The server capability
 */
inline bool isStreamingCapability(const ServerCapabilityPtr& capability)
{
    const auto protocolType = capability.getProtocolType();
    return protocolType == ProtocolType::Streaming || protocolType == ProtocolType::ConfigurationAndStreaming;
}

/*!
 * @brief Finds the server capability with a type's connection string prefix.
 * @param capabilities The server capabilities of a device, or null
 * @param typePrefix The connection string prefix of the type
 *
 * The capability's prefix is given by `getServerCapabilityPrefix`.
 * The result is null when no capability has the prefix.
 */
inline ServerCapabilityPtr findCapabilityWithPrefix(const ListPtr<IServerCapability>& capabilities, const StringPtr& typePrefix)
{
    if (capabilities.assigned())
        for (const auto& capability : capabilities)
            if (getServerCapabilityPrefix(capability) == typePrefix)
                return capability;

    return nullptr;
}

/*!
 * @brief Gets the streaming types advertised by streaming capabilities.
 * @param capabilities The server capabilities of a device
 * @param streamingTypes The available streaming types, keyed by ID
 *
 * A streaming type is advertised by a capability of protocol type Streaming or ConfigurationAndStreaming with the same prefix.
 * The capability's prefix is given by `getServerCapabilityPrefix`.
 * The types are in capability order, each listed once.
 */
inline DictPtr<IString, IStreamingType> getAdvertisedStreamingTypes(const ListPtr<IServerCapability>& capabilities,
                                                                    const DictPtr<IString, IStreamingType>& streamingTypes)
{
    auto advertisedTypes = Dict<IString, IStreamingType>();
    for (const auto& capability : capabilities)
    {
        if (!isStreamingCapability(capability))
            continue;

        for (const auto& [id, streamingType] : streamingTypes)
            if (streamingType.getConnectionStringPrefix() == getServerCapabilityPrefix(capability) && !advertisedTypes.hasKey(id))
                advertisedTypes.set(id, streamingType);
    }

    return advertisedTypes;
}

/*!
 * @brief Finds the streaming type linked to a device type.
 * @param streamingTypes The streaming types to search, keyed by ID
 * @param deviceType The device type
 *
 * Returns null when no type is linked to the device type.
 */
inline StreamingTypePtr findLinkedStreamingType(const DictPtr<IString, IStreamingType>& streamingTypes, const DeviceTypePtr& deviceType)
{
    if (!deviceType.assigned())
        return nullptr;

    const auto isLinked = [&deviceType](const auto& entry)
    {
        const DeviceTypePtr linkedDeviceType = entry.second.getLinkedDeviceType();
        return linkedDeviceType.assigned() && linkedDeviceType.getId() == deviceType.getId();
    };
    const auto it = std::find_if(streamingTypes.begin(), streamingTypes.end(), isLinked);
    return (it != streamingTypes.end()) ? (*it).second : nullptr;
}

/*!
 * @brief Checks whether `Inherit` is selected in an add device config.
 * @param config The add device config
 */
inline bool isInheritSelected(const AddDeviceConfigPtr& config)
{
    const AddStreamingOptionsPtr options = config.getStreamingOptions();
    const StringPtr selected = options.assigned() ? options.getStreamingType() : nullptr;
    return selected.assigned() && selected == streaming_selection::Inherit;
}

/*!
 * @brief Gets the streaming config that the added device connects its streaming with.
 * @param config The add device config
 * @returns The selected config. With `Inherit`, the config of the linked Streaming type. Null with `None` or `Auto`.
 */
inline AddStreamingConfigPtr getSelectedStreamingConfig(const AddDeviceConfigPtr& config)
{
    const AddStreamingOptionsPtr options = config.getStreamingOptions();
    if (!options.assigned())
        return nullptr;
    if (!isInheritSelected(config))
        return options.getStreamingConfig();

    const DictPtr<IString, IAddStreamingConfig> configs = options.getAvailableStreamingConfigs();
    auto listedTypes = Dict<IString, IStreamingType>();
    for (const auto& [typeId, streamingConfig] : configs)
        if (streamingConfig.assigned())
            listedTypes.set(typeId, streamingConfig.getStreamingType());

    const auto linkedType = findLinkedStreamingType(listedTypes, config.getDeviceType());
    return linkedType.assigned() ? configs.get(linkedType.getId()) : nullptr;
}

/*!
 * @brief Copies connection settings into an add streaming config.
 * @param config The config to copy into
 * @param typeConfig The type config to copy the values from
 * @param transportOption The transport option to select, or null
 * @param authenticationConfig The authentication config to copy the method from, or null
 */
inline void applyStreamingSettings(const AddStreamingConfigPtr& config,
                                   const PropertyObjectPtr& typeConfig,
                                   const TransportOptionPtr& transportOption,
                                   const AuthenticationConfigPtr& authenticationConfig = nullptr)
{
    // Copied through JSON, as the bind of an add config does
    const auto serializer = JsonSerializer();
    checkErrorInfo(typeConfig.asPtr<IUpdatable>()->serializeForUpdate(serializer));
    JsonDeserializer().update(config.getTypeConfig(), serializer.getOutput());

    if (const auto transportConfig = config.getTransportConfig(); transportConfig.assigned() && transportOption.assigned())
        transportConfig.setTransportOption(transportOption.getId());

    if (const auto target = config.getAuthenticationConfig(); target.assigned() && authenticationConfig.assigned())
        target.setAuthenticationMethod(authenticationConfig.getAuthenticationMethod().getId());
}

/*!
 * @brief Orders the streaming types by priority for a device type.
 * @param streamingTypes The streaming types to order, keyed by ID
 * @param deviceType The device type
 *
 * The types linked to the device type come first.
 * `OpenDAQNativeStreaming` comes next.
 * The other types follow in the order of the dictionary.
 */
inline std::vector<StreamingTypePtr> orderStreamingTypes(const DictPtr<IString, IStreamingType>& streamingTypes,
                                                         const DeviceTypePtr& deviceType)
{
    const auto deviceTypeId = deviceType.assigned() ? deviceType.getId() : nullptr;
    const auto rank = [deviceTypeId](const StreamingTypePtr& streamingType)
    {
        const DeviceTypePtr linkedDeviceType = streamingType.getLinkedDeviceType();
        return (linkedDeviceType.assigned() && linkedDeviceType.getId() == deviceTypeId) ? 0
               : (streamingType.getId() == "OpenDAQNativeStreaming")                     ? 1
                                                                                         : 2;
    };
    auto orderedTypes = streamingTypes.getValueList().toVector();
    std::stable_sort(orderedTypes.begin(),
                     orderedTypes.end(),
                     [&](const StreamingTypePtr& lhs, const StreamingTypePtr& rhs) { return rank(lhs) < rank(rhs); });
    return orderedTypes;
}

/*!
 * @brief Selects the default streaming type for a device type.
 * @param streamingTypes The streaming types to select from, keyed by ID
 * @param deviceType The device type
 *
 * Returns the first type in the order of `orderStreamingTypes`, or null when there are none.
 */
inline StreamingTypePtr selectStreamingType(const DictPtr<IString, IStreamingType>& streamingTypes, const DeviceTypePtr& deviceType)
{
    const auto orderedTypes = orderStreamingTypes(streamingTypes, deviceType);
    return !orderedTypes.empty() ? orderedTypes.front() : nullptr;
}

END_NAMESPACE_OPENDAQ
