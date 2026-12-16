#include <opendaq/add_device_config_impl.h>
#include <opendaq/address_info_utils.h>
#include <opendaq/add_streaming_config_impl.h>
#include <opendaq/add_streaming_options_impl.h>
#include <opendaq/add_transport_config_impl.h>
#include <opendaq/add_device_config_legacy.h>
#include <opendaq/connection_string_config.h>
#include <coreobjects/property_factory.h>
#include <coretypes/json_serializer_factory.h>
#include <coretypes/json_deserializer_factory.h>
#include <opendaq/authentication_config_ptr.h>
#include <opendaq/utils/connection_string_fields.h>

BEGIN_NAMESPACE_OPENDAQ

namespace add_device_config
{
static const char* DeviceType = "DeviceType";
static const char* ConnectionString = "ConnectionString";
static const char* TypeConfig = "TypeConfig";
static const char* PrimaryAddressType = "PrimaryAddressType";
static const char* ScanOnAdd = "ScanOnAdd";
static const char* Streaming = "Streaming";
static const char* AuthenticationConfig = "AuthenticationConfig";

static const char* DeviceTypeKey = "deviceType";
static const char* DeviceTypeIdKey = "deviceTypeId";
static const char* PropValuesKey = "propValues";

DictPtr<Int, IString> addressTypeNames()
{
    auto names = Dict<Int, IString>();
    for (const auto type : {AddressType::IPv4, AddressType::IPv6})
        names.set(static_cast<Int>(type), getAddressTypeName(type));
    return names;
}
}

AddDeviceConfigImpl::AddDeviceConfigImpl(const DeviceTypePtr& deviceType,
                                         const DictPtr<IString, IStreamingType>& streamingTypes,
                                         Bool scanOnAdd,
                                         const DeviceInfoPtr& deviceInfo)
    : AddDeviceConfigImpl(deviceType,
                          streamingTypes,
                          scanOnAdd,
                          deviceInfo.assigned() ? deviceInfo.getServerCapabilities() : ListPtr<IServerCapability>(),
                          getAddressPort(selectConnectionString(deviceType, deviceInfo)))
{
    if (!deviceInfo.assigned())
        return;

    const StringPtr prefix = deviceType.getConnectionStringPrefix();
    const auto fields =
        initConnectionString(objPtr, prefix, selectConnectionString(deviceType, deviceInfo), deviceInfo.getServerCapabilities());
    if (const auto addressType = toAddressType(fields.addressKind); addressType.has_value())
        checkErrorInfo(setPrimaryAddressType(addressType.value()));
}

AddDeviceConfigImpl::AddDeviceConfigImpl(const DeviceTypePtr& deviceType,
                                         const DictPtr<IString, IStreamingType>& streamingTypes,
                                         Bool scanOnAdd,
                                         const ListPtr<IServerCapability>& capabilities,
                                         Int addressPort)
    : AddDeviceConfigImpl(deviceType, Partial())
{
    Super::addProperty(StringPropertyBuilder(add_device_config::DeviceType, deviceType.getId()).setReadOnly(true).build());
    Super::addProperty(StringPropertyBuilder(add_device_config::ConnectionString, "").setReadOnly(true).build());
    Super::addProperty(ObjectProperty(add_device_config::TypeConfig, deviceType.createDefaultConfig()));
    Super::addProperty(SparseSelectionProperty(
        add_device_config::PrimaryAddressType, add_device_config::addressTypeNames(), static_cast<Int>(AddressType::IPv4)));
    Super::addProperty(BoolProperty(add_device_config::ScanOnAdd, scanOnAdd));
    if (const auto authenticationConfig = deviceType.createAuthenticationConfig(); authenticationConfig.assigned())
        Super::addProperty(ObjectProperty(add_device_config::AuthenticationConfig, authenticationConfig));
    nested_transport_config::add(
        objPtr, deviceType, findCapabilityWithPrefix(capabilities, deviceType.getConnectionStringPrefix()), addressPort);

    if (!takesStreamings(deviceType))
        return;

    const auto listedTypes = (streamingTypes.assigned() && capabilities.assigned() && capabilities.getCount() > 0)
                                 ? getAdvertisedStreamingTypes(capabilities, streamingTypes)
                                 : streamingTypes;
    const auto options = createWithImplementation<IAddStreamingOptions, AddStreamingOptionsImpl>(listedTypes, capabilities);
    Super::addProperty(ObjectProperty(add_device_config::Streaming, options));
}

