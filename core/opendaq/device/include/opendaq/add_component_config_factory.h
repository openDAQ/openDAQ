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
#include <opendaq/add_device_config_ptr.h>
#include <opendaq/add_device_config_private.h>
#include <opendaq/add_streaming_config_ptr.h>
#include <opendaq/device_info_ptr.h>
#include <opendaq/device_type_ptr.h>
#include <opendaq/server_capability_ptr.h>
#include <opendaq/streaming_type_ptr.h>
#include <coretypes/dict_ptr.h>
#include <coretypes/list_ptr.h>
#include <coretypes/serialized_object_ptr.h>

BEGIN_NAMESPACE_OPENDAQ

/*!
 * @ingroup opendaq_add_device_config
 * @addtogroup opendaq_add_device_config_factories Factories
 * @{
 */

/*!
 * @brief Creates an add device config with the default config of the Device type.
 * @param deviceType The Device type
 * @param streamingTypes The available Streaming types, keyed by Streaming type ID
 * @param scanOnAdd The initial ScanOnAdd value
 * @param deviceInfo The device info
 * @retval OPENDAQ_ERR_INVALIDPARAMETER when the Device type is Mirrored or Unspecified and a listed Streaming type ID is reserved.
 * @retval OPENDAQ_ERR_INVALIDPARAMETER when the device info's connection string can't be parsed.
 * @retval OPENDAQ_ERR_INVALIDPARAMETER when the device info's connection string has another prefix than the Device type and no server
 * capability with the type's prefix has a connection string.
 *
 * When the device info has server capabilities, the Streaming types are filtered by them.
 * The transport options are listed as `IAddTransportConfig` describes.
 * The device info's connection string sets the config's defaults.
 * When its prefix differs from the Device type's, the first one set on a server capability with the type's prefix is used.
 * A `daq://` address is used as it is.
 * An IPv4 or IPv6 address sets `PrimaryAddressType`.
 * Each option sets the type config property of the same name, if there is one.
 * `ConnectionString` is set as `IAddDeviceConfigPrivate::setConnectionString` sets it.
 * The transport option can become explicit, as `IAddTransportConfig` describes.
 * The resolved port is not set.
 * The streaming types are ignored unless the Device type is Mirrored or Unspecified.
 * Such a config has streaming options also when no streaming types are given.
 * Its streaming options select `Inherit` if a given Streaming type is linked to the Device type, else `Auto`.
 * With `legacyForm`, the config holds only the settings the legacy add config carries, as settings version 1 lists them.
 * A credential supplied to its authentication config replaces the type config's `Username` and `Password`.
 */
inline AddDeviceConfigPtr AddDeviceConfig(const DeviceTypePtr& deviceType,
                                          const DictPtr<IString, IStreamingType>& streamingTypes,
                                          Bool scanOnAdd,
                                          const DeviceInfoPtr& deviceInfo = nullptr,
                                          Bool legacyForm = False)
{
    AddDeviceConfigPtr obj(AddDeviceConfig_Create(deviceType, streamingTypes, scanOnAdd, deviceInfo, legacyForm));
    return obj;
}

/*!
 * @brief Creates an add device config from its saved form, bound by type ID to the given types.
 * @param saved The config as written by `serializeForUpdate`
 * @param deviceTypes The available Device types, keyed by ID
 * @param streamingTypes The available Streaming types, keyed by ID
 * @param scanOnAdd The default of `ScanOnAdd`
 *
 * Binds as IAddDeviceConfigPrivate::bind does.
 * A `ScanOnAdd` that was not set when the config was saved takes the given default.
 * Returns null when `saved` is not the save form of an add device config.
 */
inline AddDeviceConfigPtr BoundAddDeviceConfig(const SerializedObjectPtr& saved,
                                               const DictPtr<IString, IDeviceType>& deviceTypes,
                                               const DictPtr<IString, IStreamingType>& streamingTypes,
                                               Bool scanOnAdd)
{
    AddDeviceConfigPtr obj(BoundAddDeviceConfig_Create(saved, deviceTypes, streamingTypes, scanOnAdd));
    return obj;
}

/*!
 * @brief Creates a streaming config with the default config of the Streaming type.
 * @param streamingType The Streaming type
 * @param capabilities The server capabilities of the device
 * @param connectionString The connection string of the streaming
 * @retval OPENDAQ_ERR_INVALIDPARAMETER when the connection string has another prefix than the Streaming type.
 *
 * The capabilities set the listed transport options as the device info's capabilities do for `AddDeviceConfig`.
 * The connection string sets the config's defaults as the device info's connection string does for `AddDeviceConfig`.
 */
inline AddStreamingConfigPtr AddStreamingConfig(const StreamingTypePtr& streamingType,
                                                const ListPtr<IServerCapability>& capabilities = nullptr,
                                                const StringPtr& connectionString = nullptr)
{
    AddStreamingConfigPtr obj(AddStreamingConfig_Create(streamingType, capabilities, connectionString));
    return obj;
}

/*!@}*/

END_NAMESPACE_OPENDAQ
