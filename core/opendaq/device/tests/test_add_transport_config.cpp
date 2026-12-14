#include <gtest/gtest.h>
#include <opendaq/add_transport_config_impl.h>
#include <opendaq/add_transport_config_private_ptr.h>
#include <opendaq/device_info_factory.h>
#include <opendaq/transport_option_factory.h>
#include <coreobjects/property_factory.h>
#include <coreobjects/property_object_internal_ptr.h>
#include <coretypes/json_serializer_factory.h>
#include <coretypes/json_deserializer_factory.h>

BEGIN_NAMESPACE_OPENDAQ

class AddTransportConfigTest : public testing::Test
{
protected:
    AddTransportConfigPtr config = createConfig(createOptions({{"plain", 7420}, {"ws-tls", 7421}}));

    static AddTransportConfigPtr createConfig(const DictPtr<IString, ITransportOption>& transportOptions)
    {
        return createWithImplementation<IAddTransportConfig, AddTransportConfigImpl>(transportOptions);
    }

    static DictPtr<IString, ITransportOption> createOptions(const std::vector<std::pair<std::string, Int>>& idsAndPorts)
    {
        auto options = Dict<IString, ITransportOption>();
        for (const auto& [id, port] : idsAndPorts)
            options.set(id, TransportOptionBuilder(id).setPort(port).build());
        return options;
    }

    static ServerCapabilityPtr createCapability(const DictPtr<IString, ITransportOption>& transportOptions)
    {
        if (!transportOptions.assigned())
            return nullptr;
        return ServerCapability("cap", "cap", ProtocolType::Configuration).setAvailableTransportOptions(transportOptions);
    }

    static void expectSelection(const AddTransportConfigPtr& config, const std::string& id, Int port)
    {
        ASSERT_EQ(config.getTransportOption().getId(), id);
        ASSERT_EQ(config.getPort(), port);
    }

    static void expectPortSet(const AddTransportConfigPtr& config, bool portSet)
    {
        ASSERT_EQ(config.asPtr<IAddTransportConfigPrivate>().isPortSet(), portSet);
    }

    static void expectTransportOptionSet(const AddTransportConfigPtr& config, bool optionSet)
    {
        ASSERT_EQ(config.asPtr<IAddTransportConfigPrivate>().isTransportOptionSet(), optionSet);
    }

    static void expectOptionsFrozen(const AddTransportConfigPtr& config)
    {
        const PropertyObjectPtr container = config.asPtr<IPropertyObject>().getPropertyValue("AvailableTransportOptions");
        ASSERT_THROW(container.addProperty(IntProperty("Other", 0)), FrozenException);
        ASSERT_TRUE(container.getPropertyValue("plain").isFrozen());
    }

    static std::string serialize(const AddTransportConfigPtr& config)
    {
        const auto serializer = JsonSerializer();
        config.asPtr<ISerializable>().serialize(serializer);
        return serializer.getOutput();
    }
};

TEST_F(AddTransportConfigTest, Defaults)
{
    const auto options = config.getAvailableTransportOptions();
    ASSERT_EQ(options.getKeyList(), List<IString>("plain", "ws-tls"));
    ASSERT_TRUE(options.isFrozen());
    expectOptionsFrozen(config);
    expectSelection(config, "plain", 7420);
    expectPortSet(config, false);
    expectTransportOptionSet(config, false);
}

TEST_F(AddTransportConfigTest, TransportOptionWrittenWithItsCurrentValueIsSet)
{
    config.setTransportOption("plain");
    expectTransportOptionSet(config, true);

    config.setTransportOption(nullptr);
    expectSelection(config, "plain", 7420);
    expectTransportOptionSet(config, false);

    config.asPtr<IPropertyObject>().setPropertyValue("TransportOption", "ws-tls");
    expectTransportOptionSet(config, true);

    config.asPtr<IPropertyObject>().clearPropertyValue("TransportOption");
    expectSelection(config, "plain", 7420);
    expectTransportOptionSet(config, false);
}

TEST_F(AddTransportConfigTest, PortCanBeSetWithoutTransportOption)
{
    config.setPort(9000);
    expectSelection(config, "plain", 9000);
    expectPortSet(config, true);
    expectTransportOptionSet(config, false);

    config.setTransportOption("ws-tls");
    config.setTransportOption(nullptr);
    expectSelection(config, "plain", 9000);
    expectPortSet(config, true);
    expectTransportOptionSet(config, false);
}

TEST_F(AddTransportConfigTest, PortFollowsSelectedOption)
{
    config.setTransportOption("ws-tls");
    expectSelection(config, "ws-tls", 7421);
    expectPortSet(config, false);

    config.setPort(9000);
    config.setTransportOption("plain");
    expectSelection(config, "plain", 9000);
    expectPortSet(config, true);

    config.setPort(-1);
    expectSelection(config, "plain", 7420);
    expectPortSet(config, false);

    config.setPort(9000);
    config.asPtr<IPropertyObject>().clearPropertyValue("Port");
    expectSelection(config, "plain", 7420);
    expectPortSet(config, false);
}

