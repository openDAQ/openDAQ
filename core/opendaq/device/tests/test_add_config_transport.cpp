#include <gtest/gtest.h>
#include <opendaq/add_component_config_factory.h>
#include <opendaq/add_device_config_private_ptr.h>
#include <opendaq/add_streaming_options_ptr.h>
#include <opendaq/component_type_builder_factory.h>
#include <opendaq/container_utils.h>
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
    static DictPtr<IString, ITransportOption> TypeOptions()
    {
        return TransportOptionsById({TestTransportOption("tls", 7421, SecurityMode::Encrypted), TestTransportOption("plain", 7420)});
    }

    static DictPtr<IString, ITransportOption> PlainFirstOptions()
    {
        return TransportOptionsById({TestTransportOption("plain", 7420), TestTransportOption("tls", 7421, SecurityMode::Encrypted)});
    }

    // The default config of a module that declares the selection, set to the first option and its port
    static PropertyObjectPtr SelectionConfig(const DictPtr<IString, ITransportOption>& options)
    {
        const TransportOptionPtr first = FirstValue(options);
        auto config = PropertyObject();
        config.addProperty(StringProperty(TransportOptionConfigProperty, first.assigned() ? first.getId() : String("")));
        config.addProperty(IntProperty(PortConfigProperty, first.assigned() ? first.getPort() : 7000));
        return config;
    }

    static DeviceTypePtr CreateDeviceType(const DictPtr<IString, ITransportOption>& options = TypeOptions(),
                                          const PropertyObjectPtr& defaultConfig = nullptr)
    {
        return DeviceTypeBuilder()
            .setId("dev")
            .setName("dev")
            .setConnectionStringPrefix("dev")
            .setDeviceKind(DeviceKind::Mirrored)
            .setDefaultConfig(defaultConfig.assigned() ? defaultConfig : SelectionConfig(options))
            .setAvailableTransportOptions(options)
            .build();
    }

    static StreamingTypePtr CreateStreamingType(const DictPtr<IString, ITransportOption>& options = TypeOptions(),
                                                const PropertyObjectPtr& defaultConfig = nullptr)
    {
        return StreamingTypeBuilder()
            .setId("str")
            .setName("str")
            .setConnectionStringPrefix("str")
            .setDefaultConfig(defaultConfig.assigned() ? defaultConfig : SelectionConfig(options))
            .setAvailableTransportOptions(options)
            .build();
    }

    static AddDeviceConfigPtr CreateConfig(const DeviceTypePtr& deviceType = CreateDeviceType())
    {
        return AddDeviceConfig(deviceType, Dict<IString, IStreamingType>({{"str", CreateStreamingType()}}), nullptr, True);
    }

    static PropertyObjectPtr Properties(const BaseObjectPtr& config)
    {
        return config.asPtr<IPropertyObject>();
    }

    static PropertyObjectPtr OptionsObject(const BaseObjectPtr& config)
    {
        return Properties(config).getPropertyValue("AvailableTransportOptions");
    }

    static AddStreamingConfigPtr StreamingConfig(const AddDeviceConfigPtr& config)
    {
        return config.getStreamingOptions().getAvailableStreamingConfigs().get("str");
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
    static AddDeviceConfigPtr Load(const std::string& saved,
                                   const DeviceTypePtr& deviceType = CreateDeviceType(),
                                   const StreamingTypePtr& streamingType = CreateStreamingType())
    {
        AddDeviceConfigPtr loaded;
        JsonDeserializer().callCustomProc(
            [&](const SerializedObjectPtr& serialized)
            {
                loaded = BoundAddDeviceConfig(serialized,
                                              Dict<IString, IDeviceType>({{"dev", deviceType}}),
                                              Dict<IString, IStreamingType>({{"str", streamingType}}),
                                              True);
            },
            saved);
        return loaded;
    }

    // A config with a selected Streaming type, whose types both list plain first
    static AddDeviceConfigPtr PlainFirstConfig()
    {
        const auto config = AddDeviceConfig(CreateDeviceType(PlainFirstOptions()),
                                            Dict<IString, IStreamingType>({{"str", CreateStreamingType(PlainFirstOptions())}}),
                                            nullptr,
                                            True);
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

    // A config with a selected Streaming type, for a server with the given options. The modules declare plain as default.
    static AddDeviceConfigPtr ServerConfig(const DictPtr<IString, ITransportOption>& serverOptions)
    {
        const auto config = AddDeviceConfig(CreateDeviceType(PlainFirstOptions()),
                                            Dict<IString, IStreamingType>({{"str", CreateStreamingType(PlainFirstOptions())}}),
                                            ServerCapabilities(serverOptions),
                                            True);
        config.getStreamingOptions().setStreamingType("str");
        return config;
    }

    static DictPtr<IString, ITransportOption> TlsFirstServerOptions()
    {
        return TransportOptionsById({TestTransportOption("tls", 7500, SecurityMode::Encrypted), TestTransportOption("plain", 7510)});
    }

    static DictPtr<IString, ITransportOption> TlsOnlyServerOptions()
    {
        return TransportOptionsById({TestTransportOption("tls", 7500, SecurityMode::Encrypted)});
    }

    static AddDeviceConfigPtr BindToPlainFirstTypes(const AddDeviceConfigPtr& config)
    {
        const auto deviceTypes = Dict<IString, IDeviceType>({{"dev", CreateDeviceType(PlainFirstOptions())}});
        const auto streamingTypes = Dict<IString, IStreamingType>({{"str", CreateStreamingType(PlainFirstOptions())}});
        return config.asPtr<IAddDeviceConfigPrivate>().bind(deviceTypes, streamingTypes);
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

TEST_F(AddConfigTransportTest, ListsTypeOptions)
{
    const auto config = CreateConfig();

    ASSERT_EQ(config.getAvailableTransportOptions().getKeyList(), List<IString>("tls", "plain"));
    ExpectSelection(config, "tls", 7421);
    ExpectSelection(StreamingConfig(config), "tls", 7421);

    // The selection is in the type config only
    ASSERT_FALSE(Properties(config).hasProperty("TransportOption"));
    ASSERT_FALSE(Properties(config).hasProperty("Port"));
    ASSERT_FALSE(Properties(StreamingConfig(config)).hasProperty("TransportOption"));
    ASSERT_FALSE(Properties(StreamingConfig(config)).hasProperty("Port"));
}

// The module declares plain, the second option, as its default
TEST_F(AddConfigTransportTest, StartsWithModuleDefault)
{
    const auto plainDefault = SelectionConfig(PlainFirstOptions());
    const auto config = AddDeviceConfig(CreateDeviceType(TypeOptions(), plainDefault),
                                        Dict<IString, IStreamingType>({{"str", CreateStreamingType(TypeOptions(), plainDefault)}}),
                                        nullptr,
                                        True);

    ExpectSelection(config, "plain", 7420);
    ExpectSelection(StreamingConfig(config), "plain", 7420);
}

// The server does not announce plain, the default of the modules
TEST_F(AddConfigTransportTest, StartsWithFirstOptionTheServerAnnounces)
{
    const auto config = ServerConfig(TlsOnlyServerOptions());

    ExpectSelection(config, "tls", 7500);
    ExpectSelection(StreamingConfig(config), "tls", 7500);
}

// Only the port comes from the server: the other fields, the description included, are those of the client type
TEST_F(AddConfigTransportTest, OptionDescribedByType)
{
    const auto typeOptions = TransportOptionsById({TransportOptionBuilder("plain").setPort(7420).setDescription("Client").build()});
    const auto serverOptions = TransportOptionsById({TransportOptionBuilder("plain").setPort(7510).setDescription("Server").build()});

    const auto config = AddDeviceConfig(CreateDeviceType(typeOptions), nullptr, ServerCapabilities(serverOptions), True);

    const TransportOptionPtr option = config.getAvailableTransportOptions().get("plain");
    ASSERT_EQ(option.getPort(), 7510);
    ASSERT_EQ(option.getDescription(), "Client");
}

// The port starts at the port of the selected option as the server announces it
TEST_F(AddConfigTransportTest, StartsWithPortOfServer)
{
    const auto config = ServerConfig(TlsFirstServerOptions());

    ExpectSelection(config, "plain", 7510);
    ExpectSelection(StreamingConfig(config), "plain", 7510);
}

TEST_F(AddConfigTransportTest, TypeConfigHoldsTheSelection)
{
    const auto config = CreateConfig();
    const auto typeConfig = config.getTypeConfig();

    config.setTransportOption("plain");
    ASSERT_EQ(typeConfig.getPropertyValue(TransportOptionConfigProperty), "plain");
    ASSERT_EQ(typeConfig.getPropertyValue(PortConfigProperty), 7420);

    typeConfig.setPropertyValue(TransportOptionConfigProperty, "tls");
    ASSERT_EQ(config.getTransportOption().getId(), "tls");

    typeConfig.setPropertyValue(PortConfigProperty, 9000);
    ASSERT_EQ(config.getPort(), 9000);
}

TEST_F(AddConfigTransportTest, PortFollowsSelectedOption)
{
    const auto config = CreateConfig();
    const auto streamingConfig = StreamingConfig(config);

    config.setTransportOption("plain");
    streamingConfig.setTransportOption("plain");
    ExpectSelection(config, "plain", 7420);
    ExpectSelection(streamingConfig, "plain", 7420);

    config.setTransportOption("tls");
    streamingConfig.setTransportOption("tls");
    ExpectSelection(config, "tls", 7421);
    ExpectSelection(streamingConfig, "tls", 7421);
}

TEST_F(AddConfigTransportTest, ChangedPortStays)
{
    const auto config = CreateConfig();
    const auto streamingConfig = StreamingConfig(config);
    config.setPort(9000);
    streamingConfig.setPort(9001);

    config.setTransportOption("plain");
    streamingConfig.setTransportOption("plain");
    ASSERT_EQ(config.getTransportOption().getPort(), 7420);
    ASSERT_EQ(config.getPort(), 9000);
    ASSERT_EQ(streamingConfig.getPort(), 9001);

    config.setTransportOption("tls");
    ASSERT_EQ(config.getPort(), 9000);
}

// A port equal to the one of the selected option cannot be told from a port that was not changed
TEST_F(AddConfigTransportTest, PortEqualToOptionPortFollows)
{
    const auto config = CreateConfig();
    config.setPort(7421);

    config.setTransportOption("plain");
    ASSERT_EQ(config.getPort(), 7420);
}

TEST_F(AddConfigTransportTest, SetPortMinusOneUsesOptionPortAgain)
{
    const auto config = CreateConfig();
    config.setPort(9000);
    config.setPort(-1);
    ExpectSelection(config, "tls", 7421);

    config.setTransportOption("plain");
    config.setPort(9000);
    config.setPort(-1);
    ExpectSelection(config, "plain", 7420);

    const auto streamingConfig = AddStreamingConfig(CreateStreamingType());
    streamingConfig.setPort(9000);
    streamingConfig.setPort(-1);
    ExpectSelection(streamingConfig, "tls", 7421);
}

TEST_F(AddConfigTransportTest, InvalidSelection)
{
    const auto config = CreateConfig();

    ASSERT_THROW(config.setTransportOption("wss"), NotFoundException);
    ExpectSelection(config, "tls", 7421);

    config.getTypeConfig().setPropertyValue(TransportOptionConfigProperty, "wss");
    ASSERT_THROW(config.getTransportOption(), NotFoundException);
}

// The Port property of the type config limits the port
TEST_F(AddConfigTransportTest, PortLimitedByTypeConfig)
{
    auto limited = PropertyObject();
    limited.addProperty(StringProperty(TransportOptionConfigProperty, "tls"));
    limited.addProperty(IntPropertyBuilder(PortConfigProperty, 7421).setMinValue(1).setMaxValue(65535).build());
    const auto config = CreateConfig(CreateDeviceType(TypeOptions(), limited));

    config.setPort(70000);
    ASSERT_EQ(config.getPort(), 65535);
}

// A module without options can declare the properties too; there is nothing to select
TEST_F(AddConfigTransportTest, WithoutTransportOptions)
{
    const auto noOptions = TransportOptionsById({});
    const auto config = AddDeviceConfig(CreateDeviceType(noOptions),
                                        Dict<IString, IStreamingType>({{"str", CreateStreamingType(noOptions)}}),
                                        nullptr,
                                        True);

    ASSERT_EQ(config.getAvailableTransportOptions().getCount(), 0u);
    ASSERT_EQ(OptionsObject(config).getAllProperties().getCount(), 0u);
    ASSERT_FALSE(config.getTransportOption().assigned());
    ASSERT_THROW(config.setTransportOption("plain"), NotFoundException);

    ASSERT_EQ(config.getPort(), 7000);
    config.setPort(7500);
    ASSERT_EQ(config.getPort(), 7500);
    config.setPort(-1);
    ASSERT_EQ(config.getPort(), 7000);

    ASSERT_FALSE(StreamingConfig(config).getTransportOption().assigned());
    ASSERT_EQ(StreamingConfig(config).getPort(), 7000);
}

TEST_F(AddConfigTransportTest, TypeConfigWithoutSelectionProperties)
{
    const auto config = AddDeviceConfig(CreateDeviceType(TypeOptions(), PropertyObject()),
                                        Dict<IString, IStreamingType>({{"str", CreateStreamingType(TypeOptions(), PropertyObject())}}),
                                        nullptr,
                                        True);

    for (const auto& selecting : {Properties(config), Properties(StreamingConfig(config))})
    {
        const auto device = selecting.asPtrOrNull<IAddDeviceConfig, AddDeviceConfigPtr>();
        const auto streaming = selecting.asPtrOrNull<IAddStreamingConfig, AddStreamingConfigPtr>();
        if (device.assigned())
        {
            ASSERT_EQ(device.getAvailableTransportOptions().getKeyList(), List<IString>("tls", "plain"));
            ASSERT_FALSE(device.getTransportOption().assigned());
            ASSERT_THROW(device.setTransportOption("plain"), InvalidStateException);
            ASSERT_EQ(device.getPort(), -1);
            ASSERT_THROW(device.setPort(7500), InvalidStateException);
        }
        else
        {
            ASSERT_EQ(streaming.getAvailableTransportOptions().getKeyList(), List<IString>("tls", "plain"));
            ASSERT_FALSE(streaming.getTransportOption().assigned());
            ASSERT_THROW(streaming.setTransportOption("plain"), InvalidStateException);
            ASSERT_EQ(streaming.getPort(), -1);
            ASSERT_THROW(streaming.setPort(7500), InvalidStateException);
        }
    }
}

TEST_F(AddConfigTransportTest, Clone)
{
    const auto config = CreateConfig();
    config.setTransportOption("plain");
    config.setPort(9000);
    StreamingConfig(config).setTransportOption("plain");

    const PropertyObjectPtr cloned = config.asPtr<IPropertyObjectInternal>().clone();
    const auto clonedConfig = cloned.asPtrOrNull<IAddDeviceConfig, AddDeviceConfigPtr>();
    ASSERT_TRUE(clonedConfig.assigned());
    ASSERT_EQ(clonedConfig.getAvailableTransportOptions().getKeyList(), List<IString>("tls", "plain"));
    ExpectSelection(clonedConfig, "plain", 9000);
    ExpectSelection(StreamingConfig(clonedConfig), "plain", 7420);

    // The clone is a copy
    clonedConfig.setPort(9001);
    ASSERT_EQ(config.getPort(), 9000);
}

// The options are the AvailableTransportOptions child object. Neither it nor the dictionary of the getter can be changed.
TEST_F(AddConfigTransportTest, OptionsAreReadOnlyProperties)
{
    const auto config = ServerConfig(TlsFirstServerOptions());

    for (const auto& selecting : {Properties(config), Properties(config.getStreamingOptions().getStreamingConfig())})
    {
        const auto options = OptionsObject(selecting);
        ASSERT_TRUE(options.isFrozen());
        const PropertyObjectPtr tls = options.getPropertyValue("tls");
        ASSERT_TRUE(tls.supportsInterface<ITransportOption>());
        ASSERT_EQ(tls.getPropertyValue("Id"), "tls");
        ASSERT_EQ(tls.getPropertyValue("Port"), 7500);
        ASSERT_EQ(tls.getPropertySelectionValue("SecurityMode"), "Encrypted");

        ASSERT_THROW(selecting.setPropertyValue("AvailableTransportOptions.tls.Port", 9000), FrozenException);
        ASSERT_THROW(tls.setPropertyValue("Port", 9000), AccessDeniedException);
        ASSERT_THROW(selecting.setPropertyValue("AvailableTransportOptions", PropertyObject()), AccessDeniedException);
        ASSERT_EQ(tls.getPropertyValue("Port"), 7500);
    }

    ASSERT_THROW(config.getAvailableTransportOptions().set("wss", TestTransportOption("wss", 7443)), FrozenException);
    ExpectOptions(config.getAvailableTransportOptions(), List<IString>("tls", "plain"), {7500, 7510});
}

// A clone, a full serialization and a bind each give a config whose options object is frozen again
TEST_F(AddConfigTransportTest, OptionsStayFrozen)
{
    const auto config = ServerConfig(TlsFirstServerOptions());

    const auto serializer = JsonSerializer();
    config.serialize(serializer);
    const AddDeviceConfigPtr deserialized = JsonDeserializer().deserialize(serializer.getOutput(), nullptr, nullptr);
    const auto cloned = config.asPtr<IPropertyObjectInternal>().clone().asPtr<IAddDeviceConfig, AddDeviceConfigPtr>();

    for (const auto& copy : {cloned, deserialized, BindToPlainFirstTypes(config)})
    {
        ASSERT_TRUE(OptionsObject(copy).isFrozen());
        ASSERT_TRUE(OptionsObject(copy.getStreamingOptions().getStreamingConfig()).isFrozen());
        ExpectOptions(copy.getAvailableTransportOptions(), List<IString>("tls", "plain"), {7500, 7510});
    }
}

// The saved form holds the selection in the type config, without the options
TEST_F(AddConfigTransportTest, SavedFormLeavesOutOptions)
{
    const auto config = ServerConfig(TlsFirstServerOptions());
    config.setTransportOption("tls");

    const auto saved = SavedForm(config);
    ASSERT_EQ(saved.find("AvailableTransportOptions"), std::string::npos);
    ASSERT_EQ(saved.find("selectedTransportOption"), std::string::npos);
    ASSERT_NE(saved.find(R"("TransportOption":"tls")"), std::string::npos);
    ASSERT_NE(saved.find(R"("Port":7500)"), std::string::npos);
}

// A load takes the options from the type even when a saved form holds option values
TEST_F(AddConfigTransportTest, LoadIgnoresOptionsInSavedForm)
{
    const auto config = PlainFirstConfig();
    config.setTransportOption("tls");
    std::string saved = SavedForm(config);

    const std::string propValues = R"("propValues":{)";
    const auto pos = saved.find(propValues);
    ASSERT_NE(pos, std::string::npos);
    saved.insert(pos + propValues.size(),
                 R"("AvailableTransportOptions":{"__type":"PropertyObject","propValues":)"
                 R"({"tls":{"__type":"PropertyObject","propValues":{"Port":9999}}}},)");

    const auto loaded = Load(saved, CreateDeviceType(PlainFirstOptions()));

    ASSERT_EQ(loaded.getAvailableTransportOptions().get("tls").getPort(), 7421);
    ExpectSelection(loaded, "tls", 7421);
}

TEST_F(AddConfigTransportTest, BindKeepsSelection)
{
    const auto config = CreateConfig();
    config.setTransportOption("plain");
    config.getStreamingOptions().setStreamingType("str");
    config.getStreamingOptions().getStreamingConfig().setTransportOption("plain");
    config.getStreamingOptions().getStreamingConfig().setPort(9000);

    const auto bound = Bind(config);
    ASSERT_EQ(bound.getAvailableTransportOptions().getKeyList(), List<IString>("tls", "plain"));
    ExpectSelection(bound, "plain", 7420);
    ExpectSelection(bound.getStreamingOptions().getStreamingConfig(), "plain", 9000);
}

TEST_F(AddConfigTransportTest, BindKeepsChangedPort)
{
    const auto config = CreateConfig();
    config.setPort(9000);

    ExpectSelection(Bind(config), "tls", 9000);
}

// The bound config does not move to another option silently
TEST_F(AddConfigTransportTest, BoundConfigRejectsUnknownSelection)
{
    const auto config = CreateConfig();
    config.setTransportOption("plain");

    const auto bound =
        Bind(config, CreateDeviceType(TransportOptionsById({TestTransportOption("tls", 7421), TestTransportOption("wss", 7414)})));
    ASSERT_THROW(bound.getTransportOption(), NotFoundException);
}

TEST_F(AddConfigTransportTest, LoadKeepsModuleDefault)
{
    const auto loaded = Load(SavedForm(PlainFirstConfig()), CreateDeviceType(PlainFirstOptions()), CreateStreamingType(PlainFirstOptions()));

    ExpectSelection(loaded, "plain", 7420);
    ExpectSelection(loaded.getStreamingOptions().getStreamingConfig(), "plain", 7420);
}

TEST_F(AddConfigTransportTest, LoadKeepsOptionThatIsNotDefault)
{
    const auto config = PlainFirstConfig();
    config.setTransportOption("tls");
    config.getStreamingOptions().getStreamingConfig().setTransportOption("tls");

    const auto loaded = Load(SavedForm(config), CreateDeviceType(PlainFirstOptions()), CreateStreamingType(PlainFirstOptions()));

    ExpectSelection(loaded, "tls", 7421);
    ExpectSelection(loaded.getStreamingOptions().getStreamingConfig(), "tls", 7421);
}

TEST_F(AddConfigTransportTest, LoadKeepsChangedPort)
{
    const auto config = PlainFirstConfig();
    config.setPort(9000);
    config.getStreamingOptions().getStreamingConfig().setPort(9001);

    const auto loaded = Load(SavedForm(config), CreateDeviceType(PlainFirstOptions()), CreateStreamingType(PlainFirstOptions()));

    ExpectSelection(loaded, "plain", 9000);
    ExpectSelection(loaded.getStreamingOptions().getStreamingConfig(), "plain", 9001);
}

// A saved selection that the loaded type does not list fails the connection: the device must not move to another option
TEST_F(AddConfigTransportTest, LoadedUnknownSelectionRejected)
{
    const auto config = CreateConfig();
    config.setTransportOption("plain");
    config.getStreamingOptions().setStreamingType("str");
    config.getStreamingOptions().getStreamingConfig().setTransportOption("plain");
    const auto saved = SavedForm(config);

    const auto tlsOnly = TransportOptionsById({TestTransportOption("tls", 7421, SecurityMode::Encrypted)});
    ASSERT_THROW(Load(saved, CreateDeviceType(tlsOnly)).getTransportOption(), NotFoundException);
    ASSERT_THROW(Load(saved, CreateDeviceType(), CreateStreamingType(tlsOnly)).getStreamingOptions().getStreamingConfig().getTransportOption(),
                 NotFoundException);
}

TEST_F(AddConfigTransportTest, BindKeepsServerOptions)
{
    const auto config = ServerConfig(TlsFirstServerOptions());
    config.setTransportOption("tls");
    config.getStreamingOptions().getStreamingConfig().setTransportOption("tls");

    const auto bound = BindToPlainFirstTypes(config);

    ExpectOptions(bound.getAvailableTransportOptions(), List<IString>("tls", "plain"), {7500, 7510});
    ExpectSelection(bound, "tls", 7500);

    const auto streaming = bound.getStreamingOptions().getStreamingConfig();
    ExpectOptions(streaming.getAvailableTransportOptions(), List<IString>("tls", "plain"), {7500, 7510});
    ExpectSelection(streaming, "tls", 7500);
}

TEST_F(AddConfigTransportTest, BindKeepsServerPortOfModuleDefault)
{
    const auto bound = BindToPlainFirstTypes(ServerConfig(TlsFirstServerOptions()));

    ExpectSelection(bound, "plain", 7510);
    ExpectSelection(bound.getStreamingOptions().getStreamingConfig(), "plain", 7510);
}

// A server with TLS only: the bound config must not get the plain option of the type
TEST_F(AddConfigTransportTest, BindKeepsTlsOnlyServer)
{
    const auto bound = BindToPlainFirstTypes(ServerConfig(TlsOnlyServerOptions()));

    ExpectOptions(bound.getAvailableTransportOptions(), List<IString>("tls"), {7500});
    ExpectSelection(bound, "tls", 7500);
    ASSERT_THROW(bound.setTransportOption("plain"), NotFoundException);

    const auto streaming = bound.getStreamingOptions().getStreamingConfig();
    ExpectOptions(streaming.getAvailableTransportOptions(), List<IString>("tls"), {7500});
    ExpectSelection(streaming, "tls", 7500);
}

TEST_F(AddConfigTransportTest, BindKeepsChangedPortOnServerOption)
{
    const auto config = ServerConfig(TlsFirstServerOptions());
    config.setPort(9000);

    const auto bound = BindToPlainFirstTypes(config);

    ASSERT_EQ(bound.getTransportOption().getPort(), 7510);
    ASSERT_EQ(bound.getPort(), 9000);
}

// Binding twice gives the same result, as adding a device with the config of another device does
TEST_F(AddConfigTransportTest, BindTwiceKeepsServerOptions)
{
    const auto config = ServerConfig(TlsFirstServerOptions());
    config.setTransportOption("tls");

    const auto bound = BindToPlainFirstTypes(BindToPlainFirstTypes(config));

    ExpectOptions(bound.getAvailableTransportOptions(), List<IString>("tls", "plain"), {7500, 7510});
    ExpectSelection(bound, "tls", 7500);
}

TEST_F(AddConfigTransportTest, BindDropsOptionsTheTypeDoesNotList)
{
    const auto tlsOnlyType = TransportOptionsById({TestTransportOption("tls", 7421, SecurityMode::Encrypted)});
    const auto config = ServerConfig(TlsFirstServerOptions());
    config.setTransportOption("tls");

    const auto bound = Bind(config, CreateDeviceType(tlsOnlyType));

    ExpectOptions(bound.getAvailableTransportOptions(), List<IString>("tls"), {7500});
    ExpectSelection(bound, "tls", 7500);
}

// A saved file holds the selection and the port, not the options of the server: they come from the type on load
TEST_F(AddConfigTransportTest, LoadTakesOptionsFromTheType)
{
    const auto config = ServerConfig(TlsFirstServerOptions());
    config.setTransportOption("tls");
    config.getStreamingOptions().getStreamingConfig().setTransportOption("tls");

    const auto loaded = Load(SavedForm(config), CreateDeviceType(PlainFirstOptions()), CreateStreamingType(PlainFirstOptions()));

    ExpectOptions(loaded.getAvailableTransportOptions(), List<IString>("plain", "tls"), {7420, 7421});
    ExpectSelection(loaded, "tls", 7500);
    ExpectSelection(loaded.getStreamingOptions().getStreamingConfig(), "tls", 7500);
}

TEST_F(AddConfigTransportTest, SerializeDeserialize)
{
    const auto config = CreateConfig();
    config.setTransportOption("plain");
    config.setPort(9000);
    config.getStreamingOptions().setStreamingType("str");
    config.getStreamingOptions().getStreamingConfig().setTransportOption("plain");

    const auto serializer = JsonSerializer();
    config.serialize(serializer);
    const AddDeviceConfigPtr deserialized = JsonDeserializer().deserialize(serializer.getOutput(), nullptr, nullptr);

    ASSERT_EQ(deserialized.getAvailableTransportOptions().getKeyList(), List<IString>("tls", "plain"));
    ExpectSelection(deserialized, "plain", 9000);
    ExpectSelection(StreamingConfig(deserialized), "plain", 7420);
}

TEST_F(AddConfigTransportTest, AddStreamingConfig)
{
    const auto config = AddStreamingConfig(CreateStreamingType());
    ExpectSelection(config, "tls", 7421);

    config.setTransportOption("plain");
    ExpectSelection(config, "plain", 7420);
    config.setPort(9000);
    ExpectSelection(config, "plain", 9000);
    ASSERT_THROW(config.setTransportOption("wss"), NotFoundException);

    const auto withoutOptions = AddStreamingConfig(CreateStreamingType(TransportOptionsById({})));
    ASSERT_THROW(withoutOptions.setTransportOption("plain"), NotFoundException);
    ASSERT_FALSE(withoutOptions.getTransportOption().assigned());
    ASSERT_EQ(OptionsObject(withoutOptions).getAllProperties().getCount(), 0u);
    ASSERT_EQ(withoutOptions.getPort(), 7000);
    withoutOptions.setPort(9000);
    ASSERT_EQ(withoutOptions.getPort(), 9000);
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

    // Selects plain on the device, sets the device port to 7500 and the streaming port to 7600
    static AddDeviceConfigPtr ChangedConfig(const DeviceTypePtr& deviceType = CreateDeviceType())
    {
        const auto config = CreateConfig(deviceType);
        config.setTransportOption("plain");
        config.setPort(7500);
        StreamingConfig(config).setPort(7600);
        return config;
    }

    static PropertyObjectPtr LegacyConfig(const DeviceTypePtr& deviceType = CreateDeviceType())
    {
        return createLegacyAddDeviceConfig(
            Dict<IString, IDeviceType>({{"dev", deviceType}}), Dict<IString, IStreamingType>({{"str", CreateStreamingType()}}), True);
    }

    static AddDeviceConfigPtr FromLegacy(const PropertyObjectPtr& legacy,
                                         const DeviceTypePtr& deviceType = CreateDeviceType(),
                                         const StreamingTypePtr& streamingType = CreateStreamingType(),
                                         const ListPtr<IServerCapability>& capabilities = nullptr)
    {
        return fromLegacyAddDeviceConfig(legacy,
                                         deviceType,
                                         Dict<IString, IStreamingType>({{"str", streamingType}}),
                                         capabilities,
                                         True,
                                         Logger().getOrAddComponent("AddConfigTransportLegacyTest"));
    }
};

TEST_F(AddConfigTransportLegacyTest, ToLegacyCarriesSelectionAndPort)
{
    const PropertyObjectPtr legacy = toLegacyAddDeviceConfig(ChangedConfig());

    ASSERT_EQ(Entry(legacy, "Device", "dev").getPropertyValue(TransportOptionConfigProperty), "plain");
    ASSERT_EQ(Entry(legacy, "Device", "dev").getPropertyValue(PortConfigProperty), 7500);
    ASSERT_EQ(Entry(legacy, "Streaming", "str").getPropertyValue(TransportOptionConfigProperty), "tls");
    ASSERT_EQ(Entry(legacy, "Streaming", "str").getPropertyValue(PortConfigProperty), 7600);
}

// A config serialized for an older peer (serializer version 3) goes through the translation
TEST_F(AddConfigTransportLegacyTest, SerializedForOlderPeerCarriesPort)
{
    const auto serializer = JsonSerializerWithVersion(3);
    ChangedConfig().serialize(serializer);
    const PropertyObjectPtr legacy = JsonDeserializer().deserialize(serializer.getOutput());

    ASSERT_EQ(Entry(legacy, "Device", "dev").getPropertyValue(PortConfigProperty), 7500);
}

TEST_F(AddConfigTransportLegacyTest, FromLegacyTakesSelectionAndPort)
{
    const auto legacy = LegacyConfig();
    Entry(legacy, "Device", "dev").setPropertyValue(TransportOptionConfigProperty, "plain");
    Entry(legacy, "Device", "dev").setPropertyValue(PortConfigProperty, 7500);
    Entry(legacy, "Streaming", "str").setPropertyValue(PortConfigProperty, 7600);

    const auto config = FromLegacy(legacy);

    ExpectSelection(config, "plain", 7500);
    ExpectSelection(StreamingConfig(config), "tls", 7600);
}

TEST_F(AddConfigTransportLegacyTest, FromLegacyUnknownSelectionRejected)
{
    const auto legacy = LegacyConfig();
    Entry(legacy, "Device", "dev").setPropertyValue(TransportOptionConfigProperty, "wss");

    ASSERT_THROW(FromLegacy(legacy).getTransportOption(), NotFoundException);
}

TEST_F(AddConfigTransportLegacyTest, LegacyRoundTripKeepsSelectionAndPort)
{
    const auto config = FromLegacy(toLegacyAddDeviceConfig(ChangedConfig()));

    ExpectSelection(config, "plain", 7500);
    ExpectSelection(StreamingConfig(config), "tls", 7600);
}

// The selection of a default legacy config follows the options of the server, as without a config
TEST_F(AddConfigTransportLegacyTest, FromLegacyTakesOptionOfServer)
{
    const auto serverOptions = TransportOptionsById({TestTransportOption("plain", 7510)});

    const auto config = FromLegacy(LegacyConfig(), CreateDeviceType(), CreateStreamingType(), ServerCapabilities(serverOptions));

    ExpectSelection(config, "plain", 7510);
    ExpectSelection(StreamingConfig(config), "plain", 7510);
}

TEST_F(AddConfigTransportLegacyTest, FromLegacyTakesPortOfServer)
{
    const auto config = FromLegacy(LegacyConfig(), CreateDeviceType(), CreateStreamingType(), ServerCapabilities(TlsFirstServerOptions()));

    ExpectSelection(config, "tls", 7500);
    ExpectSelection(StreamingConfig(config), "tls", 7500);
}

TEST_F(AddConfigTransportLegacyTest, FromLegacyOptionOfEntryWinsOverServer)
{
    const auto legacy = LegacyConfig();
    Entry(legacy, "Device", "dev").setPropertyValue(TransportOptionConfigProperty, "plain");

    const auto config = FromLegacy(legacy, CreateDeviceType(), CreateStreamingType(), ServerCapabilities(TlsFirstServerOptions()));

    ExpectSelection(config, "plain", 7510);
    ExpectSelection(StreamingConfig(config), "tls", 7500);
}

TEST_F(AddConfigTransportLegacyTest, FromLegacyPortOfEntryWinsOverServer)
{
    const auto legacy = LegacyConfig();
    Entry(legacy, "Streaming", "str").setPropertyValue(PortConfigProperty, 9000);

    const auto config = FromLegacy(legacy, CreateDeviceType(), CreateStreamingType(), ServerCapabilities(TlsFirstServerOptions()));

    ExpectSelection(config, "tls", 7500);
    ExpectSelection(StreamingConfig(config), "tls", 9000);
}

// A type without transport options keeps the legacy Port in the module's Port
TEST_F(AddConfigTransportLegacyTest, FromLegacyTypeWithoutOptionsKeepsModulePort)
{
    const auto deviceType = CreateDeviceType(TransportOptionsById({}));
    const auto legacy = LegacyConfig(deviceType);
    Entry(legacy, "Device", "dev").setPropertyValue(PortConfigProperty, 7500);

    const auto config = FromLegacy(legacy, deviceType);

    ASSERT_EQ(config.getPort(), 7500);
    ASSERT_EQ(config.getTypeConfig().getPropertyValue(PortConfigProperty), 7500);
}

// A legacy Port has no place in a type config without one
TEST_F(AddConfigTransportLegacyTest, FromLegacyPortOfTypeWithoutPortDropped)
{
    const auto deviceType = CreateDeviceType(TypeOptions(), PropertyObject());
    auto legacy = PropertyObject();
    legacy.addProperty(IntProperty(PortConfigProperty, 7500));

    const auto config = FromLegacy(legacy, deviceType);

    ASSERT_EQ(config.getPort(), -1);
    ASSERT_FALSE(config.getTypeConfig().hasProperty(PortConfigProperty));
}

END_NAMESPACE_OPENDAQ
