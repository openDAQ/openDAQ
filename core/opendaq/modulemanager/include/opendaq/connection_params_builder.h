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
#include <opendaq/connection_params.h>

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

/*!
 * @ingroup opendaq_modules
 * @addtogroup opendaq_connection_params Connection parameters
 * @{
 */

/*!
 * @brief Builds the parameters a module connects a device or a streaming with.
 */
DECLARE_OPENDAQ_INTERFACE(IConnectionParamsBuilder, IBaseObject)
{
    /*!
     * @brief Builds the connection parameters from the values set on the builder.
     * @param[out] params The connection parameters
     * @retval OPENDAQ_ERR_INVALIDPARAMETER when no component type or connection string is set.
     */
    virtual ErrCode INTERFACE_FUNC build(IConnectionParams** params) = 0;

    /*!
     * @brief Sets the type of the device or streaming to connect.
     * @param componentType The component type
     */
    // [returnSelf]
    // [templateType(componentType, IComponentType)]
    virtual ErrCode INTERFACE_FUNC setComponentType(IComponentType* componentType) = 0;

    /*!
     * @brief Gets the type of the device or streaming to connect.
     * @param[out] componentType The component type
     */
    // [templateType(componentType, IComponentType)]
    virtual ErrCode INTERFACE_FUNC getComponentType(IComponentType** componentType) = 0;

    /*!
     * @brief Sets the connection string to connect to.
     * @param connectionString The connection string
     */
    // [returnSelf]
    virtual ErrCode INTERFACE_FUNC setConnectionString(IString* connectionString) = 0;

    /*!
     * @brief Gets the connection string to connect to.
     * @param[out] connectionString The connection string
     */
    virtual ErrCode INTERFACE_FUNC getConnectionString(IString** connectionString) = 0;

    /*!
     * @brief Sets the type config with the user's values.
     * @param config The type config
     */
    // [returnSelf]
    virtual ErrCode INTERFACE_FUNC setConfig(IPropertyObject* config) = 0;

    /*!
     * @brief Gets the type config with the user's values.
     * @param[out] config The type config
     */
    virtual ErrCode INTERFACE_FUNC getConfig(IPropertyObject** config) = 0;

    /*!
     * @brief Sets the selected transport option, with the port to connect at as its port.
     * @param transportOption The transport option
     */
    // [returnSelf]
    virtual ErrCode INTERFACE_FUNC setTransportOption(ITransportOption* transportOption) = 0;

    /*!
     * @brief Gets the selected transport option.
     * @param[out] transportOption The transport option
     */
    virtual ErrCode INTERFACE_FUNC getTransportOption(ITransportOption** transportOption) = 0;

    /*!
     * @brief Sets the authentication method and the resolved credentials.
     * @param loginParameters The login parameters
     */
    // [returnSelf]
    virtual ErrCode INTERFACE_FUNC setLoginParameters(ILoginParameters* loginParameters) = 0;

    /*!
     * @brief Gets the authentication method and the resolved credentials.
     * @param[out] loginParameters The login parameters
     */
    virtual ErrCode INTERFACE_FUNC getLoginParameters(ILoginParameters** loginParameters) = 0;

    /*!
     * @brief Sets whether the port of the transport option is the explicit port of the transport config.
     * @param portExplicit True when the port was set in the transport config, false when it was resolved
     */
    // [returnSelf]
    virtual ErrCode INTERFACE_FUNC setPortExplicit(Bool portExplicit) = 0;

    /*!
     * @brief Checks whether the port of the transport option is the explicit port of the transport config.
     * @param[out] portExplicit True when the port was set in the transport config. False by default
     */
    virtual ErrCode INTERFACE_FUNC getPortExplicit(Bool* portExplicit) = 0;
};
/*!@}*/

/*!
 * @brief Creates a connection parameters builder with no values set.
 */
OPENDAQ_DECLARE_CLASS_FACTORY_WITH_INTERFACE(
    LIBRARY_FACTORY, ConnectionParamsBuilder, IConnectionParamsBuilder
)

END_NAMESPACE_OPENDAQ
