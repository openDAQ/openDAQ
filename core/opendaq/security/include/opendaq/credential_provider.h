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
#include <opendaq/credential_request.h>
#include <opendaq/authentication_method.h>

BEGIN_NAMESPACE_OPENDAQ

/*!
 * @brief Supplies credentials on request, e.g. by prompting the user or reading them from a file or a credential store.
 *
 * When the authentication method has a field kind that the provider can't handle, `requestCredentials` should fail.
 * The caller doesn't check this first.
 */
DECLARE_OPENDAQ_INTERFACE(ICredentialProvider, IBaseObject)
{
    /*!
     * @brief Gets the description of the credential provider, for the user.
     * @param[out] description The description.
     */
    virtual ErrCode INTERFACE_FUNC getDescription(IString** description) = 0;

    // [templateType(credentials, IString, IString)]
    /*!
     * @brief Gets the credential for the authentication method of the request.
     * @param request The credential request.
     * @param[out] credentials The field values, keyed by field ID (see `ICredentialField::getId`). Null when the provider has none.
     */
    virtual ErrCode INTERFACE_FUNC requestCredentials(ICredentialRequest* request, IDict** credentials) = 0;

    /*!
     * @brief Gets whether the provider may be asked for credentials while a server handles a call of a remote client.
     * @param[out] supported True when the provider may be asked.
     *
     * An interactive provider should return false, as usually no user is at the server to answer its prompt.
     *
     * The setting applies to everything that the remote call does: adding a device, loading a setup, connecting a streaming, or calling
     * a function or property callback that does one of these. It also applies to the streaming of a device that a remote client
     * added, even when the streaming connects later.
     *
     * When the provider returns false and the config supplies no credentials:
     *   - `addDevice` fails with `OPENDAQ_ERR_CREDENTIALS_REQUIRED`, and `addDevices` reports that code for the device.
     *   - Loading a setup skips the device and logs a warning.
     *   - A device whose streaming needs credentials is added without that streaming.
     */
    virtual ErrCode INTERFACE_FUNC getRemoteAddSupported(Bool* supported) = 0;
};

/*!
 * @brief Creates a credential provider that prompts the user on the command line. Supports every `CredentialFieldKind`.
 *
 * It is not asked during a call of a remote client (see `ICredentialProvider::getRemoteAddSupported`).
 */
OPENDAQ_DECLARE_CLASS_FACTORY_WITH_INTERFACE(LIBRARY_FACTORY, CmdLineCredentialProvider, ICredentialProvider)

/*!
 * @brief Creates a credential provider that forwards every call to a function.
 * @param function The function to call.
 *
 * The function takes the name of the called method and a dictionary of its inputs, and returns a dictionary of its outputs:
 *   - `"getDescription"`: no inputs; returns `{"Description": <string>}`.
 *   - `"requestCredentials"`: `{"Request": <ICredentialRequest>}`; returns `{"Credentials": <dict of field id to value>}`.
 *   - `"getRemoteAddSupported"`: no inputs; returns `{"Supported": <bool>}`, false when missing.
 */
// [interfaceLibrary(IFunction, "coretypes")]
OPENDAQ_DECLARE_CLASS_FACTORY_WITH_INTERFACE(LIBRARY_FACTORY, FunctionCredentialProvider, ICredentialProvider, IFunction*, function)

END_NAMESPACE_OPENDAQ
