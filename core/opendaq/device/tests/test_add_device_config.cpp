#include <gtest/gtest.h>
#include <opendaq/add_component_config_factory.h>
#include <opendaq/add_device_config_private_ptr.h>
#include <opendaq/add_streaming_config_private_ptr.h>
#include <opendaq/add_streaming_options_impl.h>
#include <opendaq/authentication_method_factory.h>
#include <opendaq/add_device_config_legacy.h>
#include <opendaq/address_info_factory.h>
#include <opendaq/address_info_utils.h>
#include <opendaq/component_type_builder_factory.h>
#include <opendaq/device_info_factory.h>
#include <opendaq/device_info_internal_ptr.h>
#include <coreobjects/property_object_factory.h>
#include <coreobjects/property_factory.h>
#include <coreobjects/property_object_internal_ptr.h>
#include <coretypes/json_serializer_factory.h>
#include <coretypes/json_deserializer_factory.h>
#include <coretypes/type_manager_factory.h>
#include <testutils/transport_options.h>
#include <functional>

BEGIN_NAMESPACE_OPENDAQ

class AddDeviceConfigTest : public testing::Test
{
protected:
    static constexpr StreamingTopology NonDefaultTopology =
        (AddStreamingOptionsImpl::DefaultStreamingTopology == StreamingTopology::MinHops) ? StreamingTopology::MinConnections
                                                                                          : StreamingTopology::MinHops;

    static DeviceTypePtr createDeviceType(DeviceKind kind,
                                          Int port = 7420,
                                          const DictPtr<IString, ITransportOption>& transportOptions = nullptr)
    {
        auto defaultConfig = PropertyObject();
        defaultConfig.addProperty(IntProperty("Port", port));
        auto builder = DeviceTypeBuilder().setId("dev").setName("dev").setConnectionStringPrefix("dev").setDefaultConfig(defaultConfig);
        if (transportOptions.assigned())
            builder.setAvailableTransportOptions(transportOptions);
        if (kind != DeviceKind::Unspecified)
            builder.setDeviceKind(kind);
        return builder.build();
    }

    static StreamingTypePtr createStreamingType(const StringPtr& id, const StringPtr& linkedDeviceTypeId = "")
    {
        auto defaultConfig = PropertyObject();
        defaultConfig.addProperty(StringProperty("Id", id));

        auto builder = StreamingTypeBuilder().setId(id).setName(id).setConnectionStringPrefix(id);
        if (linkedDeviceTypeId.getLength() == 0)
            return builder.setDefaultConfig(defaultConfig).build();

        defaultConfig.addProperty(IntProperty("Port", 7420));
        const auto linkedDeviceType = DeviceTypeBuilder()
                                          .setId(linkedDeviceTypeId)
                                          .setConnectionStringPrefix(linkedDeviceTypeId)
                                          .setDefaultConfig(defaultConfig)
                                          .build();
        return builder.setLinkedDeviceType(linkedDeviceType).build();
    }

    static DeviceTypePtr createDeviceTypeWithTransportOptions(const DictPtr<IString, ITransportOption>& transportOptions)
    {
        return createDeviceType(DeviceKind::Adapter, 7420, transportOptions);
    }

    static DictPtr<IString, ITransportOption> typeTransportOptions()
    {
        return TransportOptionsById({TestTransportOption("plain", 7420), TestTransportOption("ws-tls", 7421, SecurityMode::Encrypted)});
    }

    static StreamingTypePtr createStreamingTypeWithTransportOptions(const StringPtr& id)
    {
        auto defaultConfig = PropertyObject();
        defaultConfig.addProperty(StringProperty("Id", id));
        return StreamingTypeBuilder()
            .setId(id)
            .setName(id)
            .setConnectionStringPrefix(id)
            .setDefaultConfig(defaultConfig)
            .setAvailableTransportOptions(typeTransportOptions())
            .build();
    }

    static ServerCapabilityPtr createCapability(const StringPtr& prefix,
                                                const DictPtr<IString, ITransportOption>& transportOptions,
                                                ProtocolType protocolType = ProtocolType::Configuration)
    {
        return ServerCapability(prefix, prefix, protocolType).setPrefix(prefix).setAvailableTransportOptions(transportOptions);
    }

    static DeviceInfoPtr createDeviceInfo(const StringPtr& connectionString,
                                          const ListPtr<IServerCapability>& capabilities = List<IServerCapability>())
    {
        auto info = DeviceInfo(connectionString);
        for (const auto& capability : capabilities)
            info.asPtr<IDeviceInfoInternal>().addServerCapability(capability);
        return info;
    }

    static AddDeviceConfigPtr createLinkedConfig()
    {
        auto streamingTypes = Dict<IString, IStreamingType>();
        streamingTypes.set("other", createStreamingType("other", "otherDev"));
        streamingTypes.set("linked", createStreamingType("linked", "dev"));
        streamingTypes.set("linked2", createStreamingType("linked2", "dev"));
        return AddDeviceConfig(createDeviceType(DeviceKind::Mirrored), streamingTypes, true);
    }

    static AddDeviceConfigPtr createMirroredConfig()
    {
        auto streamingTypes = Dict<IString, IStreamingType>();
        streamingTypes.set("b", createStreamingType("b"));
        streamingTypes.set("a", createStreamingType("a"));
        return AddDeviceConfig(createDeviceType(DeviceKind::Mirrored), streamingTypes, true);
    }

    static std::string serialize(const PropertyObjectPtr& obj)
    {
        const auto serializer = JsonSerializer();
        obj.serialize(serializer);
        return serializer.getOutput();
    }

    static std::string serializeForUpdate(const PropertyObjectPtr& obj)
    {
        const auto serializer = JsonSerializer();
        obj.asPtr<IUpdatable>().serializeForUpdate(serializer);
        return serializer.getOutput();
    }

    static AddDeviceConfigPtr bindSaved(const std::string& json,
                                        const DictPtr<IString, IDeviceType>& deviceTypes,
                                        const DictPtr<IString, IStreamingType>& streamingTypes,
                                        Bool scanOnAdd = true)
    {
        AddDeviceConfigPtr bound;
        JsonDeserializer().callCustomProc(
            [&](const SerializedObjectPtr& saved) { bound = BoundAddDeviceConfig(saved, deviceTypes, streamingTypes, scanOnAdd); }, json);
        return bound;
    }

    static BaseObjectPtr deserialize(const std::string& json, const BaseObjectPtr& context = nullptr)
    {
        return JsonDeserializer().deserialize(json, context, nullptr);
    }

    static BaseObjectPtr roundTrip(const PropertyObjectPtr& obj)
    {
        const auto json = serialize(obj);
        const auto deserialized = deserialize(json, TypeManager());
        EXPECT_EQ(serialize(deserialized), json);
        return deserialized;
    }
};

TEST_F(AddDeviceConfigTest, Defaults)
{
    const auto deviceType = createDeviceType(DeviceKind::Adapter);
    const auto streamingTypes = Dict<IString, IStreamingType>({{"a", createStreamingType("a")}});
    const auto config = AddDeviceConfig(deviceType, streamingTypes, false);

    ASSERT_EQ(config.getDeviceType(), deviceType);
    ASSERT_EQ(config.getPropertyValue("DeviceType"), "dev");
    ASSERT_TRUE(config.getProperty("DeviceType").getReadOnly());
    ASSERT_EQ(config.getConnectionString(), "");
    ASSERT_EQ(config.getTypeConfig().getPropertyValue("Port"), 7420);
    ASSERT_EQ(config.getPrimaryAddressType(), AddressType::IPv4);
    ASSERT_FALSE(config.getScanOnAdd());
    ASSERT_EQ(config.getProperty("ScanOnAdd").getDefaultValue(), false);

    ASSERT_FALSE(config.hasProperty("Streaming"));
    ASSERT_FALSE(config.getStreamingOptions().assigned());
    ASSERT_FALSE(config.hasProperty("TransportConfig"));
    ASSERT_FALSE(config.getTransportConfig().assigned());
}

TEST_F(AddDeviceConfigTest, TransportConfigListsTypeOptionsTheCapabilityLists)
{
    const auto deviceType = createDeviceTypeWithTransportOptions(typeTransportOptions());
    const auto fromType = AddDeviceConfig(deviceType, nullptr, true).getTransportConfig();
    ASSERT_EQ(fromType.getAvailableTransportOptions().getKeyList(), List<IString>("plain", "ws-tls"));

    const auto capabilities = List<IServerCapability>(createCapability("other", TransportOptionsById({TestTransportOption("plain", 1)})),
                                                      createCapability("dev", TransportOptionsById({TestTransportOption("ws-tls", 8421)})));
    const auto transportConfig = AddDeviceConfig(deviceType, nullptr, true, createDeviceInfo("", capabilities)).getTransportConfig();
    ASSERT_EQ(transportConfig.getAvailableTransportOptions().getKeyList(), List<IString>("ws-tls"));
    ASSERT_EQ(transportConfig.getPort(), 8421);
}

TEST_F(AddDeviceConfigTest, TransportConfigListsAllTypeOptionsWithoutMatchingCapabilityOptions)
{
    const auto deviceType = createDeviceTypeWithTransportOptions(typeTransportOptions());
    const auto capabilityWithoutOptions =
        List<IServerCapability>(ServerCapability("dev", "dev", ProtocolType::Configuration).setPrefix("dev"));
    const auto otherPrefixOnly =
        List<IServerCapability>(createCapability("other", TransportOptionsById({TestTransportOption("plain", 1)})));
    const auto capabilityWithOtherOptions =
        List<IServerCapability>(createCapability("dev", TransportOptionsById({TestTransportOption("wss", 8414)})));

    for (const auto& capabilities : {capabilityWithoutOptions, otherPrefixOnly, capabilityWithOtherOptions})
    {
        const auto transportConfig = AddDeviceConfig(deviceType, nullptr, true, createDeviceInfo("", capabilities)).getTransportConfig();
        ASSERT_EQ(transportConfig.getAvailableTransportOptions().getKeyList(), List<IString>("plain", "ws-tls"));
    }
}

