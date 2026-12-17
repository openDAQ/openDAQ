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
#include <opendaq/credential_field.h>
#include <coreobjects/property_object_impl.h>
#include <coretypes/serialized_object.h>
#include <coretypes/string_ptr.h>
#include <coretypes/dictobject_factory.h>

BEGIN_NAMESPACE_OPENDAQ

// An immutable property object: its properties are read-only and the object is frozen once created.
class CredentialFieldImpl final : public GenericPropertyObjectImpl<ICredentialField>
{
    class Partial
    {
        Partial()
        {
        }
        friend class CredentialFieldImpl;
    };

public:
    using Super = GenericPropertyObjectImpl<ICredentialField>;

    CredentialFieldImpl(IString* id, CredentialFieldKind kind, IString* name, Bool required, IDict* metadata);
    // Creates the properties only, with no values set and not frozen - for deserialization
    explicit CredentialFieldImpl(Partial);

    ErrCode INTERFACE_FUNC getId(IString** id) override;
    ErrCode INTERFACE_FUNC getKind(CredentialFieldKind* kind) override;
    ErrCode INTERFACE_FUNC getName(IString** name) override;
    ErrCode INTERFACE_FUNC getMetadata(IDict** metadata) override;
    ErrCode INTERFACE_FUNC isRequired(Bool* required) override;

    ErrCode INTERFACE_FUNC clone(IPropertyObject** cloned) override;

    // IInspectable
    ErrCode INTERFACE_FUNC getInterfaceIds(SizeT* idCount, IntfID** ids) override
    {
        return Super::getNestableInterfaceIds(idCount, ids);
    }

    // Rejects an unknown kind - the deserialization writes the saved values through it
    ErrCode INTERFACE_FUNC setProtectedPropertyValue(IString* propertyName, IBaseObject* value) override;

    ErrCode INTERFACE_FUNC getSerializeId(ConstCharPtr* id) const override;
    static ConstCharPtr SerializeId();
    static ErrCode Deserialize(ISerializedObject* serialized, IBaseObject* context, IFunction* factoryCallback, IBaseObject** obj);

private:
    void initProperties();
};

END_NAMESPACE_OPENDAQ
