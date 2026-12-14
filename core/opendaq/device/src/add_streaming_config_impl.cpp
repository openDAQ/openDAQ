#include <opendaq/add_streaming_config_impl.h>
#include <opendaq/add_transport_config_impl.h>
#include <opendaq/connection_string_config.h>
#include <opendaq/streaming_type_utils.h>
#include <coreobjects/property_factory.h>
#include <opendaq/add_component_config_factory.h>
#include <opendaq/authentication_method_factory.h>
#include <coretypes/json_serializer_factory.h>
#include <coretypes/json_deserializer_factory.h>

BEGIN_NAMESPACE_OPENDAQ

namespace add_streaming_config
{
static const char* ConnectionString = "ConnectionString";
static const char* TypeConfig = "TypeConfig";
static const char* AuthenticationConfig = "AuthenticationConfig";

static const char* StreamingTypeKey = "streamingType";

void validateConnectionString(const StringPtr& connectionString)
{
    if (!connectionString.assigned())
        return;

    const std::string value = connectionString.toStdString();
    if (utils::isPrefix(value))
        DAQ_THROW_EXCEPTION(InvalidParameterException, R"(A streaming connection string needs an address: "{}")", connectionString);

    utils::ConnectionStringFields fields;
    try
    {
        fields = utils::ConnectionStringFields::parse(value);
    }
    catch (const std::invalid_argument& e)
    {
        DAQ_THROW_EXCEPTION(InvalidParameterException, "{}", e.what());
    }

    if (fields.isSmart())
        DAQ_THROW_EXCEPTION(InvalidParameterException, R"(A Smart connection string can't add a streaming: "{}")", connectionString);
}
}

AddStreamingConfigImpl::AddStreamingConfigImpl(const StreamingTypePtr& streamingType,
                                               const ListPtr<IServerCapability>& capabilities,
                                               const StringPtr& connectionString)
    : AddStreamingConfigImpl(streamingType, capabilities, getAddressPort(connectionString))
{
    add_streaming_config::validateConnectionString(connectionString);
    initConnectionString(objPtr, streamingType.getConnectionStringPrefix(), connectionString, capabilities);
}

AddStreamingConfigImpl::AddStreamingConfigImpl(const StreamingTypePtr& streamingType,
                                               const ListPtr<IServerCapability>& capabilities,
                                               Int addressPort)
    : AddStreamingConfigImpl(streamingType, Partial())
{
    Super::addProperty(StringPropertyBuilder(add_streaming_config::ConnectionString, "").setReadOnly(true).build());
    Super::addProperty(ObjectProperty(add_streaming_config::TypeConfig, streamingType.createDefaultConfig()));
    if (const auto authenticationConfig = streamingType.createAuthenticationConfig(); authenticationConfig.assigned())
        Super::addProperty(ObjectProperty(add_streaming_config::AuthenticationConfig, authenticationConfig));
    nested_transport_config::add(
        objPtr, streamingType, findCapabilityWithPrefix(capabilities, streamingType.getConnectionStringPrefix()), addressPort);
}

AddStreamingConfigImpl::AddStreamingConfigImpl(const StreamingTypePtr& streamingType, Partial)
    : Super()
    , streamingType(streamingType)
{
}

ErrCode AddStreamingConfigImpl::getStreamingType(IStreamingType** type)
{
    OPENDAQ_PARAM_NOT_NULL(type);

    *type = streamingType.addRefAndReturn();
    return OPENDAQ_SUCCESS;
}

ErrCode AddStreamingConfigImpl::getConnectionString(IString** connectionString)
{
    OPENDAQ_PARAM_NOT_NULL(connectionString);

    return daqTry([&]
    {
        StringPtr value = objPtr.getPropertyValue(add_streaming_config::ConnectionString);
        *connectionString = (value.getLength() > 0) ? value.detach() : nullptr;
    });
}

ErrCode AddStreamingConfigImpl::getTypeConfig(IPropertyObject** config)
{
    OPENDAQ_PARAM_NOT_NULL(config);

    return daqTry([&] { *config = objPtr.getPropertyValue(add_streaming_config::TypeConfig).asPtr<IPropertyObject>().detach(); });
}

ErrCode AddStreamingConfigImpl::getAuthenticationConfig(IAuthenticationConfig** config)
{
    OPENDAQ_PARAM_NOT_NULL(config);

    return daqTry([&]
    {
        *config = objPtr.hasProperty(add_streaming_config::AuthenticationConfig)
                      ? objPtr.getPropertyValue(add_streaming_config::AuthenticationConfig).asPtr<IAuthenticationConfig>().detach()
                      : nullptr;
    });
}

ErrCode AddStreamingConfigImpl::getTransportConfig(IAddTransportConfig** config)
{
    return nested_transport_config::get(objPtr, config);
}

