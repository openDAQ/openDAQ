#include <testutils/testutils.h>
#include <testutils/transport_options.h>
#include <opendaq/module_manager_factory.h>
#include <opendaq/module_manager_utils_ptr.h>
#include <opendaq/context_factory.h>
#include <opendaq/component_factory.h>
#include <opendaq/component_type_builder_factory.h>
#include <opendaq/device_info_factory.h>
#include <opendaq/device_info_internal_ptr.h>
#include <opendaq/device_impl.h>
#include <opendaq/add_streaming_options_ptr.h>
#include <opendaq/add_component_config_factory.h>
#include <opendaq/transport_selection_properties.h>
#include <opendaq/transport_option_impl.h>
#include <opendaq/component_private_ptr.h>
#include <coretypes/updatable_ptr.h>
#include <coreobjects/property_object_internal_ptr.h>
#include <coretypes/json_serializer_factory.h>
#include <coretypes/json_deserializer_factory.h>
#include "mock/mock_module.h"

using namespace daq;

namespace
{
class TransportTestDevice : public Device
{
public:
    TransportTestDevice(const ContextPtr& ctx, const ComponentPtr& parent, const StringPtr& localId)
        : Device(ctx, parent, localId)
        , info(DeviceInfo("dev://"))
    {
    }

protected:
    DeviceInfoPtr onGetInfo() override
    {
        return info;
    }

private:
    DeviceInfoConfigPtr info;
};

// The default config of a module that declares the selection: the default option and its port
PropertyObjectPtr SelectionConfig(const StringPtr& option, Int port)
{
    auto config = PropertyObject();
    config.addProperty(StringProperty(TransportOptionConfigProperty, option));
    config.addProperty(IntProperty(PortConfigProperty, port));
    return config;
}

// Lists transport options on its types and records the devices it is asked to create
class TransportTestModule : public MockModuleImpl
{
public:
    TransportTestModule()
        : MockModuleImpl(String("transport_test"))
    {
        const auto deviceType = DeviceTypeBuilder()
                                    .setId("dev")
                                    .setName("dev")
                                    .setConnectionStringPrefix("dev")
                                    .setDeviceKind(DeviceKind::Mirrored)
                                    .setDefaultConfig(SelectionConfig("plain", 7420))
                                    .setAvailableTransportOptions(TransportOptionsById(
                                        {TestTransportOption("plain", 7420), TestTransportOption("tls", 7421, SecurityMode::Encrypted)}))
                                    .build();
        deviceTypes.set("dev", deviceType);

        const auto streamingType = StreamingTypeBuilder()
                                       .setId("str")
                                       .setName("str")
                                       .setConnectionStringPrefix("str")
                                       .setDefaultConfig(SelectionConfig("plain", 7430))
                                       .setAvailableTransportOptions(TransportOptionsById(
                                           {TestTransportOption("plain", 7430), TestTransportOption("tls", 7431, SecurityMode::Encrypted)}))
                                       .build();
        streamingTypes.set("str", streamingType);

        // A type of a module that does not use transport options
        deviceTypes.set("legacy", DeviceTypeBuilder().setId("legacy").setName("legacy").setConnectionStringPrefix("legacy").build());
    }

    ErrCode INTERFACE_FUNC getAvailableDeviceTypes(IDict** types) override
    {
        *types = deviceTypes.addRefAndReturn();
        return OPENDAQ_SUCCESS;
    }

    ErrCode INTERFACE_FUNC getAvailableStreamingTypes(IDict** types) override
    {
        *types = streamingTypes.addRefAndReturn();
        return OPENDAQ_SUCCESS;
    }

    ErrCode INTERFACE_FUNC getAvailableDevices(IList** devices) override
    {
        *devices = availableDevices.addRefAndReturn();
        return OPENDAQ_SUCCESS;
    }

    ErrCode INTERFACE_FUNC createDevice(IDevice** device, IString* connectionString, IComponent* /*parent*/, IPropertyObject* config) override
    {
        connectionStrings.pushBack(connectionString);
        typeConfigs.pushBack(config);

        // A context of its own keeps the device out of the module manager's ownership cycle
        *device = createWithImplementation<IDevice, TransportTestDevice>(NullContext(), nullptr, String("dev")).detach();
        return OPENDAQ_SUCCESS;
    }

    // Records the config and fails: the tests only look at what the module is given
    ErrCode INTERFACE_FUNC createStreaming(IStreaming** /*streaming*/, IString* connectionString, IPropertyObject* config) override
    {
        streamingConnectionStrings.pushBack(connectionString);
        streamingTypeConfigs.pushBack(config);
        return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_GENERALERROR, "No streaming in the transport tests");
    }

