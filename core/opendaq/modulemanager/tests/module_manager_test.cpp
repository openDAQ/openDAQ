#include <testutils/testutils.h>
#include <testutils/transport_options.h>
#include <opendaq/module_manager_factory.h>
#include <opendaq/context_factory.h>
#include <opendaq/logger_factory.h>
#include <opendaq/logger_sink_last_message_private_ptr.h>
#include "mock/mock_module.h"

#include <chrono>
#include <mutex>
#include <set>
#include <thread>

#include <opendaq/component_factory.h>
#include <opendaq/component_type_builder_factory.h>
#include <opendaq/device_info_config_ptr.h>
#include <opendaq/device_info_factory.h>
#include <opendaq/module_manager_utils_ptr.h>
#include <opendaq/add_streaming_options_ptr.h>
#include <opendaq/authentication_method_factory.h>
#include <opendaq/add_device_config_legacy.h>
#include <opendaq/streaming_type_utils.h>
#include <opendaq/device_info_internal_ptr.h>
#include <opendaq/device_impl.h>
#include <opendaq/connection_params_ptr.h>
#include <opendaq/module_manager_errors.h>
#include <coreobjects/property_factory.h>
#include <coreobjects/property_object_factory.h>
#include <opendaq/address_info_factory.h>
#include <opendaq/address_info_private_ptr.h>
#include <opendaq/device_info_internal_ptr.h>
#include <boost/asio/io_context.hpp>
#include <boost/asio/ip/udp.hpp>
#include <cstring>

#if defined(_WIN32)
#include <iphlpapi.h>
#else
#include <ifaddrs.h>
#include <net/if.h>
#endif

using namespace daq;

class ModuleManagerTest : public testing::Test
{
protected:
    static const std::string SearchDir;

    ModuleManagerTest()
        : logger(Logger())
        , context(NullContext(logger))
    {
    }

    void TearDown() override
    {
        using namespace std::chrono_literals;

        // Wait for Async logger to flush
        std::this_thread::sleep_for(100ms);
    }

    LoggerPtr logger;
    ContextPtr context;
};

const std::string ModuleManagerTest::SearchDir{MODULE_TEST_DIR};

TEST_F(ModuleManagerTest, Create)
{
    auto manager = ModuleManager("[[none]]");
    ASSERT_TRUE(manager.assigned());
}

// TODO: Fix memory leak
//
//TEST_F(ModuleManagerTest, DefaultToCurrentDirectory)
//{
//    ASSERT_NO_THROW(ModuleManager(""));
//}

TEST_F(ModuleManagerTest, CreateNullPath)
{
    ASSERT_THROW(ModuleManager(nullptr), InvalidParameterException);
}

TEST_F(ModuleManagerTest, CreateInvalidPath)
{
    auto mngr = ModuleManager("in\\/@|id");
    ASSERT_NO_THROW(Context(nullptr, Logger(), nullptr, mngr, nullptr));
}

TEST_F(ModuleManagerTest, CreateNonExistentPath)
{
    std::string workingDir = SearchDir + "/doesNotExist";
    auto mngr = ModuleManager(workingDir);
    ASSERT_NO_THROW(Context(nullptr, Logger(), nullptr, mngr, nullptr));
}

TEST_F(ModuleManagerTest, CreateNotAFolder)
{
    std::string workingDir = SearchDir + "/file";
    auto mngr = ModuleManager(workingDir);
    ASSERT_NO_THROW(Context(nullptr, Logger(), nullptr, mngr, nullptr));
}

TEST_F(ModuleManagerTest, AddModule)
{
    auto manager = ModuleManager(SearchDir);
    manager.loadModules(NullContext());
    auto mock = createWithImplementation<IModule, MockModuleImpl>();

    ASSERT_NO_THROW(manager.addModule(mock));

    bool added = false;
    for (const auto& module : manager.getModules())
    {
        if (module == mock)
        {
            ASSERT_EQ(module.getModuleInfo().getId(), "mock");
            added = true;
        }
    }

    ASSERT_TRUE(added);
}

TEST_F(ModuleManagerTest, AddModuleNullStringId)
{
    auto manager = ModuleManager(SearchDir);
    manager.loadModules(NullContext());
    auto mock = createWithImplementation<IModule, MockModuleImpl>(nullptr);

    ASSERT_NO_THROW(manager.addModule(mock));

    bool added = false;
    for (const auto& module : manager.getModules())
    {
        if (module == mock)
        {
            ASSERT_EQ(module.getModuleInfo().getId(), nullptr);
            added = true;
        }
    }

    ASSERT_TRUE(added);
}

TEST_F(ModuleManagerTest, AddModuleEmptyStringId)
{
    auto manager = ModuleManager(SearchDir);
    manager.loadModules(NullContext());
    auto mock = createWithImplementation<IModule, MockModuleImpl>("");

    ASSERT_NO_THROW(manager.addModule(mock));

    bool added = false;
    for (const auto& module : manager.getModules())
    {
        if (module == mock)
        {
            ASSERT_EQ(module.getModuleInfo().getId(), "");
            added = true;
        }
    }

    ASSERT_TRUE(added);
}

TEST_F(ModuleManagerTest, AddDuplicateModule)
{
    auto manager = ModuleManager(SearchDir);
    manager.loadModules(NullContext());
    auto mock = createWithImplementation<IModule, MockModuleImpl>();

    ASSERT_NO_THROW(manager.addModule(mock));
    ASSERT_THROW(manager.addModule(mock), DuplicateItemException);
}

TEST_F(ModuleManagerTest, EnumDriver)
{
    auto moduleManager = ModuleManager(SearchDir);
    moduleManager.loadModules(NullContext());

    ListPtr<IModule> moduleDrivers = moduleManager.getModules();
    auto count = moduleDrivers.getCount();

    ASSERT_EQ(count, 3u);

    std::cout << "Module driver count: " << count << std::endl;

#ifdef __GNUC__
    for (const ObjectPtr<IModule>& module : moduleDrivers)
    {
        ModuleInfoPtr info;
        module->getModuleInfo(&info);

        std::cout << info.getName() << std::endl;
    }

#else
    for (const ModulePtr& module : moduleDrivers)
    {
        std::cout << module.getModuleInfo().getName() << std::endl;
    }
#endif
}

TEST_F(ModuleManagerTest, RegisterDaqTypes)
{
    auto typeManager = context.getTypeManager();

    ASSERT_TRUE(typeManager.hasType("PtpSyncInterface"));
    ASSERT_TRUE(typeManager.hasType("SyncInterfaceBase"));
    ASSERT_TRUE(typeManager.hasType("InterfaceClockSync"));
}

// Carries a manufacturer and serial number, so that discovery results can be matched to it
class ScanTestDevice : public Device
{
public:
    ScanTestDevice(const ContextPtr& ctx, const ComponentPtr& parent, const StringPtr& localId)
        : Device(ctx, parent, localId)
        , info(DeviceInfo("daqmock://dev"))
    {
        info.setManufacturer("openDAQ");
        info.setSerialNumber("scan_test");
    }

protected:
    DeviceInfoPtr onGetInfo() override
    {
        return info;
    }

private:
    DeviceInfoConfigPtr info;
};

class MockModuleInternal : public MockModuleImpl
{
public:
    MockModuleInternal();

    daq::ErrCode INTERFACE_FUNC getAvailableDevices(daq::IList** availableDevices) override;
    daq::ErrCode INTERFACE_FUNC getAvailableDeviceTypes(daq::IDict** deviceTypes) override;
    daq::ErrCode INTERFACE_FUNC createDevice2(daq::IDevice** device, daq::IComponent* parent, daq::IConnectionParams* params) override;

    DeviceInfoConfigPtr info;
    DeviceTypePtr type;
    int scanCount = 0;
    StringPtr lastConnectionString;

private:
    std::mutex lastConnectionStringSync;
};

MockModuleInternal::MockModuleInternal()
{
    info = DeviceInfo("daqmock://dev");
    type = DeviceTypeBuilder().setConnectionStringPrefix("daqmock").setId("daqmock").build();
}

daq::ErrCode MockModuleInternal::getAvailableDevices(daq::IList** availableDevices)
{
    scanCount++;
    *availableDevices = List<IDeviceInfo>(info).detach();
    return OPENDAQ_SUCCESS;
}

daq::ErrCode MockModuleInternal::getAvailableDeviceTypes(daq::IDict** deviceTypes)
{
    *deviceTypes = Dict<IString, IDeviceType>({{type.getId(), type}}).detach();
    return OPENDAQ_SUCCESS;
}

daq::ErrCode MockModuleInternal::createDevice2(daq::IDevice** device, daq::IComponent* /*parent*/, daq::IConnectionParams* params)
{
    OPENDAQ_PARAM_NOT_NULL(params);

    const StringPtr connectionStringPtr = ConnectionParamsPtr::Borrow(params).getConnectionString();
    {
        std::scoped_lock lock(lastConnectionStringSync);
        lastConnectionString = connectionStringPtr;
    }
    if (connectionStringPtr == "daqmock://invalid_arg")
        return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_INVALID_ARGUMENT);
    else if (connectionStringPtr == "daqmock://not_found")
        return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_NOTFOUND);
    else if (connectionStringPtr == "daqmock://general_error")
        return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_GENERALERROR, "abc123");

    // A context of its own keeps the device out of the module manager's ownership cycle
    *device = createWithImplementation<IDevice, ScanTestDevice>(NullContext(), nullptr, String("dev")).detach();
    return OPENDAQ_SUCCESS;
}

TEST_F(ModuleManagerTest, TestRescanTimer1)
{
    auto manager = ModuleManager("[[none]]");

    auto options = Dict<IString, IBaseObject>({{"ModuleManager", Dict<IString, IBaseObject>({{"AddDeviceRescanTimer", 100000}})}});
    const auto context = Context(nullptr, Logger(), nullptr, manager, nullptr, options);
    
    auto module = createWithImplementation<IModule, MockModuleInternal>();
    manager.addModule(module);
    auto impl = reinterpret_cast<MockModuleInternal*>(module.getObject());
    auto utils = manager.asPtr<IModuleManagerUtils>();

    utils.createDevice("daqmock://device", nullptr);
    ASSERT_EQ(impl->scanCount, 1);
    utils.createDevice("daqmock://device", nullptr);
    ASSERT_EQ(impl->scanCount, 1);
}

TEST_F(ModuleManagerTest, TestRescanTimer2)
{
    auto manager = ModuleManager("[[none]]");
    auto options = Dict<IString, IBaseObject>({{"ModuleManager", Dict<IString, IBaseObject>({{"AddDeviceRescanTimer", 10}})}});
    const auto context = Context(nullptr, Logger(), nullptr, manager, nullptr, options);
    
    auto module = createWithImplementation<IModule, MockModuleInternal>();
    manager.addModule(module);
    auto impl = reinterpret_cast<MockModuleInternal*>(module.getObject());
    auto utils = manager.asPtr<IModuleManagerUtils>();

    utils.createDevice("daqmock://device", nullptr);
    ASSERT_EQ(impl->scanCount, 1);

    using namespace std::chrono_literals;
    std::this_thread::sleep_for(1s);
    utils.createDevice("daqmock://device", nullptr);
    ASSERT_EQ(impl->scanCount, 2);
}

