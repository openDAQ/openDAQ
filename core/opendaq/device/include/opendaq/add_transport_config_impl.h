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

class PUBLIC_EXPORT AddTransportConfigImpl : public GenericPropertyObjectImpl<IPropertyObject, IAddTransportConfig, IAddTransportConfigPrivate>
{
    class Partial
    {
        Partial()
        {
        }
        friend class AddTransportConfigImpl;
    };

public:
    using Super = GenericPropertyObjectImpl<IPropertyObject, IAddTransportConfig, IAddTransportConfigPrivate>;

    explicit AddTransportConfigImpl(const DictPtr<IString, ITransportOption>& transportOptions);
    explicit AddTransportConfigImpl(Partial);

    ErrCode INTERFACE_FUNC getAvailableTransportOptions(IDict** transportOptions) override;
    ErrCode INTERFACE_FUNC setTransportOption(IString* id) override;
    ErrCode INTERFACE_FUNC getTransportOption(ITransportOption** transportOption) override;
    ErrCode INTERFACE_FUNC setPort(Int port) override;
    ErrCode INTERFACE_FUNC getPort(Int* port) override;

    ErrCode INTERFACE_FUNC isPortSet(Bool* isSet) override;
    ErrCode INTERFACE_FUNC isTransportOptionSet(Bool* isSet) override;

    ErrCode INTERFACE_FUNC clone(IPropertyObject** cloned) override;

    ErrCode INTERFACE_FUNC updateInternal(ISerializedObject* obj, IBaseObject* context) override;

    ErrCode INTERFACE_FUNC getSerializeId(ConstCharPtr* id) const override;

    static ConstCharPtr SerializeId();
    static ErrCode Deserialize(ISerializedObject* serialized, IBaseObject* context, IFunction* factoryCallback, IBaseObject** obj);
    /*!
     * @brief Creates a config that lists the type's options the capability advertises.
     * @param typeOptions The transport options of the type, keyed by ID
     * @param capability The server capability that matches the type, or null
     * @param addressPort The port of the connection string that addresses the device, or -1
     *
     * A capability with transport options advertises the type's options it lists, at its ports.
     * A capability without transport options advertises the type's first option at its port, when it has one.
     * Otherwise the type's first option is advertised at the address port, when there is one.
     * The config lists the advertised options in the type's order.
     * Unless the capability has transport options, the config lists the type's other options too.
     * The config lists all of the type's options when nothing is advertised.
     * The result is null only when the type has no options.
     */
    static AddTransportConfigPtr Create(const DictPtr<IString, ITransportOption>& typeOptions,
                                        const ServerCapabilityPtr& capability = nullptr,
                                        Int addressPort = -1);
    /*!
     * @brief Creates a config as `Create` does and loads the selection of a saved form into it.
     * @param saved The saved form
     * @param typeOptions The transport options of the type, keyed by ID
     * @param capability The server capability that matches the type, or null
     * @param addressPort The port of the connection string that addresses the device, or -1
     * @throws InvalidParameterException when `saved` is not the saved form of an add transport config.
     * @throws NotFoundException when the type doesn't know the saved option.
     *
     * The saved form holds the ID of the selected option and the port only when they are explicit.
     *
     * The selection is loaded by `LoadSelection`.
     * The port is not compared with the capability's; `FollowCapabilityPort` does that on the bound config.
     */
    static AddTransportConfigPtr Bind(const SerializedObjectPtr& saved,
                                      const DictPtr<IString, ITransportOption>& typeOptions,
                                      const ServerCapabilityPtr& capability = nullptr,
                                      Int addressPort = -1);
    /*!
     * @brief Loads the selection of a saved form into a config.
     * @param saved The saved form, or null to keep the selection
     * @param config The config, or null when the type has no options
     * @param typeOptions The transport options of the type, keyed by ID
     * @throws NotFoundException when the type doesn't know the saved option.
     *
     * The saved option is loaded before the saved port.
     * A saved form without an option or a port keeps that part of the selection.
     * A saved option is selected and added to the listed options in the type's order when they don't list it.
     * `updateInternal` only resets the selection, to an implicit option and port.
     */
    static void LoadSelection(const SerializedObjectPtr& saved,
                              const AddTransportConfigPtr& config,
                              const DictPtr<IString, ITransportOption>& typeOptions);
    /*!
     * @brief Resolves an explicit port, or else the address port, that the capability advertises for a listed option.
     * @param config The config, or null when the type has no options
     * @param capability The server capability that matches the type, or null
     * @param addressPort The port of the connection string that addresses the device, or -1
     *
     * The address port is used only when the port is implicit.
     * With an implicit option, the option the port is advertised for is selected.
     * The option stays implicit when that is the first listed option.
     * An explicit port that is advertised becomes implicit.
     * An explicit port that isn't advertised is kept.
     * The options a capability advertises are those `Create` describes.
     * The port is never compared with the type's port.
     */
    static void FollowCapabilityPort(const AddTransportConfigPtr& config, const ServerCapabilityPtr& capability, Int addressPort = -1);

protected:
    ErrCode serializePropertyValue(const StringPtr& name,
                                   const ObjectPtr<IBaseObject>& value,
                                   ISerializer* serializer,
                                   bool forUpdate) override;

private:
    static DictPtr<IString, ITransportOption> advertisedOptions(const DictPtr<IString, ITransportOption>& options,
                                                                const ServerCapabilityPtr& capability,
                                                                Int addressPort);
    static DictPtr<IString, ITransportOption> listedOptions(const DictPtr<IString, ITransportOption>& typeOptions,
                                                            const ServerCapabilityPtr& capability,
                                                            Int addressPort);

    bool portSet();
    bool transportOptionSet();
    void freezeTransportOptions();
    void readUnsetOptionAsFirstListedOption();
    void readUnsetPortAsSelectedOptionPort();
};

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
PUBLIC_EXPORT ErrCode loadSelection(ISerializedObject* nestingSaved,
                                    const PropertyObjectPtr& owner,
                                    const ComponentTypePtr& type,
                                    const StringPtr& propertyName = TransportConfig);
PUBLIC_EXPORT void followCapabilityPort(const PropertyObjectPtr& owner,
                                        const ServerCapabilityPtr& capability,
                                        Int addressPort,
                                        const StringPtr& propertyName = TransportConfig);
}

END_NAMESPACE_OPENDAQ
