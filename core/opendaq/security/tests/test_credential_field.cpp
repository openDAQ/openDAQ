#include <gtest/gtest.h>
#include <opendaq/credential_field_factory.h>
#include <coretypes/dictobject_factory.h>
#include <coreobjects/property_object_ptr.h>
#include <coreobjects/property_object_protected_ptr.h>
#include <coreobjects/property_object_internal_ptr.h>
#include "test_helpers.h"

using CredentialFieldTest = testing::Test;

BEGIN_NAMESPACE_OPENDAQ

TEST_F(CredentialFieldTest, FactoryDefaults)
{
    const CredentialFieldPtr field = CredentialField("Username", CredentialFieldKind::Text, "User name");
    const auto emptyMetadata = Dict<IString, IString>();

    ASSERT_EQ(field.getId(), "Username");
    ASSERT_EQ(field.getKind(), CredentialFieldKind::Text);
    ASSERT_EQ(field.getName(), "User name");
    ASSERT_EQ(field.getMetadata(), emptyMetadata);
    ASSERT_TRUE(field.isRequired());
}

TEST_F(CredentialFieldTest, FactoryWithParams)
{
    const auto metadata = Dict<IString, IString>({{"Extensions", "pem,key"}});

    const CredentialFieldPtr field =
        CredentialField("PrivateKeyFilePath", CredentialFieldKind::FilePath, "Private key file", False, metadata);

    ASSERT_EQ(field.getId(), "PrivateKeyFilePath");
    ASSERT_EQ(field.getKind(), CredentialFieldKind::FilePath);
    ASSERT_EQ(field.getName(), "Private key file");
    ASSERT_EQ(field.getMetadata(), metadata);
    ASSERT_FALSE(field.isRequired());
}

TEST_F(CredentialFieldTest, FactoryThrowsOnUnassignedParams)
{
    ASSERT_THROW(CredentialField(nullptr, CredentialFieldKind::Text, "User name"), InvalidParameterException);
    ASSERT_THROW(CredentialField("Username", CredentialFieldKind::Text, nullptr), InvalidParameterException);
    ASSERT_THROW(CredentialField("Username", CredentialFieldKind::Text, "User name", True, nullptr), InvalidParameterException);
}

TEST_F(CredentialFieldTest, SecretKind)
{
    const CredentialFieldPtr field = CredentialField("Password", CredentialFieldKind::Secret, "Password", False);

    ASSERT_EQ(field.getKind(), CredentialFieldKind::Secret);
    ASSERT_FALSE(field.isRequired());
}

TEST_F(CredentialFieldTest, SerializeDeserializeWithMetadata)
{
    const auto metadata = Dict<IString, IString>({{"Extensions", "pem,key"}});
    const CredentialFieldPtr field =
        CredentialField("PrivateKeyFilePath", CredentialFieldKind::FilePath, "Private key file", False, metadata);

    const auto serializer = JsonSerializer();
    field.serialize(serializer);
    const auto serialized = serializer.getOutput();

    const auto deserializer = JsonDeserializer();
    const CredentialFieldPtr newField = deserializer.deserialize(serialized, nullptr, nullptr);

    ASSERT_EQ(newField.getId(), "PrivateKeyFilePath");
    ASSERT_EQ(newField.getKind(), CredentialFieldKind::FilePath);
    ASSERT_EQ(newField.getName(), "Private key file");
    ASSERT_EQ(newField.getMetadata(), metadata);
    ASSERT_FALSE(newField.isRequired());

    serializer.reset();
    newField.serialize(serializer);
    ASSERT_EQ(serializer.getOutput(), serialized);
}

class CredentialFieldAllKindsTest : public CredentialFieldTest,
                                     public testing::WithParamInterface<std::tuple<CredentialFieldKind, bool>>
{
};

TEST_P(CredentialFieldAllKindsTest, SerializeDeserialize)
{
    const auto kind = std::get<0>(GetParam());
    const Bool required = std::get<1>(GetParam());
    const CredentialFieldPtr field = CredentialField("Id", kind, "Name", required);

    const auto serializer = JsonSerializer();
    field.serialize(serializer);

    const auto deserializer = JsonDeserializer();
    const CredentialFieldPtr newField = deserializer.deserialize(serializer.getOutput(), nullptr, nullptr);

    ASSERT_EQ(newField.getKind(), kind);
    ASSERT_EQ(newField.isRequired(), required);
}

INSTANTIATE_TEST_SUITE_P(
    AllKinds,
    CredentialFieldAllKindsTest,
    testing::Values(
        std::make_tuple(CredentialFieldKind::Text, true),
        std::make_tuple(CredentialFieldKind::Secret, false)
    )
);