TEST_F(ModuleManagerTest, ScanOnAddDisabled)
{
    auto manager = ModuleManager("[[none]]");
    auto options = Dict<IString, IBaseObject>({{"ModuleManager", Dict<IString, IBaseObject>({{"ScanOnAdd", False}})}});
    const auto context = Context(nullptr, Logger(), nullptr, manager, nullptr, options);

    auto module = createWithImplementation<IModule, MockModuleInternal>();
    manager.addModule(module);
    auto impl = reinterpret_cast<MockModuleInternal*>(module.getObject());
    auto utils = manager.asPtr<IModuleManagerUtils>();

    utils.createDevice("daqmock://device", nullptr);
    ASSERT_EQ(impl->scanCount, 0);

    // a discovery lookup does not scan either
    ASSERT_FALSE(utils.getDiscoveryInfo("openDAQ", "missing").assigned());
    ASSERT_EQ(impl->scanCount, 0);

    // a smart connection string cannot be resolved without a scan
    ASSERT_THROW(utils.createDevice("daq://openDAQ_missing", nullptr), NotFoundException);
    ASSERT_EQ(impl->scanCount, 0);
}

TEST_F(ModuleManagerTest, ScanOnAddConfigProperty)
{
    auto manager = ModuleManager("[[none]]");
    auto options = Dict<IString, IBaseObject>({{"ModuleManager", Dict<IString, IBaseObject>({{"ScanOnAdd", False}})}});
    const auto context = Context(nullptr, Logger(), nullptr, manager, nullptr, options);

    auto module = createWithImplementation<IModule, MockModuleInternal>();
    manager.addModule(module);
    auto impl = reinterpret_cast<MockModuleInternal*>(module.getObject());
    auto utils = manager.asPtr<IModuleManagerUtils>();

    // the default config follows the option; the property overrides it per call
    auto config = OPENDAQ_SUPPRESS_DEPRECATED(utils.createDefaultAddDeviceConfig());
    PropertyObjectPtr general = config.getPropertyValue("General");
    ASSERT_EQ(static_cast<bool>(general.getPropertyValue("ScanOnAdd")), false);

    utils.createDevice("daqmock://device", nullptr, config);
    ASSERT_EQ(impl->scanCount, 0);

    general.setPropertyValue("ScanOnAdd", True);
    utils.createDevice("daqmock://device", nullptr, config);
    ASSERT_EQ(impl->scanCount, 1);
}

TEST_F(ModuleManagerTest, ScanOnAddDefaultEnabled)
{
    auto manager = ModuleManager("[[none]]");
    const auto context = Context(nullptr, Logger(), nullptr, manager, nullptr);

    auto module = createWithImplementation<IModule, MockModuleInternal>();
    manager.addModule(module);
    auto impl = reinterpret_cast<MockModuleInternal*>(module.getObject());
    auto utils = manager.asPtr<IModuleManagerUtils>();

    auto config = OPENDAQ_SUPPRESS_DEPRECATED(utils.createDefaultAddDeviceConfig());
    PropertyObjectPtr general = config.getPropertyValue("General");
    ASSERT_EQ(static_cast<bool>(general.getPropertyValue("ScanOnAdd")), true);

    general.setPropertyValue("ScanOnAdd", False);
    utils.createDevice("daqmock://device", nullptr, config);
    ASSERT_EQ(impl->scanCount, 0);

    utils.createDevice("daqmock://device", nullptr);
    ASSERT_EQ(impl->scanCount, 1);
}

TEST_F(ModuleManagerTest, CreateDeviceTakesConnectionStringOfAddDeviceConfig)
{
    auto manager = ModuleManager("[[none]]");
    const auto context = Context(nullptr, Logger(), nullptr, manager, nullptr);

    auto module = createWithImplementation<IModule, MockModuleInternal>();
    manager.addModule(module);
    auto impl = reinterpret_cast<MockModuleInternal*>(module.getObject());
    auto utils = manager.asPtr<IModuleManagerUtils>();

    const PropertyObjectPtr config = utils.createAddDeviceConfig(DeviceInfo("daqmock://device/path?Option=1"));
    utils.createDevice("", nullptr, config);
    ASSERT_EQ(impl->lastConnectionString, "daqmock://device/path");

    impl->lastConnectionString = nullptr;
    utils.createDevice("daqmock://device/path", nullptr, config);
    ASSERT_EQ(impl->lastConnectionString, "daqmock://device/path");

    ASSERT_THROW(utils.createDevice("daqmock://device", nullptr, config), InvalidParameterException);
    ASSERT_THROW(utils.createDevice("daqmock://device/path?Option=1", nullptr, config), InvalidParameterException);

    const PropertyObjectPtr withRootPath = utils.createAddDeviceConfig(DeviceInfo("daqmock://device/"));
    utils.createDevice("daqmock://device", nullptr, withRootPath);
    ASSERT_EQ(impl->lastConnectionString, "daqmock://device/");

    const PropertyObjectPtr withoutPath = utils.createAddDeviceConfig(DeviceInfo("daqmock://device"));
    utils.createDevice("daqmock://device/", nullptr, withoutPath);
    ASSERT_EQ(impl->lastConnectionString, "daqmock://device");

    const PropertyObjectPtr withoutConnectionString = utils.createAddDeviceConfig(DeviceInfo("daqmock://"));
    ASSERT_THROW(utils.createDevice("", nullptr, withoutConnectionString), ArgumentNullException);
    ASSERT_THROW(utils.createDevice(nullptr, nullptr), ArgumentNullException);
}

TEST_F(ModuleManagerTest, ParallelDeviceCreationSuccess)
{
    auto manager = ModuleManager("[[none]]");
    auto options = Dict<IString, IBaseObject>({{"ModuleManager", Dict<IString, IBaseObject>({{"AddDeviceRescanTimer", 100000}})}});
    const auto context = Context(nullptr, Logger(), nullptr, manager, nullptr, options);

    auto module = createWithImplementation<IModule, MockModuleInternal>();
    manager.addModule(module);
    auto impl = reinterpret_cast<MockModuleInternal*>(module.getObject());
    auto utils = manager.asPtr<IModuleManagerUtils>();

    auto connectionArgs = Dict<IString, IPropertyObject>({{"daqmock://1", nullptr}, {"daqmock://2", nullptr}});
    DictPtr<IString, IDevice> devices;
    ASSERT_NO_THROW(devices = utils.createDevices(connectionArgs, nullptr));
    ASSERT_EQ(devices.getCount(), 2u);
    ASSERT_EQ(impl->scanCount, 1);

    devices = Dict<IString, IDevice>();
    ASSERT_EQ(utils->createDevices(&devices, connectionArgs, nullptr), OPENDAQ_SUCCESS);

    auto errCodes = Dict<IString, IInteger>();
    auto errorInfos = Dict<IString, IErrorInfo>();
    ASSERT_NO_THROW(devices = utils.createDevices(connectionArgs, nullptr, errCodes, errorInfos));
    ASSERT_EQ(devices.getCount(), 2u);
    ASSERT_EQ(errCodes.getCount(), 2u);
    ASSERT_EQ(errorInfos.getCount(), 2u);

    ASSERT_EQ(errCodes.get("daqmock://1"), OPENDAQ_SUCCESS);
    ASSERT_EQ(errCodes.get("daqmock://2"), OPENDAQ_SUCCESS);
    ASSERT_FALSE(errorInfos.get("daqmock://1").assigned());
    ASSERT_FALSE(errorInfos.get("daqmock://2").assigned());
}

TEST_F(ModuleManagerTest, ParallelDeviceCreationPartialSuccess)
{
    auto manager = ModuleManager("[[none]]");
    auto options = Dict<IString, IBaseObject>({{"ModuleManager", Dict<IString, IBaseObject>({{"AddDeviceRescanTimer", 100000}})}});
    const auto context = Context(nullptr, Logger(), nullptr, manager, nullptr, options);

    auto module = createWithImplementation<IModule, MockModuleInternal>();
    manager.addModule(module);
    auto impl = reinterpret_cast<MockModuleInternal*>(module.getObject());
    auto utils = manager.asPtr<IModuleManagerUtils>();

    auto connectionArgs = Dict<IString, IPropertyObject>({{"daqmock://1", nullptr},
                                                          {"daqmock://invalid_arg", nullptr},
                                                          {"daqmock://general_error", nullptr}});
    DictPtr<IString, IDevice> devices;
    ASSERT_NO_THROW(devices = utils.createDevices(connectionArgs, nullptr));
    ASSERT_EQ(devices.getCount(), 3u);
    ASSERT_EQ(impl->scanCount, 1);

    devices = Dict<IString, IDevice>();
    ASSERT_EQ(utils->createDevices(&devices, connectionArgs, nullptr), OPENDAQ_PARTIAL_SUCCESS);

    auto errCodes = Dict<IString, IInteger>();
    auto errorInfos = Dict<IString, IErrorInfo>();
    ASSERT_NO_THROW(devices = utils.createDevices(connectionArgs, nullptr, errCodes, errorInfos));
    ASSERT_EQ(devices.getCount(), 3u);
    ASSERT_EQ(errCodes.getCount(), 3u);
    ASSERT_EQ(errorInfos.getCount(), 3u);

    ASSERT_EQ(errCodes.get("daqmock://1"), OPENDAQ_SUCCESS);
    ASSERT_EQ(errCodes.get("daqmock://invalid_arg"), OPENDAQ_ERR_INVALID_ARGUMENT);
    ASSERT_EQ(errCodes.get("daqmock://general_error"), OPENDAQ_ERR_GENERALERROR);
    ASSERT_FALSE(errorInfos.get("daqmock://1").assigned());
    ASSERT_TRUE(errorInfos.get("daqmock://invalid_arg").assigned());
    ASSERT_TRUE(errorInfos.get("daqmock://general_error").assigned());
}

TEST_F(ModuleManagerTest, ParallelDeviceCreationFailure)
{
    auto manager = ModuleManager("[[none]]");
    auto options = Dict<IString, IBaseObject>({{"ModuleManager", Dict<IString, IBaseObject>({{"AddDeviceRescanTimer", 100000}})}});
    const auto context = Context(nullptr, Logger(), nullptr, manager, nullptr, options);

    auto module = createWithImplementation<IModule, MockModuleInternal>();
    manager.addModule(module);
    auto utils = manager.asPtr<IModuleManagerUtils>();

    ASSERT_THROW_MSG(utils.createDevices(Dict<IString, IPropertyObject>(), nullptr), InvalidParameterException, "None connection arguments provided");

    auto connectionArgs = Dict<IString, IPropertyObject>({{"daqmock://general_error", nullptr}});
    DictPtr<IString, IDevice> devices;
    auto errCodes = Dict<IString, IInteger>();
    auto errorInfos = Dict<IString, IErrorInfo>();

    ASSERT_ERROR_CODE_EQ(utils->createDevices(&devices, connectionArgs, nullptr, errCodes, errorInfos), OPENDAQ_ERR_GENERALERROR);
    ASSERT_EQ(devices.getCount(), 1u);
    ASSERT_EQ(errCodes.getCount(), 1u);
    ASSERT_EQ(errorInfos.getCount(), 1u);
    ASSERT_TRUE(devices.hasKey("daqmock://general_error"));
    ASSERT_TRUE(errCodes.hasKey("daqmock://general_error"));
    ASSERT_TRUE(errorInfos.hasKey("daqmock://general_error"));

    ObjectPtr<IErrorInfo> errorInfo = errorInfos.get("daqmock://general_error");
    ASSERT_EQ(errCodes.get("daqmock://general_error"), OPENDAQ_ERR_GENERALERROR);
    ASSERT_TRUE(errorInfo.assigned());
    // TODO search for substring within the backtrace information
//    StringPtr message;
//    errorInfo->getMessage(&message);
//    ASSERT_TRUE(message.toStdString().find("abc123") != std::string::npos);
}

