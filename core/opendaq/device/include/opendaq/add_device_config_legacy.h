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
#include <opendaq/device_info_ptr.h>
#include <opendaq/device_type_ptr.h>
#include <opendaq/streaming_type_ptr.h>
#include <opendaq/server_capability_ptr.h>
#include <opendaq/logger_component_ptr.h>
#include <opendaq/add_streaming_config_ptr.h>
#include <opendaq/authentication_config_ptr.h>
#include <opendaq/authentication_method_ptr.h>
#include <coreobjects/property_object_ptr.h>
#include <coretypes/dict_ptr.h>

BEGIN_NAMESPACE_OPENDAQ

/*!
 * @brief Creates the legacy `General` section with its default values.
 * @param scanOnAdd The default of `ScanOnAdd`
 * @returns The `General` section
 */
PUBLIC_EXPORT PropertyObjectPtr createLegacyGeneralConfig(Bool scanOnAdd);

/*!
 * @brief Creates a legacy config with `Device`, `Streaming` and `General` sections and their default values.
 * @param deviceTypes The Device types that get a `Device` entry
 * @param streamingTypes The Streaming types that get a `Streaming` entry
 * @param scanOnAdd The default of `ScanOnAdd`
 * @returns The legacy config
 */
PUBLIC_EXPORT PropertyObjectPtr createLegacyAddDeviceConfig(const DictPtr<IString, IDeviceType>& deviceTypes,
                                                            const DictPtr<IString, IStreamingType>& streamingTypes,
                                                            Bool scanOnAdd);

/*!
 * @brief Translates a legacy config into an Add device config.
 * @param legacyConfig The legacy config
 * @param deviceType The Device type the config is created for
 * @param streamingTypes The loaded Streaming types
 * @param scanOnAdd The scan on add setting used when `General` has none
 * @param loggerComponent The logger component that warnings are written to
 * @param deviceInfo The device info
 * @returns The Add device config
 * @throws InvalidValueException when the Add device config rejects a value of the `Device` or `Streaming` section.
 * @throws NoInterfaceException when a section is not a property object.
 * @throws NotFoundException when a `General` selection value is not in its selection.
 * @throws ConversionFailedException when a `General` value can't be converted to its property's type.
 *
 * A legacy config has `Device`, `Streaming` and `General` sections, or holds the type config and `General` keys directly.
 * Null is read as an empty config.
 *
 * Type configs:
 * - Only properties that the type config has are copied.
 * - A missing `General` or `Device.<id>` section is read from the legacy config itself.
 * - A missing `General` key takes its legacy default.
 * - `Username`, `Password`, `ClientType` and `ExclusiveControlDropOthers` of `General` replace only values that equal
 *   the `General` default.
 * - The options of the device info's connection string override the copied values.
 *
 * Credentials and address type:
 * - A non-empty `Username` selects the `UserNamePassword` method, if available, and supplies the `Username` and `Password` to it.
 * - A `PrimaryAddressType` other than `IPv4` and `IPv6` keeps the default, and logs a warning unless it is blank.
 *
 * Streaming options, only for Mirrored and Unspecified Device types:
 * - Lists the loaded Streaming types with an entry in the `Streaming` section, or all of them without the section.
 * - Lists only the types that the device info's server capabilities advertise, if it has any.
 * - Leaves out a type with a reserved ID, and logs a warning.
 * - The topology is MinHops for the `MinHops` heuristic, and MinConnections otherwise.
 * - `NotConnected` or a false `AutomaticallyConnectStreaming` selects no type.
 * - Otherwise the first listed type in `PrioritizedStreamingProtocols` is selected, or the one `selectStreamingType` gives.
 * - Only types in `AllowedStreamingProtocols` are selected. An empty list allows all.
 * - `NestedStreamingReuse` is SettingsAndAuthentication, so nested devices use the legacy config with its credentials.
 * - `NestedStreamingFallback` is true if more than one prioritized protocol is listed and allowed.
 */
PUBLIC_EXPORT AddDeviceConfigPtr fromLegacyAddDeviceConfig(const PropertyObjectPtr& legacyConfig,
                                                           const DeviceTypePtr& deviceType,
                                                           const DictPtr<IString, IStreamingType>& streamingTypes,
                                                           Bool scanOnAdd,
                                                           const LoggerComponentPtr& loggerComponent,
                                                           const DeviceInfoPtr& deviceInfo = nullptr);

/*!
 * @brief Gets the `ScanOnAdd` value of a legacy config.
 * @param legacyConfig The legacy config
 * @param scanOnAdd The scan on add setting used when `General` has none
 * @returns The `ScanOnAdd` value
 * @throws ConversionFailedException when `ScanOnAdd` can't be converted to a Bool.
 *
 * The value is read as `fromLegacyAddDeviceConfig` reads it, without a Device type.
 */
PUBLIC_EXPORT Bool getLegacyScanOnAdd(const PropertyObjectPtr& legacyConfig, Bool scanOnAdd);

/*!
 * @brief Gets the Streaming types of a legacy config's `Streaming` section.
 * @param legacyConfig The legacy config
 * @param capabilities The server capabilities of the device the config adds
 * @returns The Streaming types, keyed by ID
 *
 * Each entry of the `Streaming` section gives a type with the entry's key as ID and name, and the entry as its default config.
 * A type takes the prefix of the capability whose protocol ID is its ID, and an empty prefix without one.
 * A type whose entry has `Username` and `Password` supports the `UserNamePassword` method, and others support none.
 * A null legacy config, or one without a `Streaming` section, gives no types.
 */
