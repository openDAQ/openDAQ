#include <testutils/testutils.h>
#include <testutils/transport_options.h>
#include <opendaq/module_manager_factory.h>
#include <opendaq/module_manager_utils_ptr.h>
#include <opendaq/context_factory.h>
#include <opendaq/connection_params_ptr.h>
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

    ErrCode INTERFACE_FUNC createDevice2(IDevice** device, IComponent* /*parent*/, IConnectionParams* params) override
    {
        const auto paramsPtr = ConnectionParamsPtr::Borrow(params);
        connectionStrings.pushBack(paramsPtr.getConnectionString());
        typeConfigs.pushBack(paramsPtr.getConfig());
        transportOption = paramsPtr.getTransportOption();

        // A context of its own keeps the device out of the module manager's ownership cycle
        *device = createWithImplementation<IDevice, TransportTestDevice>(NullContext(), nullptr, String("dev")).detach();
        return OPENDAQ_SUCCESS;
    }

    // Records the config and fails: the tests only look at what the module is given
    ErrCode INTERFACE_FUNC createStreaming2(IStreaming** /*streaming*/, IConnectionParams* params) override
    {
        const auto paramsPtr = ConnectionParamsPtr::Borrow(params);
        streamingConnectionStrings.pushBack(paramsPtr.getConnectionString());
        streamingTypeConfigs.pushBack(paramsPtr.getConfig());
        streamingTransportOption = paramsPtr.getTransportOption();
        return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_GENERALERROR, "No streaming in the transport tests");
    }

    DictPtr<IString, IDeviceType> deviceTypes = Dict<IString, IDeviceType>();
    DictPtr<IString, IStreamingType> streamingTypes = Dict<IString, IStreamingType>();
    ListPtr<IDeviceInfo> availableDevices = List<IDeviceInfo>();
    ListPtr<IString> connectionStrings = List<IString>();
    ListPtr<IPropertyObject> typeConfigs = List<IPropertyObject>();
    TransportOptionPtr transportOption;
    ListPtr<IString> streamingConnectionStrings = List<IString>();
    ListPtr<IPropertyObject> streamingTypeConfigs = List<IPropertyObject>();
    TransportOptionPtr streamingTransportOption;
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

// A device as discovery reports it, with only a configuration capability announcing the given options
DeviceInfoConfigPtr DeviceInfoAnnouncing(const DictPtr<IString, ITransportOption>& options)
{
    auto info = DeviceInfo("daq://m_s");
    info.setManufacturer("m");
    info.setSerialNumber("s");
    info.asPtr<IDeviceInfoInternal>().addServerCapability(Capability("devproto", ProtocolType::Configuration, "dev", options));
    return info;
}

