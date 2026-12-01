#include <gtest/gtest.h>
#include <coreobjects/authentication_provider_factory.h>
#include <coreobjects/user_factory.h>
#include <opendaq/component_exceptions.h>
#include <opendaq/device_ptr.h>
#include <opendaq/device_private_ptr.h>
#include <opendaq/device_impl.h>
#include <opendaq/context_factory.h>
#include <opendaq/device_info_factory.h>
#include <opendaq/io_folder_factory.h>
#include <opendaq/function_block_impl.h>
#include <opendaq/component_deserialize_context_factory.h>
#include <opendaq/channel_impl.h>
#include <opendaq/server_impl.h>
#include <opendaq/io_folder_impl.h>
#include <opendaq/gmock/function_block.h>
#include <opendaq/device_type_factory.h>
#include <opendaq/function_block_type_factory.h>
#include <opendaq/component_type_builder_factory.h>
#include <opendaq/component_type_private.h>
#include <opendaq/module_info_factory.h>
#include <coretypes/version_info_factory.h>
#include <coretypes/json_serializer_factory.h>
#include <coretypes/json_deserializer_factory.h>
#include <opendaq/module_manager_factory.h>
#include <opendaq/scheduler_factory.h>
#include <opendaq/mock/mock_streaming_factory.h>
#include <opendaq/device_network_config_ptr.h>
#include <opendaq/component_private_ptr.h>
#include <opendaq/synchronization_factory.h>
#include <opendaq/synchronization_private_ptr.h>
#include <opendaq/sync_interface_base_impl.h>
#include "testutils/testutils.h"

#include <atomic>
#include <string>
#include <vector>

using DeviceTest = testing::Test;


class TestDevice : public daq::Device
{
public:
    TestDevice(const daq::ContextPtr& ctx = daq::NullContext(), const daq::ComponentPtr& parent = nullptr, const daq::StringPtr& localId = "dev")
        : daq::Device(ctx, parent, localId)
    {
        auto parentFolder = this->addFolder("Folder1");
        this->addFolder("Folder2", parentFolder);
        this->addComponent("Component1");
    }

    daq::DeviceInfoPtr onGetInfo() override
    {
        auto deviceInfo = daq::DeviceInfoWithChanegableFields({"userName", "location"});
        deviceInfo.setConnectionString("conn");
        deviceInfo.setName("test");
        deviceInfo.setManufacturer("test");
        deviceInfo.setSerialNumber("test");
        deviceInfo.setLocation("test");
        deviceInfo.addProperty(daq::StringProperty("CustomChangeableField", "default value"));

        return deviceInfo;
    }

    std::set<daq::OperationModeType> onGetAvailableOperationModes() override
    {
        return {daq::OperationModeType::Idle, daq::OperationModeType::SafeOperation};
    }

    std::unordered_set<std::string> getDefaultComponents()
    {
        return this->defaultComponents;
    }
protected :
    void onSubmitNetworkConfiguration(const daq::StringPtr& ifaceName, const daq::PropertyObjectPtr& config) override {}
    daq::PropertyObjectPtr onRetrieveNetworkConfiguration(const daq::StringPtr& ifaceName) override
    {
        auto config = daq::PropertyObject();

        config.addProperty(daq::BoolProperty("dhcp4", daq::True));
        config.addProperty(daq::StringProperty("address4", ""));
        config.addProperty(daq::StringProperty("gateway4", ""));
        config.addProperty(daq::BoolProperty("dhcp6", daq::True));
        config.addProperty(daq::StringProperty("address6", ""));
        config.addProperty(daq::StringProperty("gateway6", ""));

        return config;
    }
    daq::Bool onGetNetworkConfigurationEnabled() override { return daq::True; }
    daq::ListPtr<daq::IString> onGetNetworkInterfaceNames() override { return daq::List<daq::IString>("eth0"); }
};

class MockSrvImpl final : public daq::Server
{
public:

    MockSrvImpl(const daq::ContextPtr& ctx, const daq::DevicePtr& rootDev)
        : daq::Server("MockServerId", nullptr, rootDev, ctx)
    {
        createAndAddSignal("sig_srv");
    }
};

class MockFbImpl final : public daq::FunctionBlock
{
public:
    MockFbImpl(const daq::ContextPtr& ctx, const daq::ComponentPtr& parent, const daq::StringPtr& localId)
        : daq::FunctionBlock(daq::FunctionBlockType("test_uid", "test_name", "test_description"), ctx, parent, localId)
    {
        createAndAddSignal("sig_fb");
        createAndAddInputPort("ip_fb", daq::PacketReadyNotification::None);
    }
};

class MockChannel final : public daq::Channel
{
public:
    MockChannel(const daq::ContextPtr& ctx, const daq::ComponentPtr& parent, const daq::StringPtr& localId)
        : daq::Channel(daq::FunctionBlockType("Ch", "", ""), ctx, parent, localId)
    {
        createAndAddSignal("sig_ch");
    }
};

class MockDevice final : public daq::Device
{
public:
    MockDevice(const daq::ContextPtr& ctx,
               const daq::ComponentPtr& parent,
               const daq::StringPtr& localId,
               bool addSubDevice = false)
        : daq::Device(ctx, parent, localId)
    {
        createAndAddSignal("sig_device");

        auto aiIoFolder = this->addIoFolder("AI", ioFolder);
        createAndAddChannel<MockChannel>(aiIoFolder, "Ch");

        const auto fb = daq::createWithImplementation<daq::IFunctionBlock, MockFbImpl>(ctx, this->functionBlocks, "fb");
        addNestedFunctionBlock(fb);

        const auto srv = daq::createWithImplementation<daq::IServer, MockSrvImpl>(ctx, this->template borrowPtr<daq::DevicePtr>());
        servers.addItem(srv);

        if (addSubDevice)
        {
            const auto device = daq::createWithImplementation<daq::IDevice, MockDevice>(ctx, devices, "subDev", false);
            this->addSubDevice(device);
        }
    }

    std::set<daq::OperationModeType> onGetAvailableOperationModes() override
    {
        return {daq::OperationModeType::Idle, daq::OperationModeType::Operation, daq::OperationModeType::SafeOperation};
    }

    daq::OperationModeType onGetDefaultOperationMode() override
    {
        return daq::OperationModeType::Idle;
    }

    void onOperationModeChanged(daq::OperationModeType modeType) override
    {
        bool active = modeType != daq::OperationModeType::Idle;
        for (const auto& signal : this->signals.getItems(daq::search::InterfaceId(daq::ISignal::Id)))
            signal.setActive(active);
    }
};