    DictPtr<IString, IDeviceType> deviceTypes = Dict<IString, IDeviceType>();
    DictPtr<IString, IStreamingType> streamingTypes = Dict<IString, IStreamingType>();
    ListPtr<IDeviceInfo> availableDevices = List<IDeviceInfo>();
    ListPtr<IString> connectionStrings = List<IString>();
    ListPtr<IPropertyObject> typeConfigs = List<IPropertyObject>();
    ListPtr<IString> streamingConnectionStrings = List<IString>();
    ListPtr<IPropertyObject> streamingTypeConfigs = List<IPropertyObject>();
};

ServerCapabilityConfigPtr Capability(const StringPtr& id,
                                     ProtocolType type,
                                     const StringPtr& prefix,
                                     const DictPtr<IString, ITransportOption>& options)
{
    const Int port = options.getValueList()[0].getPort();
    auto capability =
        ServerCapability(id, id, type).setPrefix(prefix).setConnectionString(prefix.toStdString() + "://host:" + std::to_string(port));
    capability.setAvailableTransportOptions(options);
    return capability;
}

// A device as discovery reports it: its server serves plain and TLS on ports of its own, plain first
DeviceInfoConfigPtr DiscoveredDeviceInfo()
{
    auto info = DeviceInfo("daq://m_s");
    info.setManufacturer("m");
    info.setSerialNumber("s");

    const auto internal = info.asPtr<IDeviceInfoInternal>();
    internal.addServerCapability(
        Capability("devproto",
                   ProtocolType::Configuration,
                   "dev",
                   TransportOptionsById({TestTransportOption("plain", 17420), TestTransportOption("tls", 17422, SecurityMode::Encrypted)})));
    internal.addServerCapability(
        Capability("strproto",
                   ProtocolType::Streaming,
                   "str",
                   TransportOptionsById({TestTransportOption("plain", 17430), TestTransportOption("tls", 17432, SecurityMode::Encrypted)})));
    return info;
}
}

class TransportSelectionTest : public testing::Test
{
protected:
    TransportSelectionTest()
        : manager(ModuleManager("[[none]]"))
        , parent(Component(NullContext(), nullptr, "parent"))
    {
        manager.loadModules(NullContext());

        module = new TransportTestModule();
        IModule* intf = module;
        modulePtr = ModulePtr(intf);
        module->availableDevices.pushBack(DiscoveredDeviceInfo());
        checkErrorInfo(manager->addModule(modulePtr));
    }

    ErrCode create(const StringPtr& connectionString, const PropertyObjectPtr& config)
    {
        DevicePtr device;
        const ErrCode errCode = utils()->createDevice(&device, connectionString, parent, config);
        daqClearErrorInfo();
        return errCode;
    }

    DevicePtr createDevice(const StringPtr& connectionString, const PropertyObjectPtr& config)
    {
        DevicePtr device;
        checkErrorInfo(utils()->createDevice(&device, connectionString, parent, config));
        return device;
    }

    ModuleManagerUtilsPtr utils() const
    {
        return manager.asPtr<IModuleManagerUtils>();
    }

    PropertyObjectPtr lastTypeConfig() const
    {
        return module->typeConfigs[module->typeConfigs.getCount() - 1];
    }

    StringPtr lastConnectionString() const
    {
        return module->connectionStrings[module->connectionStrings.getCount() - 1];
    }

    AddDeviceConfigPtr configFor(const StringPtr& connectionString) const
    {
        return utils().createAddDeviceConfig(DeviceInfo(connectionString));
    }

    void expectConnection(const StringPtr& connectionString, const StringPtr& option, Int port) const
    {
        ASSERT_EQ(lastConnectionString(), connectionString);
        ASSERT_EQ(lastTypeConfig().getPropertyValue(TransportOptionConfigProperty), option);
        ASSERT_EQ(lastTypeConfig().getPropertyValue(PortConfigProperty), port);
    }

    // The test module fails every streaming after it records what it is given
    void addStreaming(const StringPtr& connectionString, const PropertyObjectPtr& config) const
    {
        ASSERT_ANY_THROW(utils().createStreaming(connectionString, config));
    }

    void expectStreamingConnection(const StringPtr& connectionString, const StringPtr& option, Int port) const
    {
        const auto count = module->streamingTypeConfigs.getCount();
        ASSERT_GT(count, 0u);
        const PropertyObjectPtr typeConfig = module->streamingTypeConfigs[count - 1];
        ASSERT_EQ(module->streamingConnectionStrings[count - 1], connectionString);
        ASSERT_EQ(typeConfig.getPropertyValue(TransportOptionConfigProperty), option);
        ASSERT_EQ(typeConfig.getPropertyValue(PortConfigProperty), port);
    }

    AddStreamingConfigPtr streamingConfig() const
    {
        return AddStreamingConfig(module->streamingTypes.get("str"));
    }

