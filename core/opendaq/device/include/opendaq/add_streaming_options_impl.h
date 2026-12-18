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
#include <opendaq/add_streaming_options_ptr.h>
#include <opendaq/add_streaming_config_ptr.h>
#include <opendaq/streaming_type_ptr.h>
#include <opendaq/server_capability_ptr.h>
#include <opendaq/streaming_type_utils.h>
#include <opendaq/add_device_config_impl.h>
#include <coreobjects/property_object_impl.h>

BEGIN_NAMESPACE_OPENDAQ

class AddStreamingOptionsImpl : public GenericPropertyObjectImpl<IAddStreamingOptions>
{
    class Partial
    {
        Partial()
        {
        }
        friend class AddStreamingOptionsImpl;
    };

public:
    using Super = GenericPropertyObjectImpl<IAddStreamingOptions>;

    static constexpr StreamingTopology DefaultStreamingTopology = StreamingTopology::MinConnections;

    explicit AddStreamingOptionsImpl(const DictPtr<IString, IStreamingType>& streamingTypes,
                                     const ListPtr<IServerCapability>& capabilities = nullptr,
                                     const DeviceTypePtr& deviceType = nullptr,
                                     Int settingsVersion = AddDeviceConfigImpl::CurrentSettingsVersion);
    explicit AddStreamingOptionsImpl(Partial);

    ErrCode INTERFACE_FUNC getAvailableStreamingConfigs(IDict** configs) override;
    ErrCode INTERFACE_FUNC getStreamingType(IString** typeId) override;
    ErrCode INTERFACE_FUNC setStreamingType(IString* typeId) override;
    ErrCode INTERFACE_FUNC getStreamingConfig(IAddStreamingConfig** config) override;
    ErrCode INTERFACE_FUNC getStreamingTopology(StreamingTopology* topology) override;
    ErrCode INTERFACE_FUNC setStreamingTopology(StreamingTopology topology) override;
    ErrCode INTERFACE_FUNC getNestedStreamingReuse(NestedStreamingReuse* reuse) override;
    ErrCode INTERFACE_FUNC setNestedStreamingReuse(NestedStreamingReuse reuse) override;
    ErrCode INTERFACE_FUNC getNestedStreamingFallback(Bool* fallback) override;
    ErrCode INTERFACE_FUNC setNestedStreamingFallback(Bool fallback) override;

    ErrCode INTERFACE_FUNC clone(IPropertyObject** cloned) override;

    // IInspectable
    ErrCode INTERFACE_FUNC getInterfaceIds(SizeT* idCount, IntfID** ids) override
    {
        return Super::getNestableInterfaceIds(idCount, ids);
    }

    // The base update fails on a saved streaming type that is not selectable and skips the values after it.
    // This one selects no streaming type instead and applies the rest.
    ErrCode INTERFACE_FUNC updateInternal(ISerializedObject* obj, IBaseObject* context) override;

    ErrCode INTERFACE_FUNC getSerializeId(ConstCharPtr* id) const override;

    static ConstCharPtr SerializeId();
    static ErrCode Deserialize(ISerializedObject* serialized, IBaseObject* context, IFunction* factoryCallback, IBaseObject** obj);
    static StringPtr SavedStreamingType(const SerializedObjectPtr& saved);

protected:
    ErrCode serializePropertyValue(const StringPtr& name,
                                   const ObjectPtr<IBaseObject>& value,
                                   ISerializer* serializer,
                                   bool forUpdate) override;

private:
    static constexpr const char* DefaultStreamingType = streaming_selection::Auto;

    ListPtr<IString> offeredTypeIds(bool withConfig = false);
    bool isSelectable(const StringPtr& typeId);
    bool hasNestedSettings();
    Bool legacyNestedStreamingFallback();
    AddStreamingConfigPtr getConfig(const StringPtr& typeId);
};

END_NAMESPACE_OPENDAQ
