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
#include <coreobjects/property_object.h>
#include <opendaq/streaming_type.h>
#include <opendaq/add_transport_config.h>

BEGIN_NAMESPACE_OPENDAQ

/*#
 * [templated(defaultAliasName: AddStreamingConfigPtr)]
 * [interfaceSmartPtr(IAddStreamingConfig, GenericAddStreamingConfigPtr)]
 * [interfaceLibrary(IPropertyObject, "coreobjects")]
 * [interfaceSmartPtr(IStreamingType, StreamingTypePtr, "<opendaq/streaming_type_ptr.h>")]
 * [interfaceSmartPtr(IAddTransportConfig, AddTransportConfigPtr, "<opendaq/add_transport_config_ptr.h>")]
 */

/*!
 * @ingroup opendaq_devices
 * @addtogroup opendaq_add_device_config Add device config
 * @{
 */

/*!
 * @brief The configuration of a streaming connection of a Streaming type.
 *
 * The Streaming type is fixed when the config is created.
 * The read-only `ConnectionString` property holds the streaming's address.
 * It is left out when the config is serialized for an update.
 * The type's settings are the `TypeConfig` child object, created from the type's default config.
 * The `TransportConfig` child object lists the type's transport options that its server capability also lists, in the type's order.
 * The listed options have the capability's ports.
 * Without a capability, or when it lists none of them, it lists all of the type's options.
 * The first of them is then at the capability's port, or else at the port of `ConnectionString`, when there is one.
 * It exists only when the type has transport options.
 */
DECLARE_OPENDAQ_INTERFACE(IAddStreamingConfig, IBaseObject)
{
    /*!
     * @brief Gets the Streaming type the config is created for.
     * @param[out] type The Streaming type
     */
    virtual ErrCode INTERFACE_FUNC getStreamingType(IStreamingType** type) = 0;

    /*!
     * @brief Gets the connection string of the streaming the config is created for.
     * @param[out] connectionString The connection string, or nullptr when the config has none
     */
    virtual ErrCode INTERFACE_FUNC getConnectionString(IString** connectionString) = 0;

    /*!
     * @brief Gets the configuration of the Streaming type.
     * @param[out] config The Streaming type configuration
     */
    virtual ErrCode INTERFACE_FUNC getTypeConfig(IPropertyObject** config) = 0;

    /*!
     * @brief Gets the authentication config used when adding the streaming.
     * @param[out] config The authentication config, or null when the Streaming type supports no authentication method
     */
    virtual ErrCode INTERFACE_FUNC getAuthenticationConfig(IAuthenticationConfig** config) = 0;

    /*!
     * @brief Gets the transport config used when adding the streaming.
     * @param[out] config The transport config, or null when the config has no `TransportConfig` child object
     */
    virtual ErrCode INTERFACE_FUNC getTransportConfig(IAddTransportConfig** config) = 0;
};

/*!@}*/

/*!
 * @ingroup opendaq_add_device_config
 * @addtogroup opendaq_add_device_config_factories Factories
 * @{
 */

// [templateType(capabilities, IServerCapability)]
/*!
 * @brief Creates a streaming config with the default config of the Streaming type.
 */
//[factory(Hide)]
OPENDAQ_DECLARE_CLASS_FACTORY(
    LIBRARY_FACTORY, AddStreamingConfig,
    IStreamingType*, streamingType,
    IList*, capabilities,
    IString*, connectionString
)

/*!@}*/

END_NAMESPACE_OPENDAQ