TEST_F(AddDeviceConfigTest, TransportConfigListsFirstTypeOptionAtPortOfCapabilityWithoutOptions)
{
    const auto deviceType = createDeviceTypeWithTransportOptions(typeTransportOptions());
    const auto capabilities =
        List<IServerCapability>(ServerCapability("dev", "dev", ProtocolType::Configuration).setPrefix("dev").setPort(7500));

    const auto transportConfig = AddDeviceConfig(deviceType, nullptr, true, createDeviceInfo("", capabilities)).getTransportConfig();
    const auto listed = transportConfig.getAvailableTransportOptions();
    ASSERT_EQ(listed.getKeyList(), List<IString>("plain", "ws-tls"));
    ASSERT_EQ(listed.get("plain").getPort(), 7500);
    ASSERT_EQ(listed.get("ws-tls").getPort(), 7421);
    ASSERT_EQ(transportConfig.getPort(), 7500);
}

TEST_F(AddDeviceConfigTest, ConnectionStringIsReadOnlyAndNotSaved)
{
    const auto deviceTypes = Dict<IString, IDeviceType>({{"dev", createDeviceType(DeviceKind::Adapter)}});
    const auto config = AddDeviceConfig(deviceTypes.get("dev"), nullptr, true);
    config.asPtr<IAddDeviceConfigPrivate>().setConnectionString("dev://host/path");

    const auto property = config.getAllProperties().getItemAt(1);
    ASSERT_EQ(property.getName(), "ConnectionString");
    ASSERT_TRUE(property.getReadOnly());
    ASSERT_EQ(config.getPropertyValue("ConnectionString"), "dev://host/path");

    const AddDeviceConfigPtr cloned = config.asPtr<IPropertyObjectInternal>().clone().asPtr<IAddDeviceConfig>();
    ASSERT_EQ(cloned.getConnectionString(), "dev://host/path");
    const AddDeviceConfigPtr deserialized = roundTrip(config).asPtr<IAddDeviceConfig>();
    ASSERT_EQ(deserialized.getConnectionString(), "dev://host/path");

    ASSERT_EQ(serializeForUpdate(config).find("ConnectionString"), std::string::npos);
    ASSERT_EQ(config.asPtr<IAddDeviceConfigPrivate>().bind(deviceTypes, nullptr).getConnectionString(), "");
}

TEST_F(AddDeviceConfigTest, ConnectionStringIsNormalised)
{
    const auto deviceType = createDeviceTypeWithTransportOptions(typeTransportOptions());
    const std::vector<std::pair<std::string, std::string>> cases = {
        {"dev://127.0.0.1:7420/path?a=1", "dev://127.0.0.1:7420/path"},
        {"dev://[fe80::1%eth0]:7421", "dev://[fe80::1%eth0]:7421"},
        {"dev://host:port", "dev://host:port"},
        {"daq://openDAQ_sim01:7420", "daq://openDAQ_sim01:7420"},
        {"daq://openDAQ_sim01", "daq://openDAQ_sim01"},
    };

    for (const auto& [connectionString, expected] : cases)
    {
        SCOPED_TRACE(connectionString);
        const auto config = AddDeviceConfig(deviceType, nullptr, true);
        config.asPtr<IAddDeviceConfigPrivate>().setConnectionString(connectionString);
        ASSERT_EQ(config.getConnectionString(), expected);
    }
}

TEST_F(AddDeviceConfigTest, SetConnectionString)
{
    const auto config = AddDeviceConfig(createDeviceTypeWithTransportOptions(typeTransportOptions()), nullptr, true);
    const auto configPrivate = config.asPtr<IAddDeviceConfigPrivate>();
    const auto transportConfig = config.getTransportConfig();

    for (const auto& connectionString : {"dev://", ""})
    {
        SCOPED_TRACE(connectionString);
        ASSERT_THROW(configPrivate.setConnectionString(connectionString), InvalidParameterException);
    }

    const auto implicit = AddDeviceConfig(createDeviceTypeWithTransportOptions(typeTransportOptions()), nullptr, true);
    implicit.asPtr<IAddDeviceConfigPrivate>().setConnectionString("dev://host:7425");
    ASSERT_EQ(implicit.getTransportConfig().getPort(), 7420);
    ASSERT_FALSE(IsExplicit(implicit.getTransportConfig(), "Port"));
    ASSERT_FALSE(IsExplicit(implicit.getTransportConfig(), "TransportOption"));

    transportConfig.setTransportOption("ws-tls");
    configPrivate.setConnectionString("dev://host");
    ASSERT_EQ(transportConfig.getTransportOption().getId(), "ws-tls");

    configPrivate.setConnectionString("dev://[::1]:7425");
    ASSERT_EQ(config.getPrimaryAddressType(), AddressType::IPv4);
    ASSERT_EQ(transportConfig.getTransportOption().getId(), "ws-tls");
    ASSERT_EQ(transportConfig.getPort(), 7421);

    transportConfig.setPort(7600);
    configPrivate.setConnectionString("dev://host:7426");
    ASSERT_EQ(config.getConnectionString(), "dev://host:7426");
    ASSERT_EQ(transportConfig.getPort(), 7600);

    ASSERT_THROW(configPrivate.setConnectionString("other://host:7427?Port=7500"), InvalidParameterException);
    ASSERT_EQ(config.getConnectionString(), "dev://host:7426");
    ASSERT_EQ(config.getTypeConfig().getPropertyValue("Port"), 7420);
}

TEST_F(AddDeviceConfigTest, ConnectionStringSetsDefaults)
{
    const auto withoutTransport =
        AddDeviceConfig(createDeviceType(DeviceKind::Adapter), nullptr, true, createDeviceInfo("dev://[::1]:9999?Port=7500&Unknown=1"));
    ASSERT_EQ(withoutTransport.getPrimaryAddressType(), AddressType::IPv6);
    ASSERT_EQ(withoutTransport.getTypeConfig().getPropertyValue("Port"), 7500);
    ASSERT_EQ(withoutTransport.getConnectionString(), "dev://[::1]:9999");

    auto credentialTypeConfig = PropertyObject();
    credentialTypeConfig.addProperty(StringProperty("Username", ""));
    credentialTypeConfig.addProperty(StringProperty("Password", ""));
    const auto credentialType = DeviceTypeBuilder()
                                    .setId("dev")
                                    .setName("dev")
                                    .setConnectionStringPrefix("dev")
                                    .setDeviceKind(DeviceKind::Adapter)
                                    .setDefaultConfig(credentialTypeConfig)
                                    .addAuthenticationMethod(StandardUserNamePasswordAuthenticationMethod())
                                    .build();
    const auto credential = AddDeviceConfig(credentialType, nullptr, true, createDeviceInfo("dev://host?Username=user&Password=pass"))
                                .getAuthenticationConfig()
                                .getSuppliedCredential();
    ASSERT_EQ(credential.get("UserName"), "user");
    ASSERT_EQ(credential.get("Password"), "pass");

    const auto explicitCredential = AddDeviceConfig(credentialType, nullptr, true);
    explicitCredential.getTypeConfig().setPropertyValue("Username", "typeuser");
    const auto authenticationConfig = explicitCredential.getAuthenticationConfig();
    authenticationConfig.setSuppliedCredential(Dict<IString, IString>({{"UserName", "explicit"}, {"Password", "pw"}}));
    const auto explicitCredentialPrivate = explicitCredential.asPtr<IAddDeviceConfigPrivate>();
    explicitCredentialPrivate.setConnectionString("dev://host");
    ASSERT_EQ(authenticationConfig.getSuppliedCredential().get("UserName"), "explicit");
    explicitCredentialPrivate.setConnectionString("dev://host?Username=user&Password=pw");
    ASSERT_EQ(authenticationConfig.getSuppliedCredential().get("UserName"), "user");

    const auto deviceType = createDeviceTypeWithTransportOptions(typeTransportOptions());
    const auto transportConfigFor =
        [&deviceType](const StringPtr& connectionString, const ListPtr<IServerCapability>& capabilities = List<IServerCapability>())
    {
        const auto config = AddDeviceConfig(deviceType, nullptr, true, createDeviceInfo(connectionString, capabilities));
        return config.getTransportConfig();
    };

    ASSERT_EQ(AddDeviceConfig(deviceType, nullptr, true, createDeviceInfo("dev://127.0.0.1:7421")).getConnectionString(),
              "dev://127.0.0.1:7421");

    const auto defaultPort = transportConfigFor("dev://127.0.0.1:7420");
    ASSERT_EQ(defaultPort.getTransportOption().getId(), "plain");
    ASSERT_FALSE(IsExplicit(defaultPort, "Port"));

    const auto otherOptionPort = transportConfigFor("dev://127.0.0.1:7421");
    ASSERT_EQ(otherOptionPort.getTransportOption().getId(), "plain");
    ASSERT_EQ(otherOptionPort.getPort(), 7421);
    ASSERT_FALSE(IsExplicit(otherOptionPort, "Port"));
    ASSERT_FALSE(IsExplicit(otherOptionPort, "TransportOption"));

    ASSERT_FALSE(IsExplicit(transportConfigFor("daq://openDAQ_sim01:9999"), "Port"));

    const auto capabilities = List<IServerCapability>(
        createCapability("dev", TransportOptionsById({TestTransportOption("plain", 7500), TestTransportOption("ws-tls", 8421)})));
    const auto advertisedPort = transportConfigFor("dev://127.0.0.1:7500", capabilities);
    ASSERT_EQ(advertisedPort.getTransportOption().getId(), "plain");
    ASSERT_EQ(advertisedPort.getPort(), 7500);
    ASSERT_FALSE(IsExplicit(advertisedPort, "Port"));
    ASSERT_TRUE(IsExplicit(advertisedPort, "TransportOption"));

    const auto otherAdvertisedPort = transportConfigFor("dev://127.0.0.1:8421", capabilities);
    ASSERT_EQ(otherAdvertisedPort.getTransportOption().getId(), "ws-tls");
    ASSERT_EQ(otherAdvertisedPort.getPort(), 8421);
    ASSERT_TRUE(IsExplicit(otherAdvertisedPort, "TransportOption"));
    ASSERT_FALSE(IsExplicit(otherAdvertisedPort, "Port"));

    const auto typePortWithCapability = transportConfigFor("dev://127.0.0.1:7420", capabilities);
    ASSERT_EQ(typePortWithCapability.getTransportOption().getId(), "plain");
    ASSERT_EQ(typePortWithCapability.getPort(), 7420);
    ASSERT_EQ(typePortWithCapability.getAvailableTransportOptions().get("ws-tls").getPort(), 7421);
    ASSERT_FALSE(IsExplicit(typePortWithCapability, "Port"));
}

