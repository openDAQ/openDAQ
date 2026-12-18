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
 * @brief Carries the authentication settings used for a single connection attempt to a component.
 *
 * A device created with authentication keeps the config it was authenticated with as a part of its add-device
 * config (see `IAddDeviceConfig::getAuthenticationConfig`), so that reloading it later goes through the same
 * credential-request process again.
 *
 * Is itself a Property object - `"AuthenticationMethod"` is a string property whose selection values are the
 * supported methods' own ids, and its value is the selected method's id. Each supported method is a read-only
 * object property named by its id, visible only while selected (the same methods are reachable via
 * `getAvailableAuthenticationMethods()`, keyed by that same id).
 * A directly-supplied credential is carried as a `"SuppliedCredential"` property - a dictionary of field
 * value(s), keyed by their own field id (see `ICredentialField::getId`); its default value is an empty
 * dictionary, which means "none supplied" (the module asks the registered credential provider instead). A
 * non-empty value counts as supplied, and must carry a non-empty value for every field the currently selected
 * `"AuthenticationMethod"` marks required (see `ICredentialField::isRequired`) - a write that doesn't is
 * rejected. Changing `"AuthenticationMethod"` unconditionally resets `"SuppliedCredential"` back to empty.
 * The typed getters/setters below are an equal, typed alternative to tuning the
 * config through these properties directly - a caller can customize it either way, entirely through
 * `IAuthenticationConfig` itself or entirely through the generic `IPropertyObject` interface this object
 * implementation also supports; `"SuppliedCredential"` and `"AuthenticationMethod"` can both equally be read
 * and set through either.
 */
DECLARE_OPENDAQ_INTERFACE(IAuthenticationConfig, IPropertyObject)
{
    /*!
     * @brief Gets the selected authentication method - the one of `getAvailableAuthenticationMethods()` whose own id
     * is the value of the `"AuthenticationMethod"` property.
     * @param[out] authenticationMethod The selected authentication method.
     */
    virtual ErrCode INTERFACE_FUNC getAuthenticationMethod(IAuthenticationMethod** authenticationMethod) = 0;

    /*!
     * @brief Selects the authentication method to use, by its own id - the typed equivalent of
     * `setPropertyValue("AuthenticationMethod", authenticationMethodId)`. Selecting a new method always
     * resets `"SuppliedCredential"` back to empty.
     * @param authenticationMethodId The id of one of `getAvailableAuthenticationMethods()`'s own keys.
     * @throws NotFoundException if `authenticationMethodId` doesn't match any of this config's available
     * authentication methods.
     */
    virtual ErrCode INTERFACE_FUNC setAuthenticationMethod(IString* authenticationMethodId) = 0;

    /*!
     * @brief Gets every authentication method this config offers, keyed by their own id - the selection values of the
     * `"AuthenticationMethod"` property, i.e. the methods the component type this config was built from supports.
     * @param[out] authenticationMethods The available authentication methods, keyed by their own id.
     */
    // [templateType(authenticationMethods, IString, IAuthenticationMethod)]
    virtual ErrCode INTERFACE_FUNC getAvailableAuthenticationMethods(IDict** authenticationMethods) = 0;

    // [templateType(credential, IString, IString)]
    /*!
     * @brief Sets the credential supplied directly by the caller - the typed equivalent of
     * `setPropertyValue("SuppliedCredential", credential)`. Must carry a non-empty value for every field the
     * currently selected `"AuthenticationMethod"` marks required (see `ICredentialField::isRequired`), unless
     * `credential` itself is empty, which clears it back to the default "none supplied" state.
     * @param credential The supplied credential - pass empty to clear it back to "none supplied".
     * @throws InvalidParameterException if `credential` is missing one or more fields required by the
     * currently selected authentication method.
     */
    virtual ErrCode INTERFACE_FUNC setSuppliedCredential(IDict* credential) = 0;

    // [templateType(credential, IString, IString)]
    /*!
     * @brief Gets the credential supplied directly by the caller - the value of the `"SuppliedCredential"`
     * property, a dictionary of field value(s) keyed by their own field id. Always assigned - empty (the
     * property's default value) means none was supplied, in which case the module obtains one from the
     * registered credential provider instead.
     * @param[out] credential The supplied credential - empty if none was supplied.
     */
    virtual ErrCode INTERFACE_FUNC getSuppliedCredential(IDict** credential) = 0;
};

/*!
 * @brief Builds an `AuthenticationConfig` supporting every authentication method described in
 * `authenticationMethods`. Each entry becomes one candidate value of the resulting config's
 * `"AuthenticationMethod"` property (see `IAuthenticationConfig`); its first entry,
 * in dict iteration order, starts out selected.
 *
 * A config that only ever supports one method is simply the one-entry case of this: pass a
 * `authenticationMethods` dict with a single key/value pair.
 */
OPENDAQ_DECLARE_CLASS_FACTORY_WITH_INTERFACE(
    LIBRARY_FACTORY, AuthenticationConfig, IAuthenticationConfig,
    IDict*, authenticationMethods
)

END_NAMESPACE_OPENDAQ