    // The config the device stores, read back from its saved form as loading a saved device does
    AddDeviceConfigPtr savedAndLoaded(const DevicePtr& device) const
    {
        const auto serializer = JsonSerializer();
        device.asPtr<IComponentPrivate>(true).getComponentConfig().asPtr<IUpdatable>().serializeForUpdate(serializer);

        AddDeviceConfigPtr loaded;
        JsonDeserializer().callCustomProc([&](const SerializedObjectPtr& saved) { loaded = utils().createBoundAddDeviceConfig(saved); },
                                          serializer.getOutput());
        return loaded;
    }

    ModuleManagerPtr manager;
    ComponentPtr parent;
    TransportTestModule* module = nullptr;
    ModulePtr modulePtr;
};

// The module gets the selection properties right before it creates a device or streaming

TEST_F(TransportSelectionTest, DeviceGetsSelectionOfDefaultOption)
{
    ASSERT_EQ(create("dev://host", nullptr), OPENDAQ_SUCCESS);
    ASSERT_EQ(lastTypeConfig().getPropertyValue(TransportOptionConfigProperty), "plain");
    ASSERT_EQ(lastTypeConfig().getPropertyValue(PortConfigProperty), 7420);

    const DeviceTypePtr type = module->deviceTypes.get("dev");
    ASSERT_EQ(create("dev://host", type.createDefaultConfig()), OPENDAQ_SUCCESS);
    ASSERT_EQ(lastTypeConfig().getPropertyValue(TransportOptionConfigProperty), "plain");
}

TEST_F(TransportSelectionTest, StreamingGetsSelectionOfDefaultOption)
{
    const StreamingTypePtr type = module->streamingTypes.get("str");
    ASSERT_ANY_THROW(utils().createStreaming("str://host", type.createDefaultConfig()));
    ASSERT_ANY_THROW(utils().createStreaming("str://host", nullptr));

    ASSERT_EQ(module->streamingTypeConfigs.getCount(), 2u);
    for (const PropertyObjectPtr& config : module->streamingTypeConfigs)
    {
        ASSERT_EQ(config.getPropertyValue(TransportOptionConfigProperty), "plain");
        ASSERT_EQ(config.getPropertyValue(PortConfigProperty), 7430);
    }
}

// A type config that holds the id of an option the type does not list is rejected
TEST_F(TransportSelectionTest, UnknownTransportOptionRejected)
{
    const StreamingTypePtr type = module->streamingTypes.get("str");
    const PropertyObjectPtr config = type.createDefaultConfig();
    config.setPropertyValue(TransportOptionConfigProperty, "wss");

    ASSERT_THROW(utils().createStreaming("str://host", config), NotFoundException);
    ASSERT_EQ(module->streamingTypeConfigs.getCount(), 0u);
}

// The add-device config selects among the options of a device info

TEST_F(TransportSelectionTest, ConfigListsServedOptions)
{
    const AddDeviceConfigPtr config = utils().createAddDeviceConfig(DiscoveredDeviceInfo());

    ASSERT_EQ(config.getAvailableTransportOptions().getKeyList(), List<IString>("plain", "tls"));
    ASSERT_EQ(config.getPort(), 17420);

    const auto streamingConfig = config.getStreamingOptions().getStreamingConfig();
    ASSERT_EQ(streamingConfig.getStreamingType().getId(), "str");
    ASSERT_EQ(streamingConfig.getAvailableTransportOptions().getKeyList(), List<IString>("plain", "tls"));
    ASSERT_EQ(streamingConfig.getPort(), 17430);
}

// A device as discovery reports it, with only a configuration capability announcing the given options
static DeviceInfoConfigPtr DeviceInfoAnnouncing(const DictPtr<IString, ITransportOption>& options)
{
    auto info = DeviceInfo("daq://m_s");
    info.setManufacturer("m");
    info.setSerialNumber("s");
    info.asPtr<IDeviceInfoInternal>().addServerCapability(Capability("devproto", ProtocolType::Configuration, "dev", options));
    return info;
}

// The config lists the announced options the type knows, in the server's order with its ports and the type's attributes.
// It selects the module's default.
TEST_F(TransportSelectionTest, ConfigListsOnlyOptionsTheTypeKnows)
{
    const AddDeviceConfigPtr config = utils().createAddDeviceConfig(DeviceInfoAnnouncing(TransportOptionsById(
        {TestTransportOption("quic", 17425), TestTransportOption("tls", 17422), TestTransportOption("plain", 17420, SecurityMode::Signed, True)})));

    const auto options = config.getAvailableTransportOptions();
    ASSERT_EQ(options.getKeyList(), List<IString>("tls", "plain"));
    ASSERT_EQ(options.get("tls").getPort(), 17422);
    ASSERT_EQ(options.get("tls").getSecurityMode(), SecurityMode::Encrypted);
    ASSERT_EQ(options.get("plain").getPort(), 17420);
    ASSERT_EQ(options.get("plain").getSecurityMode(), SecurityMode::None);
    ASSERT_FALSE(options.get("plain").getCertificateRequired());

    ASSERT_EQ(config.getTransportOption().getId(), "plain");
    ASSERT_EQ(config.getPort(), 17420);
}

