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
#include <opendaq/authentication_config.h>
#include <coreobjects/property_object_impl.h>
#include <coretypes/dictobject_factory.h>
#include <coretypes/listobject_factory.h>
#include <coretypes/serialized_object.h>
#include <opendaq/authentication_method_ptr.h>

BEGIN_NAMESPACE_OPENDAQ

class AuthenticationConfigImpl : public GenericPropertyObjectImpl<IAuthenticationConfig>
{
    class Partial
    {
        Partial()
        {
        }
        friend class AuthenticationConfigImpl;
    };

public:
    using Super = GenericPropertyObjectImpl<IAuthenticationConfig>;

    // Selects the first of the given methods
    explicit AuthenticationConfigImpl(const DictPtr<IString, IAuthenticationMethod>& authenticationMethods);
    // Creates no properties, for cloning and deserialization
    explicit AuthenticationConfigImpl(Partial);

    ErrCode INTERFACE_FUNC getAuthenticationMethod(IAuthenticationMethod** authenticationMethod) override;
    ErrCode INTERFACE_FUNC setAuthenticationMethod(IString* authenticationMethodId) override;
    ErrCode INTERFACE_FUNC getAvailableAuthenticationMethods(IDict** authenticationMethods) override;
    ErrCode INTERFACE_FUNC setSuppliedCredential(IDict* credential) override;
    ErrCode INTERFACE_FUNC getSuppliedCredential(IDict** credential) override;

    // Validate a written "SuppliedCredential", and clear it when "AuthenticationMethod" is written
    ErrCode INTERFACE_FUNC setPropertyValue(IString* propertyName, IBaseObject* value) override;
    ErrCode INTERFACE_FUNC setPropertySelectionValue(IString* propertyName, IBaseObject* value) override;
    ErrCode INTERFACE_FUNC setProtectedPropertyValue(IString* propertyName, IBaseObject* value) override;

    // The clone is an `IAuthenticationConfig` as well, also when it is cloned as a part of an add config
    ErrCode INTERFACE_FUNC clone(IPropertyObject** cloned) override;

    // IInspectable
    ErrCode INTERFACE_FUNC getInterfaceIds(SizeT* idCount, IntfID** ids) override
    {
        return Super::getNestableInterfaceIds(idCount, ids);
    }

    // Writes only the ID of the selected method, even when it is the default one
    ErrCode INTERFACE_FUNC serializeForUpdate(ISerializer* serializer) override;
    // Selects the saved method. Fails when the ID is missing or the method is not available.
    ErrCode INTERFACE_FUNC updateInternal(ISerializedObject* obj, IBaseObject* context) override;
    ErrCode INTERFACE_FUNC getSerializeId(ConstCharPtr* id) const override;
    static ConstCharPtr SerializeId();
    // Fails for the update form, as it doesn't hold the methods
    static ErrCode Deserialize(ISerializedObject* serialized, IBaseObject* context, IFunction* factoryCallback, IBaseObject** obj);

protected:
    // Never writes the "SuppliedCredential"
    ErrCode serializePropertyValue(const StringPtr& name,
                                   const ObjectPtr<IBaseObject>& value,
                                   ISerializer* serializer,
                                   bool forUpdate) override;

private:
    // Clears "SuppliedCredential" when "AuthenticationMethod" was written
    ErrCode onPropertyValueChanged(const StringPtr& name);
    ListPtr<IString> authenticationMethodIds();
    AuthenticationMethodPtr onGetAuthenticationMethod();
    DictPtr<IString, IAuthenticationMethod> onGetAvailableAuthenticationMethods();
};

END_NAMESPACE_OPENDAQ
