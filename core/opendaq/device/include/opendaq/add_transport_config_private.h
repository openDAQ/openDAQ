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
#include <opendaq/add_transport_config.h>
#include <opendaq/server_capability.h>

BEGIN_NAMESPACE_OPENDAQ

/*#
 * [interfaceSmartPtr(IServerCapability, ServerCapabilityPtr, "<opendaq/server_capability_ptr.h>")]
 * [interfaceSmartPtr(ITransportOption, TransportOptionPtr, "<opendaq/transport_option_ptr.h>")]
 */

/*!
 * @ingroup opendaq_add_device_config
 * @addtogroup opendaq_add_transport_config_private Add transport config private
 * @{
 */

/*!
 * @brief Tells which parts of the add transport config are explicit, and resolves the option to connect over.
 *
 * A part is explicit when it was written and not cleared since.
 * An explicit port always comes with an explicit option.
 */
DECLARE_OPENDAQ_INTERFACE(IAddTransportConfigPrivate, IBaseObject)
{
    /*!
     * @brief Tells whether the port is explicit.
     * @param[out] isSet True when the port is explicit
     */
    virtual ErrCode INTERFACE_FUNC isPortSet(Bool* isSet) = 0;

    /*!
     * @brief Tells whether the transport option is explicit.
     * @param[out] isSet True when the option is explicit
     */
    virtual ErrCode INTERFACE_FUNC isTransportOptionSet(Bool* isSet) = 0;

    /*!
     * @brief Gets the transport option to connect over, with the port to connect at.
     * @param capability The server capability that matches the type of the add config, or null
     * @param addressPort The port of the connection string that addresses the device, or -1
     * @param[out] resolved The option with the port to connect at
     *
     * The config is not changed.
     * It has to list all options of the type at the type's ports, or be created with the same capability and address port.
     *
     * A capability advertises the listed options that it has too, at its ports.
     * A capability without transport options advertises the first listed option at its port.
     * The capability is ignored when the address port is none of its ports, as the connection string then names another server.
     *
     * The option is the explicit one, else the one advertised at the address port.
     * Without either, it is the first advertised option, else the first listed one.
     * The port is the explicit one, else the one the option is advertised at.
     * When nothing is advertised, the first listed option is at the address port, if there is one.
     * Any other option is at its listed port.
     */
    virtual ErrCode INTERFACE_FUNC resolve(IServerCapability* capability, Int addressPort, ITransportOption** resolved) = 0;
};

/*!@}*/

END_NAMESPACE_OPENDAQ
