#include <opendaq/authentication_config_impl.h>
#include <opendaq/authentication_method_factory.h>
#include <coreobjects/property_factory.h>
#include <coreobjects/eval_value_factory.h>
#include <coreobjects/property_object_internal_ptr.h>
#include <coretypes/listobject_factory.h>
#include <coretypes/dictobject_factory.h>
#include <coretypes/stringobject_factory.h>
#include <coretypes/serialized_object_ptr.h>
#include <coretypes/serializer_ptr.h>
#include <coretypes/function_ptr.h>
#include <coretypes/ctutils.h>
#include <coretypes/formatter.h>
#include <fmt/format.h>
#include <opendaq/authentication_config_ptr.h>
#include <opendaq/authentication_method_internal_ptr.h>
#include <algorithm>

BEGIN_NAMESPACE_OPENDAQ

namespace authentication_config
{
static constexpr const char* AuthenticationMethodPropertyName = "AuthenticationMethod";
static constexpr const char* SuppliedCredentialPropertyName = "SuppliedCredential";
static constexpr const char* PropValuesKey = "propValues";
static constexpr const char* PropertiesKey = "properties";

// A method is a property named by its id, and is made visible by an expression that quotes the id
static bool isAuthenticationMethodIdReserved(const StringPtr& id)
{
    const std::string value = id;
    return value.empty() || value == AuthenticationMethodPropertyName || value == SuppliedCredentialPropertyName ||
           value.find_first_of(".'") != std::string::npos;
}

static StringPtr savedAuthenticationMethodId(const SerializedObjectPtr& saved)
{
    if (!saved.hasKey(PropValuesKey))
        return nullptr;

    const auto values = saved.readSerializedObject(PropValuesKey);
    return values.hasKey(AuthenticationMethodPropertyName) ? values.readString(AuthenticationMethodPropertyName) : nullptr;
}
}

AuthenticationConfigImpl::AuthenticationConfigImpl(const DictPtr<IString, IAuthenticationMethod>& authenticationMethods)
    : Super()
{
    if (!authenticationMethods.assigned() || authenticationMethods.getCount() == 0)
    {
        DAQ_THROW_EXCEPTION(InvalidParameterException, "At least one authentication method must be supplied when creating an authentication config");
    }

    auto ids = List<IString>();
    for (const auto& [id, authenticationMethod] : authenticationMethods)
    {
        if (authentication_config::isAuthenticationMethodIdReserved(id))
        {
            DAQ_THROW_EXCEPTION(InvalidParameterException, R"(Authentication method ID "{}" is reserved)", id);
        }
        ids.pushBack(id);
    }

    Super::addProperty(StringPropertyBuilder(authentication_config::AuthenticationMethodPropertyName, ids[0]).setSelectionValues(ids).build());
    Super::addProperty(DictProperty(authentication_config::SuppliedCredentialPropertyName, Dict<IString, IString>()));

    for (const auto& [id, authenticationMethod] : authenticationMethods)
    {
        // A copy - a property object value is owned by its parent, so the methods given (e.g. a type's) are not shared
        const auto visible = EvalValue(fmt::format("${} == '{}'", authentication_config::AuthenticationMethodPropertyName, id));
        Super::addProperty(ObjectPropertyBuilder(id, authenticationMethod.asPtr<IPropertyObjectInternal>().clone())
                               .setReadOnly(true)
                               .setVisible(visible)
                               .build());
    }
}

AuthenticationConfigImpl::AuthenticationConfigImpl(Partial)
    : Super()
{
}

ListPtr<IString> AuthenticationConfigImpl::authenticationMethodIds()
{
    const ListPtr<IString> ids = objPtr.getProperty(authentication_config::AuthenticationMethodPropertyName).getSelectionValues();
    return ids.assigned() ? ids : List<IString>();
}

bool AuthenticationConfigImpl::listsAuthenticationMethods()
{
    return authenticationMethodIds().getCount() > 0;
}

DictPtr<IString, IAuthenticationMethod> AuthenticationConfigImpl::onGetAvailableAuthenticationMethods()
{
    auto authenticationMethods = Dict<IString, IAuthenticationMethod>();
    for (const auto& id : authenticationMethodIds())
        authenticationMethods.set(id, objPtr.getPropertyValue(id).asPtr<IAuthenticationMethod>());
    authenticationMethods.freeze();
    return authenticationMethods;
}

AuthenticationMethodPtr AuthenticationConfigImpl::onGetAuthenticationMethod()
{
    const StringPtr selectedId = objPtr.getPropertyValue(authentication_config::AuthenticationMethodPropertyName);
    if (!listsAuthenticationMethods())
        return AuthenticationMethod(selectedId, Dict<IString, ICredentialField>(), "");

    return objPtr.getPropertyValue(selectedId);
}

