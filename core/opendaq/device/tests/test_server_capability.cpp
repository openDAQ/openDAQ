#include <coreobjects/property_factory.h>
#include <coreobjects/property_object_factory.h>
#include <coreobjects/property_object_internal_ptr.h>
#include <coreobjects/property_object_protected.h>
#include <coretypes/json_deserializer_factory.h>
#include <coretypes/json_serializer_factory.h>
#include <opendaq/address_info_factory.h>
#include <opendaq/context_factory.h>
#include <opendaq/device_info_factory.h>
#include <opendaq/device_type_factory.h>
#include <opendaq/transport_option_factory.h>
#include <testutils/testutils.h>
#include <testutils/transport_options.h>

BEGIN_NAMESPACE_OPENDAQ

class ServerCapabilityTest : public testing::Test
{
protected:
    ServerCapabilityConfigPtr capability = ServerCapability("protocol_id", "Protocol name", ProtocolType::Streaming);
};

TEST_F(ServerCapabilityTest, Factory)
{
    ASSERT_EQ(capability.getProtocolName(), "Protocol name");
    ASSERT_EQ(capability.getProtocolType(), ProtocolType::Streaming);
    ASSERT_EQ(capability.getConnectionString(), "");
    ASSERT_EQ(capability.getConnectionType(), "Unknown");
    ASSERT_EQ(capability.getCoreEventsEnabled(), false);
    ASSERT_EQ(capability.getAvailableTransportOptions().getCount(), 0u);
}

TEST_F(ServerCapabilityTest, SetGet)
{
    capability.addConnectionString("connection string").setConnectionType("connection type").setCoreEventsEnabled(true);
    ASSERT_EQ(capability.getProtocolName(), "Protocol name");
    ASSERT_EQ(capability.getProtocolType(), ProtocolType::Streaming);
    ASSERT_EQ(capability.getConnectionString(), "connection string");
    ASSERT_EQ(capability.getConnectionType(), "connection type");
    ASSERT_EQ(capability.getCoreEventsEnabled(), true);
}

TEST_F(ServerCapabilityTest, Freezable)
{
    ASSERT_FALSE(capability.isFrozen());
    ASSERT_NO_THROW(capability.freeze());
    ASSERT_TRUE(capability.isFrozen());

    ASSERT_THROW(capability.addConnectionString("String"), FrozenException);
    ASSERT_THROW(capability.setConnectionType("String"), FrozenException);
    ASSERT_THROW(capability.setCoreEventsEnabled(false), FrozenException);
    ASSERT_THROW(capability.setProtocolName("String"), FrozenException);
    ASSERT_THROW(capability.setAvailableTransportOptions(TransportOptionsById({TestTransportOption("plain", 7420)})), FrozenException);

    ASSERT_THROW(capability.addProperty(StringProperty("test_key", "test_value")), FrozenException);
}

TEST_F(ServerCapabilityTest, CustomProperties)
{
   SizeT defaultPropertiesCnt = capability.getAllProperties().getCount();

    capability.addProperty(StringProperty("Name", "Chell"));
    ASSERT_EQ(capability.getPropertyValue("Name"), "Chell");

    ASSERT_NO_THROW(capability.addProperty(IntProperty("Age", 999)));
    ASSERT_NO_THROW(capability.addProperty(FloatProperty("Height", 172.4)));
    ASSERT_NO_THROW(capability.addProperty(BoolProperty("IsAsleep", true)));

    ASSERT_EQ(capability.getAllProperties().getCount(), 4u + defaultPropertiesCnt);
}

TEST_F(ServerCapabilityTest, SerializeDeserialize)
{
    capability.addConnectionString("connection string").setConnectionType("connection type");

    const auto serializer = JsonSerializer();
    capability.serialize(serializer);
    const auto serializedCapability = serializer.getOutput();

    const auto deserializer = JsonDeserializer();
    const ServerCapabilityPtr newCapability = deserializer.deserialize(serializedCapability, nullptr, nullptr);

    ASSERT_EQ(newCapability.getProtocolId(), "protocol_id");
    ASSERT_EQ(newCapability.getProtocolName(), "Protocol name");
    ASSERT_EQ(newCapability.getProtocolType(), ProtocolType::Streaming);

    serializer.reset();
    newCapability.serialize(serializer);
    ASSERT_EQ(serializedCapability, serializer.getOutput());
}

