#include "test_helpers.h"
#include <gtest/gtest.h>
#include <opendaq/function_block_type_ptr.h>
#include <opendaq/update_parameters_factory.h>
#include <opendaq/device_info_internal_ptr.h>
#include <opendaq/module_impl.h>
#include <opendaq/device_impl.h>
#include <opendaq/mirrored_device_impl.h>
#include <opendaq/module_manager_utils_ptr.h>
#include <opendaq/streaming_type_factory.h>
#include <opendaq/device_type_factory.h>
#include <opendaq/device_info_factory.h>
#include <opendaq/add_component_config_factory.h>
#include <opendaq/component_private_ptr.h>
#include <opendaq/component_type_builder_factory.h>
#include <opendaq/add_streaming_options_ptr.h>
#include <opendaq/authentication_method_factory.h>
#include <testutils/testutils.h>
#include <testutils/transport_options.h>

using InstanceTest = testing::Test;

BEGIN_NAMESPACE_OPENDAQ

class KindDevice : public Device
{
public:
    KindDevice(const ContextPtr& ctx,
               const ComponentPtr& parent,
               const StringPtr& localId,
               const DeviceTypePtr& type,
               const StringPtr& connectionString)
        : Device(ctx, parent, localId)
        , type(type)
        , connectionString(connectionString)
    {
    }

    DeviceInfoPtr onGetInfo() override
    {
        auto info = DeviceInfo(connectionString, "KindDevice");
        info.setDeviceType(type);
        return info;
    }

    uint64_t onGetTicksSinceOrigin() override
    {
        return 0;
    }

private:
    DeviceTypePtr type;
    StringPtr connectionString;
};

class MockMirroredDeviceImpl : public MirroredDevice
{
public:
    MockMirroredDeviceImpl(const ContextPtr& ctx, const DeviceInfoPtr& info)
        : MirroredDevice(ctx, nullptr, "mirrored")
        , info(info)
    {
    }

    MockMirroredDeviceImpl(const ContextPtr& ctx,
                           const ComponentPtr& parent,
                           const StringPtr& localId,
                           const DeviceTypePtr& type,
                           const StringPtr& connectionString)
        : MirroredDevice(ctx, parent, localId)
        , info(DeviceInfo(connectionString))
    {
        info.setDeviceType(type);
    }

protected:
    StringPtr onGetRemoteId() const override
    {
        return String("mirrored");
    }

    DeviceInfoPtr onGetInfo() override
    {
        return info;
    }

    DeviceInfoConfigPtr info;
};

class LoadingDevice final : public KindDevice
{
public:
    using KindDevice::KindDevice;

    DevicePtr onAddDevice(const StringPtr& connectionString, const PropertyObjectPtr& config) override
    {
        addedConfigs.pushBack(config);
        return KindDevice::onAddDevice(connectionString, config);
    }

    bool allowAddDevicesFromModules() override
    {
        return true;
    }

    ListPtr<IPropertyObject> addedConfigs = List<IPropertyObject>();
};

template <typename TDevice>
class KindDeviceModuleT final : public Module
{
public:
    KindDeviceModuleT(const ContextPtr& ctx, const StringPtr& prefix, DeviceKind kind)
        : Module("Kind device module", VersionInfo(1, 0, 0), ctx, prefix)
        , prefix(prefix)
        , type(createType(prefix, kind))
    {
    }

    static DeviceTypePtr createType(const StringPtr& prefix, DeviceKind kind)
    {
        auto builder = DeviceTypeBuilder().setId(prefix).setName(prefix).setConnectionStringPrefix(prefix);
        if (kind != DeviceKind::Unspecified)
            builder.setDeviceKind(kind);
        return builder.build();
    }

    DictPtr<IString, IDeviceType> onGetAvailableDeviceTypes() override
    {
        return Dict<IString, IDeviceType>({{prefix, type}});
    }

    DevicePtr onCreateDevice(const StringPtr& connectionString, const ComponentPtr& parent, const PropertyObjectPtr&) override
    {
        return createWithImplementation<IDevice, TDevice>(context, parent, "kinddevice", type, connectionString);
    }

private:
    StringPtr prefix;
    DeviceTypePtr type;
};

using KindDeviceModule = KindDeviceModuleT<KindDevice>;

static constexpr const char* AdapterDevice = "daqadapter://device";

static InstancePtr SetupInstanceWithAdapterDevice(const StringPtr& localId = nullptr)
{
    auto instance = test_helpers::setupInstance(localId);
    instance.getModuleManager().addModule(
        createWithImplementation<IModule, KindDeviceModule>(instance.getContext(), "daqadapter", DeviceKind::Adapter));
    return instance;
}

TEST_F(InstanceTest, Create)
{
    auto instance = test_helpers::setupInstance();
}

TEST_F(InstanceTest, Id)
{
    auto instance = test_helpers::setupInstance();
    ASSERT_TRUE(instance.getLocalId().assigned());
    ASSERT_GT(instance.getLocalId().getLength(), 0u);
    ASSERT_GT(instance.getLocalId().getLength(), 0u);
}

TEST_F(InstanceTest, CustomLocalId)
{
    auto instance = test_helpers::setupInstance("myId");
    ASSERT_EQ(instance.getLocalId(), "myId");
    ASSERT_EQ(instance.getGlobalId(), "/myId");
}

TEST_F(InstanceTest, InstanceGetters)
{
    auto instance = test_helpers::setupInstance();
    ASSERT_NO_THROW(instance.getContext());
    ASSERT_NO_THROW(instance.getModuleManager());
}

TEST_F(InstanceTest, GetSetRootDevice)
{
    auto instance = test_helpers::setupInstance();
    ASSERT_EQ(instance.getRootDevice().getInfo().getName(), String("OpenDAQClient"));
    instance.setRootDevice("daq.root://default_client");
}

TEST_F(InstanceTest, SetRootDeviceKind)
{
    auto instance = SetupInstanceWithAdapterDevice();
    instance.getModuleManager().addModule(
        createWithImplementation<IModule, KindDeviceModule>(instance.getContext(), "daqmirrored", DeviceKind::Mirrored));

    instance.getModuleManager().addModule(
        createWithImplementation<IModule, KindDeviceModule>(instance.getContext(), "daqroot", DeviceKind::Root));

    ASSERT_THROW(instance.setRootDevice("daqmirrored://device"), InvalidParameterException);
    ASSERT_THROW(instance.setRootDevice(AdapterDevice), InvalidParameterException);
    ASSERT_NO_THROW(instance.setRootDevice("daqroot://device"));
    ASSERT_EQ(instance.getRootDevice().getInfo().getDeviceType().getDeviceKind(), DeviceKind::Root);
}

TEST_F(InstanceTest, InstanceBuilderRootDeviceKind)
{
    const auto builder = [](const StringPtr& prefix, DeviceKind kind, bool mirrored = false)
    {
        const auto moduleManager = ModuleManager("[[none]]");
        const auto context = Context(nullptr, Logger(), TypeManager(), moduleManager, nullptr);
        if (mirrored)
            moduleManager.addModule(createWithImplementation<IModule, KindDeviceModuleT<MockMirroredDeviceImpl>>(context, prefix, kind));
        else
            moduleManager.addModule(createWithImplementation<IModule, KindDeviceModule>(context, prefix, kind));
        return InstanceBuilder().setContext(context).setRootDevice(prefix + "://device");
    };

    ASSERT_THROW(builder("daqmirrored", DeviceKind::Mirrored).build(), InvalidParameterException);
    ASSERT_THROW(builder("daqadapter", DeviceKind::Adapter).build(), InvalidParameterException);
    ASSERT_NO_THROW(builder("daqroot", DeviceKind::Root).build());
    ASSERT_NO_THROW(builder("daqunspecified", DeviceKind::Unspecified).build());
    ASSERT_THROW(builder("daqunspecified", DeviceKind::Unspecified, true).build(), InvalidParameterException);
}

TEST_F(InstanceTest, SetRootDeviceWithConfig)
{
    auto instance = test_helpers::setupInstance();

    auto deviceTypes = instance.getAvailableDeviceTypes();
    auto config = deviceTypes.get("mock_phys_device").createDefaultConfig();
    config.setPropertyValue("message", "Hello from config.");

    ASSERT_NO_THROW(instance.setRootDevice("daqmock://phys_device", config));

    auto rootDevice = instance.getRootDevice();
    ASSERT_TRUE(rootDevice.hasProperty("message"));
    ASSERT_EQ(rootDevice.getPropertyValue("message"), config.getPropertyValue("message"));
}

TEST_F(InstanceTest, RootDeviceWithModuleFunctionBlocks)
{
    auto instance = test_helpers::setupInstance();
    ASSERT_EQ(instance.getRootDevice().getInfo().getName(), String("OpenDAQClient"));
    instance.setRootDevice("daqmock://phys_device");

    auto fbs = instance.getFunctionBlocks();
    ASSERT_EQ(fbs.getCount(), 0u);

    auto fbTypes = instance.getAvailableFunctionBlockTypes();
    ASSERT_EQ(fbTypes.getCount(), 3u);
    ASSERT_TRUE(fbTypes.hasKey("mock_fb_uid"));
    ASSERT_EQ(fbTypes.get("mock_fb_uid").getId(), "mock_fb_uid");

    auto fb = instance.addFunctionBlock("mock_fb_uid");
    ASSERT_EQ(fb.getFunctionBlockType().getId(), "mock_fb_uid");

    fbs = instance.getFunctionBlocks();
    ASSERT_EQ(fbs.getCount(), 1u);
    ASSERT_EQ(fb, fbs[0]);

    auto sig = fb.getSignals()[0];
    ASSERT_EQ(sig.getGlobalId(), "/mockdev/FB/mock_fb_uid_1/Sig/UniqueId_1");

    instance.removeFunctionBlock(fb);
    fbs = instance.getFunctionBlocks();
    ASSERT_EQ(fbs.getCount(), 0u);

    ASSERT_THROW(instance.setRootDevice("daqmock://phys_device"), InvalidStateException);

}

// IDevice

TEST_F(InstanceTest, DeviceInformation)
{
    auto instance = test_helpers::setupInstance();
    ASSERT_EQ(instance.getInfo().getName(), String("OpenDAQClient"));
    ASSERT_EQ(instance.getInfo().getDeviceType().getDeviceKind(), DeviceKind::Root);
}

TEST_F(InstanceTest, DeviceSignals)
{
    auto instance = test_helpers::setupInstance();
    ASSERT_EQ(instance.getSignals().getCount(), static_cast<SizeT>(0));
}

TEST_F(InstanceTest, ConnectionString)
{
    auto instance = test_helpers::setupInstance();
    auto availableDevices = instance.getAvailableDevices();

    for (const auto& deviceInfo : availableDevices)
        ASSERT_TRUE(deviceInfo.getConnectionString().assigned());
}

class MockStreamingTypesModule : public Module
{
public:
    MockStreamingTypesModule(ContextPtr ctx)
        : Module("Mock Streaming Types", VersionInfo(1, 0, 0), std::move(ctx), "MockStreamingTypes")
    {
    }

    static DeviceTypePtr MirroredDeviceType()
    {
        return DeviceTypeBuilder()
            .setId("mock_mirrored")
            .setName("Mock mirrored")
            .setConnectionStringPrefix("daqmirrored")
            .setDeviceKind(DeviceKind::Mirrored)
            .build();
    }

