#include <opendaq/add_transport_config_impl.h>
#include <opendaq/add_transport_config_private_ptr.h>
#include <opendaq/container_utils.h>
#include <opendaq/transport_option_factory.h>
#include <opendaq/transport_option_impl.h>
#include <coreobjects/eval_value_factory.h>
#include <coreobjects/property_factory.h>
#include <coreobjects/property_object_factory.h>
#include <algorithm>

BEGIN_NAMESPACE_OPENDAQ

namespace add_transport_config
{
static const char* TransportOption = "TransportOption";
static const char* Port = "Port";
static const char* PropValuesKey = "propValues";
static const char* PropertiesKey = "properties";

static constexpr const char* UnsetTransportOption = "";
static constexpr Int UnsetPort = -1;
static constexpr Int MaxPort = 65535;

static DictPtr<IString, ITransportOption> listedIn(const DictPtr<IString, ITransportOption>& options,
                                                   const DictPtr<IString, ITransportOption>& listing)
{
    auto listed = Dict<IString, ITransportOption>();
    for (const auto& id : options.getKeyList())
        if (listing.hasKey(id))
            listed.set(id, listing.get(id));
    return listed;
}

static bool hasOptions(const ServerCapabilityPtr& capability)
{
    return capability.assigned() && capability.getAvailableTransportOptions().getCount() > 0;
}
}

