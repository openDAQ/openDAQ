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
 * The legacy config has `Device`, `Streaming` and `General` sections, holds the type config and `General` keys itself, or is null.
 * A null legacy config is read as an empty one.
 * Values are copied only for properties that both the legacy section and the type config have.
 * The options of the device info's connection string override the copied values.
 * A missing `General` or `Device.<id>` section is read from the legacy config itself.
 * A missing `Streaming` section lists every loaded Streaming type the Device type can take.
 * A present `Streaming` section lists only those that have an entry in it.
 * With server capabilities in the device info, only the Streaming types they advertise are listed.
 * A Streaming type with a reserved ID is not listed, and a warning is logged.
 * A missing `General` key takes the default of the legacy `General` section.
 * The `General` keys `Username`, `Password`, `ClientType` and `ExclusiveControlDropOthers` go into the type configs.
 * They replace only values that equal the `General` default.
 * A non-empty `Username` of a type config selects the `UserNamePassword` method of its authentication config, if it has one.
 * The `Username` and `Password` are then supplied as the credential of that method.
 * `PrimaryAddressType` `IPv4` or `IPv6` selects that type, and any other value keeps the Add device config's default.
 * A `PrimaryAddressType` other than `IPv4`, `IPv6` or blank logs a warning.
 *
 * Adapter and Root Device types get no streaming options, and the streaming keys of `General` are ignored.
 * The streaming topology is MinHops for the `MinHops` heuristic, and MinConnections otherwise.
 * `NestedStreamingReuse` is SettingsAndAuthentication: nested devices use the legacy config with its credentials.
 * `NestedStreamingFallback` is true if more than one prioritized protocol is listed and allowed.
 * The selected Streaming type is the first prioritized protocol among the listed types that `AllowedStreamingProtocols` allows.
 * Without one, it is chosen from those types by `selectStreamingType`.
 * An empty allowed list allows every type.
 * `NotConnected` and `AutomaticallyConnectStreaming` false give no selection.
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
 * @throws InvalidValueException when the type config rejects a value of the `Streaming` entry.
 * @throws NotFoundException when a `General` selection value is not in its selection.
 * @throws ConversionFailedException when a `General` value can't be converted to its property's type.
 *
 * A legacy config has `Device`, `Streaming` and `General` sections.
 * The type config of a legacy config is the default config of the Streaming type.
 * It takes the values of the type's entry in the `Streaming` section, copied as `fromLegacyAddDeviceConfig` copies them.
 * The `General` keys `Username`, `Password`, `ClientType` and `ExclusiveControlDropOthers` go into it as in `fromLegacyAddDeviceConfig`.
 * Without an entry for the type, the type config takes only the `General` keys.
 * Any other config is taken as the type config, copied, and null gives the default config of the Streaming type.
 * The `Username` and `Password` of the type config go into the authentication config as in `fromLegacyAddDeviceConfig`.
 */
PUBLIC_EXPORT AddStreamingConfigPtr fromLegacyAddStreamingConfig(const PropertyObjectPtr& config, const StreamingTypePtr& streamingType);

/*!
 * @brief Translates an Add device config into a legacy config with `Device`, `Streaming` and `General` sections.
 * @param config The Add device config
 * @returns The legacy config
 * @throws NotSupportedException when a credential is supplied for another method, or the type config lacks `Username`
 * or `Password` - the legacy config has no other place for it.
 *
 * The `Device` section holds a copy of the type config, keyed by the Device type ID.
 * The `Streaming` section holds a copy of each listed streaming config.
 * The copies hold the values of their type configs.
 * The transport options are left out, as the legacy config has no place for them.
 * The deprecated `Username` and `Password` of a copy instead hold the credential supplied for the selected `UserNamePassword`
 * method of its authentication config, when there is one.
 * The `General` section holds every legacy key.
 * Its `Username`, `Password`, `ClientType` and `ExclusiveControlDropOthers` hold their defaults.
 * `PrimaryAddressType` is `IPv4` or `IPv6`, never blank.
 * `AllowedStreamingProtocols` is empty.
 * A selected Streaming type gives a `PrioritizedStreamingProtocols` list with only its ID.
 * No selection turns `AutomaticallyConnectStreaming` off.
 * `Auto` gives a `PrioritizedStreamingProtocols` list of the listed types in the order of `orderStreamingTypes`,
 * followed by `OpenDAQNativeStreaming` and `OpenDAQLTStreaming` when they are not listed.
 * `AutomaticallyConnectStreaming` stays on for `Auto`.
 * `Inherit` gives the same list as `Auto`.
 * The copy of the linked Streaming type then holds the type config values and the credential of the device.
 * The streaming topology gives the `StreamingConnectionHeuristic` of the same name.
 * `NestedStreamingReuse` and `NestedStreamingFallback` have no legacy form. A legacy config applies to nested devices in full.
 * A Mirrored or Unspecified Device type without streaming options turns `AutomaticallyConnectStreaming` off.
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
 * The `UserNamePassword` method is then selected.
 * Nothing changes when the `Username` is empty or the authentication config has no `UserNamePassword` method.
 */
PUBLIC_EXPORT void applyLegacyCredentials(const AuthenticationConfigPtr& authenticationConfig, const PropertyObjectPtr& typeConfig);

END_NAMESPACE_OPENDAQ