    DictPtr<IString, IDeviceType> onGetAvailableDeviceTypes() override
    {
        return Dict<IString, IDeviceType>({{"mock_mirrored", MirroredDeviceType()}});
    }

    DictPtr<IString, IStreamingType> onGetAvailableStreamingTypes() override
    {
        const auto streamingA = StreamingTypeBuilder()
                                    .setId("mock_streaming_a")
                                    .setName("Mock streaming A")
                                    .setConnectionStringPrefix("daqmocka")
                                    .setLinkedDeviceType(MirroredDeviceType())
                                    .build();
        const auto streamingB =
            StreamingTypeBuilder().setId("mock_streaming_b").setName("Mock streaming B").setConnectionStringPrefix("daqmockb").build();
        return Dict<IString, IStreamingType>({{"mock_streaming_a", streamingA}, {"mock_streaming_b", streamingB}});
    }
};

TEST_F(InstanceTest, AvailableStreamingTypesEmptyForRootDevice)
{
    auto instance = test_helpers::setupInstance();
    instance.getModuleManager().addModule(createWithImplementation<IModule, MockStreamingTypesModule>(instance.getContext()));

    ASSERT_EQ(instance.getAvailableStreamingTypes().getCount(), 0u);
    ASSERT_EQ(instance.getRootDevice().getAvailableStreamingTypes().getCount(), 0u);
}

TEST_F(InstanceTest, AvailableStreamingTypesOfMirroredDevice)
{
    auto instance = test_helpers::setupInstance();
    instance.getModuleManager().addModule(createWithImplementation<IModule, MockStreamingTypesModule>(instance.getContext()));

    const auto info = DeviceInfo("daqmirrored://device");
    const auto infoInternal = info.asPtr<IDeviceInfoInternal>();
    infoInternal.addServerCapability(ServerCapability("b", "b", ProtocolType::ConfigurationAndStreaming).setPrefix("daqmockb"));
    infoInternal.addServerCapability(ServerCapability("a", "a", ProtocolType::Streaming).setPrefix("daqmocka"));
    infoInternal.addServerCapability(ServerCapability("c", "c", ProtocolType::Streaming).setPrefix("daqnotloaded"));
    const auto device = createWithImplementation<IDevice, MockMirroredDeviceImpl>(instance.getContext(), info);

    ASSERT_EQ(device.getAvailableStreamingTypes().getKeyList(), List<IString>("mock_streaming_b", "mock_streaming_a"));

    const auto configInfo = DeviceInfo("daqmirrored://device");
    configInfo.asPtr<IDeviceInfoInternal>().addServerCapability(
        ServerCapability("a", "a", ProtocolType::Configuration).setPrefix("daqmocka"));
    const auto configDevice = createWithImplementation<IDevice, MockMirroredDeviceImpl>(instance.getContext(), configInfo);
    ASSERT_EQ(configDevice.getAvailableStreamingTypes().getCount(), 0u);
}

TEST_F(InstanceTest, CreateAddConfigs)
{
    auto instance = test_helpers::setupInstance();
    instance.getModuleManager().addModule(createWithImplementation<IModule, MockStreamingTypesModule>(instance.getContext()));

    ASSERT_EQ(instance.createAddDeviceConfig(DeviceInfo("daqmock://host")).getDeviceType().getId(), "mock_phys_device");
}

TEST_F(InstanceTest, CreateAddDeviceConfigNotSupported)
{
    const auto instance = test_helpers::setupInstance();
    const auto device =
        createWithImplementation<IDevice, MockMirroredDeviceImpl>(instance.getContext(), DeviceInfo("daqmirrored://device"));
    ASSERT_THROW(device.createAddDeviceConfig(DeviceInfo("daqmock://host")), NotSupportedException);
}

TEST_F(InstanceTest, CreateAddStreamingConfig)
{
    auto instance = test_helpers::setupInstance();
    instance.getModuleManager().addModule(createWithImplementation<IModule, MockStreamingTypesModule>(instance.getContext()));

    const auto info = DeviceInfo("daqmirrored://device");
    const auto infoInternal = info.asPtr<IDeviceInfoInternal>();
    infoInternal.addServerCapability(ServerCapability("b", "b", ProtocolType::Streaming).setPrefix("daqmockb"));
    infoInternal.addServerCapability(ServerCapability("a", "a", ProtocolType::Streaming).setPrefix("daqmocka"));
    const auto device = createWithImplementation<IDevice, MockMirroredDeviceImpl>(instance.getContext(), info);

    ASSERT_EQ(device.createAddStreamingConfig().getStreamingType().getId(), "mock_streaming_b");
    ASSERT_EQ(device.createAddStreamingConfig("daqmocka://host").getStreamingType().getId(), "mock_streaming_a");

    device.asPtr<IMirroredDeviceConfig>().setMirroredDeviceType(MockStreamingTypesModule::MirroredDeviceType());
    ASSERT_EQ(device.createAddStreamingConfig().getStreamingType().getId(), "mock_streaming_a");

    const auto unadvertised =
        createWithImplementation<IDevice, MockMirroredDeviceImpl>(instance.getContext(), DeviceInfo("daqmirrored://device"));
    ASSERT_EQ(unadvertised.createAddStreamingConfig("daqmocka://host").getStreamingType().getId(), "mock_streaming_a");
    ASSERT_THROW(unadvertised.createAddStreamingConfig("unloaded://host"), NotFoundException);
    ASSERT_THROW(unadvertised.createAddStreamingConfig(), NotFoundException);
    unadvertised.asPtr<IMirroredDeviceConfig>().setMirroredDeviceType(MockStreamingTypesModule::MirroredDeviceType());
    ASSERT_EQ(unadvertised.createAddStreamingConfig().getStreamingType().getId(), "mock_streaming_a");

    ASSERT_THROW(instance.createAddStreamingConfig(), NotSupportedException);
}

TEST_F(InstanceTest, GetAddDeviceConfigOfRootDeviceIsNull)
{
    auto instance = test_helpers::setupInstance();
    const auto deviceType = DeviceType("mock_dev", "Mock device", "", "daqmockdev");
    instance.getRootDevice().asPtr<IComponentPrivate>().setComponentConfig(
        AddDeviceConfig(deviceType, Dict<IString, IStreamingType>(), False));

    ASSERT_FALSE(instance.getAddDeviceConfig().assigned());
}

// A mirrored device with the given server capabilities
class StreamingTransportDevice final : public MockMirroredDeviceImpl
{
public:
    StreamingTransportDevice(const ContextPtr& ctx,
                             const ComponentPtr& parent,
                             const StringPtr& localId,
                             const DeviceTypePtr& type,
                             const StringPtr& connectionString,
                             const ServerCapabilityPtr& capability)
        : MockMirroredDeviceImpl(ctx, parent, localId, type, connectionString)
    {
        info.asPtr<IDeviceInfoInternal>().addServerCapability(capability);
    }

    void addNestedDevice(const DeviceTypePtr& type, const ServerCapabilityPtr& capability)
    {
        addSubDevice(createWithImplementation<IDevice, StreamingTransportDevice>(
            this->context, this->devices, "nested", type, "daqtransport://nested", capability));
    }
};

// Creates a device with a nested device. Records the requested streamings and fails to create them.
// When linked, the streaming type is linked to the device type, which has a config, transport options and a login.
class StreamingTransportModule final : public Module
{
public:
    explicit StreamingTransportModule(ContextPtr ctx, bool linked = false)
        : Module("Streaming transport", VersionInfo(1, 0, 0), std::move(ctx), "StreamingTransport")
        , linked(linked)
    {
        auto builder = DeviceTypeBuilder()
                           .setId("transport_dev")
                           .setName("transport_dev")
                           .setConnectionStringPrefix("daqtransport")
                           .setDeviceKind(DeviceKind::Mirrored);
        if (linked)
        {
            auto defaultConfig = PropertyObject();
            defaultConfig.addProperty(IntProperty("Setting", 0));
            builder.setDefaultConfig(defaultConfig)
                .setAvailableTransportOptions(createOptions(7500, 7502))
                .addAuthenticationMethod(StandardAnonymousAuthenticationMethod())
                .addAuthenticationMethod(StandardUserNamePasswordAuthenticationMethod());
        }
        deviceType = builder.build();
    }

    DictPtr<IString, IDeviceType> onGetAvailableDeviceTypes() override
    {
        return Dict<IString, IDeviceType>({{"transport_dev", deviceType}});
    }

    DictPtr<IString, IStreamingType> onGetAvailableStreamingTypes() override
    {
        auto builder = StreamingTypeBuilder()
                           .setId("transport_streaming")
                           .setName("transport_streaming")
                           .setConnectionStringPrefix("daqstr")
                           .setAvailableTransportOptions(createOptions(7500, 7502));
        if (linked)
            builder.setLinkedDeviceType(deviceType);
        return Dict<IString, IStreamingType>({{"transport_streaming", builder.build()}});
    }

    DevicePtr onCreateDevice2(const ComponentPtr& parent, const ConnectionParamsPtr& params) override
    {
        const DevicePtr device = createWithImplementation<IDevice, StreamingTransportDevice>(
            context, parent, "transport", deviceType, params.getConnectionString(), createCapability("host", 7510, 7512));
        const auto nestedCapability = createCapability("nested", 7530, 7532).asPtr<IServerCapabilityConfig>();
        if (!nestedOffersWss)
            nestedCapability.setAvailableTransportOptions(TransportOptionsById({TestTransportOption("ws", 7530)}));
        dynamic_cast<StreamingTransportDevice*>(device.getObject())->addNestedDevice(deviceType, nestedCapability);
        return device;
    }

    StreamingPtr onCreateStreaming2(const ConnectionParamsPtr& params) override
    {
        streamingParams.pushBack(params);
        DAQ_THROW_EXCEPTION(GeneralErrorException, "No streaming in the transport tests");
    }

    ListPtr<IConnectionParams> streamingParams = List<IConnectionParams>();
    bool nestedOffersWss = true;

private:
    static DictPtr<IString, ITransportOption> createOptions(Int wsPort, Int wssPort)
    {
        return TransportOptionsById({TestTransportOption("ws", wsPort), TestTransportOption("wss", wssPort, SecurityMode::Encrypted)});
    }

    static ServerCapabilityPtr createCapability(const std::string& host, Int wsPort, Int wssPort)
    {
        return ServerCapability("daqstr", "daqstr", ProtocolType::Streaming)
            .setPrefix("daqstr")
            .setConnectionString("daqstr://" + host + ":" + std::to_string(wsPort))
            .setAvailableTransportOptions(createOptions(wsPort, wssPort));
    }

    const bool linked;
    DeviceTypePtr deviceType;
};