// A server that announces only options the type does not know leaves the config without options, also once serialized
TEST_F(TransportSelectionTest, ConfigWithoutOptionsTheTypeKnows)
{
    const auto unknownOptions = TransportOptionsById({TestTransportOption("quic", 17425), TestTransportOption("wss", 17443)});
    const auto info = DeviceInfoAnnouncing(unknownOptions);
    info.asPtr<IDeviceInfoInternal>().addServerCapability(Capability("strproto", ProtocolType::Streaming, "str", unknownOptions));
    const AddDeviceConfigPtr config = utils().createAddDeviceConfig(info);

    ASSERT_EQ(config.getAvailableTransportOptions().getCount(), 0u);
    ASSERT_FALSE(config.getTransportOption().assigned());
    ASSERT_EQ(config.getPort(), 7420);

    const auto serializer = JsonSerializer();
    config.serialize(serializer);
    const AddDeviceConfigPtr deserialized = JsonDeserializer().deserialize(serializer.getOutput(), nullptr, nullptr);

    ASSERT_EQ(deserialized.getAvailableTransportOptions().getCount(), 0u);
    ASSERT_FALSE(deserialized.getTransportOption().assigned());
    ASSERT_EQ(deserialized.getPort(), 7420);

    const auto streamingConfig = deserialized.getStreamingOptions().getAvailableStreamingConfigs().get("str");
    ASSERT_EQ(streamingConfig.getAvailableTransportOptions().getCount(), 0u);
    ASSERT_FALSE(streamingConfig.getTransportOption().assigned());
}

// The config keeps the options the server announces; only a saved config selects among the type's again
TEST_F(TransportSelectionTest, ServedOptionsSerialized)
{
    const AddDeviceConfigPtr config = utils().createAddDeviceConfig(DiscoveredDeviceInfo());
    config.setTransportOption("tls");

    const auto serializer = JsonSerializer();
    config.serialize(serializer);
    const AddDeviceConfigPtr deserialized = JsonDeserializer().deserialize(serializer.getOutput(), nullptr, nullptr);

    ASSERT_EQ(deserialized.getAvailableTransportOptions().getKeyList(), List<IString>("plain", "tls"));
    ASSERT_EQ(deserialized.getTransportOption().getId(), "tls");
    ASSERT_EQ(deserialized.getPort(), 17422);

    const auto streamingConfig = deserialized.getStreamingOptions().getAvailableStreamingConfigs().get("str");
    ASSERT_EQ(streamingConfig.getAvailableTransportOptions().getKeyList(), List<IString>("plain", "tls"));
    ASSERT_EQ(streamingConfig.getPort(), 17430);
}

TEST_F(TransportSelectionTest, ServedOptionsCloned)
{
    const AddDeviceConfigPtr config = utils().createAddDeviceConfig(DiscoveredDeviceInfo());
    config.setTransportOption("tls");

    const auto cloned = config.asPtr<IPropertyObjectInternal>().clone().asPtr<IAddDeviceConfig, AddDeviceConfigPtr>();
    ASSERT_EQ(cloned.getAvailableTransportOptions().getKeyList(), List<IString>("plain", "tls"));
    ASSERT_EQ(cloned.getPort(), 17422);
    ASSERT_EQ(cloned.getStreamingOptions().getAvailableStreamingConfigs().get("str").getPort(), 17430);
}

TEST_F(TransportSelectionTest, HandMadeDeviceInfoListsTypeOptions)
{
    const AddDeviceConfigPtr config = utils().createAddDeviceConfig(DeviceInfo("dev://host"));
    ASSERT_EQ(config.getAvailableTransportOptions().getKeyList(), List<IString>("plain", "tls"));
    ASSERT_EQ(config.getPort(), 7420);
    ASSERT_EQ(config.getStreamingOptions().getStreamingConfig().getPort(), 7430);

    // The port the connection string of the device info names is not taken: the port follows the selected option
    const AddDeviceConfigPtr withPort = utils().createAddDeviceConfig(DeviceInfo("dev://host:9000"));
    ASSERT_EQ(withPort.getTransportOption().getId(), "plain");
    ASSERT_EQ(withPort.getPort(), 7420);
    withPort.setTransportOption("tls");
    ASSERT_EQ(withPort.getPort(), 7421);
}

