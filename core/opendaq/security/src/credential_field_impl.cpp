#include <opendaq/credential_field_impl.h>
#include <opendaq/credential_field_factory.h>
#include <coreobjects/property_factory.h>
#include <coretypes/serialized_object_ptr.h>
#include <coretypes/function_ptr.h>
#include <coretypes/ctutils.h>
#include <coretypes/exceptions.h>

BEGIN_NAMESPACE_OPENDAQ

namespace credential_field
{
static constexpr const char* Id = "Id";
static constexpr const char* Kind = "Kind";
static constexpr const char* Name = "Name";
static constexpr const char* Required = "Required";
static constexpr const char* Metadata = "Metadata";

static StringPtr KindToString(CredentialFieldKind kind)
{
    switch (kind)
    {
        case CredentialFieldKind::Text:
            return "Text";
        case CredentialFieldKind::Secret:
            return "Secret";
        case CredentialFieldKind::FilePath:
            return "FilePath";
    }
    DAQ_THROW_EXCEPTION(InvalidParameterException, "Unknown credential field kind {}", static_cast<Int>(kind));
}

static CredentialFieldKind KindFromString(const StringPtr& kind)
{
    if (kind == "Text")
        return CredentialFieldKind::Text;
    if (kind == "Secret")
        return CredentialFieldKind::Secret;
    if (kind == "FilePath")
        return CredentialFieldKind::FilePath;
    DAQ_THROW_EXCEPTION(InvalidParameterException, "Unknown credential field kind \"{}\"", kind);
}
}

CredentialFieldImpl::CredentialFieldImpl(IString* id, CredentialFieldKind kind, IString* name, Bool required, IDict* metadata)
    : Super()
{
    if (id == nullptr)
    {
        DAQ_THROW_EXCEPTION(InvalidParameterException, "Credential field id must be assigned");
    }
    if (name == nullptr)
    {
        DAQ_THROW_EXCEPTION(InvalidParameterException, "Credential field name must be assigned");
    }
    if (metadata == nullptr)
    {
        DAQ_THROW_EXCEPTION(InvalidParameterException, "Credential field metadata must be assigned");
    }

    const StringPtr kindName = credential_field::KindToString(kind);
    initProperties();

    checkErrorInfo(Super::setProtectedPropertyValue(String(credential_field::Id), id));
    checkErrorInfo(Super::setProtectedPropertyValue(String(credential_field::Kind), kindName));
    checkErrorInfo(Super::setProtectedPropertyValue(String(credential_field::Name), name));
    checkErrorInfo(Super::setProtectedPropertyValue(String(credential_field::Required), Boolean(required)));
    checkErrorInfo(Super::setProtectedPropertyValue(String(credential_field::Metadata), metadata));
    freeze();
}

CredentialFieldImpl::CredentialFieldImpl(Partial)
    : Super()
{
    initProperties();
}

void CredentialFieldImpl::initProperties()
{
    Super::addProperty(StringPropertyBuilder(credential_field::Id, "").setReadOnly(true).build());
    Super::addProperty(StringPropertyBuilder(credential_field::Kind, "Text").setReadOnly(true).build());
    Super::addProperty(StringPropertyBuilder(credential_field::Name, "").setReadOnly(true).build());
    Super::addProperty(BoolPropertyBuilder(credential_field::Required, True).setReadOnly(true).build());
    Super::addProperty(DictPropertyBuilder(credential_field::Metadata, Dict<IString, IString>()).setReadOnly(true).build());
}

ErrCode CredentialFieldImpl::getId(IString** idOut)
{
    OPENDAQ_PARAM_NOT_NULL(idOut);

    return daqTry([&] { *idOut = objPtr.getPropertyValue(credential_field::Id).asPtr<IString>().detach(); });
}

ErrCode CredentialFieldImpl::getKind(CredentialFieldKind* kindOut)
{
    OPENDAQ_PARAM_NOT_NULL(kindOut);

    return daqTry([&] { *kindOut = credential_field::KindFromString(objPtr.getPropertyValue(credential_field::Kind)); });
}

ErrCode CredentialFieldImpl::getName(IString** nameOut)
{
    OPENDAQ_PARAM_NOT_NULL(nameOut);

    return daqTry([&] { *nameOut = objPtr.getPropertyValue(credential_field::Name).asPtr<IString>().detach(); });
}

ErrCode CredentialFieldImpl::getMetadata(IDict** metadataOut)
{
    OPENDAQ_PARAM_NOT_NULL(metadataOut);

    return daqTry([&]
    {
        // A read gives a copy of the dictionary - frozen, so that a write to it fails rather than being lost
        DictPtr<IString, IString> metadata = objPtr.getPropertyValue(credential_field::Metadata);
        metadata.freeze();
        *metadataOut = metadata.detach();
    });
}

ErrCode CredentialFieldImpl::isRequired(Bool* requiredOut)
{
    OPENDAQ_PARAM_NOT_NULL(requiredOut);

    return daqTry([&] { *requiredOut = objPtr.getPropertyValue(credential_field::Required); });
}

ErrCode CredentialFieldImpl::setProtectedPropertyValue(IString* propertyName, IBaseObject* value)
{
    if (StringPtr::Borrow(propertyName) == credential_field::Kind)
    {
        const ErrCode errCode = daqTry([&] { credential_field::KindFromString(BaseObjectPtr::Borrow(value)); });
        OPENDAQ_RETURN_IF_FAILED(errCode);
    }

    return Super::setProtectedPropertyValue(propertyName, value);
}

// The clone is immutable as well
ErrCode CredentialFieldImpl::clone(IPropertyObject** cloned)
{
    OPENDAQ_PARAM_NOT_NULL(cloned);

    return daqTry([&]
    {
        const CredentialFieldPtr field = objPtr.asPtr<ICredentialField>();
        *cloned = createWithImplementation<IPropertyObject, CredentialFieldImpl>(
                      field.getId(), field.getKind(), field.getName(), field.isRequired(), field.getMetadata())
                      .detach();
    });
}

ErrCode CredentialFieldImpl::getSerializeId(ConstCharPtr* id) const
{
    *id = SerializeId();
    return OPENDAQ_SUCCESS;
}

ConstCharPtr CredentialFieldImpl::SerializeId()
{
    return "CredentialField";
}

ErrCode CredentialFieldImpl::Deserialize(ISerializedObject* serialized, IBaseObject* context, IFunction* factoryCallback, IBaseObject** obj)
{
    OPENDAQ_PARAM_NOT_NULL(obj);

    return daqTry([&]
    {
        PropertyObjectPtr field = DeserializePropertyObject(
            serialized,
            context,
            factoryCallback,
            [](const SerializedObjectPtr&, const BaseObjectPtr&, const StringPtr&)
            {
                return createWithImplementation<IPropertyObject, CredentialFieldImpl>(Partial());
            });

        field.asPtr<IFreezable>().freeze();
        *obj = field.detach();
    });
}

OPENDAQ_DEFINE_CLASS_FACTORY_WITH_INTERFACE(LIBRARY_FACTORY, CredentialField, ICredentialField,
                                             IString*, id, CredentialFieldKind, kind, IString*, name, Bool, required, IDict*, metadata)

OPENDAQ_REGISTER_DESERIALIZE_FACTORY(CredentialFieldImpl)

END_NAMESPACE_OPENDAQ