// Reports the same device as other instances, through a protocol of its own and hidden or not, as two discovery modules can.
class GroupedDeviceModule : public MockModuleImpl
{
public:
    GroupedDeviceModule(std::string protocolId, bool hidden)
        : protocolId(std::move(protocolId))
        , hidden(hidden)
    {
    }

    daq::ErrCode INTERFACE_FUNC getAvailableDevices(daq::IList** availableDevices) override
    {
        auto info = DeviceInfo("daq" + protocolId + "://dev");
        info.setManufacturer("openDAQ");
        info.setSerialNumber("grouped");
        info.setPropertyValue("hidden", hidden);
        info.asPtr<IDeviceInfoInternal>().addServerCapability(ServerCapability(protocolId, protocolId, ProtocolType::Configuration));
        *availableDevices = List<IDeviceInfo>(info).detach();
        return OPENDAQ_SUCCESS;
    }

private:
    std::string protocolId;
    bool hidden;
};

// A device that the first module reports as hidden stays available when the second module reports it as visible
TEST_F(ModuleManagerTest, GroupedDeviceIsVisibleWhenOneModuleReportsItVisible)
{
    auto manager = ModuleManager("[[none]]");
    const auto context = Context(nullptr, Logger(), nullptr, manager, nullptr);
    manager.addModule(createWithImplementation<IModule, GroupedDeviceModule>("first", true));
    manager.addModule(createWithImplementation<IModule, GroupedDeviceModule>("second", false));

    ASSERT_EQ(manager.asPtr<IModuleManagerUtils>().getAvailableDevices().getCount(), 1u);
}

class TypesTestModule : public MockModuleImpl
{
public:
    explicit TypesTestModule(const StringPtr& id = "types_test")
        : MockModuleImpl(id)
    {
    }

    daq::ErrCode INTERFACE_FUNC getAvailableDeviceTypes(daq::IDict** types) override
    {
        if (failDeviceTypes)
            return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_GENERALERROR, "no device types");
        *types = deviceTypes.addRefAndReturn();
        return OPENDAQ_SUCCESS;
    }

    daq::ErrCode INTERFACE_FUNC getAvailableStreamingTypes(daq::IDict** types) override
    {
        *types = streamingTypes.addRefAndReturn();
        return OPENDAQ_SUCCESS;
    }

    daq::ErrCode INTERFACE_FUNC getAvailableDevices(daq::IList** devices) override
    {
        *devices = availableDevices.addRefAndReturn();
        return OPENDAQ_SUCCESS;
    }

    daq::ErrCode INTERFACE_FUNC createDevice2(daq::IDevice** device, daq::IComponent* /*parent*/, daq::IConnectionParams* params) override
    {
        const auto paramsPtr = ConnectionParamsPtr::Borrow(params);
        createdConnectionStrings.pushBack(paramsPtr.getConnectionString());
        createdConfigs.pushBack(paramsPtr.getConfig());
        lastLoginParameters = paramsPtr.getLoginParameters();
        lastTransportOption = paramsPtr.getTransportOption();
        lastPortExplicit = paramsPtr.getPortExplicit();
        if (returnDevices)
            *device = createWithImplementation<IDevice, ScanTestDevice>(NullContext(), nullptr, String("dev")).detach();
        return OPENDAQ_SUCCESS;
    }

    daq::ErrCode INTERFACE_FUNC createStreaming2(daq::IStreaming** streaming, daq::IConnectionParams* params) override
    {
        const auto paramsPtr = ConnectionParamsPtr::Borrow(params);
        *streaming = nullptr;
        createdConnectionStrings.pushBack(paramsPtr.getConnectionString());
        createdConfigs.pushBack(paramsPtr.getConfig());
        lastTransportOption = paramsPtr.getTransportOption();
        lastPortExplicit = paramsPtr.getPortExplicit();
        return OPENDAQ_SUCCESS;
    }

    void addDeviceType(const StringPtr& id,
                       const PropertyObjectPtr& config,
                       DeviceKind kind = DeviceKind::Adapter,
                       const DictPtr<IString, ITransportOption>& transportOptions = nullptr)
    {
        auto builder = DeviceTypeBuilder().setId(id).setName(id).setConnectionStringPrefix(id);
        if (kind != DeviceKind::Unspecified)
            builder.setDeviceKind(kind);
        if (config.assigned())
            builder.setDefaultConfig(config);
        if (transportOptions.assigned())
            builder.setAvailableTransportOptions(transportOptions);
        deviceTypes.set(id, builder.build());
    }

    void addStreamingType(const StringPtr& id,
                          const StringPtr& linkedId,
                          const PropertyObjectPtr& config,
                          const DictPtr<IString, ITransportOption>& transportOptions = nullptr)
    {
        auto builder = StreamingTypeBuilder().setId(id).setName(id).setConnectionStringPrefix(id);
        if (transportOptions.assigned())
            builder.setAvailableTransportOptions(transportOptions);
        if (linkedId.assigned() && linkedId.getLength() > 0)
        {
            auto linkedBuilder = DeviceTypeBuilder().setId(linkedId).setName(linkedId).setConnectionStringPrefix(linkedId);
            if (config.assigned())
                linkedBuilder.setDefaultConfig(config);
            builder.setLinkedDeviceType(linkedBuilder.build());
        }
        else if (config.assigned())
        {
            builder.setDefaultConfig(config);
        }
        streamingTypes.set(id, builder.build());
    }

    DictPtr<IString, IDeviceType> deviceTypes = Dict<IString, IDeviceType>();
    DictPtr<IString, IStreamingType> streamingTypes = Dict<IString, IStreamingType>();
    ListPtr<IString> createdConnectionStrings = List<IString>();
    ListPtr<IPropertyObject> createdConfigs = List<IPropertyObject>();
    ListPtr<IDeviceInfo> availableDevices = List<IDeviceInfo>();
    bool failDeviceTypes = false;
    bool returnDevices = false;
    LoginParametersPtr lastLoginParameters;
    TransportOptionPtr lastTransportOption;
    Bool lastPortExplicit = False;
};

class ModuleManagerTypesTest : public ModuleManagerTest
{
protected:
    ModuleManagerTypesTest()
        : manager(ModuleManager("[[none]]"))
    {
        manager.loadModules(NullContext());
    }

    static PropertyObjectPtr deviceConfig()
    {
        auto nested = PropertyObject();
        nested.addProperty(IntProperty("A", 1));
        nested.addProperty(StringProperty("B", "b"));

        auto config = PropertyObject();
        config.addProperty(StringProperty("Host", "localhost"));
        config.addProperty(IntProperty("Port", 7420));
        config.addProperty(ObjectProperty("Nested", nested));
        return config;
    }

    static PropertyObjectPtr streamingConfig()
    {
        auto nested = PropertyObject();
        nested.addProperty(IntProperty("A", 1));

        auto config = PropertyObject();
        config.addProperty(IntProperty("Port", 7420));
        config.addProperty(ObjectProperty("Nested", nested));
        return config;
    }

    struct TypesModule
    {
        ModulePtr module;
        TypesTestModule* impl;
    };

    static TypesModule makeModule(const std::string& id = "types_test")
    {
        auto* impl = new TypesTestModule(id);
        IModule* intf = impl;
        return {ModulePtr(intf), impl};
    }

    // Adds the module; returns an empty string on success, else the error message
    std::string tryAdd(const ModulePtr& module)
    {
        const ErrCode errCode = manager->addModule(module);
        if (OPENDAQ_SUCCEEDED(errCode))
        {
            ObjectPtr<IErrorInfo> errorInfo;
            daqGetErrorInfo(&errorInfo);
            EXPECT_FALSE(errorInfo.assigned()) << "error info left set by a successful add";
            daqClearErrorInfo();
            EXPECT_TRUE(isAdded(module));
            return {};
        }

        EXPECT_EQ(errCode, OPENDAQ_ERR_MODULE_LOAD_FAILED);
        EXPECT_FALSE(isAdded(module));

        ObjectPtr<IErrorInfo> errorInfo;
        daqGetErrorInfo(&errorInfo);
        daqClearErrorInfo();
        StringPtr message;
        if (errorInfo.assigned())
            errorInfo->getMessage(&message);
        return message.assigned() ? message.toStdString() : std::string("<no message>");
    }

    bool isAdded(const ModulePtr& module)
    {
        for (const auto& m : manager.getModules())
            if (m == module)
                return true;
        return false;
    }

    static void expectContains(const std::string& message, const std::string& part)
    {
        EXPECT_NE(message.find(part), std::string::npos) << "\"" << part << "\" not in: " << message;
    }

    ModuleManagerPtr manager;
};

TEST_F(ModuleManagerTypesTest, LinkToUnknownDeviceTypeRejected)
{
    auto lib = makeModule("link_test_unknown");
    auto* impl = lib.impl;
    impl->addDeviceType("dev", deviceConfig());
    impl->addStreamingType("str", "other", streamingConfig());

    const auto message = tryAdd(lib.module);
    expectContains(message, R"(Module with id "link_test_unknown")");
    expectContains(message, R"(streaming type "str")");
    expectContains(message, R"(device type "other")");
    expectContains(message, "does not provide");
}

TEST_F(ModuleManagerTypesTest, LinkToDeviceTypeOfAnotherModuleRejected)
{
    auto deviceLib = makeModule("device_module");
    auto* deviceModule = deviceLib.impl;
    deviceModule->addDeviceType("dev", deviceConfig());
    ASSERT_EQ(tryAdd(deviceLib.module), "");

    auto streamingLib = makeModule("streaming_module");
    auto* streamingModule = streamingLib.impl;
    streamingModule->addStreamingType("str", "dev", streamingConfig());

    const auto message = tryAdd(streamingLib.module);
    expectContains(message, R"(Module with id "streaming_module")");
    expectContains(message, R"(device type "dev", which the module does not provide)");
}

TEST_F(ModuleManagerTypesTest, DeviceTypesNotListedRejected)
{
    auto lib = makeModule();
    auto* impl = lib.impl;
    impl->addStreamingType("str", "dev", streamingConfig());
    impl->failDeviceTypes = true;

    expectContains(tryAdd(lib.module), "device types cannot be listed");
}

TEST_F(ModuleManagerTypesTest, UnlinkedStreamingTypesUnaffected)
{
    auto streaming = PropertyObject();
    streaming.addProperty(StringProperty("Port", "7420"));
    streaming.addProperty(BoolProperty("OnlyHere", true));

    auto lib = makeModule();
    auto* impl = lib.impl;
    impl->addDeviceType("dev", deviceConfig());
    impl->addStreamingType("str", "", streaming);
    impl->addStreamingType("str2", nullptr, nullptr);
    impl->failDeviceTypes = true;

    ASSERT_EQ(tryAdd(lib.module), "");
}

TEST_F(ModuleManagerTypesTest, StreamingTypesNotImplementedUnaffected)
{
    // MockModuleImpl::getAvailableStreamingTypes fails with OPENDAQ_ERR_NOTIMPLEMENTED
    const auto module = createWithImplementation<IModule, MockModuleImpl>(String("not_implemented"));
    ASSERT_EQ(manager->addModule(module), OPENDAQ_SUCCESS);

    ObjectPtr<IErrorInfo> errorInfo;
    daqGetErrorInfo(&errorInfo);
    ASSERT_FALSE(errorInfo.assigned());
    ASSERT_TRUE(isAdded(module));
}