AddDeviceConfigImpl::AddDeviceConfigImpl(const DeviceTypePtr& deviceType, Partial)
    : Super()
    , deviceType(deviceType)
{
}

ErrCode AddDeviceConfigImpl::getDeviceType(IDeviceType** type)
{
    OPENDAQ_PARAM_NOT_NULL(type);

    *type = deviceType.addRefAndReturn();
    return OPENDAQ_SUCCESS;
}

ErrCode AddDeviceConfigImpl::getConnectionString(IString** connectionString)
{
    OPENDAQ_PARAM_NOT_NULL(connectionString);

    return daqTry([&]
    {
        StringPtr value = objPtr.getPropertyValue(add_device_config::ConnectionString);
        *connectionString = (value.getLength() > 0) ? value.detach() : nullptr;
    });
}

ErrCode AddDeviceConfigImpl::getTypeConfig(IPropertyObject** config)
{
    OPENDAQ_PARAM_NOT_NULL(config);

    return daqTry([&] { *config = objPtr.getPropertyValue(add_device_config::TypeConfig).asPtr<IPropertyObject>().detach(); });
}

ErrCode AddDeviceConfigImpl::getPrimaryAddressType(AddressType* type)
{
    OPENDAQ_PARAM_NOT_NULL(type);

    return daqTry([&]
    {
        const Int value = objPtr.getPropertyValue(add_device_config::PrimaryAddressType);
        *type = static_cast<AddressType>(value);
    });
}

ErrCode AddDeviceConfigImpl::setPrimaryAddressType(AddressType type)
{
    return Super::setPropertyValue(String(add_device_config::PrimaryAddressType), Integer(static_cast<Int>(type)));
}

ErrCode AddDeviceConfigImpl::getScanOnAdd(Bool* scanOnAdd)
{
    OPENDAQ_PARAM_NOT_NULL(scanOnAdd);

    return daqTry([&] { *scanOnAdd = static_cast<Bool>(objPtr.getPropertyValue(add_device_config::ScanOnAdd)); });
}

ErrCode AddDeviceConfigImpl::setScanOnAdd(Bool scanOnAdd)
{
    return Super::setPropertyValue(String(add_device_config::ScanOnAdd), Boolean(scanOnAdd));
}

ErrCode AddDeviceConfigImpl::getStreamingOptions(IAddStreamingOptions** options)
{
    OPENDAQ_PARAM_NOT_NULL(options);

    return daqTry([&]
    {
        if (!objPtr.hasProperty(add_device_config::Streaming))
        {
            *options = nullptr;
            return;
        }

        *options = objPtr.getPropertyValue(add_device_config::Streaming).asPtr<IAddStreamingOptions>().detach();
    });
}

ErrCode AddDeviceConfigImpl::getAuthenticationConfig(IAuthenticationConfig** config)
{
    OPENDAQ_PARAM_NOT_NULL(config);

    return daqTry([&]
    {
        *config = objPtr.hasProperty(add_device_config::AuthenticationConfig)
                      ? objPtr.getPropertyValue(add_device_config::AuthenticationConfig).asPtr<IAuthenticationConfig>().detach()
                      : nullptr;
    });
}

ErrCode AddDeviceConfigImpl::getTransportConfig(IAddTransportConfig** config)
{
    return nested_transport_config::get(objPtr, config);
}