TEST_F(AddDeviceConfigTest, ConnectionStringOfInfoWithOtherPrefixIsThatOfTypeCapability)
{
    const auto deviceType = createDeviceType(DeviceKind::Adapter);
    const auto configFor = [&deviceType](const StringPtr& typeConnectionString)
    {
        const auto typeCapability =
            ServerCapability("dev", "dev", ProtocolType::Configuration).setPrefix("dev").setConnectionString(typeConnectionString);
        const auto otherCapability = ServerCapability("other", "other", ProtocolType::Configuration).setConnectionString("other://h:7420");
        const auto info = createDeviceInfo("other://h:7420", List<IServerCapability>(otherCapability, typeCapability));
        return AddDeviceConfig(deviceType, nullptr, true, info);
    };

    ASSERT_EQ(configFor("dev://h:7500").getConnectionString(), "dev://h:7500");
    ASSERT_THROW(configFor(""), InvalidParameterException);
    ASSERT_EQ(AddDeviceConfig(deviceType, nullptr, true, createDeviceInfo("daq://Vendor_00:11:22:33:44:55")).getConnectionString(),
              "daq://Vendor_00:11:22:33:44:55");
}

TEST_F(AddDeviceConfigTest, StreamingDefaults)
{
    const auto config = createMirroredConfig();
    const auto options = config.getStreamingOptions();

    ASSERT_EQ(options.getStreamingTopology(), StreamingTopology::MinConnections);
    ASSERT_EQ(options.getNestedStreamingReuse(), NestedStreamingReuse::Settings);
    ASSERT_TRUE(options.getNestedStreamingFallback());
    ASSERT_FALSE(options.getStreamingConfig().assigned());
    ASSERT_EQ(options.getPropertyValue("StreamingType"), "Auto");
    ASSERT_EQ(options.getProperty("StreamingType").getSelectionValues(), List<IString>("None", "Auto", "b", "a"));

    const auto configs = options.getAvailableStreamingConfigs();
    ASSERT_EQ(configs.getKeyList(), List<IString>("b", "a"));
    ASSERT_EQ(configs.get("a").getStreamingType().getId(), "a");
    ASSERT_EQ(configs.get("a").getTypeConfig().getPropertyValue("Id"), "a");
}

TEST_F(AddDeviceConfigTest, UnspecifiedAndUnknownKindsHaveStreamingOptions)
{
    const DeviceTypePtr unknownType = deserialize(R"({"__type":"DeviceType","id":"dev","name":"dev","prefix":"dev","deviceKind":99})");
    ASSERT_EQ(static_cast<Int>(unknownType.getDeviceKind()), 99);

    const auto streamingTypes = Dict<IString, IStreamingType>({{"a", createStreamingType("a")}});
    for (const auto& deviceType : {createDeviceType(DeviceKind::Unspecified), unknownType})
    {
        const auto config = AddDeviceConfig(deviceType, streamingTypes, true);
        ASSERT_EQ(config.getStreamingOptions().getAvailableStreamingConfigs().getKeyList(), List<IString>("a"));
    }
}

TEST_F(AddDeviceConfigTest, MirroredWithoutStreamingTypesHasStreamingOptions)
{
    const auto assertEmpty = [](const AddStreamingOptionsPtr& options)
    {
        ASSERT_EQ(options.getProperty("StreamingType").getSelectionValues(), List<IString>("None", "Auto"));
        ASSERT_EQ(options.getAvailableStreamingConfigs().getCount(), 0u);
    };

    for (const auto& streamingTypes : {DictPtr<IString, IStreamingType>(), Dict<IString, IStreamingType>()})
    {
        const auto config = AddDeviceConfig(createDeviceType(DeviceKind::Mirrored), streamingTypes, true);
        assertEmpty(config.getStreamingOptions());
        assertEmpty(roundTrip(config).asPtr<IAddDeviceConfig>().getStreamingOptions());

        const auto deviceTypes = Dict<IString, IDeviceType>({{"dev", config.getDeviceType()}});
        const auto givenTypes = Dict<IString, IStreamingType>({{"a", createStreamingType("a")}});
        assertEmpty(bindSaved(serializeForUpdate(config), deviceTypes, givenTypes).getStreamingOptions());
    }
}

TEST_F(AddDeviceConfigTest, PropertyViewMatchesTypedGetters)
{
    const auto config = createMirroredConfig();
    const auto options = config.getStreamingOptions();
    const auto streamingConfig = options.getAvailableStreamingConfigs().get("a");
    const PropertyObjectPtr configObject = config;
    const PropertyObjectPtr optionsObject = options;

    ASSERT_EQ(configObject.getPropertyValue("TypeConfig").getObject(), config.getTypeConfig().getObject());
    ASSERT_EQ(configObject.getPropertyValue("Streaming").getObject(), optionsObject.getObject());
    ASSERT_EQ(optionsObject.getPropertyValue("a").getObject(), streamingConfig.getObject());
    ASSERT_EQ(streamingConfig.getPropertyValue("TypeConfig").getObject(),
              streamingConfig.getTypeConfig().getObject());

    config.setPrimaryAddressType(AddressType::IPv6);
    ASSERT_EQ(configObject.getPropertyValue("PrimaryAddressType"), static_cast<Int>(AddressType::IPv6));
    configObject.setPropertyValue("ScanOnAdd", false);
    ASSERT_FALSE(config.getScanOnAdd());
    optionsObject.setPropertyValue("StreamingTopology", static_cast<Int>(NonDefaultTopology));
    ASSERT_EQ(options.getStreamingTopology(), NonDefaultTopology);
}

TEST_F(AddDeviceConfigTest, EnumSelectionValues)
{
    const auto config = createMirroredConfig();
    const auto options = config.getStreamingOptions();
    const DictPtr<Int, IString> addressTypes = config.getProperty("PrimaryAddressType").getSelectionValues();
    ASSERT_EQ(addressTypes.getKeyList(), List<Int>(0, 1));
    ASSERT_EQ(addressTypes.getValueList(), List<IString>("IPv4", "IPv6"));
    const DictPtr<Int, IString> modes = options.getProperty("StreamingTopology").getSelectionValues();
    ASSERT_EQ(modes.getKeyList(), List<Int>(0, 1));
    ASSERT_EQ(modes.getValueList(), List<IString>("MinHops", "MinConnections"));

    for (const auto type : {AddressType::IPv4, AddressType::IPv6})
    {
        config.setPrimaryAddressType(type);
        ASSERT_EQ(config.getPrimaryAddressType(), type);
    }

    for (const auto mode : {StreamingTopology::MinHops, StreamingTopology::MinConnections})
    {
        options.setStreamingTopology(mode);
        ASSERT_EQ(options.getStreamingTopology(), mode);
    }
}

TEST_F(AddDeviceConfigTest, ReservedStreamingTypeIdRejected)
{
    for (const auto& id :
         {"", "a.b", "a'b", "StreamingType", "StreamingTopology", "NestedStreamingReuse", "NestedStreamingFallback", "None", "Auto"})
    {
        const auto streamingTypes = Dict<IString, IStreamingType>({{"a", createStreamingType("a")}, {id, createStreamingType("a")}});
        ASSERT_THROW(AddDeviceConfig(createDeviceType(DeviceKind::Mirrored), streamingTypes, true), InvalidParameterException) << id;
    }
}

TEST_F(AddDeviceConfigTest, StreamingOptionsVisibleOnlyForSelectedType)
{
    const auto options = createMirroredConfig().getStreamingOptions();
    const PropertyObjectPtr optionsObject = options;
    const auto visibleNames = [&]
    {
        std::vector<std::string> names;
        for (const auto& property : optionsObject.getVisibleProperties())
            names.push_back(property.getName());
        return names;
    };

    ASSERT_EQ(visibleNames(), (std::vector<std::string>{"StreamingType", "StreamingTopology"}));

    options.setStreamingType(nullptr);
    ASSERT_EQ(visibleNames(), (std::vector<std::string>{"StreamingType"}));

    options.setStreamingType("a");
    ASSERT_EQ(visibleNames(),
              (std::vector<std::string>{"StreamingType", "StreamingTopology", "NestedStreamingReuse", "NestedStreamingFallback", "a"}));

    options.setStreamingType("Auto");
    ASSERT_EQ(visibleNames(), (std::vector<std::string>{"StreamingType", "StreamingTopology"}));
}

TEST_F(AddDeviceConfigTest, StreamingSelection)
{
    const auto options = createMirroredConfig().getStreamingOptions();
    const auto configs = options.getAvailableStreamingConfigs();
    ASSERT_EQ(options.getStreamingType(), "Auto");

    options.setStreamingType("a");
    ASSERT_EQ(options.getStreamingType(), "a");
    ASSERT_EQ(options.getStreamingConfig().getObject(), configs.get("a").getObject());
    ASSERT_EQ(options.getPropertyValue("StreamingType"), "a");

    options.setPropertyValue("StreamingType", "b");
    ASSERT_EQ(options.getStreamingType(), "b");
    ASSERT_EQ(options.getStreamingConfig().getObject(), configs.get("b").getObject());

    options.setStreamingType("Auto");
    ASSERT_EQ(options.getStreamingType(), "Auto");
    ASSERT_FALSE(options.getStreamingConfig().assigned());

    ASSERT_THROW(options.setStreamingType("unknown"), NotFoundException);
    ASSERT_EQ(options.getPropertyValue("StreamingType"), "Auto");

    for (const auto& none : {StringPtr(), String(""), String("None")})
    {
        options.setStreamingType("a");
        options.setStreamingType(none);
        ASSERT_FALSE(options.getStreamingType().assigned());
        ASSERT_FALSE(options.getStreamingConfig().assigned());
        ASSERT_EQ(options.getPropertyValue("StreamingType"), "None");
    }
}

