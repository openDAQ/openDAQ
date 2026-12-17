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
#include <coreobjects/property_object_factory.h>
#include <coreobjects/property_factory.h>
#include <coreobjects/property_object_internal_ptr.h>
#include <coretypes/json_serializer_factory.h>
#include <coretypes/json_deserializer_factory.h>
#include <coretypes/type_manager_factory.h>
#include <opendaq/transport_selection_properties.h>
#include <testutils/transport_options.h>
#include <functional>

BEGIN_NAMESPACE_OPENDAQ

class AddDeviceConfigTest : public testing::Test
{
protected:
    static constexpr StreamingTopology NonDefaultTopology =
        (AddStreamingOptionsImpl::DefaultStreamingTopology == StreamingTopology::MinHops) ? StreamingTopology::MinConnections
                                                                                          : StreamingTopology::MinHops;

    static DeviceTypePtr createDeviceType(DeviceKind kind, Int port = 7420)
    {
        auto defaultConfig = PropertyObject();
        defaultConfig.addProperty(IntProperty("Port", port));
        auto builder = DeviceTypeBuilder().setId("dev").setName("dev").setConnectionStringPrefix("dev").setDefaultConfig(defaultConfig);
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

    static AddDeviceConfigPtr createLinkedConfig()
    {
        auto streamingTypes = Dict<IString, IStreamingType>();
        streamingTypes.set("other", createStreamingType("other", "otherDev"));
        streamingTypes.set("linked", createStreamingType("linked", "dev"));
        streamingTypes.set("linked2", createStreamingType("linked2", "dev"));
        return AddDeviceConfig(createDeviceType(DeviceKind::Mirrored), streamingTypes, nullptr, true);
    }

    static AddDeviceConfigPtr createMirroredConfig()
    {
        auto streamingTypes = Dict<IString, IStreamingType>();
        streamingTypes.set("b", createStreamingType("b"));
        streamingTypes.set("a", createStreamingType("a"));
        return AddDeviceConfig(createDeviceType(DeviceKind::Mirrored), streamingTypes, nullptr, true);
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
    const auto config = AddDeviceConfig(deviceType, streamingTypes, nullptr, false);

    ASSERT_EQ(config.getDeviceType(), deviceType);
    ASSERT_EQ(config.asPtr<IPropertyObject>().getPropertyValue("DeviceType"), "dev");
    ASSERT_TRUE(config.asPtr<IPropertyObject>().getProperty("DeviceType").getReadOnly());
    ASSERT_EQ(config.getTypeConfig().getPropertyValue("Port"), 7420);
    ASSERT_EQ(config.getPrimaryAddressType(), AddressType::IPv4);
    ASSERT_FALSE(config.getScanOnAdd());
    ASSERT_EQ(config.asPtr<IPropertyObject>().getProperty("ScanOnAdd").getDefaultValue(), false);

    ASSERT_FALSE(config.asPtr<IPropertyObject>().hasProperty("Streaming"));
    ASSERT_FALSE(config.getStreamingOptions().assigned());
}

// The remote mark of an add made by a remote client is kept only by the config it was set on
TEST_F(AddDeviceConfigTest, RemoteMarkIsKeptByCloneButNotByBind)
{
    const auto deviceType = createDeviceType(DeviceKind::Mirrored);
    const auto config = AddDeviceConfig(deviceType, nullptr, nullptr, true);
    const auto configPrivate = config.asPtr<IAddDeviceConfigPrivate>();
    ASSERT_FALSE(configPrivate.getRemote());

    configPrivate.setRemote(true);
    ASSERT_TRUE(configPrivate.getRemote());

    const AddDeviceConfigPtr cloned = config.asPtr<IPropertyObjectInternal>().clone();
    ASSERT_TRUE(cloned.asPtr<IAddDeviceConfigPrivate>().getRemote());
    const auto bound = configPrivate.bind(Dict<IString, IDeviceType>({{"dev", deviceType}}), Dict<IString, IStreamingType>());
    ASSERT_FALSE(bound.asPtr<IAddDeviceConfigPrivate>().getRemote());
}

TEST_F(AddDeviceConfigTest, StreamingDefaults)
{
    const auto config = createMirroredConfig();
    const auto options = config.getStreamingOptions();

    ASSERT_EQ(options.getStreamingTopology(), StreamingTopology::MinConnections);
    ASSERT_FALSE(options.getStreamingConfig().assigned());
    ASSERT_EQ(options.asPtr<IPropertyObject>().getPropertyValue("StreamingType"), "Auto");
    ASSERT_EQ(options.asPtr<IPropertyObject>().getProperty("StreamingType").getSelectionValues(), List<IString>("None", "Auto", "b", "a"));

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
        const auto config = AddDeviceConfig(deviceType, streamingTypes, nullptr, true);
        ASSERT_EQ(config.getStreamingOptions().getAvailableStreamingConfigs().getKeyList(), List<IString>("a"));
    }
}

TEST_F(AddDeviceConfigTest, MirroredWithoutStreamingTypesHasStreamingOptions)
{
    const auto assertEmpty = [](const AddStreamingOptionsPtr& options)
    {
        ASSERT_EQ(options.asPtr<IPropertyObject>().getProperty("StreamingType").getSelectionValues(), List<IString>("None", "Auto"));
        ASSERT_EQ(options.getAvailableStreamingConfigs().getCount(), 0u);
    };

    for (const auto& streamingTypes : {DictPtr<IString, IStreamingType>(), Dict<IString, IStreamingType>()})
    {
        const auto config = AddDeviceConfig(createDeviceType(DeviceKind::Mirrored), streamingTypes, nullptr, true);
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
    const auto configObject = config.asPtr<IPropertyObject>();
    const auto optionsObject = options.asPtr<IPropertyObject>();

    ASSERT_EQ(configObject.getPropertyValue("TypeConfig").getObject(), config.getTypeConfig().getObject());
    ASSERT_EQ(configObject.getPropertyValue("Streaming").getObject(), optionsObject.getObject());
    ASSERT_EQ(optionsObject.getPropertyValue("a").getObject(), streamingConfig.asPtr<IPropertyObject>().getObject());
    ASSERT_EQ(streamingConfig.asPtr<IPropertyObject>().getPropertyValue("TypeConfig").getObject(),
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
    const DictPtr<Int, IString> addressTypes = config.asPtr<IPropertyObject>().getProperty("PrimaryAddressType").getSelectionValues();
    ASSERT_EQ(addressTypes.getKeyList(), List<Int>(0, 1));
    ASSERT_EQ(addressTypes.getValueList(), List<IString>("IPv4", "IPv6"));
    const DictPtr<Int, IString> modes = options.asPtr<IPropertyObject>().getProperty("StreamingTopology").getSelectionValues();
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
    for (const auto& id : {"", "a.b", "a'b", "StreamingType", "StreamingTopology", "None", "Auto"})
    {
        const auto streamingTypes = Dict<IString, IStreamingType>({{"a", createStreamingType("a")}, {id, createStreamingType("a")}});
        ASSERT_THROW(AddDeviceConfig(createDeviceType(DeviceKind::Mirrored), streamingTypes, nullptr, true), InvalidParameterException)
            << id;
    }
}

TEST_F(AddDeviceConfigTest, StreamingOptionsVisibleOnlyForSelectedType)
{
    const auto options = createMirroredConfig().getStreamingOptions();
    const auto optionsObject = options.asPtr<IPropertyObject>();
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
    ASSERT_EQ(visibleNames(), (std::vector<std::string>{"StreamingType", "StreamingTopology", "a"}));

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
    ASSERT_EQ(options.asPtr<IPropertyObject>().getPropertyValue("StreamingType"), "a");

    options.asPtr<IPropertyObject>().setPropertyValue("StreamingType", "b");
    ASSERT_EQ(options.getStreamingType(), "b");
    ASSERT_EQ(options.getStreamingConfig().getObject(), configs.get("b").getObject());

    options.setStreamingType("Auto");
    ASSERT_EQ(options.getStreamingType(), "Auto");
    ASSERT_FALSE(options.getStreamingConfig().assigned());

    ASSERT_THROW(options.setStreamingType("unknown"), NotFoundException);
    ASSERT_EQ(options.asPtr<IPropertyObject>().getPropertyValue("StreamingType"), "Auto");

    for (const auto& none : {StringPtr(), String(""), String("None")})
    {
        options.setStreamingType("a");
        options.setStreamingType(none);
        ASSERT_FALSE(options.getStreamingType().assigned());
        ASSERT_FALSE(options.getStreamingConfig().assigned());
        ASSERT_EQ(options.asPtr<IPropertyObject>().getPropertyValue("StreamingType"), "None");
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

    deserialized.asPtr<IPropertyObject>().clearPropertyValue("TypeConfig");
    deserialized.asPtr<IPropertyObject>().clearPropertyValue("ScanOnAdd");
    ASSERT_EQ(deserialized.getTypeConfig().getPropertyValue("Port"), 7420);
    ASSERT_TRUE(deserialized.getScanOnAdd());
}

TEST_F(AddDeviceConfigTest, WireFormWithoutDeviceType)
{
    ASSERT_THROW(deserialize(R"({"__type":"AddDeviceConfig"})"), NotFoundException);
}

TEST_F(AddDeviceConfigTest, WireFormRoundTripNotMirrored)
{
    const auto config = AddDeviceConfig(createDeviceType(DeviceKind::Adapter), nullptr, nullptr, false);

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
    ASSERT_EQ(bound.asPtr<IPropertyObject>().getProperty("ScanOnAdd").getDefaultValue(), true);

    const auto boundOptions = bound.getStreamingOptions();
    ASSERT_EQ(boundOptions.getStreamingTopology(), NonDefaultTopology);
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
    const auto adapterSave = serializeForUpdate(AddDeviceConfig(createDeviceType(DeviceKind::Adapter), nullptr, nullptr, true));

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
    ASSERT_FALSE(bound.asPtr<IPropertyObject>().hasProperty("Dropped"));
    ASSERT_FALSE(boundOptions.asPtr<IPropertyObject>().hasProperty("Dropped"));
    ASSERT_FALSE(boundOptions.getStreamingConfig().asPtr<IPropertyObject>().hasProperty("Dropped"));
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
        config.addProperty(StringProperty(TransportOptionConfigProperty, "plain"));
        config.addProperty(IntProperty(PortConfigProperty, 7420));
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
        return AddDeviceConfig(deviceType(), Dict<IString, IStreamingType>({{"str", streamingType()}}), nullptr, True);
    }

    static void configureAuthentication(const AuthenticationConfigPtr& config)
    {
        config.setAuthenticationMethod(StandardUserNamePasswordId);
        config.setSuppliedCredential(Dict<IString, IString>({{"UserName", "user"}, {"Password", "secret"}}));
    }

    static void configureStreamingConfig(const AddStreamingConfigPtr& config)
    {
        config.setTransportOption("tls");
        config.setPort(7601);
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
        config.setTransportOption("tls");
        config.setPort(7600);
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
