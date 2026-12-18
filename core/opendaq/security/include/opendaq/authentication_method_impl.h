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
#include <opendaq/authentication_method.h>
#include <opendaq/authentication_method_internal.h>
#include <opendaq/credential_field_ptr.h>
#include <coreobjects/property_object_impl.h>
#include <coretypes/dictobject_factory.h>
#include <coretypes/serialized_object.h>

BEGIN_NAMESPACE_OPENDAQ

// An immutable property object: its properties are read-only and the object is frozen once created.
// The credential fields are the children of the nested "Fields" object, in declaration order, named by their ids.
class AuthenticationMethodImpl final : public GenericPropertyObjectImpl<IAuthenticationMethod, IAuthenticationMethodInternal>
{
    class Partial
    {
        Partial()
        {
        }
        friend class AuthenticationMethodImpl;
    };

public:
    using Super = GenericPropertyObjectImpl<IAuthenticationMethod, IAuthenticationMethodInternal>;

    AuthenticationMethodImpl(const StringPtr& id, const DictPtr<IString, ICredentialField>& fields, const StringPtr& description);
    // Creates the properties only, with no values set and not frozen - for deserialization
    explicit AuthenticationMethodImpl(Partial);

    ErrCode INTERFACE_FUNC getId(IString** id) override;
    ErrCode INTERFACE_FUNC getFields(IDict** fields) override;
    ErrCode INTERFACE_FUNC getDescription(IString** description) override;

    ErrCode INTERFACE_FUNC clone(IPropertyObject** cloned) override;

    // IInspectable
    ErrCode INTERFACE_FUNC getInterfaceIds(SizeT* idCount, IntfID** ids) override
    {
        return Super::getNestableInterfaceIds(idCount, ids);
    }

    ErrCode INTERFACE_FUNC getSerializeId(ConstCharPtr* id) const override;
    static ConstCharPtr SerializeId();
    static ErrCode Deserialize(ISerializedObject* serialized, IBaseObject* context, IFunction* factoryCallback, IBaseObject** obj);

    // IAuthenticationMethodInternal
    ErrCode INTERFACE_FUNC acceptsCredentials(IDict* credentials, Bool* accepts) override;

private:
    void initProperties();
    DictPtr<IString, ICredentialField> onGetFields();
};

END_NAMESPACE_OPENDAQ
