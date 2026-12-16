#include <gtest/gtest.h>
#include <opendaq/authentication_config_ptr.h>
#include <opendaq/authentication_method_factory.h>
#include <coreobjects/property_object_internal_ptr.h>
#include <coreobjects/property_object_factory.h>
#include <coreobjects/property_factory.h>

using AuthenticationConfigTest = testing::Test;

BEGIN_NAMESPACE_OPENDAQ

static AuthenticationConfigPtr MakeAuthenticationConfig(const DictPtr<IString, IAuthenticationMethod>& methods)
{
    return AuthenticationConfigPtr(AuthenticationConfig_Create(methods));
}

static DictPtr<IString, IAuthenticationMethod> AnonymousAndUserNamePasswordMethods()
{
    return Dict<IString, IAuthenticationMethod>({{StandardAnonymousId, StandardAnonymousAuthenticationMethod()},
                                                 {StandardUserNamePasswordId, StandardUserNamePasswordAuthenticationMethod()}});
}

TEST_F(AuthenticationConfigTest, DefaultsToFirstEntryToBeSelected)
{
    const auto methods = AnonymousAndUserNamePasswordMethods();
    const AuthenticationConfigPtr config = MakeAuthenticationConfig(methods);

    ASSERT_EQ(config.getAuthenticationMethod().getId(), StandardAnonymousId);
}

TEST_F(AuthenticationConfigTest, ThrowsOnEmptyOrUnassignedMethods)
{
    ASSERT_THROW(MakeAuthenticationConfig(nullptr), InvalidParameterException);
    ASSERT_THROW(MakeAuthenticationConfig(Dict<IString, IAuthenticationMethod>()), InvalidParameterException);
}

TEST_F(AuthenticationConfigTest, SetAuthenticationMethodSwitchesSelection)
{
    const AuthenticationConfigPtr config = MakeAuthenticationConfig(AnonymousAndUserNamePasswordMethods());

    config.setAuthenticationMethod(StandardUserNamePasswordId);

    ASSERT_EQ(config.getAuthenticationMethod().getId(), StandardUserNamePasswordId);
}

TEST_F(AuthenticationConfigTest, SetAuthenticationMethodThrowsOnUnknownId)
{
    const AuthenticationConfigPtr config = MakeAuthenticationConfig(AnonymousAndUserNamePasswordMethods());

    ASSERT_THROW(config.setAuthenticationMethod("NoSuchMethod"), NotFoundException);
}

TEST_F(AuthenticationConfigTest, SettingAuthenticationMethodResetsSuppliedCredential)
{
    const AuthenticationConfigPtr config = MakeAuthenticationConfig(AnonymousAndUserNamePasswordMethods());
    config.setAuthenticationMethod(StandardUserNamePasswordId);

    const auto credentials = Dict<IString, IString>({{"UserName", "john"}, {"Password", "secret"}});
    config.setSuppliedCredential(credentials);
    ASSERT_EQ(config.getSuppliedCredential(), credentials);

    config.setAuthenticationMethod(StandardAnonymousId);

    const auto emptyCredentials = Dict<IString, IString>();
    ASSERT_EQ(config.getSuppliedCredential(), emptyCredentials);
}

TEST_F(AuthenticationConfigTest, GetAvailableAuthenticationMethodsReturnsGivenSet)
{
    const auto methods = AnonymousAndUserNamePasswordMethods();
    const AuthenticationConfigPtr config = MakeAuthenticationConfig(methods);

    const auto availableMethods = config.getAvailableAuthenticationMethods();
    ASSERT_EQ(availableMethods.getKeyList(), List<IString>(StandardAnonymousId, StandardUserNamePasswordId));
    for (const auto& [id, method] : availableMethods)
        ASSERT_EQ(method.getId(), id);
}

