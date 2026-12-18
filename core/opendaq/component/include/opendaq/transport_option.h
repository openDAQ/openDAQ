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
#include <coretypes/stringobject.h>
#include <coretypes/integer.h>
#include <coreobjects/property_object.h>

BEGIN_NAMESPACE_OPENDAQ

/*!
 * @ingroup opendaq_component_type
 * @addtogroup opendaq_transport_option Transport option
 * @{
 */

/*!
 * @brief How a transport protects the data it carries.
 *
 * Covers only the data in transit, not authentication: an option with SecurityMode::None can still require a
 * user name and password.
 */
enum class SecurityMode : EnumType
{
    None = 0,  ///< Nothing is protected.
    /// The data can be read on the way, but not altered.
    /// The server's identity might not be verified.
    Signed,
    /// The data can't be read or altered on the way. Never falls back to plain.
    /// The server's identity might not be verified.
    Encrypted
};

/*#
 * [interfaceLibrary(IPropertyObject, "coreobjects")]
 * [interfaceSmartPtr(IPropertyObject, GenericPropertyObjectPtr, "<coreobjects/property_object_ptr.h>")]
 */

/*!
 * @brief Describes one way to connect to a component: a transport, its port and its security mode.
 *
 * Immutable, built by modules with `ITransportOptionBuilder`.
 * A component type lists the options its module supports, at their default ports.
 * A server capability lists the options its server serves, at the ports it serves them on.
 */
DECLARE_OPENDAQ_INTERFACE(ITransportOption, IPropertyObject)
{
    /*!
     * @brief Gets the id of the option, unique within a component type (e.g. "plain", "tls").
     * @param[out] id The id of the option.
     */
    virtual ErrCode INTERFACE_FUNC getId(IString** id) = 0;

    /*!
     * @brief Gets the port of the option.
     * @param[out] port The default port on a component type, the served port on a server capability;
     * -1 for an option without a port.
     */
    virtual ErrCode INTERFACE_FUNC getPort(Int* port) = 0;

    /*!
     * @brief Gets the security mode of the option.
     * @param[out] securityMode The security mode of the option.
     */
    virtual ErrCode INTERFACE_FUNC getSecurityMode(SecurityMode* securityMode) = 0;

    /*!
     * @brief Gets whether a connection over this option needs a client certificate.
     * @param[out] required True when the user has to supply a client certificate through the authentication config.
     */
    virtual ErrCode INTERFACE_FUNC getCertificateRequired(Bool* required) = 0;

    /*!
     * @brief Gets the description of the option, a short text for the user (e.g. "TLS with a client certificate").
     * @param[out] description The description; empty when the module gives none.
     */
    virtual ErrCode INTERFACE_FUNC getDescription(IString** description) = 0;
};
/*!@}*/

END_NAMESPACE_OPENDAQ
