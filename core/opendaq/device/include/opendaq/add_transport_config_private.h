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
 * @brief The settings of an add transport config that are explicit.
 *
 * An explicit port always has an explicit option.
 */
enum class ExplicitTransportSettings : EnumType
{
    None = 0,      ///< Neither the option nor the port
    Option,        ///< Only the option
    OptionAndPort  ///< The option and the port
};

/*!
 * @brief Resolves the transport option to connect over and tells which settings are explicit.
 */
DECLARE_OPENDAQ_INTERFACE(IAddTransportConfigPrivate, IBaseObject)
{
    /*!
     * @brief Gets the transport option to connect over, with the port to connect at.
     * @param capability The server capability that matches the type of the add config, or null
     * @param addressPort The port of the connection string that addresses the device, or -1
     * @param[out] resolved The option with the port to connect at
     * @retval OPENDAQ_ERR_INVALIDPARAMETER when a port is given for the type's first option, which has none.
     *
     * The option and port are chosen as `IAddTransportConfig` describes.
     * An implicit option becomes explicit when the capability advertises it at `addressPort` and that isn't the capability's own port.
     * The config has to list all options of the type at the type's ports, or be created with the same capability and address port.
     */
    virtual ErrCode INTERFACE_FUNC resolve(IServerCapability* capability, Int addressPort, ITransportOption** resolved) = 0;

    /*!
     * @brief Gets the settings that are explicit.
     * @param[out] settings The explicit settings
     */
    virtual ErrCode INTERFACE_FUNC getExplicitSettings(ExplicitTransportSettings* settings) = 0;
};

/*!@}*/

END_NAMESPACE_OPENDAQ
