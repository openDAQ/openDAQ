#include <gtest/gtest.h>
#include <opendaq/add_component_config_factory.h>
#include <opendaq/add_device_config_private_ptr.h>
#include <opendaq/add_streaming_options_ptr.h>
#include <opendaq/component_type_builder_factory.h>
#include <opendaq/device_info_factory.h>
#include <opendaq/transport_selection_properties.h>
#include <opendaq/transport_option_impl.h>
#include <testutils/testutils.h>
#include <testutils/transport_options.h>
#include <coreobjects/property_object_factory.h>
#include <coreobjects/property_factory.h>
#include <coreobjects/property_object_internal_ptr.h>
#include <coretypes/json_serializer_factory.h>
#include <coretypes/updatable_ptr.h>
#include <coretypes/json_deserializer_factory.h>
#include <opendaq/add_device_config_legacy.h>
#include <opendaq/logger_factory.h>

BEGIN_NAMESPACE_OPENDAQ

// The transport selection of the add-device and add-streaming configs
class AddConfigTransportTest : public testing::Test
{
protected:
    // The module declares plain, the first option, as its default
    static DictPtr<IString, ITransportOption> TypeOptions()
    {
        return TransportOptionsById({TransportOptionBuilder("plain").setPort(7420).setDescription("Plain").build(),
                                     TestTransportOption("tls", 7421, SecurityMode::Encrypted)});
    }

    static DictPtr<IString, ITransportOption> ServerOptions()
    {
        return TransportOptionsById({TestTransportOption("tls", 7500), TestTransportOption("plain", 7510)});
    }

    static PropertyObjectPtr SelectionConfig(const StringPtr& id, Int port)
    {
        auto config = PropertyObject();
        config.addProperty(StringProperty(TransportOptionConfigProperty, id));
        config.addProperty(IntProperty(PortConfigProperty, port));
        return config;
    }

    static DeviceTypePtr CreateDeviceType(const DictPtr<IString, ITransportOption>& options = TypeOptions(),
                                          const PropertyObjectPtr& defaultConfig = SelectionConfig("plain", 7420))
    {
        return DeviceTypeBuilder()
            .setId("dev")
            .setName("dev")
            .setConnectionStringPrefix("dev")
            .setDeviceKind(DeviceKind::Mirrored)
            .setDefaultConfig(defaultConfig)
            .setAvailableTransportOptions(options)
            .build();
    }

    static StreamingTypePtr CreateStreamingType(const DictPtr<IString, ITransportOption>& options = TypeOptions(),
                                                const PropertyObjectPtr& defaultConfig = SelectionConfig("plain", 7420))
    {
        return StreamingTypeBuilder()
            .setId("str")
            .setName("str")
            .setConnectionStringPrefix("str")
            .setDefaultConfig(defaultConfig)
            .setAvailableTransportOptions(options)
            .build();
    }

    // A config with the streaming type selected, as a bind and a load keep only the selected one
    static AddDeviceConfigPtr CreateConfig(const ListPtr<IServerCapability>& capabilities = nullptr,
                                           const DeviceTypePtr& deviceType = CreateDeviceType(),
                                           const StreamingTypePtr& streamingType = CreateStreamingType())
    {
        const auto config = AddDeviceConfig(deviceType, Dict<IString, IStreamingType>({{"str", streamingType}}), capabilities, True);
        config.getStreamingOptions().setStreamingType("str");
        return config;
    }

    // The capabilities of a server that announces the same options for the device and for streaming
    static ListPtr<IServerCapability> ServerCapabilities(const DictPtr<IString, ITransportOption>& options)
    {
        auto capabilities = List<IServerCapability>();
        for (const auto& [id, type] : {std::pair<std::string, ProtocolType>{"dev", ProtocolType::Configuration},
                                       std::pair<std::string, ProtocolType>{"str", ProtocolType::Streaming}})
        {
            auto capability = ServerCapability(id, id, type).setPrefix(id).setConnectionString(id + "://host");
            capability.setAvailableTransportOptions(options);
            capabilities.pushBack(capability);
        }
        return capabilities;
    }

    static AddStreamingConfigPtr StreamingConfig(const AddDeviceConfigPtr& config)
    {
        return config.getStreamingOptions().getAvailableStreamingConfigs().get("str");
    }

    static PropertyObjectPtr OptionsObject(const AddDeviceConfigPtr& config)
    {
        return config.asPtr<IPropertyObject>().getPropertyValue("AvailableTransportOptions");
    }