TEST_F(InstanceTest, InheritConnectsStreamingAsTheDevice)
{
    const auto instance = test_helpers::setupInstance();
    const ModulePtr modulePtr = createWithImplementation<IModule, StreamingTransportModule>(instance.getContext(), true);
    const auto module = dynamic_cast<StreamingTransportModule*>(modulePtr.getObject());
    instance.getModuleManager().addModule(modulePtr);

    const auto config = instance.createAddDeviceConfig(DeviceInfo("daqtransport://host"));
    ASSERT_EQ(config.getStreamingOptions().getStreamingType(), "Inherit");
    ASSERT_FALSE(config.getStreamingOptions().getStreamingConfig().assigned());
    config.getTypeConfig().setPropertyValue("Setting", 5);
    config.getTransportConfig().setTransportOption("wss");
    config.getAuthenticationConfig().setAuthenticationMethod(StandardUserNamePasswordId);
    config.getAuthenticationConfig().setSuppliedCredential(Dict<IString, IString>({{"UserName", "user"}, {"Password", "pass"}}));
    const auto device = instance.addDevice("", config);

    const auto params = module->streamingParams;
    ASSERT_EQ(params.getCount(), 1u);
    ASSERT_EQ(params[0].getConnectionString(), "daqstr://host:7512");
    ASSERT_EQ(params[0].getTransportOption().getId(), "wss");
    ASSERT_EQ(params[0].getConfig().getPropertyValue("Setting"), 5);
    ASSERT_EQ(params[0].getLoginParameters().getAuthenticationMethod().getId(), StandardUserNamePasswordId);
    ASSERT_EQ(params[0].getLoginParameters().getCredentials().get("UserName"), "user");
    ASSERT_EQ(device.getAddDeviceConfig().getStreamingOptions().getStreamingType(), "Inherit");
}

TEST_F(InstanceTest, NestedDeviceReusesPartsOfInheritedStreamingConfig)
{
    using Reuse = NestedStreamingReuse;
    for (const auto reuse : {Reuse::Defaults, Reuse::Settings, Reuse::SettingsAndAuthentication})
    {
        const auto instance = test_helpers::setupInstance();
        const ModulePtr modulePtr = createWithImplementation<IModule, StreamingTransportModule>(instance.getContext(), true);
        const auto module = dynamic_cast<StreamingTransportModule*>(modulePtr.getObject());
        instance.getModuleManager().addModule(modulePtr);

        const auto config = instance.createAddDeviceConfig(DeviceInfo("daqtransport://host"));
        config.getTypeConfig().setPropertyValue("Setting", 5);
        config.getTransportConfig().setTransportOption("wss");
        config.getTransportConfig().setPort(7599);
        config.getAuthenticationConfig().setAuthenticationMethod(StandardUserNamePasswordId);
        config.getAuthenticationConfig().setSuppliedCredential(Dict<IString, IString>({{"UserName", "user"}, {"Password", "pass"}}));
        config.getStreamingOptions().setStreamingTopology(StreamingTopology::MinHops);
        config.getStreamingOptions().setNestedStreamingReuse(reuse);
        instance.addDevice("", config);

        // The nested device connects first, and never at the port set for the added device
        const auto params = module->streamingParams;
        ASSERT_EQ(params.getCount(), 2u);
        ASSERT_EQ(params[1].getConnectionString(), "daqstr://host:7599");
        ASSERT_EQ(params[0].getConnectionString(), (reuse == Reuse::Defaults) ? "daqstr://nested:7530" : "daqstr://nested:7532");
        ASSERT_EQ(params[0].getConfig().getPropertyValue("Setting"), (reuse == Reuse::Defaults) ? 0 : 5);
        const auto login = params[0].getLoginParameters();
        if (reuse == Reuse::SettingsAndAuthentication)
            ASSERT_EQ(login.getCredentials().get("UserName"), "user");
        else
            ASSERT_EQ(login.getAuthenticationMethod().getId(), StandardAnonymousId);
    }
}

TEST_F(InstanceTest, NestedDeviceWithoutTransportOptionOfSelectedStreaming)
{
    using Reuse = NestedStreamingReuse;
    for (const auto reuse : {Reuse::Settings, Reuse::SettingsAndAuthentication})
    {
        const auto instance = test_helpers::setupInstance();
        const ModulePtr modulePtr = createWithImplementation<IModule, StreamingTransportModule>(instance.getContext());
        const auto module = dynamic_cast<StreamingTransportModule*>(modulePtr.getObject());
        module->nestedOffersWss = false;
        instance.getModuleManager().addModule(modulePtr);

        const auto config = instance.createAddDeviceConfig(DeviceInfo("daqtransport://host"));
        const auto options = config.getStreamingOptions();
        options.setStreamingType("transport_streaming");
        options.setStreamingTopology(StreamingTopology::MinHops);
        options.setNestedStreamingReuse(reuse);
        options.getStreamingConfig().getTransportConfig().setTransportOption("wss");
        instance.addDevice("", config);

        // Without credentials the nested device connects over its own option. With them, only over the selected one.
        const auto params = module->streamingParams;
        ASSERT_EQ(params.getCount(), 2u);
        ASSERT_EQ(params[1].getConnectionString(), "daqstr://host:7512");
        ASSERT_EQ(params[0].getConnectionString(), (reuse == Reuse::Settings) ? "daqstr://nested:7530" : "daqstr://nested:7502");
    }
}

TEST_F(InstanceTest, AutomaticStreamingUsesOptionPortOfEachDevice)
{
    const auto instance = test_helpers::setupInstance();
    const ModulePtr modulePtr = createWithImplementation<IModule, StreamingTransportModule>(instance.getContext());
    const auto module = dynamic_cast<StreamingTransportModule*>(modulePtr.getObject());
    instance.getModuleManager().addModule(modulePtr);

    const auto config = instance.createAddDeviceConfig(DeviceInfo("daqtransport://host"));
    const auto streamingOptions = config.getStreamingOptions();
    streamingOptions.setStreamingType("transport_streaming");
    streamingOptions.setStreamingTopology(StreamingTopology::MinHops);
    streamingOptions.getStreamingConfig().getTransportConfig().setTransportOption("wss");
    instance.addDevice("", config);

    const auto params = module->streamingParams;
    ASSERT_EQ(params.getCount(), 2u);
    ASSERT_EQ(params[0].getConnectionString(), "daqstr://nested:7532");
    ASSERT_EQ(params[0].getTransportOption().getId(), "wss");
    ASSERT_EQ(params[0].getTransportOption().getPort(), 7532);
    ASSERT_EQ(params[1].getConnectionString(), "daqstr://host:7512");
    ASSERT_EQ(params[1].getTransportOption().getId(), "wss");
    ASSERT_EQ(params[1].getTransportOption().getPort(), 7512);
}

TEST_F(InstanceTest, EnumerateDeviceTypes)
{
    auto instance = test_helpers::setupInstance();
    auto deviceTypes = instance.getAvailableDeviceTypes();
    ASSERT_EQ(deviceTypes.getCount(), 2u);

    ASSERT_TRUE(deviceTypes.hasKey("OpenDAQClient"));
    auto mockDevice = deviceTypes.get("OpenDAQClient");
    ASSERT_EQ(mockDevice.getId(), "OpenDAQClient");
    // TODO(#1361): Expect Root once the mock client device type is Root again.
    ASSERT_EQ(mockDevice.getDeviceKind(), DeviceKind::Unspecified);

    ASSERT_TRUE(deviceTypes.hasKey("mock_phys_device"));
    mockDevice = deviceTypes.get("mock_phys_device");
    ASSERT_EQ(mockDevice.getId(), "mock_phys_device");
}

TEST_F(InstanceTest, AddDevice)
{
    auto instance = test_helpers::setupInstance();
    auto availableDevices = instance.getAvailableDevices();
    ASSERT_EQ(availableDevices.getCount(), 2u);

    for (const auto& deviceInfo : availableDevices)
        if (deviceInfo.getConnectionString() != "daq.root://default_client")
            instance.addDevice(deviceInfo.getConnectionString());

    ASSERT_EQ(instance.getDevices().getCount(), 1u);
}

TEST_F(InstanceTest, RemoveDevice)
{
    auto instance = test_helpers::setupInstance();
    auto availableDevices = instance.getAvailableDevices();
    ASSERT_EQ(availableDevices.getCount(), 2u);

    for (const auto& deviceInfo : availableDevices)
        if (deviceInfo.getConnectionString() != "daq.root://default_client")
            instance.addDevice(deviceInfo.getConnectionString());

    const auto devices = instance.getDevices();
    ASSERT_EQ(devices.getCount(), 1u);

    for (const auto& device : devices)
        instance.removeDevice(device);

    ASSERT_EQ(instance.getDevices().getCount(), 0u);
}

TEST_F(InstanceTest, AddDevicesParallelSuccess)
{
    auto instance = SetupInstanceWithAdapterDevice();

    auto connectionArgs =
        Dict<IString, IPropertyObject>(
            {
                {"daqmock://phys_device", nullptr},
                {AdapterDevice, nullptr}
            }
        );
    auto devices = instance.addDevices(connectionArgs);
    ASSERT_EQ(devices.getCount(), 2u);
    ASSERT_EQ(devices.get("daqmock://phys_device").getInfo().getConnectionString(), "daqmock://phys_device");
    ASSERT_EQ(devices.get(AdapterDevice).getInfo().getConnectionString(), AdapterDevice);

    ASSERT_EQ(instance.getDevices().getCount(), 2u);
    ASSERT_EQ(instance.getDevices()[0], devices.get("daqmock://phys_device"));
    ASSERT_EQ(instance.getDevices()[1], devices.get(AdapterDevice));

    auto nestedDevices = instance.getDevices()[0].addDevices(connectionArgs);
    ASSERT_EQ(nestedDevices.getCount(), 2u);
    ASSERT_EQ(instance.getDevices()[0].getDevices().getCount(), 2u);
}

TEST_F(InstanceTest, AddDevicesParallelPartialSuccess)
{
    auto instance = SetupInstanceWithAdapterDevice();
    instance.addDevice(AdapterDevice);

    auto connectionArgs =
        Dict<IString, IPropertyObject>(
            {
                {AdapterDevice, nullptr},
                {"daqmock://phys_device", nullptr}
            }
        );
    auto errCodes = Dict<IString, IInteger>();
    auto errorInfos = Dict<IString, IErrorInfo>();
    DictPtr<IString, IDevice> devices;

    ASSERT_EQ(instance->addDevices(&devices, connectionArgs, errCodes, errorInfos), OPENDAQ_PARTIAL_SUCCESS);

    ASSERT_EQ(devices.getCount(), 2u);
    ASSERT_FALSE(devices.get(AdapterDevice).assigned());
    ASSERT_TRUE(devices.get("daqmock://phys_device").assigned());

    ASSERT_EQ(errCodes.getCount(), 2u);
    ASSERT_EQ(errCodes.get(AdapterDevice), OPENDAQ_ERR_DUPLICATEITEM);
    ASSERT_EQ(errCodes.get("daqmock://phys_device"), OPENDAQ_SUCCESS);

    ASSERT_EQ(errorInfos.getCount(), 2u);
    ASSERT_TRUE(errorInfos.get(AdapterDevice).assigned());
    ASSERT_FALSE(errorInfos.get("daqmock://phys_device").assigned());

    ASSERT_EQ(instance.getDevices().getCount(), 2u);
    ASSERT_EQ(instance.getDevices()[1], devices.get("daqmock://phys_device"));
}