ErrCode AddDeviceConfigImpl::clone(IPropertyObject** cloned)
{
    OPENDAQ_PARAM_NOT_NULL(cloned);

    return daqTry([&]
    {
        auto lock = getRecursiveConfigLock2();
        auto obj = createWithImplementation<IPropertyObject, AddDeviceConfigImpl>(deviceType, Partial());
        const auto clonedImpl = dynamic_cast<AddDeviceConfigImpl*>(obj.getObject());
        clonedImpl->configureClonedMembers(getCloneParameters());
        clonedImpl->remote = remote;
        *cloned = obj.detach();
    });
}

ErrCode AddDeviceConfigImpl::bind(IDict* deviceTypes, IDict* streamingTypes, IList* capabilities, IAddDeviceConfig** bound)
{
    OPENDAQ_PARAM_NOT_NULL(bound);

    return daqTry([&]
    {
        // A JSON round trip through the save form reuses the bind of a saved config instead of a separate copy path.
        const auto serializer = JsonSerializer();
        checkErrorInfo(objPtr.asPtr<IUpdatable>()->serializeForUpdate(serializer));

        const Bool scanOnAddDefault = objPtr.getProperty(add_device_config::ScanOnAdd).getDefaultValue();
        const Int addressPort = getAddressPort(objPtr.getPropertyValue(add_device_config::ConnectionString));
        AddDeviceConfigPtr config;
        const auto bindSaved = [&](const SerializedObjectPtr& saved)
        {
            config = Bind(saved, deviceTypes, streamingTypes, scanOnAddDefault, capabilities, addressPort);
        };
        JsonDeserializer().callCustomProc(bindSaved, serializer.getOutput());

        nested_transport_config::followCapabilityPort(
            config, findCapabilityWithPrefix(capabilities, deviceType.getConnectionStringPrefix()), addressPort);
        if (const auto streamingOptions = config.getStreamingOptions(); streamingOptions.assigned())
            for (const auto& [_, streamingConfig] : streamingOptions.getAvailableStreamingConfigs())
                if (streamingConfig.assigned())
                {
                    const StringPtr streamingPrefix = streamingConfig.getStreamingType().getConnectionStringPrefix();
                    nested_transport_config::followCapabilityPort(
                        streamingConfig, findCapabilityWithPrefix(capabilities, streamingPrefix), -1);
                }

        AddStreamingConfigImpl::ClearLegacyCredentials(config.getTypeConfig(), config.getAuthenticationConfig());
        if (const auto options = config.getStreamingOptions(); options.assigned())
            for (const auto& [_, streamingConfig] : options.getAvailableStreamingConfigs())
                AddStreamingConfigImpl::ClearLegacyCredentials(streamingConfig.getTypeConfig(), streamingConfig.getAuthenticationConfig());

        *bound = config.detach();
    });
}

ErrCode AddDeviceConfigImpl::setRemote(Bool remote)
{
    this->remote = remote;
    return OPENDAQ_SUCCESS;
}

ErrCode AddDeviceConfigImpl::getRemote(Bool* remote)
{
    OPENDAQ_PARAM_NOT_NULL(remote);

    *remote = this->remote;
    return OPENDAQ_SUCCESS;
}

ErrCode AddDeviceConfigImpl::setConnectionString(IString* connectionString)
{
    OPENDAQ_PARAM_NOT_NULL(connectionString);

    return daqTry([&]
    {
        const StringPtr prefix = deviceType.getConnectionStringPrefix();
        applyConnectionString(objPtr, prefix, connectionString);
    });
}

ErrCode AddDeviceConfigImpl::updateInternal(ISerializedObject* obj, IBaseObject* context)
{
    const ErrCode errCode = Super::updateInternal(obj, context);
    if (OPENDAQ_FAILED(errCode) || errCode == OPENDAQ_IGNORED)
        return errCode;

    return nested_transport_config::loadSelection(obj, objPtr, deviceType);
}

