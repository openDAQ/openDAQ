#include <opendaq/add_transport_config_impl.h>
#include <opendaq/add_transport_config_private_ptr.h>
#include <opendaq/container_utils.h>
#include <opendaq/transport_option_factory.h>
#include <opendaq/transport_option_impl.h>
#include <coreobjects/eval_value_factory.h>
#include <coreobjects/property_factory.h>

BEGIN_NAMESPACE_OPENDAQ

namespace add_transport_config
{
static const char* TransportOption = "TransportOption";
static const char* Port = "Port";
static const char* UsedTransportPort = "UsedTransportPort";
static const char* PropValuesKey = "propValues";

static constexpr const char* UnsetTransportOption = "";
static constexpr Int UnsetPort = -1;
// The port of a transport option that has none
static constexpr Int NoPort = -1;
static constexpr Int MaxPort = 65535;

static TransportOptionPtr findAtPort(const DictPtr<IString, ITransportOption>& options, Int port)
{
    for (const auto& [_, option] : options)
        if (option.getPort() == port)
            return option;

    return nullptr;
}

// The type's options that the capability lists, in its order and at its ports.
// Empty when the connection string names a port that the capability doesn't list.
static DictPtr<IString, ITransportOption> advertisedOptions(const DictPtr<IString, ITransportOption>& typeOptions,
                                                            const ServerCapabilityPtr& capability,
                                                            Int addressPort)
{
    auto advertised = Dict<IString, ITransportOption>();
    if (!capability.assigned())
        return advertised;

    const auto capabilityOptions = capability.getAvailableTransportOptions();
    if (addressPort != UnsetPort && !findAtPort(capabilityOptions, addressPort).assigned())
        return advertised;

    for (const auto& [id, option] : capabilityOptions)
        if (typeOptions.hasKey(id))
            advertised.set(id, TransportOptionBuilderCopy(typeOptions.get(id)).setPort(option.getPort()).build());
    return advertised;
}

static TransportOptionPtr resolveOption(const DictPtr<IString, ITransportOption>& typeOptions,
                                        const ServerCapabilityPtr& capability,
                                        Int addressPort,
                                        const StringPtr& explicitOption = nullptr,
                                        Int explicitPort = UnsetPort)
{
    auto options = advertisedOptions(typeOptions, capability, addressPort);
    if (options.getCount() == 0)
    {
        const auto first = firstValue(typeOptions);
        Int port = addressPort;
        if (port == UnsetPort && capability.assigned() && capability.getAvailableTransportOptions().getCount() == 0)
            port = capability.getPort();

        if (port != UnsetPort && first.getPort() == NoPort)
        {
            DAQ_THROW_EXCEPTION(InvalidParameterException,
                                R"(Transport option "{}" has no port, but port {} is given)",
                                first.getId(),
                                port);
        }
        options.set(first.getId(), (port == UnsetPort) ? first : TransportOptionBuilderCopy(first).setPort(port).build());
    }

    TransportOptionPtr option;
    if (explicitOption.assigned())
        option = options.hasKey(explicitOption) ? options.get(explicitOption) : typeOptions.get(explicitOption);
    else if (addressPort != UnsetPort)
        option = findAtPort(options, addressPort);
    if (!option.assigned())
        option = firstValue(options);

    return (explicitPort == UnsetPort) ? option : TransportOptionBuilderCopy(option).setPort(explicitPort).build();
}
}

AddTransportConfigImpl::AddTransportConfigImpl(const DictPtr<IString, ITransportOption>& transportOptions)
    : AddTransportConfigImpl(Partial())
{
    if (!transportOptions.assigned() || transportOptions.getCount() == 0)
    {
        DAQ_THROW_EXCEPTION(InvalidParameterException, "An add transport config needs at least one transport option");
    }

    checkKeyedByIds<ITransportOption>(transportOptions);

    const auto container = nested_transport_options::create(transportOptions);
    container.freeze();
    const auto ids = EvalValue(fmt::format("%{}:PropertyNames", nested_transport_options::AvailableTransportOptions));

    Super::addProperty(StringPropertyBuilder(add_transport_config::TransportOption, add_transport_config::UnsetTransportOption)
                           .setSelectionValues(ids)
                           .build());
    Super::addProperty(IntPropertyBuilder(add_transport_config::Port, add_transport_config::UnsetPort)
                           .setMinValue(add_transport_config::UnsetPort)
                           .setMaxValue(add_transport_config::MaxPort)
                           .setVisible(EvalValue(fmt::format("${} >= 0", add_transport_config::Port)))
                           .build());
    Super::addProperty(ObjectPropertyBuilder(nested_transport_options::AvailableTransportOptions, container).setReadOnly(true).build());
    // The port the last add with discovery connected at, used for the option when the device isn't discovered
    Super::addProperty(IntPropertyBuilder(add_transport_config::UsedTransportPort, add_transport_config::UnsetPort)
                           .setVisible(false)
                           .setReadOnly(true)
                           .build());
    addEventHandlers();
}