AddTransportConfigImpl::AddTransportConfigImpl(const DictPtr<IString, ITransportOption>& transportOptions)
    : AddTransportConfigImpl(Partial())
{
    if (!transportOptions.assigned() || transportOptions.getCount() == 0)
        DAQ_THROW_EXCEPTION(InvalidParameterException, "An add transport config needs at least one transport option");

    checkKeyedByIds<ITransportOption>(transportOptions);

    const auto container = nested_transport_options::create(transportOptions);
    const auto ids = EvalValue(fmt::format("%{}:PropertyNames", nested_transport_options::AvailableTransportOptions));

    Super::addProperty(StringPropertyBuilder(add_transport_config::TransportOption, add_transport_config::UnsetTransportOption)
                           .setSelectionValues(ids)
                           .build());
    Super::addProperty(IntPropertyBuilder(add_transport_config::Port, add_transport_config::UnsetPort)
                           .setMinValue(add_transport_config::UnsetPort)
                           .setMaxValue(add_transport_config::MaxPort)
                           .build());
    Super::addProperty(ObjectPropertyBuilder(nested_transport_options::AvailableTransportOptions, container).setReadOnly(true).build());
    freezeTransportOptions();
    readUnsetOptionAsFirstListedOption();
    readUnsetPortAsSelectedOptionPort();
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
    if (id == nullptr)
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

ErrCode AddTransportConfigImpl::isPortSet(Bool* isSet)
{
    OPENDAQ_PARAM_NOT_NULL(isSet);

    auto lock = getRecursiveConfigLock2();
    *isSet = portSet();
    return OPENDAQ_SUCCESS;
}

ErrCode AddTransportConfigImpl::isTransportOptionSet(Bool* isSet)
{
    OPENDAQ_PARAM_NOT_NULL(isSet);

    auto lock = getRecursiveConfigLock2();
    *isSet = transportOptionSet();
    return OPENDAQ_SUCCESS;
}

ErrCode AddTransportConfigImpl::clone(IPropertyObject** cloned)
{
    OPENDAQ_PARAM_NOT_NULL(cloned);

    return daqTry([&]
    {
        auto lock = getRecursiveConfigLock2();
        auto obj = createWithImplementation<IPropertyObject, AddTransportConfigImpl>(Partial());
        const auto impl = dynamic_cast<AddTransportConfigImpl*>(obj.getObject());
        impl->configureClonedMembers(getCloneParameters());
        impl->freezeTransportOptions();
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

    return Super::serializePropertyValue(name, value, serializer, forUpdate);
}

ErrCode AddTransportConfigImpl::updateInternal(ISerializedObject* obj, IBaseObject* /*context*/)
{
    OPENDAQ_PARAM_NOT_NULL(obj);

    Bool frozen;
    OPENDAQ_RETURN_IF_FAILED(isFrozen(&frozen));
    if (frozen)
        return OPENDAQ_IGNORED;

    auto lock = getRecursiveConfigLock2();
    OPENDAQ_RETURN_IF_FAILED(Super::clearPropertyValue(String(add_transport_config::Port)));
    OPENDAQ_RETURN_IF_FAILED(Super::clearPropertyValue(String(add_transport_config::TransportOption)));
    return OPENDAQ_SUCCESS;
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
        const auto impl = dynamic_cast<AddTransportConfigImpl*>(config.getObject());
        impl->freezeTransportOptions();
        impl->readUnsetOptionAsFirstListedOption();
        impl->readUnsetPortAsSelectedOptionPort();
        *obj = config.detach();
    });
}

AddTransportConfigPtr AddTransportConfigImpl::Create(const DictPtr<IString, ITransportOption>& typeOptions,
                                                     const ServerCapabilityPtr& capability,
                                                     Int addressPort)
{
    const auto options = listedOptions(typeOptions, capability, addressPort);
    return (options.getCount() > 0) ? createWithImplementation<IAddTransportConfig, AddTransportConfigImpl>(options) : nullptr;
}

AddTransportConfigPtr AddTransportConfigImpl::Bind(const SerializedObjectPtr& saved,
                                                   const DictPtr<IString, ITransportOption>& typeOptions,
                                                   const ServerCapabilityPtr& capability,
                                                   Int addressPort)
{
    if (!saved.hasKey("__type") || saved.readString("__type") != SerializeId())
        DAQ_THROW_EXCEPTION(InvalidParameterException, "The saved form is not an add transport config");
    if (saved.hasKey(add_transport_config::PropertiesKey))
        DAQ_THROW_EXCEPTION(InvalidParameterException, "Only a saved form can be bound, not a full serialized one");

    auto config = Create(typeOptions, capability, addressPort);
    LoadSelection(saved, config, typeOptions);
    return config;
}

void AddTransportConfigImpl::LoadSelection(const SerializedObjectPtr& saved,
                                           const AddTransportConfigPtr& config,
                                           const DictPtr<IString, ITransportOption>& typeOptions)
{
    if (!saved.assigned() || !saved.hasKey(add_transport_config::PropValuesKey))
        return;

    const auto values = saved.readSerializedObject(add_transport_config::PropValuesKey);
    if (values.hasKey(add_transport_config::TransportOption))
    {
        const StringPtr id = values.readString(add_transport_config::TransportOption);
        if (!typeOptions.assigned() || !typeOptions.hasKey(id))
        {
            DAQ_THROW_EXCEPTION(NotFoundException, R"(Transport option "{}" is unknown)", id);
        }

        const auto options = config.getAvailableTransportOptions();
        if (!options.hasKey(id))
        {
            auto withSaved = Dict<IString, ITransportOption>();
            for (const auto& [typeId, typeOption] : typeOptions)
            {
                if (options.hasKey(typeId))
                    withSaved.set(typeId, options.get(typeId));
                else if (typeId == id)
                    withSaved.set(typeId, typeOption);
            }

            config.asPtr<IPropertyObjectProtected>().setProtectedPropertyValue(nested_transport_options::AvailableTransportOptions,
                                                                               nested_transport_options::create(withSaved));
            dynamic_cast<AddTransportConfigImpl*>(config.getObject())->freezeTransportOptions();
        }

        config.setTransportOption(id);
    }

    if (config.assigned() && values.hasKey(add_transport_config::Port))
        config.setPort(values.readInt(add_transport_config::Port));
}

void AddTransportConfigImpl::FollowCapabilityPort(const AddTransportConfigPtr& config,
                                                  const ServerCapabilityPtr& capability,
                                                  Int addressPort)
{
    if (!config.assigned())
        return;

    const auto configPrivate = config.asPtr<IAddTransportConfigPrivate>();
    const bool portSet = configPrivate.isPortSet();
    if (!portSet && addressPort == add_transport_config::UnsetPort)
        return;

    const Int port = portSet ? config.getPort() : addressPort;
    StringPtr advertisedAtPort;
    for (const auto& [id, option] : advertisedOptions(config.getAvailableTransportOptions(), capability, addressPort))
        if (option.getPort() == port)
        {
            advertisedAtPort = id;
            break;
        }

    if (!advertisedAtPort.assigned())
        return;

    if (!configPrivate.isTransportOptionSet() && advertisedAtPort != config.getTransportOption().getId())
        config.setTransportOption(advertisedAtPort);
    if (portSet)
        config.setPort(add_transport_config::UnsetPort);
}

DictPtr<IString, ITransportOption> AddTransportConfigImpl::advertisedOptions(const DictPtr<IString, ITransportOption>& options,
                                                                             const ServerCapabilityPtr& capability,
                                                                             Int addressPort)
{
    if (!options.assigned() || options.getCount() == 0)
        return Dict<IString, ITransportOption>();

    if (add_transport_config::hasOptions(capability))
        return add_transport_config::listedIn(options, capability.getAvailableTransportOptions());

    auto advertised = Dict<IString, ITransportOption>();
    const Int capabilityPort = capability.assigned() ? static_cast<Int>(capability.getPort()) : -1;
    if (const Int port = (capabilityPort >= 0) ? capabilityPort : addressPort; port >= 0)
    {
        const StringPtr first = options.getKeyList().getItemAt(0);
        advertised.set(first, TransportOptionBuilderCopy(options.get(first)).setPort(port).build());
    }
    return advertised;
}

DictPtr<IString, ITransportOption> AddTransportConfigImpl::listedOptions(const DictPtr<IString, ITransportOption>& typeOptions,
                                                                         const ServerCapabilityPtr& capability,
                                                                         Int addressPort)
{
    if (!typeOptions.assigned())
        return Dict<IString, ITransportOption>();

    const auto advertised = advertisedOptions(typeOptions, capability, addressPort);
    if (advertised.getCount() == 0)
        return typeOptions;
    if (add_transport_config::hasOptions(capability))
        return advertised;

    auto options = Dict<IString, ITransportOption>();
    for (const auto& [id, option] : typeOptions)
        options.set(id, advertised.hasKey(id) ? advertised.get(id) : option);
    return options;
}

bool AddTransportConfigImpl::portSet()
{
    const auto& values = getCloneParameters().propValues;
    const auto it = values.find(add_transport_config::Port);
    return it != values.end() && it->second != add_transport_config::UnsetPort;
}

bool AddTransportConfigImpl::transportOptionSet()
{
    const auto& values = getCloneParameters().propValues;
    return values.find(add_transport_config::TransportOption) != values.end();
}

void AddTransportConfigImpl::freezeTransportOptions()
{
    objPtr.getPropertyValue(nested_transport_options::AvailableTransportOptions).freeze();
}

void AddTransportConfigImpl::readUnsetOptionAsFirstListedOption()
{
    objPtr.getOnPropertyValueRead(add_transport_config::TransportOption) +=
        [](const PropertyObjectPtr& sender, const PropertyValueEventArgsPtr& args)
    {
        if (args.getValue() == add_transport_config::UnsetTransportOption)
            args.setValue(nested_transport_options::get(sender).getKeyList().getItemAt(0));
    };
}

void AddTransportConfigImpl::readUnsetPortAsSelectedOptionPort()
{
    objPtr.getOnPropertyValueRead(add_transport_config::Port) += [](const PropertyObjectPtr& sender, const PropertyValueEventArgsPtr& args)
    {
        if (args.getValue() == add_transport_config::UnsetPort)
            args.setValue(sender.asPtr<IAddTransportConfig>().getTransportOption().getPort());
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

ErrCode loadSelection(ISerializedObject* nestingSaved,
                      const PropertyObjectPtr& owner,
                      const ComponentTypePtr& type,
                      const StringPtr& propertyName)
{
    OPENDAQ_PARAM_NOT_NULL(nestingSaved);

    return daqTry([&]
    {
        const auto nestingSavedPtr = SerializedObjectPtr::Borrow(nestingSaved);
        SerializedObjectPtr saved;
        if (nestingSavedPtr.hasKey(add_transport_config::PropValuesKey))
        {
            const auto values = nestingSavedPtr.readSerializedObject(add_transport_config::PropValuesKey);
            if (values.hasKey(propertyName))
                saved = values.readSerializedObject(propertyName);
        }

        AddTransportConfigPtr config;
        checkErrorInfo(get(owner, &config, propertyName));
        AddTransportConfigImpl::LoadSelection(saved, config, type.getAvailableTransportOptions());
    });
}

void followCapabilityPort(const PropertyObjectPtr& owner,
                          const ServerCapabilityPtr& capability,
                          Int addressPort,
                          const StringPtr& propertyName)
{
    AddTransportConfigPtr config;
    checkErrorInfo(get(owner, &config, propertyName));
    AddTransportConfigImpl::FollowCapabilityPort(config, capability, addressPort);
}
}

END_NAMESPACE_OPENDAQ
