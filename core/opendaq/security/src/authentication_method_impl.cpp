#include <opendaq/authentication_method_impl.h>
#include <opendaq/authentication_method_factory.h>
#include <coreobjects/property_factory.h>
#include <coreobjects/property_object_factory.h>
#include <coreobjects/property_object_internal_ptr.h>
#include <coretypes/dictobject_factory.h>
#include <coretypes/serialized_object_ptr.h>
#include <coretypes/function_ptr.h>
#include <coretypes/ctutils.h>
#include <coretypes/exceptions.h>

BEGIN_NAMESPACE_OPENDAQ

namespace authentication_method
{
static constexpr const char* Id = "Id";
static constexpr const char* Description = "Description";
static constexpr const char* Fields = "Fields";
}

AuthenticationMethodImpl::AuthenticationMethodImpl(const StringPtr& id, const DictPtr<IString, ICredentialField>& fields, const StringPtr& description)
    : Super()
{
    if (!id.assigned())
    {
        DAQ_THROW_EXCEPTION(InvalidParameterException, "Authentication method id must be assigned");
    }
    if (!fields.assigned())
    {
        DAQ_THROW_EXCEPTION(InvalidParameterException, "Authentication method fields must be assigned");
    }
    if (!description.assigned())
    {
        DAQ_THROW_EXCEPTION(InvalidParameterException, "Authentication method description must be assigned");
    }

    auto fieldsObject = PropertyObject();
    for (const auto& [fieldId, field] : fields)
    {
        if (std::string(fieldId).find('.') != std::string::npos)
        {
            DAQ_THROW_EXCEPTION(InvalidParameterException, "Credential field id \"{}\" must not contain '.'", fieldId);
        }
        fieldsObject.addProperty(ObjectPropertyBuilder(fieldId, field.asPtr<IPropertyObjectInternal>().clone()).setReadOnly(true).build());
    }

    initProperties();
    checkErrorInfo(Super::setProtectedPropertyValue(String(authentication_method::Fields), fieldsObject));
    checkErrorInfo(Super::setProtectedPropertyValue(String(authentication_method::Id), id));
    checkErrorInfo(Super::setProtectedPropertyValue(String(authentication_method::Description), description));

    objPtr.getPropertyValue(authentication_method::Fields).asPtr<IFreezable>().freeze();
    freeze();
}

AuthenticationMethodImpl::AuthenticationMethodImpl(Partial)
    : Super()
{
    initProperties();
}

// "Fields" defaults to an empty object - the fields are its value, so that the constructor and the deserialization
// create the same object
void AuthenticationMethodImpl::initProperties()
{
    Super::addProperty(StringPropertyBuilder(authentication_method::Id, "").setReadOnly(true).build());
    Super::addProperty(StringPropertyBuilder(authentication_method::Description, "").setReadOnly(true).build());
    Super::addProperty(ObjectPropertyBuilder(authentication_method::Fields, PropertyObject()).setReadOnly(true).build());
}

ErrCode AuthenticationMethodImpl::getId(IString** id)
{
    OPENDAQ_PARAM_NOT_NULL(id);

    return daqTry([&] { *id = objPtr.getPropertyValue(authentication_method::Id).asPtr<IString>().detach(); });
}

DictPtr<IString, ICredentialField> AuthenticationMethodImpl::onGetFields()
{
    const PropertyObjectPtr fieldsObject = objPtr.getPropertyValue(authentication_method::Fields);

    auto fields = Dict<IString, ICredentialField>();
    for (const auto& property : fieldsObject.getAllProperties())
        fields.set(property.getName(), fieldsObject.getPropertyValue(property.getName()).asPtr<ICredentialField>());
    fields.freeze();
    return fields;
}

ErrCode AuthenticationMethodImpl::getFields(IDict** fields)
{
    OPENDAQ_PARAM_NOT_NULL(fields);

    return daqTry([&] { *fields = onGetFields().detach(); });
}

ErrCode AuthenticationMethodImpl::getDescription(IString** description)
{
    OPENDAQ_PARAM_NOT_NULL(description);

    return daqTry([&] { *description = objPtr.getPropertyValue(authentication_method::Description).asPtr<IString>().detach(); });
}

ErrCode AuthenticationMethodImpl::acceptsCredentials(IDict* credentials, Bool* accepts)
{
    OPENDAQ_PARAM_NOT_NULL(accepts);
    OPENDAQ_PARAM_NOT_NULL(credentials);

    return daqTry([&]
    {
        const DictPtr<IString, IString> credentialsPtr = DictPtr<IString, IString>::Borrow(credentials);
        const auto fields = onGetFields();

        if (fields.getCount() == 0)
        {
            DAQ_THROW_EXCEPTION(NotSupportedException,
                                "Authentication method \"{}\" has no credential fields - credential values do not apply to it",
                                objPtr.getPropertyValue(authentication_method::Id));
        }

        for (const auto& [fieldId, field] : fields)
        {
            if (!field.isRequired())
                continue;

            if (!credentialsPtr.hasKey(fieldId))
            {
                *accepts = False;
                return OPENDAQ_SUCCESS;
            }

            const StringPtr value = credentialsPtr.get(fieldId);
            if (!value.assigned() || value.getLength() == 0)
            {
                *accepts = False;
                return OPENDAQ_SUCCESS;
            }
        }

        *accepts = True;
        return OPENDAQ_SUCCESS;
    });
}

// The clone is immutable as well
ErrCode AuthenticationMethodImpl::clone(IPropertyObject** cloned)
{
    OPENDAQ_PARAM_NOT_NULL(cloned);

    return daqTry([&]
    {
        const AuthenticationMethodPtr method = objPtr.asPtr<IAuthenticationMethod>();
        *cloned = createWithImplementation<IPropertyObject, AuthenticationMethodImpl>(method.getId(), method.getFields(), method.getDescription())
                      .detach();
    });
}

ErrCode AuthenticationMethodImpl::getSerializeId(ConstCharPtr* id) const
{
    *id = SerializeId();
    return OPENDAQ_SUCCESS;
}

ConstCharPtr AuthenticationMethodImpl::SerializeId()
{
    return "AuthenticationMethod";
}

ErrCode AuthenticationMethodImpl::Deserialize(ISerializedObject* serialized, IBaseObject* context, IFunction* factoryCallback, IBaseObject** obj)
{
    OPENDAQ_PARAM_NOT_NULL(obj);

    return daqTry([&]
    {
        PropertyObjectPtr method = DeserializePropertyObject(
            serialized,
            context,
            factoryCallback,
            [](const SerializedObjectPtr&, const BaseObjectPtr&, const StringPtr&)
            {
                return createWithImplementation<IPropertyObject, AuthenticationMethodImpl>(Partial());
            });

        method.getPropertyValue(authentication_method::Fields).asPtr<IFreezable>().freeze();
        method.asPtr<IFreezable>().freeze();
        *obj = method.detach();
    });
}

OPENDAQ_DEFINE_CLASS_FACTORY_WITH_INTERFACE(LIBRARY_FACTORY, AuthenticationMethod, IAuthenticationMethod, IString*, id, IDict*, fields, IString*, description)

OPENDAQ_REGISTER_DESERIALIZE_FACTORY(AuthenticationMethodImpl)

END_NAMESPACE_OPENDAQ