TEST_F(ServerCapabilityTest, Clone)
{
    capability.addConnectionString("connection string");

    const ServerCapabilityPtr cloned = capability.asPtr<IPropertyObjectInternal>().clone();

    ASSERT_EQ(cloned.getProtocolId(), "protocol_id");
    ASSERT_EQ(cloned.getProtocolName(), "Protocol name");
    ASSERT_EQ(cloned.getProtocolType(), ProtocolType::Streaming);
    ASSERT_EQ(cloned.getConnectionString(), "connection string");
}

TEST_F(ServerCapabilityTest, SetTransportOptions)
{
    capability.setAvailableTransportOptions(TransportOptionsById(
        {TestTransportOption("wss", 7443, SecurityMode::Encrypted, True), TestTransportOption("tls", 7421), TestTransportOption("plain", 7420)}));
    const auto options = capability.getAvailableTransportOptions();
    ASSERT_EQ(options.getKeyList(), List<IString>("wss", "tls", "plain"));
    ASSERT_EQ(options.get("tls").getPort(), 7421);
    ASSERT_EQ(options.get("wss").getSecurityMode(), SecurityMode::Encrypted);
    ASSERT_TRUE(options.get("wss").getCertificateRequired());

    // The first option is the default one, whose port older clients read
    ASSERT_EQ(capability.getPort(), 7443);
    ASSERT_EQ(capability.getPropertyValue("Port"), 7443);

    capability.setAvailableTransportOptions(TransportOptionsById({TestTransportOption("plain", 7420), TestTransportOption("tls", 7421)}));
    ASSERT_EQ(capability.getAvailableTransportOptions().getKeyList(), List<IString>("plain", "tls"));
    ASSERT_EQ(capability.getPort(), 7420);
}

TEST_F(ServerCapabilityTest, SetTransportOptionsInvalid)
{
    capability.setAvailableTransportOptions(TransportOptionsById({TestTransportOption("plain", 7420)}));

    ASSERT_THROW(capability.setAvailableTransportOptions(nullptr), ArgumentNullException);
    ASSERT_THROW(capability.setAvailableTransportOptions(Dict<IString, IBaseObject>({{"plain", String("plain")}})), InvalidTypeException);
    ASSERT_THROW(capability.setAvailableTransportOptions(Dict<IBaseObject, IBaseObject>({{Integer(1), TestTransportOption("plain", 7420)}})),
                 InvalidTypeException);
    // The key must be the id of its option
    ASSERT_THROW(capability.setAvailableTransportOptions(Dict<IString, ITransportOption>({{"tls", TestTransportOption("plain", 7420)}})),
                 InvalidParameterException);
    ASSERT_EQ(capability.getAvailableTransportOptions().getKeyList(), List<IString>("plain"));
}

// The options change only through the setters of the capability
TEST_F(ServerCapabilityTest, TransportOptionsReadOnly)
{
    auto options = TransportOptionsById({TestTransportOption("tls", 7421, SecurityMode::Encrypted)});
    capability.setAvailableTransportOptions(options);

    options.set("plain", TestTransportOption("plain", 7420));
    ASSERT_THROW(capability.getAvailableTransportOptions().set("wss", TestTransportOption("wss", 7443)), FrozenException);
    ASSERT_THROW(capability.setPropertyValue("AvailableTransportOptions.tls.Port", 9000), FrozenException);
    ASSERT_EQ(capability.getAvailableTransportOptions().getKeyList(), List<IString>("tls"));
    ASSERT_EQ(capability.getAvailableTransportOptions().get("tls").getPort(), 7421);

    capability.freeze();
    ASSERT_THROW(capability.setAvailableTransportOptions(TransportOptionsById({TestTransportOption("plain", 7420)})), FrozenException);
    ASSERT_EQ(capability.getAvailableTransportOptions().getKeyList(), List<IString>("tls"));
}