// A device as discovery of an older server reports it: its capability has a connection string, but announces no options
DeviceInfoConfigPtr DeviceInfoWithoutOptions()
{
    auto info = DeviceInfo("daq://m_s");
    info.setManufacturer("m");
    info.setSerialNumber("s");

    auto capability = ServerCapability("devproto", "devproto", ProtocolType::Configuration).setPrefix("dev");
    capability.setConnectionString("dev://host:7500");
    info.asPtr<IDeviceInfoInternal>().addServerCapability(capability);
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
        ASSERT_TRUE(module->transportOption.assigned());
        ASSERT_EQ(module->transportOption.getId(), option);
        ASSERT_EQ(module->transportOption.getPort(), port);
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
        ASSERT_TRUE(module->streamingTransportOption.assigned());
        ASSERT_EQ(module->streamingTransportOption.getId(), option);
        ASSERT_EQ(module->streamingTransportOption.getPort(), port);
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

TEST_F(TransportSelectionTest, ModuleGetsSelectionOfDefaultOption)
{
    const DeviceTypePtr deviceType = module->deviceTypes.get("dev");
    ASSERT_EQ(create("dev://host", nullptr), OPENDAQ_SUCCESS);
    expectConnection("dev://host", "plain", 7420);
    ASSERT_EQ(create("dev://host", deviceType.createDefaultConfig()), OPENDAQ_SUCCESS);
    expectConnection("dev://host", "plain", 7420);

    const StreamingTypePtr streamingType = module->streamingTypes.get("str");
    addStreaming("str://host", nullptr);
    expectStreamingConnection("str://host", "plain", 7430);
    addStreaming("str://host", streamingType.createDefaultConfig());
    expectStreamingConnection("str://host", "plain", 7430);

    const PropertyObjectPtr unknown = streamingType.createDefaultConfig();
    unknown.setPropertyValue(TransportOptionConfigProperty, "wss");
    ASSERT_THROW(utils().createStreaming("str://host", unknown), NotFoundException);
    ASSERT_EQ(module->streamingTypeConfigs.getCount(), 2u);
}

// The config lists the options the server announces and the type knows, in the order of the type and with the ports of the server
TEST_F(TransportSelectionTest, ConfigListsServedOptionsTheTypeKnows)
{
    const AddDeviceConfigPtr config = utils().createAddDeviceConfig(DiscoveredDeviceInfo());
    ASSERT_EQ(config.getAvailableTransportOptions().getKeyList(), List<IString>("plain", "tls"));
    ASSERT_EQ(config.getPort(), 17420);
    ASSERT_EQ(config.getStreamingOptions().getAvailableStreamingConfigs().get("str").getPort(), 17430);

    const AddDeviceConfigPtr filtered = utils().createAddDeviceConfig(DeviceInfoAnnouncing(TransportOptionsById(
        {TestTransportOption("quic", 17425), TestTransportOption("tls", 17422), TestTransportOption("plain", 17420, SecurityMode::Signed, True)})));
    const auto options = filtered.getAvailableTransportOptions();
    ASSERT_EQ(options.getKeyList(), List<IString>("plain", "tls"));
    ASSERT_EQ(options.get("tls").getPort(), 17422);
    ASSERT_EQ(options.get("plain").getSecurityMode(), SecurityMode::None);
    ASSERT_FALSE(options.get("plain").getCertificateRequired());
    ASSERT_EQ(filtered.getTransportOption().getId(), "plain");
    ASSERT_EQ(filtered.getPort(), 17420);
}

// A server that announces only options the type does not know leaves the config without options, and the add fails
TEST_F(TransportSelectionTest, ServerWithoutOptionsTheTypeKnows)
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
    ASSERT_EQ(deserialized.getStreamingOptions().getAvailableStreamingConfigs().get("str").getAvailableTransportOptions().getCount(), 0u);

    ASSERT_EQ(create("dev://host", config), OPENDAQ_ERR_NOTFOUND);
    ASSERT_EQ(module->connectionStrings.getCount(), 0u);
}

// A device info made by hand announces nothing: the config lists the options of the type and ignores the port of the string
TEST_F(TransportSelectionTest, HandMadeDeviceInfo)
{
    const AddDeviceConfigPtr config = utils().createAddDeviceConfig(DeviceInfo("dev://host:9000"));
    ASSERT_EQ(config.getAvailableTransportOptions().getKeyList(), List<IString>("plain", "tls"));
    ASSERT_EQ(config.getPort(), 7420);
    ASSERT_EQ(config.getStreamingOptions().getAvailableStreamingConfigs().get("str").getPort(), 7430);

    const AddDeviceConfigPtr withoutOptions = utils().createAddDeviceConfig(DeviceInfo("legacy://host:9000"));
    ASSERT_EQ(withoutOptions.getAvailableTransportOptions().getCount(), 0u);
    ASSERT_EQ(withoutOptions.getPort(), -1);
    ASSERT_THROW(withoutOptions.setPort(9000), InvalidStateException);
}

// The port of the string is for the default option only. The stored config keeps the port of the option.
TEST_F(TransportSelectionTest, DevicePortOfOptionOrString)
{
    const auto config = configFor("dev://host");
    ASSERT_EQ(create("dev://host", config), OPENDAQ_SUCCESS);
    expectConnection("dev://host", "plain", 7420);

    const DevicePtr device = createDevice("dev://host:7500", config);
    expectConnection("dev://host:7500", "plain", 7500);
    const auto stored = device.asPtr<IComponentPrivate>(true).getComponentConfig().asPtr<IAddDeviceConfig, AddDeviceConfigPtr>();
    ASSERT_EQ(stored.getPort(), 7420);

    config.setTransportOption("tls");
    ASSERT_EQ(create("dev://host:7500", config), OPENDAQ_SUCCESS);
    expectConnection("dev://host:7421", "tls", 7421);
}