TEST_F(DeviceTest, DeviceInfoNameLocationSync)
{
    auto device = daq::createWithImplementation<daq::IDevice, TestDevice>();
    auto info = device.getInfo();

    ASSERT_EQ(info.getLocation(), "test");
    ASSERT_EQ(info.getName(), "dev");

    device.setPropertyValue("location", "new_loc");
    device.setName("new_name");

    ASSERT_EQ(info.getLocation(), "new_loc");
    ASSERT_EQ(info.getName(), "new_name");
}

TEST_F(DeviceTest, DeviceInfoForwardCallbacks)
{
    auto device = daq::createWithImplementation<daq::IDevice, TestDevice>();
    auto info = device.getInfo();

    daq::SizeT readCounter = 0;
    info.getOnPropertyValueRead("CustomChangeableField") += [&readCounter](daq::PropertyObjectPtr& obj, daq::PropertyValueEventArgsPtr& args)
    {
        readCounter++;
    };

    daq::SizeT writeCounter = 0;
    info.getOnPropertyValueWrite("CustomChangeableField") += [&writeCounter](daq::PropertyObjectPtr& obj, daq::PropertyValueEventArgsPtr& args)
    {
        writeCounter++;
    };

    ASSERT_EQ(info.getPropertyValue("CustomChangeableField"), "default value");
    ASSERT_EQ(writeCounter, 0u);

    info.setPropertyValue("CustomChangeableField", "new_value2");
    ASSERT_EQ(info.getPropertyValue("CustomChangeableField"), "new_value2");
    ASSERT_EQ(writeCounter, 1u);

    // we are reading actualy the owner property
    ASSERT_EQ(readCounter, 2u);
}

TEST_F(DeviceTest, LoadConfigurationWithoutDeviceInfoKeepsDeviceInfo)
{
    // Saved from a device without DaqDeviceInfo, as are configurations saved before it existed
    const auto oldDevice = daq::createWithImplementation<daq::IDevice, TestDevice>();
    oldDevice.getInfo();
    oldDevice.removeProperty("DaqDeviceInfo");
    const auto config = oldDevice.saveConfiguration();
    ASSERT_EQ(std::string(config).find("DaqDeviceInfo"), std::string::npos);

    const auto device = daq::createWithImplementation<daq::IDevice, TestDevice>();
    const auto info = device.getInfo();
    device.loadConfiguration(config);

    ASSERT_EQ(info.getSerialNumber(), "test");
}

TEST_F(DeviceTest, Folders)
{
    auto device = daq::createWithImplementation<daq::IDevice, TestDevice>();

    ASSERT_EQ(device.getSignals().getElementInterfaceId(), daq::ISignal::Id);
    ASSERT_EQ(device.getFunctionBlocks().getElementInterfaceId(), daq::IFunctionBlock::Id);
    ASSERT_EQ(device.getDevices().getElementInterfaceId(), daq::IDevice::Id);
}

TEST_F(DeviceTest, IOFolder)
{
    auto ioFolder = daq::IoFolder(daq::NullContext(), nullptr, "fld");
    ASSERT_TRUE(ioFolder.supportsInterface<daq::IIoFolderConfig>());
}

TEST_F(DeviceTest, IOFolderCreateCustom)
{
    ASSERT_NO_THROW((daq::createWithImplementation<daq::IIoFolderConfig, daq::IoFolderImpl<>>(daq::NullContext(), nullptr, "fld")));
}

TEST_F(DeviceTest, IOFolderSubItems)
{
    auto ioFolder = daq::IoFolder(daq::NullContext(), nullptr, "fld");

    auto subIoFolder = daq::IoFolder(daq::NullContext(), nullptr, "fld1");
    ASSERT_NO_THROW(ioFolder.addItem(subIoFolder));

    auto subFolder = daq::Folder(daq::NullContext(), nullptr, "fld2");
    ASSERT_THROW(ioFolder.addItem(subFolder), daq::InvalidParameterException);

    auto comp = daq::Component(daq::NullContext(), nullptr, "cmp");
    ASSERT_THROW(ioFolder.addItem(comp), daq::InvalidParameterException);

    daq::MockChannel::Strict ch;
    EXPECT_CALL(ch.mock(), getLocalId(testing::_)).WillOnce(daq::Get{daq::String("Ch")});
    ASSERT_NO_THROW(ioFolder.addItem(*ch));
}

TEST_F(DeviceTest, CustomComponentSubItems)
{
    const auto device = daq::createWithImplementation<daq::IDevice, TestDevice>();
    const auto customComponents = device.getCustomComponents();

    ASSERT_EQ(customComponents.getCount(), 2u);

    daq::FolderPtr folder1 = customComponents[0];
    ASSERT_EQ(folder1.getItems().getCount(), 1u);
    ASSERT_FALSE(customComponents[1].asPtrOrNull<daq::IFolder>().assigned());
}

TEST_F(DeviceTest, DefaultProperties)
{
    auto device = daq::createWithImplementation<daq::IDevice, TestDevice>();
    device.getInfo();
    ASSERT_EQ(device.getPropertyValue("location"), "test");
    ASSERT_EQ(device.getPropertyValue("userName"), "");
}

TEST_F(DeviceTest, DeviceTypeStructType)
{
    const auto structType = daq::DeviceTypeStructType();
    const daq::StructPtr structPtr = daq::DeviceType("id", "name", "desc", "prefix");
    ASSERT_EQ(structType, structPtr.getStructType());
}

TEST_F(DeviceTest, DeviceTypeStructFields)
{
    const daq::StructPtr structPtr = daq::DeviceType("id", "name", "desc", "prefix");
    ASSERT_EQ(structPtr.get("Id"), "id");
    ASSERT_EQ(structPtr.get("Name"), "name");
    ASSERT_EQ(structPtr.get("Description"), "desc");
    ASSERT_EQ(structPtr.get("Prefix"), "prefix");
}

TEST_F(DeviceTest, DeviceTypeStructNames)
{
    const auto structType = daq::DeviceTypeStructType();
    const daq::StructPtr structPtr = daq::DeviceType("id", "name", "desc", "prefix");
    ASSERT_EQ(structType.getFieldNames(), structPtr.getFieldNames());
}

TEST_F(DeviceTest, DeviceTypeKindNotInStructOrEquality)
{
    const daq::DeviceTypePtr unspecified =
        daq::DeviceTypeBuilder().setId("id").setName("name").setDescription("desc").setConnectionStringPrefix("prefix").build();
    const daq::DeviceTypePtr mirrored = daq::DeviceTypeBuilder()
                                            .setId("id")
                                            .setName("name")
                                            .setDescription("desc")
                                            .setConnectionStringPrefix("prefix")
                                            .setDeviceKind(daq::DeviceKind::Mirrored)
                                            .build();
    const daq::DeviceTypePtr factory = daq::DeviceType("id", "name", "desc", "prefix");

    ASSERT_EQ(unspecified.getDeviceKind(), daq::DeviceKind::Unspecified);
    ASSERT_EQ(factory.getDeviceKind(), daq::DeviceKind::Unspecified);
    ASSERT_EQ(unspecified, mirrored);
    ASSERT_EQ(unspecified, factory);
    ASSERT_EQ(mirrored.asPtr<daq::IStruct>().getFieldNames(), daq::DeviceTypeStructType().getFieldNames());
}