// The metadata is copied, so the dictionary given to the factory is not frozen.
TEST_F(CredentialFieldTest, GivenMetadataStaysUnfrozen)
{
    auto metadata = Dict<IString, IString>({{"Extensions", "pem"}});
    const CredentialFieldPtr field = CredentialField("PrivateKeyFilePath", CredentialFieldKind::FilePath, "Private key file", True, metadata);

    ASSERT_NO_THROW(metadata.set("Extensions", "key"));
    ASSERT_EQ(field.getMetadata().get("Extensions"), "pem");
}

// The kind is saved as its name.
TEST_F(CredentialFieldTest, KindIsSavedAsName)
{
    const CredentialFieldPtr field = CredentialField("TestFieldId", CredentialFieldKind::Secret, "Test field name");

    ASSERT_EQ(field.asPtr<IPropertyObject>().getPropertyValue("Kind"), "Secret");
}

// A kind unknown to this version fails the deserialization.
TEST_F(CredentialFieldTest, UnknownKindFailsDeserialization)
{
    const CredentialFieldPtr field = CredentialField("TestFieldId", CredentialFieldKind::Secret, "Test field name");
    const auto serializer = JsonSerializer();
    field.serialize(serializer);
    std::string serialized = serializer.getOutput();
    const auto kindPosition = serialized.find("\"Secret\"");
    ASSERT_NE(kindPosition, std::string::npos);
    serialized.replace(kindPosition, std::string("\"Secret\"").size(), "\"TestUnknownKind\"");

    ASSERT_THROW(JsonDeserializer().deserialize(String(serialized), nullptr, nullptr), InvalidParameterException);
}

// A credential field is an immutable property object - frozen, with all its properties read-only, the metadata included.
// The same holds for a created, a cloned and a deserialized field.
class CredentialFieldImmutabilityTest : public testing::TestWithParam<test_helpers::ObjectOrigin>
{
protected:
    // Test values only, with the kind, "required" and the metadata all non-default
    static CredentialFieldPtr createField()
    {
        return CredentialField("TestFieldId",
                               CredentialFieldKind::FilePath,
                               "Test field name",
                               False,
                               Dict<IString, IString>({{"TestKey1", "TestValue1"}, {"TestKey2", "TestValue2"}}));
    }

    CredentialFieldPtr obtainField() const
    {
        return test_helpers::obtainObject(GetParam(), createField());
    }
};

TEST_P(CredentialFieldImmutabilityTest, KeepsValues)
{
    const CredentialFieldPtr field = obtainField();
    const auto expectedMetadata = Dict<IString, IString>({{"TestKey1", "TestValue1"}, {"TestKey2", "TestValue2"}});

    ASSERT_EQ(field.getId(), "TestFieldId");
    ASSERT_EQ(field.getKind(), CredentialFieldKind::FilePath);
    ASSERT_EQ(field.getName(), "Test field name");
    ASSERT_FALSE(field.isRequired());
    ASSERT_EQ(field.getMetadata(), expectedMetadata);
}

TEST_P(CredentialFieldImmutabilityTest, IsFrozenWithReadOnlyProperties)
{
    const PropertyObjectPtr fieldObject = obtainField().asPtr<IPropertyObject>();

    ASSERT_TRUE(fieldObject.isFrozen());
    for (const auto& property : fieldObject.getAllProperties())
        ASSERT_TRUE(property.getReadOnly()) << property.getName();
}

TEST_P(CredentialFieldImmutabilityTest, SettersThrow)
{
    const PropertyObjectPtr fieldObject = obtainField().asPtr<IPropertyObject>();

    ASSERT_THROW(fieldObject.setPropertyValue("Name", "OtherTestFieldName"), FrozenException);
    ASSERT_THROW(fieldObject.asPtr<IPropertyObjectProtected>().setProtectedPropertyValue("Name", "OtherTestFieldName"), FrozenException);
    ASSERT_THROW(fieldObject.addProperty(StringProperty("OtherTestProperty", "")), FrozenException);
}

TEST_P(CredentialFieldImmutabilityTest, MetadataIsFrozen)
{
    const CredentialFieldPtr field = obtainField();

    ASSERT_THROW(field.getMetadata().set("TestKey1", "OtherTestValue"), FrozenException);
}

INSTANTIATE_TEST_SUITE_P(ObjectOrigins,
                         CredentialFieldImmutabilityTest,
                         testing::Values(test_helpers::ObjectOrigin::Created,
                                         test_helpers::ObjectOrigin::Cloned,
                                         test_helpers::ObjectOrigin::Deserialized),
                         test_helpers::objectOriginName);

END_NAMESPACE_OPENDAQ