// A port set wins over the port of the string, and the string takes it if it names a port
TEST_F(TransportSelectionTest, DevicePortSet)
{
    const auto config = configFor("dev://host");
    config.setTransportOption("tls");
    config.setPort(7500);

    ASSERT_EQ(create("dev://host", config), OPENDAQ_SUCCESS);
    expectConnection("dev://host", "tls", 7500);
    ASSERT_EQ(create("dev://host:7500", config), OPENDAQ_SUCCESS);
    expectConnection("dev://host:7500", "tls", 7500);
    ASSERT_EQ(create("dev://host:7600", config), OPENDAQ_SUCCESS);
    expectConnection("dev://host:7500", "tls", 7500);

    config.getTypeConfig().setPropertyValue(PortConfigProperty, 7501);
    ASSERT_EQ(create("dev://host", config), OPENDAQ_SUCCESS);
    expectConnection("dev://host", "tls", 7501);
}

TEST_F(TransportSelectionTest, TypeWithoutOptionsKeepsString)
{
    ASSERT_EQ(create("legacy://host:9000", configFor("legacy://host")), OPENDAQ_SUCCESS);
    ASSERT_EQ(lastConnectionString(), "legacy://host:9000");
    ASSERT_FALSE(module->transportOption.assigned());
}

TEST_F(TransportSelectionTest, ConnectionStringSelectsTransport)
{
    ASSERT_EQ(create("dev://host?TransportOption='tls'", nullptr), OPENDAQ_SUCCESS);
    expectConnection("dev://host", "tls", 7421);
    ASSERT_EQ(create("dev://host?TransportOption='tls'", PropertyObject()), OPENDAQ_SUCCESS);
    expectConnection("dev://host", "tls", 7421);
    ASSERT_EQ(create("dev://host?TransportOption='tls'&Port=7500", nullptr), OPENDAQ_SUCCESS);
    expectConnection("dev://host", "tls", 7500);
    ASSERT_EQ(create("dev://host:7600?Port=7500", nullptr), OPENDAQ_SUCCESS);
    expectConnection("dev://host:7500", "plain", 7500);

    const auto connections = module->connectionStrings.getCount();
    ASSERT_EQ(create("dev://host?TransportOption='wss'", nullptr), OPENDAQ_ERR_NOTFOUND);
    ASSERT_EQ(module->connectionStrings.getCount(), connections);
}

// An add device config selects the transport itself
TEST_F(TransportSelectionTest, ConnectionStringTransportWithAddDeviceConfigRejected)
{
    ASSERT_EQ(create("dev://host?TransportOption='tls'", configFor("dev://host")), OPENDAQ_ERR_INVALIDPARAMETER);
    ASSERT_EQ(create("dev://host?Port=7500", configFor("dev://host")), OPENDAQ_ERR_INVALIDPARAMETER);
    ASSERT_EQ(module->connectionStrings.getCount(), 0u);
}

// A legacy config connects at the port of the string unless it sets a port, as it always did
TEST_F(TransportSelectionTest, LegacyConfigPort)
{
    ASSERT_EQ(create("dev://host:7600", PropertyObject()), OPENDAQ_SUCCESS);
    expectConnection("dev://host:7600", "plain", 7600);

    auto legacy = PropertyObject();
    legacy.addProperty(IntProperty(PortConfigProperty, 7500));
    ASSERT_EQ(create("dev://host:7600", legacy), OPENDAQ_SUCCESS);
    expectConnection("dev://host:7500", "plain", 7500);
}

TEST_F(TransportSelectionTest, SavedDeviceKeepsSelectionAndPort)
{
    const auto config = configFor("dev://host");
    config.setTransportOption("tls");
    ASSERT_EQ(create("dev://host", savedAndLoaded(createDevice("dev://host", config))), OPENDAQ_SUCCESS);
    expectConnection("dev://host", "tls", 7421);

    config.setPort(7500);
    ASSERT_EQ(create("dev://host", savedAndLoaded(createDevice("dev://host", config))), OPENDAQ_SUCCESS);
    expectConnection("dev://host", "tls", 7500);
}