TEST_F(DeviceTest, DeviceTypeSerialize)
{
    auto defaultConfig = daq::PropertyObject();
    defaultConfig.addProperty(daq::IntProperty("IntProp", 5));

    for (const auto kind : {daq::DeviceKind::Root, daq::DeviceKind::Mirrored, daq::DeviceKind::Adapter})
    {
        const daq::DeviceTypePtr deviceType = daq::DeviceTypeBuilder()
                                                  .setId("id")
                                                  .setName("name")
                                                  .setConnectionStringPrefix("prefix")
                                                  .setDefaultConfig(defaultConfig)
                                                  .setDeviceKind(kind)
                                                  .build();
        deviceType.asPtr<daq::IComponentTypePrivate>()->setModuleInfo(
            daq::ModuleInfo(daq::VersionInfo(1, 2, 3), "module_name", "module_id"));

        const auto serializer = daq::JsonSerializer();
        deviceType.serialize(serializer);
        const std::string json = serializer.getOutput();
        ASSERT_NE(json.find("\"deviceKind\""), std::string::npos) << json;

        const daq::DeviceTypePtr deserialized = daq::JsonDeserializer().deserialize(json, nullptr, nullptr);
        // Equality does not compare the kind, so check it explicitly
        ASSERT_EQ(deserialized, deviceType);
        ASSERT_EQ(deserialized.getDeviceKind(), kind);
        ASSERT_EQ(deserialized.getConnectionStringPrefix(), "prefix");
        ASSERT_EQ(deserialized.createDefaultConfig().getPropertyValue("IntProp"), 5);
        ASSERT_EQ(deserialized.getModuleInfo().getId(), "module_id");
        ASSERT_EQ(deserialized.getModuleInfo().getVersionInfo().getPatch(), 3u);
    }
}

TEST_F(DeviceTest, DeviceTypeDeserializeWithoutKindIsUnspecified)
{
    const std::string json = R"({"__type":"DeviceType","id":"id","name":"name","prefix":"prefix"})";
    const daq::DeviceTypePtr deserialized = daq::JsonDeserializer().deserialize(json, nullptr, nullptr);
    ASSERT_EQ(deserialized.getId(), "id");
    ASSERT_EQ(deserialized.getDeviceKind(), daq::DeviceKind::Unspecified);
}

TEST_F(DeviceTest, DeviceTypeSerializesPrefixWithoutDescription)
{
    const daq::DeviceTypePtr type = daq::DeviceTypeBuilder().setId("id").setConnectionStringPrefix("prefix").build();

    const auto serializer = daq::JsonSerializer();
    type.serialize(serializer);
    const daq::DeviceTypePtr deserialized = daq::JsonDeserializer().deserialize(serializer.getOutput());

    ASSERT_EQ(deserialized.getConnectionStringPrefix(), "prefix");
}

TEST_F(DeviceTest, DeviceTypeSerializesDescriptionWithoutPrefix)
{
    const daq::DeviceTypePtr type = daq::DeviceTypeBuilder().setId("id").setDescription("desc").build();

    const auto serializer = daq::JsonSerializer();
    ASSERT_NO_THROW(type.serialize(serializer));
    const daq::DeviceTypePtr deserialized = daq::JsonDeserializer().deserialize(serializer.getOutput());

    ASSERT_EQ(deserialized.getDescription(), "desc");
}

TEST_F(DeviceTest, StandardProperties)
{
    const auto name = "foo";
    const auto desc = "bar";
    const auto device = daq::createWithImplementation<daq::IDevice, TestDevice>();

    device.setName(name);
    device.setDescription(desc);

    ASSERT_EQ(device.getName(), name);
    ASSERT_EQ(device.getDescription(), desc);
}

TEST_F(DeviceTest, AvailableStreamingTypesEmptyForNonMirroredDevice)
{
    const auto device = daq::createWithImplementation<daq::IDevice, TestDevice>();
    ASSERT_EQ(device.getAvailableStreamingTypes().getCount(), 0u);
}

TEST_F(DeviceTest, Remove)
{
    auto device = daq::createWithImplementation<daq::IDevice, TestDevice>();

    ASSERT_NO_THROW(device.remove());
    ASSERT_TRUE(device.isRemoved());

    ASSERT_THROW(device.addDevice("DeviceConnectionString"), daq::ComponentRemovedException);
    ASSERT_THROW(
        device.addDevices(daq::Dict<daq::IString, daq::IPropertyObject>({{"DeviceConnectionString", nullptr}})),
        daq::ComponentRemovedException
    );
    ASSERT_THROW(device.addFunctionBlock("FbTypeId"), daq::ComponentRemovedException);
    ASSERT_THROW(device.addStreaming("StreamingConnectionString"), daq::ComponentRemovedException);

    ASSERT_THROW(device.getAvailableFunctionBlockTypes(), daq::ComponentRemovedException);
    ASSERT_THROW(device.getAvailableDeviceTypes(), daq::ComponentRemovedException);
    ASSERT_THROW(device.getAvailableStreamingTypes(), daq::ComponentRemovedException);
    ASSERT_THROW(device.createAddDeviceConfig(daq::DeviceInfo("daqtype://")), daq::ComponentRemovedException);
    ASSERT_THROW(device.createAddStreamingConfig("daqtype://"), daq::ComponentRemovedException);
    ASSERT_THROW(device.getAddDeviceConfig(), daq::ComponentRemovedException);

    ASSERT_THROW(device.getAvailableDevices(), daq::ComponentRemovedException);

    ASSERT_THROW(device.getDevices(), daq::ComponentRemovedException);
    ASSERT_THROW(device.getFunctionBlocks(), daq::ComponentRemovedException);
    ASSERT_THROW(device.getChannels(), daq::ComponentRemovedException);
    ASSERT_THROW(device.getChannelsRecursive(), daq::ComponentRemovedException);
    ASSERT_THROW(device.getSignals(), daq::ComponentRemovedException);
    ASSERT_THROW(device.getSignalsRecursive(), daq::ComponentRemovedException);
    ASSERT_THROW(device.getCustomComponents(), daq::ComponentRemovedException);

    ASSERT_THROW(device.getInfo(), daq::ComponentRemovedException);
    ASSERT_THROW(device.getDomain(), daq::ComponentRemovedException);
    ASSERT_THROW(device.getInputsOutputsFolder(), daq::ComponentRemovedException);
    ASSERT_THROW(device.getTicksSinceOrigin(), daq::ComponentRemovedException);
}