PUBLIC_EXPORT DictPtr<IString, IStreamingType> getLegacyStreamingTypes(const PropertyObjectPtr& legacyConfig,
                                                                       const ListPtr<IServerCapability>& capabilities);

/*!
 * @brief Gets the authentication methods the legacy add config carries for a type config.
 * @param typeConfig The type config
 * @returns `UserNamePassword` when the type config has `Username` and `Password`, else no methods
 */
PUBLIC_EXPORT DictPtr<IString, IAuthenticationMethod> getLegacyAuthenticationMethods(const PropertyObjectPtr& typeConfig);

/*!
 * @brief Translates a legacy config into an Add streaming config.
 * @param config The config
 * @param streamingType The Streaming type the config is created for
 * @returns The Add streaming config
 * @throws InvalidValueException when the type config rejects a value of the `Streaming` entry or of another config.
 * @throws NotFoundException when a `General` selection value is not in its selection.
 * @throws ConversionFailedException when a `General` value can't be converted to its property's type.
 *
 * The type config depends on the given config:
 * - For a legacy config with `Device`, `Streaming` and `General` sections, it is the default config of the Streaming type. The
 *   values of the type's `Streaming` entry and the `General` keys are copied into it as `fromLegacyAddDeviceConfig` does.
 * - For any other config, it is the default config of the Streaming type, with the config's values copied into it.
 * - For null, it is the default config of the Streaming type.
 *
 * The `Username` and `Password` of the type config are supplied as a credential as in `fromLegacyAddDeviceConfig`.
 */
PUBLIC_EXPORT AddStreamingConfigPtr fromLegacyAddStreamingConfig(const PropertyObjectPtr& config, const StreamingTypePtr& streamingType);

/*!
 * @brief Translates an Add device config into a legacy config with `Device`, `Streaming` and `General` sections.
 * @param config The Add device config
 * @returns The legacy config
 * @throws NotSupportedException when a credential is supplied that the legacy config can't hold: one for a method other than
 * `UserNamePassword`, or for a type config that lacks `Username` or `Password`.
 *
 * - `Device` holds a copy of the type config, keyed by the Device type ID.
 * - `Streaming` holds a copy of the type config of each listed streaming config.
 * - Supplied user names and passwords are written into the `Username` and `Password` of these copies.
 * - `General` holds every legacy key. `ScanOnAdd` and `PrimaryAddressType` are those of the config. Keys not mentioned here have
 *   their default values.
 * - The transport options are left out.
 *
 * The streaming options set the `General` keys:
 * - `StreamingConnectionHeuristic` is the topology of the same name.
 * - `PrioritizedStreamingProtocols` holds the selected Streaming type. For `Auto` and `Inherit`, it holds the listed types in the
 *   order of `orderStreamingTypes`, followed by `OpenDAQNativeStreaming` and `OpenDAQLTStreaming` when they are not listed.
 * - For `Inherit`, the copy of the linked Streaming type holds the type config values and the credential of the device.
 * - `AllowedStreamingProtocols` is empty.
 * - `AutomaticallyConnectStreaming` is off when `None` is selected, or when a Mirrored or Unspecified Device type has
 *   no streaming options.
 * - `NestedStreamingReuse` and `NestedStreamingFallback` have no legacy form. A legacy config applies to nested devices in full.
 */
PUBLIC_EXPORT PropertyObjectPtr toLegacyAddDeviceConfig(const AddDeviceConfigPtr& config);

/*!
 * @brief Checks that an Add device config loses no transport option or streaming port when it is translated into a legacy config.
 * @param config The Add device config
 * @throws NotSupportedException when the transport option of the device or of the selected Streaming type isn't the first one of its type.
 * @throws NotSupportedException when the transport config of the selected Streaming type has another port than its transport option.
 *
 * The port of the device isn't checked, as `toLegacyConnectionString` sets it.
 */
PUBLIC_EXPORT void checkLegacyTransportOptions(const AddDeviceConfigPtr& config);

/*!
 * @brief Sets the port of a connection string that is used with a legacy config, as the legacy config has no place for it.
 * @param config The Add device config that is translated into the legacy config
 * @param connectionString The connection string
 * @returns The connection string with the port that the transport config of the device connects at
 *
 * A connection string without a port gets none when the port is the one of the type's first transport option.
 * The options are kept as written.
 * A connection string is returned unchanged when the device has no transport config, it has a `daq://` address, or it can't be parsed.
 */
PUBLIC_EXPORT StringPtr toLegacyConnectionString(const AddDeviceConfigPtr& config, const StringPtr& connectionString);

/*!
 * @brief Supplies the `Username` and `Password` of a type config as the credential of the `UserNamePassword` method.
 * @param authenticationConfig The authentication config
 * @param typeConfig The type config
 *
 * Also selects the `UserNamePassword` method.
 * Nothing changes when the `Username` is empty or the authentication config has no `UserNamePassword` method.
 */
PUBLIC_EXPORT void applyLegacyCredentials(const AuthenticationConfigPtr& authenticationConfig, const PropertyObjectPtr& typeConfig);

END_NAMESPACE_OPENDAQ
