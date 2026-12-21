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
#include <coretypes/stringobject.h>
#include <coretypes/dictobject.h>
#include <opendaq/module_info.h>
#include <opendaq/transport_option.h>

BEGIN_NAMESPACE_OPENDAQ

struct IAuthenticationConfig;

/*#
 * [templated(defaultAliasName: ComponentTypePtr)]
 * [interfaceSmartPtr(IComponentType, GenericComponentTypePtr)]
 * [interfaceLibrary(IPropertyObject, CoreObjects)]
 * [interfaceLibrary(IAuthenticationConfig, "opendaq")]
 * [interfaceSmartPtr(IAuthenticationConfig, AuthenticationConfigPtr, "<opendaq/authentication_config_ptr.h>")]
 * [interfaceSmartPtr(ITransportOption, TransportOptionPtr, "<opendaq/transport_option_ptr.h>")]
 */

/*!
 * @ingroup objects_utility
 * @addtogroup objects_component_type Component type
 * @{
 */

/*!
 * @brief Provides information about the component types.
 *
 * Is a Struct core type, and has access to Struct methods internally. The default config and the
 * authentication methods are not Struct fields.
 */

DECLARE_OPENDAQ_INTERFACE(IComponentType, IBaseObject)
{
    /*!
     * @brief Gets the unique component type id.
     * @param[out] id The unique id of a component type.
     *
     * Unique id should not be presented on the UI.
     */
    virtual ErrCode INTERFACE_FUNC getId(IString** id) = 0;

    /*!
     * @brief Gets the user-friendly name of a component type.
     * @param[out] name The user-friendly name of a component type.
     *
     * Name is usually presented on the UI. Does not have to be unique.
     */
    virtual ErrCode INTERFACE_FUNC getName(IString** name) = 0;

    /*!
     * @brief Gets the description of a component type.
     * @param[out] description The description of a component type.
     *
     * A short description of a component type and the associated configuration parameters it offers.
     */
    virtual ErrCode INTERFACE_FUNC getDescription(IString** description) = 0;

    /*!
     * @brief The function clones and returns default configuration. On each call, we need to create new object,
     * because we want that each instance of the component has its own configuration object.
     * @param[out] defaultConfig Newly created configuration object.
     *
     * Configuration objects are property object with user-defined key-value pairs.
     * For example: Port=1000, OutputRate=5000, ...
     */
    virtual ErrCode INTERFACE_FUNC createDefaultConfig(IPropertyObject** defaultConfig) = 0;

    /*!
     * @brief Retrieves the module information.
     * @param[out] info The module information.
     */
    virtual ErrCode INTERFACE_FUNC getModuleInfo(IModuleInfo** info) = 0;

    /*!
     * @brief Creates an authentication config that lists the authentication methods this component type supports.
     * @param[out] config The authentication config, or null when the component type supports no authentication method.
     * @retval OPENDAQ_ERR_NOTIMPLEMENTED for Server and Function block types, which don't support authentication.
     */
    virtual ErrCode INTERFACE_FUNC createAuthenticationConfig(IAuthenticationConfig** config) = 0;

    // [templateType(transportOptions, IString, ITransportOption)]
    /*!
     * @brief Gets the transport options a component of this type can be connected over, each with its default port.
     * @param[out] transportOptions The transport options keyed by ID, the default one first. Empty when the type lists none.
     *
     * `IAddTransportConfig` describes how the option for a connection is selected.
     * The module gets the selected option in the connection parameters of `onCreateDevice2` or `onCreateStreaming2`.
     */
    virtual ErrCode INTERFACE_FUNC getAvailableTransportOptions(IDict** transportOptions) = 0;
};
/*!@}*/

END_NAMESPACE_OPENDAQ