TEST_F(InstanceTest, AddDevicesParallelFailure)
{
    auto instance = SetupInstanceWithAdapterDevice();
    instance.addDevice(AdapterDevice);

    ASSERT_THROW_MSG(instance.addDevices(Dict<IString, IPropertyObject>()), InvalidParameterException, "None connection arguments provided");

    auto connectionArgs =
        Dict<IString, IPropertyObject>(
            {
                {AdapterDevice, nullptr},
                {"unknown://unknown", nullptr}
            }
        );
    auto errCodes = Dict<IString, IInteger>();
    DictPtr<IString, IDevice> devices;
    ASSERT_THROW_MSG(devices = instance.addDevices(connectionArgs, errCodes), GeneralErrorException, "No devices were added");
    ASSERT_EQ(errCodes.getCount(), 2u);
    ASSERT_EQ(errCodes.get(AdapterDevice), OPENDAQ_ERR_DUPLICATEITEM);
    ASSERT_EQ(errCodes.get("unknown://unknown"), OPENDAQ_ERR_NOTFOUND);

    ASSERT_EQ(instance.getDevices().getCount(), 1u);
}

TEST_F(InstanceTest, AddNested)
{
    auto instance = test_helpers::setupInstance();
    auto availableDevices = instance.getAvailableDevices();
    ASSERT_EQ(availableDevices[0].getConnectionString(), "daq.root://default_client");

    DevicePtr device1, device2, device3;
    ASSERT_NO_THROW(device1 = instance.addDevice("daqmock://phys_device"));
    ASSERT_NO_THROW(device2 = device1.addDevice("daqmock://phys_device"));
    ASSERT_NO_THROW(device3 = device2.addDevice("daqmock://phys_device"));
}

TEST_F(InstanceTest, AddFunctionBlock)
{
    auto instance = test_helpers::setupInstance();
    auto availableFbs = instance.getAvailableFunctionBlockTypes();

    ASSERT_TRUE(availableFbs.hasKey("mock_fb_uid"));
    auto fb1 = instance.addFunctionBlock("mock_fb_uid");
    auto fb2 = instance.addFunctionBlock("mock_fb_uid");
    auto fb3 = instance.addFunctionBlock("mock_fb_uid");

    ASSERT_EQ(instance.getFunctionBlocks().getCount(), 3u);
}

TEST_F(InstanceTest, RemoveFunctionBlock)
{
    auto instance = test_helpers::setupInstance();
    auto availableFbs = instance.getAvailableFunctionBlockTypes();

    ASSERT_TRUE(availableFbs.hasKey("mock_fb_uid"));
    auto fb1 = instance.addFunctionBlock("mock_fb_uid");
    auto fb2 = instance.addFunctionBlock("mock_fb_uid");
    auto fb3 = instance.addFunctionBlock("mock_fb_uid");

    instance.removeFunctionBlock(fb2);
    instance.removeFunctionBlock(fb3);
    instance.removeFunctionBlock(fb1);

    ASSERT_EQ(instance.getFunctionBlocks().getCount(), static_cast<SizeT>(0));
}

TEST_F(InstanceTest, AddFunctionBlockLocalIds)
{
    auto instance = test_helpers::setupInstance();
    auto availableFbs = instance.getAvailableFunctionBlockTypes();

    ASSERT_TRUE(availableFbs.hasKey("mock_fb_uid"));

    auto fb1 = instance.addFunctionBlock("mock_fb_uid");
    ASSERT_EQ(fb1.getLocalId(), "mock_fb_uid_1");
    auto fb2 = instance.addFunctionBlock("mock_fb_uid");
    ASSERT_EQ(fb2.getLocalId(), "mock_fb_uid_2");
    auto fb3 = instance.addFunctionBlock("mock_fb_uid");
    ASSERT_EQ(fb3.getLocalId(), "mock_fb_uid_3");
    auto fb4 = instance.addFunctionBlock("mock_fb_uid");
    ASSERT_EQ(fb4.getLocalId(), "mock_fb_uid_4");

    instance.removeFunctionBlock(fb1);
    instance.removeFunctionBlock(fb2);
    instance.removeFunctionBlock(fb4);

    auto fb5 = instance.addFunctionBlock("mock_fb_uid");
    ASSERT_EQ(fb5.getLocalId(), "mock_fb_uid_4");

    ASSERT_EQ(instance.getFunctionBlocks().getCount(), 2u);
}

TEST_F(InstanceTest, GetChannels)
{
    auto instance = test_helpers::setupInstance();
    auto availableDevices = instance.getAvailableDevices();
    ASSERT_EQ(availableDevices[1].getConnectionString(), "daqmock://phys_device");

    auto device = instance.addDevice("daqmock://phys_device");
    ASSERT_EQ(device.getChannels().getCount(), 4u);
}

TEST_F(InstanceTest, EnumerateServerTypes)
{
    auto instance = test_helpers::setupInstance();
    auto serverTypes = instance.getAvailableServerTypes();
    ASSERT_EQ(serverTypes.getCount(), 4u);

    ASSERT_TRUE(serverTypes.hasKey("MockServer"));
    auto mockServer = serverTypes.get("MockServer");
    ASSERT_EQ(mockServer.getId(), "MockServer");

    ASSERT_TRUE(serverTypes.hasKey("OpenDAQLTStreaming"));
    mockServer = serverTypes.get("OpenDAQLTStreaming");
    ASSERT_EQ(mockServer.getId(), "OpenDAQLTStreaming");

    ASSERT_TRUE(serverTypes.hasKey("OpenDAQNativeStreaming"));
    mockServer = serverTypes.get("OpenDAQNativeStreaming");
    ASSERT_EQ(mockServer.getId(), "OpenDAQNativeStreaming");

    ASSERT_TRUE(serverTypes.hasKey("OpenDAQOPCUA"));
    mockServer = serverTypes.get("OpenDAQOPCUA");
    ASSERT_EQ(mockServer.getId(), "OpenDAQOPCUA");
}

TEST_F(InstanceTest, AddServer)
{
    auto instance = test_helpers::setupInstance();
    auto server = instance.addServer("MockServer", nullptr);
    ASSERT_NE(server, nullptr);
}

TEST_F(InstanceTest, GetServers)
{
    auto instance = test_helpers::setupInstance();
    ASSERT_EQ(instance.getServers().getCount(), 0u);

    auto server = instance.addServer("MockServer", nullptr);
    ASSERT_EQ(instance.getServers().getCount(), 1u);
    ASSERT_EQ(instance.getServers()[0], server);
}

TEST_F(InstanceTest, AddStandardServers)
{
    auto instance = test_helpers::setupInstance();
    ASSERT_EQ(instance.getServers().getCount(), 0u);

    auto servers = instance.addStandardServers();
    size_t serverCount = 1;
#if defined(OPENDAQ_ENABLE_NATIVE_STREAMING)
    serverCount++;
#elif defined(OPENDAQ_ENABLE_WEBSOCKET_STREAMING)
    serverCount++;
#endif

    ASSERT_EQ(instance.getServers().getCount(), serverCount);
    ASSERT_EQ(servers.getCount(), serverCount);
    ASSERT_EQ(instance.getServers(), servers);
}

TEST_F(InstanceTest, ServerTypeCarriesModuleInfo)
{
    auto instance = test_helpers::setupInstance();
    const auto moduleInfo = instance.addServer("MockServer", nullptr).getServerType().getModuleInfo();

    ASSERT_TRUE(moduleInfo.assigned());
    ASSERT_EQ(moduleInfo.getName(), "MockModule");
    ASSERT_EQ(moduleInfo.getId(), "mock");
}

TEST_F(InstanceTest, ServerOffersOnlyItsOwnFunctionBlockTypes)
{
    auto instance = test_helpers::setupInstance();
    auto server = instance.addServer("MockServer", nullptr);

    const auto serverTypes = server.getAvailableFunctionBlockTypes();
    ASSERT_EQ(serverTypes.getKeyList(), List<IString>("mockfb1"));

    const auto instanceTypes = instance.getAvailableFunctionBlockTypes();
    ASSERT_GT(instanceTypes.getCount(), 0u);
    for (const auto& typeId : instanceTypes.getKeyList())
        ASSERT_FALSE(serverTypes.hasKey(typeId));
}

TEST_F(InstanceTest, ServerFunctionBlockConnectsToDeviceSignal)
{
    auto instance = test_helpers::setupInstance();
    auto device = instance.addDevice("daqmock://phys_device");
    auto server = instance.addServer("MockServer", nullptr);

    const auto fb = server.addFunctionBlock("mockfb1");
    const auto signal = device.getSignals(search::Recursive(search::Any()))[0];
    ASSERT_NO_THROW(fb.getInputPorts()[0].connect(signal));
    ASSERT_EQ(fb.getInputPorts()[0].getSignal(), signal);
}

TEST_F(InstanceTest, ServerFunctionBlockSignalsAreNotDeviceSignals)
{
    auto instance = test_helpers::setupInstance();
    auto server = instance.addServer("MockServer", nullptr);
    const auto fbSignal = server.addFunctionBlock("mockfb1").getSignals()[0];

    for (const auto& signal : instance.getRootDevice().getSignals(search::Recursive(search::Any())))
        ASSERT_NE(signal, fbSignal);
}

TEST_F(InstanceTest, LoadRestoresServerFunctionBlocks)
{
    auto instance = test_helpers::setupInstance();
    const auto device = instance.addDevice("daqmock://phys_device");
    const auto deviceSignal = device.getSignals(search::Recursive(search::Any()))[0];

    auto server = instance.addServer("MockServer", nullptr);
    server.addProperty(StringProperty("ServerString", "Default"));
    server.setPropertyValue("ServerString", "Saved");

    const auto fbConfig = PropertyObject();
    fbConfig.addProperty(StringProperty("LocalId", "customFb"));
    const auto fb = server.addFunctionBlock("mockfb1", fbConfig);
    fb.setPropertyValue("MockString", "Saved");
    fb.getInputPorts()[0].connect(deviceSignal);

    const auto config = instance.saveConfiguration();
    server.setPropertyValue("ServerString", "Changed");
    server.removeFunctionBlock(fb);
    ASSERT_EQ(server.getFunctionBlocks().getCount(), 0u);

    instance.loadConfiguration(config);

    ASSERT_EQ(server.getPropertyValue("ServerString"), "Saved");
    ASSERT_EQ(server.getFunctionBlocks().getCount(), 1u);
    const auto restored = server.getFunctionBlocks()[0];
    ASSERT_EQ(restored.getLocalId(), "customFb");
    ASSERT_EQ(restored.getPropertyValue("MockString"), "Saved");
    ASSERT_EQ(restored.getInputPorts()[0].getSignal(), deviceSignal);
}

TEST_F(InstanceTest, LoadDoesNotAddMissingServers)
{
    auto instance = test_helpers::setupInstance();
    instance.addServer("MockServer", nullptr).addFunctionBlock("mockfb1");
    const auto config = instance.saveConfiguration();

    auto instance2 = test_helpers::setupInstance();
    instance2.loadConfiguration(config);

    ASSERT_EQ(instance2.getServers().getCount(), 0u);
}

TEST_F(InstanceTest, RemoveServer)
{
    auto instance = test_helpers::setupInstance();
    auto server = instance.addServer("MockServer", nullptr);
    assert(instance.getServers().getCount() == 1u);

    ASSERT_NO_THROW(instance.removeServer(server));
    ASSERT_EQ(instance.getServers().getCount(), 0u);
}

// IPropertyObject