TEST_F(DeviceTest, GetAddDeviceConfigReturnsCopyOfStoredConfig)
{
    auto device = daq::createWithImplementation<daq::IDevice, TestDevice>();
    ASSERT_FALSE(device.getAddDeviceConfig().assigned());

    device.asPtr<daq::IComponentPrivate>().setComponentConfig(daq::PropertyObject());
    ASSERT_FALSE(device.getAddDeviceConfig().assigned());

    const auto deviceType = daq::DeviceTypeBuilder().setId("type").setName("type").setConnectionStringPrefix("daqtype").build();
    const auto stored = daq::AddDeviceConfig(deviceType, daq::Dict<daq::IString, daq::IStreamingType>(), nullptr, daq::False);
    device.asPtr<daq::IComponentPrivate>().setComponentConfig(stored);

    const auto first = device.getAddDeviceConfig();
    ASSERT_TRUE(first.assigned());
    ASSERT_EQ(first.getDeviceType().getId(), "type");
    ASSERT_FALSE(first.getScanOnAdd());

    first.setScanOnAdd(daq::True);
    ASSERT_FALSE(device.getAddDeviceConfig().getScanOnAdd());
}

TEST_F(DeviceTest, SerializeAndDeserialize)
{
    const auto dev = daq::createWithImplementation<daq::IDevice, MockDevice>(daq::NullContext(), nullptr, "dev");

    dev.setActive(daq::False);

    const auto serializer = daq::JsonSerializer(daq::True);
    dev.serialize(serializer);
    const auto str1 = serializer.getOutput();

    const auto deserializer = daq::JsonDeserializer();

    const auto deserializeContext = daq::ComponentDeserializeContext(daq::NullContext(), nullptr, nullptr, "dev");

    const daq::DevicePtr newDev = deserializer.deserialize(str1, deserializeContext, nullptr);

    const auto serializer2 = daq::JsonSerializer(daq::True);
    newDev.serialize(serializer2);
    const auto str2 = serializer2.getOutput();

    ASSERT_EQ(str1, str2);

    ASSERT_EQ(newDev.getDevices().getElementInterfaceId(), daq::IDevice::Id);

    ASSERT_FALSE(newDev.getActive());
}

TEST_F(DeviceTest, BeginUpdateEndUpdate)
{
    const auto dev = daq::createWithImplementation<daq::IDevice, MockDevice>(daq::NullContext(), nullptr, "dev");
    dev.addProperty(daq::StringPropertyBuilder("DevProp", "-").build());

    const auto sig = dev.getSignals()[0];
    sig.addProperty(daq::StringPropertyBuilder("SigProp", "-").build());

    dev.beginUpdate();

    dev.setPropertyValue("DevProp", "s");
    ASSERT_EQ(dev.getPropertyValue("DevProp"), "-");

    sig.setPropertyValue("SigProp", "cs");
    ASSERT_EQ(sig.getPropertyValue("SigProp"), "-");

    dev.endUpdate();

    ASSERT_EQ(dev.getPropertyValue("DevProp"), "s");
    ASSERT_EQ(sig.getPropertyValue("SigProp"), "cs");
}

TEST_F(DeviceTest, LockUnlock)
{
    const auto jure = daq::User("jure", "jure");
    const auto tomaz = daq::User("tomaz", "tomaz");

    auto device = daq::createWithImplementation<daq::IDevice, TestDevice>();

    ASSERT_FALSE(device.isLocked());

    device.asPtr<daq::IDevicePrivate>().lock(jure);
    ASSERT_TRUE(device.isLocked());

    ASSERT_THROW(device.asPtr<daq::IDevicePrivate>().lock(tomaz), daq::DeviceLockedException);
    ASSERT_THROW(device.asPtr<daq::IDevicePrivate>().unlock(tomaz), daq::AccessDeniedException);

    device.asPtr<daq::IDevicePrivate>().unlock(jure);
    ASSERT_FALSE(device.isLocked());

    ASSERT_NO_THROW(device.asPtr<daq::IDevicePrivate>().unlock(jure));
    ASSERT_NO_THROW(device.asPtr<daq::IDevicePrivate>().unlock(tomaz));
}

TEST_F(DeviceTest, LockUnlockAnonymous)
{
    const auto jure = daq::User("jure", "jure");
    const auto tomaz = daq::User("tomaz", "tomaz");

    auto device = daq::createWithImplementation<daq::IDevice, TestDevice>();

    ASSERT_FALSE(device.isLocked());

    device.lock();
    ASSERT_TRUE(device.isLocked());

    ASSERT_THROW(device.asPtr<daq::IDevicePrivate>().lock(jure), daq::DeviceLockedException);
    ASSERT_THROW(device.asPtr<daq::IDevicePrivate>().lock(tomaz), daq::DeviceLockedException);

    // unlock anonymous
    device.unlock();
    ASSERT_FALSE(device.isLocked());

    // unlock jure
    device.lock();
    ASSERT_TRUE(device.isLocked());
    device.asPtr<daq::IDevicePrivate>().unlock(jure);
    ASSERT_FALSE(device.isLocked());

    // unlock tomaz
    device.lock();
    ASSERT_TRUE(device.isLocked());
    device.asPtr<daq::IDevicePrivate>().unlock(tomaz);
    ASSERT_FALSE(device.isLocked());
}

TEST_F(DeviceTest, LockUnlockAnonymousInstance)
{
    const auto anonymous = daq::User("", "");
    const auto tomaz = daq::User("tomaz", "tomaz");

    auto device = daq::createWithImplementation<daq::IDevice, TestDevice>();
    ASSERT_FALSE(device.isLocked());

    // unlock tomaz
    device.asPtr<daq::IDevicePrivate>().lock(anonymous);
    ASSERT_TRUE(device.isLocked());
    device.asPtr<daq::IDevicePrivate>().unlock(tomaz);
    ASSERT_FALSE(device.isLocked());

    // unlock anonymous instance
    device.asPtr<daq::IDevicePrivate>().lock(anonymous);
    ASSERT_TRUE(device.isLocked());
    device.asPtr<daq::IDevicePrivate>().unlock(anonymous);
    ASSERT_FALSE(device.isLocked());

    // unlock nullptr
    device.asPtr<daq::IDevicePrivate>().lock(anonymous);
    ASSERT_TRUE(device.isLocked());
    device.unlock();
    ASSERT_FALSE(device.isLocked());
}

