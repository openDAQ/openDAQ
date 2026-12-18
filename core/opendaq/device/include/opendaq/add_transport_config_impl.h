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
#include <opendaq/add_transport_config_ptr.h>
#include <opendaq/add_transport_config_private.h>
#include <opendaq/component_type_ptr.h>
#include <opendaq/server_capability_ptr.h>
#include <coreobjects/property_object_impl.h>

BEGIN_NAMESPACE_OPENDAQ

#ifdef _MSC_VER
    #pragma warning(push)
    // The base classes and their members have no dll-interface, but nothing outside of this DLL accesses them directly
    #pragma warning(disable : 4251)
    #pragma warning(disable : 4275)
#endif

class PUBLIC_EXPORT AddTransportConfigImpl : public GenericPropertyObjectImpl<IAddTransportConfig, IAddTransportConfigPrivate>
{
    class Partial
    {
        Partial()
        {
        }
        friend class AddTransportConfigImpl;
    };

public:
    using Super = GenericPropertyObjectImpl<IAddTransportConfig, IAddTransportConfigPrivate>;

    explicit AddTransportConfigImpl(const DictPtr<IString, ITransportOption>& transportOptions);
    explicit AddTransportConfigImpl(Partial);

    ErrCode INTERFACE_FUNC getAvailableTransportOptions(IDict** transportOptions) override;
    ErrCode INTERFACE_FUNC setTransportOption(IString* id) override;
    ErrCode INTERFACE_FUNC getTransportOption(ITransportOption** transportOption) override;
    ErrCode INTERFACE_FUNC setPort(Int port) override;
    ErrCode INTERFACE_FUNC getPort(Int* port) override;

    ErrCode INTERFACE_FUNC resolve(IServerCapability* capability, Int addressPort, ITransportOption** resolved) override;
    ErrCode INTERFACE_FUNC getPortExplicit(Bool* portExplicit) override;

    ErrCode INTERFACE_FUNC clone(IPropertyObject** cloned) override;

    // IInspectable
    ErrCode INTERFACE_FUNC getInterfaceIds(SizeT* idCount, IntfID** ids) override
    {
        return Super::getNestableInterfaceIds(idCount, ids);
    }

    ErrCode INTERFACE_FUNC getSerializeId(ConstCharPtr* id) const override;

    static ConstCharPtr SerializeId();
    static ErrCode Deserialize(ISerializedObject* serialized, IBaseObject* context, IFunction* factoryCallback, IBaseObject** obj);
    /*!
     * @brief Creates a config that lists the type's options the capability advertises.
     * @param typeOptions The transport options of the type, keyed by ID
     * @param capability The server capability that matches the type, or null
     * @param addressPort The port of the connection string that addresses the device, or -1
     *
     * A capability with transport options lists the type's options it advertises, at its ports and in the capability's order.
     * Otherwise the config lists all of the type's options, the first at the port `IAddTransportConfigPrivate::resolve` gives it.
     * The capability is ignored as `IAddTransportConfigPrivate::resolve` ignores it.
     * The result is null only when the type has no options.
     */
    static AddTransportConfigPtr Create(const DictPtr<IString, ITransportOption>& typeOptions,
                                        const ServerCapabilityPtr& capability = nullptr,
                                        Int addressPort = -1);

protected:
    ErrCode serializePropertyValue(const StringPtr& name,
                                   const ObjectPtr<IBaseObject>& value,
                                   ISerializer* serializer,
                                   bool forUpdate) override;

private:
    void addEventHandlers();
};

#ifdef _MSC_VER
    #pragma warning(pop)
#endif

namespace nested_transport_config
{
inline constexpr const char* TransportConfig = "TransportConfig";

PUBLIC_EXPORT void add(const PropertyObjectPtr& owner,
                       const ComponentTypePtr& type,
                       const ServerCapabilityPtr& capability,
                       Int addressPort,
                       const StringPtr& propertyName = TransportConfig);
PUBLIC_EXPORT ErrCode get(const PropertyObjectPtr& owner,
                          IAddTransportConfig** config,
                          const StringPtr& propertyName = TransportConfig);
PUBLIC_EXPORT ErrCode checkSavedOption(ISerializedObject* nestingSaved,
                                       const PropertyObjectPtr& owner,
                                       const ComponentTypePtr& type,
                                       const StringPtr& propertyName = TransportConfig);
}

END_NAMESPACE_OPENDAQ
