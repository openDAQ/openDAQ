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
     *
     * If the capability lists transport options, a port named in the connection string is replaced with the port of
     * the default option.
     */
    virtual ErrCode INTERFACE_FUNC setConnectionString(IString* connectionString) = 0;

    // [returnSelf]
    /*!
     * @brief Sets the connection string of device with current protocol
     * @param connectionString The connection string of device
     *
     * If the capability lists transport options, a port named in the connection string is replaced with the port of
     * the default option.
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
     * @retval OPENDAQ_ERR_INVALIDSTATE if the capability lists transport options: they give the port.
     */
    virtual ErrCode INTERFACE_FUNC setPort(IInteger* port) = 0;
    
    // [returnSelf]
    /*!
     * @brief Adds the info of an address the device is reachable at.
     * @param addressInfo The address info.
     *
     * If the capability lists transport options, a port named in the connection string of the address info is
     * replaced with the port of the default option.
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
     * @brief Adds a method id to the list of supported authentication methods. No-op when `methodId` is
     * already present.
     * @param methodId The authentication method id to add.
     */
    virtual ErrCode INTERFACE_FUNC addAuthenticationMethod(IString* methodId) = 0;

    // [templateType(transportOptions, IString, ITransportOption), returnSelf]
    /*!
     * @brief Sets the transport options the server accepts connections over, with the port it serves each on.
     * @param transportOptions The served options, keyed by their own ids, the default one first in dict iteration
     * order: the one a client connects over when it selects none.
     * @retval OPENDAQ_ERR_INVALIDTYPE if a key is not a string or a value is not a transport option.
     * @retval OPENDAQ_ERR_INVALIDVALUE if a key is not the id of its option.
     * @retval OPENDAQ_ERR_INVALIDSTATE if the dictionary is not empty and the capability has a port set by setPort.
     *
     * Replaces any previously set options. The first one becomes the default, and its port is the one returned by
     * getPort; that port is also stored as the port read by older clients. An empty dictionary leaves that port
     * unchanged. A port named in a connection string or address info already set is replaced with the default port.
     */
    virtual ErrCode INTERFACE_FUNC setAvailableTransportOptions(IDict* transportOptions) = 0;

    // [returnSelf]
    /*!
     * @brief Adds a transport option the server accepts connections over, after the ones already set.
     * @param transportOption The served option, with the port it is served on.
     * @retval OPENDAQ_ERR_ALREADYEXISTS if an option with the same id is already set.
     * @retval OPENDAQ_ERR_INVALIDSTATE if the capability has a port set by setPort.
     *
     * The first option added becomes the default, and sets the port read by older clients. A port named in a
     * connection string or address info already set is then replaced with the port of that option.
     */
    virtual ErrCode INTERFACE_FUNC addAvailableTransportOption(ITransportOption* transportOption) = 0;
};

OPENDAQ_DECLARE_CLASS_FACTORY_WITH_INTERFACE(
    LIBRARY_FACTORY, ServerCapability, IServerCapabilityConfig,
    IString*, protocolId,
    IString*, protocolName,
    ProtocolType, protocolType
)

END_NAMESPACE_OPENDAQ
