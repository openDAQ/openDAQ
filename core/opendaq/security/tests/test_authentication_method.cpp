#include <gtest/gtest.h>
#include <opendaq/authentication_method_factory.h>
#include <opendaq/authentication_method_internal_ptr.h>
#include <coreobjects/property_object_ptr.h>
#include <coreobjects/property_object_protected_ptr.h>
#include <coreobjects/property_object_internal_ptr.h>
#include "test_helpers.h"

using AuthenticationMethodTest = testing::Test;

BEGIN_NAMESPACE_OPENDAQ

TEST_F(AuthenticationMethodTest, FactoryNoFields)
{
    const auto emptyFields = Dict<IString, ICredentialField>();
    const AuthenticationMethodPtr method = AuthenticationMethod("AnonymousTest", emptyFields, "No credentials required");

    ASSERT_EQ(method.getId(), "AnonymousTest");
    ASSERT_EQ(method.getFields(), emptyFields);
    ASSERT_EQ(method.getDescription(), "No credentials required");
}

TEST_F(AuthenticationMethodTest, FactoryThrowsOnUnassignedParams)
{
    ASSERT_THROW(AuthenticationMethod(nullptr, Dict<IString, ICredentialField>(), "No credentials required"), InvalidParameterException);
    ASSERT_THROW(AuthenticationMethod("AnonymousTest", nullptr, "No credentials required"), InvalidParameterException);
    ASSERT_THROW(AuthenticationMethod("AnonymousTest", Dict<IString, ICredentialField>(), nullptr), InvalidParameterException);
}

TEST_F(AuthenticationMethodTest, FactoryWithFields)
{
    const auto fields = Dict<IString, ICredentialField>(
        {{"UserName", CredentialField("UserName", CredentialFieldKind::Text, "User name")},
         {"Password", CredentialField("Password", CredentialFieldKind::Secret, "Password")}});

    const AuthenticationMethodPtr method = AuthenticationMethod("UserNamePasswordTest", fields, "Username and password");

    ASSERT_EQ(method.getId(), "UserNamePasswordTest");
    ASSERT_EQ(method.getDescription(), "Username and password");
    const auto methodFields = method.getFields();
    ASSERT_EQ(methodFields.getKeyList(), List<IString>("UserName", "Password"));
    ASSERT_EQ(methodFields.get("UserName").getKind(), CredentialFieldKind::Text);
    ASSERT_EQ(methodFields.get("Password").getKind(), CredentialFieldKind::Secret);
}

// The method holds copies of the given fields - a property object value is owned by its parent, so they are not shared.
TEST_F(AuthenticationMethodTest, HoldsCopiesOfGivenFields)
{
    const auto fields = Dict<IString, ICredentialField>(
        {{"TestFieldA", CredentialField("TestFieldA", CredentialFieldKind::Text, "Test field A name")}});
    const AuthenticationMethodPtr method = AuthenticationMethod("TestMethodId", fields, "Test method description");

    ASSERT_NE(method.getFields().get("TestFieldA").getObject(), fields.get("TestFieldA").getObject());
}

TEST_F(AuthenticationMethodTest, SerializeDeserialize)
{
    const auto fields = Dict<IString, ICredentialField>(
        {{"Pin", CredentialField("Pin", CredentialFieldKind::Secret, "PIN code")}});
    const AuthenticationMethodPtr method = AuthenticationMethod("PinTest", fields, "PIN code");

    const auto serializer = JsonSerializer();
    method.serialize(serializer);
    const auto serialized = serializer.getOutput();

    const auto deserializer = JsonDeserializer();
    const AuthenticationMethodPtr newMethod = deserializer.deserialize(serialized, nullptr, nullptr);

    ASSERT_EQ(newMethod.getId(), "PinTest");
    ASSERT_EQ(newMethod.getDescription(), "PIN code");
    ASSERT_EQ(newMethod.getFields().getKeyList(), List<IString>("Pin"));
    ASSERT_EQ(newMethod.getFields().get("Pin").getKind(), CredentialFieldKind::Secret);

    serializer.reset();
    newMethod.serialize(serializer);
    ASSERT_EQ(serializer.getOutput(), serialized);
}