TEST_F(AuthenticationConfigTest, SuppliedCredentialDefaultsEmpty)
{
    const AuthenticationConfigPtr config =
        MakeAuthenticationConfig(Dict<IString, IAuthenticationMethod>({{StandardUserNamePasswordId, StandardUserNamePasswordAuthenticationMethod()}}));

    const auto credential = config.getSuppliedCredential();
    const auto emptyCredentials = Dict<IString, IString>();
    ASSERT_TRUE(credential.assigned());
    ASSERT_EQ(credential, emptyCredentials);
}

TEST_F(AuthenticationConfigTest, SetSuppliedCredentialAcceptedWhenSatisfiesMethod)
{
    const AuthenticationConfigPtr config = MakeAuthenticationConfig(AnonymousAndUserNamePasswordMethods());
    config.setAuthenticationMethod(StandardUserNamePasswordId);

    const auto credentials = Dict<IString, IString>({{"UserName", "john"}, {"Password", "secret"}});
    config.setSuppliedCredential(credentials);

    ASSERT_EQ(config.getSuppliedCredential(), credentials);
}

TEST_F(AuthenticationConfigTest, SetSuppliedCredentialThrowsWhenMissingRequiredField)
{
    const AuthenticationConfigPtr config = MakeAuthenticationConfig(AnonymousAndUserNamePasswordMethods());
    config.setAuthenticationMethod(StandardUserNamePasswordId);

    ASSERT_THROW(config.setSuppliedCredential(Dict<IString, IString>({{"UserName", "john"}})), InvalidParameterException);
}

TEST_F(AuthenticationConfigTest, SetSuppliedCredentialEmptyClearsManually)
{
    const AuthenticationConfigPtr config = MakeAuthenticationConfig(AnonymousAndUserNamePasswordMethods());
    config.setAuthenticationMethod(StandardUserNamePasswordId);

    auto credentials = Dict<IString, IString>({{"UserName", "john"}, {"Password", "secret"}});
    ASSERT_NO_THROW(config.setSuppliedCredential(credentials));
    ASSERT_EQ(config.getSuppliedCredential(), credentials);

    credentials = Dict<IString, IString>();
    ASSERT_NO_THROW(config.setSuppliedCredential(credentials));
    ASSERT_EQ(config.getSuppliedCredential(), credentials);
}

TEST_F(AuthenticationConfigTest, SetSuppliedCredentialThrowsNotSupportedForAnon)
{
    const AuthenticationConfigPtr config = MakeAuthenticationConfig(AnonymousAndUserNamePasswordMethods());

    ASSERT_THROW(config.setSuppliedCredential(Dict<IString, IString>({{"Whatever", "value"}})), NotSupportedException);
}

TEST_F(AuthenticationConfigTest, GenericPropertyObjectAccess)
{
    const AuthenticationConfigPtr config = MakeAuthenticationConfig(AnonymousAndUserNamePasswordMethods());

    const PropertyObjectPtr configObject = config.asPtr<IPropertyObject>();

    ASSERT_EQ(configObject.getPropertyValue("AuthenticationMethod"), StandardAnonymousId);
    ASSERT_ANY_THROW(configObject.setPropertyValue("AuthenticationMethod", "TestUnknownMethodId"));

    configObject.setPropertyValue("AuthenticationMethod", StandardUserNamePasswordId);
    ASSERT_EQ(config.getAuthenticationMethod().getId(), StandardUserNamePasswordId);

    auto credentials = Dict<IString, IString>({{"UserName", "john"}, {"Password", "secret"}});
    configObject.setPropertyValue("SuppliedCredential", credentials);
    ASSERT_EQ(config.getSuppliedCredential(), credentials);

    ASSERT_THROW(configObject.setPropertyValue("SuppliedCredential", Dict<IString, IString>({{"UserName", "john"}})), InvalidParameterException);

    // A write of "AuthenticationMethod" resets the supplied credential, as the typed setter does
    configObject.setPropertyValue("AuthenticationMethod", StandardAnonymousId);
    ASSERT_EQ(config.getSuppliedCredential().getCount(), 0u);
}