TEST_F(DeviceTest, SerializeLocked)
{
    const auto tomaz = daq::User("tomaz", "tomaz");
    auto users = daq::List<daq::IUser>(tomaz);

    auto authenticationProvider = daq::StaticAuthenticationProvider(false, users);

    auto logger = daq::Logger();
    auto context = daq::Context(daq::Scheduler(logger, 1), logger, daq::TypeManager(), nullptr, authenticationProvider);

    auto device = daq::createWithImplementation<daq::IDevice, TestDevice>();
    device.asPtr<daq::IDevicePrivate>().lock(tomaz);
    ASSERT_TRUE(device.isLocked());

    auto serializer = daq::JsonSerializer();
    device.serialize(serializer);
    const auto json = serializer.getOutput();

    auto deserializeContext = daq::ComponentDeserializeContext(context, nullptr, nullptr, "dev");
    auto deserializer = daq::JsonDeserializer();
    const daq::DevicePtr deviceNew = deserializer.deserialize(json, deserializeContext, nullptr);

    ASSERT_TRUE(deviceNew.isLocked());
    ASSERT_THROW(deviceNew.asPtr<daq::IDevicePrivate>().unlock(nullptr), daq::AccessDeniedException);
    deviceNew.asPtr<daq::IDevicePrivate>().unlock(tomaz);
    ASSERT_FALSE(deviceNew.isLocked());
}

TEST_F(DeviceTest, ConnectionStatusContainer)
{
    const auto device = daq::createWithImplementation<daq::IDevice, TestDevice>();
    const auto connectionStatusContainer = device.getConnectionStatusContainer();

    ASSERT_TRUE(connectionStatusContainer.assigned());
}

TEST_F(DeviceTest, SerializeAndDeserializeWithConnectionStatuses)
{
    const auto context = daq::NullContext();
    const auto dev = daq::createWithImplementation<daq::IDevice, MockDevice>(context, nullptr, "dev");

    const auto typeManager = dev.getContext().getTypeManager();
    const auto statusValue = Enumeration("ConnectionStatusType", "Reconnecting", typeManager);

    auto connectionStatusContainer = dev.getConnectionStatusContainer().asPtr<daq::IConnectionStatusContainerPrivate>();
    auto mockStreaming1 = daq::MockStreaming("MockStreaming1", context);
    auto mockStreaming2 = daq::MockStreaming("MockStreaming2", context);
    connectionStatusContainer.addConfigurationConnectionStatus("ConfigConnStr", statusValue);
    connectionStatusContainer.addStreamingConnectionStatus("StreamingConnStr1", statusValue, mockStreaming1);
    connectionStatusContainer.addStreamingConnectionStatus("StreamingConnStr2", statusValue, mockStreaming2);

    connectionStatusContainer.updateConnectionStatusWithMessage("ConfigConnStr", statusValue, nullptr, "Config connection status message");
    connectionStatusContainer.updateConnectionStatusWithMessage("StreamingConnStr1", statusValue, mockStreaming1, "Streaming connection 1 status message");
    connectionStatusContainer.updateConnectionStatusWithMessage("StreamingConnStr2", statusValue, mockStreaming2, "Streaming connection 2 status message");

    const auto serializer = daq::JsonSerializer(daq::True);
    dev.serialize(serializer);
    const auto str1 = serializer.getOutput();

    const auto deserializer = daq::JsonDeserializer();

    const auto deserializeContext = daq::ComponentDeserializeContext(daq::NullContext(), nullptr, nullptr, "dev");

    const daq::DevicePtr deserializedDev = deserializer.deserialize(str1, deserializeContext, nullptr);

    // TODO streaming statuses are not serialized/deserialized
    // ASSERT_EQ(deserializedDev.getConnectionStatusContainer().getStatuses(),
    //           deserializedDev.getConnectionStatusContainer().getStatuses());
    // test config status only
    auto deserializedConnectionStatusContainer = deserializedDev.getConnectionStatusContainer();
    ASSERT_EQ(deserializedConnectionStatusContainer.getStatuses().getCount(), 1u);
    ASSERT_EQ(deserializedConnectionStatusContainer.getStatus("ConfigurationStatus"),
              dev.getConnectionStatusContainer().getStatus("ConfigurationStatus"));
    ASSERT_EQ(deserializedConnectionStatusContainer.getStatusMessage("ConfigurationStatus"),
              "Config connection status message");
    ASSERT_FALSE(deserializedConnectionStatusContainer.getStatuses().hasKey("StreamingStatus_1"));
    ASSERT_FALSE(deserializedConnectionStatusContainer.getStatuses().hasKey("StreamingStatus_2"));
}

TEST_F(DeviceTest, SerializeAndDeserializeManufacturer)
{
    const auto context = daq::NullContext();
    const auto dev = daq::createWithImplementation<daq::IDevice, MockDevice>(context, nullptr, "dev");

    const auto serializer = daq::JsonSerializer(daq::True);
    dev.serialize(serializer);
    const std::string str1 = serializer.getOutput();
    ASSERT_EQ(str1.find("manufacturer"), std::string::npos);
    ASSERT_EQ(str1.find("serialNumber"), std::string::npos);
}

TEST_F(DeviceTest, NetworkConfigEnabled)
{
    const auto device = daq::createWithImplementation<daq::IDevice, TestDevice>();
    auto deviceNetworkConfig = device.asPtr<daq::IDeviceNetworkConfig>();
    const auto msg = "Device must be set as root to manage network configuration.";

    ASSERT_TRUE(deviceNetworkConfig.getNetworkConfigurationEnabled());
    ASSERT_THROW_MSG(deviceNetworkConfig.submitNetworkConfiguration("eth0", daq::PropertyObject()), daq::InvalidStateException, msg);
    ASSERT_THROW_MSG(deviceNetworkConfig.retrieveNetworkConfiguration("eth0"), daq::InvalidStateException, msg);
    ASSERT_THROW_MSG(deviceNetworkConfig.getNetworkInterfaceNames(), daq::InvalidStateException, msg);

    device.asPtr<daq::IDevicePrivate>().setAsRoot();

    ASSERT_TRUE(deviceNetworkConfig.getNetworkConfigurationEnabled());
    ASSERT_NO_THROW(deviceNetworkConfig.submitNetworkConfiguration("eth0", daq::PropertyObject()));
    ASSERT_EQ(deviceNetworkConfig.retrieveNetworkConfiguration("eth0").getAllProperties().getCount(), 6u);
    ASSERT_EQ(deviceNetworkConfig.getNetworkInterfaceNames(), daq::List<daq::IString>("eth0"));
}

TEST_F(DeviceTest, NetworkConfigDisabled)
{
    const auto device = daq::createWithImplementation<daq::IDevice, MockDevice>(daq::NullContext(), nullptr, "dev");
    auto deviceNetworkConfig = device.asPtr<daq::IDeviceNetworkConfig>();

    device.asPtr<daq::IDevicePrivate>().setAsRoot();

    ASSERT_FALSE(deviceNetworkConfig.getNetworkConfigurationEnabled());
    ASSERT_THROW(deviceNetworkConfig.submitNetworkConfiguration("eth0", daq::PropertyObject()), daq::NotImplementedException);
    ASSERT_THROW(deviceNetworkConfig.retrieveNetworkConfiguration("eth0"), daq::NotImplementedException);
    ASSERT_THROW(deviceNetworkConfig.getNetworkInterfaceNames(), daq::NotImplementedException);
}