// A Device type without options and without a Port in its config has no port, whatever the connection string names
TEST_F(TransportSelectionTest, HandMadeDeviceInfoWithoutTypeOptions)
{
    const AddDeviceConfigPtr config = utils().createAddDeviceConfig(DeviceInfo("legacy://host:9000"));
    ASSERT_EQ(config.getAvailableTransportOptions().getCount(), 0u);
    ASSERT_FALSE(config.getTransportOption().assigned());
    ASSERT_THROW(config.getPort(), InvalidStateException);
}

// The module connects with the selected option at the final port

TEST_F(TransportSelectionTest, AddressWithoutPortUsesPortOfOption)
{
    const auto config = configFor("dev://host");
    ASSERT_EQ(create("dev://host", config), OPENDAQ_SUCCESS);
    expectConnection("dev://host", "plain", 7420);

    config.setTransportOption("tls");
    ASSERT_EQ(create("dev://host", config), OPENDAQ_SUCCESS);
    expectConnection("dev://host", "tls", 7421);
}

TEST_F(TransportSelectionTest, PortSetIsUsedAndStringStaysAsItIs)
{
    const auto config = configFor("dev://host");
    config.setTransportOption("tls");
    config.setPort(7500);

    ASSERT_EQ(create("dev://host", config), OPENDAQ_SUCCESS);
    expectConnection("dev://host", "tls", 7500);
}

TEST_F(TransportSelectionTest, PortOfStringIsUsedForDefaultOption)
{
    ASSERT_EQ(create("dev://host:7500", configFor("dev://host")), OPENDAQ_SUCCESS);
    expectConnection("dev://host:7500", "plain", 7500);
}

// The port of the string is for the default option: tls must not connect to the port of plain
TEST_F(TransportSelectionTest, PortOfStringIsNotUsedForOtherOption)
{
    const auto config = configFor("dev://host");
    config.setTransportOption("tls");

    ASSERT_EQ(create("dev://host:7500", config), OPENDAQ_SUCCESS);
    expectConnection("dev://host:7421", "tls", 7421);
}

TEST_F(TransportSelectionTest, SamePortSetAndInString)
{
    const auto config = configFor("dev://host");
    config.setPort(7500);

    ASSERT_EQ(create("dev://host:7500", config), OPENDAQ_SUCCESS);
    expectConnection("dev://host:7500", "plain", 7500);
}

TEST_F(TransportSelectionTest, PortSetWinsOverOtherPortInString)
{
    const auto config = configFor("dev://host");
    config.setPort(7500);

    ASSERT_EQ(create("dev://host:7600", config), OPENDAQ_SUCCESS);
    expectConnection("dev://host:7500", "plain", 7500);
}

TEST_F(TransportSelectionTest, ConnectionStringSelectsOptionAndPort)
{
    ASSERT_EQ(create("dev://host?TransportOption='tls'", nullptr), OPENDAQ_SUCCESS);
    expectConnection("dev://host", "tls", 7421);

    ASSERT_EQ(create("dev://host?TransportOption='tls'&Port=7500", nullptr), OPENDAQ_SUCCESS);
    expectConnection("dev://host", "tls", 7500);
}

TEST_F(TransportSelectionTest, ConnectionStringSelectsOptionForLegacyConfig)
{
    ASSERT_EQ(create("dev://host?TransportOption='tls'", PropertyObject()), OPENDAQ_SUCCESS);
    expectConnection("dev://host", "tls", 7421);
}

TEST_F(TransportSelectionTest, ConnectionStringWithUnknownOptionRejected)
{
    ASSERT_EQ(create("dev://host?TransportOption='wss'", nullptr), OPENDAQ_ERR_NOTFOUND);
    ASSERT_EQ(module->connectionStrings.getCount(), 0u);
}

TEST_F(TransportSelectionTest, ConnectionStringPortWinsOverOtherPortInString)
{
    ASSERT_EQ(create("dev://host:7600?Port=7500", nullptr), OPENDAQ_SUCCESS);
    expectConnection("dev://host:7500", "plain", 7500);
}

// An add device config selects the transport itself
TEST_F(TransportSelectionTest, ConnectionStringTransportWithAddDeviceConfigRejected)
{
    ASSERT_EQ(create("dev://host?TransportOption='tls'", configFor("dev://host")), OPENDAQ_ERR_INVALIDPARAMETER);
    ASSERT_EQ(create("dev://host?Port=7500", configFor("dev://host")), OPENDAQ_ERR_INVALIDPARAMETER);
    ASSERT_EQ(module->connectionStrings.getCount(), 0u);
}

// The port of a legacy config wins over the port of the connection string, as it always did
TEST_F(TransportSelectionTest, LegacyPortWinsOverPortInString)
{
    auto legacy = PropertyObject();
    legacy.addProperty(IntProperty(PortConfigProperty, 7500));

    ASSERT_EQ(create("dev://host:7600", legacy), OPENDAQ_SUCCESS);
    expectConnection("dev://host:7500", "plain", 7500);
}