TEST_F(AddTransportConfigTest, PortWrittenWithItsCurrentValueIsSet)
{
    config.setTransportOption("plain");
    config.setPort(7420);
    config.setTransportOption("ws-tls");
    expectSelection(config, "ws-tls", 7420);
    expectPortSet(config, true);
}

TEST_F(AddTransportConfigTest, PropertyViewMatchesTypedGetters)
{
    const auto obj = config.asPtr<IPropertyObject>();
    obj.setPropertyValue("TransportOption", "ws-tls");
    obj.setPropertyValue("Port", 7420);
    expectSelection(config, "ws-tls", 7420);
    ASSERT_EQ(obj.getPropertyValue("Port"), 7420);
    expectPortSet(config, true);

    obj.setPropertyValue("Port", -1);
    expectSelection(config, "ws-tls", 7421);
    ASSERT_EQ(obj.getPropertyValue("Port"), 7421);
    expectPortSet(config, false);
}

TEST_F(AddTransportConfigTest, InvalidSelection)
{
    ASSERT_THROW(config.setTransportOption("wss"), NotFoundException);
    expectSelection(config, "plain", 7420);
}

TEST_F(AddTransportConfigTest, InvalidPort)
{
    ASSERT_THROW(config.setPort(65536), InvalidParameterException);
    expectPortSet(config, false);
}

TEST_F(AddTransportConfigTest, InvalidOptions)
{
    ASSERT_THROW(createConfig(Dict<IString, ITransportOption>()), InvalidParameterException);

    auto options = Dict<IString, ITransportOption>();
    options.set("plain", TransportOptionBuilder("ws-tls").build());
    ASSERT_THROW(createConfig(options), InvalidParameterException);
}

TEST_F(AddTransportConfigTest, CreateListsTypeOptionsFilteredByCapability)
{
    const auto typeOptions = createOptions({{"plain", 7420}, {"ws-tls", 7421}, {"wss", 7414}});
    for (const auto& capabilityOptions :
         {DictPtr<IString, ITransportOption>(), Dict<IString, ITransportOption>(), createOptions({{"other", 9000}})})
        ASSERT_EQ(
            AddTransportConfigImpl::Create(typeOptions, createCapability(capabilityOptions)).getAvailableTransportOptions().getKeyList(),
            List<IString>("plain", "ws-tls", "wss"));

    const auto created =
        AddTransportConfigImpl::Create(typeOptions, createCapability(createOptions({{"wss", 8414}, {"other", 9000}, {"plain", 8420}})));

    const auto options = created.getAvailableTransportOptions();
    ASSERT_EQ(options.getKeyList(), List<IString>("plain", "wss"));
    ASSERT_EQ(options.get("wss").getPort(), 8414);
    expectSelection(created, "plain", 8420);
}

TEST_F(AddTransportConfigTest, CreateWithoutTypeOptionsReturnsNull)
{
    ASSERT_FALSE(AddTransportConfigImpl::Create(Dict<IString, ITransportOption>()).assigned());
    ASSERT_FALSE(AddTransportConfigImpl::Create(nullptr).assigned());
}

TEST_F(AddTransportConfigTest, Clone)
{
    config.setTransportOption("ws-tls");
    config.setPort(9000);

    const AddTransportConfigPtr cloned = config.asPtr<IPropertyObjectInternal>().clone().asPtr<IAddTransportConfig>();

    expectSelection(cloned, "ws-tls", 9000);
    expectPortSet(cloned, true);
    ASSERT_EQ(cloned.getAvailableTransportOptions().getKeyList(), List<IString>("plain", "ws-tls"));
    expectOptionsFrozen(cloned);

    cloned.setPort(-1);
    expectTransportOptionSet(cloned, true);
    cloned.setTransportOption("plain");
    expectSelection(cloned, "plain", 7420);
    expectSelection(config, "ws-tls", 9000);
}

TEST_F(AddTransportConfigTest, SerializeRoundTrip)
{
    const auto roundTrip = [](const AddTransportConfigPtr& source)
    {
        const auto serialized = serialize(source);
        return JsonDeserializer().deserialize(serialized).asPtr<IAddTransportConfig>();
    };
    expectTransportOptionSet(roundTrip(config), false);

    config.setTransportOption("ws-tls");
    const AddTransportConfigPtr deserialized = roundTrip(config);

    expectSelection(deserialized, "ws-tls", 7421);
    expectPortSet(deserialized, false);
    expectTransportOptionSet(deserialized, true);
    ASSERT_EQ(deserialized.getAvailableTransportOptions().getKeyList(), List<IString>("plain", "ws-tls"));
    expectOptionsFrozen(deserialized);

    deserialized.setTransportOption("plain");
    expectSelection(deserialized, "plain", 7420);

    config.setTransportOption("plain");
    expectTransportOptionSet(roundTrip(config), true);

    config.setTransportOption(nullptr);
    config.setPort(9000);
    const auto portOnly = roundTrip(config);
    expectSelection(portOnly, "plain", 9000);
    expectTransportOptionSet(portOnly, false);
}

END_NAMESPACE_OPENDAQ
