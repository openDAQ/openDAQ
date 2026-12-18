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
#include <opendaq/authentication_method_ptr.h>
#include <opendaq/credential_field_factory.h>
#include <coretypes/dictobject_factory.h>

BEGIN_NAMESPACE_OPENDAQ

/*!
 * @brief Creates an authentication method.
 * @param id The ID of the method, unique within the module that offers it.
 * @param fields The credential fields keyed by ID, in declaration order. Empty when the method needs no credentials.
 * @param description The description of the method, for the user.
 * @throws InvalidParameterException if `id`, `fields`, or `description` is unassigned.
 */
inline AuthenticationMethodPtr AuthenticationMethod(const StringPtr& id, const DictPtr<IString, ICredentialField>& fields, const StringPtr& description)
{
    AuthenticationMethodPtr obj(AuthenticationMethod_Create(id, fields, description));
    return obj;
}

/*!
 * @brief The IDs of the standard authentication methods, which are the same in every module.
 */
inline constexpr const char* StandardUserNamePasswordId = "UserNamePassword";
inline constexpr const char* StandardPinId = "Pin";
inline constexpr const char* StandardPrivateKeyFileId = "PrivateKeyFile";
inline constexpr const char* StandardAnonymousId = "Anonymous";

/*!
 * @brief Creates the standard method with a user name and a password.
 */
inline AuthenticationMethodPtr StandardUserNamePasswordAuthenticationMethod()
{
    return AuthenticationMethod(StandardUserNamePasswordId,
                                 Dict<IString, ICredentialField>({{"UserName", CredentialField("UserName", CredentialFieldKind::Text, "User name")},
                                                                   {"Password", CredentialField("Password", CredentialFieldKind::Secret, "Password")}}),
                                 "Username and password");
}

/*!
 * @brief Creates the standard method with a PIN code.
 */
inline AuthenticationMethodPtr StandardPinAuthenticationMethod()
{
    return AuthenticationMethod(StandardPinId,
                                 Dict<IString, ICredentialField>({{"Pin", CredentialField("Pin", CredentialFieldKind::Secret, "PIN code")}}),
                                 "PIN code");
}

/*!
 * @brief Creates the standard method with the path to a private key file.
 */
inline AuthenticationMethodPtr StandardPrivateKeyFileAuthenticationMethod()
{
    return AuthenticationMethod(
        StandardPrivateKeyFileId,
        Dict<IString, ICredentialField>(
            {{"PrivateKeyFilePath",
              CredentialField("PrivateKeyFilePath", CredentialFieldKind::FilePath, "Private key file", True, Dict<IString, IString>({{"Extensions", "pem,key"}}))}}),
        "Path to the PEM-encoded private key file");
}

/*!
 * @brief Creates the standard method for anonymous access, which needs no credentials.
 */
inline AuthenticationMethodPtr StandardAnonymousAuthenticationMethod()
{
    return AuthenticationMethod(StandardAnonymousId, Dict<IString, ICredentialField>(), "No credentials required");
}

END_NAMESPACE_OPENDAQ