TEST_F(TransportSelectionTest, LegacyConfigUsesFirstOption)
{
    ASSERT_EQ(create("dev://host:7600", PropertyObject()), OPENDAQ_SUCCESS);
    expectConnection("dev://host:7600", "plain", 7600);
}

// The Port of the type config is the port that setPort sets
TEST_F(TransportSelectionTest, PortOfTypeConfigIsUsed)
{
    const auto config = configFor("dev://host");
    config.getTypeConfig().setPropertyValue(PortConfigProperty, 7500);

    ASSERT_EQ(create("dev://host", config), OPENDAQ_SUCCESS);
    expectConnection("dev://host", "plain", 7500);
}

TEST_F(TransportSelectionTest, TypeWithoutPortRejectsPort)
{
    ASSERT_THROW(configFor("legacy://host").setPort(9000), InvalidStateException);
}

TEST_F(TransportSelectionTest, TypeWithoutOptionsKeepsString)
{
    ASSERT_EQ(create("legacy://host:9000", configFor("legacy://host")), OPENDAQ_SUCCESS);
    ASSERT_EQ(lastConnectionString(), "legacy://host:9000");
}

// The port the config got from the server is the one it started with: the port of the string wins over it
TEST_F(TransportSelectionTest, PortOfStringWinsOverPortOfServer)
{
    const AddDeviceConfigPtr config = utils().createAddDeviceConfig(DiscoveredDeviceInfo());

    ASSERT_EQ(create("dev://host:7500", config), OPENDAQ_SUCCESS);
    expectConnection("dev://host:7500", "plain", 7500);

    config.setPort(17421);
    ASSERT_EQ(create("dev://host:7500", config), OPENDAQ_SUCCESS);
    expectConnection("dev://host:17421", "plain", 17421);
}

TEST_F(TransportSelectionTest, ServerWithoutOptionsTheTypeKnowsRejected)
{
    const auto config = utils().createAddDeviceConfig(DeviceInfoAnnouncing(TransportOptionsById({TestTransportOption("quic", 17425)})));

    ASSERT_EQ(create("dev://host", config), OPENDAQ_ERR_NOTFOUND);
    ASSERT_EQ(module->connectionStrings.getCount(), 0u);
}

// The module gets a copy of the type config with the final port; the stored config keeps the port of the option
TEST_F(TransportSelectionTest, StoredConfigKeepsItsPort)
{
    const auto config = configFor("dev://host");

    const DevicePtr device = createDevice("dev://host:7500", config);

    const PropertyObjectPtr storedConfig = device.asPtr<IComponentPrivate>(true).getComponentConfig();
    const auto stored = storedConfig.asPtr<IAddDeviceConfig, AddDeviceConfigPtr>();
    ASSERT_EQ(stored.getTypeConfig().getPropertyValue(TransportOptionConfigProperty), "plain");
    ASSERT_EQ(stored.getTypeConfig().getPropertyValue(PortConfigProperty), 7420);
    ASSERT_EQ(lastTypeConfig().getPropertyValue(PortConfigProperty), 7500);
}

TEST_F(TransportSelectionTest, SavedDeviceConnectsWithItsSelection)
{
    const auto config = configFor("dev://host");
    config.setTransportOption("tls");

    const DevicePtr device = createDevice("dev://host", config);

    ASSERT_EQ(create("dev://host", savedAndLoaded(device)), OPENDAQ_SUCCESS);
    expectConnection("dev://host", "tls", 7421);
}

TEST_F(TransportSelectionTest, SavedDeviceConnectsAtItsPort)
{
    const auto config = configFor("dev://host");
    config.setTransportOption("tls");
    config.setPort(7500);

    const DevicePtr device = createDevice("dev://host", config);

    ASSERT_EQ(create("dev://host", savedAndLoaded(device)), OPENDAQ_SUCCESS);
    expectConnection("dev://host", "tls", 7500);
}

// A streaming added with an add-streaming config connects with its option at the final port

TEST_F(TransportSelectionTest, StreamingUsesPortOfOption)
{
    const auto config = streamingConfig();
    addStreaming("str://host", config);
    expectStreamingConnection("str://host", "plain", 7430);

    config.setTransportOption("tls");
    addStreaming("str://host", config);
    expectStreamingConnection("str://host", "tls", 7431);
}

TEST_F(TransportSelectionTest, StreamingUsesPortSet)
{
    const auto config = streamingConfig();
    config.setTransportOption("tls");
    config.setPort(7500);

    addStreaming("str://host", config);
    expectStreamingConnection("str://host", "tls", 7500);
}