TEST_F(AddDeviceConfigTest, Clone)
{
    const auto config = createLinkedConfig();
    config.getStreamingOptions().setStreamingType("other");
    config.getStreamingOptions().getAvailableStreamingConfigs().get("linked").getTypeConfig().setPropertyValue("Id", "changed");

    const AddDeviceConfigPtr cloned = config.asPtr<IPropertyObjectInternal>().clone().asPtr<IAddDeviceConfig>();
    ASSERT_EQ(cloned.getDeviceType(), config.getDeviceType());
    ASSERT_EQ(cloned.getStreamingOptions().getAvailableStreamingConfigs().get("linked").getTypeConfig().getPropertyValue("Id"), "changed");

    cloned.getTypeConfig().setPropertyValue("Port", 1);
    ASSERT_EQ(config.getTypeConfig().getPropertyValue("Port"), 7420);

    const auto options = cloned.getStreamingOptions();
    ASSERT_NE(options.getObject(), config.getStreamingOptions().getObject());
    ASSERT_EQ(options.getAvailableStreamingConfigs().getKeyList(), List<IString>("other", "linked", "linked2"));

    const auto streamingConfig = options.getStreamingConfig();
    ASSERT_EQ(streamingConfig.getStreamingType().getId(), "other");
    ASSERT_NE(streamingConfig.getObject(), config.getStreamingOptions().getStreamingConfig().getObject());

    streamingConfig.getTypeConfig().setPropertyValue("Id", "changed");
    ASSERT_EQ(config.getStreamingOptions().getStreamingConfig().getTypeConfig().getPropertyValue("Id"), "other");
}

TEST_F(AddDeviceConfigTest, InheritIsSelectedWithLinkedStreamingType)
{
    const auto config = createLinkedConfig();
    const auto options = config.getStreamingOptions();
    ASSERT_EQ(options.getStreamingType(), "Inherit");
    ASSERT_FALSE(options.getStreamingConfig().assigned());
    ASSERT_EQ(getSelectedStreamingConfig(config).getStreamingType().getId(), "linked");
    ASSERT_THROW(createMirroredConfig().getStreamingOptions().setStreamingType("Inherit"), NotFoundException);

    const auto deviceTypes = Dict<IString, IDeviceType>({{"dev", config.getDeviceType()}});
    const auto streamingTypes =
        Dict<IString, IStreamingType>({{"a", createStreamingType("a")}, {"linked", createStreamingType("linked", "dev")}});
    const auto boundOptions = bindSaved(serializeForUpdate(config), deviceTypes, streamingTypes).getStreamingOptions();
    ASSERT_EQ(boundOptions.getStreamingType(), "Inherit");
    ASSERT_EQ(boundOptions.getAvailableStreamingConfigs().getKeyList(), List<IString>("linked"));
}

TEST_F(AddDeviceConfigTest, LinkedStreamingConfigHoldsWholeDefaultConfig)
{
    const auto config = createLinkedConfig();
    config.getTypeConfig().setPropertyValue("Port", 1);

    const auto typeConfig = config.getStreamingOptions().getAvailableStreamingConfigs().get("linked").getTypeConfig();
    ASSERT_EQ(typeConfig.getAllProperties().getCount(), 2u);
    ASSERT_EQ(typeConfig.getPropertyValue("Id"), "linked");
    ASSERT_EQ(typeConfig.getPropertyValue("Port"), 7420);
}

TEST_F(AddDeviceConfigTest, WireFormRoundTrip)
{
    const auto config = createLinkedConfig();
    config.getTypeConfig().setPropertyValue("Port", 1);
    config.setPrimaryAddressType(AddressType::IPv6);
    config.setScanOnAdd(false);
    const auto options = config.getStreamingOptions();
    options.setStreamingType("other");
    options.setStreamingTopology(NonDefaultTopology);
    options.getStreamingConfig().getTypeConfig().setPropertyValue("Id", "changed");

    const AddDeviceConfigPtr deserialized = roundTrip(config).asPtr<IAddDeviceConfig>();
    ASSERT_EQ(deserialized.getTypeConfig().getPropertyValue("Port"), 1);
    const auto deserializedOptions = deserialized.getStreamingOptions();
    ASSERT_EQ(deserializedOptions.getAvailableStreamingConfigs().getKeyList(), options.getAvailableStreamingConfigs().getKeyList());
    ASSERT_EQ(deserializedOptions.getStreamingConfig().getTypeConfig().getPropertyValue("Id"), "changed");

    deserialized.clearPropertyValue("TypeConfig");
    deserialized.clearPropertyValue("ScanOnAdd");
    ASSERT_EQ(deserialized.getTypeConfig().getPropertyValue("Port"), 7420);
    ASSERT_TRUE(deserialized.getScanOnAdd());
}

TEST_F(AddDeviceConfigTest, WireFormWithoutDeviceType)
{
    ASSERT_THROW(deserialize(R"({"__type":"AddDeviceConfig"})"), NotFoundException);
}

TEST_F(AddDeviceConfigTest, WireFormRoundTripNotMirrored)
{
    const auto config = AddDeviceConfig(createDeviceType(DeviceKind::Adapter), nullptr, false);

    const AddDeviceConfigPtr deserialized = roundTrip(config).asPtr<IAddDeviceConfig>();
    ASSERT_FALSE(deserialized.getStreamingOptions().assigned());
}

TEST_F(AddDeviceConfigTest, WireFormBelowVersion4IsLegacy)
{
    const auto config = createMirroredConfig();
    config.getStreamingOptions().setStreamingType("b");

    const auto serializeWithVersion3 = [](const PropertyObjectPtr& obj)
    {
        const auto serializer = JsonSerializerWithVersion(3);
        obj.serialize(serializer);
        return serializer.getOutput();
    };

    ASSERT_EQ(serializeWithVersion3(config), serializeWithVersion3(toLegacyAddDeviceConfig(config)));
}

TEST_F(AddDeviceConfigTest, NoAuthenticationConfigWithoutAuthenticationMethods)
{
    const auto config = createMirroredConfig();
    config.getStreamingOptions().setStreamingType("a");
    ASSERT_FALSE(config.getAuthenticationConfig().assigned());
    ASSERT_FALSE(config.getStreamingOptions().getStreamingConfig().getAuthenticationConfig().assigned());
    ASSERT_FALSE(AddStreamingConfig(createStreamingType("a")).getAuthenticationConfig().assigned());
}

TEST_F(AddDeviceConfigTest, StandaloneStreamingConfig)
{
    const auto streamingType = createStreamingType("a", "dev");
    const auto standalone = AddStreamingConfig(streamingType);
    ASSERT_EQ(standalone.getStreamingType(), streamingType);
    ASSERT_EQ(standalone.getTypeConfig().getPropertyValue("Id"), "a");
    ASSERT_FALSE(standalone.getTransportConfig().assigned());
    ASSERT_EQ(standalone.getConnectionString(), "");
}

TEST_F(AddDeviceConfigTest, StreamingConfigConnectionStringIsReadOnlyAndNotSaved)
{
    const auto config = AddStreamingConfig(createStreamingType("a"));
    config.asPtr<IAddStreamingConfigPrivate>().setConnectionString("a://host");
    ASSERT_EQ(config.getConnectionString(), "a://host");
    ASSERT_TRUE(config.getProperty("ConnectionString").getReadOnly());
    ASSERT_EQ(serializeForUpdate(config).find("ConnectionString"), std::string::npos);

    const auto deviceConfig = createMirroredConfig();
    const auto options = deviceConfig.getStreamingOptions();
    options.setStreamingType("a");
    options.getStreamingConfig().asPtr<IAddStreamingConfigPrivate>().setConnectionString("a://host");
    ASSERT_EQ(serializeForUpdate(deviceConfig).find("ConnectionString"), std::string::npos);
}

TEST_F(AddDeviceConfigTest, StreamingConfigSetsValuesFromConnectionString)
{
    const auto withoutTransport = AddStreamingConfig(createStreamingType("a"), nullptr, "a://host:7500?Id=changed");
    ASSERT_EQ(withoutTransport.getConnectionString(), "a://host:7500");
    ASSERT_EQ(withoutTransport.getTypeConfig().getPropertyValue("Id"), "changed");

    const auto withTransport = AddStreamingConfig(createStreamingTypeWithTransportOptions("a"), nullptr, "a://host:7500");
    ASSERT_EQ(withTransport.getConnectionString(), "a://host:7500");
    ASSERT_EQ(withTransport.getTransportConfig().getPort(), 7500);
    ASSERT_FALSE(IsExplicit(withTransport.getTransportConfig(), "Port"));

    const auto capabilities =
        List<IServerCapability>(createCapability("a", TransportOptionsById({TestTransportOption("plain", 7500)}), ProtocolType::Streaming));
    const auto advertisedPort =
        AddStreamingConfig(createStreamingTypeWithTransportOptions("a"), capabilities, "a://host:7500").getTransportConfig();
    ASSERT_EQ(advertisedPort.getPort(), 7500);
    ASSERT_FALSE(IsExplicit(advertisedPort, "Port"));
}

TEST_F(AddDeviceConfigTest, StreamingConfigRejectsPrefixOnlyAndSmartConnectionStrings)
{
    for (const auto& connectionString : {"a://", "", "daq://openDAQ_sim01"})
    {
        SCOPED_TRACE(connectionString);
        ASSERT_THROW(AddStreamingConfig(createStreamingType("a"), nullptr, connectionString), InvalidParameterException);
    }

    const auto config = AddStreamingConfig(createStreamingType("a"), nullptr, "a://host");
    ASSERT_THROW(config.asPtr<IAddStreamingConfigPrivate>().setConnectionString("daq://openDAQ_sim01"), InvalidParameterException);
    ASSERT_EQ(config.getConnectionString(), "a://host");
}

TEST_F(AddDeviceConfigTest, StreamingConfigConnectionStringWithOtherPrefixChangesNothing)
{
    const auto config = AddStreamingConfig(createStreamingType("a"));
    ASSERT_THROW(config.asPtr<IAddStreamingConfigPrivate>().setConnectionString("other://host?Id=changed"), InvalidParameterException);
    ASSERT_EQ(config.getTypeConfig().getPropertyValue("Id"), "a");
    ASSERT_EQ(config.getConnectionString(), "");
}

TEST_F(AddDeviceConfigTest, StreamingTransportConfigListsTypeOptionsTheCapabilityLists)
{
    const auto streamingType = createStreamingTypeWithTransportOptions("a");
    const auto fromType = AddStreamingConfig(streamingType).getTransportConfig();
    ASSERT_EQ(fromType.getAvailableTransportOptions().getKeyList(), List<IString>("plain", "ws-tls"));

    const auto capabilities = List<IServerCapability>(
        createCapability("a", TransportOptionsById({TestTransportOption("ws-tls", 8421)}), ProtocolType::Streaming));
    const auto config = AddDeviceConfig(createDeviceType(DeviceKind::Mirrored),
                                        Dict<IString, IStreamingType>({{"a", streamingType}}),
                                        true,
                                        createDeviceInfo("", capabilities));
    const auto transportConfig = config.getStreamingOptions().getAvailableStreamingConfigs().get("a").getTransportConfig();
    ASSERT_EQ(transportConfig.getAvailableTransportOptions().getKeyList(), List<IString>("ws-tls"));
    ASSERT_EQ(transportConfig.getPort(), 8421);
}

