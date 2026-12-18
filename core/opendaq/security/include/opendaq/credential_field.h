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

BEGIN_NAMESPACE_OPENDAQ

/*!
 * @brief How the value of a credential field is entered and shown.
 */
enum class CredentialFieldKind : EnumType
{
    Text = 0,   ///< Shown while typed, e.g. a user name.
    Secret,     ///< Hidden while typed, e.g. a password.
    FilePath    ///< A path to a file, e.g. a private key.
};

/*#
 * [interfaceLibrary(IPropertyObject, "coreobjects")]
 * [interfaceSmartPtr(IPropertyObject, GenericPropertyObjectPtr, "<coreobjects/property_object_ptr.h>")]
 */

/*!
 * @brief Describes one credential field of an `IAuthenticationMethod`.
 */
DECLARE_OPENDAQ_INTERFACE(ICredentialField, IPropertyObject)
{
    /*!
     * @brief Gets the ID of the field, its key in the credential dictionary.
     * @param[out] id The field ID, e.g. "UserName" or "PrivateKeyFilePath".
     */
    virtual ErrCode INTERFACE_FUNC getId(IString** id) = 0;

    /*!
     * @brief Gets how the value of the field is entered and shown.
     * @param[out] kind The field kind.
     */
    virtual ErrCode INTERFACE_FUNC getKind(CredentialFieldKind* kind) = 0;

    /*!
     * @brief Gets the name of the field to show to the user.
     * @param[out] name The field name, e.g. "User name" or "Private key file".
     */
    virtual ErrCode INTERFACE_FUNC getName(IString** name) = 0;

    // [elementType(metadata, IString, IString)]
    /*!
     * @brief Gets hints for entering the value of the field.
     * @param[out] metadata The hints, keyed by name.
     *
     * `"Extensions"` lists the file extensions a `FilePath` field accepts, comma-separated and without the dot (e.g. `"pem,key"`).
     * When missing or empty, any file is accepted.
     */
    virtual ErrCode INTERFACE_FUNC getMetadata(IDict** metadata) = 0;

    /*!
     * @brief Gets whether the field must have a non-empty value.
     * @param[out] required True when the field is required.
     */
    virtual ErrCode INTERFACE_FUNC isRequired(Bool* required) = 0;
};

OPENDAQ_DECLARE_CLASS_FACTORY_WITH_INTERFACE(LIBRARY_FACTORY, CredentialField, ICredentialField,
                                              IString*, id, CredentialFieldKind, kind, IString*, name, Bool, required, IDict*, metadata)

END_NAMESPACE_OPENDAQ