    static AddDeviceConfigPtr Bind(const AddDeviceConfigPtr& config, const DeviceTypePtr& deviceType = CreateDeviceType())
    {
        const auto deviceTypes = Dict<IString, IDeviceType>({{"dev", deviceType}});
        const auto streamingTypes = Dict<IString, IStreamingType>({{"str", CreateStreamingType()}});
        return config.asPtr<IAddDeviceConfigPrivate>().bind(deviceTypes, streamingTypes);
    }

    static std::string SavedForm(const AddDeviceConfigPtr& config)
    {
        const auto serializer = JsonSerializer();
        config.asPtr<IUpdatable>().serializeForUpdate(serializer);
        return serializer.getOutput();
    }

    // Creates a config from the saved form, as loading a saved device does
    static AddDeviceConfigPtr Load(const std::string& saved, const DeviceTypePtr& deviceType = CreateDeviceType())
    {
        AddDeviceConfigPtr loaded;
        JsonDeserializer().callCustomProc(
            [&](const SerializedObjectPtr& serialized)
            {
                loaded = BoundAddDeviceConfig(serialized,
                                              Dict<IString, IDeviceType>({{"dev", deviceType}}),
                                              Dict<IString, IStreamingType>({{"str", CreateStreamingType()}}),
                                              True);
            },
            saved);
        return loaded;
    }

    static void ExpectOptions(const DictPtr<IString, ITransportOption>& options, const ListPtr<IString>& ids, const std::vector<Int>& ports)
    {
        ASSERT_EQ(options.getKeyList(), ids);
        for (SizeT i = 0; i < ports.size(); ++i)
            ASSERT_EQ(options.get(ids[i]).getPort(), ports[i]);
    }

    template <typename ConfigPtr>
    static void ExpectSelection(const ConfigPtr& config, const StringPtr& id, Int port)
    {
        ASSERT_EQ(config.getTransportOption().getId(), id);
        ASSERT_EQ(config.getPort(), port);
        ASSERT_EQ(config.getTypeConfig().getPropertyValue(TransportOptionConfigProperty), id);
        ASSERT_EQ(config.getTypeConfig().getPropertyValue(PortConfigProperty), port);
    }
};

TEST_F(AddConfigTransportTest, CreatedWithTypeOptions)
{
    const auto config = CreateConfig();

    ASSERT_EQ(config.getAvailableTransportOptions().getKeyList(), List<IString>("plain", "tls"));
    ExpectSelection(config, "plain", 7420);
    ExpectSelection(StreamingConfig(config), "plain", 7420);
    ExpectSelection(AddStreamingConfig(CreateStreamingType()), "plain", 7420);
    ASSERT_FALSE(config.asPtr<IPropertyObject>().hasProperty(TransportOptionConfigProperty));
    ASSERT_FALSE(config.asPtr<IPropertyObject>().hasProperty(PortConfigProperty));

    // The module default need not be the first option
    ExpectSelection(CreateConfig(nullptr, CreateDeviceType(TypeOptions(), SelectionConfig("tls", 7421))), "tls", 7421);
}

// Only the port comes from the server; the other fields, the description included, come from the type
TEST_F(AddConfigTransportTest, CreatedWithServerOptions)
{
    const auto config = CreateConfig(ServerCapabilities(ServerOptions()));

    // In the order of the type, at the ports of the server
    ExpectOptions(config.getAvailableTransportOptions(), List<IString>("plain", "tls"), {7510, 7500});
    ExpectSelection(config, "plain", 7510);
    ExpectSelection(StreamingConfig(config), "plain", 7510);
    ASSERT_EQ(config.getAvailableTransportOptions().get("tls").getSecurityMode(), SecurityMode::Encrypted);
    ASSERT_EQ(config.getAvailableTransportOptions().get("plain").getDescription(), "Plain");

    // Without the module default the config starts with the first option of the server; an unknown option is left out
    const auto tlsOnly = CreateConfig(ServerCapabilities(TransportOptionsById({TestTransportOption("wss", 7443), TestTransportOption("tls", 7500)})));
    ExpectOptions(tlsOnly.getAvailableTransportOptions(), List<IString>("tls"), {7500});
    ExpectSelection(tlsOnly, "tls", 7500);
}

