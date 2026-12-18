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

#include <opendaq/credential_provider_ptr.h>
#include <coretypes/function_ptr.h>

BEGIN_NAMESPACE_OPENDAQ

/*!
 * @brief Creates a credential provider that prompts the user on the command line. Supports every `CredentialFieldKind`.
 */
inline CredentialProviderPtr CmdLineCredentialProvider()
{
    CredentialProviderPtr obj(CmdLineCredentialProvider_Create());
    return obj;
}

/*!
 * @brief Creates a credential provider that forwards every call to a function.
 * @param function The function to call.
 *
 * The function takes the name of the called method and a dictionary of its inputs, and returns a dictionary of its outputs:
 *   - `"getDescription"`: no inputs; returns `{"Description": <string>}`.
 *   - `"requestCredentials"`: `{"Request": <ICredentialRequest>}`; returns `{"Credentials": <dict of field id to value>}`.
 *   - `"getRemoteAddSupported"`: no inputs; returns `{"Supported": <bool>}`, false when missing.
 */
inline CredentialProviderPtr FunctionCredentialProvider(const FunctionPtr& function)
{
    CredentialProviderPtr obj(FunctionCredentialProvider_Create(function));
    return obj;
}

END_NAMESPACE_OPENDAQ