TEST_F(ModuleManagerTypesTest, OneBadLinkRejectsModule)
{
    auto lib = makeModule();
    auto* impl = lib.impl;
    impl->addDeviceType("dev", deviceConfig());
    impl->addStreamingType("good", "dev", streamingConfig());
    impl->addStreamingType("bad", "other", streamingConfig());

    expectContains(tryAdd(lib.module), R"(streaming type "bad")");
}

TEST_F(ModuleManagerTypesTest, UnspecifiedDeviceKindLogsInfo)
{
    const auto sink = LastMessageLoggerSink();
    sink.setLevel(LogLevel::Info);
    const LastMessageLoggerSinkPrivatePtr lastMessage = sink;
    manager = ModuleManager("[[none]]");
    manager.loadModules(Context(nullptr, LoggerWithSinks(List<ILoggerSink>(sink)), TypeManager(), nullptr, nullptr));

    auto lib = makeModule();
    lib.impl->addDeviceType("unspecdev", nullptr, DeviceKind::Unspecified);
    lib.impl->addDeviceType("extdev", nullptr, DeviceKind::Adapter);
    ASSERT_EQ(tryAdd(lib.module), "");

    bool logged = false;
    while (!logged && lastMessage.waitForMessage(1000))
        logged = lastMessage.getLastMessage().toStdString().find(R"(Device type "unspecdev")") != std::string::npos;
    ASSERT_TRUE(logged);
}

TEST_F(ModuleManagerTypesTest, ReservedStreamingTypeIdLogsWarning)
{
    const auto sink = LastMessageLoggerSink();
    sink.setLevel(LogLevel::Warn);
    const LastMessageLoggerSinkPrivatePtr lastMessage = sink;
    manager = ModuleManager("[[none]]");
    manager.loadModules(Context(nullptr, LoggerWithSinks(List<ILoggerSink>(sink)), TypeManager(), nullptr, nullptr));

    auto lib = makeModule();
    lib.impl->addDeviceType("mockdev", nullptr, DeviceKind::Mirrored);
    lib.impl->addStreamingType("StreamingTopology", "mockdev", nullptr);
    lib.impl->addStreamingType("mockstr", "mockdev", nullptr);
    ASSERT_EQ(tryAdd(lib.module), "");

    const auto config = manager.asPtr<IModuleManagerUtils>().createAddDeviceConfig(DeviceInfo("mockdev://"));
    const auto options = config.getStreamingOptions();
    ASSERT_EQ(options.getAvailableStreamingConfigs().getKeyList(), List<IString>("mockstr"));

    bool logged = false;
    while (!logged && lastMessage.waitForMessage(1000))
        logged =
            lastMessage.getLastMessage().toStdString().find(R"(Streaming type ID "StreamingTopology" is reserved)") != std::string::npos;
    ASSERT_TRUE(logged);
}

TEST_F(ModuleManagerTypesTest, DeviceKindChecksParent)
{
    auto lib = makeModule();
    lib.impl->addDeviceType("rootdev", nullptr, DeviceKind::Root);
    lib.impl->addDeviceType("extdev", nullptr, DeviceKind::Adapter);
    lib.impl->addDeviceType("mirdev", nullptr, DeviceKind::Mirrored);
    lib.impl->addDeviceType("unspecdev", nullptr, DeviceKind::Unspecified);
    ASSERT_EQ(tryAdd(lib.module), "");

    const ModuleManagerUtilsPtr utils = manager;
    const auto parent = Component(NullContext(), nullptr, "parent");
    const auto create = [&utils](const char* connectionString, const ComponentPtr& owner)
    {
        DevicePtr device;
        const ErrCode errCode = utils->createDevice(&device, String(connectionString), owner, nullptr);
        daqClearErrorInfo();
        return errCode;
    };

    ASSERT_EQ(create("rootdev://x", parent), OPENDAQ_ERR_INVALIDPARAMETER);
    ASSERT_EQ(create("extdev://x", nullptr), OPENDAQ_ERR_INVALIDPARAMETER);
    ASSERT_EQ(create("mirdev://x", nullptr), OPENDAQ_ERR_INVALIDPARAMETER);
    ASSERT_EQ(lib.impl->createdConnectionStrings.getCount(), 0u);

    ASSERT_EQ(create("rootdev://x", nullptr), OPENDAQ_SUCCESS);
    ASSERT_EQ(create("extdev://x", parent), OPENDAQ_SUCCESS);
    ASSERT_EQ(create("mirdev://x", parent), OPENDAQ_SUCCESS);
    ASSERT_EQ(create("unspecdev://x", nullptr), OPENDAQ_SUCCESS);
    ASSERT_EQ(create("unspecdev://x", parent), OPENDAQ_SUCCESS);
    ASSERT_EQ(lib.impl->createdConnectionStrings.getCount(), 5u);
}

TEST_F(ModuleManagerTypesTest, RootKindNotListed)
{
    auto lib = makeModule();
    lib.impl->addDeviceType("rootdev", nullptr, DeviceKind::Root);
    lib.impl->addDeviceType("extdev", nullptr, DeviceKind::Adapter);
    for (const auto& prefix : {"rootdev", "extdev"})
    {
        const auto info = DeviceInfo(std::string(prefix) + "://10.0.0.5");
        info.setDeviceType(lib.impl->deviceTypes.get(prefix));
        lib.impl->availableDevices.pushBack(info);
    }
    lib.impl->availableDevices.pushBack(DeviceInfo("rootdev://untyped"));
    ASSERT_EQ(tryAdd(lib.module), "");

    std::set<std::string> listed;
    for (const auto& info : manager.asPtr<IModuleManagerUtils>().getAvailableDevices())
        listed.insert(info.getConnectionString());

    const std::set<std::string> expected{"extdev://10.0.0.5", "rootdev://untyped"};
    ASSERT_EQ(listed, expected);
}

class ModuleManagerAddConfigTest : public ModuleManagerTypesTest
{
protected:
    ModuleManagerAddConfigTest()
    {
        auto lib = makeModule("add_config");
        module = lib.impl;
        module->addDeviceType("mockdev", deviceConfig(), DeviceKind::Mirrored);
        module->addDeviceType("extdev", nullptr, DeviceKind::Adapter);
        module->addDeviceType("unlinked", nullptr, DeviceKind::Mirrored);
        module->addDeviceType("rootdev", nullptr, DeviceKind::Root);
        module->addStreamingType("mockstr", "mockdev", deviceConfig());
        module->addStreamingType("free", nullptr, streamingConfig());
        manager->addModule(lib.module);
    }

    struct Cap
    {
        std::string prefix;
        ProtocolType type;
        std::string protocolId = "";
        DictPtr<IString, ITransportOption> transportOptions = nullptr;
    };

    using Caps = std::vector<Cap>;
    using Strs = std::vector<std::string>;

    static constexpr auto cfg = ProtocolType::Configuration;
    static constexpr auto streaming = ProtocolType::Streaming;
    static constexpr auto both = ProtocolType::ConfigurationAndStreaming;

    static DictPtr<IString, ITransportOption> typeTransportOptions()
    {
        return TransportOptionsById({TestTransportOption("plain", 7420), TestTransportOption("ws-tls", 7421, SecurityMode::Encrypted)});
    }

    static DeviceInfoConfigPtr deviceInfo(const std::string& connectionString, const Caps& capabilities = {})
    {
        auto info = DeviceInfo(connectionString);
        for (size_t i = 0; i < capabilities.size(); ++i)
        {
            const auto& cap = capabilities[i];
            const auto id = cap.protocolId.empty() ? cap.prefix + std::to_string(i) : cap.protocolId;
            auto capability = ServerCapability(id, id, cap.type).setPrefix(cap.prefix).setConnectionString(cap.prefix + "://" + id);
            if (cap.transportOptions.assigned())
                capability.setAvailableTransportOptions(cap.transportOptions);
            info.asPtr<IDeviceInfoInternal>().addServerCapability(capability);
        }
        return info;
    }

    ErrCode create(const DeviceInfoPtr& info, const StringPtr& prefix, AddDeviceConfigPtr& config, const DevicePtr& parent = nullptr)
    {
        IAddDeviceConfig* raw = nullptr;
        const ErrCode errCode = manager.asPtr<IModuleManagerUtils>()->createAddDeviceConfig(&raw, info, prefix, parent);
        config = AddDeviceConfigPtr::Adopt(raw);
        daqClearErrorInfo();
        return errCode;
    }

    AddDeviceConfigPtr create(const DeviceInfoPtr& info, const StringPtr& prefix = nullptr, const DevicePtr& parent = nullptr)
    {
        AddDeviceConfigPtr config;
        EXPECT_EQ(create(info, prefix, config, parent), OPENDAQ_SUCCESS);
        return config;
    }

    static std::vector<std::string> listed(const AddDeviceConfigPtr& config)
    {
        std::vector<std::string> ids;
        const auto options = config.getStreamingOptions();
        if (!options.assigned())
            return ids;

        for (const auto& [id, _] : options.getAvailableStreamingConfigs())
            ids.push_back(id);
        return ids;
    }

    std::string selected(const AddDeviceConfigPtr& config)
    {
        const auto availableTypes = manager.asPtr<IModuleManagerUtils>().getAvailableStreamingTypes();
        auto streamingTypes = Dict<IString, IStreamingType>();
        for (const auto& id : listed(config))
            streamingTypes.set(id, availableTypes.get(id));

        const auto streamingType = selectStreamingType(streamingTypes, config.getDeviceType());
        return streamingType.assigned() ? streamingType.getId().toStdString() : "";
    }

    TypesTestModule* module = nullptr;
};

TEST_F(ModuleManagerAddConfigTest, DiscoveredDeviceType)
{
    struct Row
    {
        Caps caps;
        std::string expectedDevice;
    };

    const std::vector<Row> rows = {
        {{{"extdev", cfg}, {"mockdev", cfg}}, "mockdev"},
        {{{"unlinked", cfg}, {"mockdev", both}}, "unlinked"},
        {{{"unloaded", both}, {"extdev", cfg}}, "extdev"},
        {{{"rootdev", both}, {"extdev", cfg}}, "extdev"},
        {{{"mockdev", both}, {"extdev", cfg, "OpenDAQNativeConfiguration"}}, "extdev"},
    };

    for (const auto& row : rows)
        ASSERT_EQ(create(deviceInfo("daq://x", row.caps)).getDeviceType().getId(), row.expectedDevice);

    AddDeviceConfigPtr config;
    ASSERT_EQ(create(deviceInfo("daq://x", {{"unloaded", both}}), nullptr, config), OPENDAQ_ERR_NOTFOUND);
    ASSERT_EQ(create(deviceInfo("daq://x", Caps{}), nullptr, config), OPENDAQ_ERR_NOTFOUND);
}

