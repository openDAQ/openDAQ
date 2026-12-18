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
#include <coretypes/common.h>
#include <coretypes/baseobject.h>
#include <coretypes/dictobject.h>

BEGIN_NAMESPACE_OPENDAQ

// The `INTERNAL` keyword of `rtgen` in CMake generates only the C++ smart pointer, no bindings

/*!
 * @brief Core-only methods of `IAuthenticationMethod`.
 */
DECLARE_OPENDAQ_INTERFACE(IAuthenticationMethodInternal, IBaseObject)
{
    // [templateType(credentials, IString, IString)]
    /*!
     * @brief Checks whether a credential has a non-empty value for every required field of this method.
     * @param credentials The field values, keyed by field ID.
     * @param[out] accepts True when all required fields have a value. Missing optional fields are accepted.
     * @retval OPENDAQ_ERR_ARGUMENT_NULL when `credentials` is null.
     * @retval OPENDAQ_ERR_NOT_SUPPORTED when the method has no fields, so check for that first.
     */
    virtual ErrCode INTERFACE_FUNC acceptsCredentials(IDict* credentials, Bool* accepts) = 0;
};

END_NAMESPACE_OPENDAQ