TEST_F(ServerCapabilityTest, SerializeAndCloneTransportOptions)
{
    capability.setAvailableTransportOptions(
        TransportOptionsById({TestTransportOption("wss", 7443, SecurityMode::Encrypted, True), TestTransportOption("plain", 7420)}));

    const auto serializer = JsonSerializer();
    capability.serialize(serializer);
    const auto serializedCapability = serializer.getOutput();
    const ServerCapabilityPtr deserialized = JsonDeserializer().deserialize(serializedCapability, nullptr, nullptr);
    const ServerCapabilityPtr cloned = capability.asPtr<IPropertyObjectInternal>().clone();

    for (const auto& copy : {deserialized, cloned})
    {
        ASSERT_EQ(copy.getAvailableTransportOptions().getKeyList(), List<IString>("wss", "plain"));
        ASSERT_EQ(copy.getPort(), 7443);
    }

    serializer.reset();
    deserialized.serialize(serializer);
    ASSERT_EQ(serializedCapability, serializer.getOutput());
}

TEST_F(ServerCapabilityTest, SerializerBelowVersion4LeavesOutTransportOptions)
{
    capability.setAvailableTransportOptions(TransportOptionsById({TestTransportOption("tls", 7421)}));

    const auto serializer = JsonSerializerWithVersion(3);
    capability.serialize(serializer);
    const std::string serialized = serializer.getOutput().toStdString();
    ASSERT_EQ(serialized.find("TransportOption"), std::string::npos);

    const ServerCapabilityPtr deserialized = JsonDeserializer().deserialize(serialized, nullptr, nullptr);
    ASSERT_EQ(deserialized.getAvailableTransportOptions().getCount(), 0u);
    ASSERT_EQ(deserialized.getPort(), 7421);
}

// An entry that is not a transport option, as a peer of another version may send, is left out, even with the same properties
TEST_F(ServerCapabilityTest, EntryThatIsNotATransportOptionIsLeftOut)
{
    auto plain = PropertyObject();
    plain.addProperty(StringProperty("Id", "plain"));
    plain.addProperty(IntProperty("Port", 7420));

    auto container = PropertyObject();
    container.addProperty(ObjectProperty("plain", plain));
    container.addProperty(ObjectProperty("tls", TestTransportOption("tls", 7421).asPtr<IPropertyObject>()));

    capability.asPtr<IPropertyObjectProtected>()->setProtectedPropertyValue(String("AvailableTransportOptions"), container);

    ASSERT_EQ(capability.getAvailableTransportOptions().getKeyList(), List<IString>("tls"));
}

TEST_F(ServerCapabilityTest, PortExcludesTransportOptions)
{
    capability.setPort(1234);
    ASSERT_THROW(capability.setAvailableTransportOptions(TransportOptionsById({TestTransportOption("tls", 7421)})), InvalidStateException);
    capability.setAvailableTransportOptions(TransportOptionsById({}));
    ASSERT_EQ(capability.getAvailableTransportOptions().getCount(), 0u);
    ASSERT_EQ(capability.getPort(), 1234);
}

TEST_F(ServerCapabilityTest, TransportOptionsExcludePort)
{
    capability.setAvailableTransportOptions(TransportOptionsById({TestTransportOption("tls", 7421)}));
    ASSERT_THROW(capability.setPort(8000), InvalidStateException);
    ASSERT_EQ(capability.getPort(), 7421);

    capability.setAvailableTransportOptions(TransportOptionsById({}));
    ASSERT_EQ(capability.getPort(), -1);
    capability.setAvailableTransportOptions(TransportOptionsById({TestTransportOption("plain", 7420)}));
    ASSERT_EQ(capability.getPort(), 7420);
}

TEST_F(ServerCapabilityTest, ConnectionStringsAtPortOfFirstOption)
{
    capability.addConnectionString("daq.nd://127.0.0.1:7420/");
    capability.addConnectionString("daq://manufacturer_serial");
    capability.addAddressInfo(AddressInfoBuilder().setAddress("127.0.0.1").setType("IPv4").setConnectionString("daq.nd://127.0.0.1:7420/").build());

    capability.setAvailableTransportOptions(TransportOptionsById({TestTransportOption("plain", 7420), TestTransportOption("tls", 7421)}));
    ASSERT_EQ(capability.getConnectionStrings(), List<IString>("daq.nd://127.0.0.1:7420/", "daq://manufacturer_serial"));

    capability.addConnectionString("daq.nd://[::1]:7420/");
    capability.setConnectionString("daq.nd://10.0.0.1:7420/");
    capability.addAddressInfo(AddressInfoBuilder().setAddress("10.0.0.1").setType("IPv4").setConnectionString("daq.nd://10.0.0.1:7420/").build());
    ASSERT_EQ(capability.getConnectionString(), "daq.nd://10.0.0.1:7420/");
    ASSERT_EQ(capability.getAddressInfo().getCount(), 2u);
}