ErrCode AuthenticationConfigImpl::getAvailableAuthenticationMethods(IDict** authenticationMethods)
{
    OPENDAQ_PARAM_NOT_NULL(authenticationMethods);

    return daqTry([&] { *authenticationMethods = onGetAvailableAuthenticationMethods().detach(); });
}

ErrCode AuthenticationConfigImpl::setAuthenticationMethod(IString* authenticationMethodId)
{
    OPENDAQ_PARAM_NOT_NULL(authenticationMethodId);

    const StringPtr idPtr = StringPtr::Borrow(authenticationMethodId);

    Bool available{};
    OPENDAQ_RETURN_IF_FAILED(daqTry([&]
    {
        const auto ids = authenticationMethodIds();
        available = ids.getCount() == 0 || std::find(ids.begin(), ids.end(), idPtr) != ids.end();
    }));
    if (!available)
    {
        return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_NOTFOUND,
                                   fmt::format("\"{}\" is not one of this config's available authentication methods", idPtr));
    }
    return this->setPropertyValue(String(authentication_config::AuthenticationMethodPropertyName), authenticationMethodId);
}

ErrCode AuthenticationConfigImpl::getAuthenticationMethod(IAuthenticationMethod** authenticationMethod)
{
    OPENDAQ_PARAM_NOT_NULL(authenticationMethod);

    return daqTry([&] { *authenticationMethod = onGetAuthenticationMethod().detach(); });
}

ErrCode AuthenticationConfigImpl::setSuppliedCredential(IDict* credential)
{
    OPENDAQ_PARAM_NOT_NULL(credential);

    return setPropertyValue(String(authentication_config::SuppliedCredentialPropertyName), credential);
}

ErrCode AuthenticationConfigImpl::getSuppliedCredential(IDict** credential)
{
    OPENDAQ_PARAM_NOT_NULL(credential);

    return daqTry([&]
    {
        DictPtr<IString, IString> value = objPtr.getPropertyValue(authentication_config::SuppliedCredentialPropertyName);
        *credential = value.detach();
        return OPENDAQ_SUCCESS;
    });
}

ErrCode AuthenticationConfigImpl::clone(IPropertyObject** cloned)
{
    OPENDAQ_PARAM_NOT_NULL(cloned);

    return daqTry([&]
    {
        auto lock = getRecursiveConfigLock2();
        auto obj = createWithImplementation<IPropertyObject, AuthenticationConfigImpl>(Partial());
        dynamic_cast<AuthenticationConfigImpl*>(obj.getObject())->configureClonedMembers(getCloneParameters());
        *cloned = obj.detach();
    });
}

ErrCode AuthenticationConfigImpl::setPropertySelectionValue(IString* propertyName, IBaseObject* value)
{
    const ErrCode errCode = Super::setPropertySelectionValue(propertyName, value);
    OPENDAQ_RETURN_IF_FAILED(errCode);

    return onPropertyValueChanged(StringPtr::Borrow(propertyName));
}

ErrCode AuthenticationConfigImpl::setProtectedPropertyValue(IString* propertyName, IBaseObject* value)
{
    const ErrCode errCode = Super::setProtectedPropertyValue(propertyName, value);
    OPENDAQ_RETURN_IF_FAILED(errCode);

    return onPropertyValueChanged(StringPtr::Borrow(propertyName));
}

ErrCode AuthenticationConfigImpl::onPropertyValueChanged(const StringPtr& name)
{
    if (name != authentication_config::AuthenticationMethodPropertyName)
        return OPENDAQ_SUCCESS;

    return Super::setProtectedPropertyValue(String(authentication_config::SuppliedCredentialPropertyName), Dict<IString, IString>());
}

ErrCode AuthenticationConfigImpl::setPropertyValue(IString* propertyName, IBaseObject* value)
{
    const StringPtr name = StringPtr::Borrow(propertyName);

    if (name == authentication_config::SuppliedCredentialPropertyName)
    {
        return daqTry([&]
        {
            const BaseObjectPtr valuePtr = BaseObjectPtr::Borrow(value);
            const DictPtr<IString, IString> credential = valuePtr.asPtr<IDict>();
            if (credential.getCount() > 0 && listsAuthenticationMethods())
            {
                const AuthenticationMethodPtr selected = onGetAuthenticationMethod();
                if (!selected.asPtr<IAuthenticationMethodInternal>().acceptsCredentials(credential))
                {
                    DAQ_THROW_EXCEPTION(InvalidParameterException,
                                        "Supplied credential is missing one or more fields required by the currently selected "
                                        "authentication method \"{}\"",
                                        selected.getId());
                }
            }

            return Super::setPropertyValue(propertyName, value);
        });
    }

    const ErrCode errCode = Super::setPropertyValue(propertyName, value);
    OPENDAQ_RETURN_IF_FAILED(errCode);

    return onPropertyValueChanged(name);
}

