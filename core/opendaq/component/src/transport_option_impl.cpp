#include <opendaq/transport_option_impl.h>
#include <opendaq/transport_option_builder_ptr.h>
#include <coretypes/validation.h>
#include <coretypes/boolean_factory.h>
#include <coreobjects/property_object_internal_ptr.h>
#include <coreobjects/property_object_protected_ptr.h>
#include <coreobjects/property_object_factory.h>

BEGIN_NAMESPACE_OPENDAQ

namespace transport_option
{
static const char* Id = "Id";
static const char* Port = "Port";
static const char* SecurityMode = "SecurityMode";
static const char* CertificateRequired = "CertificateRequired";
static const char* Description = "Description";
static const char* IdCharacters = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-";
}

TransportOptionImpl::TransportOptionImpl()
    : Super()
{
    const auto securityModeNames = Dict<IInteger, IString>({{static_cast<Int>(SecurityMode::None), "None"},
                                                            {static_cast<Int>(SecurityMode::Signed), "Signed"},
                                                            {static_cast<Int>(SecurityMode::Encrypted), "Encrypted"}});

    Super::addProperty(StringPropertyBuilder(transport_option::Id, "").setReadOnly(true).build());
    Super::addProperty(IntPropertyBuilder(transport_option::Port, -1).setReadOnly(true).build());
    Super::addProperty(SparseSelectionPropertyBuilder(transport_option::SecurityMode, securityModeNames, static_cast<Int>(SecurityMode::None))
                           .setReadOnly(true)
                           .build());
    Super::addProperty(BoolPropertyBuilder(transport_option::CertificateRequired, False).setReadOnly(true).build());
    Super::addProperty(StringPropertyBuilder(transport_option::Description, "").setReadOnly(true).build());
}

TransportOptionImpl::TransportOptionImpl(ITransportOptionBuilder* builder)
    : TransportOptionImpl()
{
    const auto builderPtr = TransportOptionBuilderPtr::Borrow(builder);
    const StringPtr id = builderPtr.getId();
    const Int port = builderPtr.getPort();
    const SecurityMode securityMode = builderPtr.getSecurityMode();

    if (!id.assigned() || id.getLength() == 0)
        DAQ_THROW_EXCEPTION(InvalidParameterException, "The transport option id must not be empty");
    if (id.toStdString().find_first_not_of(transport_option::IdCharacters) != std::string::npos)
        DAQ_THROW_EXCEPTION(InvalidParameterException, R"(Transport option id "{}" may only hold letters, digits, "_" and "-")", id);
    if (port < -1 || port > 65535)
    {
        DAQ_THROW_EXCEPTION(InvalidParameterException, R"(Port {} of transport option "{}" is not between -1 and 65535)", port, id);
    }
    if (securityMode != SecurityMode::None && securityMode != SecurityMode::Signed && securityMode != SecurityMode::Encrypted)
        DAQ_THROW_EXCEPTION(InvalidParameterException, "The security mode of transport option \"{}\" is not valid", id);

    const auto protectedObj = objPtr.asPtr<IPropertyObjectProtected>();
    protectedObj.setProtectedPropertyValue(transport_option::Id, id);
    protectedObj.setProtectedPropertyValue(transport_option::Port, Integer(port));
    protectedObj.setProtectedPropertyValue(transport_option::SecurityMode, Integer(static_cast<Int>(securityMode)));
    protectedObj.setProtectedPropertyValue(transport_option::CertificateRequired, Boolean(builderPtr.getCertificateRequired()));
    protectedObj.setProtectedPropertyValue(transport_option::Description, builderPtr.getDescription());
    Super::freeze();
}

ErrCode TransportOptionImpl::getId(IString** id)
{
    OPENDAQ_PARAM_NOT_NULL(id);

    return daqTry([&] { *id = objPtr.getPropertyValue(transport_option::Id).asPtr<IString>().detach(); });
}

ErrCode TransportOptionImpl::getPort(Int* port)
{
    OPENDAQ_PARAM_NOT_NULL(port);

    return daqTry([&] { *port = objPtr.getPropertyValue(transport_option::Port); });
}

ErrCode TransportOptionImpl::getSecurityMode(SecurityMode* securityMode)
{
    OPENDAQ_PARAM_NOT_NULL(securityMode);

    return daqTry(
        [&]
        {
            const Int value = objPtr.getPropertyValue(transport_option::SecurityMode);
            *securityMode = static_cast<SecurityMode>(value);
        });
}

ErrCode TransportOptionImpl::getCertificateRequired(Bool* required)
{
    OPENDAQ_PARAM_NOT_NULL(required);

    return daqTry([&] { *required = objPtr.getPropertyValue(transport_option::CertificateRequired); });
}

ErrCode TransportOptionImpl::getDescription(IString** description)
{
    OPENDAQ_PARAM_NOT_NULL(description);

    return daqTry([&] { *description = objPtr.getPropertyValue(transport_option::Description).asPtr<IString>().detach(); });
}

ErrCode TransportOptionImpl::getSerializeId(ConstCharPtr* serializeId) const
{
    OPENDAQ_PARAM_NOT_NULL(serializeId);

    *serializeId = SerializeId();
    return OPENDAQ_SUCCESS;
}

ConstCharPtr TransportOptionImpl::SerializeId()
{
    return "TransportOption";
}

ErrCode TransportOptionImpl::Deserialize(ISerializedObject* serialized,
                                         IBaseObject* context,
                                         IFunction* factoryCallback,
                                         IBaseObject** obj)
{
    OPENDAQ_PARAM_NOT_NULL(serialized);
    OPENDAQ_PARAM_NOT_NULL(obj);

    return daqTry(
        [&]
        {
            auto option = Super::DeserializePropertyObject(
                serialized,
                context,
                factoryCallback,
                [](const SerializedObjectPtr& /*serialized*/, const BaseObjectPtr& /*context*/, const StringPtr& /*className*/)
                { return createWithImplementation<IPropertyObject, TransportOptionImpl>(); });
            option.freeze();
            *obj = option.detach();
        });
}

ErrCode TransportOptionImpl::clone(IPropertyObject** cloned)
{
    OPENDAQ_PARAM_NOT_NULL(cloned);

    return daqTry(
        [&]
        {
            auto obj = createWithImplementation<IPropertyObject, TransportOptionImpl>();
            dynamic_cast<TransportOptionImpl*>(obj.getObject())->configureClonedMembers(getCloneParameters());
            obj.freeze();
            *cloned = obj.detach();
        });
}

OPENDAQ_REGISTER_DESERIALIZE_FACTORY(TransportOptionImpl)

namespace nested_transport_options
{
PropertyObjectPtr create(const DictPtr<IString, ITransportOption>& options)
{
    auto container = PropertyObject();
    container.asPtr<IPropertyObjectInternal>().setLockingStrategy(LockingStrategy::OwnLock);
    for (const auto& [_, option] : options)
        container.addProperty(ObjectProperty(option.getId(), option.asPtr<IPropertyObjectInternal>().clone()));

    return container;
}

DictPtr<IString, ITransportOption> get(const PropertyObjectPtr& owner, const StringPtr& propertyName)
{
    const PropertyObjectPtr container = owner.getPropertyValue(propertyName);
    auto options = Dict<IString, ITransportOption>();
    for (const auto& prop : container.getAllProperties())
    {
        const auto option = container.getPropertyValue(prop.getName()).asPtrOrNull<ITransportOption, TransportOptionPtr>();
        if (option.assigned())
            options.set(option.getId(), option);
    }

    return options;
}
}

END_NAMESPACE_OPENDAQ