TEST_F(ModuleManagerAddConfigTest, SmartConnectionString)
{
    const std::vector<std::pair<std::string, Caps>> discovered = {
        {"typed", {{"unloaded", both}, {"extdev", cfg}}},
        {"root", {{"rootdev", cfg}, {"extdev", cfg}}},
        {"unloaded", {{"unloaded", both}}},
        {"00:11:22:33:44:55", {{"extdev", cfg}}},
    };

    for (const auto& [serial, caps] : discovered)
    {
        const auto info = deviceInfo("x://" + serial, caps);
        info.setManufacturer("m");
        info.setSerialNumber(serial);
        module->availableDevices.pushBack(info);
    }

    const auto unprefixed = DeviceInfo("x://unprefixed");
    unprefixed.setManufacturer("m");
    unprefixed.setSerialNumber("unprefixed");
    unprefixed.asPtr<IDeviceInfoInternal>().addServerCapability(
        ServerCapability("unprefixed", "unprefixed", cfg).setConnectionString("extdev://unprefixed"));
    module->availableDevices.pushBack(unprefixed);

    const ModuleManagerUtilsPtr utils = manager;
    const auto parent = Component(NullContext(), nullptr, "parent");
    const auto create = [&utils](const char* connectionString, const ComponentPtr& owner)
    {
        DevicePtr device;
        const ErrCode errCode = utils->createDevice(&device, String(connectionString), owner, nullptr);
        daqClearErrorInfo();
        return errCode;
    };

    ASSERT_EQ(create("daq://m_typed", parent), OPENDAQ_SUCCESS);
    ASSERT_EQ(create("daq://m_root", parent), OPENDAQ_SUCCESS);
    ASSERT_EQ(create("daq://m_root", nullptr), OPENDAQ_SUCCESS);
    ASSERT_EQ(create("daq://m_unprefixed", parent), OPENDAQ_SUCCESS);
    ASSERT_EQ(create("daq://m_00:11:22:33:44:55", parent), OPENDAQ_SUCCESS);
    ASSERT_EQ(create("daq://m_unloaded", parent), OPENDAQ_ERR_NOTFOUND);
    ASSERT_EQ(module->createdConnectionStrings,
              List<IString>("extdev://extdev1", "extdev://extdev1", "rootdev://rootdev0", "extdev://unprefixed", "extdev://extdev0"));
}

TEST_F(ModuleManagerAddConfigTest, SmartReachabilityWinsOverPrimaryAddressType)
{
    using Status = AddressReachabilityStatus;

    auto capability = ServerCapability("extdev0", "extdev0", cfg).setPrefix("extdev");
    for (const auto* type : {"IPv4", "IPv6"})
        capability.addAddressInfo(
            AddressInfoBuilder().setAddress(type).setConnectionString(std::string("extdev://") + type).setType(type).build());

    const auto info = DeviceInfo("daq://m_s");
    info.setManufacturer("m");
    info.setSerialNumber("s");
    info.asPtr<IDeviceInfoInternal>().addServerCapability(capability);
    module->availableDevices.pushBack(info);

    const auto config = create(info);
    config.setPrimaryAddressType(AddressType::IPv6);
    config.setScanOnAdd(false);

    struct Row
    {
        Status ipv4;
        Status ipv6;
        std::string expected;
    };

    const std::vector<Row> rows = {
        {Status::Reachable, Status::Unknown, "extdev://IPv4"},
        {Status::Unreachable, Status::Unreachable, "extdev://IPv6"},
    };

    const ModuleManagerUtilsPtr utils = manager;
    utils.getAvailableDevices();

    const auto parent = Component(NullContext(), nullptr, "parent");
    for (const auto& row : rows)
    {
        for (const auto& addressInfo : capability.getAddressInfo())
            addressInfo.asPtr<IAddressInfoPrivate>().setReachabilityStatusPrivate((addressInfo.getType() == "IPv4") ? row.ipv4 : row.ipv6);

        utils.createDevice("", parent, config);
        ASSERT_EQ(module->createdConnectionStrings[module->createdConnectionStrings.getCount() - 1], row.expected);
    }
}

TEST_F(ModuleManagerAddConfigTest, DiscoveredExplicitPrefix)
{
    const auto info = deviceInfo("daq://x", {{"mockdev", cfg}, {"extdev", cfg}, {"unloaded", cfg}});

    ASSERT_EQ(create(info, "extdev").getDeviceType().getId(), "extdev");

    AddDeviceConfigPtr config;
    ASSERT_EQ(create(info, "free", config), OPENDAQ_ERR_NOTFOUND);
    ASSERT_EQ(create(info, "unloaded", config), OPENDAQ_ERR_NOTFOUND);
}

TEST_F(ModuleManagerAddConfigTest, DiscoveredStreamingTypes)
{
    struct Row
    {
        Caps caps;
        Strs expectedListed;
        std::string expectedSelected;
    };

    const std::vector<Row> rows = {
        {{{"mockdev", cfg}, {"free", streaming}, {"mockstr", both}, {"unloaded", streaming}}, {"free", "mockstr"}, "mockstr"},
        {{{"mockdev", cfg}, {"free", streaming}}, {"free"}, "free"},
        {{{"mockdev", cfg}, {"free", streaming}, {"free", both}}, {"free"}, "free"},
        {{{"mockdev", cfg}}, {}, ""},
    };

    for (const auto& row : rows)
    {
        const auto config = create(deviceInfo("daq://x", row.caps), "mockdev");
        ASSERT_EQ(listed(config), row.expectedListed);
        ASSERT_EQ(selected(config), row.expectedSelected);
    }
}

TEST_F(ModuleManagerAddConfigTest, ConnectionStringOnly)
{
    const auto bare = create(deviceInfo("mockdev://"));
    ASSERT_EQ(bare.getDeviceType().getId(), "mockdev");
    ASSERT_EQ(listed(bare), (Strs{"mockstr", "free"}));
    ASSERT_EQ(selected(bare), "mockstr");

    const auto withHost = create(deviceInfo("mockdev://192.168.0.1"), "mockdev");
    ASSERT_EQ(withHost.getDeviceType().getId(), "mockdev");

    const auto unlinked = create(deviceInfo("unlinked://"));
    ASSERT_EQ(listed(unlinked), (Strs{"mockstr", "free"}));
    ASSERT_EQ(selected(unlinked), "mockstr");

    AddDeviceConfigPtr config;
    ASSERT_EQ(create(deviceInfo("mockdev://"), "extdev", config), OPENDAQ_ERR_INVALIDPARAMETER);
    ASSERT_EQ(create(deviceInfo("unloaded://"), nullptr, config), OPENDAQ_ERR_NOTFOUND);
}

TEST_F(ModuleManagerAddConfigTest, NativeSelectedWithoutLinkedType)
{
    module->addStreamingType("OpenDAQNativeStreaming", nullptr, streamingConfig());

    ASSERT_EQ(selected(create(deviceInfo("unlinked://"))), "OpenDAQNativeStreaming");
    ASSERT_EQ(selected(create(deviceInfo("mockdev://"))), "mockstr");
    ASSERT_EQ(selected(create(deviceInfo("daq://x", {{"unlinked", cfg}, {"free", streaming}}))), "free");
}

TEST_F(ModuleManagerAddConfigTest, TransportConfigListsOptionsOfDiscoveredCapability)
{
    module->addDeviceType("tlsdev", nullptr, DeviceKind::Adapter, typeTransportOptions());

    const auto info = deviceInfo("daq://x", {{"tlsdev", cfg, "", TransportOptionsById({TestTransportOption("ws-tls", 8421)})}});
    const auto transportConfig = create(info, "tlsdev").getTransportConfig();
    ASSERT_EQ(transportConfig.getAvailableTransportOptions().getKeyList(), List<IString>("ws-tls"));
    ASSERT_EQ(transportConfig.getPort(), 8421);
}

TEST_F(ModuleManagerAddConfigTest, DiscoveredCapabilitiesAreFrozen)
{
    const auto options = TransportOptionsById({TestTransportOption("ws-tls", 8421), TestTransportOption("plain", 8420)});
    module->availableDevices.pushBack(deviceInfo("tlsdev://x", {{"tlsdev", cfg, "", options}}));

    const ModuleManagerUtilsPtr utils = manager;
    const ServerCapabilityConfigPtr capability = utils.getAvailableDevices()[0].getServerCapabilities()[0];
    ASSERT_TRUE(capability.isFrozen());
    ASSERT_EQ(capability.getAvailableTransportOptions().getKeyList(), List<IString>("ws-tls", "plain"));
    ASSERT_THROW(capability.setAvailableTransportOptions(TransportOptionsById({TestTransportOption("quic", 17425)})), FrozenException);
    ASSERT_THROW(capability.setPrefix("other"), FrozenException);
}

class ParentTypesTestDevice : public Device
{
public:
    ParentTypesTestDevice(const ContextPtr& ctx, const ComponentPtr& parent, const StringPtr& localId)
        : Device(ctx, parent, localId)
    {
    }

protected:
    DictPtr<IString, IDeviceType> onGetAvailableDeviceTypes() override
    {
        const auto type = DeviceTypeBuilder().setId("parentdev").setName("parentdev").setConnectionStringPrefix("parentdev").build();
        return Dict<IString, IDeviceType>({{"parentdev", type}});
    }
};

TEST_F(ModuleManagerAddConfigTest, ParentDeviceTypes)
{
    const DevicePtr parent = createWithImplementation<IDevice, ParentTypesTestDevice>(NullContext(), nullptr, "parent");
    const auto info = deviceInfo("daq://x", {{"mockdev", cfg}, {"parentdev", cfg}, {"free", streaming}});

    const auto config = create(info, nullptr, parent);
    ASSERT_EQ(config.getDeviceType().getId(), "parentdev");
    ASSERT_EQ(listed(config), (Strs{"free"}));
}

TEST_F(ModuleManagerAddConfigTest, ScanOnAddSeededFromModuleManager)
{
    ASSERT_TRUE(create(deviceInfo("mockdev://")).getScanOnAdd());

    auto disabled = ModuleManager("[[none]]");
    auto options = Dict<IString, IBaseObject>({{"ModuleManager", Dict<IString, IBaseObject>({{"ScanOnAdd", False}})}});
    const auto context = Context(nullptr, Logger(), nullptr, disabled, nullptr, options);

    auto lib = makeModule();
    lib.impl->addDeviceType("mockdev", nullptr);
    ASSERT_EQ(disabled->addModule(lib.module), OPENDAQ_SUCCESS);

    ASSERT_FALSE(disabled.asPtr<IModuleManagerUtils>().createAddDeviceConfig(deviceInfo("mockdev://")).getScanOnAdd());
}

TEST_F(ModuleManagerAddConfigTest, BoundConfigRejectsNonSerializedObject)
{
    ASSERT_THROW(manager.asPtr<IModuleManagerUtils>().createBoundAddDeviceConfig(String("{}")), InvalidTypeException);
}

TEST_F(ModuleManagerAddConfigTest, RootKindConfigRejected)
{
    AddDeviceConfigPtr config;
    ASSERT_EQ(create(deviceInfo("rootdev://"), nullptr, config), OPENDAQ_ERR_INVALIDPARAMETER);
    ASSERT_EQ(create(deviceInfo("daq://x", {{"rootdev", cfg}, {"extdev", cfg}}), "rootdev", config), OPENDAQ_ERR_INVALIDPARAMETER);
    ASSERT_EQ(create(deviceInfo("daq://x", {{"rootdev", cfg}}), nullptr, config), OPENDAQ_ERR_INVALIDPARAMETER);
}

TEST_F(ModuleManagerAddConfigTest, CreateDeviceChecksConfigBeforeConnecting)
{
    const ModuleManagerUtilsPtr utils = manager;
    const auto config = create(deviceInfo("mockdev://"));
    const auto createWith = [&utils, &config](const char* connectionString, const ComponentPtr& owner)
    {
        DevicePtr device;
        const ErrCode errCode = utils->createDevice(&device, String(connectionString), owner, config);
        daqClearErrorInfo();
        return errCode;
    };

    ASSERT_EQ(createWith("extdev://x", Component(NullContext(), nullptr, "parent")), OPENDAQ_ERR_INVALIDPARAMETER);
    ASSERT_EQ(createWith("mockdev://x", nullptr), OPENDAQ_ERR_INVALIDPARAMETER);
    ASSERT_EQ(module->createdConnectionStrings.getCount(), 0u);
}

