#include <gtest/gtest.h>
#include <opendaq/add_transport_config_impl.h>
#include <opendaq/add_transport_config_private_ptr.h>
#include <opendaq/device_info_factory.h>
#include <opendaq/transport_option_factory.h>
#include <coreobjects/property_factory.h>
#include <coreobjects/property_object_internal_ptr.h>
#include <coretypes/json_serializer_factory.h>
#include <coretypes/json_deserializer_factory.h>
#include <testutils/transport_options.h>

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
        ASSERT_EQ(IsExplicit(config, "Port"), portSet);
        ASSERT_EQ(config.asPtr<IAddTransportConfigPrivate>().getExplicitSettings() == ExplicitTransportSettings::OptionAndPort, portSet);
    }

    static void expectTransportOptionSet(const AddTransportConfigPtr& config, bool optionSet)
    {
        ASSERT_EQ(IsExplicit(config, "TransportOption"), optionSet);
        ASSERT_EQ(config.asPtr<IAddTransportConfigPrivate>().getExplicitSettings() != ExplicitTransportSettings::None, optionSet);
    }

    static void expectPortVisible(const AddTransportConfigPtr& config, bool visible)
    {
        ASSERT_EQ(config.asPtr<IPropertyObject>().getProperty("Port").getVisible(), visible);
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

    static AddTransportConfigPtr load(const std::string& saved, const DictPtr<IString, ITransportOption>& typeOptions)
    {
        const auto config = createConfig(typeOptions);
        const auto loadSaved = [&](const SerializedObjectPtr& obj)
        {
            checkErrorInfo(config.asPtr<IUpdatable>()->updateInternal(obj, nullptr));
        };
        JsonDeserializer().callCustomProc(loadSaved, saved);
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

TEST_F(AddTransportConfigTest, SetPortMakesShownTransportOptionExplicit)
{
    config.setPort(9000);
    expectSelection(config, "plain", 9000);
    expectPortSet(config, true);
    expectTransportOptionSet(config, true);

    config.setTransportOption("ws-tls");
    expectSelection(config, "ws-tls", 9000);

    config.setPort(-1);
    expectSelection(config, "ws-tls", 7421);
    expectTransportOptionSet(config, true);

    config.setTransportOption(nullptr);
    config.setPort(-1);
    expectTransportOptionSet(config, false);

    const auto obj = config.asPtr<IPropertyObject>();
    obj.setPropertyValue("Port", 7420);
    expectPortSet(config, true);
    expectTransportOptionSet(config, true);
}

TEST_F(AddTransportConfigTest, ClearTransportOptionClearsPort)
{
    for (const auto& unset : {StringPtr(), StringPtr("")})
    {
        config.setTransportOption("ws-tls");
        config.setPort(9000);
        config.setTransportOption(unset);
        expectSelection(config, "plain", 7420);
        expectPortSet(config, false);
        expectTransportOptionSet(config, false);
    }
}

TEST_F(AddTransportConfigTest, PortAndTransportOptionWrittenInOneUpdate)
{
    const auto obj = config.asPtr<IPropertyObject>();
    obj.beginUpdate();
    config.setPort(9000);
    config.setTransportOption("ws-tls");
    obj.endUpdate();
    expectSelection(config, "ws-tls", 9000);

    obj.beginUpdate();
    config.setTransportOption(nullptr);
    config.setPort(9001);
    obj.endUpdate();
    expectSelection(config, "plain", 9001);
    expectTransportOptionSet(config, true);

    obj.beginUpdate();
    config.setPort(9002);
    config.setTransportOption(nullptr);
    obj.endUpdate();
    expectPortSet(config, false);
    expectTransportOptionSet(config, false);

    obj.beginUpdate();
    config.setTransportOption("ws-tls");
    config.setPort(9000);
    obj.endUpdate();
    expectSelection(config, "ws-tls", 9000);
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

TEST_F(AddTransportConfigTest, PortIsVisibleOnlyForOptionWithPort)
{
    const auto serialConfig = createConfig(createOptions({{"plain", 7420}, {"serial", -1}}));
    expectPortVisible(serialConfig, true);

    serialConfig.setTransportOption("serial");
    expectPortVisible(serialConfig, false);
    for (const auto& prop : serialConfig.asPtr<IPropertyObject>().getVisibleProperties())
        ASSERT_NE(prop.getName(), "Port");

    const AddTransportConfigPtr cloned = serialConfig.asPtr<IPropertyObjectInternal>().clone().asPtr<IAddTransportConfig>();
    const AddTransportConfigPtr deserialized = JsonDeserializer().deserialize(serialize(serialConfig)).asPtr<IAddTransportConfig>();
    for (const auto& copy : {serialConfig, cloned, deserialized})
    {
        expectPortVisible(copy, false);
        copy.setTransportOption("plain");
        expectPortVisible(copy, true);
    }
}

TEST_F(AddTransportConfigTest, OptionWithoutPortRejectsPort)
{
    const auto serialConfig = createConfig(createOptions({{"serial", -1}, {"plain", 7420}}));
    ASSERT_THROW(serialConfig.setPort(9000), InvalidStateException);
    ASSERT_THROW(serialConfig.asPtr<IPropertyObject>().setPropertyValue("Port", 9000), InvalidStateException);
    expectSelection(serialConfig, "serial", -1);
    expectPortSet(serialConfig, false);
    expectTransportOptionSet(serialConfig, false);

    ASSERT_NO_THROW(serialConfig.setPort(-1));

    const std::string saved = R"({"__type":"AddTransportConfig","propValues":{"TransportOption":"serial","Port":9000}})";
    ASSERT_THROW(load(saved, serialConfig.getAvailableTransportOptions()), InvalidStateException);
}

TEST_F(AddTransportConfigTest, SelectingOptionWithoutPortClearsPort)
{
    const auto serialConfig = createConfig(createOptions({{"plain", 7420}, {"serial", -1}}));
    serialConfig.setPort(9000);
    serialConfig.setTransportOption("serial");
    expectSelection(serialConfig, "serial", -1);
    expectPortSet(serialConfig, false);

    serialConfig.setTransportOption("plain");
    expectSelection(serialConfig, "plain", 7420);

    const auto obj = serialConfig.asPtr<IPropertyObject>();
    obj.beginUpdate();
    serialConfig.setPort(9000);
    serialConfig.setTransportOption("serial");
    obj.endUpdate();
    expectSelection(serialConfig, "serial", -1);
    expectPortSet(serialConfig, false);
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
    ASSERT_EQ(options.getKeyList(), List<IString>("wss", "plain"));
    ASSERT_EQ(options.get("wss").getPort(), 8414);
    ASSERT_NE(options.get("wss").getObject(), capability.getAvailableTransportOptions().get("wss").getObject());
    expectSelection(created, "wss", 8414);
}

TEST_F(AddTransportConfigTest, OnlyPortOfOptionIsTakenFromCapability)
{
    const auto typeOptions = TransportOptionsById({TestTransportOption("tls", 7421, SecurityMode::Encrypted, True)});
    const auto capability = createCapability(TransportOptionsById({TestTransportOption("tls", 8421)}));

    const auto listed = AddTransportConfigImpl::Create(typeOptions, capability).getTransportOption();
    const auto resolved = createConfig(typeOptions).asPtr<IAddTransportConfigPrivate>().resolve(capability, -1);
    for (const auto& option : {listed, resolved})
    {
        ASSERT_EQ(option.getPort(), 8421);
        ASSERT_EQ(option.getSecurityMode(), SecurityMode::Encrypted);
        ASSERT_TRUE(option.getCertificateRequired());
    }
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

    cloned.setTransportOption(nullptr);
    cloned.setPort(9001);
    expectTransportOptionSet(cloned, true);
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
    expectTransportOptionSet(portOnly, true);
    portOnly.setTransportOption(nullptr);
    expectPortSet(portOnly, false);
    portOnly.setPort(9001);
    expectTransportOptionSet(portOnly, true);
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

TEST_F(AddTransportConfigTest, SavedFormDoesNotDeserialize)
{
    ASSERT_THROW(JsonDeserializer().deserialize(save(config)), NotFoundException);

    config.setTransportOption("plain");
    config.setPort(9000);
    ASSERT_THROW(JsonDeserializer().deserialize(save(config)), NotFoundException);
}

TEST_F(AddTransportConfigTest, LoadKeepsSelectionAndPort)
{
    config.setTransportOption("ws-tls");
    config.setPort(7501);

    const auto loaded = load(save(config), createOptions({{"plain", 7500}, {"ws-tls", 7501}}));

    expectSelection(loaded, "ws-tls", 7501);
    expectPortSet(loaded, true);
    ASSERT_EQ(loaded.getAvailableTransportOptions().get("ws-tls").getPort(), 7501);
    expectOptionsFrozen(loaded);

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
        {"first advertised option in the capability's order", both, -1, "", -1, "ws-tls", 8421},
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

TEST_F(AddTransportConfigTest, ResolveSelectsOtherOptionAdvertisedAtAddressPort)
{
    const auto capability = createCapability(createOptions({{"ws-tls", 8421}, {"plain", 8420}}));
    const auto resolved = config.asPtr<IAddTransportConfigPrivate>().resolve(capability, 8420);
    ASSERT_EQ(resolved.getId(), "plain");
    ASSERT_EQ(resolved.getPort(), 8420);
    expectSelection(config, "plain", 7420);
    expectTransportOptionSet(config, true);
    expectPortSet(config, false);
}

TEST_F(AddTransportConfigTest, ResolveRejectsPortForFirstOptionWithoutPort)
{
    const auto typeOptions = createOptions({{"serial", -1}, {"plain", 7420}});
    const auto resolving = createConfig(typeOptions);
    const auto resolvePort = [&](const ServerCapabilityPtr& capability, Int addressPort)
    {
        return resolving.asPtr<IAddTransportConfigPrivate>().resolve(capability, addressPort).getPort();
    };

    ASSERT_EQ(resolvePort(nullptr, -1), -1);
    ASSERT_THROW(resolvePort(nullptr, 7500), InvalidParameterException);
    ASSERT_THROW(resolvePort(createCapability(8500), -1), InvalidParameterException);
    ASSERT_THROW(AddTransportConfigImpl::Create(typeOptions, nullptr, 7500), InvalidParameterException);

    const auto advertised = createCapability(createOptions({{"serial", -1}, {"plain", 8420}}));
    resolving.setTransportOption("serial");
    ASSERT_EQ(resolvePort(advertised, 8420), -1);

    resolving.setTransportOption("plain");
    ASSERT_THROW(resolvePort(nullptr, 7500), InvalidParameterException);
}

TEST_F(AddTransportConfigTest, LoadKeepsSelectionWithUnsetPort)
{
    config.setTransportOption("plain");
    const auto loaded = load(save(config), createOptions({{"ws-tls", 7501}, {"plain", 7500}}));
    expectSelection(loaded, "plain", 7500);
    expectPortSet(loaded, false);
    expectTransportOptionSet(loaded, true);

    loaded.setTransportOption(nullptr);
    expectSelection(loaded, "ws-tls", 7501);
}

TEST_F(AddTransportConfigTest, LoadIntoExistingConfigResetsSelectionAndLoadsSavedOne)
{
    const auto typeOptions = config.getAvailableTransportOptions();
    const auto loaded = createConfig(typeOptions);
    loaded.setTransportOption("plain");
    loaded.setPort(9000);
    config.setTransportOption("ws-tls");

    JsonDeserializer().update(loaded.asPtr<IUpdatable>(), save(config));

    expectSelection(loaded, "ws-tls", 7421);
    expectPortSet(loaded, false);
    expectTransportOptionSet(loaded, true);

    JsonDeserializer().update(loaded.asPtr<IUpdatable>(), save(createConfig(typeOptions)));
    expectSelection(loaded, "plain", 7420);
    expectTransportOptionSet(loaded, false);
}

TEST_F(AddTransportConfigTest, LoadRejectsUnlistedSelection)
{
    config.setTransportOption("ws-tls");
    const auto typeOptions = createOptions({{"plain", 7420}, {"wss", 7414}});
    ASSERT_THROW(load(save(config), typeOptions), NotFoundException);
    ASSERT_THROW(JsonDeserializer().update(createConfig(typeOptions).asPtr<IUpdatable>(), save(config)), NotFoundException);
}

TEST_F(AddTransportConfigTest, LoadedPortWithoutSelectionSelectsFirstOption)
{
    const std::string saved = R"({"__type":"AddTransportConfig","propValues":{"Port":9000}})";
    const auto loaded = load(saved, config.getAvailableTransportOptions());
    expectSelection(loaded, "plain", 9000);
    expectPortSet(loaded, true);
    expectTransportOptionSet(loaded, true);

    config.setTransportOption("ws-tls");
    JsonDeserializer().update(config.asPtr<IUpdatable>(), saved);
    expectSelection(config, "plain", 9000);
    expectTransportOptionSet(config, true);
}

END_NAMESPACE_OPENDAQ