AddTransportConfigImpl::AddTransportConfigImpl(Partial)
    : Super()
{
}

ErrCode AddTransportConfigImpl::getAvailableTransportOptions(IDict** transportOptions)
{
    OPENDAQ_PARAM_NOT_NULL(transportOptions);

    return daqTry([&]
    {
        auto options = nested_transport_options::get(objPtr);
        options.freeze();
        *transportOptions = options.detach();
    });
}

ErrCode AddTransportConfigImpl::setTransportOption(IString* id)
{
    if (id == nullptr || StringPtr::Borrow(id).getLength() == 0)
        return Super::clearPropertyValue(String(add_transport_config::TransportOption));

    return Super::setPropertyValue(String(add_transport_config::TransportOption), id);
}

ErrCode AddTransportConfigImpl::getTransportOption(ITransportOption** transportOption)
{
    OPENDAQ_PARAM_NOT_NULL(transportOption);

    return daqTry([&]
    {
        const PropertyObjectPtr container = objPtr.getPropertyValue(nested_transport_options::AvailableTransportOptions);
        const StringPtr id = objPtr.getPropertyValue(add_transport_config::TransportOption);
        *transportOption = container.getPropertyValue(id).asPtr<ITransportOption>().detach();
    });
}

ErrCode AddTransportConfigImpl::setPort(Int port)
{
    if (port == add_transport_config::UnsetPort)
        return Super::clearPropertyValue(String(add_transport_config::Port));

    if (port < 0 || port > add_transport_config::MaxPort)
        return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_INVALIDPARAMETER,
                                   fmt::format("Port {} is neither -1 nor between 0 and {}", port, add_transport_config::MaxPort));

    return Super::setPropertyValue(String(add_transport_config::Port), Integer(port));
}

ErrCode AddTransportConfigImpl::getPort(Int* port)
{
    OPENDAQ_PARAM_NOT_NULL(port);

    return daqTry([&] { *port = objPtr.getPropertyValue(add_transport_config::Port); });
}

ErrCode AddTransportConfigImpl::resolve(IServerCapability* capability, Int addressPort, ITransportOption** resolved)
{
    OPENDAQ_PARAM_NOT_NULL(resolved);

    return daqTry([&]
    {
        auto lock = getRecursiveConfigLock2();
        // The stored values, as the getters also return implicit ones
        BaseObjectPtr option;
        checkErrorInfoExcept(readLocalValue(add_transport_config::TransportOption, option), OPENDAQ_ERR_NOTFOUND);
        BaseObjectPtr port;
        checkErrorInfoExcept(readLocalValue(add_transport_config::Port, port), OPENDAQ_ERR_NOTFOUND);

        const StringPtr explicitOption = option.assigned() ? option.asPtr<IString, StringPtr>() : nullptr;
        const Int explicitPort = port.assigned() ? static_cast<Int>(port) : add_transport_config::UnsetPort;

        BaseObjectPtr usedPort;
        checkErrorInfoExcept(readLocalValue(add_transport_config::UsedTransportPort, usedPort), OPENDAQ_ERR_NOTFOUND);

        const auto options = nested_transport_options::get(objPtr);
        const auto server = ServerCapabilityPtr::Borrow(capability);
        // Without discovery, connect at the saved port, but only if the connection string still has that port (`addressPort`)
        const bool fallback = !server.assigned() && explicitPort == add_transport_config::UnsetPort && usedPort.assigned() &&
                              addressPort != add_transport_config::UnsetPort && static_cast<Int>(usedPort) == addressPort;
        auto connected =
            add_transport_config::resolveOption(options, server, addressPort, explicitOption, fallback ? addressPort : explicitPort);

        // With discovery, the option is kept for later adds and the port is saved for adds without discovery
        if (server.assigned() && add_transport_config::advertisedOptions(options, server, addressPort).getCount() > 0)
        {
            if (!explicitOption.assigned())
                checkErrorInfo(setTransportOption(connected.getId()));
            checkErrorInfo(Super::setProtectedPropertyValue(String(add_transport_config::UsedTransportPort), Integer(connected.getPort())));
        }
        else if (server.assigned())
            checkErrorInfo(Super::clearProtectedPropertyValue(String(add_transport_config::UsedTransportPort)));

        *resolved = connected.detach();
    });
}