TEST_F(AuthenticationMethodTest, StandardMethods)
{
    const auto anonymous = StandardAnonymousAuthenticationMethod();
    const auto emptyFields = Dict<IString, ICredentialField>();
    ASSERT_EQ(anonymous.getId(), StandardAnonymousId);
    ASSERT_EQ(anonymous.getFields(), emptyFields);

    const auto userNamePassword = StandardUserNamePasswordAuthenticationMethod();
    const auto userNamePasswordFields = userNamePassword.getFields();
    ASSERT_EQ(userNamePassword.getId(), StandardUserNamePasswordId);
    ASSERT_EQ(userNamePasswordFields.getKeyList(), List<IString>("UserName", "Password"));
    ASSERT_EQ(userNamePasswordFields.get("UserName").getKind(), CredentialFieldKind::Text);
    ASSERT_EQ(userNamePasswordFields.get("Password").getKind(), CredentialFieldKind::Secret);

    const auto pin = StandardPinAuthenticationMethod();
    const auto pinFields = pin.getFields();
    ASSERT_EQ(pin.getId(), StandardPinId);
    ASSERT_EQ(pinFields.getKeyList(), List<IString>("Pin"));
    ASSERT_EQ(pinFields.get("Pin").getKind(), CredentialFieldKind::Secret);

    const auto privateKeyFile = StandardPrivateKeyFileAuthenticationMethod();
    const auto privateKeyFileFields = privateKeyFile.getFields();
    ASSERT_EQ(privateKeyFile.getId(), StandardPrivateKeyFileId);
    ASSERT_EQ(privateKeyFileFields.getKeyList(), List<IString>("PrivateKeyFilePath"));
    const auto privateKeyField = privateKeyFileFields.get("PrivateKeyFilePath");
    const auto expectedPrivateKeyFileMetadata = Dict<IString, IString>({{"Extensions", "pem,key"}});
    ASSERT_EQ(privateKeyField.getKind(), CredentialFieldKind::FilePath);
    ASSERT_EQ(privateKeyField.getMetadata(), expectedPrivateKeyFileMetadata);
}

TEST_F(AuthenticationMethodTest, CredentialAcceptionThrowsOnUnassignedParams)
{
    ASSERT_THROW(StandardUserNamePasswordAuthenticationMethod().asPtr<IAuthenticationMethodInternal>().acceptsCredentials(nullptr),
                 ArgumentNullException);
}

TEST_F(AuthenticationMethodTest, CredentialAcceptionThrowsOnMethodWithNoFields)
{
    const auto method = StandardAnonymousAuthenticationMethod().asPtr<IAuthenticationMethodInternal>();

    ASSERT_THROW(method.acceptsCredentials(Dict<IString, IString>()), NotSupportedException);
    ASSERT_THROW(method.acceptsCredentials(Dict<IString, IString>({{"Whatever", "value"}})), NotSupportedException);
}

TEST_F(AuthenticationMethodTest, CredentialAcceptionByStandardMethod)
{
    const auto method = StandardUserNamePasswordAuthenticationMethod().asPtr<IAuthenticationMethodInternal>();

    ASSERT_FALSE(method.acceptsCredentials(Dict<IString, IString>({{"Password", "qwerty"}}))); // Missing Required Value
    ASSERT_FALSE(method.acceptsCredentials(Dict<IString, IString>({{"UserName", ""}, {"Password", "qwerty"}}))); // Empty Required Value
    ASSERT_TRUE(method.acceptsCredentials(Dict<IString, IString>({{"UserName", "john"}, {"Password", "qwerty"}}))); // All Required Fields Present
}