TEST_F(AddConfigTransportTest, PortFollowsSelectedOption)
{
    const auto config = CreateConfig();

    config.setTransportOption("tls");
    ExpectSelection(config, "tls", 7421);

    config.setPort(9000);
    config.setTransportOption("plain");
    ExpectSelection(config, "plain", 9000);

    config.setPort(-1);
    ExpectSelection(config, "plain", 7420);

    // A port equal to the one of the option cannot be told from a port that was not changed
    config.setPort(7420);
    config.setTransportOption("tls");
    ExpectSelection(config, "tls", 7421);

    config.getTypeConfig().setPropertyValue(TransportOptionConfigProperty, "plain");
    config.getTypeConfig().setPropertyValue(PortConfigProperty, 9001);
    ExpectSelection(config, "plain", 9001);

    const auto streamingConfig = StreamingConfig(config);
    streamingConfig.setPort(9002);
    streamingConfig.setTransportOption("tls");
    ExpectSelection(streamingConfig, "tls", 9002);
    streamingConfig.setPort(-1);
    ExpectSelection(streamingConfig, "tls", 7421);
}

TEST_F(AddConfigTransportTest, InvalidSelection)
{
    const auto config = CreateConfig();

    ASSERT_THROW(config.setTransportOption("wss"), NotFoundException);
    ExpectSelection(config, "plain", 7420);

    config.getTypeConfig().setPropertyValue(TransportOptionConfigProperty, "wss");
    ASSERT_THROW(config.getTransportOption(), NotFoundException);
}

TEST_F(AddConfigTransportTest, WithoutTransportOptions)
{
    const auto noOptions = TransportOptionsById({});
    const auto config = CreateConfig(
        nullptr, CreateDeviceType(noOptions, SelectionConfig("", 7000)), CreateStreamingType(noOptions, SelectionConfig("", 7000)));

    ASSERT_EQ(config.getAvailableTransportOptions().getCount(), 0u);
    ASSERT_FALSE(config.getTransportOption().assigned());
    ASSERT_THROW(config.setTransportOption("plain"), NotFoundException);
    ASSERT_FALSE(StreamingConfig(config).getTransportOption().assigned());

    ASSERT_EQ(config.getPort(), 7000);
    config.setPort(7500);
    ASSERT_EQ(config.getPort(), 7500);
    config.setPort(-1);
    ASSERT_EQ(config.getPort(), 7000);
}

TEST_F(AddConfigTransportTest, TypeConfigWithoutSelectionProperties)
{
    const auto config = CreateConfig(nullptr, CreateDeviceType(TypeOptions(), PropertyObject()), CreateStreamingType(TypeOptions(), PropertyObject()));

    const auto expectNoSelection = [](const auto& selecting)
    {
        ASSERT_EQ(selecting.getAvailableTransportOptions().getKeyList(), List<IString>("plain", "tls"));
        ASSERT_FALSE(selecting.getTransportOption().assigned());
        ASSERT_THROW(selecting.setTransportOption("plain"), InvalidStateException);
        ASSERT_EQ(selecting.getPort(), -1);
        ASSERT_THROW(selecting.setPort(7500), InvalidStateException);
    };
    expectNoSelection(config);
    expectNoSelection(StreamingConfig(config));
}

TEST_F(AddConfigTransportTest, CloneAndSerialize)
{
    const auto config = CreateConfig(ServerCapabilities(ServerOptions()));
    config.setTransportOption("tls");
    config.setPort(9000);

    const auto serializer = JsonSerializer();
    config.serialize(serializer);
    const AddDeviceConfigPtr deserialized = JsonDeserializer().deserialize(serializer.getOutput(), nullptr, nullptr);
    const auto cloned = config.asPtr<IPropertyObjectInternal>().clone().asPtr<IAddDeviceConfig, AddDeviceConfigPtr>();

    for (const auto& copy : {cloned, deserialized})
    {
        ExpectOptions(copy.getAvailableTransportOptions(), List<IString>("plain", "tls"), {7510, 7500});
        ExpectSelection(copy, "tls", 9000);
        ExpectSelection(StreamingConfig(copy), "plain", 7510);
        ASSERT_TRUE(OptionsObject(copy).isFrozen());
    }

    cloned.setPort(9001);
    ASSERT_EQ(config.getPort(), 9000);
}