TEST_F(ModuleManagerAddConfigTest, CreateDevicePassesBoundTypeConfigWithOptions)
{
    const ModuleManagerUtilsPtr utils = manager;
    const auto config = create(deviceInfo("mockdev://"));
    config.getTypeConfig().setPropertyValue("Host", "configured");

    utils.createDevice("mockdev://x?Port=1234", Component(NullContext(), nullptr, "parent"), config);

    ASSERT_EQ(module->createdConnectionStrings, List<IString>("mockdev://x"));
    const PropertyObjectPtr typeConfig = module->createdConfigs[0];
    ASSERT_EQ(typeConfig.getPropertyValue("Host"), "configured");
    ASSERT_EQ(typeConfig.getPropertyValue("Port"), 1234);
    ASSERT_EQ(config.getTypeConfig().getPropertyValue("Port"), 7420);
}

TEST_F(ModuleManagerAddConfigTest, CreateDeviceParsesConnectionString)
{
    const ModuleManagerUtilsPtr utils = manager;
    const auto parent = Component(NullContext(), nullptr, "parent");

    utils.createDevice("extdev://x:7421/path?Port=1", parent);
    ASSERT_EQ(module->createdConnectionStrings, List<IString>("extdev://x:7421/path"));
    ASSERT_FALSE(module->lastTransportOption.assigned());

    ASSERT_THROW(utils.createDevice("extdev://x?Port", parent), InvalidParameterException);
    ASSERT_EQ(module->createdConnectionStrings.getCount(), 1u);

    utils.createDevice("extdev://fe80::1?Port=1", parent);
    ASSERT_EQ(module->createdConnectionStrings[1], "extdev://fe80::1");
}

TEST_F(ModuleManagerAddConfigTest, CreateDeviceResolvesSmartForConfigType)
{
    const auto info = deviceInfo("daq://m_smart", {{"mockdev", cfg}, {"extdev", cfg}});
    info.setManufacturer("m");
    info.setSerialNumber("smart");
    module->availableDevices.pushBack(info);

    const ModuleManagerUtilsPtr utils = manager;
    const auto parent = Component(NullContext(), nullptr, "parent");

    utils.createDevice("", parent, create(info, "extdev"));
    ASSERT_EQ(module->createdConnectionStrings, List<IString>("extdev://extdev1"));

    DevicePtr device;
    ASSERT_EQ(utils->createDevice(&device, String("daq://m_smart"), parent, create(deviceInfo("unlinked://"))),
              OPENDAQ_ERR_NOTFOUND);
    daqClearErrorInfo();
}

TEST_F(ModuleManagerAddConfigTest, CreateDeviceStoresTheSelection)
{
    module->returnDevices = true;

    const ModuleManagerUtilsPtr utils = manager;
    const auto parent = Component(NullContext(), nullptr, "parent");
    const auto storedConfig = [&](const AddDeviceConfigPtr& config = nullptr)
    {
        const auto device = utils.createDevice(config.assigned() ? "" : "mockdev://dev", parent, config);
        return device.asPtr<IComponentPrivate>(true).getComponentConfig().asPtr<IAddDeviceConfig>();
    };

    ASSERT_EQ(storedConfig().getStreamingOptions().getStreamingType(), streaming_selection::Inherit);

    const AddDeviceConfigPtr config = utils.createAddDeviceConfig(deviceInfo("x://discovered", {{"mockdev", cfg}, {"free", streaming}}));
    ASSERT_EQ(config.getStreamingOptions().getStreamingType(), streaming_selection::Auto);
    const auto stored = storedConfig(config);
    ASSERT_EQ(stored.getStreamingOptions().getStreamingType(), streaming_selection::Auto);
    ASSERT_TRUE(listed(stored).empty());
}

TEST_F(ModuleManagerAddConfigTest, CreateAddDeviceConfigFromLegacyConfig)
{
    auto streamingSection = PropertyObject();
    streamingSection.addProperty(ObjectProperty("legacy_streaming", streamingConfig()));
    auto legacyConfig = PropertyObject();
    legacyConfig.addProperty(ObjectProperty("Device", PropertyObject()));
    legacyConfig.addProperty(ObjectProperty("Streaming", streamingSection));
    legacyConfig.addProperty(ObjectProperty("General", createLegacyGeneralConfig(False)));

    const ModuleManagerUtilsPtr utils = manager;
    const auto config = utils.createAddDeviceConfig(deviceInfo("mockdev://dev"), nullptr, nullptr, legacyConfig);

    ASSERT_FALSE(config.getScanOnAdd());
    const auto options = config.getStreamingOptions();
    ASSERT_EQ(options.getAvailableStreamingConfigs().getKeyList(), List<IString>("legacy_streaming"));
    ASSERT_FALSE(options.hasProperty("NestedStreamingReuse"));
    ASSERT_TRUE(utils.createAddDeviceConfig(deviceInfo("mockdev://dev")).getStreamingOptions().hasProperty("NestedStreamingReuse"));
}

TEST_F(ModuleManagerAddConfigTest, CreateDeviceSuppliesCredentialsOfConnectionString)
{
    auto config = PropertyObject();
    config.addProperty(StringProperty("Username", ""));
    config.addProperty(StringProperty("Password", ""));
    module->deviceTypes.set("authdev",
                            DeviceTypeBuilder()
                                .setId("authdev")
                                .setName("authdev")
                                .setConnectionStringPrefix("authdev")
                                .setDefaultConfig(config)
                                .addAuthenticationMethod(StandardAnonymousAuthenticationMethod())
                                .addAuthenticationMethod(StandardUserNamePasswordAuthenticationMethod())
                                .build());

    const ModuleManagerUtilsPtr utils = manager;
    const auto parent = Component(NullContext(), nullptr, "parent");
    utils.createDevice("authdev://x?Username=user&Password=pass", parent);

    const auto loginParameters = module->lastLoginParameters;
    ASSERT_EQ(loginParameters.getAuthenticationMethod().getId(), StandardUserNamePasswordId);
    ASSERT_EQ(loginParameters.getCredentials().get("UserName"), "user");
    ASSERT_EQ(loginParameters.getCredentials().get("Password"), "pass");

    const auto addConfig = create(deviceInfo("authdev://"));
    addConfig.getTypeConfig().setPropertyValue("Username", "typeuser");
    const auto authenticationConfig = addConfig.getAuthenticationConfig();
    authenticationConfig.setAuthenticationMethod(StandardUserNamePasswordId);
    authenticationConfig.setSuppliedCredential(Dict<IString, IString>({{"UserName", "explicit"}, {"Password", "pw"}}));

    utils.createDevice("authdev://x", parent, addConfig);
    ASSERT_EQ(module->lastLoginParameters.getCredentials().get("UserName"), "explicit");

    utils.createDevice("authdev://x?Username=user&Password=pass", parent, addConfig);
    ASSERT_EQ(module->lastLoginParameters.getCredentials().get("UserName"), "user");
}

TEST_F(ModuleManagerAddConfigTest, CreateDeviceAppliesConnectionStringToAddDeviceConfig)
{
    module->addDeviceType("tlsdev", nullptr, DeviceKind::Adapter, typeTransportOptions());
    module->returnDevices = true;

    const ModuleManagerUtilsPtr utils = manager;
    const auto parent = Component(NullContext(), nullptr, "parent");
    const auto storedTransportConfig = [&](const StringPtr& connectionString, const AddDeviceConfigPtr& config = nullptr)
    {
        const auto device = utils.createDevice(connectionString, parent, config);
        return device.asPtr<IComponentPrivate>(true).getComponentConfig().asPtr<IAddDeviceConfig>().getTransportConfig();
    };

    const auto lastConnectionString = [&] { return module->createdConnectionStrings[module->createdConnectionStrings.getCount() - 1]; };

    const auto addConfig = create(deviceInfo("tlsdev://"));
    addConfig.getTransportConfig().setTransportOption("ws-tls");
    ASSERT_EQ(storedTransportConfig("tlsdev://x", addConfig).getTransportOption().getId(), "ws-tls");
    ASSERT_EQ(lastConnectionString(), "tlsdev://x:7421");
    ASSERT_EQ(module->lastTransportOption.getId(), "ws-tls");
    ASSERT_EQ(module->lastTransportOption.getPort(), 7421);

    storedTransportConfig("tlsdev://fe80::1", addConfig);
    ASSERT_EQ(lastConnectionString(), "tlsdev://fe80::1");
    ASSERT_EQ(module->lastTransportOption.getPort(), 7421);

    const auto atPort = storedTransportConfig("tlsdev://x:7500", create(deviceInfo("tlsdev://")));
    ASSERT_EQ(atPort.getPort(), 7420);
    ASSERT_EQ(lastConnectionString(), "tlsdev://x:7500");
    ASSERT_EQ(module->lastTransportOption.getId(), "plain");
    ASSERT_EQ(module->lastTransportOption.getPort(), 7500);

    const auto explicitOption = storedTransportConfig("tlsdev://x:7500", addConfig);
    ASSERT_EQ(explicitOption.getTransportOption().getId(), "ws-tls");
    ASSERT_EQ(explicitOption.getPort(), 7421);
    ASSERT_EQ(lastConnectionString(), "tlsdev://x:7421");
    ASSERT_EQ(module->lastTransportOption.getPort(), 7421);
    ASSERT_FALSE(module->lastPortExplicit);
    ASSERT_EQ(addConfig.getConnectionString(), "");

    const auto explicitPort = create(deviceInfo("tlsdev://"));
    explicitPort.getTransportConfig().setPort(7500);
    storedTransportConfig("tlsdev://x:7600", explicitPort);
    ASSERT_EQ(lastConnectionString(), "tlsdev://x:7500");
    ASSERT_EQ(module->lastTransportOption.getId(), "plain");
    ASSERT_EQ(module->lastTransportOption.getPort(), 7500);
    ASSERT_TRUE(module->lastPortExplicit);

    const auto advertised = TransportOptionsById({TestTransportOption("plain", 7420), TestTransportOption("ws-tls", 8421)});
    const auto capability = ServerCapability("tlsdev0", "tlsdev0", cfg)
                                .setPrefix("tlsdev")
                                .addConnectionString("tlsdev://fe80::1")
                                .addConnectionString("tlsdev://w:7420/")
                                .setConnectionString("tlsdev://y:7420")
                                .setAvailableTransportOptions(advertised);
    const auto info = DeviceInfo("tlsdev://y:7420");
    info.asPtr<IDeviceInfoInternal>().addServerCapability(capability);
    module->availableDevices.pushBack(info);
    utils.getAvailableDevices();

    const auto discoveredWithoutOption = storedTransportConfig("tlsdev://y:7420");
    ASSERT_EQ(discoveredWithoutOption.getTransportOption().getId(), "plain");

    const auto discoveredWithTemplate = storedTransportConfig("tlsdev://y:7420", addConfig);
    ASSERT_EQ(discoveredWithTemplate.getTransportOption().getId(), "ws-tls");
    ASSERT_EQ(discoveredWithTemplate.getPort(), 7421);
    ASSERT_EQ(lastConnectionString(), "tlsdev://y:8421");
    ASSERT_EQ(module->lastTransportOption.getId(), "ws-tls");
    ASSERT_EQ(module->lastTransportOption.getPort(), 8421);

    const auto otherAdvertisedPort = storedTransportConfig("tlsdev://y:8421");
    ASSERT_EQ(otherAdvertisedPort.getTransportOption().getId(), "ws-tls");
    ASSERT_EQ(otherAdvertisedPort.getPort(), 7421);
    ASSERT_EQ(module->lastTransportOption.getPort(), 8421);

    const auto discoveredWithPath = storedTransportConfig("tlsdev://w:8421");
    ASSERT_EQ(discoveredWithPath.getTransportOption().getId(), "ws-tls");
    ASSERT_EQ(module->lastTransportOption.getPort(), 8421);

    const auto implicitTemplate = create(deviceInfo("tlsdev://"));
    const auto storedTemplate = storedTransportConfig("tlsdev://y:8421", implicitTemplate);
    ASSERT_EQ(module->lastTransportOption.getId(), "ws-tls");
    ASSERT_EQ(module->lastTransportOption.getPort(), 8421);
    ASSERT_EQ(storedTemplate.getTransportOption().getId(), "ws-tls");
    ASSERT_EQ(storedTemplate.getPort(), 7421);
    ASSERT_EQ(implicitTemplate.getTransportConfig().getTransportOption().getId(), "plain");

    const auto withoutCapabilities = create(deviceInfo("tlsdev://y:8421"));
    ASSERT_EQ(storedTransportConfig("", withoutCapabilities).getTransportOption().getId(), "ws-tls");
    withoutCapabilities.getTransportConfig().setTransportOption("plain");
    ASSERT_EQ(storedTransportConfig("", withoutCapabilities).getTransportOption().getId(), "plain");
    ASSERT_EQ(module->lastTransportOption.getId(), "plain");
    ASSERT_EQ(module->lastTransportOption.getPort(), 7420);

    const auto withoutOptionsInfo = DeviceInfo("extdev://z:7500");
    withoutOptionsInfo.asPtr<IDeviceInfoInternal>().addServerCapability(
        ServerCapability("extdev0", "extdev0", cfg).setPrefix("extdev").setConnectionString("extdev://z:7500"));
    module->availableDevices.pushBack(withoutOptionsInfo);
    utils.getAvailableDevices();

    utils.createDevice("extdev://z:7500", parent);
    ASSERT_EQ(lastConnectionString(), "extdev://z:7500");
}