TEST_F(InstanceTest, GetSetProperty)
{
    auto instance = test_helpers::setupInstance();
    auto rootDevice = instance.getRootDevice();

    auto info = PropertyBuilder("test").setValueType(ctInt).setDefaultValue(1).build();
    instance.addProperty(info);

    ASSERT_EQ(rootDevice.getPropertyValue("test"), 1);
    instance.setPropertyValue("test", 2);
    ASSERT_EQ(rootDevice.getPropertyValue("test"), 2);

    rootDevice.setPropertyValue("test", 10);
    ASSERT_EQ(instance.getPropertyValue("test"), 10);
}

TEST_F(InstanceTest, Serialize)
{
    auto instance = test_helpers::setupInstance();
    auto availableDevices = instance.getAvailableDevices();
    ASSERT_EQ(availableDevices.getCount(), 2u);

    for (const auto& deviceInfo : availableDevices)
        if (deviceInfo.getConnectionString() != "daq.root://default_client")
            instance.addDevice(deviceInfo.getConnectionString());

    auto serializer = JsonSerializer(True);

    instance.serialize(serializer);

    auto str = serializer.getOutput();
    ASSERT_GT(str.getLength(), 0u); // Ensure that the configuration is not empty
}

TEST_F(InstanceTest, InstanceBuilderSetGet)
{
    const auto logger = Logger();
    const auto scheduler = Scheduler(logger);
    const auto moduleManager = ModuleManager("./modulePath1");
    const auto defaultRootDeviceInfo = DeviceInfo("daqref://device0");
    const auto authenticationProvider = AuthenticationProvider();
    const auto credentialProvider = CmdLineCredentialProvider();

    const auto instanceBuilder = InstanceBuilder()
                                .setLogger(logger)
                                .setGlobalLogLevel(LogLevel::Debug)
                                .setComponentLogLevel("component1", LogLevel::Critical)
                                .setSinkLogLevel(StdOutLoggerSink(), LogLevel::Warn)
                                .setModulePath("./modulePath2")
                                .setModuleManager(moduleManager)
                                .setSchedulerWorkerNum(1)
                                .setScheduler(scheduler)
                                .setDefaultRootDeviceLocalId("OpenDAQClient")
                                .setRootDevice("test")
                                .setDefaultRootDeviceInfo(defaultRootDeviceInfo)
                                .setAuthenticationProvider(authenticationProvider)
                                .setCredentialProvider(credentialProvider);

    ASSERT_EQ(instanceBuilder.getLogger(), logger);
    ASSERT_EQ(instanceBuilder.getGlobalLogLevel(), LogLevel::Debug);

    auto components = instanceBuilder.getComponentsLogLevel();
    ASSERT_EQ(components.getCount(), 1u);
    ASSERT_EQ(components["component1"], LogLevel::Critical);

    auto sinks = instanceBuilder.getLoggerSinks();
    ASSERT_EQ(sinks.getCount(), 1u);
    ASSERT_EQ(sinks[0].getLevel(), LogLevel::Warn);

    ASSERT_EQ(instanceBuilder.getModulePath(), "./modulePath2");
    ASSERT_EQ(instanceBuilder.getModuleManager(), moduleManager);
    ASSERT_EQ(instanceBuilder.getSchedulerWorkerNum(), 1u);
    ASSERT_EQ(instanceBuilder.getScheduler(), scheduler);
    ASSERT_EQ(instanceBuilder.getDefaultRootDeviceLocalId(), "OpenDAQClient");
    ASSERT_EQ(instanceBuilder.getRootDevice(), "test");
    ASSERT_EQ(instanceBuilder.getDefaultRootDeviceInfo(), defaultRootDeviceInfo);
    ASSERT_EQ(instanceBuilder.getAuthenticationProvider(), authenticationProvider);
    ASSERT_EQ(instanceBuilder.getCredentialProvider(), credentialProvider);
}

TEST_F(InstanceTest, InstanceBuilderCredentialProviderConflictsWithCustomModuleManager)
{
    const auto moduleManager = ModuleManager("[[none]]");
    const auto credentialProvider = CmdLineCredentialProvider();

    const auto instanceBuilder = InstanceBuilder().setModuleManager(moduleManager).setCredentialProvider(credentialProvider);

    ASSERT_THROW(instanceBuilder.build(), AlreadyExistsException);
}

TEST_F(InstanceTest, InstanceBuilderCredentialProviderAppliesWithoutCustomModuleManager)
{
    const auto credentialProvider = CmdLineCredentialProvider();

    ASSERT_NO_THROW(InstanceBuilder().setCredentialProvider(credentialProvider).build());
}

TEST_F(InstanceTest, InstanceBuilderAcceptsCustomModuleManagerWithItsOwnCredentialProvider)
{
    // A custom module manager gets the credential provider directly
    const auto moduleManager = ModuleManagerWithCredentialProvider("[[none]]", CmdLineCredentialProvider());

    ASSERT_NO_THROW(InstanceBuilder().setModuleManager(moduleManager).build());
}

TEST_F(InstanceTest, InstanceBuilderSetContext)
{
    const auto logger = Logger();
    const auto moduleManager = ModuleManager("[[none]]");
    const auto typeManager = TypeManager();
    const auto authenticationProvider = AuthenticationProvider();
    const auto context = Context(nullptr, logger, typeManager, moduleManager, authenticationProvider);

    const ModulePtr deviceModule(MockDeviceModule_Create(context));
    moduleManager.addModule(deviceModule);

    auto instanceNoContext = InstanceBuilder().build();
    ASSERT_NE(instanceNoContext.getContext(), context);

    auto instance = InstanceBuilder().setContext(context).build();
    ASSERT_EQ(instance.getContext(), context);
    ASSERT_EQ(instance.getContext().getTypeManager(), typeManager);
    ASSERT_EQ(instance.getContext().getLogger(), logger);
    ASSERT_EQ(instance.getContext().getScheduler(), context.getScheduler());
    ASSERT_EQ(instance.getContext().getAuthenticationProvider(), authenticationProvider);
    ASSERT_NO_THROW(instance.addDevice("daqmock://phys_device"));
}

TEST_F(InstanceTest, InstanceBuilderRootDeviceConfig)
{
    auto config = PropertyObject();
    config.addProperty(StringProperty("message", "Hello from config."));

    const auto moduleManager = ModuleManager("[[none]]");
    const auto context = Context(nullptr, Logger(), TypeManager(), moduleManager, nullptr);

    const ModulePtr deviceModule(MockDeviceModule_Create(context));
    moduleManager.addModule(deviceModule);

    auto instance = InstanceBuilder().setContext(context).setRootDevice("daqmock://phys_device", config).build();

    auto rootDevice = instance.getRootDevice();
    ASSERT_TRUE(rootDevice.hasProperty("message"));
    ASSERT_EQ(rootDevice.getPropertyValue("message"), config.getPropertyValue("message"));
}

TEST_F(InstanceTest, InstanceCreateFactory)
{
    const auto logger = Logger();
    const auto scheduler = Scheduler(logger, 2);
    const auto moduleManager = ModuleManager("");
    const auto authenticationProvider = AuthenticationProvider();
    const auto defaultRootDeviceInfo = DeviceInfo("daqref://device0");

    auto instance = InstanceBuilder()
                        .setLogger(logger)
                        .setGlobalLogLevel(LogLevel::Debug)
                        .setModuleManager(moduleManager)
                        .setScheduler(scheduler)
                        .setDefaultRootDeviceLocalId("OpenDAQClient")
                        .setDefaultRootDeviceInfo(defaultRootDeviceInfo)
                        .setSchedulerWorkerNum(1)
                        .setAuthenticationProvider(authenticationProvider)
                        .build();

    ASSERT_EQ(instance.getContext().getLogger(), logger);
    ASSERT_EQ(instance.getContext().getLogger().getLevel(), LogLevel::Debug);
    ASSERT_EQ(instance.getContext().getScheduler(), scheduler);
    ASSERT_EQ(instance.getContext().getScheduler().isMultiThreaded(), true);
    ASSERT_EQ(instance.getContext().getModuleManager(), moduleManager);
    ASSERT_EQ(instance.getContext().getAuthenticationProvider(), authenticationProvider);
    ASSERT_EQ(instance.getRootDevice().getName(), String("OpenDAQClient"));

    ASSERT_EQ(instance.getInfo(), defaultRootDeviceInfo);
}

TEST_F(InstanceTest, InstanceBuilderGetDefault)
{
    const auto instanceBuilder = InstanceBuilder()
                                     .setGlobalLogLevel(LogLevel::Debug)
                                     .setComponentLogLevel("Instance", LogLevel::Error)
                                     .addLoggerSink(StdOutLoggerSink())
                                     .setSchedulerWorkerNum(1);

    ASSERT_EQ(instanceBuilder.getLogger().assigned(), false);
    ASSERT_EQ(instanceBuilder.getScheduler().assigned(), false);
    ASSERT_EQ(instanceBuilder.getModuleManager().assigned(), false);

    const auto instance = instanceBuilder.build();

    // check logger
    auto logger = instance.getContext().getLogger();
    ASSERT_EQ(logger.assigned(), true);
    ASSERT_EQ(logger.getLevel(), LogLevel::Debug);
    const auto loggerComponent = logger.getComponent("Instance");
    ASSERT_EQ(loggerComponent.getLevel(), LogLevel::Error);

    // check scheduler
    auto scheduler = instance.getContext().getScheduler();
    ASSERT_EQ(scheduler.assigned(), true);
    ASSERT_EQ(scheduler.isMultiThreaded(), false);

    // check moduleManager
    ModuleManagerPtr moduleManager = instance.getContext().getModuleManager();
    ASSERT_EQ(moduleManager.assigned(), true);

    // We cannot add modules in the instance builder as the context is not yet created
    const ModulePtr deviceModule(MockDeviceModule_Create(instance.getContext()));
    moduleManager.addModule(deviceModule);

    instance.setRootDevice("daqmock://phys_device");
    ASSERT_TRUE(instance.getRootDevice().assigned());
    ASSERT_EQ(instance.getRootDevice().getName(), "MockPhysicalDevice");
}

TEST_F(InstanceTest, SaveLoadRestoreDevice)
{
    std::map<std::string, std::string> devicesNames;
    auto instance = SetupInstanceWithAdapterDevice("localIntanceId");
    devicesNames.emplace(instance.addDevice("daqmock://phys_device").getName(), "daqmock://phys_device");
    devicesNames.emplace(instance.addDevice(AdapterDevice).getName(), AdapterDevice);

    auto config = instance.saveConfiguration();

    auto instance2 = SetupInstanceWithAdapterDevice("localIntanceId");
    instance2.addDevice("daqmock://phys_device");
    instance2.addDevice(AdapterDevice);
    instance2.loadConfiguration(config);

    ASSERT_EQ(instance2.getDevices().getCount(), devicesNames.size());
    for (const auto& device : instance2.getDevices())
    {
        ASSERT_TRUE(devicesNames.find(device.getName()) != devicesNames.end());
        ASSERT_EQ(devicesNames[device.getName()], device.getInfo().getConnectionString());
    }
}