TEST_F(AuthenticationConfigTest, Clone)
{
    const auto methods = AnonymousAndUserNamePasswordMethods();
    const AuthenticationConfigPtr config = MakeAuthenticationConfig(methods);
    config.setAuthenticationMethod(StandardUserNamePasswordId);
    const auto credentials = Dict<IString, IString>({{"UserName", "john"}, {"Password", "secret"}});
    config.setSuppliedCredential(credentials);

    const AuthenticationConfigPtr cloned = config.asPtr<IPropertyObjectInternal>().clone().asPtr<IAuthenticationConfig>();
    ASSERT_NE(cloned.getObject(), config.getObject());
    ASSERT_EQ(cloned.getAvailableAuthenticationMethods().getKeyList(), methods.getKeyList());
    ASSERT_EQ(cloned.getAuthenticationMethod().getId(), StandardUserNamePasswordId);
    ASSERT_EQ(cloned.getSuppliedCredential(), credentials);

    // The clone validates and resets the supplied credential as the original does
    ASSERT_THROW(cloned.setSuppliedCredential(Dict<IString, IString>({{"UserName", "john"}})), InvalidParameterException);
    cloned.setAuthenticationMethod(StandardAnonymousId);
    ASSERT_EQ(cloned.getSuppliedCredential().getCount(), 0u);

    // Changing the clone leaves the original as it was
    ASSERT_EQ(config.getAuthenticationMethod().getId(), StandardUserNamePasswordId);
    ASSERT_EQ(config.getSuppliedCredential(), credentials);
}

TEST_F(AuthenticationConfigTest, CloneAsChildPropertyObject)
{
    const AuthenticationConfigPtr config = MakeAuthenticationConfig(AnonymousAndUserNamePasswordMethods());
    auto parent = PropertyObject();
    parent.addProperty(ObjectProperty("AuthenticationConfig", config));
    const AuthenticationConfigPtr child = parent.getPropertyValue("AuthenticationConfig");
    child.setAuthenticationMethod(StandardUserNamePasswordId);

    const PropertyObjectPtr clonedParent = parent.asPtr<IPropertyObjectInternal>().clone();
    const AuthenticationConfigPtr clonedChild = clonedParent.getPropertyValue("AuthenticationConfig").asPtr<IAuthenticationConfig>();
    ASSERT_NE(clonedChild.getObject(), child.getObject());
    ASSERT_EQ(clonedChild.getAuthenticationMethod().getId(), StandardUserNamePasswordId);
}

TEST_F(AuthenticationConfigTest, SerializeDeserialize)
{
    const auto methods = AnonymousAndUserNamePasswordMethods();
    const AuthenticationConfigPtr config = MakeAuthenticationConfig(methods);
    config.setAuthenticationMethod(StandardUserNamePasswordId);
    config.setSuppliedCredential(Dict<IString, IString>());

    const auto serializer = JsonSerializer();
    config.serialize(serializer);
    const auto serialized = serializer.getOutput();

    const auto deserializer = JsonDeserializer();
    const AuthenticationConfigPtr newConfig = deserializer.deserialize(serialized, nullptr, nullptr);

    ASSERT_EQ(newConfig.getAuthenticationMethod().getId(), StandardUserNamePasswordId);
    const auto emptyCredentials = Dict<IString, IString>();
    ASSERT_EQ(newConfig.getSuppliedCredential(), emptyCredentials);

    // Deserialization rebuilds fresh `IAuthenticationMethod` instances rather than reusing the originals, and
    // `AuthenticationMethodImpl` has no value-based equality - compare each entry's own content instead.
    const auto deserializedMethods = newConfig.getAvailableAuthenticationMethods();
    const auto emptyFields = Dict<IString, ICredentialField>();
    ASSERT_EQ(deserializedMethods.getKeyList(), methods.getKeyList());
    ASSERT_EQ(deserializedMethods.get(StandardAnonymousId).getFields(), emptyFields);
    ASSERT_EQ(deserializedMethods.get(StandardUserNamePasswordId).getFields().getKeyList(), List<IString>("UserName", "Password"));

    serializer.reset();
    newConfig.serialize(serializer);
    ASSERT_EQ(serializer.getOutput(), serialized);
}