TEST_F(AuthenticationMethodTest, CredentialAcceptionNonRequiredFieldIgnored)
{
    const auto fields = Dict<IString, ICredentialField>(
        {{"UserName", CredentialField("UserName", CredentialFieldKind::Text, "User name")},
         {"Field", CredentialField("Field", CredentialFieldKind::Text, "Field", False)}});
    const auto method = AuthenticationMethod("CustomTest", fields, "Custom method").asPtr<IAuthenticationMethodInternal>();

    ASSERT_TRUE(method.acceptsCredentials(Dict<IString, IString>({{"UserName", "john"}})));
}

// A method whose fields are all optional accepts empty credential.
TEST_F(AuthenticationMethodTest, CredentialAcceptionAllFieldsOptional)
{
    const auto fields = Dict<IString, ICredentialField>(
        {{"Field", CredentialField("Field", CredentialFieldKind::Text, "Field", False)}});
    const auto method = AuthenticationMethod("AllOptionalTest", fields, "All fields optional").asPtr<IAuthenticationMethodInternal>();

    ASSERT_TRUE(method.acceptsCredentials(Dict<IString, IString>()));
    ASSERT_TRUE(method.acceptsCredentials(Dict<IString, IString>({{"Field", ""}})));
}

// A field id is the name of a property of the "Fields" object, so it can't contain a '.'.
TEST_F(AuthenticationMethodTest, FieldIdWithDotThrows)
{
    const auto fields = Dict<IString, ICredentialField>({{"User.Name", CredentialField("User.Name", CredentialFieldKind::Text, "User name")}});

    ASSERT_THROW(AuthenticationMethod("Test", fields, "Test"), InvalidParameterException);
}

// An authentication method is an immutable property object - frozen, with read-only properties. Its credential fields are
// the read-only children of the frozen "Fields" object, in declaration order. The same holds for a created, a cloned and
// a deserialized method.
class AuthenticationMethodImmutabilityTest : public testing::TestWithParam<test_helpers::ObjectOrigin>
{
protected:
    // Test values only: a field of each kind, both required and optional, one with metadata, and not in alphabetical order,
    // so that the declaration order is distinguishable from a sorted one
    static AuthenticationMethodPtr createMethod()
    {
        const auto fields = Dict<IString, ICredentialField>(
            {{"TestFieldC", CredentialField("TestFieldC", CredentialFieldKind::Text, "Test field C name")},
             {"TestFieldA", CredentialField("TestFieldA", CredentialFieldKind::Secret, "Test field A name")},
             {"TestFieldB",
              CredentialField("TestFieldB",
                              CredentialFieldKind::FilePath,
                              "Test field B name",
                              False,
                              Dict<IString, IString>({{"TestKey", "TestValue"}}))}});
        return AuthenticationMethod("TestMethodId", fields, "Test method description");
    }

    AuthenticationMethodPtr obtainMethod() const
    {
        return test_helpers::obtainObject(GetParam(), createMethod());
    }
};