ErrCode AddDeviceConfigImpl::serialize(ISerializer* serializer)
{
    OPENDAQ_PARAM_NOT_NULL(serializer);

    Int version;
    OPENDAQ_RETURN_IF_FAILED(serializer->getVersion(&version));
    if (version < 4)
        return daqTry([&] { toLegacyAddDeviceConfig(objPtr.asPtr<IAddDeviceConfig>()).serialize(serializer); });
    return Super::serialize(serializer);
}

ErrCode AddDeviceConfigImpl::getSerializeId(ConstCharPtr* id) const
{
    OPENDAQ_PARAM_NOT_NULL(id);

    *id = SerializeId();
    return OPENDAQ_SUCCESS;
}

ConstCharPtr AddDeviceConfigImpl::SerializeId()
{
    return "AddDeviceConfig";
}

ErrCode AddDeviceConfigImpl::Deserialize(ISerializedObject* serialized, IBaseObject* context, IFunction* factoryCallback, IBaseObject** obj)
{
    OPENDAQ_PARAM_NOT_NULL(serialized);
    OPENDAQ_PARAM_NOT_NULL(obj);

    return daqTry([&]
    {
        const auto createConfig =
            [&factoryCallback](const SerializedObjectPtr& serialized, const BaseObjectPtr& context, const StringPtr& /*className*/)
        {
            const DeviceTypePtr deviceType = serialized.readObject(add_device_config::DeviceTypeKey, context, factoryCallback);
            return createWithImplementation<IAddDeviceConfig, AddDeviceConfigImpl>(deviceType, Partial());
        };

        *obj = Super::DeserializePropertyObject(serialized, context, factoryCallback, createConfig).detach();
    });
}

AddDeviceConfigPtr AddDeviceConfigImpl::Bind(const SerializedObjectPtr& saved,
                                             const DictPtr<IString, IDeviceType>& deviceTypes,
                                             const DictPtr<IString, IStreamingType>& streamingTypes,
                                             Bool scanOnAdd,
                                             const ListPtr<IServerCapability>& capabilities,
                                             Int addressPort)
{
    if (!saved.hasKey("__type") || saved.readString("__type") != SerializeId())
        return nullptr;

    const auto givenStreamingTypes = streamingTypes.assigned() ? streamingTypes : Dict<IString, IStreamingType>();
    const StringPtr deviceTypeId = saved.readString(add_device_config::DeviceTypeIdKey);
    if (!deviceTypes.assigned() || !deviceTypes.hasKey(deviceTypeId))
        DAQ_THROW_EXCEPTION(NotFoundException, "Device type \"{}\" is not available", deviceTypeId);

    try
    {
        const auto deviceType = deviceTypes.get(deviceTypeId);
        const auto savedValues = saved.readSerializedObject(add_device_config::PropValuesKey);
        auto selectedStreamingType = Dict<IString, IStreamingType>();
        if (savedValues.hasKey(add_device_config::Streaming))
        {
            const auto savedOptions = savedValues.readSerializedObject(add_device_config::Streaming);
            const auto typeId = AddStreamingOptionsImpl::SavedStreamingType(savedOptions);
            if (!isStreamingTypeIdReserved(typeId) && givenStreamingTypes.hasKey(typeId))
                selectedStreamingType.set(typeId, givenStreamingTypes.get(typeId));
        }

        auto config = createWithImplementation<IAddDeviceConfig, AddDeviceConfigImpl>(
            deviceType, selectedStreamingType, scanOnAdd, capabilities, addressPort);
        checkErrorInfo(config.asPtr<IUpdatable>()->updateInternal(saved, nullptr));
        return config;
    }
    catch (const DaqException& e)
    {
        DAQ_THROW_EXCEPTION(InvalidValueException, "{}", e.what());
    }
}