TEST_F(AuthenticationConfigTest, SerializeNeverWritesSuppliedCredential)
{
    const AuthenticationConfigPtr config = MakeAuthenticationConfig(AnonymousAndUserNamePasswordMethods());
    config.setAuthenticationMethod(StandardUserNamePasswordId);
    config.setSuppliedCredential(Dict<IString, IString>({{"UserName", "john"}, {"Password", "secret"}}));

    const auto serializer = JsonSerializer();
    config.serialize(serializer);
    const std::string serialized = serializer.getOutput();
    ASSERT_EQ(serialized.find("secret"), std::string::npos);

    const auto deserializer = JsonDeserializer();
    const AuthenticationConfigPtr newConfig = deserializer.deserialize(String(serialized), nullptr, nullptr);

    const auto emptyCredentials = Dict<IString, IString>();
    ASSERT_EQ(newConfig.getSuppliedCredential(), emptyCredentials);
}

static std::string SaveForUpdate(const AuthenticationConfigPtr& config)
{
    const auto serializer = JsonSerializer();
    config.asPtr<IUpdatable>().serializeForUpdate(serializer);
    return serializer.getOutput();
}

static void UpdateFromSaved(const AuthenticationConfigPtr& config, const std::string& saved)
{
    const auto update = [&config](const SerializedObjectPtr& serialized)
    {
        checkErrorInfo(config.asPtr<IUpdatable>()->updateInternal(serialized, nullptr));
    };
    JsonDeserializer().callCustomProc(update, String(saved));
}

TEST_F(AuthenticationConfigTest, UpdateFormHoldsOnlySelectedMethodId)
{
    const AuthenticationConfigPtr config = MakeAuthenticationConfig(AnonymousAndUserNamePasswordMethods());
    ASSERT_EQ(SaveForUpdate(config), R"({"__type":"AuthenticationConfig","propValues":{"AuthenticationMethod":"Anonymous"}})");

    config.setAuthenticationMethod(StandardUserNamePasswordId);
    config.setSuppliedCredential(Dict<IString, IString>({{"UserName", "john"}, {"Password", "secret"}}));
    ASSERT_EQ(SaveForUpdate(config), R"({"__type":"AuthenticationConfig","propValues":{"AuthenticationMethod":"UserNamePassword"}})");
}

TEST_F(AuthenticationConfigTest, UpdateSelectsSavedMethod)
{
    const AuthenticationConfigPtr source = MakeAuthenticationConfig(AnonymousAndUserNamePasswordMethods());
    const AuthenticationConfigPtr target = MakeAuthenticationConfig(Dict<IString, IAuthenticationMethod>(
        {{StandardUserNamePasswordId, StandardUserNamePasswordAuthenticationMethod()},
         {StandardAnonymousId, StandardAnonymousAuthenticationMethod()}}));
    ASSERT_EQ(target.getAuthenticationMethod().getId(), StandardUserNamePasswordId);

    UpdateFromSaved(target, SaveForUpdate(source));
    ASSERT_EQ(target.getAuthenticationMethod().getId(), StandardAnonymousId);
    ASSERT_EQ(target.getAvailableAuthenticationMethods().getCount(), 2u);
}

TEST_F(AuthenticationConfigTest, UpdateAcceptsFullForm)
{
    const AuthenticationConfigPtr source = MakeAuthenticationConfig(AnonymousAndUserNamePasswordMethods());
    source.setAuthenticationMethod(StandardUserNamePasswordId);
    const auto serializer = JsonSerializer();
    source.serialize(serializer);

    const AuthenticationConfigPtr target = MakeAuthenticationConfig(AnonymousAndUserNamePasswordMethods());
    UpdateFromSaved(target, serializer.getOutput());
    ASSERT_EQ(target.getAuthenticationMethod().getId(), StandardUserNamePasswordId);
}