TEST_F(InstanceTest, LoadLegacySetupIgnoresUserLock)
{
    auto instance = test_helpers::setupInstance("localIntanceId");
    instance.addDevice("daqmock://phys_device");
    const auto setup = instance.saveConfiguration().toStdString();

    // Setups saved by older versions carry a "UserLock" entry in the root device object
    const auto rootDeviceBodyPos = setup.find('{', setup.find('{', setup.find("\"rootDevice\"")) + 1) + 1;
    const auto head = setup.substr(0, rootDeviceBodyPos);
    const auto tail = setup.substr(rootDeviceBodyPos);
    auto lockedSetup = head + R"("UserLock":{"__type":"UserLock","locked":true},)" + tail;
    auto unlockedSetup = head + R"("UserLock":{"__type":"UserLock","locked":false},)" + tail;

    auto unlockedInstance = test_helpers::setupInstance("localIntanceId");
    unlockedInstance.loadConfiguration(lockedSetup);
    ASSERT_FALSE(unlockedInstance.isLocked());
    ASSERT_EQ(unlockedInstance.getDevices().getCount(), 1u);

    auto lockedInstance = test_helpers::setupInstance("localIntanceId");
    lockedInstance.lock();
    lockedInstance.loadConfiguration(unlockedSetup);
    ASSERT_TRUE(lockedInstance.isLocked());
    ASSERT_EQ(lockedInstance.getDevices().getCount(), 1u);
}

TEST_F(InstanceTest, SaveLoadLocked)
{
    std::map<std::string, std::string> devicesNames;
    auto instance = SetupInstanceWithAdapterDevice("localIntanceId");
    devicesNames.emplace(instance.addDevice("daqmock://phys_device").getName(), "daqmock://phys_device");
    devicesNames.emplace(instance.addDevice(AdapterDevice).getName(), AdapterDevice);

    instance.lock();

    auto config = instance.saveConfiguration();
    auto instance2 = SetupInstanceWithAdapterDevice("localIntanceId");
    instance2.loadConfiguration(config);

    ASSERT_FALSE(instance2.isLocked());
    ASSERT_EQ(instance2.getDevices().getCount(), devicesNames.size());

    for (const auto& device : instance2.getDevices())
    {
        ASSERT_FALSE(device.isLocked());
        ASSERT_TRUE(devicesNames.find(device.getName()) != devicesNames.end());
        ASSERT_EQ(devicesNames[device.getName()], device.getInfo().getConnectionString());
    }
}

TEST_F(InstanceTest, SaveLoadRestoreDeviceDifferentIds)
{
    std::map<std::string, std::string> devicesNames;
    auto instance = SetupInstanceWithAdapterDevice("localIntanceId");
    devicesNames.emplace(instance.addDevice("daqmock://phys_device").getName(), "daqmock://phys_device");
    devicesNames.emplace(instance.addDevice(AdapterDevice).getName(), AdapterDevice);

    auto config = instance.saveConfiguration();

    auto instance2 = SetupInstanceWithAdapterDevice("localIntanceId2");
    instance2.loadConfiguration(config);

    ASSERT_EQ(instance2.getDevices().getCount(), devicesNames.size());
    for (const auto& device : instance2.getDevices())
    {
        ASSERT_TRUE(devicesNames.find(device.getName()) != devicesNames.end());
        ASSERT_EQ(devicesNames[device.getName()], device.getInfo().getConnectionString());
        devicesNames.erase(device.getName());
    }
}

TEST_F(InstanceTest, SaveLoadFunctionsOrdered)
{
    StringPtr config;
    {
        auto instance = test_helpers::setupInstance("localIntanceId");

        auto fb1 = instance.addFunctionBlock("mock_fb_uid");
        auto fb2 = instance.addFunctionBlock("mock_fb_uid");
        fb2.getInputPorts()[0].connect(fb1.getSignals()[0]);

        config = instance.saveConfiguration();
    }

    auto instance2 = test_helpers::setupInstance("localIntanceId");
    instance2.loadConfiguration(config);

    auto restoredFbs = instance2.getFunctionBlocks();
    ASSERT_EQ(restoredFbs.getCount(), 2u);

    FunctionBlockPtr restoredFb2;
    for (const auto & fb : restoredFbs)
    {
        if (fb.getLocalId() == "mock_fb_uid_2")
        {
            restoredFb2 = fb;
            break;
        }
    }
    ASSERT_EQ(restoredFb2.getLocalId(), "mock_fb_uid_2");
    auto inputSignal = restoredFb2.getInputPorts()[0].getSignal();
    ASSERT_TRUE(inputSignal.assigned());
    ASSERT_EQ(inputSignal.getGlobalId(), "/localIntanceId/FB/mock_fb_uid_1/Sig/UniqueId_1");
}

/* This is no longer valid as circular dependencies are not allowed at connect time
TEST_F(InstanceTest, SaveLoadFunctionsCircleDependcies)
{
    StringPtr config;
    auto connections = Dict<IString, IString>();
    {
        auto instance = test_helpers::setupInstance("localIntanceId");

        auto fb1 = instance.addFunctionBlock("mock_fb_uid");
        auto fb2 = instance.addFunctionBlock("mock_fb_uid");
        auto fb3 = instance.addFunctionBlock("mock_fb_uid");
        fb2.getInputPorts()[0].connect(fb1.getSignals()[0]);
        fb3.getInputPorts()[0].connect(fb2.getSignals()[0]);
        fb1.getInputPorts()[0].connect(fb3.getSignals()[0]);

        connections.set(fb1.getGlobalId(), fb1.getInputPorts()[0].getSignal().getGlobalId());
        connections.set(fb2.getGlobalId(), fb2.getInputPorts()[0].getSignal().getGlobalId());
        connections.set(fb3.getGlobalId(), fb3.getInputPorts()[0].getSignal().getGlobalId());

        config = instance.saveConfiguration();
    }

    auto instance2 = test_helpers::setupInstance("localIntanceId");
    instance2.loadConfiguration(config);

    auto restoredFbs = instance2.getFunctionBlocks();
    ASSERT_EQ(restoredFbs.getCount(), 3u);
    // yes, we are still attemping to restore all connections
    for (const auto & fb : restoredFbs)
    {
        ASSERT_TRUE(connections.hasKey(fb.getGlobalId()));
        ASSERT_EQ(connections.get(fb.getGlobalId()), fb.getInputPorts()[0].getSignal().getGlobalId());
    }
}*/

TEST_F(InstanceTest, SaveLoadFunctionsOrderedDifferentIds)
{
    StringPtr config;
    {
        auto instance = test_helpers::setupInstance("localIntanceId");

        auto fb1 = instance.addFunctionBlock("mock_fb_uid");
        auto fb2 = instance.addFunctionBlock("mock_fb_uid");
        fb2.getInputPorts()[0].connect(fb1.getSignals()[0]);

        config = instance.saveConfiguration();
    }

    auto instance2 = test_helpers::setupInstance("localIntanceId2");
    instance2.loadConfiguration(config);

    auto restoredFbs = instance2.getFunctionBlocks();
    ASSERT_EQ(restoredFbs.getCount(), 2u);
    FunctionBlockPtr restoredFb2;
    for (const auto & fb : restoredFbs)
    {
        if (fb.getLocalId() == "mock_fb_uid_2")
        {
            restoredFb2 = fb;
            break;
        }
    }
    auto inputSignal = restoredFb2.getInputPorts()[0].getSignal();
    ASSERT_TRUE(!inputSignal.assigned());
    // ASSERT_EQ(inputSignal.getGlobalId(), "/localIntanceId2/FB/mock_fb_uid_1/Sig/UniqueId_1");
}

TEST_F(InstanceTest, SaveLoadFunctionsUnordered)
{
    StringPtr config;
    {
        auto instance = test_helpers::setupInstance("localIntanceId");

        auto fb1 = instance.addFunctionBlock("mock_fb_uid");
        auto fb2 = instance.addFunctionBlock("mock_fb_uid");
        fb1.getInputPorts()[0].connect(fb2.getSignals()[0]);

        config = instance.saveConfiguration();
    }

    auto instance2 = test_helpers::setupInstance("localIntanceId");
    instance2.loadConfiguration(config);

    config = instance2.saveConfiguration();

    auto restoredFbs = instance2.getFunctionBlocks();
    ASSERT_EQ(restoredFbs.getCount(), 2u);
    FunctionBlockPtr restoredFb1;
    for (const auto & fb : restoredFbs)
    {
        if (fb.getLocalId() == "mock_fb_uid_1")
        {
            restoredFb1 = fb;
            break;
        }
    }
    ASSERT_EQ(restoredFb1.getLocalId(), "mock_fb_uid_1");
    auto inputSignal = restoredFb1.getInputPorts()[0].getSignal();
    ASSERT_TRUE(inputSignal.assigned());
    ASSERT_EQ(inputSignal.getGlobalId(), "/localIntanceId/FB/mock_fb_uid_2/Sig/UniqueId_1");
}

/* This is no longer valid as circular dependencies are not allowed at connect time
TEST_F(InstanceTest, SaveLoadFunctionConnectingDynamicPorts)
{
    auto connections = Dict<IString, IString>();
    StringPtr config;
    {
        auto instance = test_helpers::setupInstance("localIntanceId");
        auto fb1 = instance.addFunctionBlock("mock_fb_uid");
        auto fb2 = instance.addFunctionBlock("mock_fb_dynamic_output_ports_uid");
        auto fb3 = instance.addFunctionBlock("mock_fb_dynamic_input_ports_uid");
        auto fb4 = instance.addFunctionBlock("mock_fb_uid");
        
        fb4.getInputPorts()[0].connect(fb1.getSignals()[0]);
        fb3.getInputPorts()[0].connect(fb4.getSignals()[0]);
        fb2.getInputPorts()[0].connect(fb3.getSignals()[0]);
        fb1.getInputPorts()[0].connect(fb2.getSignals()[0]);
       
        connections.set(fb1.getGlobalId(), fb1.getInputPorts()[0].getSignal().getGlobalId());
        connections.set(fb2.getGlobalId(), fb2.getInputPorts()[0].getSignal().getGlobalId());
        connections.set(fb3.getGlobalId(), fb3.getInputPorts()[0].getSignal().getGlobalId());
        connections.set(fb4.getGlobalId(), fb4.getInputPorts()[0].getSignal().getGlobalId());

        config = instance.saveConfiguration();
    }

    auto instance2 = test_helpers::setupInstance("localIntanceId");
    instance2.loadConfiguration(config);

    auto restoredFbs = instance2.getFunctionBlocks();
    ASSERT_EQ(restoredFbs.getCount(), 4u);

    for (const auto & fb : restoredFbs)
    {
        ASSERT_TRUE(connections.hasKey(fb.getGlobalId()));
        ASSERT_EQ(connections.get(fb.getGlobalId()), fb.getInputPorts()[0].getSignal().getGlobalId());
    }
    
}*/

TEST_F(InstanceTest, SaveLoadFunctionConnectingSignalFromDev)
{
    StringPtr config;
    StringPtr signalId;
    {
        auto instance = test_helpers::setupInstance("localIntanceId");
        auto fb = instance.addFunctionBlock("mock_fb_uid");
        auto dev = instance.addDevice("daqmock://phys_device");
        auto sig = dev.getSignalsRecursive()[0];
        signalId = sig.getGlobalId();
        fb.getInputPorts()[0].connect(sig);

        config = instance.saveConfiguration();
    }

    auto instance2 = test_helpers::setupInstance("localIntanceId");
    instance2.loadConfiguration(config);

    auto restoredDevs = instance2.getDevices();
    ASSERT_EQ(restoredDevs.getCount(), 1u);
    auto restoredDev = restoredDevs[0];

    auto restoredFbs = instance2.getFunctionBlocks();
    ASSERT_EQ(restoredFbs.getCount(), 1u);
    auto restoredFb = restoredFbs[0];

    auto restoredSig = restoredFb.getInputPorts()[0].getSignal();
    ASSERT_TRUE(restoredSig.assigned());
    ASSERT_EQ(restoredSig.getGlobalId(), signalId);
}