// A streaming added with an add streaming config follows the port rule of a device and leaves the config as it is
TEST_F(TransportSelectionTest, StreamingPort)
{
    const auto config = streamingConfig();
    addStreaming("str://host:7500", config);
    expectStreamingConnection("str://host:7500", "plain", 7500);
    ASSERT_EQ(config.getPort(), 7430);

    config.setTransportOption("tls");
    addStreaming("str://host:7500", config);
    expectStreamingConnection("str://host:7431", "tls", 7431);

    config.setPort(7600);
    addStreaming("str://host:7500", config);
    expectStreamingConnection("str://host:7600", "tls", 7600);
}

// A legacy config connects at the port it sets, then at the port of the string, then at the port of its option.
// A Port equal to the default of the type config is not a port the user set.
TEST_F(TransportSelectionTest, StreamingWithLegacyConfig)
{
    const StreamingTypePtr type = module->streamingTypes.get("str");

    addStreaming("str://host:7700", nullptr);
    expectStreamingConnection("str://host:7700", "plain", 7700);
    addStreaming("str://host:7700", type.createDefaultConfig());
    expectStreamingConnection("str://host:7700", "plain", 7700);
    addStreaming("str://host", type.createDefaultConfig());
    expectStreamingConnection("str://host", "plain", 7430);

    const auto withPort = type.createDefaultConfig();
    withPort.setPropertyValue(PortConfigProperty, 7600);
    addStreaming("str://host:7700", withPort);
    expectStreamingConnection("str://host:7600", "plain", 7600);

    const auto withTls = type.createDefaultConfig();
    withTls.setPropertyValue(TransportOptionConfigProperty, "tls");
    addStreaming("str://host", withTls);
    expectStreamingConnection("str://host", "tls", 7431);
}

// A config with only a port selects the default option at that port
TEST_F(TransportSelectionTest, StreamingWithLegacyConfigWithoutSelection)
{
    auto legacy = PropertyObject();
    legacy.addProperty(IntProperty(PortConfigProperty, 7430));
    legacy.setPropertyValue(PortConfigProperty, 7600);

    addStreaming("str://host:7700", legacy);
    expectStreamingConnection("str://host:7600", "plain", 7600);
}

// The capabilities are frozen, with the options in the order of the module
TEST_F(TransportSelectionTest, DiscoveredCapabilitiesAreFrozen)
{
    module->availableDevices.clear();
    module->availableDevices.pushBack(
        DeviceInfoAnnouncing(TransportOptionsById({TestTransportOption("tls", 17422, SecurityMode::Encrypted), TestTransportOption("plain", 17420)})));

    const ServerCapabilityConfigPtr capability = utils().getAvailableDevices()[0].getServerCapabilities()[0];
    ASSERT_TRUE(capability.isFrozen());
    ASSERT_EQ(capability.getAvailableTransportOptions().getKeyList(), List<IString>("tls", "plain"));
    ASSERT_THROW(capability.setAvailableTransportOptions(TransportOptionsById({TestTransportOption("quic", 17425)})), FrozenException);
    ASSERT_THROW(capability.setPrefix("other"), FrozenException);
}

// A daq:// connection string connects at the port of the selected option on the server, also after a save and load
TEST_F(TransportSelectionTest, SmartConnectionUsesPortOfServer)
{
    utils().getAvailableDevices();

    ASSERT_EQ(create("daq://m_s", nullptr), OPENDAQ_SUCCESS);
    expectConnection("dev://host:17420", "plain", 17420);

    const AddDeviceConfigPtr config = utils().createAddDeviceConfig(DiscoveredDeviceInfo());
    config.setTransportOption("tls");
    const DevicePtr device = createDevice("daq://m_s", config);
    expectConnection("dev://host:17422", "tls", 17422);
    ASSERT_EQ(create("daq://m_s", savedAndLoaded(device)), OPENDAQ_SUCCESS);
    expectConnection("dev://host:17422", "tls", 17422);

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

// A legacy config connects at the port of the server unless it sets a port. Its default option gives way to the server's.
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

    module->availableDevices.clear();
    module->availableDevices.pushBack(DeviceInfoAnnouncing(TransportOptionsById({TestTransportOption("tls", 17422, SecurityMode::Encrypted)})));
    utils().getAvailableDevices();
    ASSERT_EQ(create("daq://m_s", utils().createDefaultAddDeviceConfig()), OPENDAQ_SUCCESS);
    expectConnection("dev://host:17422", "tls", 17422);
}