TEST_F(AuthenticationConfigTest, UpdateWithUnsupportedMethodThrows)
{
    const AuthenticationConfigPtr source = MakeAuthenticationConfig(AnonymousAndUserNamePasswordMethods());
    source.setAuthenticationMethod(StandardUserNamePasswordId);

    const AuthenticationConfigPtr target =
        MakeAuthenticationConfig(Dict<IString, IAuthenticationMethod>({{StandardPinId, StandardPinAuthenticationMethod()}}));
    ASSERT_THROW(UpdateFromSaved(target, SaveForUpdate(source)), NotFoundException);
}

TEST_F(AuthenticationConfigTest, DeserializedUpdateFormListsNoMethods)
{
    const AuthenticationConfigPtr source = MakeAuthenticationConfig(AnonymousAndUserNamePasswordMethods());
    source.setAuthenticationMethod(StandardUserNamePasswordId);

    const AuthenticationConfigPtr config = JsonDeserializer().deserialize(String(SaveForUpdate(source)), nullptr, nullptr);
    ASSERT_EQ(config.getAvailableAuthenticationMethods().getCount(), 0u);
    ASSERT_EQ(config.getAuthenticationMethod().getId(), StandardUserNamePasswordId);
    ASSERT_EQ(config.getAuthenticationMethod().getFields().getCount(), 0u);
    ASSERT_EQ(config.getSuppliedCredential().getCount(), 0u);
}

TEST_F(AuthenticationConfigTest, DeserializedUpdateFormAcceptsAnyMethodAndCredential)
{
    const auto saved = SaveForUpdate(MakeAuthenticationConfig(AnonymousAndUserNamePasswordMethods()));
    const AuthenticationConfigPtr config = JsonDeserializer().deserialize(String(saved), nullptr, nullptr);

    const auto credential = Dict<IString, IString>({{"Field", "value"}});
    config.setAuthenticationMethod("Other");
    config.setSuppliedCredential(credential);
    ASSERT_EQ(config.getAuthenticationMethod().getId(), "Other");
    ASSERT_EQ(config.getSuppliedCredential(), credential);
    ASSERT_EQ(SaveForUpdate(config), R"({"__type":"AuthenticationConfig","propValues":{"AuthenticationMethod":"Other"}})");

    config.setAuthenticationMethod(StandardAnonymousId);
    ASSERT_EQ(config.getSuppliedCredential().getCount(), 0u);
}

TEST_F(AuthenticationConfigTest, DeserializeWithoutMethodIdThrows)
{
    ASSERT_THROW(JsonDeserializer().deserialize(R"({"__type":"AuthenticationConfig","propValues":{}})", nullptr, nullptr), DeserializeException);
}

TEST_F(AuthenticationConfigTest, MethodsAreReadOnlyPropertiesVisibleWhenSelected)
{
    const AuthenticationConfigPtr config = MakeAuthenticationConfig(AnonymousAndUserNamePasswordMethods());
    const PropertyObjectPtr configObject = config.asPtr<IPropertyObject>();

    ASSERT_TRUE(configObject.getProperty(StandardAnonymousId).getReadOnly());
    ASSERT_TRUE(configObject.getProperty(StandardUserNamePasswordId).getReadOnly());
    ASSERT_TRUE(configObject.getProperty(StandardAnonymousId).getVisible());
    ASSERT_FALSE(configObject.getProperty(StandardUserNamePasswordId).getVisible());

    config.setAuthenticationMethod(StandardUserNamePasswordId);
    ASSERT_FALSE(configObject.getProperty(StandardAnonymousId).getVisible());
    ASSERT_TRUE(configObject.getProperty(StandardUserNamePasswordId).getVisible());
}

TEST_F(AuthenticationConfigTest, ReservedMethodIdThrows)
{
    for (const auto& id : {"", "AuthenticationMethod", "SuppliedCredential", "Test.Method", "Test'Method"})
    {
        const auto methods = Dict<IString, IAuthenticationMethod>({{id, StandardAnonymousAuthenticationMethod()}});
        ASSERT_THROW(MakeAuthenticationConfig(methods), InvalidParameterException) << id;
    }
}

END_NAMESPACE_OPENDAQ