ErrCode AddTransportConfigImpl::getPortExplicit(Bool* portExplicit)
{
    OPENDAQ_PARAM_NOT_NULL(portExplicit);

    return daqTry([&]
    {
        auto lock = getRecursiveConfigLock2();
        BaseObjectPtr port;
        checkErrorInfoExcept(readLocalValue(add_transport_config::Port, port), OPENDAQ_ERR_NOTFOUND);
        // Writing -1 to the property stores it, but still means an implicit port
        *portExplicit = port.assigned() && static_cast<Int>(port) != add_transport_config::UnsetPort;
    });
}

ErrCode AddTransportConfigImpl::clone(IPropertyObject** cloned)
{
    OPENDAQ_PARAM_NOT_NULL(cloned);

    return daqTry([&]
    {
        auto lock = getRecursiveConfigLock2();
        auto obj = createWithImplementation<IPropertyObject, AddTransportConfigImpl>(Partial());
        dynamic_cast<AddTransportConfigImpl*>(obj.getObject())->configureClonedMembers(getCloneParameters());
        obj.getPropertyValue(nested_transport_options::AvailableTransportOptions).freeze();
        *cloned = obj.detach();
    });
}

ErrCode AddTransportConfigImpl::serializePropertyValue(const StringPtr& name,
                                                       const ObjectPtr<IBaseObject>& value,
                                                       ISerializer* serializer,
                                                       bool forUpdate)
{
    if (forUpdate && name == nested_transport_options::AvailableTransportOptions)
        return OPENDAQ_SUCCESS;
    if (forUpdate && name == add_transport_config::Port && value == add_transport_config::UnsetPort)
        return OPENDAQ_SUCCESS;

    return Super::serializePropertyValue(name, value, serializer, forUpdate);
}

ErrCode AddTransportConfigImpl::getSerializeId(ConstCharPtr* id) const
{
    OPENDAQ_PARAM_NOT_NULL(id);

    *id = SerializeId();
    return OPENDAQ_SUCCESS;
}

ConstCharPtr AddTransportConfigImpl::SerializeId()
{
    return "AddTransportConfig";
}

ErrCode AddTransportConfigImpl::Deserialize(ISerializedObject* serialized,
                                            IBaseObject* context,
                                            IFunction* factoryCallback,
                                            IBaseObject** obj)
{
    OPENDAQ_PARAM_NOT_NULL(serialized);
    OPENDAQ_PARAM_NOT_NULL(obj);

    return daqTry([&]
    {
        const auto createConfig = [](const SerializedObjectPtr&, const BaseObjectPtr&, const StringPtr&)
        {
            return createWithImplementation<IAddTransportConfig, AddTransportConfigImpl>(Partial());
        };

        auto config = Super::DeserializePropertyObject(serialized, context, factoryCallback, createConfig);
        dynamic_cast<AddTransportConfigImpl*>(config.getObject())->addEventHandlers();
        *obj = config.detach();
    });
}

AddTransportConfigPtr AddTransportConfigImpl::Create(const DictPtr<IString, ITransportOption>& typeOptions,
                                                     const ServerCapabilityPtr& capability,
                                                     Int addressPort)
{
    if (!typeOptions.assigned() || typeOptions.getCount() == 0)
        return nullptr;

    auto options = add_transport_config::advertisedOptions(typeOptions, capability, addressPort);
    if (options.getCount() == 0)
    {
        for (const auto& [id, option] : typeOptions)
            options.set(id, option);
        const auto first = add_transport_config::resolveOption(typeOptions, capability, addressPort);
        options.set(first.getId(), first);
    }
    return createWithImplementation<IAddTransportConfig, AddTransportConfigImpl>(options);
}