ErrCode AddDeviceConfigImpl::serializeCustomValues(ISerializer* serializer, bool forUpdate)
{
    OPENDAQ_RETURN_IF_FAILED(Super::serializeCustomValues(serializer, forUpdate));

    return daqTry([&]
    {
        const auto serializerPtr = SerializerPtr::Borrow(serializer);
        if (!forUpdate)
        {
            serializerPtr.key(add_device_config::DeviceTypeKey);
            deviceType.asPtr<ISerializable>().serialize(serializerPtr);
            return;
        }

        serializerPtr.key(add_device_config::DeviceTypeIdKey);
        serializerPtr.writeString(deviceType.getId());
    });
}

ErrCode AddDeviceConfigImpl::serializePropertyValue(const StringPtr& name,
                                                    const ObjectPtr<IBaseObject>& value,
                                                    ISerializer* serializer,
                                                    bool forUpdate)
{
    if (forUpdate && name == add_device_config::ConnectionString)
        return OPENDAQ_SUCCESS;

    return Super::serializePropertyValue(name, value, serializer, forUpdate);
}

StringPtr AddDeviceConfigImpl::selectConnectionString(const DeviceTypePtr& deviceType, const DeviceInfoPtr& deviceInfo)
{
    if (!deviceInfo.assigned())
        return nullptr;

    // A device discovered under another prefix is reached at the address of the capability with the type's prefix
    const StringPtr prefix = deviceType.getConnectionStringPrefix();
    const StringPtr infoConnectionString = deviceInfo.getConnectionString();
    const auto fields = utils::ConnectionStringFields::tryParse(infoConnectionString.toStdString());
    if (!fields.has_value() || fields->isSmart() || fields->prefix == prefix.toStdString())
        return infoConnectionString;

    for (const auto& capability : deviceInfo.getServerCapabilities())
        if (getServerCapabilityPrefix(capability) == prefix && capability.getConnectionString().getLength() > 0)
            return capability.getConnectionString();
    DAQ_THROW_EXCEPTION(InvalidParameterException,
                        R"(Prefix "{}" of the device info's connection string differs from the prefix "{}" of the Device type, )"
                        R"(and no server capability with the type's prefix has a connection string)",
                        fields->prefix,
                        prefix);
}

bool AddDeviceConfigImpl::takesStreamings(const DeviceTypePtr& deviceType)
{
    switch (deviceType.getDeviceKind())
    {
        case DeviceKind::Unspecified:
        case DeviceKind::Mirrored:
            return true;
        case DeviceKind::Adapter:
        case DeviceKind::Root:
            return false;
    }

    return true;
}

#if !defined(BUILDING_STATIC_LIBRARY)

extern "C" ErrCode PUBLIC_EXPORT createAddDeviceConfig(IAddDeviceConfig** objTmp,
                                                       IDeviceType* deviceType,
                                                       IDict* streamingTypes,
                                                       Bool scanOnAdd,
                                                       IDeviceInfo* deviceInfo)
{
    return daq::createObject<IAddDeviceConfig, AddDeviceConfigImpl>(
        objTmp, deviceType, streamingTypes, scanOnAdd, DeviceInfoPtr::Borrow(deviceInfo));
}

extern "C" ErrCode PUBLIC_EXPORT createBoundAddDeviceConfig(IAddDeviceConfig** objTmp,
                                                            ISerializedObject* saved,
                                                            IDict* deviceTypes,
                                                            IDict* streamingTypes,
                                                            Bool scanOnAdd)
{
    OPENDAQ_PARAM_NOT_NULL(objTmp);
    OPENDAQ_PARAM_NOT_NULL(saved);

    return daqTry([&] { *objTmp = AddDeviceConfigImpl::Bind(saved, deviceTypes, streamingTypes, scanOnAdd).detach(); });
}

#endif

OPENDAQ_REGISTER_DESERIALIZE_FACTORY(AddDeviceConfigImpl)

END_NAMESPACE_OPENDAQ