TEST_F(AddDeviceConfigTest, ConnectionStringSetsAdvertisedTransportOption)
{
    const auto deviceType = createDeviceType(DeviceKind::Mirrored, 7420, typeTransportOptions());
    const auto streamingType = createStreamingTypeWithTransportOptions("a");
    const auto streamingTypes = Dict<IString, IStreamingType>({{"a", streamingType}});
    const auto capabilities = List<IServerCapability>(
        createCapability("dev", TransportOptionsById({TestTransportOption("ws-tls", 8421), TestTransportOption("plain", 8420)})),
        createCapability(
            "a", TransportOptionsById({TestTransportOption("ws-tls", 8423), TestTransportOption("plain", 8422)}), ProtocolType::Streaming));

    const auto expectOption = [](const AddTransportConfigPtr& transportConfig, const std::string& option, bool optionSet)
    {
        ASSERT_EQ(transportConfig.getTransportOption().getId(), option);
        ASSERT_EQ(IsExplicit(transportConfig, "TransportOption"), optionSet);
        ASSERT_FALSE(IsExplicit(transportConfig, "Port"));
    };

    const auto config = AddDeviceConfig(deviceType, streamingTypes, true, createDeviceInfo("dev://h:8421", capabilities));
    // A config created with a connection string keeps the option; without one, the option stays implicit until the add
    expectOption(config.getTransportConfig(), "ws-tls", true);
    expectOption(config.getStreamingOptions().getAvailableStreamingConfigs().get("a").getTransportConfig(), "ws-tls", false);
    expectOption(AddDeviceConfig(deviceType, nullptr, true, createDeviceInfo("", capabilities)).getTransportConfig(), "ws-tls", false);
    expectOption(
        AddDeviceConfig(deviceType, nullptr, true, createDeviceInfo("dev://h:8420", capabilities)).getTransportConfig(), "plain", true);

    expectOption(AddStreamingConfig(streamingType, capabilities, "a://h:8423").getTransportConfig(), "ws-tls", true);
    expectOption(AddStreamingConfig(streamingType, capabilities).getTransportConfig(), "ws-tls", false);
    expectOption(AddStreamingConfig(streamingType, capabilities, "a://h:8422").getTransportConfig(), "plain", true);
}

TEST_F(AddDeviceConfigTest, StreamingObjectsWireFormRoundTrip)
{
    const auto standalone = AddStreamingConfig(createStreamingType("a", "dev"));
    standalone.getTypeConfig().setPropertyValue("Id", "changed");
    const auto config = createLinkedConfig();
    const auto options = config.getStreamingOptions();
    options.setStreamingType("linked");
    const auto linked = options.getStreamingConfig();
    linked.getTypeConfig().setPropertyValue("Id", "changed");

    const AddStreamingOptionsPtr deserializedOptions = roundTrip(options).asPtr<IAddStreamingOptions>();
    ASSERT_EQ(deserializedOptions.getAvailableStreamingConfigs().getKeyList(), List<IString>("other", "linked", "linked2"));
    ASSERT_EQ(deserializedOptions.getStreamingConfig().getTypeConfig().getPropertyValue("Id"), "changed");

    for (const auto& streamingConfig : {standalone, linked})
    {
        const AddStreamingConfigPtr deserialized = roundTrip(streamingConfig).asPtr<IAddStreamingConfig>();
        ASSERT_EQ(deserialized.getTypeConfig().getPropertyValue("Id"), "changed");
    }
}

TEST_F(AddDeviceConfigTest, SaveForm)
{
    const auto config = createMirroredConfig();
    config.getTypeConfig().setPropertyValue("Port", 1);
    const auto options = config.getStreamingOptions();
    options.setStreamingType("b");
    options.getStreamingConfig().getTypeConfig().setPropertyValue("Id", "changed");
    options.getAvailableStreamingConfigs().get("a").getTypeConfig().setPropertyValue("Id", "unused");

    ASSERT_EQ(serializeForUpdate(config),
              R"({"__type":"AddDeviceConfig","deviceTypeId":"dev","propValues":{)"
              R"("Streaming":{"__type":"AddStreamingOptions","propValues":{"StreamingType":"b",)"
              R"("b":{"__type":"AddStreamingConfig","propValues":{"TypeConfig":)"
              R"({"__type":"PropertyObject","propValues":{"Id":"changed"}}}}}},)"
              R"("TypeConfig":{"__type":"PropertyObject","propValues":{"Port":1}}}})");
}

TEST_F(AddDeviceConfigTest, SaveFormIsNotReadable)
{
    ASSERT_THROW(deserialize(serializeForUpdate(createMirroredConfig())), NotFoundException);
}

TEST_F(AddDeviceConfigTest, BindSaveForm)
{
    const auto config = createMirroredConfig();
    config.setPrimaryAddressType(AddressType::IPv6);
    config.setScanOnAdd(false);
    const auto options = config.getStreamingOptions();
    options.setStreamingType("a");
    options.setStreamingTopology(NonDefaultTopology);
    options.setNestedStreamingReuse(NestedStreamingReuse::SettingsAndAuthentication);
    options.setNestedStreamingFallback(false);
    options.getStreamingConfig().getTypeConfig().setPropertyValue("Id", "changed");

    const auto deviceType = createDeviceType(DeviceKind::Mirrored, 7000);
    auto streamingTypes = Dict<IString, IStreamingType>();
    streamingTypes.set("a", createStreamingType("a"));
    streamingTypes.set("c", createStreamingType("c"));

    const auto bound = bindSaved(serializeForUpdate(config), Dict<IString, IDeviceType>({{"dev", deviceType}}), streamingTypes);
    ASSERT_EQ(bound.getDeviceType().getObject(), deviceType.getObject());
    ASSERT_EQ(bound.getTypeConfig().getPropertyValue("Port"), 7000);
    ASSERT_EQ(bound.getPrimaryAddressType(), AddressType::IPv6);
    ASSERT_FALSE(bound.getScanOnAdd());
    ASSERT_EQ(bound.getProperty("ScanOnAdd").getDefaultValue(), true);

    const auto boundOptions = bound.getStreamingOptions();
    ASSERT_EQ(boundOptions.getStreamingTopology(), NonDefaultTopology);
    ASSERT_EQ(boundOptions.getNestedStreamingReuse(), NestedStreamingReuse::SettingsAndAuthentication);
    ASSERT_FALSE(boundOptions.getNestedStreamingFallback());
    ASSERT_EQ(boundOptions.getAvailableStreamingConfigs().getKeyList(), List<IString>("a"));
    ASSERT_EQ(boundOptions.getStreamingConfig().getStreamingType().getObject(), streamingTypes.get("a").getObject());
    ASSERT_EQ(boundOptions.getStreamingConfig().getTypeConfig().getPropertyValue("Id"), "changed");
}

TEST_F(AddDeviceConfigTest, BindAutoDropsStreamingConfigs)
{
    const auto config = createMirroredConfig();
    config.getStreamingOptions().setStreamingType("Auto");
    const auto deviceTypes = Dict<IString, IDeviceType>({{"dev", config.getDeviceType()}});

    const auto streamingTypes = Dict<IString, IStreamingType>(
        {{"a", createStreamingType("a")}, {"c", createStreamingType("c")}, {"Auto", createStreamingType("Auto")}});

    const auto boundOptions = bindSaved(serializeForUpdate(config), deviceTypes, streamingTypes).getStreamingOptions();
    ASSERT_EQ(boundOptions.getStreamingType(), "Auto");
    ASSERT_EQ(boundOptions.getAvailableStreamingConfigs().getCount(), 0u);
}

TEST_F(AddDeviceConfigTest, BindDefaultStreamingOptions)
{
    const auto config = createMirroredConfig();
    const auto deviceTypes = Dict<IString, IDeviceType>({{"dev", config.getDeviceType()}});
    const auto streamingTypes = Dict<IString, IStreamingType>({{"a", createStreamingType("a")}});

    const auto boundOptions = bindSaved(serializeForUpdate(config), deviceTypes, streamingTypes).getStreamingOptions();
    ASSERT_EQ(boundOptions.getStreamingType(), "Auto");
    ASSERT_EQ(boundOptions.getStreamingTopology(), AddStreamingOptionsImpl::DefaultStreamingTopology);
}

TEST_F(AddDeviceConfigTest, BindSaveFormLoadsTransportSelection)
{
    const auto deviceTypes = Dict<IString, IDeviceType>({{"dev", createDeviceTypeWithTransportOptions(typeTransportOptions())}});
    const auto config = AddDeviceConfig(deviceTypes.get("dev"), nullptr, true);
    config.getTransportConfig().setTransportOption("ws-tls");
    config.getTransportConfig().setPort(9000);

    const auto transportConfig = bindSaved(serializeForUpdate(config), deviceTypes, nullptr).getTransportConfig();
    ASSERT_EQ(transportConfig.getTransportOption().getId(), "ws-tls");
    ASSERT_EQ(transportConfig.getPort(), 9000);
}

TEST_F(AddDeviceConfigTest, UpdateRejectsTransportOptionTheConfigDoesNotList)
{
    const auto deviceType = createDeviceTypeWithTransportOptions(typeTransportOptions());
    const auto saved = AddDeviceConfig(deviceType, nullptr, true);
    saved.getTransportConfig().setTransportOption("ws-tls");
    saved.getTransportConfig().setPort(9000);
    saved.setScanOnAdd(false);
    saved.getTypeConfig().setPropertyValue("Port", 1);

    const auto plainOnly = List<IServerCapability>(createCapability("dev", TransportOptionsById({TestTransportOption("plain", 8420)})));
    const auto config = AddDeviceConfig(deviceType, nullptr, true, createDeviceInfo("", plainOnly));
    ASSERT_THROW(JsonDeserializer().update(config.asPtr<IUpdatable>(), serializeForUpdate(saved)), NotFoundException);

    const auto transportConfig = config.getTransportConfig();
    ASSERT_EQ(transportConfig.getAvailableTransportOptions().getKeyList(), List<IString>("plain"));
    ASSERT_EQ(transportConfig.getTransportOption().getId(), "plain");
    ASSERT_FALSE(IsExplicit(transportConfig, "Port"));
    ASSERT_TRUE(config.getScanOnAdd());
    ASSERT_EQ(config.getTypeConfig().getPropertyValue("Port"), 7420);

    config.getTypeConfig().setPropertyValue("Port", 2);
    ASSERT_EQ(config.getTypeConfig().getPropertyValue("Port"), 2);
}

