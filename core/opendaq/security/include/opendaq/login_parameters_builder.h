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
#include <opendaq/login_parameters.h>

BEGIN_NAMESPACE_OPENDAQ

/*#
 * [interfaceLibrary(IAuthenticationMethod, "opendaq")]
 * [interfaceSmartPtr(IAuthenticationMethod, AuthenticationMethodPtr, "<opendaq/authentication_method_ptr.h>")]
 */

/*!
 * @brief Builds the login parameters that a module connects with.
 */
DECLARE_OPENDAQ_INTERFACE(ILoginParametersBuilder, IBaseObject)
{
    /*!
     * @brief Builds the login parameters from the set values.
     * @param[out] parameters The login parameters.
     * @retval OPENDAQ_ERR_INVALIDPARAMETER when no authentication method is set, or a required field has no value.
     */
    virtual ErrCode INTERFACE_FUNC build(ILoginParameters** parameters) = 0;

    /*!
     * @brief Sets the credentials for the authentication method. Empty by default.
     * @param credentials The field values, keyed by field ID.
     */
    // [returnSelf]
    // [templateType(credentials, IString, IString)]
    virtual ErrCode INTERFACE_FUNC setCredentials(IDict* credentials) = 0;

    // [templateType(credentials, IString, IString)]
    /*!
     * @brief Gets the credentials set on the builder.
     * @param[out] credentials The field values, keyed by field ID.
     */
    virtual ErrCode INTERFACE_FUNC getCredentials(IDict** credentials) = 0;

    /*!
     * @brief Sets the authentication method that the credentials are for. Required.
     * @param method The authentication method.
     */
    // [returnSelf]
    virtual ErrCode INTERFACE_FUNC setAuthenticationMethod(IAuthenticationMethod* method) = 0;

    /*!
     * @brief Gets the authentication method that the credentials are for.
     * @param[out] method The authentication method.
     */
    virtual ErrCode INTERFACE_FUNC getAuthenticationMethod(IAuthenticationMethod** method) = 0;
};

/*!
 * @brief Creates a login parameters builder with no values set.
 */
OPENDAQ_DECLARE_CLASS_FACTORY_WITH_INTERFACE(
    LIBRARY_FACTORY, LoginParametersBuilder, ILoginParametersBuilder
)

END_NAMESPACE_OPENDAQ
