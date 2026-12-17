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
#include <coretypes/baseobject.h>
#include <coretypes/stringobject.h>
#include <coreobjects/property_object.h>
#include <opendaq/transport_option.h>
#include <opendaq/login_parameters.h>
#include <opendaq/component_type.h>

BEGIN_NAMESPACE_OPENDAQ

/*#
 * [interfaceLibrary(IPropertyObject, "coreobjects")]
 * [interfaceSmartPtr(IPropertyObject, PropertyObjectPtr, "<coreobjects/property_object_ptr.h>")]
 * [interfaceLibrary(ITransportOption, "opendaq")]
 * [interfaceSmartPtr(ITransportOption, TransportOptionPtr, "<opendaq/transport_option_ptr.h>")]
 * [interfaceLibrary(ILoginParameters, "opendaq")]
 * [interfaceSmartPtr(ILoginParameters, LoginParametersPtr, "<opendaq/login_parameters_ptr.h>")]
 * [interfaceLibrary(IComponentType, "opendaq")]
 * [interfaceSmartPtr(IComponentType, GenericComponentTypePtr, "<opendaq/component_type_ptr.h>")]
 */

struct IConnectionParamsBuilder;

/*!
 * @ingroup opendaq_modules
 * @addtogroup opendaq_connection_params Connection parameters
 * @{
 */

/*!
 * @brief The parameters a module connects a device or a streaming with.
 *
 * The core builds them after it has resolved the transport option and the credentials.
 * Immutable.
 */
DECLARE_OPENDAQ_INTERFACE(IConnectionParams, IBaseObject)
{
    /*!
     * @brief Gets the type of the device or streaming to connect.
     * @param[out] componentType The component type
     */
    // [templateType(componentType, IComponentType)]
    virtual ErrCode INTERFACE_FUNC getComponentType(IComponentType** componentType) = 0;

    /*!
     * @brief Gets the connection string to connect to.
     * @param[out] connectionString The connection string
     *
     * With a transport option, the port the string names is the port of that option.
     * A string that names no port connects at the port of the type's first transport option, unless the given option has no port.
     */
    virtual ErrCode INTERFACE_FUNC getConnectionString(IString** connectionString) = 0;

    /*!
     * @brief Gets the type config with the user's values.
     * @param[out] config The type config
     *
     * An empty property object when none was set.
     */
    virtual ErrCode INTERFACE_FUNC getConfig(IPropertyObject** config) = 0;

    /*!
     * @brief Gets the selected transport option, with the port to connect at as its port.
     * @param[out] transportOption The transport option
     *
     * Null when the type lists no transport options.
     */
    virtual ErrCode INTERFACE_FUNC getTransportOption(ITransportOption** transportOption) = 0;

    /*!
     * @brief Gets the authentication method and the resolved credentials.
     * @param[out] loginParameters The login parameters
     *
     * Null when the connection is not authenticated.
     */
    virtual ErrCode INTERFACE_FUNC getLoginParameters(ILoginParameters** loginParameters) = 0;

    /*!
     * @brief Checks whether the port of the transport option is the explicit port of the transport config.
     * @param[out] portExplicit True when the port was set in the transport config, false when it was resolved
     *
     * False when the type lists no transport options.
     */
    virtual ErrCode INTERFACE_FUNC getPortExplicit(Bool* portExplicit) = 0;
};
/*!@}*/

/*!
 * @brief Creates connection parameters from the values of a builder.
 * @param builder The connection parameters builder
 */
//[factory(Hide)]
OPENDAQ_DECLARE_CLASS_FACTORY_WITH_INTERFACE(
    LIBRARY_FACTORY, ConnectionParamsFromBuilder, IConnectionParams,
    IConnectionParamsBuilder*, builder
)

END_NAMESPACE_OPENDAQ