TEST_F(ModuleManagerAddConfigTest, CreateDeviceWithTransportOptionWithoutPort)
{
    module->addDeviceType("serialdev",
                          nullptr,
                          DeviceKind::Adapter,
                          TransportOptionsById({TestTransportOption("plain", 7420), TransportOptionBuilder("serial").build()}));
    const auto config = create(deviceInfo("serialdev://"));
    config.getTransportConfig().setTransportOption("serial");

    const ModuleManagerUtilsPtr utils = manager;
    const auto parent = Component(NullContext(), nullptr, "parent");
    utils.createDevice("serialdev://x", parent, config);
    ASSERT_EQ(module->createdConnectionStrings, List<IString>("serialdev://x"));
    ASSERT_EQ(module->lastTransportOption.getId(), "serial");
    ASSERT_EQ(module->lastTransportOption.getPort(), -1);

    utils.createDevice("serialdev://x:7500", parent, config);
    ASSERT_EQ(module->createdConnectionStrings[1], "serialdev://x");
    ASSERT_EQ(module->lastTransportOption.getPort(), -1);
}

TEST_F(ModuleManagerAddConfigTest, CreateDeviceIgnoresCapabilitiesOfUndiscoveredAddDeviceConfig)
{
    module->addDeviceType("tlsdev", nullptr, DeviceKind::Adapter, typeTransportOptions());
    const auto advertised = TransportOptionsById({TestTransportOption("plain", 8420), TestTransportOption("ws-tls", 8421)});
    const auto config = create(deviceInfo("tlsdev://y:8420", {{"tlsdev", cfg, "", advertised}}));

    const ModuleManagerUtilsPtr utils = manager;
    const auto parent = Component(NullContext(), nullptr, "parent");
    utils.createDevice("", parent, config);
    ASSERT_EQ(module->lastTransportOption.getId(), "plain");
    ASSERT_EQ(module->lastTransportOption.getPort(), 8420);

    config.getTransportConfig().setTransportOption("ws-tls");
    utils.createDevice("", parent, config);
    ASSERT_EQ(module->lastTransportOption.getId(), "ws-tls");
    ASSERT_EQ(module->lastTransportOption.getPort(), 7421);

    // The option a config was created with stays at the port it was advertised at
    utils.createDevice("", parent, create(deviceInfo("tlsdev://y:8421", {{"tlsdev", cfg, "", advertised}})));
    ASSERT_EQ(module->lastTransportOption.getId(), "ws-tls");
    ASSERT_EQ(module->lastTransportOption.getPort(), 8421);

    const auto onlyOtherOption = TransportOptionsById({TestTransportOption("ws-tls", 8421)});
    utils.createDevice("", parent, create(deviceInfo("tlsdev://y:8421", {{"tlsdev", cfg, "", onlyOtherOption}})));
    ASSERT_EQ(module->lastTransportOption.getId(), "ws-tls");
    ASSERT_EQ(module->lastTransportOption.getPort(), 8421);
}

TEST_F(ModuleManagerAddConfigTest, CreateDeviceConnectsSmartAtPortOfCapabilityWithoutOptions)
{
    module->addDeviceType("tlsdev", nullptr, DeviceKind::Adapter, typeTransportOptions());
    module->returnDevices = true;
    const auto info = DeviceInfo("tlsdev://h:7500");
    info.setManufacturer("m");
    info.setSerialNumber("h");
    info.asPtr<IDeviceInfoInternal>().addServerCapability(
        ServerCapability("tlsdev0", "tlsdev0", cfg).setPrefix("tlsdev").setConnectionString("tlsdev://h:7500").setPort(7500));
    module->availableDevices.pushBack(info);

    const ModuleManagerUtilsPtr utils = manager;
    const auto parent = Component(NullContext(), nullptr, "parent");
    const auto storedTransportConfig = [&](const AddDeviceConfigPtr& config)
    {
        const auto device = utils.createDevice("daq://m_h", parent, config);
        return device.asPtr<IComponentPrivate>(true).getComponentConfig().asPtr<IAddDeviceConfig>().getTransportConfig();
    };

    ASSERT_EQ(storedTransportConfig(nullptr).getPort(), 7420);
    ASSERT_EQ(module->createdConnectionStrings, List<IString>("tlsdev://h:7500"));
    ASSERT_EQ(module->lastTransportOption.getId(), "plain");
    ASSERT_EQ(module->lastTransportOption.getPort(), 7500);

    const auto otherOption = create(deviceInfo("tlsdev://"));
    otherOption.getTransportConfig().setTransportOption("ws-tls");
    storedTransportConfig(otherOption);
    ASSERT_EQ(module->lastTransportOption.getId(), "ws-tls");
    ASSERT_EQ(module->lastTransportOption.getPort(), 7421);

    const auto explicitPort = create(deviceInfo("tlsdev://"));
    explicitPort.getTransportConfig().setPort(7600);
    storedTransportConfig(explicitPort);
    ASSERT_EQ(module->lastTransportOption.getId(), "plain");
    ASSERT_EQ(module->lastTransportOption.getPort(), 7600);
}

TEST_F(ModuleManagerAddConfigTest, CreateStreamingConfig)
{
    const ModuleManagerUtilsPtr utils = manager;
    const auto addStreamingConfig = AddStreamingConfig(module->streamingTypes.get("free"));
    addStreamingConfig.getTypeConfig().setPropertyValue("Port", 1);
    const auto typeConfig = streamingConfig();
    typeConfig.setPropertyValue("Port", 2);

    utils.createStreaming("free://a", addStreamingConfig, nullptr);
    utils.createStreaming("free://b", typeConfig, nullptr);
    utils.createStreaming("free://c", nullptr, nullptr);

    ASSERT_EQ(module->createdConnectionStrings, List<IString>("free://a", "free://b", "free://c"));
    ASSERT_EQ(PropertyObjectPtr(module->createdConfigs[0]).getPropertyValue("Port"), 1);
    ASSERT_EQ(PropertyObjectPtr(module->createdConfigs[1]).getPropertyValue("Port"), 2);
    ASSERT_EQ(PropertyObjectPtr(module->createdConfigs[2]).getPropertyValue("Port"), 7420);
    ASSERT_FALSE(module->lastTransportOption.assigned());

    module->addStreamingType("tlsstr", nullptr, streamingConfig(), typeTransportOptions());
    utils.createStreaming("tlsstr://d", nullptr, nullptr);
    ASSERT_EQ(module->createdConnectionStrings[3], "tlsstr://d");
    ASSERT_EQ(module->lastTransportOption.getId(), "plain");
    ASSERT_EQ(module->lastTransportOption.getPort(), 7420);

    utils.createStreaming("tlsstr://d:7600", nullptr, nullptr);
    ASSERT_EQ(module->createdConnectionStrings[4], "tlsstr://d:7600");
    ASSERT_EQ(module->lastTransportOption.getId(), "plain");
    ASSERT_EQ(module->lastTransportOption.getPort(), 7600);
    ASSERT_FALSE(module->lastPortExplicit);

    const auto explicitPort = AddStreamingConfig(module->streamingTypes.get("tlsstr"));
    explicitPort.getTransportConfig().setPort(7700);
    utils.createStreaming("tlsstr://d", explicitPort, nullptr);
    ASSERT_EQ(module->lastTransportOption.getPort(), 7700);
    ASSERT_TRUE(module->lastPortExplicit);

    StreamingPtr streaming;
    ASSERT_EQ(utils->createStreaming(&streaming, String("mockstr://a"), addStreamingConfig, nullptr),
              OPENDAQ_ERR_INVALIDPARAMETER);
    daqClearErrorInfo();
}

TEST_F(ModuleManagerAddConfigTest, CreateAddStreamingConfig)
{
    const ModuleManagerUtilsPtr utils = manager;

    const auto withAddress = utils.createAddStreamingConfig("free://h:7600?Port=5");
    ASSERT_EQ(withAddress.getStreamingType().getId(), "free");
    ASSERT_EQ(withAddress.getConnectionString(), "free://h:7600");
    ASSERT_EQ(withAddress.getTypeConfig().getPropertyValue("Port"), 5);

    const auto prefixOnly = utils.createAddStreamingConfig("free://");
    ASSERT_EQ(prefixOnly.getStreamingType().getId(), "free");
    ASSERT_EQ(prefixOnly.getConnectionString(), "");

    module->addStreamingType("tlsstr", nullptr, streamingConfig(), typeTransportOptions());
    const DevicePtr owner = createWithImplementation<IDevice, ScanTestDevice>(NullContext(), nullptr, String("owner"));
    owner.getInfo().asPtr<IDeviceInfoInternal>().addServerCapability(
        ServerCapability("tlsstr", "tlsstr", streaming)
            .setPrefix("tlsstr")
            .setAvailableTransportOptions(TransportOptionsById({TestTransportOption("ws-tls", 8421)})));
    ASSERT_EQ(utils.createAddStreamingConfig("tlsstr://h").getTransportConfig().getAvailableTransportOptions().getCount(), 2u);
    ASSERT_EQ(utils.createAddStreamingConfig("tlsstr://h", owner).getTransportConfig().getAvailableTransportOptions().getKeyList(),
              List<IString>("ws-tls"));
}

