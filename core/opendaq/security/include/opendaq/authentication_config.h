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
#include <coretypes/dictobject.h>
#include <coreobjects/property_object.h>
#include <opendaq/authentication_method.h>

BEGIN_NAMESPACE_OPENDAQ

/*#
 * [interfaceLibrary(IPropertyObject, "coreobjects")]
 * [interfaceSmartPtr(IPropertyObject, GenericPropertyObjectPtr, "<coreobjects/property_object_ptr.h>", true)]
 * [interfaceLibrary(IAuthenticationMethod, "opendaq")]
 * [interfaceSmartPtr(IAuthenticationMethod, AuthenticationMethodPtr, "<opendaq/authentication_method_ptr.h>")]
 */

/*!
 * @brief Holds the authentication method and the credential used to connect to a component.
 *
 * It is a property object, so the settings can be changed through the methods below or through the properties:
 * - `AuthenticationMethod` selects the method by its ID. Its selection values are the IDs of the available methods.
 * - `SuppliedCredential` is a dictionary of field values, keyed by field ID. When it is empty, the module manager asks the
 *   credential provider for the credential.
 * - Each available method is also a read-only object property named by its ID, visible only while it is selected.
 *
 * A supplied credential must have a non-empty value for every required field of the selected method, else the write fails.
 * Writing `AuthenticationMethod` clears the supplied credential.
 *
 * A device keeps the config it was added with (see `IAddDeviceConfig::getAuthenticationConfig`), without the supplied credential.
 * Loading a saved device authenticates it again with the same method.
 */
DECLARE_OPENDAQ_INTERFACE(IAuthenticationConfig, IPropertyObject)
{
    /*!
     * @brief Gets the selected authentication method.
     * @param[out] authenticationMethod The authentication method whose ID is the value of the `AuthenticationMethod` property.
     */
    virtual ErrCode INTERFACE_FUNC getAuthenticationMethod(IAuthenticationMethod** authenticationMethod) = 0;

    /*!
     * @brief Selects the authentication method, same as writing the `AuthenticationMethod` property.
     * @param authenticationMethodId The ID of one of the available authentication methods.
     * @retval OPENDAQ_ERR_NOTFOUND when no available authentication method has the ID.
     *
     * Clears the supplied credential.
     */
    virtual ErrCode INTERFACE_FUNC setAuthenticationMethod(IString* authenticationMethodId) = 0;

    /*!
     * @brief Gets the authentication methods that can be selected.
     * @param[out] authenticationMethods The available authentication methods, keyed by ID.
     */
    // [templateType(authenticationMethods, IString, IAuthenticationMethod)]
    virtual ErrCode INTERFACE_FUNC getAvailableAuthenticationMethods(IDict** authenticationMethods) = 0;

    // [templateType(credential, IString, IString)]
    /*!
     * @brief Supplies the credential to connect with, same as writing the `SuppliedCredential` property.
     * @param credential The field values, keyed by field ID. An empty dictionary clears the supplied credential.
     * @retval OPENDAQ_ERR_INVALIDPARAMETER when a required field of the selected authentication method is missing or empty.
     * @retval OPENDAQ_ERR_NOT_SUPPORTED when the selected authentication method has no fields.
     */
    virtual ErrCode INTERFACE_FUNC setSuppliedCredential(IDict* credential) = 0;

    // [templateType(credential, IString, IString)]
    /*!
     * @brief Gets the supplied credential.
     * @param[out] credential The field values, keyed by field ID. Empty when no credential is supplied; the module manager then asks
     * the credential provider for one.
     */
    virtual ErrCode INTERFACE_FUNC getSuppliedCredential(IDict** credential) = 0;
};

/*!
 * @brief Creates an authentication config with the given authentication methods.
 * @param authenticationMethods The authentication methods, keyed by ID. At least one is needed, and the first one is selected.
 */
OPENDAQ_DECLARE_CLASS_FACTORY_WITH_INTERFACE(
    LIBRARY_FACTORY, AuthenticationConfig, IAuthenticationConfig,
    IDict*, authenticationMethods
)

END_NAMESPACE_OPENDAQ