TEST_F(AddDeviceConfigTest, UpdateRejectsStreamingTransportOptionTheConfigDoesNotList)
{
    const auto streamingType = createStreamingTypeWithTransportOptions("a");
    const auto plainOnly =
        List<IServerCapability>(createCapability("a", TransportOptionsById({TestTransportOption("plain", 8420)}), ProtocolType::Streaming));
    const auto change = [](const AddStreamingConfigPtr& config)
    {
        config.getTransportConfig().setTransportOption("ws-tls");
        config.getTypeConfig().setPropertyValue("Id", "changed");
    };
    const auto expectUnchanged = [](const AddStreamingConfigPtr& config)
    {
        ASSERT_EQ(config.getTransportConfig().getTransportOption().getId(), "plain");
        ASSERT_EQ(config.getTypeConfig().getPropertyValue("Id"), "a");
    };

    const auto saved = AddStreamingConfig(streamingType);
    change(saved);
    const auto config = AddStreamingConfig(streamingType, plainOnly);
    ASSERT_THROW(JsonDeserializer().update(config.asPtr<IUpdatable>(), serializeForUpdate(saved)), NotFoundException);
    expectUnchanged(config);

    const auto deviceType = createDeviceType(DeviceKind::Mirrored);
    const auto streamingTypes = Dict<IString, IStreamingType>({{"a", streamingType}});
    const auto savedDevice = AddDeviceConfig(deviceType, streamingTypes, true);
    savedDevice.getStreamingOptions().setStreamingType("a");
    change(savedDevice.getStreamingOptions().getStreamingConfig());
    const auto deviceConfig = AddDeviceConfig(deviceType, streamingTypes, true, createDeviceInfo("", plainOnly));
    ASSERT_THROW(JsonDeserializer().update(deviceConfig.asPtr<IUpdatable>(), serializeForUpdate(savedDevice)), NotFoundException);
    expectUnchanged(deviceConfig.getStreamingOptions().getAvailableStreamingConfigs().get("a"));
}

TEST_F(AddDeviceConfigTest, UpdateWithoutTransportConfigResetsTransportSelection)
{
    const auto config = AddDeviceConfig(createDeviceTypeWithTransportOptions(typeTransportOptions()), nullptr, true);
    config.getTransportConfig().setTransportOption("ws-tls");
    config.getTransportConfig().setPort(9000);

    JsonDeserializer().update(config.asPtr<IUpdatable>(), R"({"__type":"AddDeviceConfig","deviceTypeId":"dev","propValues":{}})");

    const auto transportConfig = config.getTransportConfig();
    ASSERT_EQ(transportConfig.getTransportOption().getId(), "plain");
    ASSERT_EQ(transportConfig.getPort(), 7420);
    ASSERT_FALSE(IsExplicit(transportConfig, "TransportOption"));
    ASSERT_FALSE(IsExplicit(transportConfig, "Port"));
}

TEST_F(AddDeviceConfigTest, BindKeepsTransportPortEqualToTypePort)
{
    const auto deviceTypes = Dict<IString, IDeviceType>({{"dev", createDeviceTypeWithTransportOptions(typeTransportOptions())}});
    const auto config = AddDeviceConfig(deviceTypes.get("dev"), nullptr, true);
    config.getTransportConfig().setTransportOption("ws-tls");
    config.getTransportConfig().setPort(7421);

    const auto transportConfig = config.asPtr<IAddDeviceConfigPrivate>().bind(deviceTypes, nullptr).getTransportConfig();
    ASSERT_EQ(transportConfig.getTransportOption().getId(), "ws-tls");
    ASSERT_TRUE(IsExplicit(transportConfig, "Port"));
    transportConfig.setTransportOption("plain");
    ASSERT_EQ(transportConfig.getPort(), 7421);
}

TEST_F(AddDeviceConfigTest, BindToTypeWithoutTransportOptionsDropsTransportConfig)
{
    const auto config = AddDeviceConfig(createDeviceTypeWithTransportOptions(typeTransportOptions()), nullptr, true);
    const auto withoutOptions = Dict<IString, IDeviceType>({{"dev", createDeviceType(DeviceKind::Adapter)}});
    ASSERT_FALSE(config.asPtr<IAddDeviceConfigPrivate>().bind(withoutOptions, nullptr).getTransportConfig().assigned());
}

TEST_F(AddDeviceConfigTest, BindRejectsTransportOptionTheTypeDoesNotHave)
{
    const auto config = AddDeviceConfig(createDeviceTypeWithTransportOptions(typeTransportOptions()), nullptr, true);
    config.getTransportConfig().setTransportOption("ws-tls");
    const auto streamingConfig = AddStreamingConfig(createStreamingTypeWithTransportOptions("a"));
    streamingConfig.getTransportConfig().setTransportOption("ws-tls");

    const auto withOtherOption = createDeviceTypeWithTransportOptions(TransportOptionsById({TestTransportOption("wss", 7414)}));
    for (const auto& deviceType : {withOtherOption, createDeviceType(DeviceKind::Adapter)})
    {
        ASSERT_THROW(config.asPtr<IAddDeviceConfigPrivate>().bind(Dict<IString, IDeviceType>({{"dev", deviceType}}), nullptr),
                     InvalidValueException);
    }

    const auto withoutOptions = Dict<IString, IStreamingType>({{"a", createStreamingType("a")}});
    ASSERT_THROW(streamingConfig.asPtr<IAddStreamingConfigPrivate>().bind(withoutOptions), NotFoundException);
}

TEST_F(AddDeviceConfigTest, BindListsAllTransportOptionsAtTypePorts)
{
    const auto deviceTypes = Dict<IString, IDeviceType>({{"dev", createDeviceType(DeviceKind::Mirrored, 7420, typeTransportOptions())}});
    const auto streamingTypes = Dict<IString, IStreamingType>({{"a", createStreamingTypeWithTransportOptions("a")}});
    const auto capabilities = List<IServerCapability>(
        createCapability("dev", TransportOptionsById({TestTransportOption("plain", 8420), TestTransportOption("ws-tls", 8421)})),
        createCapability("a", TransportOptionsById({TestTransportOption("ws-tls", 8422)}), ProtocolType::Streaming));
    const auto config = AddDeviceConfig(deviceTypes.get("dev"), streamingTypes, true, createDeviceInfo("dev://h:8420", capabilities));
    config.getStreamingOptions().setStreamingType("a");

    const auto bound = config.asPtr<IAddDeviceConfigPrivate>().bind(deviceTypes, streamingTypes);
    const auto transportConfig = bound.getTransportConfig();
    ASSERT_EQ(transportConfig.getAvailableTransportOptions().getKeyList(), List<IString>("plain", "ws-tls"));
    ASSERT_EQ(transportConfig.getAvailableTransportOptions().get("ws-tls").getPort(), 7421);
    ASSERT_EQ(transportConfig.getPort(), 7420);
    ASSERT_TRUE(IsExplicit(transportConfig, "TransportOption"));
    const auto streamingTransportConfig = bound.getStreamingOptions().getStreamingConfig().getTransportConfig();
    ASSERT_EQ(streamingTransportConfig.getAvailableTransportOptions().getKeyList(), List<IString>("plain", "ws-tls"));
    ASSERT_EQ(streamingTransportConfig.getPort(), 7420);

    config.getTransportConfig().setPort(8421);
    const auto setPort = config.asPtr<IAddDeviceConfigPrivate>().bind(deviceTypes, streamingTypes).getTransportConfig();
    ASSERT_EQ(setPort.getTransportOption().getId(), "plain");
    ASSERT_EQ(setPort.getPort(), 8421);
    ASSERT_TRUE(IsExplicit(setPort, "Port"));
}

TEST_F(AddDeviceConfigTest, BindSaveFormLoadsStreamingTransportSelection)
{
    const auto deviceTypes = Dict<IString, IDeviceType>({{"dev", createDeviceType(DeviceKind::Mirrored)}});
    const auto streamingTypes = Dict<IString, IStreamingType>({{"a", createStreamingTypeWithTransportOptions("a")}});
    const auto config = AddDeviceConfig(deviceTypes.get("dev"), streamingTypes, true);
    config.getStreamingOptions().setStreamingType("a");
    config.getStreamingOptions().getStreamingConfig().getTransportConfig().setTransportOption("ws-tls");
    config.getStreamingOptions().getStreamingConfig().getTransportConfig().setPort(9000);

    const auto bound = bindSaved(serializeForUpdate(config), deviceTypes, streamingTypes);
    const auto transportConfig = bound.getStreamingOptions().getStreamingConfig().getTransportConfig();
    ASSERT_EQ(transportConfig.getTransportOption().getId(), "ws-tls");
    ASSERT_EQ(transportConfig.getPort(), 9000);
}

TEST_F(AddDeviceConfigTest, BindSaveFormTakesUnsetScanOnAddFromCaller)
{
    const auto deviceTypes = Dict<IString, IDeviceType>({{"dev", createDeviceType(DeviceKind::Mirrored)}});
    const auto bound = bindSaved(serializeForUpdate(createMirroredConfig()), deviceTypes, nullptr, false);
    ASSERT_FALSE(bound.getScanOnAdd());
}

TEST_F(AddDeviceConfigTest, BindDeserializedWireForm)
{
    const auto config = createMirroredConfig();
    config.getStreamingOptions().setStreamingType("a");
    config.getStreamingOptions().getStreamingConfig().getTypeConfig().setPropertyValue("Id", "changed");

    const auto deviceType = createDeviceType(DeviceKind::Mirrored);
    const auto streamingTypes = Dict<IString, IStreamingType>({{"a", createStreamingType("a")}, {"b", createStreamingType("b")}});

    const AddDeviceConfigPtr deserialized = deserialize(serialize(config)).asPtr<IAddDeviceConfig>();
    const auto bound =
        deserialized.asPtr<IAddDeviceConfigPrivate>().bind(Dict<IString, IDeviceType>({{"dev", deviceType}}), streamingTypes);
    ASSERT_EQ(bound.getDeviceType().getObject(), deviceType.getObject());

    const auto boundOptions = bound.getStreamingOptions();
    ASSERT_EQ(boundOptions.getStreamingConfig().getStreamingType().getObject(), streamingTypes.get("a").getObject());
    ASSERT_EQ(boundOptions.getStreamingConfig().getTypeConfig().getPropertyValue("Id"), "changed");
}