TEST_F(ModuleManagerAddConfigTest, CreateStreamingStopsAtFirstModule)
{
    auto second = makeModule("second");
    second.impl->addStreamingType("free", nullptr, streamingConfig());
    ASSERT_EQ(tryAdd(second.module), "");

    manager.asPtr<IModuleManagerUtils>().createStreaming("free://a", nullptr, nullptr);

    ASSERT_EQ(module->createdConnectionStrings.getCount(), 1u);
    ASSERT_EQ(second.impl->createdConnectionStrings.getCount(), 0u);
}

TEST_F(ModuleManagerAddConfigTest, CreateStreamingResolvesWithCapabilitiesOfOwner)
{
    module->addStreamingType("tlsstr", nullptr, streamingConfig(), typeTransportOptions());
    const auto implicitOption = AddStreamingConfig(module->streamingTypes.get("tlsstr"));
    const auto explicitOption = AddStreamingConfig(module->streamingTypes.get("tlsstr"));
    explicitOption.getTransportConfig().setTransportOption("ws-tls");

    const auto createOwner = [](const DictPtr<IString, ITransportOption>& transportOptions)
    {
        const DevicePtr owner = createWithImplementation<IDevice, ScanTestDevice>(NullContext(), nullptr, String("owner"));
        owner.getInfo().asPtr<IDeviceInfoInternal>().addServerCapability(
            ServerCapability("tlsstr", "tlsstr", streaming).setPrefix("tlsstr").setAvailableTransportOptions(transportOptions));
        return owner;
    };
    const auto plainOnly = createOwner(TransportOptionsById({TestTransportOption("plain", 8420)}));
    const auto bothOptions = createOwner(TransportOptionsById({TestTransportOption("plain", 8420), TestTransportOption("ws-tls", 8421)}));

    struct Row
    {
        std::string connectionString;
        AddStreamingConfigPtr config;
        DevicePtr owner;
        std::string expectedConnectionString;
        std::string expectedOption;
        Int expectedPort;
    };

    const std::vector<Row> rows = {
        {"tlsstr://a", explicitOption, nullptr, "tlsstr://a:7421", "ws-tls", 7421},
        {"tlsstr://a", explicitOption, plainOnly, "tlsstr://a:7421", "ws-tls", 7421},
        {"tlsstr://a:8420", explicitOption, bothOptions, "tlsstr://a:8421", "ws-tls", 8421},
        {"tlsstr://a:8421", implicitOption, bothOptions, "tlsstr://a:8421", "ws-tls", 8421},
        {"tlsstr://a:7600", implicitOption, bothOptions, "tlsstr://a:7600", "plain", 7600},
    };

    const ModuleManagerUtilsPtr utils = manager;
    for (const auto& row : rows)
    {
        utils.createStreaming(row.connectionString, row.config, row.owner);
        ASSERT_EQ(module->createdConnectionStrings[module->createdConnectionStrings.getCount() - 1], row.expectedConnectionString);
        ASSERT_EQ(module->lastTransportOption.getId(), row.expectedOption);
        ASSERT_EQ(module->lastTransportOption.getPort(), row.expectedPort);
    }
}

// Reports one device whose capability lists the given addresses, in order, as the discovery modules do.
class PingTestModule : public MockModuleImpl
{
public:
    explicit PingTestModule(std::vector<std::string> addresses)
        : addresses(std::move(addresses))
    {
    }

    daq::ErrCode INTERFACE_FUNC getAvailableDevices(daq::IList** availableDevices) override
    {
        auto cap = ServerCapability("PingTest", "PingTest", ProtocolType::Configuration);
        cap.setConnectionType("TCP/IP");
        for (const auto& address : addresses)
            cap.addAddressInfo(AddressInfoBuilder()
                                   .setAddress(address)
                                   .setType(address.front() == '[' ? "IPv6" : "IPv4")
                                   .setConnectionString("daqping://" + address)
                                   .build());

        auto info = DeviceInfo("daqping://dev");
        info.setManufacturer("openDAQ");
        info.setSerialNumber("ping_test");
        info.asPtr<IDeviceInfoInternal>().addServerCapability(cap);
        *availableDevices = List<IDeviceInfo>(info).detach();
        return OPENDAQ_SUCCESS;
    }

private:
    std::vector<std::string> addresses;
};

class ModuleManagerPingTest : public ModuleManagerTest
{
protected:
    ServerCapabilityPtr scan(const std::vector<std::string>& addresses)
    {
        auto manager = ModuleManager("[[none]]");
        const auto context = Context(nullptr, Logger(), nullptr, manager, nullptr);
        manager.addModule(createWithImplementation<IModule, PingTestModule>(addresses));
        return manager.asPtr<IModuleManagerUtils>().getAvailableDevices()[0].getServerCapabilities()[0];
    }

    static AddressReachabilityStatus status(const ServerCapabilityPtr& cap, const std::string& address)
    {
        for (const auto& info : cap.getAddressInfo())
            if (info.getAddress() == address)
                return info.getReachabilityStatus();
        throw std::runtime_error("No address info for " + address);
    }

    static bool hasIpv6Loopback()
    {
        boost::asio::io_context ioContext;
        boost::asio::ip::udp::socket socket(ioContext);
        boost::system::error_code ec;
        socket.open(boost::asio::ip::udp::v6(), ec);
        if (!ec)
            socket.bind({boost::asio::ip::address_v6::loopback(), 0}, ec);
        return !ec;
    }

    // Returns the host's own non-loopback addresses as discovery reports them: IPv6 in brackets, link-local with its scope.
    // Point-to-point interfaces (macOS utun tunnels) are left out: a ping to their own address goes to the tunnel peer.
    static std::vector<std::string> interfaceAddresses()
    {
        using namespace boost::asio::ip;
        std::vector<std::string> result;
        const auto add = [&result](const sockaddr* raw, unsigned index)
        {
            if (raw->sa_family == AF_INET)
            {
                address_v4::bytes_type bytes;
                std::memcpy(bytes.data(), &reinterpret_cast<const sockaddr_in*>(raw)->sin_addr, bytes.size());
                result.push_back(address_v4(bytes).to_string());
            }
            else if (raw->sa_family == AF_INET6)
            {
                address_v6::bytes_type bytes;
                std::memcpy(bytes.data(), &reinterpret_cast<const sockaddr_in6*>(raw)->sin6_addr, bytes.size());
                const bool linkLocal = address_v6(bytes).is_link_local();
                if (linkLocal)
                    bytes[2] = bytes[3] = 0;  // macOS keeps the interface index there
                result.push_back("[" + address_v6(bytes, linkLocal ? index : 0).to_string() + "]");
            }
        };

#if defined(_WIN32)
        ULONG size = 0;
        GetAdaptersAddresses(AF_UNSPEC, 0, nullptr, nullptr, &size);
        std::vector<char> buffer(size);
        auto* adapters = reinterpret_cast<IP_ADAPTER_ADDRESSES*>(buffer.data());
        if (GetAdaptersAddresses(AF_UNSPEC, 0, nullptr, adapters, &size) != NO_ERROR)
            return result;
        for (auto* adapter = adapters; adapter; adapter = adapter->Next)
            if (adapter->OperStatus == IfOperStatusUp && adapter->IfType != IF_TYPE_SOFTWARE_LOOPBACK)
                for (auto* unicast = adapter->FirstUnicastAddress; unicast; unicast = unicast->Next)
                    if (unicast->DadState == IpDadStatePreferred)
                        add(unicast->Address.lpSockaddr, adapter->Ipv6IfIndex);
#else
        ifaddrs* interfaces = nullptr;
        if (getifaddrs(&interfaces) != 0)
            return result;
        for (auto* i = interfaces; i; i = i->ifa_next)
            if (i->ifa_addr && (i->ifa_flags & (IFF_UP | IFF_RUNNING | IFF_LOOPBACK | IFF_POINTOPOINT)) == (IFF_UP | IFF_RUNNING))
                add(i->ifa_addr, if_nametoindex(i->ifa_name));
        freeifaddrs(interfaces);
#endif
        return result;
    }

    // Returns why the test cannot run: no IPv6 loopback, or no ICMP permission (Linux without root outside net.ipv4.ping_group_range).
    std::string pingUnavailable(bool ipv6)
    {
        if (ipv6 && !hasIpv6Loopback())
            return "The host has no IPv6 loopback";
        const std::string loopback = ipv6 ? "[::1]" : "127.0.0.1";
        if (status(scan({loopback}), loopback) == AddressReachabilityStatus::Unknown)
            return "This process may not send ICMP";
        return {};
    }
};

TEST_F(ModuleManagerPingTest, Ipv4LoopbackReachable)
{
    if (const auto reason = pingUnavailable(false); !reason.empty())
        GTEST_SKIP() << reason;
    ASSERT_EQ(status(scan({"127.0.0.1"}), "127.0.0.1"), AddressReachabilityStatus::Reachable);
}

TEST_F(ModuleManagerPingTest, Ipv6LoopbackReachable)
{
    if (const auto reason = pingUnavailable(true); !reason.empty())
        GTEST_SKIP() << reason;
    ASSERT_EQ(status(scan({"[::1]"}), "[::1]"), AddressReachabilityStatus::Reachable);
}

TEST_F(ModuleManagerPingTest, InterfaceAddressesReachable)
{
    if (const auto reason = pingUnavailable(false); !reason.empty())
        GTEST_SKIP() << reason;
    const auto addresses = interfaceAddresses();
    if (addresses.empty())
        GTEST_SKIP() << "The host has no network interface besides loopback";
    const auto cap = scan(addresses);
    for (const auto& address : addresses)
        EXPECT_EQ(status(cap, address), AddressReachabilityStatus::Reachable) << address;
}

TEST_F(ModuleManagerPingTest, DocumentationAddressesUnreachable)
{
    if (const auto reason = pingUnavailable(false); !reason.empty())
        GTEST_SKIP() << reason;
    const auto cap = scan({"192.0.2.1", "[2001:db8::1]"});
    ASSERT_EQ(status(cap, "192.0.2.1"), AddressReachabilityStatus::Unreachable);
    ASSERT_EQ(status(cap, "[2001:db8::1]"), AddressReachabilityStatus::Unreachable);
}

TEST_F(ModuleManagerPingTest, Ipv6ChosenWhenIpv4Unreachable)
{
    if (const auto reason = pingUnavailable(true); !reason.empty())
        GTEST_SKIP() << reason;
    const auto cap = scan({"192.0.2.1", "[::1]"});
    ASSERT_EQ(status(cap, "192.0.2.1"), AddressReachabilityStatus::Unreachable);
    ASSERT_EQ(cap.getConnectionString(), "daqping://[::1]");
}

TEST_F(ModuleManagerPingTest, Ipv4KeptWhenBothReachable)
{
    if (const auto reason = pingUnavailable(true); !reason.empty())
        GTEST_SKIP() << reason;
    const auto cap = scan({"127.0.0.1", "[::1]"});
    ASSERT_EQ(status(cap, "127.0.0.1"), AddressReachabilityStatus::Reachable);
    ASSERT_EQ(status(cap, "[::1]"), AddressReachabilityStatus::Reachable);
    ASSERT_EQ(cap.getConnectionString(), "daqping://127.0.0.1");
}

TEST_F(ModuleManagerPingTest, UnparsableAddressUnknown)
{
    const auto cap = scan({"not-an-address"});
    ASSERT_EQ(status(cap, "not-an-address"), AddressReachabilityStatus::Unknown);
    ASSERT_EQ(cap.getConnectionString(), "daqping://not-an-address");
}