ErrCode AddStreamingConfigImpl::bind(IDict* streamingTypes, IList* capabilities, IAddStreamingConfig** bound)
{
    OPENDAQ_PARAM_NOT_NULL(bound);

    return daqTry([&]
    {
        const auto types = DictPtr<IString, IStreamingType>::Borrow(streamingTypes);
        const StringPtr typeId = streamingType.getId();
        if (!types.assigned() || !types.hasKey(typeId))
            DAQ_THROW_EXCEPTION(NotFoundException, "Streaming type \"{}\" is not available", typeId);

        // A JSON round trip applies the values of this config to one created for the given type, as the bind of an add device config does.
        const auto serializer = JsonSerializer();
        checkErrorInfo(objPtr.asPtr<IUpdatable>()->serializeForUpdate(serializer));

        const Int addressPort = getAddressPort(objPtr.getPropertyValue(add_streaming_config::ConnectionString));
        auto config = createWithImplementation<IAddStreamingConfig, AddStreamingConfigImpl>(types.get(typeId), capabilities, addressPort);
        const auto update = [&config](const SerializedObjectPtr& saved)
        {
            checkErrorInfo(config.asPtr<IUpdatable>()->updateInternal(saved, nullptr));
        };

        JsonDeserializer().callCustomProc(update, serializer.getOutput());

        nested_transport_config::followCapabilityPort(
            config, findCapabilityWithPrefix(capabilities, streamingType.getConnectionStringPrefix()), addressPort);
        ClearLegacyCredentials(config.getTypeConfig(), config.getAuthenticationConfig());
        *bound = config.detach();
    });
}

ErrCode AddStreamingConfigImpl::setConnectionString(IString* connectionString)
{
    OPENDAQ_PARAM_NOT_NULL(connectionString);

    return daqTry([&]
    {
        add_streaming_config::validateConnectionString(connectionString);
        const StringPtr prefix = streamingType.getConnectionStringPrefix();
        applyConnectionString(objPtr, prefix, connectionString);
    });
}

void AddStreamingConfigImpl::ClearLegacyCredentials(const PropertyObjectPtr& typeConfig,
                                                    const AuthenticationConfigPtr& authenticationConfig)
{
    if (!authenticationConfig.assigned() || !authenticationConfig.getAvailableAuthenticationMethods().hasKey(StandardUserNamePasswordId))
        return;

    for (const auto name : {"Username", "Password"})
        if (typeConfig.hasProperty(name))
            typeConfig.clearPropertyValue(name);
}

ErrCode AddStreamingConfigImpl::clone(IPropertyObject** cloned)
{
    OPENDAQ_PARAM_NOT_NULL(cloned);

    return daqTry([&]
    {
        auto lock = getRecursiveConfigLock2();
        auto obj = createWithImplementation<IPropertyObject, AddStreamingConfigImpl>(streamingType, Partial());
        dynamic_cast<AddStreamingConfigImpl*>(obj.getObject())->configureClonedMembers(getCloneParameters());
        *cloned = obj.detach();
    });
}

ErrCode AddStreamingConfigImpl::updateInternal(ISerializedObject* obj, IBaseObject* context)
{
    const ErrCode errCode = Super::updateInternal(obj, context);
    if (OPENDAQ_FAILED(errCode) || errCode == OPENDAQ_IGNORED)
        return errCode;

    return nested_transport_config::loadSelection(obj, objPtr, streamingType);
}

ErrCode AddStreamingConfigImpl::getSerializeId(ConstCharPtr* id) const
{
    OPENDAQ_PARAM_NOT_NULL(id);

    *id = SerializeId();
    return OPENDAQ_SUCCESS;
}

ConstCharPtr AddStreamingConfigImpl::SerializeId()
{
    return "AddStreamingConfig";
}

ErrCode AddStreamingConfigImpl::Deserialize(ISerializedObject* serialized,
                                            IBaseObject* context,
                                            IFunction* factoryCallback,
                                            IBaseObject** obj)
{
    OPENDAQ_PARAM_NOT_NULL(serialized);
    OPENDAQ_PARAM_NOT_NULL(obj);

    return daqTry([&]
    {
        const auto createConfig =
            [&factoryCallback](const SerializedObjectPtr& serialized, const BaseObjectPtr& context, const StringPtr& /*className*/)
        {
            const StreamingTypePtr streamingType = serialized.readObject(add_streaming_config::StreamingTypeKey, context, factoryCallback);
            return createWithImplementation<IAddStreamingConfig, AddStreamingConfigImpl>(streamingType, Partial());
        };

        *obj = Super::DeserializePropertyObject(serialized, context, factoryCallback, createConfig).detach();
    });
}

ErrCode AddStreamingConfigImpl::serializeCustomValues(ISerializer* serializer, bool forUpdate)
{
    OPENDAQ_RETURN_IF_FAILED(Super::serializeCustomValues(serializer, forUpdate));
    if (forUpdate)
        return OPENDAQ_SUCCESS;

    return daqTry([&]
    {
        const auto serializerPtr = SerializerPtr::Borrow(serializer);
        serializerPtr.key(add_streaming_config::StreamingTypeKey);
        streamingType.asPtr<ISerializable>().serialize(serializerPtr);
    });
}

ErrCode AddStreamingConfigImpl::serializePropertyValue(const StringPtr& name,
                                                       const ObjectPtr<IBaseObject>& value,
                                                       ISerializer* serializer,
                                                       bool forUpdate)
{
    if (forUpdate && name == add_streaming_config::ConnectionString)
        return OPENDAQ_SUCCESS;

    return Super::serializePropertyValue(name, value, serializer, forUpdate);
}

#if !defined(BUILDING_STATIC_LIBRARY)

extern "C" ErrCode PUBLIC_EXPORT createAddStreamingConfig(IAddStreamingConfig** objTmp,
                                                          IStreamingType* streamingType,
                                                          IList* capabilities,
                                                          IString* connectionString)
{
    return daq::createObject<IAddStreamingConfig, AddStreamingConfigImpl>(objTmp, streamingType, capabilities, connectionString);
}

#endif

OPENDAQ_REGISTER_DESERIALIZE_FACTORY(AddStreamingConfigImpl)

END_NAMESPACE_OPENDAQ