ErrCode AuthenticationConfigImpl::serializeForUpdate(ISerializer* serializer)
{
    OPENDAQ_PARAM_NOT_NULL(serializer);

    return daqTry([&]
    {
        const StringPtr selectedId = objPtr.getPropertyValue(authentication_config::AuthenticationMethodPropertyName);
        const auto serializerPtr = SerializerPtr::Borrow(serializer);

        serializerPtr.startTaggedObject(objPtr.asPtr<ISerializable>());
        serializerPtr.key(authentication_config::PropValuesKey);
        serializerPtr.startObject();
        serializerPtr.key(authentication_config::AuthenticationMethodPropertyName);
        serializerPtr.writeString(selectedId);
        serializerPtr.endObject();
        serializerPtr.endObject();
    });
}

ErrCode AuthenticationConfigImpl::serializePropertyValue(const StringPtr& name,
                                                         const ObjectPtr<IBaseObject>& value,
                                                         ISerializer* serializer,
                                                         bool forUpdate)
{
    if (name == authentication_config::SuppliedCredentialPropertyName)
        return OPENDAQ_SUCCESS;

    return Super::serializePropertyValue(name, value, serializer, forUpdate);
}

ErrCode AuthenticationConfigImpl::updateInternal(ISerializedObject* obj, IBaseObject* /*context*/)
{
    OPENDAQ_PARAM_NOT_NULL(obj);

    Bool isFrozenObj;
    OPENDAQ_RETURN_IF_FAILED(isFrozen(&isFrozenObj));
    if (isFrozenObj)
        return OPENDAQ_IGNORED;

    return daqTry([&]
    {
        StringPtr id = authentication_config::savedAuthenticationMethodId(SerializedObjectPtr::Borrow(obj));
        if (!id.assigned())
            id = objPtr.getProperty(authentication_config::AuthenticationMethodPropertyName).getDefaultValue();
        checkErrorInfo(setAuthenticationMethod(id));
    });
}

ErrCode AuthenticationConfigImpl::getSerializeId(ConstCharPtr* id) const
{
    *id = SerializeId();
    return OPENDAQ_SUCCESS;
}

ConstCharPtr AuthenticationConfigImpl::SerializeId()
{
    return "AuthenticationConfig";
}

ErrCode AuthenticationConfigImpl::Deserialize(ISerializedObject* serialized, IBaseObject* context, IFunction* factoryCallback, IBaseObject** obj)
{
    OPENDAQ_PARAM_NOT_NULL(serialized);
    OPENDAQ_PARAM_NOT_NULL(obj);

    return daqTry([&]
    {
        const auto serializedPtr = SerializedObjectPtr::Borrow(serialized);
        if (!serializedPtr.hasKey(authentication_config::PropertiesKey))
        {
            *obj = createFromSaved(serializedPtr).detach();
            return;
        }

        const auto createConfig = [](const SerializedObjectPtr&, const BaseObjectPtr&, const StringPtr&)
        {
            return createWithImplementation<IPropertyObject, AuthenticationConfigImpl>(Partial());
        };

        *obj = Super::DeserializePropertyObject(serialized, context, factoryCallback, createConfig).detach();
    });
}

PropertyObjectPtr AuthenticationConfigImpl::createFromSaved(const SerializedObjectPtr& saved)
{
    const auto id = authentication_config::savedAuthenticationMethodId(saved);
    if (!id.assigned())
        DAQ_THROW_EXCEPTION(DeserializeException, "The saved authentication config has no authentication method id");

    auto config = createWithImplementation<IPropertyObject, AuthenticationConfigImpl>(Partial());
    config.addProperty(StringProperty(authentication_config::AuthenticationMethodPropertyName, id));
    config.addProperty(DictProperty(authentication_config::SuppliedCredentialPropertyName, Dict<IString, IString>()));
    return config;
}

OPENDAQ_DEFINE_CLASS_FACTORY_WITH_INTERFACE(
    LIBRARY_FACTORY, AuthenticationConfig, IAuthenticationConfig,
    IDict*, authenticationMethods
)

OPENDAQ_REGISTER_DESERIALIZE_FACTORY(AuthenticationConfigImpl)

END_NAMESPACE_OPENDAQ