void checkDeviceOperationMode(const daq::DevicePtr& device, daq::OperationModeType expected)
{
    ASSERT_EQ(device.getOperationMode(), expected);
    bool active = expected != daq::OperationModeType::Idle;
    size_t count = 0;

    for (const auto& sig: device.getSignals())
    {
        ASSERT_EQ(sig.getActive(), active) << "Checking device signal " << sig.getGlobalId() << " for mode " << static_cast<daq::EnumType>(expected);
        count++;
    }

    ASSERT_GT(count, 0u) << "No signals found for device " << device.getGlobalId();
}

TEST_F(DeviceTest, DeviceSetOperationModeSanity)
{
    const auto device = daq::createWithImplementation<daq::IDevice, MockDevice>(daq::NullContext(), nullptr, "dev", true);
    const auto subDevice = device.getDevices()[0];

    checkDeviceOperationMode(device, daq::OperationModeType::Unknown); // setAsRoot has not been called yet
    checkDeviceOperationMode(subDevice, daq::OperationModeType::Idle); // Was added via addItem and default op mode idle

    // Stateless methods checks
    auto expectedDeviceModes = daq::List<daq::IInteger>(
        static_cast<daq::Int>(daq::OperationModeType::Idle),
        static_cast<daq::Int>(daq::OperationModeType::Operation),
        static_cast<daq::Int>(daq::OperationModeType::SafeOperation));

    ASSERT_EQ(device.getAvailableOperationModes(), expectedDeviceModes);
    ASSERT_EQ(subDevice.getAvailableOperationModes(), expectedDeviceModes);

    // compare with the default operation mode
    ASSERT_EQ(device.getAvailableOperationModes()[0], daq::OperationModeType::Idle);
    ASSERT_EQ(device.getAvailableOperationModes()[1], daq::OperationModeType::Operation);
    ASSERT_EQ(device.getAvailableOperationModes()[2], daq::OperationModeType::SafeOperation);

    // check getting operation mode from the list
    daq::OperationModeType mode = device.getAvailableOperationModes()[0];
    ASSERT_EQ(mode, daq::OperationModeType::Idle);

    auto mode2 = device.getAvailableOperationModes()[1];
    ASSERT_EQ(mode2, daq::OperationModeType::Operation);
    // end of stateless checks

    ASSERT_NO_THROW(device.asPtr<daq::IDevicePrivate>(true).setAsRoot());
    checkDeviceOperationMode(device, daq::OperationModeType::Idle); // Set as root sets to default mode (Idle)
    checkDeviceOperationMode(subDevice, daq::OperationModeType::Idle); // Still Idle after the initial addItem

    ASSERT_NO_THROW(device.setOperationMode(daq::OperationModeType::SafeOperation));
    checkDeviceOperationMode(device, daq::OperationModeType::SafeOperation);
    checkDeviceOperationMode(subDevice, daq::OperationModeType::Idle);

    ASSERT_NO_THROW(device.setOperationModeRecursive(daq::OperationModeType::Operation));
    checkDeviceOperationMode(device, daq::OperationModeType::Operation);
    checkDeviceOperationMode(subDevice, daq::OperationModeType::Operation);

    ASSERT_NO_THROW(device.setOperationMode(daq::OperationModeType::Idle));
    checkDeviceOperationMode(device, daq::OperationModeType::Idle);
    checkDeviceOperationMode(subDevice, daq::OperationModeType::Operation);

    ASSERT_NO_THROW(subDevice.setOperationModeRecursive(daq::OperationModeType::SafeOperation));
    checkDeviceOperationMode(device, daq::OperationModeType::Idle);
    checkDeviceOperationMode(subDevice, daq::OperationModeType::SafeOperation);

    ASSERT_NO_THROW(device.setOperationModeRecursive(daq::OperationModeType::Operation));
    checkDeviceOperationMode(device, daq::OperationModeType::Operation);
    checkDeviceOperationMode(subDevice, daq::OperationModeType::Operation);
}

TEST_F(DeviceTest, CheckNotSupportedOpMode)
{
    auto device = daq::createWithImplementation<daq::IDevice, TestDevice>();
    device.asPtr<daq::IDevicePrivate>(true).setAsRoot();

    auto expectedDeviceModes = daq::List<daq::IInteger>(
        static_cast<daq::Int>(daq::OperationModeType::Idle),
        static_cast<daq::Int>(daq::OperationModeType::SafeOperation));

    ASSERT_EQ(device.getAvailableOperationModes(), expectedDeviceModes);
    ASSERT_EQ(device.getOperationMode(), daq::OperationModeType::SafeOperation);

    // Check that not supported modes are ignored
    ASSERT_EQ(device->setOperationMode(daq::OperationModeType::Operation), OPENDAQ_IGNORED);
    ASSERT_EQ(device.getOperationMode(), daq::OperationModeType::SafeOperation);
}

class AllOpModesDevice final : public daq::Device
{
public:
    AllOpModesDevice()
        : daq::Device(daq::NullContext(), nullptr, "dev")
    {
    }

    std::set<daq::OperationModeType> onGetAvailableOperationModes() override
    {
        return {daq::OperationModeType::Idle, daq::OperationModeType::Operation, daq::OperationModeType::SafeOperation};
    }
};

TEST_F(DeviceTest, DefaultOperationMode)
{
    const auto device = daq::createWithImplementation<daq::IDevice, daq::Device>(daq::NullContext(), nullptr, "dev");
    device.asPtr<daq::IDevicePrivate>(true).setAsRoot();
    ASSERT_EQ(device.getAvailableOperationModes(), daq::List<daq::IInteger>(static_cast<daq::Int>(daq::OperationModeType::Operation)));
    ASSERT_EQ(device.getOperationMode(), daq::OperationModeType::Operation);

    const auto allModesDevice = daq::createWithImplementation<daq::IDevice, AllOpModesDevice>();
    allModesDevice.asPtr<daq::IDevicePrivate>(true).setAsRoot();
    ASSERT_EQ(allModesDevice.getOperationMode(), daq::OperationModeType::Operation);
}

TEST_F(DeviceTest, DefaultFolderLockingStrategy)
{
    auto device = daq::createWithImplementation<daq::IDevice, TestDevice>();
    auto testDeviceImpl = dynamic_cast<TestDevice*>(device.getObject());
    auto defaultComponents = testDeviceImpl->getDefaultComponents();
    for (const daq::ComponentPtr& component : device.getItems())
    {
        if (defaultComponents.count(component.getName()))
            ASSERT_EQ(component.asPtr<daq::IPropertyObjectInternal>().getLockingStrategy(), daq::LockingStrategy::ForwardOwnerLockOwn);
    }
}

