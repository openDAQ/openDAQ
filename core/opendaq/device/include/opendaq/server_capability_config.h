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
#include <coreobjects/property.h>
#include <coreobjects/property_object.h>
#include <opendaq/server_capability.h>

BEGIN_NAMESPACE_OPENDAQ

/*#
 * [interfaceLibrary(IProperty, "coreobjects")]
 * [interfaceSmartPtr(IServerCapability, GenericServerCapabilityPtr)]
 * [interfaceSmartPtr(IInteger, IntegerPtr, "<coretypes/integer.h>")]
 * [interfaceLibrary(ITransportOption, "opendaq")]
 * [interfaceSmartPtr(ITransportOption, TransportOptionPtr, "<opendaq/transport_option_ptr.h>")]
 */

DECLARE_OPENDAQ_INTERFACE(IServerCapabilityConfig, IServerCapability)
{
    // [returnSelf]
    /*!
     * @brief Sets the connection string of device with current protocol
     * @param connectionString The connection string of device
     * @retval OPENDAQ_ERR_INVALIDSTATE if the capability lists transport options and the connection string names a
     * port other than the port of the default option.
     */
    virtual ErrCode INTERFACE_FUNC setConnectionString(IString* connectionString) = 0;

    // [returnSelf]
    /*!
     * @brief Adds a connection string of the device
     * @param connectionString The connection string of device
     * @retval OPENDAQ_ERR_INVALIDSTATE if the capability lists transport options and the connection string names a
     * port other than the port of the default option.
     */
    virtual ErrCode INTERFACE_FUNC addConnectionString(IString* connectionString) = 0;

    // [returnSelf]
    /*!
     * @brief Sets the ID of protocol
     * @param protocolId The ID of protocol
     */
    virtual ErrCode INTERFACE_FUNC setProtocolId(IString* protocolId) = 0;

    // [returnSelf]
    /*!
     * @brief Sets the name of protocol
     * @param protocolName The name of protocol
     */
    virtual ErrCode INTERFACE_FUNC setProtocolName(IString* protocolName) = 0;

    // [returnSelf]
    /*!
     * @brief Sets the type of protocol
     * @param type The type of protocol
     */
    virtual ErrCode INTERFACE_FUNC setProtocolType(ProtocolType type) = 0;
    
    // [returnSelf]
    /*!
     * @brief Sets the prefix of the connection string (eg. "daq.nd" or "daq.opcua")
     * @param prefix The connection string prefix
     */
    virtual ErrCode INTERFACE_FUNC setPrefix(IString* prefix) = 0;

    // [returnSelf]
    /*!
     * @brief Sets the type of connection
     * @param type The type of connection
     */
    virtual ErrCode INTERFACE_FUNC setConnectionType(IString* type) = 0;

    // [returnSelf]
    /*!
     * @brief Sets the boolean flag indicating whether the server capability supports core event propagation to clients
     * @param enabled True if core events are enabled; false otherwise
     */
    virtual ErrCode INTERFACE_FUNC setCoreEventsEnabled(Bool enabled) = 0;

    // [returnSelf]
    /*!
     * @brief Sets the device's address
     * @param[out] address The device's address
     */
    virtual ErrCode INTERFACE_FUNC addAddress(IString* address) = 0;

    // [returnSelf]
    /*!
     * @brief Sets the port of a capability without transport options.
     * @param port The port of the device
     * @retval OPENDAQ_ERR_INVALIDSTATE if the capability lists transport options, which set the port.
     */
    virtual ErrCode INTERFACE_FUNC setPort(IInteger* port) = 0;
    
    // [returnSelf]
    /*!
     * @brief Adds the info of an address the device is reachable at.
     * @param addressInfo The address info.
     * @retval OPENDAQ_ERR_INVALIDSTATE if the capability lists transport options and the connection string of the
     * address info names a port other than the port of the default option.
     */
    virtual ErrCode INTERFACE_FUNC addAddressInfo(IAddressInfo* addressInfo) = 0;

    // [returnSelf]
    /*!
     * @brief Sets the protocol version
     * @param version The protocol version
     */
    virtual ErrCode INTERFACE_FUNC setProtocolVersion(IString* version) = 0;

    // [returnSelf]
    /*!
     * @brief Adds an ID to the list of supported authentication methods. Does nothing when the ID is already listed.
     * @param methodId The authentication method id to add.
     */
    virtual ErrCode INTERFACE_FUNC addAuthenticationMethod(IString* methodId) = 0;

    // [templateType(transportOptions, IString, ITransportOption), returnSelf]
    /*!
     * @brief Sets the transport options the server accepts connections over, each with the port it is served on.
     * @param transportOptions The served options keyed by ID. The first one is the default, used by clients that select none.
     * @retval OPENDAQ_ERR_INVALIDTYPE if a key is not a string or a value is not a transport option.
     * @retval OPENDAQ_ERR_INVALIDPARAMETER if a key is not the id of its option.
     * @retval OPENDAQ_ERR_INVALIDSTATE if options are given and the capability has a port set by setPort, or has a
     * connection string or address info that names a port other than the port of the first option.
     *
     * Replaces any previously set options. The port of the first option becomes the port of the capability.
     * An empty dictionary removes the options, and the port with them.
     */
    virtual ErrCode INTERFACE_FUNC setAvailableTransportOptions(IDict* transportOptions) = 0;
};

OPENDAQ_DECLARE_CLASS_FACTORY_WITH_INTERFACE(
    LIBRARY_FACTORY, ServerCapability, IServerCapabilityConfig,
    IString*, protocolId,
    IString*, protocolName,
    ProtocolType, protocolType
)

END_NAMESPACE_OPENDAQ
