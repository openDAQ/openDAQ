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
#include <opendaq/add_streaming_config_ptr.h>
#include <opendaq/add_streaming_config_private.h>
#include <opendaq/authentication_config_ptr.h>
#include <opendaq/streaming_type_ptr.h>
#include <opendaq/server_capability_ptr.h>
#include <coreobjects/property_object_impl.h>

BEGIN_NAMESPACE_OPENDAQ

class AddStreamingConfigImpl : public GenericPropertyObjectImpl<IPropertyObject, IAddStreamingConfig, IAddStreamingConfigPrivate>
{
    class Partial
    {
        Partial()
        {
        }
        friend class AddStreamingConfigImpl;
    };

public:
    using Super = GenericPropertyObjectImpl<IPropertyObject, IAddStreamingConfig, IAddStreamingConfigPrivate>;

    explicit AddStreamingConfigImpl(const StreamingTypePtr& streamingType,
                                    const ListPtr<IServerCapability>& capabilities = nullptr,
                                    const StringPtr& connectionString = nullptr);
    AddStreamingConfigImpl(const StreamingTypePtr& streamingType, const ListPtr<IServerCapability>& capabilities, Int addressPort);
    AddStreamingConfigImpl(const StreamingTypePtr& streamingType, Partial);

    ErrCode INTERFACE_FUNC getStreamingType(IStreamingType** type) override;
    ErrCode INTERFACE_FUNC getConnectionString(IString** connectionString) override;
    ErrCode INTERFACE_FUNC getTypeConfig(IPropertyObject** config) override;
    ErrCode INTERFACE_FUNC getAuthenticationConfig(IAuthenticationConfig** config) override;
    ErrCode INTERFACE_FUNC getTransportConfig(IAddTransportConfig** config) override;

    ErrCode INTERFACE_FUNC bind(IDict* streamingTypes, IList* capabilities, IAddStreamingConfig** bound) override;
    ErrCode INTERFACE_FUNC setConnectionString(IString* connectionString) override;

    ErrCode INTERFACE_FUNC clone(IPropertyObject** cloned) override;

    ErrCode INTERFACE_FUNC updateInternal(ISerializedObject* obj, IBaseObject* context) override;

    ErrCode INTERFACE_FUNC getSerializeId(ConstCharPtr* id) const override;

    // Resets the deprecated `Username` and `Password` of a type config whose authentication config has the
    // `UserNamePassword` method, as the credential of such a type is supplied through the authentication config.
    static void ClearLegacyCredentials(const PropertyObjectPtr& typeConfig, const AuthenticationConfigPtr& authenticationConfig);

    static ConstCharPtr SerializeId();
    static ErrCode Deserialize(ISerializedObject* serialized, IBaseObject* context, IFunction* factoryCallback, IBaseObject** obj);

protected:
    ErrCode serializeCustomValues(ISerializer* serializer, bool forUpdate) override;
    ErrCode serializePropertyValue(const StringPtr& name,
                                   const ObjectPtr<IBaseObject>& value,
                                   ISerializer* serializer,
                                   bool forUpdate) override;

private:
    StreamingTypePtr streamingType;
};

END_NAMESPACE_OPENDAQ
