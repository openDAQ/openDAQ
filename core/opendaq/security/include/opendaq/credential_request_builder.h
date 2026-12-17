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
#include <opendaq/credential_request.h>

BEGIN_NAMESPACE_OPENDAQ

/*#
 * [interfaceLibrary(IAuthenticationMethod, "opendaq")]
 * [interfaceSmartPtr(IAuthenticationMethod, AuthenticationMethodPtr, "<opendaq/authentication_method_ptr.h>")]
 * [interfaceLibrary(IComponentType, "opendaq")]
 * [interfaceSmartPtr(IComponentType, GenericComponentTypePtr, "<opendaq/component_type_ptr.h>")]
 */

/*!
 * @brief Builds credential requests. The module manager builds one for each connection of a type with authentication methods.
 */
DECLARE_OPENDAQ_INTERFACE(ICredentialRequestBuilder, IBaseObject)
{
/*!
 * @brief Builds a credential request from the set values.
 * @param[out] request The credential request.
 * @retval OPENDAQ_ERR_INVALIDPARAMETER when the component type, connection string or authentication method is missing or empty.
 */
virtual ErrCode INTERFACE_FUNC build(ICredentialRequest** request) = 0;

/*!
 * @brief Sets the type of the device or streaming to connect. Required.
 * @param componentType The component type.
 */
// [returnSelf]
// [templateType(componentType, IComponentType)]
virtual ErrCode INTERFACE_FUNC setComponentType(IComponentType* componentType) = 0;

/*!
 * @brief Gets the type of the device or streaming to connect.
 * @param[out] componentType The component type.
 */
// [templateType(componentType, IComponentType)]
virtual ErrCode INTERFACE_FUNC getComponentType(IComponentType** componentType) = 0;

/*!
 * @brief Sets the canonical connection string of the connection. Required.
 * @param connectionString The connection string, as returned by `IModule::getCanonicalConnectionString`.
 */
// [returnSelf]
virtual ErrCode INTERFACE_FUNC setConnectionString(IString* connectionString) = 0;

/*!
 * @brief Gets the canonical connection string of the connection.
 * @param[out] connectionString The canonical connection string.
 */
virtual ErrCode INTERFACE_FUNC getConnectionString(IString** connectionString) = 0;

/*!
 * @brief Sets the manufacturer of the device to connect to, or of the device that the streaming belongs to. Optional.
 * @param manufacturer The manufacturer of the device.
 */
// [returnSelf]
virtual ErrCode INTERFACE_FUNC setManufacturer(IString* manufacturer) = 0;

/*!
 * @brief Gets the manufacturer of the device.
 * @param[out] manufacturer The manufacturer of the device.
 */
virtual ErrCode INTERFACE_FUNC getManufacturer(IString** manufacturer) = 0;

/*!
 * @brief Sets the serial number of the device to connect to, or of the device that the streaming belongs to. Optional.
 * @param serialNumber The serial number of the device.
 */
// [returnSelf]
virtual ErrCode INTERFACE_FUNC setSerialNumber(IString* serialNumber) = 0;

/*!
 * @brief Gets the serial number of the device.
 * @param[out] serialNumber The serial number of the device.
 */
virtual ErrCode INTERFACE_FUNC getSerialNumber(IString** serialNumber) = 0;

/*!
 * @brief Sets the model of the device to connect to, or of the device that the streaming belongs to. Optional.
 * @param model The model of the device.
 */
// [returnSelf]
virtual ErrCode INTERFACE_FUNC setModel(IString* model) = 0;

/*!
 * @brief Gets the model of the device.
 * @param[out] model The model of the device.
 */
virtual ErrCode INTERFACE_FUNC getModel(IString** model) = 0;

/*!
 * @brief Sets the name of the device, to show to the user. Optional.
 * @param displayName The name of the device.
 */
// [returnSelf]
virtual ErrCode INTERFACE_FUNC setDisplayName(IString* displayName) = 0;

/*!
 * @brief Gets the name of the device.
 * @param[out] displayName The name of the device.
 */
virtual ErrCode INTERFACE_FUNC getDisplayName(IString** displayName) = 0;

/*!
 * @brief Sets the authentication method that the credential is needed for. Required.
 * @param authenticationMethod The authentication method, as selected in the `IAuthenticationConfig`.
 */
// [returnSelf]
virtual ErrCode INTERFACE_FUNC setAuthenticationMethod(IAuthenticationMethod* authenticationMethod) = 0;

/*!
 * @brief Gets the authentication method set on the builder.
 * @param[out] authenticationMethod The authentication method.
 */
virtual ErrCode INTERFACE_FUNC getAuthenticationMethod(IAuthenticationMethod** authenticationMethod) = 0;
};

/*!
 * @brief Creates a credential request builder with no values set.
 */
OPENDAQ_DECLARE_CLASS_FACTORY_WITH_INTERFACE(
    LIBRARY_FACTORY, CredentialRequestBuilder, ICredentialRequestBuilder
)

END_NAMESPACE_OPENDAQ