TEST_F(ServerCapabilityTest, ConnectionStringAtOtherPortIsRejected)
{
    capability.setAvailableTransportOptions(TransportOptionsById({TestTransportOption("plain", 7420), TestTransportOption("tls", 7421)}));
    capability.setConnectionString("daq.nd://127.0.0.1:7420/");

    ASSERT_THROW(capability.setConnectionString("daq.nd://10.0.0.1:7421/"), InvalidStateException);
    ASSERT_THROW(capability.addConnectionString("daq.nd://10.0.0.1:7421/"), InvalidStateException);
    ASSERT_THROW(capability.addAddressInfo(AddressInfoBuilder().setAddress("10.0.0.1").setType("IPv4").setConnectionString("daq.nd://10.0.0.1:7421/").build()),
                 InvalidStateException);

    ASSERT_EQ(capability.getConnectionString(), "daq.nd://127.0.0.1:7420/");
    ASSERT_EQ(capability.getConnectionStrings(), List<IString>("daq.nd://127.0.0.1:7420/"));
    ASSERT_EQ(capability.getAddressInfo().getCount(), 0u);
}

// The options cannot move the default to a port other than the one the connection strings name
TEST_F(ServerCapabilityTest, OptionsWithOtherDefaultPortAreRejected)
{
    const auto atPort = [](const StringPtr& connectionString, const StringPtr& addressInfoConnectionString)
    {
        ServerCapabilityConfigPtr capability = ServerCapability("protocol_id", "Protocol name", ProtocolType::Streaming)
            .setAvailableTransportOptions(TransportOptionsById({TestTransportOption("plain", 7420), TestTransportOption("tls", 7421)}));
        if (connectionString.assigned())
            capability.addConnectionString(connectionString);
        if (addressInfoConnectionString.assigned())
            capability.addAddressInfo(AddressInfoBuilder().setAddress("127.0.0.1").setType("IPv4").setConnectionString(addressInfoConnectionString).build());
        return capability;
    };

    for (const auto& capability : {atPort("daq.nd://127.0.0.1:7420/", nullptr), atPort(nullptr, "daq.nd://127.0.0.1:7420/")})
    {
        ASSERT_THROW(capability.setAvailableTransportOptions(TransportOptionsById({TestTransportOption("tls", 7421), TestTransportOption("plain", 7420)})),
                     InvalidStateException);
        ASSERT_EQ(capability.getAvailableTransportOptions().getKeyList(), List<IString>("plain", "tls"));
        ASSERT_EQ(capability.getPort(), 7420);

        capability.setAvailableTransportOptions(TransportOptionsById({TestTransportOption("plain", 7420)}));
        ASSERT_EQ(capability.getAvailableTransportOptions().getKeyList(), List<IString>("plain"));
    }
}

// A connection string that names no port is at the port of any option
TEST_F(ServerCapabilityTest, ConnectionStringWithoutPortIsAccepted)
{
    capability.addConnectionString("daq://manufacturer_serial");
    capability.setAvailableTransportOptions(TransportOptionsById({TestTransportOption("plain", 7420)}));
    capability.setAvailableTransportOptions(TransportOptionsById({TestTransportOption("tls", 7421)}));
    capability.addConnectionString("daq.nd://hostname/");
    ASSERT_EQ(capability.getPort(), 7421);
    ASSERT_EQ(capability.getConnectionStrings(), List<IString>("daq://manufacturer_serial", "daq.nd://hostname/"));
}

TEST_F(ServerCapabilityTest, ConnectionStringsKeepPortWithoutOptions)
{
    capability.setPort(1234);
    capability.addConnectionString("daq.nd://127.0.0.1:7000/");
    ASSERT_EQ(capability.getConnectionString(), "daq.nd://127.0.0.1:7000/");
}

END_NAMESPACE_OPENDAQ
