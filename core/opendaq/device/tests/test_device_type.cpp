#include <opendaq/device_type_factory.h>
#include <opendaq/component_type_builder_factory.h>
#include <testutils/testutils.h>
#include <testutils/transport_options.h>
#include <coretypes/json_serializer_factory.h>
#include <coretypes/json_deserializer_factory.h>
#include <opendaq/transport_option_impl.h>
#include <opendaq/transport_selection_properties.h>
#include <coreobjects/property_object_factory.h>
#include <coreobjects/property_factory.h>
#include <coreobjects/property_object_internal_ptr.h>

using DeviceTypeTest = testing::Test;

BEGIN_NAMESPACE_OPENDAQ

TEST_F(DeviceTypeTest, TransportOptions)
{
    ASSERT_EQ(DeviceType("id", "name", "description", "prefix").getAvailableTransportOptions().getCount(), 0u);
    ASSERT_EQ(DeviceTypeBuilder().setId("id").build().getAvailableTransportOptions().getCount(), 0u);

    auto options = TransportOptionsById({TestTransportOption("tls", 7421, SecurityMode::Encrypted), TestTransportOption("plain", 7420)});
    const auto builder = DeviceTypeBuilder()
                             .setId("id")
                             .setAvailableTransportOptions(TransportOptionsById({TestTransportOption("https", 443)}))
                             .setAvailableTransportOptions(options);

    // The builder and the type keep a copy: changing the dictionary afterwards changes nothing
    options.set("wss", TestTransportOption("wss", 7443));
    ASSERT_EQ(builder.getAvailableTransportOptions().getKeyList(), List<IString>("tls", "plain"));

    const DeviceTypePtr type = builder.build();
    ASSERT_EQ(type.getAvailableTransportOptions().getKeyList(), List<IString>("tls", "plain"));
    ASSERT_EQ(type.getAvailableTransportOptions().get("tls").getSecurityMode(), SecurityMode::Encrypted);
    ASSERT_THROW(type.getAvailableTransportOptions().set("wss", TestTransportOption("wss", 7443)), FrozenException);

    // The type does not add the selection properties to the default config: the module declares them
    ASSERT_FALSE(type.createDefaultConfig().hasProperty(TransportOptionConfigProperty));
    ASSERT_FALSE(type.createDefaultConfig().hasProperty(PortConfigProperty));
}

TEST_F(DeviceTypeTest, BuilderSetTransportOptionsInvalid)
{
    const auto builder = DeviceTypeBuilder();

    ASSERT_THROW(builder.setAvailableTransportOptions(nullptr), ArgumentNullException);
    ASSERT_THROW(builder.setAvailableTransportOptions(Dict<IString, IBaseObject>({{"plain", String("plain")}})), InvalidTypeException);
    ASSERT_THROW(builder.setAvailableTransportOptions(Dict<IBaseObject, IBaseObject>({{Integer(1), TestTransportOption("plain", 7420)}})),
                 InvalidTypeException);
    // The key must be the id of its option
    ASSERT_THROW(builder.setAvailableTransportOptions(Dict<IString, ITransportOption>({{"tls", TestTransportOption("plain", 7420)}})),
                 InvalidValueException);
    ASSERT_EQ(builder.getAvailableTransportOptions().getCount(), 0u);
}

TEST_F(DeviceTypeTest, SerializeDeserializeTransportOptions)
{
    const DeviceTypePtr type =
        DeviceTypeBuilder()
            .setId("id")
            .setName("name")
            .setConnectionStringPrefix("prefix")
            .setAvailableTransportOptions(
                TransportOptionsById({TestTransportOption("wss", 7443, SecurityMode::Encrypted, True), TestTransportOption("plain", 7420)}))
            .build();

    const auto serializer = JsonSerializer();
    type.serialize(serializer);
    const auto serializedType = serializer.getOutput();
    const DeviceTypePtr newType = JsonDeserializer().deserialize(serializedType, nullptr, nullptr);

    const auto options = newType.getAvailableTransportOptions();
    ASSERT_EQ(options.getKeyList(), List<IString>("wss", "plain"));
    ASSERT_EQ(options.get("wss").getPort(), 7443);
    ASSERT_EQ(options.get("wss").getSecurityMode(), SecurityMode::Encrypted);
    ASSERT_TRUE(options.get("wss").getCertificateRequired());

    serializer.reset();
    newType.serialize(serializer);
    ASSERT_EQ(serializedType, serializer.getOutput());
}

// Types without transport options serialize exactly as an older SDK did, and the older format deserializes to no options
TEST_F(DeviceTypeTest, SerializeWithoutTransportOptions)
{
    const auto serializer = JsonSerializer();
    DeviceType("id", "name", "description", "prefix").serialize(serializer);
    const auto serializedType = serializer.getOutput();
    ASSERT_EQ(std::string(serializedType).find("availableTransportOptions"), std::string::npos);

    const DeviceTypePtr newType = JsonDeserializer().deserialize(serializedType, nullptr, nullptr);
    ASSERT_EQ(newType.getAvailableTransportOptions().getCount(), 0u);
}

END_NAMESPACE_OPENDAQ
