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
#include <opendaq/credential_field_ptr.h>
#include <coretypes/dictobject_factory.h>

BEGIN_NAMESPACE_OPENDAQ

/*!
 * @brief Creates a credential field.
 * @param id The ID of the field, which is its key in the credential dictionary, e.g. "UserName".
 * @param kind How the value of the field is entered and shown.
 * @param name The name of the field to show to the user, e.g. "User name".
 * @param required Whether the field must have a non-empty value. True by default.
 * @param metadata Hints for entering the value (see `ICredentialField::getMetadata`). Empty by default.
 * @throws InvalidParameterException if `id`, `name`, or `metadata` is unassigned.
 */
inline CredentialFieldPtr CredentialField(const StringPtr& id,
                                          CredentialFieldKind kind,
                                          const StringPtr& name,
                                          Bool required = True,
                                          const DictPtr<IString, IString>& metadata = Dict<IString, IString>())
{
    CredentialFieldPtr obj(CredentialField_Create(id, kind, name, required, metadata));
    return obj;
}

END_NAMESPACE_OPENDAQ
