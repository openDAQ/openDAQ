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
#include <coretypes/string_ptr.h>
#include <opendaq/authentication_method.h>

BEGIN_NAMESPACE_OPENDAQ

/*#
 * [interfaceLibrary(IAuthenticationMethod, "opendaq")]
 * [interfaceSmartPtr(IAuthenticationMethod, AuthenticationMethodPtr, "<opendaq/authentication_method_ptr.h>")]
 * [interfaceLibrary(IComponentType, "opendaq")]
 * [interfaceSmartPtr(IComponentType, GenericComponentTypePtr, "<opendaq/component_type_ptr.h>")]
 */

struct ICredentialRequestBuilder;
struct IComponentType;

/*!
 * @brief Describes what a credential is needed for: the connection and its authentication method.
 *
 * Built with `ICredentialRequestBuilder` and passed to `ICredentialProvider::requestCredentials`. It never holds credentials.
 */
DECLARE_OPENDAQ_INTERFACE(ICredentialRequest, IBaseObject)
{
    /*!
     * @brief Gets the type of the device or streaming to connect.
     * @param[out] componentType The type.
     */
    // [templateType(componentType, IComponentType)]
    virtual ErrCode INTERFACE_FUNC getComponentType(IComponentType** componentType) = 0;

    /*!
     * @brief Gets the canonical connection string of the connection (see `IModule::getCanonicalConnectionString`).
     * @param[out] connectionString The canonical connection string. It can differ from the string the user gave.
     */
    virtual ErrCode INTERFACE_FUNC getConnectionString(IString** connectionString) = 0;

    /*!
     * @brief Gets the name of the device, to show to the user.
     * @param[out] displayName The name of the device, or null or empty when it is unknown.
     */
    virtual ErrCode INTERFACE_FUNC getDisplayName(IString** displayName) = 0;

    /*!
     * @brief Gets the manufacturer of the device to connect to, or of the device that the streaming belongs to.
     * @param[out] manufacturer The manufacturer, or null or empty when it is unknown.
     */
    virtual ErrCode INTERFACE_FUNC getManufacturer(IString** manufacturer) = 0;

    /*!
     * @brief Gets the serial number of the device to connect to, or of the device that the streaming belongs to.
     * @param[out] serialNumber The serial number, or null or empty when it is unknown.
     */
    virtual ErrCode INTERFACE_FUNC getSerialNumber(IString** serialNumber) = 0;

    /*!
     * @brief Gets the model of the device to connect to, or of the device that the streaming belongs to.
     * @param[out] model The model, or null or empty when it is unknown.
     */
    virtual ErrCode INTERFACE_FUNC getModel(IString** model) = 0;

    /*!
     * @brief Gets the authentication method that the credential is needed for.
     * @param[out] authenticationMethod The selected authentication method.
     */
    virtual ErrCode INTERFACE_FUNC getAuthenticationMethod(IAuthenticationMethod** authenticationMethod) = 0;
};

/*!
 * @brief Creates a credential request from the values of a builder.
 */
//[factory(Hide)]
OPENDAQ_DECLARE_CLASS_FACTORY_WITH_INTERFACE(
    LIBRARY_FACTORY, CredentialRequestFromBuilder, ICredentialRequest,
    ICredentialRequestBuilder*, builder
)

END_NAMESPACE_OPENDAQ