TEST_F(AddConfigTransportTest, OptionsAreReadOnly)
{
    const auto config = CreateConfig(ServerCapabilities(ServerOptions()));
    const PropertyObjectPtr properties = config.asPtr<IPropertyObject>();
    const PropertyObjectPtr tls = OptionsObject(config).getPropertyValue("tls");

    ASSERT_THROW(properties.setPropertyValue("AvailableTransportOptions.tls.Port", 9000), FrozenException);
    ASSERT_THROW(tls.setPropertyValue("Port", 9000), AccessDeniedException);
    ASSERT_THROW(properties.setPropertyValue("AvailableTransportOptions", PropertyObject()), AccessDeniedException);
    ASSERT_THROW(config.getAvailableTransportOptions().set("wss", TestTransportOption("wss", 7443)), FrozenException);
    ExpectOptions(config.getAvailableTransportOptions(), List<IString>("plain", "tls"), {7510, 7500});
}

TEST_F(AddConfigTransportTest, SavedFormLeavesOutOptions)
{
    const auto config = CreateConfig(ServerCapabilities(ServerOptions()));
    config.setTransportOption("tls");

    const auto saved = SavedForm(config);
    ASSERT_EQ(saved.find("AvailableTransportOptions"), std::string::npos);
    ASSERT_NE(saved.find(R"("TransportOption":"tls")"), std::string::npos);
    ASSERT_NE(saved.find(R"("Port":7500)"), std::string::npos);
}

// A load takes the options from the type, and the selection and the port from the saved form
TEST_F(AddConfigTransportTest, LoadKeepsSelectionAndPort)
{
    const auto config = CreateConfig(ServerCapabilities(ServerOptions()));
    config.setTransportOption("tls");
    StreamingConfig(config).setPort(9001);

    const auto loaded = Load(SavedForm(config));

    ExpectOptions(loaded.getAvailableTransportOptions(), List<IString>("plain", "tls"), {7420, 7421});
    ExpectSelection(loaded, "tls", 7500);
    ExpectSelection(StreamingConfig(loaded), "plain", 9001);
}

// The device does not move to another option silently
TEST_F(AddConfigTransportTest, UnknownSelectionRejected)
{
    const auto config = CreateConfig();
    config.setTransportOption("tls");
    const auto withoutTls = CreateDeviceType(TransportOptionsById({TestTransportOption("plain", 7420), TestTransportOption("wss", 7414)}));

    ASSERT_THROW(Bind(config, withoutTls).getTransportOption(), NotFoundException);
    ASSERT_THROW(Load(SavedForm(config), withoutTls).getTransportOption(), NotFoundException);
}

TEST_F(AddConfigTransportTest, BindKeepsServerOptions)
{
    const auto config = CreateConfig(ServerCapabilities(ServerOptions()));
    config.setTransportOption("tls");
    StreamingConfig(config).setPort(9001);

    const auto bound = Bind(Bind(config));

    ExpectOptions(bound.getAvailableTransportOptions(), List<IString>("plain", "tls"), {7510, 7500});
    ExpectSelection(bound, "tls", 7500);
    ExpectSelection(StreamingConfig(bound), "plain", 9001);
    ASSERT_TRUE(OptionsObject(bound).isFrozen());
}

TEST_F(AddConfigTransportTest, BindListsOptionsBothSidesKnow)
{
    const auto tlsOnlyServer = Bind(CreateConfig(ServerCapabilities(TransportOptionsById({TestTransportOption("tls", 7500)}))));
    ExpectOptions(tlsOnlyServer.getAvailableTransportOptions(), List<IString>("tls"), {7500});
    ExpectSelection(tlsOnlyServer, "tls", 7500);
    ASSERT_THROW(tlsOnlyServer.setTransportOption("plain"), NotFoundException);

    const auto config = CreateConfig(ServerCapabilities(ServerOptions()));
    config.setTransportOption("tls");
    const auto tlsOnlyType =
        Bind(config, CreateDeviceType(TransportOptionsById({TestTransportOption("tls", 7421)}), SelectionConfig("tls", 7421)));
    ExpectOptions(tlsOnlyType.getAvailableTransportOptions(), List<IString>("tls"), {7500});
    ExpectSelection(tlsOnlyType, "tls", 7500);
}

// The legacy translation carries the selection and the port in the Device and Streaming entries
class AddConfigTransportLegacyTest : public AddConfigTransportTest
{
protected:
    static PropertyObjectPtr Entry(const PropertyObjectPtr& legacy, const char* section, const char* id)
    {
        const PropertyObjectPtr sectionObj = legacy.getPropertyValue(section);
        return sectionObj.getPropertyValue(id);
    }