TEST_F(InstanceTest, SaveLoadFunctionNeastedFb)
{
    StringPtr config;
    {
        auto instance = test_helpers::setupInstance("localIntanceId");
        auto fb = instance.addFunctionBlock("mock_fb_uid");
        fb.addFunctionBlock("NestedFBId");
        fb.addFunctionBlock("NestedFBId");
        ASSERT_EQ(fb.getFunctionBlocks().getCount(), 3u);

        config = instance.saveConfiguration();
    }

    auto instance2 = test_helpers::setupInstance("localIntanceId2");
    instance2.loadConfiguration(config);

    auto restoredFbs = instance2.getFunctionBlocks();
    ASSERT_EQ(restoredFbs.getCount(), 1u);
    auto restoredFb = restoredFbs[0];

    auto nestedFbs = restoredFb.getFunctionBlocks();
    ASSERT_EQ(nestedFbs.getCount(), 3u);
}

TEST_F(InstanceTest, SaveLoadFunctionNeastedFb2)
{
    StringPtr config;
    {
        auto instance = test_helpers::setupInstance("localIntanceId");
        auto fb = instance.addFunctionBlock("mock_fb_uid");
        fb.addFunctionBlock("NestedFBId");
        fb.addFunctionBlock("NestedFBId");
        ASSERT_EQ(fb.getFunctionBlocks().getCount(), 3u);

        config = instance.saveConfiguration();
    }

    auto instance2 = test_helpers::setupInstance("localIntanceId2");
    auto fb = instance2.addFunctionBlock("mock_fb_uid");
    fb.addFunctionBlock("NestedFBId");
    instance2.loadConfiguration(config);

    auto restoredFbs = instance2.getFunctionBlocks();
    ASSERT_EQ(restoredFbs.getCount(), 1u);
    auto restoredFb = restoredFbs[0];

    auto nestedFbs = restoredFb.getFunctionBlocks();
    ASSERT_EQ(nestedFbs.getCount(), 3u);
}

TEST_F(InstanceTest, SaveLoadFunctionNeastedFb3)
{
    StringPtr config;
    {
        auto instance = test_helpers::setupInstance("localIntanceId");
        auto fb = instance.addFunctionBlock("mock_fb_uid");
        fb.addFunctionBlock("NestedFBId");
        fb.addFunctionBlock("NestedFBId");
        ASSERT_EQ(fb.getFunctionBlocks().getCount(), 3u);

        config = instance.saveConfiguration();
    }

    auto instance2 = test_helpers::setupInstance("localIntanceId2");
    auto fb = instance2.addFunctionBlock("mock_fb_uid");
    fb.addFunctionBlock("NestedFBId");
    fb.addFunctionBlock("NestedFBId");
    instance2.loadConfiguration(config);

    auto restoredFbs = instance2.getFunctionBlocks();
    ASSERT_EQ(restoredFbs.getCount(), 1u);
    auto restoredFb = restoredFbs[0];

    auto nestedFbs = restoredFb.getFunctionBlocks();
    ASSERT_EQ(nestedFbs.getCount(), 3u);
}

TEST_F(InstanceTest, SaveLoadFunctionsBlocksWhichAreNotInConfigurationShouldBeRemoved)
{
    StringPtr config;
    auto instance = test_helpers::setupInstance("localIntanceId");
    {
        const auto fb = instance.addFunctionBlock("mock_fb_uid");
        fb.addFunctionBlock("NestedFBId");
        ASSERT_EQ(fb.getFunctionBlocks().getCount(), 2u);

        config = instance.saveConfiguration();

        // adding the nested function blocks after saving the configuration, they should be removed when loading the configuration
        fb.addFunctionBlock("NestedFBId");
        fb.addFunctionBlock("NestedFBId");

        ASSERT_EQ(fb.getFunctionBlocks().getCount(), 4u);

        // and lets add another not nested function block
        instance.addFunctionBlock("mock_fb_uid");
        ASSERT_EQ(instance.getFunctionBlocks().getCount(), 2u);
    }

    instance.loadConfiguration(config);

    // we should see only one mock_fb_uid with two nestead function blocks (the configuration which was saved)

    auto restoredFbs = instance.getFunctionBlocks();
    ASSERT_EQ(restoredFbs.getCount(), 1u);
    auto restoredFb = restoredFbs[0];

    auto nestedFbs = restoredFb.getFunctionBlocks();
    ASSERT_EQ(nestedFbs.getCount(), 2u);
}

TEST_F(InstanceTest, SaveLoadDeviceConfigOld)
{
    StringPtr config;
    {
        auto instance = test_helpers::setupInstance();

        auto deviceConfig = OPENDAQ_SUPPRESS_DEPRECATED(instance.createDefaultAddDeviceConfig());
        PropertyObjectPtr general = deviceConfig.getPropertyValue("General");
        general.setPropertyValue("PrimaryAddressType", "IPv6");

        instance.addDevice("daqmock://phys_device", deviceConfig);
        config = instance.saveConfiguration();
    }

    auto instance2 = test_helpers::setupInstance();
    instance2.loadConfiguration(config);

    const auto deviceConfig = instance2.getDevices()[0].getAddDeviceConfig();
    ASSERT_TRUE(deviceConfig.assigned());
    ASSERT_EQ(deviceConfig.getPrimaryAddressType(), AddressType::IPv6);
}

TEST_F(InstanceTest, SaveLoadDeviceConfig)
{
    StringPtr config;
    {
        auto instance = test_helpers::setupInstance();

        auto deviceConfig = instance.createAddDeviceConfig(DeviceInfo("daqmock://phys_device"));
        deviceConfig.setPrimaryAddressType(AddressType::IPv6);

        instance.addDevice("", deviceConfig);
        config = instance.saveConfiguration();
    }

    auto instance2 = test_helpers::setupInstance();
    instance2.loadConfiguration(config);

    const auto deviceConfig = instance2.getDevices()[0].getAddDeviceConfig();
    ASSERT_TRUE(deviceConfig.assigned());
    ASSERT_EQ(deviceConfig.getPrimaryAddressType(), AddressType::IPv6);
}

static ListPtr<IPropertyObject> LoadRemovedAdapterChild(const AddDeviceConfigPtr& savedConfig)
{
    const auto instance = SetupInstanceWithAdapterDevice();
    instance.getModuleManager().addModule(
        createWithImplementation<IModule, KindDeviceModuleT<LoadingDevice>>(instance.getContext(), "daqloader", DeviceKind::Adapter));
    const auto loader = instance.addDevice("daqloader://loader");
    const auto child = loader.addDevice(AdapterDevice);
    child.asPtr<IComponentPrivate>().setComponentConfig(savedConfig);
    const auto setup = instance.saveConfiguration();

    loader.removeDevice(child);
    auto addedConfigs = dynamic_cast<LoadingDevice*>(loader.getObject())->addedConfigs;
    addedConfigs.clear();
    instance.loadConfiguration(setup);
    return addedConfigs;
}

TEST_F(InstanceTest, LoadBindsSavedAddDeviceConfig)
{
    const auto savedConfig = AddDeviceConfig(KindDeviceModule::createType("daqadapter", DeviceKind::Adapter), nullptr, True);
    savedConfig.setPrimaryAddressType(AddressType::IPv6);
    savedConfig.setScanOnAdd(False);

    const auto addedConfigs = LoadRemovedAdapterChild(savedConfig);

    ASSERT_EQ(addedConfigs.getCount(), 1u);
    const AddDeviceConfigPtr loadedConfig = addedConfigs[0];
    ASSERT_EQ(loadedConfig.getDeviceType().getId(), "daqadapter");
    ASSERT_EQ(loadedConfig.getPrimaryAddressType(), AddressType::IPv6);
    ASSERT_FALSE(loadedConfig.getScanOnAdd());
}

TEST_F(InstanceTest, LoadSkipsSavedAddDeviceConfigOfUnloadedType)
{
    const auto unloadedType = KindDeviceModule::createType("daqunloaded", DeviceKind::Adapter);

    ASSERT_EQ(LoadRemovedAdapterChild(AddDeviceConfig(unloadedType, nullptr, False)).getCount(), 0u);
}

class SerialNumberDevice final : public KindDevice
{
public:
    using KindDevice::KindDevice;

    DeviceInfoPtr onGetInfo() override
    {
        const DeviceInfoConfigPtr info = KindDevice::onGetInfo();
        info.setManufacturer("openDAQ");
        info.setSerialNumber("reload");
        return info;
    }
};

// Discovers a server with the given transport options, unless they are null. Records the option it is asked to connect over.
class TransportServerModule final : public Module
{
public:
    TransportServerModule(const ContextPtr& ctx, const DictPtr<IString, ITransportOption>& serverOptions)
        : Module("Transport server", VersionInfo(1, 0, 0), ctx, "TransportServer")
        , serverOptions(serverOptions)
        , deviceType(
              DeviceTypeBuilder()
                  .setId("wssdev")
                  .setName("wssdev")
                  .setConnectionStringPrefix("wssdev")
                  .setDeviceKind(DeviceKind::Adapter)
                  .setAvailableTransportOptions(TransportOptionsById({TestTransportOption("ws", 7420), TestTransportOption("wss", 7422)}))
                  .build())
    {
    }

    ListPtr<IDeviceInfo> onGetAvailableDevices() override
    {
        if (!serverOptions.assigned())
            return List<IDeviceInfo>();

        const auto info = DeviceInfo("wssdev://host");
        info.setManufacturer("openDAQ");
        info.setSerialNumber("reload");
        info.asPtr<IDeviceInfoInternal>().addServerCapability(ServerCapability("wssdev", "wssdev", ProtocolType::Configuration)
                                                                  .setPrefix("wssdev")
                                                                  .setConnectionString("wssdev://host")
                                                                  .setAvailableTransportOptions(serverOptions));
        return List<IDeviceInfo>(info);
    }

    DictPtr<IString, IDeviceType> onGetAvailableDeviceTypes() override
    {
        return Dict<IString, IDeviceType>({{"wssdev", deviceType}});
    }

    DevicePtr onCreateDevice2(const ComponentPtr& parent, const ConnectionParamsPtr& params) override
    {
        lastTransportOption = params.getTransportOption();
        return createWithImplementation<IDevice, SerialNumberDevice>(
            context, parent, "wssdevice", deviceType, params.getConnectionString());
    }

    TransportOptionPtr lastTransportOption;

private:
    DictPtr<IString, ITransportOption> serverOptions;
    DeviceTypePtr deviceType;
};