TEST_F(AddDeviceConfigTest, BindUnknownDeviceType)
{
    const auto config = createMirroredConfig();
    const auto deviceTypes = Dict<IString, IDeviceType>({{"otherDev", createDeviceType(DeviceKind::Mirrored)}});

    ASSERT_THROW(config.asPtr<IAddDeviceConfigPrivate>().bind(deviceTypes, nullptr), NotFoundException);
}

TEST_F(AddDeviceConfigTest, BindOtherSavedObjectIsNull)
{
    auto other = PropertyObject();
    other.addProperty(StringProperty("DeviceType", "dev"));
    const auto deviceTypes = Dict<IString, IDeviceType>({{"dev", createDeviceType(DeviceKind::Mirrored)}});

    ASSERT_FALSE(bindSaved(serializeForUpdate(other), deviceTypes, nullptr).assigned());
}

TEST_F(AddDeviceConfigTest, BindDeviceKindChange)
{
    const auto types = [](DeviceKind kind)
    {
        return Dict<IString, IDeviceType>({{"dev", createDeviceType(kind)}});
    };
    const auto mirroredSave = serializeForUpdate(createMirroredConfig());
    const auto adapterSave = serializeForUpdate(AddDeviceConfig(createDeviceType(DeviceKind::Adapter), nullptr, true));

    ASSERT_FALSE(bindSaved(mirroredSave, types(DeviceKind::Adapter), nullptr).getStreamingOptions().assigned());
    ASSERT_FALSE(bindSaved(mirroredSave, types(DeviceKind::Root), nullptr).getStreamingOptions().assigned());
    const auto boundOptions = bindSaved(adapterSave, types(DeviceKind::Mirrored), nullptr).getStreamingOptions();
    ASSERT_EQ(boundOptions.getStreamingType(), "Auto");
    ASSERT_EQ(boundOptions.getAvailableStreamingConfigs().getCount(), 0u);
}

TEST_F(AddDeviceConfigTest, BindMalformedSaveForm)
{
    const auto deviceTypes = Dict<IString, IDeviceType>({{"dev", createDeviceType(DeviceKind::Mirrored)}});
    const auto streamingTypes = Dict<IString, IStreamingType>({{"a", createStreamingType("a")}});
    const auto config = createMirroredConfig();
    config.getStreamingOptions().setStreamingType("a");
    config.getStreamingOptions().setStreamingTopology(NonDefaultTopology);
    const auto valid = serializeForUpdate(config);

    const auto replaced = [&valid](const std::string& from, const std::string& to)
    {
        auto json = valid;
        const auto pos = json.find(from);
        EXPECT_NE(pos, std::string::npos);
        return json.replace(pos, from.size(), to);
    };

    ASSERT_NO_THROW(bindSaved(valid, deviceTypes, streamingTypes));
    const auto savedTopology = R"("StreamingTopology":)" + std::to_string(static_cast<Int>(NonDefaultTopology));
    ASSERT_THROW(bindSaved(replaced(savedTopology, R"("StreamingTopology":99)"), deviceTypes, streamingTypes),
                 InvalidValueException);
}

TEST_F(AddDeviceConfigTest, BindDropsUnknownStreamingType)
{
    const auto config = createMirroredConfig();
    config.getStreamingOptions().setStreamingType("a");

    const auto deviceTypes = Dict<IString, IDeviceType>({{"dev", config.getDeviceType()}});
    const auto streamingTypes = Dict<IString, IStreamingType>({{"linked", createStreamingType("linked", "dev")}});

    const auto boundOptions = config.asPtr<IAddDeviceConfigPrivate>().bind(deviceTypes, streamingTypes).getStreamingOptions();
    ASSERT_FALSE(boundOptions.getStreamingType().assigned());
    ASSERT_EQ(boundOptions.getAvailableStreamingConfigs().getCount(), 0u);
}

TEST_F(AddDeviceConfigTest, BindDropsUndefinedSavedValues)
{
    const auto config = createMirroredConfig();
    const auto options = config.getStreamingOptions();
    options.setStreamingType("a");
    const auto addDroppedField = [](const PropertyObjectPtr& obj)
    {
        obj.addProperty(IntProperty("Dropped", 0));
        obj.setPropertyValue("Dropped", 1);
    };
    addDroppedField(config);
    addDroppedField(options);
    addDroppedField(options.getStreamingConfig());

    const auto deviceTypes = Dict<IString, IDeviceType>({{"dev", config.getDeviceType()}});
    const auto streamingTypes = Dict<IString, IStreamingType>({{"a", createStreamingType("a")}});
    const auto bound = bindSaved(serializeForUpdate(config), deviceTypes, streamingTypes);

    const auto boundOptions = bound.getStreamingOptions();
    ASSERT_EQ(boundOptions.getStreamingType(), "a");
    ASSERT_FALSE(bound.hasProperty("Dropped"));
    ASSERT_FALSE(boundOptions.hasProperty("Dropped"));
    ASSERT_FALSE(boundOptions.getStreamingConfig().hasProperty("Dropped"));
}

static StreamingTypePtr createCredentialStreamingType(const StringPtr& id, bool userNamePassword)
{
    PropertyObjectPtr defaultTypeConfig = PropertyObject();
    defaultTypeConfig.addProperty(StringProperty("Username", ""));
    defaultTypeConfig.addProperty(StringProperty("Password", ""));

    auto builder = StreamingTypeBuilder().setId(id).setName(id).setConnectionStringPrefix(id).setDefaultConfig(defaultTypeConfig);
    if (userNamePassword)
        builder.addAuthenticationMethod(StandardAnonymousAuthenticationMethod()).addAuthenticationMethod(
            StandardUserNamePasswordAuthenticationMethod());
    return builder.build();
}

// Bind creates the add streaming config for the given Streaming type of the same ID - its values applied, the unset ones
// taking the defaults of the given type.
TEST_F(AddDeviceConfigTest, StreamingConfigBindRebindsToGivenType)
{
    const AddStreamingConfigPtr unboundConfig = AddStreamingConfig(createStreamingType("a"));
    unboundConfig.getTypeConfig().setPropertyValue("Id", "changed");

    const PropertyObjectPtr givenTypeNestedConfig = PropertyObject();
    givenTypeNestedConfig.addProperty(StringProperty("Id", "a"));
    givenTypeNestedConfig.addProperty(IntProperty("Extra", 5));
    const StreamingTypePtr givenType =
        StreamingTypeBuilder().setId("a").setName("a").setConnectionStringPrefix("a").setDefaultConfig(givenTypeNestedConfig).build();

    const AddStreamingConfigPtr boundConfig =
        unboundConfig.asPtr<IAddStreamingConfigPrivate>().bind(Dict<IString, IStreamingType>({{"a", givenType}}));

    const PropertyObjectPtr boundTypeConfig = boundConfig.getTypeConfig();
    ASSERT_EQ(boundConfig.getStreamingType(), givenType);
    ASSERT_EQ(boundTypeConfig.getPropertyValue("Id"), "changed");
    ASSERT_EQ(boundTypeConfig.getPropertyValue("Extra"), 5);
}

// Bind fails when the Streaming type of the config is not among the given types.
TEST_F(AddDeviceConfigTest, StreamingConfigBindUnknownType)
{
    const AddStreamingConfigPtr unboundConfig = AddStreamingConfig(createStreamingType("a"));
    const AddStreamingConfigPrivatePtr unboundConfigPrivate = unboundConfig.asPtr<IAddStreamingConfigPrivate>();

    ASSERT_THROW(unboundConfigPrivate.bind(Dict<IString, IStreamingType>({{"b", createStreamingType("b")}})), NotFoundException);
    ASSERT_THROW(unboundConfigPrivate.bind(nullptr), NotFoundException);
}

TEST_F(AddDeviceConfigTest, StreamingConfigBindKeepsResolvedTransportOptionAtTypePort)
{
    const auto streamingType = createStreamingTypeWithTransportOptions("a");
    const auto capabilities = List<IServerCapability>(createCapability(
        "a", TransportOptionsById({TestTransportOption("plain", 8420), TestTransportOption("ws-tls", 8422)}), ProtocolType::Streaming));

    const auto unboundConfig = AddStreamingConfig(streamingType, capabilities, "a://h:8422");
    const AddStreamingConfigPtr boundConfig =
        unboundConfig.asPtr<IAddStreamingConfigPrivate>().bind(Dict<IString, IStreamingType>({{"a", streamingType}}));
    const auto transportConfig = boundConfig.getTransportConfig();
    ASSERT_EQ(transportConfig.getAvailableTransportOptions().getKeyList(), List<IString>("plain", "ws-tls"));
    ASSERT_EQ(transportConfig.getTransportOption().getId(), "ws-tls");
    ASSERT_TRUE(IsExplicit(transportConfig, "TransportOption"));
    ASSERT_EQ(transportConfig.getPort(), 7421);
}

// Bind keeps the selected authentication method, but drops the supplied credential and resets the deprecated
// Username/Password of a type with the UserNamePassword method.
TEST_F(AddDeviceConfigTest, StreamingConfigBindDropsCredentialsOfAuthenticatedType)
{
    const StreamingTypePtr streamingType = createCredentialStreamingType("a", true);
    const AddStreamingConfigPtr unboundConfig = AddStreamingConfig(streamingType);
    const PropertyObjectPtr unboundTypeConfig = unboundConfig.getTypeConfig();
    unboundTypeConfig.setPropertyValue("Username", "user");
    unboundTypeConfig.setPropertyValue("Password", "pw");
    const AuthenticationConfigPtr unboundAuthenticationConfig = unboundConfig.getAuthenticationConfig();
    unboundAuthenticationConfig.setAuthenticationMethod(StandardUserNamePasswordId);
    unboundAuthenticationConfig.setSuppliedCredential(Dict<IString, IString>({{"UserName", "user"}, {"Password", "pw"}}));

    const AddStreamingConfigPtr boundConfig =
        unboundConfig.asPtr<IAddStreamingConfigPrivate>().bind(Dict<IString, IStreamingType>({{"a", streamingType}}));

    const PropertyObjectPtr boundTypeConfig = boundConfig.getTypeConfig();
    ASSERT_EQ(boundTypeConfig.getPropertyValue("Username"), "");
    ASSERT_EQ(boundTypeConfig.getPropertyValue("Password"), "");
    const AuthenticationConfigPtr boundAuthenticationConfig = boundConfig.getAuthenticationConfig();
    ASSERT_EQ(boundAuthenticationConfig.getAuthenticationMethod().getId(), StandardUserNamePasswordId);
    ASSERT_EQ(boundAuthenticationConfig.getSuppliedCredential().getCount(), 0u);
}