TEST_F(TransportSelectionTest, StreamingUsesPortOfStringForDefaultOption)
{
    addStreaming("str://host:7500", streamingConfig());
    expectStreamingConnection("str://host:7500", "plain", 7500);
}

TEST_F(TransportSelectionTest, StreamingDoesNotUsePortOfStringForOtherOption)
{
    const auto config = streamingConfig();
    config.setTransportOption("tls");

    addStreaming("str://host:7500", config);
    expectStreamingConnection("str://host:7431", "tls", 7431);
}

TEST_F(TransportSelectionTest, StreamingPortSetWinsOverOtherPortInString)
{
    const auto config = streamingConfig();
    config.setPort(7500);

    addStreaming("str://host:7600", config);
    expectStreamingConnection("str://host:7500", "plain", 7500);
}

TEST_F(TransportSelectionTest, StreamingConfigOfUserStaysAsItIs)
{
    const auto config = streamingConfig();

    addStreaming("str://host:7500", config);

    ASSERT_EQ(config.getTypeConfig().getPropertyValue(PortConfigProperty), 7430);
}

TEST_F(TransportSelectionTest, StreamingTypeWithoutPortRejectsPort)
{
    const auto type = StreamingTypeBuilder().setId("plainstr").setName("plainstr").setConnectionStringPrefix("plainstr").build();
    ASSERT_THROW(AddStreamingConfig(type).setPort(9000), InvalidStateException);
}

// A legacy config connects at the port it sets, then at the port of the string, then at the port of its option.
// Its port wins over the port of the string, as it always did.

TEST_F(TransportSelectionTest, StreamingWithLegacyPortWinsOverPortInString)
{
    const auto legacy = module->streamingTypes.get("str").createDefaultConfig();
    legacy.setPropertyValue(PortConfigProperty, 7600);

    addStreaming("str://host:7700", legacy);
    expectStreamingConnection("str://host:7600", "plain", 7600);
}

// A legacy config with only a port selects the default option at that port
TEST_F(TransportSelectionTest, StreamingWithLegacyConfigWithoutSelection)
{
    auto legacy = PropertyObject();
    legacy.addProperty(IntProperty(PortConfigProperty, 7600));

    addStreaming("str://host:7700", legacy);
    expectStreamingConnection("str://host:7600", "plain", 7600);
}

TEST_F(TransportSelectionTest, StreamingWithoutConfigUsesPortOfString)
{
    addStreaming("str://host:7700", nullptr);
    expectStreamingConnection("str://host:7700", "plain", 7700);

    addStreaming("str://host", nullptr);
    expectStreamingConnection("str://host", "plain", 7430);
}

TEST_F(TransportSelectionTest, StreamingWithLegacyConfigUsesPortOfSelectedOption)
{
    const auto legacy = module->streamingTypes.get("str").createDefaultConfig();
    legacy.setPropertyValue(TransportOptionConfigProperty, "tls");

    addStreaming("str://host", legacy);
    expectStreamingConnection("str://host", "tls", 7431);
}

// A Port equal to the default of the type's config is not a port the user set
TEST_F(TransportSelectionTest, StreamingWithLegacyConfigOfType)
{
    const StreamingTypePtr type = module->streamingTypes.get("str");

    addStreaming("str://host:7700", type.createDefaultConfig());
    expectStreamingConnection("str://host:7700", "plain", 7700);

    addStreaming("str://host", type.createDefaultConfig());
    expectStreamingConnection("str://host", "plain", 7430);

    const auto legacy = type.createDefaultConfig();
    legacy.setPropertyValue(PortConfigProperty, 7500);
    addStreaming("str://host:7700", legacy);
    expectStreamingConnection("str://host:7500", "plain", 7500);
}

// A device as discovery reports it now: its capability has a connection string, but announces no options
static DeviceInfoConfigPtr DeviceInfoWithoutOptions()
{
    auto info = DeviceInfo("daq://m_s");
    info.setManufacturer("m");
    info.setSerialNumber("s");

    auto capability = ServerCapability("devproto", "devproto", ProtocolType::Configuration).setPrefix("dev");
    capability.setConnectionString("dev://host:7500");
    info.asPtr<IDeviceInfoInternal>().addServerCapability(capability);
    return info;
}

// A daq:// connection string connects at the port of the selected option on the server

TEST_F(TransportSelectionTest, SmartConnectionWithoutConfig)
{
    utils().getAvailableDevices();

    ASSERT_EQ(create("daq://m_s", nullptr), OPENDAQ_SUCCESS);
    expectConnection("dev://host:17420", "plain", 17420);
}

