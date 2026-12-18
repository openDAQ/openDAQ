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
#include <coretypes/dictobject.h>
#include <coreobjects/property_object.h>
#include <opendaq/credential_field.h>

BEGIN_NAMESPACE_OPENDAQ

/*#
 * [interfaceLibrary(IPropertyObject, "coreobjects")]
 * [interfaceSmartPtr(IPropertyObject, GenericPropertyObjectPtr, "<coreobjects/property_object_ptr.h>")]
 * [interfaceLibrary(ICredentialField, "opendaq")]
 * [interfaceSmartPtr(ICredentialField, CredentialFieldPtr, "<opendaq/credential_field_ptr.h>")]
 */

/*!
 * @brief Describes one way to authenticate: its ID, a description for the user and the credential fields it needs.
 *
 * The ID is unique within the module that offers the method.
 * The standard methods (e.g. `StandardPinAuthenticationMethod`) have the same ID and the same fields in every module.
 */
DECLARE_OPENDAQ_INTERFACE(IAuthenticationMethod, IPropertyObject)
{
    /*!
     * @brief Gets the ID of the authentication method, unique within the module that offers it.
     * @param[out] id The authentication method ID, e.g. "Pin".
     */
    virtual ErrCode INTERFACE_FUNC getId(IString** id) = 0;

    // [elementType(fields, IString, ICredentialField)]
    /*!
     * @brief Gets the credential fields of the method.
     * @param[out] fields The credential fields keyed by ID, in declaration order. Empty when the method needs no credentials, e.g. for
     * anonymous access.
     */
    virtual ErrCode INTERFACE_FUNC getFields(IDict** fields) = 0;

    /*!
     * @brief Gets the description of the authentication method, for the user.
     * @param[out] description The description, e.g. "PIN code" or "Path to the PEM-encoded private key file".
     */
    virtual ErrCode INTERFACE_FUNC getDescription(IString** description) = 0;
};

// [elementType(fields, IString, ICredentialField)]
OPENDAQ_DECLARE_CLASS_FACTORY_WITH_INTERFACE(
    LIBRARY_FACTORY, AuthenticationMethod, IAuthenticationMethod,
    IString*, id, IDict*, fields, IString*, description
)

END_NAMESPACE_OPENDAQ
