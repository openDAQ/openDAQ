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
#include <opendaq/transport_option.h>

BEGIN_NAMESPACE_OPENDAQ

/*#
 * [templated(defaultAliasName: AddStreamingConfigPtr)]
 * [interfaceSmartPtr(IAddStreamingConfig, GenericAddStreamingConfigPtr)]
 * [interfaceLibrary(IPropertyObject, "coreobjects")]
 * [interfaceSmartPtr(IStreamingType, StreamingTypePtr, "<opendaq/streaming_type_ptr.h>")]
 * [interfaceSmartPtr(ITransportOption, TransportOptionPtr, "<opendaq/transport_option_ptr.h>")]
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
 * The type's settings are the `TypeConfig` child object, created from the type's default config.
 *
 * A Streaming type can list several transport options, each using another transport layer for the connection. The
 * config selects one of them. The selection and the port are the `TransportOption` and `Port` properties that the
 * module declares in the type config. Selecting an option sets the port to the port of that option.
 *
 * The streaming connects at the first of these ports:
 * 1. the port of the type config, if its transport option or port is not the one the config was created with;
 * 2. the port named by the connection string the streaming is added with (e.g. "daq.ns://127.0.0.1:7420");
 * 3. the port of the type config.
 *
 * The streaming that comes with an added device connects through each server capability of the device at the port the
 * capability announces for the selected option, unless the type config holds another port than
 * getAvailableTransportOptions lists for that option.
 */
DECLARE_OPENDAQ_INTERFACE(IAddStreamingConfig, IBaseObject)
{
    /*!
     * @brief Gets the Streaming type the config is created for.
     * @param[out] type The Streaming type
     */
    virtual ErrCode INTERFACE_FUNC getStreamingType(IStreamingType** type) = 0;

    /*!
     * @brief Gets the configuration of the Streaming type.
     * @param[out] config The Streaming type configuration
     */
    virtual ErrCode INTERFACE_FUNC getTypeConfig(IPropertyObject** config) = 0;

    virtual ErrCode INTERFACE_FUNC getAuthenticationConfig(IAuthenticationConfig** config) = 0;

    // [templateType(transportOptions, IString, ITransportOption)]
    /*!
     * @brief Gets the transport options the streaming can connect over.
     * @param[out] transportOptions The options of the device info's server capability for the Streaming type that the
     * Streaming type lists as well, keyed by their own ids in the server's order, with the ports the server announces
     * and the security mode and certificate requirement of the Streaming type. The options of the Streaming type when
     * the device info has no such capability. Empty for a Streaming type without options, and when the server announces
     * none of the options of the Streaming type.
     */
    virtual ErrCode INTERFACE_FUNC getAvailableTransportOptions(IDict** transportOptions) = 0;

    /*!
     * @brief Selects the transport option the streaming connects over.
     * @param id The id of one of the options of getAvailableTransportOptions.
     * @retval OPENDAQ_ERR_INVALIDSTATE if the type config has no `TransportOption` property.
     * @retval OPENDAQ_ERR_NOTFOUND if none of the options has that id.
     *
     * The port changes to the port of the selected option.
     */
    virtual ErrCode INTERFACE_FUNC setTransportOption(IString* id) = 0;

    /*!
     * @brief Gets the selected transport option.
     * @param[out] transportOption The selected option, as getAvailableTransportOptions lists it; null if there are no
     * options or the type config has no `TransportOption` property.
     * @retval OPENDAQ_ERR_NOTFOUND if the type config holds the id of an option that getAvailableTransportOptions does
     * not list.
     */
    virtual ErrCode INTERFACE_FUNC getTransportOption(ITransportOption** transportOption) = 0;

    /*!
     * @brief Sets the port the streaming connects to.
     * @param port The port
     * @retval OPENDAQ_ERR_INVALIDSTATE if the type config has no `Port` property.
     */
    virtual ErrCode INTERFACE_FUNC setPort(Int port) = 0;

    /*!
     * @brief Gets the port the streaming connects to.
     * @param[out] port The `Port` of the type config
     * @retval OPENDAQ_ERR_INVALIDSTATE if the type config has no `Port` property.
     */
    virtual ErrCode INTERFACE_FUNC getPort(Int* port) = 0;
};

/*!@}*/

/*!
 * @ingroup opendaq_add_device_config
 * @addtogroup opendaq_add_device_config_factories Factories
 * @{
 */

/*!
 * @brief Creates a streaming config with the default config of the Streaming type.
 */
//[factory(Hide)]
OPENDAQ_DECLARE_CLASS_FACTORY(
    LIBRARY_FACTORY, AddStreamingConfig,
    IStreamingType*, streamingType
)

/*!@}*/

END_NAMESPACE_OPENDAQ