class TestSyncInterface : public daq::SyncInterfaceBaseImpl
{
public:
    explicit TestSyncInterface(const daq::TypeManagerPtr& manager)
        : daq::SyncInterfaceBaseImpl(manager, "TestInterface", {daq::SyncMode::Off, daq::SyncMode::Input, daq::SyncMode::Output, daq::SyncMode::Auto})
    {
    }

    daq::ErrCode INTERFACE_FUNC getSyncType(daq::IString** syncType) override
    {
        OPENDAQ_PARAM_NOT_NULL(syncType);
        *syncType = daq::String("test").detach();
        return OPENDAQ_SUCCESS;
    }
};

class TestDeviceWithSynchronization : public daq::Device
{
public:
    TestDeviceWithSynchronization(const daq::ContextPtr& ctx = daq::NullContext(), const daq::ComponentPtr& parent = nullptr, const daq::StringPtr& localId = "dev")
        : daq::Device(ctx, parent, localId)
    {
        const auto manager = this->context.getTypeManager();
        const auto synchronization = daq::Synchronization(manager, "testDevice");
        synchronization.asPtr<daq::ISynchronizationPrivate>(true).addInterface(
            daq::createWithImplementation<daq::ISyncInterface, TestSyncInterface>(manager));
        setSynchronization(synchronization);
    }
};

TEST_F(DeviceTest, GetSynchronizationWithoutClock)
{
    const auto device = daq::createWithImplementation<daq::IDevice, TestDevice>();

    daq::SynchronizationPtr synchronization;
    ASSERT_EQ(device->getSynchronization(&synchronization), OPENDAQ_IGNORED);
    ASSERT_FALSE(synchronization.assigned());
    ASSERT_FALSE(device.getSynchronization().assigned());
}

TEST_F(DeviceTest, GetSynchronization)
{
    const auto device = daq::createWithImplementation<daq::IDevice, TestDeviceWithSynchronization>();

    daq::SynchronizationPtr synchronization;
    ASSERT_EQ(device->getSynchronization(&synchronization), OPENDAQ_SUCCESS);
    ASSERT_TRUE(synchronization.assigned());
    ASSERT_EQ(synchronization.getInterfaces().getCount(), 2u);
    ASSERT_EQ(synchronization.getSource().getId(), "InternalClock");
}

class TestDeviceSettingSynchronizationTwice : public daq::Device
{
public:
    TestDeviceSettingSynchronizationTwice()
        : daq::Device(daq::NullContext(), nullptr, "dev")
    {
        const auto manager = this->context.getTypeManager();
        setSynchronization(daq::Synchronization(manager, "first"));
        second = daq::Synchronization(manager, "second");
        try
        {
            setSynchronization(second);
        }
        catch (const daq::AlreadyExistsException&)
        {
            secondRejected = true;
        }
    }

    daq::SynchronizationPtr second;
    bool secondRejected = false;
};

TEST_F(DeviceTest, SetSynchronizationTwice)
{
    const auto device = daq::createWithImplementation<daq::IDevice, TestDeviceSettingSynchronizationTwice>();
    const auto impl = dynamic_cast<TestDeviceSettingSynchronizationTwice*>(device.getObject());

    ASSERT_TRUE(impl->secondRejected);
    ASSERT_NE(device.getSynchronization(), impl->second);
}

TEST_F(DeviceTest, SynchronizationSaveLoad)
{
    const auto device = daq::createWithImplementation<daq::IDevice, TestDeviceWithSynchronization>();
    device.getSynchronization().setSource("TestInterface");
    const auto config = device.saveConfiguration();

    const auto newDevice = daq::createWithImplementation<daq::IDevice, TestDeviceWithSynchronization>();
    ASSERT_EQ(newDevice.getSynchronization().getSource().getId(), "InternalClock");

    newDevice.loadConfiguration(config);

    const auto synchronization = newDevice.getSynchronization();
    const auto interfaces = synchronization.getInterfaces();
    ASSERT_EQ(synchronization.getSource().getId(), "TestInterface");
    ASSERT_EQ(interfaces.get("TestInterface").getMode(), daq::SyncMode::Auto);
    ASSERT_EQ(interfaces.get("InternalClock").getMode(), daq::SyncMode::Off);
}

TEST_F(DeviceTest, SynchronizationSaveLoadSourceMode)
{
    const auto device = daq::createWithImplementation<daq::IDevice, TestDeviceWithSynchronization>();
    device.getSynchronization().setSource("TestInterface");
    device.getSynchronization().getInterfaces().get("TestInterface").setMode(daq::SyncMode::Input);
    const auto config = device.saveConfiguration();

    const auto newDevice = daq::createWithImplementation<daq::IDevice, TestDeviceWithSynchronization>();
    newDevice.loadConfiguration(config);

    const auto synchronization = newDevice.getSynchronization();
    const auto interfaces = synchronization.getInterfaces();
    ASSERT_EQ(synchronization.getSource().getId(), "TestInterface");
    ASSERT_EQ(interfaces.get("TestInterface").getMode(), daq::SyncMode::Input) << "The saved mode of the source was not restored";
    ASSERT_EQ(interfaces.get("InternalClock").getMode(), daq::SyncMode::Off);
}

TEST_F(DeviceTest, SynchronizationLoadConfigurationWithoutSynchronization)
{
    // Saved from a device without synchronization, as are configurations saved before it existed
    const auto oldDevice = daq::createWithImplementation<daq::IDevice, TestDevice>();
    const auto config = oldDevice.saveConfiguration();

    const auto device = daq::createWithImplementation<daq::IDevice, TestDeviceWithSynchronization>();
    const auto synchronization = device.getSynchronization();
    synchronization.setSource("TestInterface");
    synchronization.getInterfaces().get("TestInterface").setMode(daq::SyncMode::Input);
    const auto sourcesBefore = synchronization.getAvailableSources().getCount();

    device.loadConfiguration(config);

    ASSERT_EQ(synchronization.getSource().getId(), "TestInterface");
    ASSERT_EQ(synchronization.getInterfaces().get("TestInterface").getMode(), daq::SyncMode::Input);
    ASSERT_EQ(synchronization.getAvailableSources().getCount(), sourcesBefore) << "Loading cleared SourceSelection";
    ASSERT_NO_THROW(synchronization.setSource("InternalClock"));
}