// Bind keeps the Username/Password of a type without authentication methods, as its module still reads them.
TEST_F(AddDeviceConfigTest, StreamingConfigBindKeepsCredentialPropsOfTypeWithoutAuthentication)
{
    const StreamingTypePtr streamingType = createCredentialStreamingType("a", false);
    const AddStreamingConfigPtr unboundConfig = AddStreamingConfig(streamingType);
    const PropertyObjectPtr unboundTypeConfig = unboundConfig.getTypeConfig();
    unboundTypeConfig.setPropertyValue("Username", "user");
    unboundTypeConfig.setPropertyValue("Password", "pw");

    const AddStreamingConfigPtr boundConfig =
        unboundConfig.asPtr<IAddStreamingConfigPrivate>().bind(Dict<IString, IStreamingType>({{"a", streamingType}}));

    const PropertyObjectPtr boundTypeConfig = boundConfig.getTypeConfig();
    ASSERT_EQ(boundTypeConfig.getPropertyValue("Username"), "user");
    ASSERT_EQ(boundTypeConfig.getPropertyValue("Password"), "pw");
}

TEST_F(AddDeviceConfigTest, SortAddressInfos)
{
    using Status = AddressReachabilityStatus;

    auto addressInfos = List<IAddressInfo>();
    for (const auto& [connectionString, type, status] : {std::make_tuple("a", "IPv4", Status::Unreachable),
                                                         std::make_tuple("b", "IPv6", Status::Unknown),
                                                         std::make_tuple("c", "IPv4", Status::Unknown),
                                                         std::make_tuple("d", "IPv4", Status::Reachable),
                                                         std::make_tuple("e", "IPv6", Status::Unreachable),
                                                         std::make_tuple("f", "IPv4", Status::Unknown)})
        addressInfos.pushBack(AddressInfoBuilder()
                                  .setAddress(connectionString)
                                  .setConnectionString(connectionString)
                                  .setType(type)
                                  .setReachabilityStatus(status)
                                  .build());

    auto connectionStrings = List<IString>();
    for (const auto& addressInfo : sortAddressInfos(addressInfos, AddressType::IPv6))
        connectionStrings.pushBack(addressInfo.getConnectionString());

    ASSERT_EQ(connectionStrings, List<IString>("d", "b", "c", "f", "e", "a"));
}

// Each case builds a config and changes it, then checks that clearing it matches a fresh one, credentials included,
// and that a clone keeps the changes
struct AddConfigClearCase
{
    std::string name;
    std::function<PropertyObjectPtr()> create;
    std::function<void(const PropertyObjectPtr&)> configure;
};

class AddConfigClearTest : public testing::TestWithParam<AddConfigClearCase>
{
public:
    static PropertyObjectPtr selectionConfig()
    {
        auto config = PropertyObject();
        config.addProperty(IntProperty("Port", 7420));
        config.addProperty(StringProperty("Extra", "default"));
        return config;
    }

    static DictPtr<IString, ITransportOption> transportOptions()
    {
        return TransportOptionsById({TestTransportOption("plain", 7420), TestTransportOption("tls", 7421, SecurityMode::Encrypted)});
    }

    static DeviceTypePtr deviceType()
    {
        return DeviceTypeBuilder()
            .setId("dev")
            .setName("dev")
            .setConnectionStringPrefix("dev")
            .setDeviceKind(DeviceKind::Mirrored)
            .setDefaultConfig(selectionConfig())
            .setAvailableTransportOptions(transportOptions())
            .addAuthenticationMethod(StandardAnonymousAuthenticationMethod())
            .addAuthenticationMethod(StandardUserNamePasswordAuthenticationMethod())
            .build();
    }

    static StreamingTypePtr streamingType()
    {
        return StreamingTypeBuilder()
            .setId("str")
            .setName("str")
            .setConnectionStringPrefix("str")
            .setDefaultConfig(selectionConfig())
            .setAvailableTransportOptions(transportOptions())
            .addAuthenticationMethod(StandardAnonymousAuthenticationMethod())
            .addAuthenticationMethod(StandardUserNamePasswordAuthenticationMethod())
            .build();
    }

    static AddDeviceConfigPtr addDeviceConfig()
    {
        return AddDeviceConfig(deviceType(), Dict<IString, IStreamingType>({{"str", streamingType()}}), True);
    }

    static void configureAuthentication(const AuthenticationConfigPtr& config)
    {
        config.setAuthenticationMethod(StandardUserNamePasswordId);
        config.setSuppliedCredential(Dict<IString, IString>({{"UserName", "user"}, {"Password", "secret"}}));
    }

    static void configureStreamingConfig(const AddStreamingConfigPtr& config)
    {
        config.getTransportConfig().setTransportOption("tls");
        config.getTransportConfig().setPort(7601);
        config.getTypeConfig().setPropertyValue("Extra", "changed");
        configureAuthentication(config.getAuthenticationConfig());
    }

    static void configureStreamingOptions(const AddStreamingOptionsPtr& options)
    {
        options.setStreamingType("str");
        options.setStreamingTopology(AddStreamingOptionsImpl::DefaultStreamingTopology == StreamingTopology::MinHops
                                         ? StreamingTopology::MinConnections
                                         : StreamingTopology::MinHops);
        configureStreamingConfig(options.getStreamingConfig());
    }

    static void configureAddDeviceConfig(const AddDeviceConfigPtr& config)
    {
        config.getTransportConfig().setTransportOption("tls");
        config.getTransportConfig().setPort(7600);
        config.setPrimaryAddressType(AddressType::IPv6);
        config.setScanOnAdd(False);
        config.getTypeConfig().setPropertyValue("Extra", "changed");
        configureAuthentication(config.getAuthenticationConfig());
        configureStreamingOptions(config.getStreamingOptions());
    }

protected:
    static std::string serialize(const PropertyObjectPtr& obj)
    {
        const auto serializer = JsonSerializer();
        obj.serialize(serializer);
        return serializer.getOutput();
    }

    static void copyValues(const PropertyObjectPtr& source, const PropertyObjectPtr& target)
    {
        for (const auto& property : source.getAllProperties())
        {
            const auto name = property.getName();
            const BaseObjectPtr value = source.getPropertyValue(name);
            if (property.getValueType() == ctObject)
                copyValues(value.asPtr<IPropertyObject>(), target.getPropertyValue(name).asPtr<IPropertyObject>());
            else if (!property.getReadOnly() && target.getPropertyValue(name) != value)
                target.setPropertyValue(name, value);
        }
    }

    static std::vector<AuthenticationConfigPtr> authenticationConfigs(const PropertyObjectPtr& obj)
    {
        std::vector<AuthenticationConfigPtr> configs;
        if (const auto config = obj.asPtrOrNull<IAuthenticationConfig>(); config.assigned())
            configs.push_back(config);

        for (const auto& property : obj.getAllProperties())
        {
            if (property.getValueType() != ctObject)
                continue;
            const auto nested = authenticationConfigs(obj.getPropertyValue(property.getName()).asPtr<IPropertyObject>());
            configs.insert(configs.end(), nested.begin(), nested.end());
        }
        return configs;
    }
};

TEST_P(AddConfigClearTest, ClearsBackToBlank)
{
    const auto& param = GetParam();
    const auto blank = serialize(param.create());

    const PropertyObjectPtr config = param.create();
    param.configure(config);
    const auto configured = serialize(config);
    ASSERT_NE(configured, blank);

    const PropertyObjectPtr cloned = config.asPtr<IPropertyObjectInternal>().clone();
    const auto clonedAuthentication = authenticationConfigs(cloned);
    ASSERT_FALSE(clonedAuthentication.empty());
    for (const auto& authentication : clonedAuthentication)
        ASSERT_GT(authentication.getSuppliedCredential().getCount(), 0u);

    config.clearPropertyValues();
    ASSERT_EQ(serialize(config), blank);
    for (const auto& authentication : authenticationConfigs(config))
        ASSERT_EQ(authentication.getSuppliedCredential().getCount(), 0u);

    const PropertyObjectPtr copied = param.create();
    copyValues(cloned, copied);
    ASSERT_EQ(serialize(copied), configured);
    ASSERT_EQ(serialize(cloned), configured);
}

INSTANTIATE_TEST_SUITE_P(
    AddConfigs,
    AddConfigClearTest,
    testing::Values(
        AddConfigClearCase{"AddDeviceConfig",
                           [] { return AddConfigClearTest::addDeviceConfig().asPtr<IPropertyObject>(); },
                           [](const PropertyObjectPtr& obj) { AddConfigClearTest::configureAddDeviceConfig(obj.asPtr<IAddDeviceConfig>()); }},
        AddConfigClearCase{"AddStreamingOptions",
                           [] { return AddConfigClearTest::addDeviceConfig().getStreamingOptions().asPtr<IPropertyObject>(); },
                           [](const PropertyObjectPtr& obj) { AddConfigClearTest::configureStreamingOptions(obj.asPtr<IAddStreamingOptions>()); }},
        AddConfigClearCase{"AddStreamingConfig",
                           [] { return AddStreamingConfig(AddConfigClearTest::streamingType()).asPtr<IPropertyObject>(); },
                           [](const PropertyObjectPtr& obj) { AddConfigClearTest::configureStreamingConfig(obj.asPtr<IAddStreamingConfig>()); }},
        AddConfigClearCase{"AuthenticationConfig",
                           [] { return AddConfigClearTest::deviceType().createAuthenticationConfig().asPtr<IPropertyObject>(); },
                           [](const PropertyObjectPtr& obj) { AddConfigClearTest::configureAuthentication(obj.asPtr<IAuthenticationConfig>()); }}),
    [](const testing::TestParamInfo<AddConfigClearCase>& info) { return info.param.name; });

END_NAMESPACE_OPENDAQ
