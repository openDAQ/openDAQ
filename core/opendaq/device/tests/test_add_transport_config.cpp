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

    static ServerCapabilityPtr createCapability(Int port)
    {
        return ServerCapability("cap", "cap", ProtocolType::Configuration).setPort(port);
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

    static std::string save(const AddTransportConfigPtr& config)
    {
        const auto serializer = JsonSerializer();
        config.asPtr<IUpdatable>().serializeForUpdate(serializer);
        return serializer.getOutput();
    }

    static AddTransportConfigPtr bind(const std::string& saved,
                                      const DictPtr<IString, ITransportOption>& typeOptions,
                                      const DictPtr<IString, ITransportOption>& capabilityOptions = nullptr)
    {
        const auto capability = createCapability(capabilityOptions);
        AddTransportConfigPtr config;
        const auto bindSaved = [&](const SerializedObjectPtr& obj) { config = AddTransportConfigImpl::Bind(obj, typeOptions, capability); };
        JsonDeserializer().callCustomProc(bindSaved, saved);
        return config;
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

    const auto capability = createCapability(createOptions({{"wss", 8414}, {"other", 9000}, {"plain", 8420}}));
    const auto created = AddTransportConfigImpl::Create(typeOptions, capability);

    const auto options = created.getAvailableTransportOptions();
    ASSERT_EQ(options.getKeyList(), List<IString>("plain", "wss"));
    ASSERT_EQ(options.get("wss").getPort(), 8414);
    ASSERT_NE(options.get("wss").getObject(), capability.getAvailableTransportOptions().get("wss").getObject());
    expectSelection(created, "plain", 8420);
}

TEST_F(AddTransportConfigTest, CreateListsFirstTypeOptionAtResolvedPort)
{
    const auto typeOptions = config.getAvailableTransportOptions();
    const auto expectFirstOptionAt = [&](const ServerCapabilityPtr& capability, Int addressPort, Int port)
    {
        const auto created = AddTransportConfigImpl::Create(typeOptions, capability, addressPort);
        const auto options = created.getAvailableTransportOptions();
        ASSERT_EQ(options.getKeyList(), List<IString>("plain", "ws-tls"));
        ASSERT_EQ(options.get("ws-tls").getPort(), 7421);
        expectSelection(created, "plain", port);
        expectPortSet(created, false);
        expectTransportOptionSet(created, false);
    };

    expectFirstOptionAt(createCapability(8500), -1, 8500);
    expectFirstOptionAt(nullptr, 7500, 7500);
    expectFirstOptionAt(createCapability(createOptions({{"ws-tls", 8421}})), 7500, 7500);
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

TEST_F(AddTransportConfigTest, SavedFormHoldsOnlyExplicitSelectionOnceAndLeavesOutOptionsAndUnsetPort)
{
    const auto expectSaved = [&](const std::string& id)
    {
        const std::string key = R"("TransportOption")";
        size_t count = 0;
        const auto saved = save(config);
        for (auto pos = saved.find(key); pos != std::string::npos; pos = saved.find(key, pos + key.size()))
            ++count;

        ASSERT_EQ(count, id.empty() ? 0u : 1u);
        if (!id.empty())
            ASSERT_NE(saved.find(fmt::format(R"("TransportOption":"{}")", id)), std::string::npos);
        ASSERT_EQ(saved.find("SecurityMode"), std::string::npos);
        ASSERT_EQ(saved.find("AvailableTransportOptions"), std::string::npos);
        ASSERT_EQ(saved.find(R"("Port")"), std::string::npos);
    };

    expectSaved("");

    config.setTransportOption("plain");
    expectSaved("plain");

    config.setTransportOption("ws-tls");
    expectSaved("ws-tls");

    config.setPort(9000);
    config.asPtr<IPropertyObject>().setPropertyValue("Port", -1);
    expectSaved("ws-tls");
}

TEST_F(AddTransportConfigTest, ClearRestoresDefaultSelection)
{
    config.setTransportOption("ws-tls");
    config.asPtr<IPropertyObject>().clearPropertyValue("TransportOption");

    expectSelection(config, "plain", 7420);
    ASSERT_EQ(save(config).find("TransportOption"), std::string::npos);
}

TEST_F(AddTransportConfigTest, ClearedOptionReadsAsFirstOptionListedAfterLoad)
{
    const auto typeOptions = config.getAvailableTransportOptions();
    config.setTransportOption("plain");

    const auto loaded = bind(save(config), typeOptions, createOptions({{"ws-tls", 8421}}));
    ASSERT_EQ(loaded.getAvailableTransportOptions().getKeyList(), List<IString>("plain", "ws-tls"));

    loaded.setTransportOption(nullptr);
    expectSelection(loaded, "plain", 7420);
    expectTransportOptionSet(loaded, false);
}

TEST_F(AddTransportConfigTest, SavedFormDoesNotDeserialize)
{
    ASSERT_THROW(JsonDeserializer().deserialize(save(config)), NotFoundException);

    config.setTransportOption("plain");
    config.setPort(9000);
    ASSERT_THROW(JsonDeserializer().deserialize(save(config)), NotFoundException);
}

TEST_F(AddTransportConfigTest, BindKeepsSelectionAndPort)
{
    config.setTransportOption("ws-tls");
    config.setPort(7501);

    const auto loaded = bind(save(config), createOptions({{"plain", 7500}, {"ws-tls", 7501}}));

    expectSelection(loaded, "ws-tls", 7501);
    expectPortSet(loaded, true);
    ASSERT_EQ(loaded.getAvailableTransportOptions().get("ws-tls").getPort(), 7501);

    loaded.setTransportOption("plain");
    expectSelection(loaded, "plain", 7501);
}

TEST_F(AddTransportConfigTest, Resolve)
{
    const auto none = ServerCapabilityPtr();
    const auto both = createCapability(createOptions({{"ws-tls", 8421}, {"plain", 8420}}));
    const auto plainOnly = createCapability(createOptions({{"plain", 8420}}));
    const auto tlsOnly = createCapability(createOptions({{"ws-tls", 8421}}));
    const auto portOnly = createCapability(8500);
    const auto unknownFirst = createCapability(createOptions({{"other", 8400}, {"plain", 8420}}));
    const auto unknownOnly = createCapability(createOptions({{"other", 8400}}));
    const auto withoutPort = createCapability(createOptions({{"plain", -1}, {"ws-tls", 8421}}));

    struct Case
    {
        std::string name;
        ServerCapabilityPtr capability;
        Int addressPort;
        std::string option;
        Int port;
        std::string expectedOption;
        Int expectedPort;
    };
    const std::vector<Case> cases = {
        {"nothing known", none, -1, "", -1, "plain", 7420},
        {"address port goes to the first option", none, 7500, "", -1, "plain", 7500},
        {"address port goes to the explicit first option", none, 7500, "plain", -1, "plain", 7500},
        {"address port does not go to another option", none, 7500, "ws-tls", -1, "ws-tls", 7421},
        {"type port of another option selects nothing", none, 7421, "", -1, "plain", 7421},
        {"explicit port without capability", none, 9000, "ws-tls", 9000, "ws-tls", 9000},
        {"first advertised option in the type's order", both, -1, "", -1, "plain", 8420},
        {"option advertised at the address port", both, 8421, "", -1, "ws-tls", 8421},
        {"explicit option at its advertised port", both, 8420, "ws-tls", -1, "ws-tls", 8421},
        {"explicit first option at its advertised port", both, 8421, "plain", -1, "plain", 8420},
        {"explicit port of another option", both, 8420, "plain", 8421, "plain", 8421},
        {"explicit port nobody advertises", both, 8421, "plain", 9000, "plain", 9000},
        {"address port the capability does not have", both, 17420, "", -1, "plain", 17420},
        {"first option not advertised", tlsOnly, -1, "", -1, "ws-tls", 8421},
        {"explicit first option not advertised", tlsOnly, 8421, "plain", -1, "plain", 7420},
        {"explicit option not advertised", plainOnly, 8420, "ws-tls", -1, "ws-tls", 7421},
        {"explicit option not advertised, with explicit port", plainOnly, 8420, "ws-tls", 9000, "ws-tls", 9000},
        {"capability with only a port", portOnly, -1, "", -1, "plain", 8500},
        {"capability with only a port, other option", portOnly, -1, "ws-tls", -1, "ws-tls", 7421},
        {"capability with only another port", portOnly, 7421, "", -1, "plain", 7421},
        {"address port of an option the type does not have", unknownFirst, 8400, "", -1, "plain", 8420},
        {"no common option", unknownOnly, 8400, "", -1, "plain", 8400},
        {"advertised option without a port", withoutPort, -1, "", -1, "plain", -1},
    };

    for (const auto& c : cases)
    {
        SCOPED_TRACE(c.name);
        const auto resolving = createConfig(config.getAvailableTransportOptions());
        if (!c.option.empty())
            resolving.setTransportOption(c.option);
        resolving.setPort(c.port);
        const auto before = serialize(resolving);

        const auto resolved = resolving.asPtr<IAddTransportConfigPrivate>().resolve(c.capability, c.addressPort);
        EXPECT_EQ(resolved.getId(), c.expectedOption);
        EXPECT_EQ(resolved.getPort(), c.expectedPort);
        EXPECT_EQ(serialize(resolving), before);
    }
}

TEST_F(AddTransportConfigTest, FollowCapabilityPortResolvesAdvertisedPort)
{
    const auto capability = createCapability(createOptions({{"plain", 8420}, {"ws-tls", 8421}}));
    const auto portCapability = createCapability(8500);
    const auto followed = [&](const ServerCapabilityPtr& followedCapability, const StringPtr& option, Int port, Int addressPort = -1)
    {
        const auto tracking = AddTransportConfigImpl::Create(config.getAvailableTransportOptions(), followedCapability, addressPort);
        tracking.setTransportOption(option);
        tracking.setPort(port);
        AddTransportConfigImpl::FollowCapabilityPort(tracking, followedCapability, addressPort);
        return tracking;
    };

    const auto ownPort = followed(capability, "ws-tls", 8421);
    expectSelection(ownPort, "ws-tls", 8421);
    expectPortSet(ownPort, false);
    expectTransportOptionSet(ownPort, true);
    ownPort.setTransportOption("plain");
    expectSelection(ownPort, "plain", 8420);

    const auto otherOptionPort = followed(capability, "ws-tls", 8420);
    expectSelection(otherOptionPort, "ws-tls", 8421);
    expectPortSet(otherOptionPort, false);

    const auto firstOptionOtherOptionPort = followed(capability, "plain", 8421);
    expectSelection(firstOptionOtherOptionPort, "plain", 8420);
    expectPortSet(firstOptionOtherOptionPort, false);
    expectTransportOptionSet(firstOptionOtherOptionPort, true);

    const auto unadvertised = followed(capability, "ws-tls", 9000);
    expectSelection(unadvertised, "ws-tls", 9000);
    expectPortSet(unadvertised, true);

    const auto portOnly = followed(capability, nullptr, 8421);
    expectSelection(portOnly, "ws-tls", 8421);
    expectPortSet(portOnly, false);
    expectTransportOptionSet(portOnly, true);

    const auto firstAdvertisedPortOnly = followed(capability, nullptr, 8420);
    expectSelection(firstAdvertisedPortOnly, "plain", 8420);
    expectPortSet(firstAdvertisedPortOnly, false);
    expectTransportOptionSet(firstAdvertisedPortOnly, false);

    const auto unadvertisedPortOnly = followed(capability, nullptr, 9000);
    expectSelection(unadvertisedPortOnly, "plain", 9000);
    expectPortSet(unadvertisedPortOnly, true);
    expectTransportOptionSet(unadvertisedPortOnly, false);

    const auto addressPortOnly = followed(capability, nullptr, -1, 8421);
    expectSelection(addressPortOnly, "ws-tls", 8421);
    expectPortSet(addressPortOnly, false);
    expectTransportOptionSet(addressPortOnly, true);

    const auto optionWithAddressPort = followed(capability, "plain", -1, 8421);
    expectSelection(optionWithAddressPort, "plain", 8420);
    expectPortSet(optionWithAddressPort, false);

    const auto portWithAddressPort = followed(capability, nullptr, 9000, 8421);
    expectSelection(portWithAddressPort, "plain", 9000);
    expectPortSet(portWithAddressPort, true);
    expectTransportOptionSet(portWithAddressPort, false);

    const auto capabilityPortOnly = followed(portCapability, nullptr, 8500);
    expectSelection(capabilityPortOnly, "plain", 8500);
    expectPortSet(capabilityPortOnly, false);
    expectTransportOptionSet(capabilityPortOnly, false);

    const auto otherOptionTypePortOnly = followed(portCapability, nullptr, 7421);
    expectSelection(otherOptionTypePortOnly, "plain", 7421);
    expectPortSet(otherOptionTypePortOnly, true);
    expectTransportOptionSet(otherOptionTypePortOnly, false);

    const auto addressPortWithoutCapability = followed(nullptr, "ws-tls", 9000, 9000);
    expectSelection(addressPortWithoutCapability, "ws-tls", 9000);
    expectPortSet(addressPortWithoutCapability, true);
    expectTransportOptionSet(addressPortWithoutCapability, true);

    config.setTransportOption("ws-tls");
    config.setPort(7421);
    AddTransportConfigImpl::FollowCapabilityPort(config, capability);
    AddTransportConfigImpl::FollowCapabilityPort(config, nullptr);
    expectSelection(config, "ws-tls", 7421);
    expectPortSet(config, true);
}

TEST_F(AddTransportConfigTest, BindKeepsSelectionWithUnsetPortWithoutCapabilityOptions)
{
    config.setTransportOption("plain");
    for (const auto& capabilityOptions :
         {DictPtr<IString, ITransportOption>(), Dict<IString, ITransportOption>(), createOptions({{"other", 9000}})})
    {
        const auto loaded = bind(save(config), createOptions({{"ws-tls", 7501}, {"plain", 7500}}), capabilityOptions);
        expectSelection(loaded, "plain", 7500);
        expectPortSet(loaded, false);
    }

    const auto typeOptions = config.getAvailableTransportOptions();
    config.setTransportOption("ws-tls");

    const auto loaded = bind(save(config), typeOptions, Dict<IString, ITransportOption>());
    ASSERT_EQ(loaded.getAvailableTransportOptions().getKeyList(), List<IString>("plain", "ws-tls"));
    expectSelection(loaded, "ws-tls", 7421);
    expectPortSet(loaded, false);
}

TEST_F(AddTransportConfigTest, LoadIntoExistingConfigResetsSelectionAndLoadsSavedOne)
{
    const auto typeOptions = config.getAvailableTransportOptions();
    const auto loaded = createConfig(typeOptions);
    loaded.setTransportOption("plain");
    loaded.setPort(9000);
    config.setTransportOption("ws-tls");

    const auto update = [&](const SerializedObjectPtr& saved)
    {
        checkErrorInfo(loaded.asPtr<IUpdatable>()->updateInternal(saved, nullptr));
        expectSelection(loaded, "plain", 7420);
        AddTransportConfigImpl::LoadSelection(saved, loaded, typeOptions);
    };
    JsonDeserializer().callCustomProc(update, save(config));

    expectSelection(loaded, "ws-tls", 7421);
    expectPortSet(loaded, false);
    expectTransportOptionSet(loaded, true);

    JsonDeserializer().callCustomProc(update, save(createConfig(typeOptions)));
    expectSelection(loaded, "plain", 7420);
    expectTransportOptionSet(loaded, false);
}

TEST_F(AddTransportConfigTest, LoadWithoutSavedSelectionKeepsSelectionAndPort)
{
    config.setTransportOption("ws-tls");
    config.setPort(9000);

    const auto typeOptions = config.getAvailableTransportOptions();
    AddTransportConfigImpl::LoadSelection(nullptr, config, typeOptions);
    const auto loadSelection = [&](const SerializedObjectPtr& saved)
    {
        AddTransportConfigImpl::LoadSelection(saved, config, typeOptions);
    };
    JsonDeserializer().callCustomProc(loadSelection, R"({"__type":"AddTransportConfig"})");

    expectSelection(config, "ws-tls", 9000);
    expectPortSet(config, true);
}

TEST_F(AddTransportConfigTest, BindRejectsSelectionTheTypeDoesNotKnow)
{
    config.setTransportOption("ws-tls");
    ASSERT_THROW(bind(save(config), createOptions({{"plain", 7420}, {"wss", 7414}})), NotFoundException);
}

TEST_F(AddTransportConfigTest, BindLoadsPortWithoutSelection)
{
    const auto bound = bind(R"({"__type":"AddTransportConfig","propValues":{"Port":9000}})", config.getAvailableTransportOptions());
    expectSelection(bound, "plain", 9000);
    expectPortSet(bound, true);
    expectTransportOptionSet(bound, false);
}

TEST_F(AddTransportConfigTest, BindKeepsSelectionWithUnsetPortTheCapabilityDoesNotList)
{
    const auto typeOptions = config.getAvailableTransportOptions();
    config.setTransportOption("ws-tls");

    const auto kept = bind(save(config), typeOptions, createOptions({{"plain", 8420}}));
    ASSERT_EQ(kept.getAvailableTransportOptions().getKeyList(), List<IString>("plain", "ws-tls"));
    expectSelection(kept, "ws-tls", 7421);
    expectPortSet(kept, false);
    expectTransportOptionSet(kept, true);
}

TEST_F(AddTransportConfigTest, BindSelectsFirstListedOptionWithoutSavedSelection)
{
    const auto typeOptions = createOptions({{"plain", 7420}, {"ws-tls", 7421}, {"wss", 7414}});

    const auto unlisted = bind(save(config), typeOptions, createOptions({{"wss", 8414}, {"ws-tls", 8421}}));
    expectSelection(unlisted, "ws-tls", 8421);
    expectPortSet(unlisted, false);
    expectTransportOptionSet(unlisted, false);
}

TEST_F(AddTransportConfigTest, BindWithoutTypeOptionsIsNullOnlyWithoutSavedSelection)
{
    ASSERT_FALSE(bind(save(config), nullptr).assigned());

    config.setTransportOption("ws-tls");
    ASSERT_THROW(bind(save(config), nullptr), NotFoundException);
}

TEST_F(AddTransportConfigTest, BindKeepsSelectionWithSetPortTheCapabilityDoesNotList)
{
    const auto typeOptions = config.getAvailableTransportOptions();
    config.setTransportOption("ws-tls");
    config.setPort(9000);
    const auto saved = save(config);

    const auto loaded = bind(saved, typeOptions, createOptions({{"plain", 8420}}));
    ASSERT_EQ(loaded.getAvailableTransportOptions().getKeyList(), List<IString>("plain", "ws-tls"));
    ASSERT_EQ(loaded.getAvailableTransportOptions().get("ws-tls").getPort(), 7421);
    expectSelection(loaded, "ws-tls", 9000);
    expectPortSet(loaded, true);
    expectOptionsFrozen(loaded);

    config.setTransportOption("plain");
    const auto inTypeOrder = bind(save(config), typeOptions, createOptions({{"ws-tls", 8421}}));
    const auto inTypeOrderOptions = inTypeOrder.getAvailableTransportOptions();
    ASSERT_EQ(inTypeOrderOptions.getKeyList(), List<IString>("plain", "ws-tls"));
    ASSERT_EQ(inTypeOrderOptions.get("plain").getPort(), 7420);
    ASSERT_EQ(inTypeOrderOptions.get("ws-tls").getPort(), 8421);
    expectSelection(inTypeOrder, "plain", 9000);
    expectPortSet(inTypeOrder, true);

    const auto unfiltered = bind(saved, typeOptions, Dict<IString, ITransportOption>());
    ASSERT_EQ(unfiltered.getAvailableTransportOptions().getKeyList(), List<IString>("plain", "ws-tls"));
    expectSelection(unfiltered, "ws-tls", 9000);
    expectPortSet(unfiltered, true);
}

TEST_F(AddTransportConfigTest, BindRejectsAnythingButSavedForm)
{
    ASSERT_THROW(bind(R"({"__type":"PropertyObject"})", config.getAvailableTransportOptions()), InvalidParameterException);
    ASSERT_THROW(bind(serialize(config), config.getAvailableTransportOptions()), InvalidParameterException);
}

END_NAMESPACE_OPENDAQ
