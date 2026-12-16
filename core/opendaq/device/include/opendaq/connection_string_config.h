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
#include <opendaq/utils/connection_string_fields.h>
#include <opendaq/component_type_ptr.h>
#include <opendaq/server_capability_ptr.h>
#include <coreobjects/property_object_ptr.h>
#include <coretypes/list_ptr.h>
#include <coretypes/stringobject.h>

BEGIN_NAMESPACE_OPENDAQ

/*!
 * @brief Sets the `ConnectionString` and the values of a new add device or add streaming config from a connection string.
 * @param config The add config
 * @param type The config's type
 * @param prefix The connection string prefix of the config's type
 * @param connectionString The connection string
 * @param capabilities The server capabilities of the device
 * @returns The fields of the normalised connection string
 * @throws InvalidParameterException when the connection string can't be parsed.
 *
 * An unassigned, empty or prefix-only connection string leaves the config unchanged.
 * The transport option is resolved against the capability and the connection string's port, as `IAddTransportConfigPrivate::resolve` does.
 * The resolved option is selected unless it is the type's first one.
 * The resolved port is not set.
 * `PrimaryAddressType` is left to the caller.
 */
utils::ConnectionStringFields initConnectionString(const PropertyObjectPtr& config,
                                                   const ComponentTypePtr& type,
                                                   const StringPtr& prefix,
                                                   const StringPtr& connectionString,
                                                   const ListPtr<IServerCapability>& capabilities);

/*!
 * @brief Sets the `ConnectionString` and the values of an add device or add streaming config from a connection string.
 * @param config The add config
 * @param prefix The connection string prefix of the config's type
 * @param connectionString The connection string
 * @returns The fields of the normalised connection string
 * @throws InvalidParameterException when the connection string can't be parsed.
 *
 * The rules are those of `IAddDeviceConfigPrivate::setConnectionString`.
 */
utils::ConnectionStringFields applyConnectionString(const PropertyObjectPtr& config,
                                                    const StringPtr& prefix,
                                                    const StringPtr& connectionString);

/*!
 * @brief Gets the port of a connection string that addresses a device or a streaming.
 * @param connectionString The connection string
 * @returns The port, or -1 when the connection string has none, is a `daq://` address or can't be parsed
 */
PUBLIC_EXPORT Int getAddressPort(const StringPtr& connectionString);

/*!
 * @brief Selects the connection string of an add from the one given and the one of its add config.
 * @param connectionString The connection string given with the add config
 * @param configConnectionString The connection string of the add config, or an empty string when there is none
 * @returns The add config's connection string when it has one, else the given one.
 * @throws InvalidParameterException when both are given and they differ.
 */
PUBLIC_EXPORT StringPtr selectAddConnectionString(const StringPtr& connectionString, const StringPtr& configConnectionString);

END_NAMESPACE_OPENDAQ