TEST_P(AuthenticationMethodImmutabilityTest, KeepsValues)
{
    const AuthenticationMethodPtr method = obtainMethod();

    ASSERT_EQ(method.getId(), "TestMethodId");
    ASSERT_EQ(method.getDescription(), "Test method description");

    const auto fields = method.getFields();
    ASSERT_EQ(fields.getKeyList(), List<IString>("TestFieldC", "TestFieldA", "TestFieldB"));

    const CredentialFieldPtr fieldC = fields.get("TestFieldC");
    ASSERT_EQ(fieldC.getId(), "TestFieldC");
    ASSERT_EQ(fieldC.getKind(), CredentialFieldKind::Text);
    ASSERT_EQ(fieldC.getName(), "Test field C name");
    ASSERT_TRUE(fieldC.isRequired());
    ASSERT_EQ(fieldC.getMetadata().getCount(), 0u);

    const CredentialFieldPtr fieldA = fields.get("TestFieldA");
    ASSERT_EQ(fieldA.getId(), "TestFieldA");
    ASSERT_EQ(fieldA.getKind(), CredentialFieldKind::Secret);
    ASSERT_EQ(fieldA.getName(), "Test field A name");
    ASSERT_TRUE(fieldA.isRequired());
    ASSERT_EQ(fieldA.getMetadata().getCount(), 0u);

    const CredentialFieldPtr fieldB = fields.get("TestFieldB");
    const auto expectedMetadata = Dict<IString, IString>({{"TestKey", "TestValue"}});
    ASSERT_EQ(fieldB.getId(), "TestFieldB");
    ASSERT_EQ(fieldB.getKind(), CredentialFieldKind::FilePath);
    ASSERT_EQ(fieldB.getName(), "Test field B name");
    ASSERT_FALSE(fieldB.isRequired());
    ASSERT_EQ(fieldB.getMetadata(), expectedMetadata);
}

TEST_P(AuthenticationMethodImmutabilityTest, IsFrozenWithReadOnlyProperties)
{
    const PropertyObjectPtr methodObject = obtainMethod().asPtr<IPropertyObject>();

    ASSERT_TRUE(methodObject.isFrozen());
    for (const auto& property : methodObject.getAllProperties())
        ASSERT_TRUE(property.getReadOnly()) << property.getName();
}

TEST_P(AuthenticationMethodImmutabilityTest, SettersThrow)
{
    const PropertyObjectPtr methodObject = obtainMethod().asPtr<IPropertyObject>();

    ASSERT_THROW(methodObject.setPropertyValue("Description", "OtherTestMethodDescription"), FrozenException);
    ASSERT_THROW(methodObject.asPtr<IPropertyObjectProtected>().setProtectedPropertyValue("Description", "OtherTestMethodDescription"), FrozenException);
    ASSERT_THROW(methodObject.addProperty(StringProperty("OtherTestProperty", "")), FrozenException);
}

TEST_P(AuthenticationMethodImmutabilityTest, FieldsObjectIsFrozenWithReadOnlyFieldsInDeclarationOrder)
{
    const PropertyObjectPtr fieldsObject = obtainMethod().asPtr<IPropertyObject>().getPropertyValue("Fields");

    ASSERT_TRUE(fieldsObject.isFrozen());
    const auto fieldProperties = fieldsObject.getAllProperties();
    ASSERT_EQ(fieldProperties.getCount(), 3u);
    ASSERT_EQ(fieldProperties[0].getName(), "TestFieldC");
    ASSERT_EQ(fieldProperties[1].getName(), "TestFieldA");
    ASSERT_EQ(fieldProperties[2].getName(), "TestFieldB");
    for (const auto& property : fieldProperties)
        ASSERT_TRUE(property.getReadOnly()) << property.getName();
    ASSERT_THROW(fieldsObject.addProperty(StringProperty("OtherTestFieldId", "")), FrozenException);
}

// The fields dictionary returned by the method is frozen, and so is each field in it.
TEST_P(AuthenticationMethodImmutabilityTest, FieldsAreFrozen)
{
    auto fields = obtainMethod().getFields();

    ASSERT_THROW(fields.remove("TestFieldA"), FrozenException);
    for (const auto& [fieldId, field] : fields)
        ASSERT_TRUE(field.asPtr<IPropertyObject>().isFrozen()) << fieldId;
}

INSTANTIATE_TEST_SUITE_P(ObjectOrigins,
                         AuthenticationMethodImmutabilityTest,
                         testing::Values(test_helpers::ObjectOrigin::Created,
                                         test_helpers::ObjectOrigin::Cloned,
                                         test_helpers::ObjectOrigin::Deserialized),
                         test_helpers::objectOriginName);

END_NAMESPACE_OPENDAQ