    static PropertyObjectPtr LegacyConfig(const DeviceTypePtr& deviceType = CreateDeviceType())
    {
        return createLegacyAddDeviceConfig(
            Dict<IString, IDeviceType>({{"dev", deviceType}}), Dict<IString, IStreamingType>({{"str", CreateStreamingType()}}), True);
    }

    static AddDeviceConfigPtr FromLegacy(const PropertyObjectPtr& legacy,
                                         const ListPtr<IServerCapability>& capabilities = nullptr,
                                         const DeviceTypePtr& deviceType = CreateDeviceType())
    {
        return fromLegacyAddDeviceConfig(legacy,
                                         deviceType,
                                         Dict<IString, IStreamingType>({{"str", CreateStreamingType()}}),
                                         capabilities,
                                         True,
                                         Logger().getOrAddComponent("AddConfigTransportLegacyTest"));
    }
};

TEST_F(AddConfigTransportLegacyTest, ToLegacyAndBack)
{
    const auto config = CreateConfig();
    config.setTransportOption("tls");
    config.setPort(7500);
    StreamingConfig(config).setPort(7600);

    const PropertyObjectPtr legacy = toLegacyAddDeviceConfig(config);
    ASSERT_EQ(Entry(legacy, "Device", "dev").getPropertyValue(TransportOptionConfigProperty), "tls");
    ASSERT_EQ(Entry(legacy, "Device", "dev").getPropertyValue(PortConfigProperty), 7500);
    ASSERT_EQ(Entry(legacy, "Streaming", "str").getPropertyValue(PortConfigProperty), 7600);

    // A serializer of an older version writes the legacy config
    const auto serializer = JsonSerializerWithVersion(3);
    config.serialize(serializer);
    const PropertyObjectPtr serialized = JsonDeserializer().deserialize(serializer.getOutput());
    ASSERT_EQ(Entry(serialized, "Device", "dev").getPropertyValue(PortConfigProperty), 7500);

    const auto back = FromLegacy(legacy);
    ExpectSelection(back, "tls", 7500);
    ExpectSelection(StreamingConfig(back), "plain", 7600);
}

TEST_F(AddConfigTransportLegacyTest, FromLegacyTakesSelection)
{
    const auto legacy = LegacyConfig();
    Entry(legacy, "Device", "dev").setPropertyValue(TransportOptionConfigProperty, "tls");

    ExpectSelection(FromLegacy(legacy), "tls", 7421);

    Entry(legacy, "Device", "dev").setPropertyValue(TransportOptionConfigProperty, "wss");
    ASSERT_THROW(FromLegacy(legacy).getTransportOption(), NotFoundException);
}

// An entry left at the module default gives way to the options of the server
TEST_F(AddConfigTransportLegacyTest, FromLegacyWithServerOptions)
{
    const auto defaults = FromLegacy(LegacyConfig(), ServerCapabilities(ServerOptions()));
    ExpectSelection(defaults, "plain", 7510);
    ExpectSelection(StreamingConfig(defaults), "plain", 7510);

    ExpectSelection(FromLegacy(LegacyConfig(), ServerCapabilities(TransportOptionsById({TestTransportOption("tls", 7500)}))), "tls", 7500);

    const auto legacy = LegacyConfig();
    Entry(legacy, "Device", "dev").setPropertyValue(TransportOptionConfigProperty, "tls");
    Entry(legacy, "Streaming", "str").setPropertyValue(PortConfigProperty, 9000);
    const auto changed = FromLegacy(legacy, ServerCapabilities(ServerOptions()));
    ExpectSelection(changed, "tls", 7500);
    ExpectSelection(StreamingConfig(changed), "plain", 9000);
}

TEST_F(AddConfigTransportLegacyTest, FromLegacyTypeWithoutSelection)
{
    const auto withoutOptions = CreateDeviceType(TransportOptionsById({}), SelectionConfig("", 7000));
    const auto legacy = LegacyConfig(withoutOptions);
    Entry(legacy, "Device", "dev").setPropertyValue(PortConfigProperty, 7500);
    ASSERT_EQ(FromLegacy(legacy, nullptr, withoutOptions).getPort(), 7500);

    auto flat = PropertyObject();
    flat.addProperty(IntProperty(PortConfigProperty, 7500));
    const auto withoutPort = FromLegacy(flat, nullptr, CreateDeviceType(TypeOptions(), PropertyObject()));
    ASSERT_EQ(withoutPort.getPort(), -1);
    ASSERT_FALSE(withoutPort.getTypeConfig().hasProperty(PortConfigProperty));
}

END_NAMESPACE_OPENDAQ