TEST_F(TransportSelectionTest, SmartConnectionUsesPortOfSelectedOption)
{
    utils().getAvailableDevices();
    const AddDeviceConfigPtr config = utils().createAddDeviceConfig(DiscoveredDeviceInfo());
    config.setTransportOption("tls");

    ASSERT_EQ(create("daq://m_s", config), OPENDAQ_SUCCESS);
    expectConnection("dev://host:17422", "tls", 17422);
}

// The string of a capability names the port of its first option, which is not the port of the selected one
TEST_F(TransportSelectionTest, SmartConnectionUsesPortOfDefaultOptionListedSecond)
{
    module->availableDevices.clear();
    module->availableDevices.pushBack(DeviceInfoAnnouncing(
        TransportOptionsById({TestTransportOption("tls", 17422, SecurityMode::Encrypted), TestTransportOption("plain", 7420)})));
    utils().getAvailableDevices();

    ASSERT_EQ(create("daq://m_s", nullptr), OPENDAQ_SUCCESS);
    expectConnection("dev://host:7420", "plain", 7420);
}

TEST_F(TransportSelectionTest, SmartConnectionUsesPortSet)
{
    utils().getAvailableDevices();
    const AddDeviceConfigPtr config = utils().createAddDeviceConfig(DiscoveredDeviceInfo());
    config.setTransportOption("tls");
    config.setPort(9000);

    ASSERT_EQ(create("daq://m_s", config), OPENDAQ_SUCCESS);
    expectConnection("dev://host:9000", "tls", 9000);
}

TEST_F(TransportSelectionTest, SmartConnectionToCapabilityWithoutOptions)
{
    module->availableDevices.clear();
    module->availableDevices.pushBack(DeviceInfoWithoutOptions());
    utils().getAvailableDevices();

    const AddDeviceConfigPtr config = utils().createAddDeviceConfig(DeviceInfoWithoutOptions());
    ASSERT_EQ(create("daq://m_s", config), OPENDAQ_SUCCESS);
    expectConnection("dev://host:7500", "plain", 7500);

    config.setTransportOption("tls");
    ASSERT_EQ(create("daq://m_s", config), OPENDAQ_SUCCESS);
    expectConnection("dev://host:7421", "tls", 7421);
}

// A legacy config connects at the port of the server unless it sets a port
TEST_F(TransportSelectionTest, SmartConnectionWithLegacyConfig)
{
    utils().getAvailableDevices();

    ASSERT_EQ(create("daq://m_s", PropertyObject()), OPENDAQ_SUCCESS);
    expectConnection("dev://host:17420", "plain", 17420);

    ASSERT_EQ(create("daq://m_s", utils().createDefaultAddDeviceConfig()), OPENDAQ_SUCCESS);
    expectConnection("dev://host:17420", "plain", 17420);

    auto legacy = PropertyObject();
    legacy.addProperty(IntProperty(PortConfigProperty, 7600));
    ASSERT_EQ(create("daq://m_s", legacy), OPENDAQ_SUCCESS);
    expectConnection("dev://host:7600", "plain", 7600);
}

// The default option of a legacy config gives way to the options of the server
TEST_F(TransportSelectionTest, SmartConnectionWithLegacyConfigToServerWithOtherOption)
{
    module->availableDevices.clear();
    module->availableDevices.pushBack(DeviceInfoAnnouncing(TransportOptionsById({TestTransportOption("tls", 17422, SecurityMode::Encrypted)})));
    utils().getAvailableDevices();

    ASSERT_EQ(create("daq://m_s", utils().createDefaultAddDeviceConfig()), OPENDAQ_SUCCESS);
    expectConnection("dev://host:17422", "tls", 17422);
}

// A port the user set does not skip the check, as the streaming of a device does not either
TEST_F(TransportSelectionTest, SmartConnectionWithPortSetToServerWithoutSelectedOptionRejected)
{
    module->availableDevices.clear();
    module->availableDevices.pushBack(DeviceInfoAnnouncing(TransportOptionsById({TestTransportOption("tls", 17422, SecurityMode::Encrypted)})));
    utils().getAvailableDevices();

    const AddDeviceConfigPtr config = utils().createAddDeviceConfig(DiscoveredDeviceInfo());
    config.setPort(9000);

    ASSERT_EQ(create("daq://m_s", config), OPENDAQ_ERR_NOTFOUND);
    ASSERT_EQ(module->connectionStrings.getCount(), 0u);
}

TEST_F(TransportSelectionTest, SavedSmartConnectionKeepsOptionAndPort)
{
    utils().getAvailableDevices();
    const AddDeviceConfigPtr config = utils().createAddDeviceConfig(DiscoveredDeviceInfo());
    config.setTransportOption("tls");

    const DevicePtr device = createDevice("daq://m_s", config);

    ASSERT_EQ(create("daq://m_s", savedAndLoaded(device)), OPENDAQ_SUCCESS);
    expectConnection("dev://host:17422", "tls", 17422);
}