TEST_F(InstanceTest, SaveLoadDeviceConnectedOverOtherThanFirstTransportOption)
{
    const auto addServer = [](const InstancePtr& instance, const DictPtr<IString, ITransportOption>& serverOptions)
    {
        const ModulePtr module = createWithImplementation<IModule, TransportServerModule>(instance.getContext(), serverOptions);
        instance.getModuleManager().addModule(module);
        return dynamic_cast<TransportServerModule*>(module.getObject());
    };
    const auto expectReloadsOverWss =
        [&addServer](const std::string& name, const StringPtr& setup, const DictPtr<IString, ITransportOption>& serverOptions, Int port)
    {
        const auto instance = test_helpers::setupInstance();
        const auto module = addServer(instance, serverOptions);
        instance.loadConfiguration(setup);

        ASSERT_TRUE(module->lastTransportOption.assigned()) << name;
        ASSERT_EQ(module->lastTransportOption.getId(), "wss") << name;
        ASSERT_EQ(module->lastTransportOption.getPort(), port) << name;
    };

    struct Row
    {
        std::string name;
        std::string connectionString;
        StringPtr explicitOption;
        DictPtr<IString, ITransportOption> serverOptions;
        DictPtr<IString, ITransportOption> movedServerOptions;
    };

    const std::vector<Row> rows = {
        {"explicit option",
         "daq://openDAQ_reload",
         "wss",
         TransportOptionsById({TestTransportOption("ws", 8420), TestTransportOption("wss", 8443)}),
         TransportOptionsById({TestTransportOption("ws", 9420), TestTransportOption("wss", 9443)})},
        {"only option of the server",
         "daq://openDAQ_reload",
         nullptr,
         TransportOptionsById({TestTransportOption("wss", 8443)}),
         TransportOptionsById({TestTransportOption("wss", 9443)})},
        // The connection string's port stays in the saved setup, so a moved server isn't followed
        {"connection string at the port of the second option",
         "wssdev://host:8443",
         nullptr,
         TransportOptionsById({TestTransportOption("ws", 8420), TestTransportOption("wss", 8443)}),
         nullptr},
    };

    for (const auto& row : rows)
    {
        const auto instance = test_helpers::setupInstance();
        addServer(instance, row.serverOptions);
        const auto config = instance.createAddDeviceConfig(DeviceInfo("wssdev://"));
        config.getTransportConfig().setTransportOption(row.explicitOption);
        const auto device = instance.addDevice(row.connectionString, config);
        const auto setup = instance.saveConfiguration();

        // The copy handed out keeps the option but no saved port, which belongs to this device
        const auto copy = device.getAddDeviceConfig().getTransportConfig();
        ASSERT_EQ(copy.getTransportOption().getId(), "wss") << row.name;
        ASSERT_EQ(copy.getPropertyValue("UsedTransportPort"), -1) << row.name;

        expectReloadsOverWss(row.name, setup, nullptr, 8443);
        if (row.movedServerOptions.assigned())
            expectReloadsOverWss(row.name, setup, row.movedServerOptions, 9443);
    }
}

TEST_F(InstanceTest, SaveLoadFunctionBlockConfig)
{
    StringPtr config;
    {
        auto instance = test_helpers::setupInstance();

        auto fbConfig = PropertyObject();
        fbConfig.addProperty(IntProperty("TestConfigInt", 100));
        fbConfig.addProperty(StringProperty("TestConfigString", "NewStringValue"));

        instance.addFunctionBlock("mock_fb_uid", fbConfig);
        config = instance.saveConfiguration();
    }

    auto instance2 = test_helpers::setupInstance();
    instance2.loadConfiguration(config);

    auto fbs = instance2.getFunctionBlocks();
    ASSERT_TRUE(fbs.getCount() == 1);
        
    auto fb = fbs[0];
    ASSERT_EQ(fb.getPropertyValue("TestConfigInt"), 100);
    ASSERT_EQ(fb.getPropertyValue("TestConfigString"), "NewStringValue");
}

TEST_F(InstanceTest, SaveLoadDeviceStruct)
{
    StringPtr config;
    StringPtr serverId;
    {
        auto instance = test_helpers::setupInstance();
        instance.addDevice("daqmock://phys_device");

        auto device = instance.getDevices()[0];
        StructPtr deviceStruct = device.getPropertyValue("DeviceStructure");
        deviceStruct = StructBuilder(deviceStruct).set("value1", 5e-7).build();
        device.setPropertyValue("DeviceStructure", deviceStruct);

        config = instance.saveConfiguration();
    }

    auto instance = test_helpers::setupInstance();
    instance.loadConfiguration(config);
    auto device = instance.getDevices()[0];
    StructPtr deviceStruct = device.getPropertyValue("DeviceStructure");
    ASSERT_EQ(deviceStruct.get("value1"), 5e-7);
    ASSERT_EQ(deviceStruct.get("value2"), 0.0);
}

TEST_F(InstanceTest, SaveLoadDeviceInfo)
{
    StringPtr config;
    {
        auto instance = test_helpers::setupInstance();
        auto device = instance.addDevice("daqmock://phys_device");
        auto deviceInfo = device.getInfo();
        deviceInfo.setPropertyValue("userName", "testUser");
        deviceInfo.setPropertyValue("location", "testLocation");
        deviceInfo.setPropertyValue("TestChangeableField", "testValue");
         deviceInfo.addProperty(StringProperty("CustomProperty", "defaultValue"));
        deviceInfo.setPropertyValue("CustomProperty", "newValue");

        config = instance.saveConfiguration();
    }

    auto instance2 = test_helpers::setupInstance();
    instance2.loadConfiguration(config);

    auto devices = instance2.getDevices();
    ASSERT_EQ(devices.getCount(), 1u);

    auto device = devices[0];
    auto deviceInfo = device.getInfo();
    ASSERT_EQ(deviceInfo.getPropertyValue("userName"), "testUser");
    ASSERT_EQ(deviceInfo.getPropertyValue("location"), "testLocation");
    ASSERT_EQ(deviceInfo.getPropertyValue("TestChangeableField"), "testValue");
    ASSERT_FALSE(deviceInfo.hasProperty("CustomProperty"));
}

TEST_F(InstanceTest, TestRemoved1)
{
    auto instance = SetupInstanceWithAdapterDevice();
    instance.addFunctionBlock("mock_fb_uid");
    instance.addDevice(AdapterDevice);
    instance.addDevice("daqmock://phys_device");

    const ListPtr<IComponent> components = instance.getItems(search::Recursive(search::Any()));

    const auto root = instance.getRootDevice();
    root.remove();

    Bool removed = false;
    root.asPtr<IRemovable>()->isRemoved(&removed);
    ASSERT_TRUE(removed);

    for (const auto& component : components)
    {
        component.asPtr<IRemovable>()->isRemoved(&removed);
        ASSERT_TRUE(removed);
    }
}

TEST_F(InstanceTest, TestRemoved2)
{
    auto instance = SetupInstanceWithAdapterDevice();
    instance.addFunctionBlock("mock_fb_uid");
    instance.addDevice(AdapterDevice);
    instance.addDevice("daqmock://phys_device");

    ListPtr<IComponent> components = instance.getItems(search::Recursive(search::Any()));
    components.pushBack(instance.getRootDevice());

    instance.release();

    Bool removed = false;
    for (const auto& component : components)
    {
        component.asPtr<IRemovable>()->isRemoved(&removed);
        ASSERT_TRUE(removed);
    }
}

class MockClientModule : public Module
{
public:

    MockClientModule(daq::ContextPtr ctx)
        : Module("Mock Client",
                 daq::VersionInfo(1, 0, 0),
                 std::move(ctx),
                 "MockClient")
    {
    }

    ListPtr<IDeviceInfo> onGetAvailableDevices() override
    {
        const auto info = DeviceInfo("false://mock_device");
        info.setManufacturer("openDAQ");
        info.setSerialNumber("mock_phys_ser");
        const auto cap = ServerCapability("mock", "mock", ProtocolType::ConfigurationAndStreaming);
        info.asPtr<IDeviceInfoInternal>().addServerCapability(cap);
        return List<IDeviceInfo>(info);
    }
};

TEST_F(InstanceTest, ModuleManagerGrouping)
{
    const auto instance = Instance("[[none]]");
    const ModuleManagerPtr moduleManager = instance.getContext().getModuleManager();
    moduleManager.addModule(createWithImplementation<IModule, MockClientModule>(instance.getContext()));
    moduleManager.addModule(MockDeviceModule_Create(instance.getContext()));

    const auto devs = instance.getAvailableDevices();
    ASSERT_EQ(devs.getCount(), 3u);

    for (const auto& dev : devs)
    {
        if (dev.getSerialNumber() == "mock_phys_ser")
        {
            if (dev.getServerCapabilities().getCount())
                ASSERT_EQ(dev.getConnectionString(), "daq://openDAQ_mock_phys_ser");
            else
                ASSERT_EQ(dev.getConnectionString(), "daqmock://phys_device");
        }
    }
}

TEST_F(InstanceTest, TestRemoveStaticDevice)
{
    auto instance = test_helpers::setupInstance();
    auto config = PropertyObject();
    config.addProperty(BoolProperty("IsStatic", true));
    auto dev = instance.addDevice("daqmock://phys_device", config);

    ASSERT_THROW(instance.removeDevice(dev), InvalidOperationException);
}

TEST_F(InstanceTest, TestRemoveStaticFb)
{
    
    auto instance = test_helpers::setupInstance();
    auto config = PropertyObject();
    config.addProperty(BoolProperty("IsStatic", true));
    auto fb = instance.addFunctionBlock("mock_fb_uid", config);

    ASSERT_THROW(instance.removeFunctionBlock(fb), InvalidOperationException);
}

TEST_F(InstanceTest, TestUpdateMissingStaticDevice)
{
    auto instance = test_helpers::setupInstance();
    auto setup = instance.saveConfiguration();

    auto config = PropertyObject();
    config.addProperty(BoolProperty("IsStatic", true));
    auto dev = instance.addDevice("daqmock://phys_device", config);

    instance.loadConfiguration(setup);

    ASSERT_FALSE(dev.isRemoved());
}

TEST_F(InstanceTest, TestUpdateMissingStaticFB)
{
    auto instance = test_helpers::setupInstance();
    auto setup = instance.saveConfiguration();
    
    auto config = PropertyObject();
    config.addProperty(BoolProperty("IsStatic", true));
    auto fb = instance.addFunctionBlock("mock_fb_uid", config);

    instance.loadConfiguration(setup);

    ASSERT_FALSE(fb.isRemoved());
}

TEST_F(InstanceTest, SetRootDeviceUpdatesContextRootDevice)
{
    auto instance = test_helpers::setupInstance();
    ASSERT_EQ(instance.getRootDevice(), instance.getContext().getRootDevice());
    
    instance.setRootDevice("daqmock://phys_device");
    ASSERT_EQ(instance.getRootDevice(), instance.getContext().getRootDevice());
}

// Removing the mock device stops its generator; otherwise ticks run on removed signals until it is destroyed
TEST_F(InstanceTest, ReleaseStopsMockDeviceGenerator)
{
    auto instance = Instance("[[none]]");
    instance.getModuleManager().addModule(MockDeviceModule_Create(instance.getContext()));
    instance.addDevice("daqmock://phys_device").setPropertyValue("GeneratePackets", 100);
    std::this_thread::sleep_for(std::chrono::milliseconds(250));

    const auto start = std::chrono::steady_clock::now();
    instance.release();
    const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start);
    EXPECT_LT(elapsed.count(), 5000);
}

END_NAMESPACE_OPENDAQ