TEST_F(DeviceTest, SynchronizationUpdateSourceMode)
{
    const auto device = daq::createWithImplementation<daq::IDevice, TestDeviceWithSynchronization>();
    const auto synchronization = device.getSynchronization();
    synchronization.setSource("TestInterface");
    synchronization.getInterfaces().get("TestInterface").setMode(daq::SyncMode::Input);

    const auto serializer = daq::JsonSerializer();
    ASSERT_ERROR_CODE_EQ(synchronization.asPtr<daq::IUpdatable>(true)->serializeForUpdate(serializer), OPENDAQ_SUCCESS);
    const auto serialized = serializer.getOutput();

    synchronization.setSource("InternalClock");
    daq::JsonDeserializer().update(synchronization.asPtr<daq::IUpdatable>(true), serialized, nullptr);

    ASSERT_EQ(synchronization.getSource().getId(), "TestInterface");
    ASSERT_EQ(synchronization.getInterfaces().get("TestInterface").getMode(), daq::SyncMode::Input) << "update() did not restore the saved mode of the source";
    ASSERT_EQ(synchronization.getInterfaces().get("InternalClock").getMode(), daq::SyncMode::Off);
}

TEST_F(DeviceTest, SynchronizationSaveLoadOutputMode)
{
    const auto device = daq::createWithImplementation<daq::IDevice, TestDeviceWithSynchronization>();
    device.getSynchronization().getInterfaces().get("TestInterface").setMode(daq::SyncMode::Output);
    const auto config = device.saveConfiguration();

    const auto newDevice = daq::createWithImplementation<daq::IDevice, TestDeviceWithSynchronization>();
    newDevice.loadConfiguration(config);

    const auto synchronization = newDevice.getSynchronization();
    const auto interfaces = synchronization.getInterfaces();
    ASSERT_EQ(synchronization.getSource().getId(), "InternalClock");
    ASSERT_EQ(interfaces.get("InternalClock").getMode(), daq::SyncMode::Input);
    ASSERT_EQ(interfaces.get("TestInterface").getMode(), daq::SyncMode::Output) << "The saved mode of a non-source interface was not restored";
}

TEST_F(DeviceTest, SynchronizationLoadSwitchesSourceBack)
{
    // Saved with the clock as source and the test interface as an output
    const auto device = daq::createWithImplementation<daq::IDevice, TestDeviceWithSynchronization>();
    device.getSynchronization().getInterfaces().get("TestInterface").setMode(daq::SyncMode::Output);
    const auto config = device.saveConfiguration();

    // Loaded into a device whose source is the test interface
    const auto newDevice = daq::createWithImplementation<daq::IDevice, TestDeviceWithSynchronization>();
    newDevice.getSynchronization().setSource("TestInterface");
    newDevice.getSynchronization().getInterfaces().get("TestInterface").setMode(daq::SyncMode::Input);
    newDevice.loadConfiguration(config);

    const auto synchronization = newDevice.getSynchronization();
    const auto interfaces = synchronization.getInterfaces();
    ASSERT_EQ(synchronization.getSource().getId(), "InternalClock");
    ASSERT_EQ(interfaces.get("InternalClock").getMode(), daq::SyncMode::Input);
    ASSERT_EQ(interfaces.get("TestInterface").getMode(), daq::SyncMode::Output);
}

class SingletonTestDevice final : public daq::Device
{
public:
    SingletonTestDevice(const daq::ContextPtr& ctx, const daq::ComponentPtr& parent, const daq::StringPtr& localId, bool singleton)
        : daq::Device(ctx, parent, localId)
        , singleton(singleton)
    {
    }

    daq::DictPtr<daq::IString, daq::IFunctionBlockType> onGetAvailableFunctionBlockTypes() override
    {
        const daq::FunctionBlockTypePtr singleType =
            daq::FunctionBlockTypeBuilder().setId("Single").setName("Single").setSingleton(singleton).build();

        return daq::Dict<daq::IString, daq::IFunctionBlockType>(
            {{"Single", singleType}, {"Multi", daq::FunctionBlockType("Multi", "Multi", "")}});
    }

    daq::FunctionBlockPtr onAddFunctionBlock(const daq::StringPtr& typeId, const daq::PropertyObjectPtr& config) override
    {
        const daq::FunctionBlockTypePtr type = onGetAvailableFunctionBlockTypes().get(typeId);

        daq::StringPtr localId = typeId.toStdString() + "_" + std::to_string(nextId++);
        if (config.assigned() && config.hasProperty("LocalId"))
            localId = config.getPropertyValue("LocalId");

        auto lock = this->getRecursiveConfigLock2();
        const auto fb = daq::createWithImplementation<daq::IFunctionBlock, daq::FunctionBlock>(type, this->context, this->functionBlocks, localId);
        addNestedFunctionBlock(fb);
        return fb;
    }

    void onRemoveFunctionBlock(const daq::FunctionBlockPtr& functionBlock) override
    {
        auto lock = this->getRecursiveConfigLock2();
        removeNestedFunctionBlock(functionBlock);
    }

private:
    bool singleton;
    std::atomic<int> nextId = 0;
};

static daq::DevicePtr createSingletonTestDevice(bool singleton = true)
{
    return daq::createWithImplementation<daq::IDevice, SingletonTestDevice>(daq::NullContext(), nullptr, "dev", singleton);
}

static std::vector<std::string> functionBlockIds(const daq::DevicePtr& device)
{
    std::vector<std::string> ids;
    for (const auto& fb : device.getFunctionBlocks())
        ids.push_back(fb.getLocalId());
    return ids;
}

TEST_F(DeviceTest, LoadConfigurationRestoresSingletonFunctionBlock)
{
    const auto device = createSingletonTestDevice();
    device.addFunctionBlock("Single");
    device.addFunctionBlock("Multi");
    const auto configuration = device.saveConfiguration();

    ASSERT_NO_THROW(device.loadConfiguration(configuration));
    ASSERT_EQ(functionBlockIds(device), (std::vector<std::string>{"Single_0", "Multi_1"}));
}

TEST_F(DeviceTest, LoadConfigurationSkipsDuplicateSingleton)
{
    const auto source = createSingletonTestDevice(false);
    source.addFunctionBlock("Single");
    source.addFunctionBlock("Single");
    source.addFunctionBlock("Multi");
    const auto configuration = source.saveConfiguration();

    const auto device = createSingletonTestDevice();
    device.addFunctionBlock("Single");

    ASSERT_NO_THROW(device.loadConfiguration(configuration));
    ASSERT_EQ(functionBlockIds(device), (std::vector<std::string>{"Single_0", "Multi_2"}));
}

TEST_F(DeviceTest, AddSecondSingletonFunctionBlockToDeviceFails)
{
    const auto device = createSingletonTestDevice();
    device.addFunctionBlock("Single");

    ASSERT_THROW(device.addFunctionBlock("Single"), daq::AlreadyExistsException);
    ASSERT_EQ(functionBlockIds(device), (std::vector<std::string>{"Single_0"}));
}