void AddTransportConfigImpl::addEventHandlers()
{
    objPtr.getOnPropertyValueRead(add_transport_config::TransportOption) +=
        [](const PropertyObjectPtr& sender, const PropertyValueEventArgsPtr& args)
    {
        if (args.getValue() == add_transport_config::UnsetTransportOption)
            args.setValue(nested_transport_options::get(sender).getKeyList().getItemAt(0));
    };

    objPtr.getOnPropertyValueRead(add_transport_config::Port) += [](const PropertyObjectPtr& sender, const PropertyValueEventArgsPtr& args)
    {
        if (args.getValue() == add_transport_config::UnsetPort)
            args.setValue(sender.asPtr<IAddTransportConfig>().getTransportOption().getPort());
    };

    // Setting a port also makes the option explicit. Fails when the option has no port.
    objPtr.getOnPropertyValueWrite(add_transport_config::Port) += [](const PropertyObjectPtr& sender, const PropertyValueEventArgsPtr& args)
    {
        if (args.getValue() == add_transport_config::UnsetPort)
            return;

        const auto option = sender.asPtr<IAddTransportConfig>().getTransportOption();
        if (option.getPort() == add_transport_config::NoPort)
        {
            DAQ_THROW_EXCEPTION(InvalidStateException, R"(Transport option "{}" has no port to set)", option.getId());
        }
        sender.setPropertyValue(add_transport_config::TransportOption, option.getId());
    };

    objPtr.getOnPropertyValueWrite(add_transport_config::TransportOption) +=
        [](const PropertyObjectPtr& sender, const PropertyValueEventArgsPtr& args)
    {
        const auto hasPort = [&]
        {
            const StringPtr id = args.getValue();
            return nested_transport_options::get(sender).get(id).getPort() != add_transport_config::NoPort;
        };

        if (args.getPropertyEventType() == PropertyEventType::Clear || !hasPort())
            sender.clearPropertyValue(add_transport_config::Port);
        // The saved port belongs to the option it was saved with
        sender.asPtr<IPropertyObjectProtected>().clearProtectedPropertyValue(add_transport_config::UsedTransportPort);
    };
}

OPENDAQ_REGISTER_DESERIALIZE_FACTORY(AddTransportConfigImpl)

namespace nested_transport_config
{
void add(const PropertyObjectPtr& owner,
         const ComponentTypePtr& type,
         const ServerCapabilityPtr& capability,
         Int addressPort,
         const StringPtr& propertyName)
{
    if (const auto config = AddTransportConfigImpl::Create(type.getAvailableTransportOptions(), capability, addressPort); config.assigned())
        owner.addProperty(ObjectProperty(propertyName, config));
}

ErrCode get(const PropertyObjectPtr& owner, IAddTransportConfig** config, const StringPtr& propertyName)
{
    OPENDAQ_PARAM_NOT_NULL(config);

    return daqTry([&]
    {
        *config = owner.hasProperty(propertyName) ? owner.getPropertyValue(propertyName).asPtr<IAddTransportConfig>().detach() : nullptr;
    });
}

ErrCode checkSavedOption(ISerializedObject* nestingSaved,
                         const PropertyObjectPtr& owner,
                         const ComponentTypePtr& type,
                         const StringPtr& propertyName)
{
    OPENDAQ_PARAM_NOT_NULL(nestingSaved);

    return daqTry([&]
    {
        if (owner.isFrozen())
            return;

        auto values = SerializedObjectPtr::Borrow(nestingSaved);
        for (const auto& key : List<IString>(add_transport_config::PropValuesKey, propertyName, add_transport_config::PropValuesKey))
        {
            if (!values.hasKey(key))
                return;
            values = values.readSerializedObject(key);
        }

        if (!values.hasKey(add_transport_config::TransportOption))
            return;

        const StringPtr id = values.readString(add_transport_config::TransportOption);
        AddTransportConfigPtr config;
        checkErrorInfo(get(owner, &config, propertyName));
        const auto options = config.assigned() ? config.getAvailableTransportOptions() : Dict<IString, ITransportOption>();
        if (options.hasKey(id))
            return;

        std::string supported;
        for (const auto& optionId : options.getKeyList())
            supported += (supported.empty() ? "" : ", ") + optionId.toStdString();

        DAQ_THROW_EXCEPTION(NotFoundException,
                            R"(Saved transport option "{}" is not supported by type "{}" (supported: {}))",
                            id,
                            type.getId(),
                            supported.empty() ? "none" : supported);
    });
}
}

END_NAMESPACE_OPENDAQ
