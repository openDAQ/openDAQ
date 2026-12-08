#include "opendaq/mock/mock_device_module.h"
#include "opendaq/mock/mock_physical_device.h"
#include "opendaq/mock/mock_fb_module.h"
#include <coretypes/impl.h>
#include <coretypes/stringobject.h>
#include <coretypes/listobject_factory.h>
#include <opendaq/device_info_factory.h>
#include <opendaq/instance_factory.h>
#include <opendaq/device_type_factory.h>
#include <opendaq/module_info_factory.h>
#include <opendaq/connection_params_ptr.h>
#include <coreobjects/callable_info_factory.h>
#include <coreobjects/argument_info_factory.h>

using namespace daq;

MockDeviceModuleImpl::MockDeviceModuleImpl(daq::ContextPtr ctx)
    : ctx(std::move(ctx))
{
}

ErrCode MockDeviceModuleImpl::getAvailableDevices(IList** availableDevices)
{
    ListPtr<IDeviceInfo> availableDevicesPtr = List<IDeviceInfo>();
    // TODO(#1361): Set the Root kind once the OpcUaModules tests stop adding daq.root://default_client as a sub-device.
    auto clientDeviceType = DeviceTypeBuilder()
                                .setConnectionStringPrefix("daq.root")
                                .setId("OpenDAQClient")
                                .setName("OpenDAQClient")
                                .build();

    auto daqClientDeviceInfo = DeviceInfo("daq.root://default_client");
    daqClientDeviceInfo.setDeviceType(clientDeviceType);
    availableDevicesPtr.pushBack(daqClientDeviceInfo);

    auto mockPhysDeviceInfo = DeviceInfo("daqmock://phys_device");
    mockPhysDeviceInfo.setDeviceType(DeviceType("mock_phys_device", "Mock physical device", "Mock", "daqmock"));
    mockPhysDeviceInfo.setManufacturer("openDAQ");
    mockPhysDeviceInfo.setSerialNumber("mock_phys_ser");
    availableDevicesPtr.pushBack(mockPhysDeviceInfo);

    *availableDevices = availableDevicesPtr.detach();
    return OPENDAQ_SUCCESS;
}

ErrCode MockDeviceModuleImpl::getAvailableDeviceTypes(IDict** deviceTypes)
{
    OPENDAQ_PARAM_NOT_NULL(deviceTypes);

    auto mockConfig = PropertyObject();
    mockConfig.addProperty(StringProperty("message", ""));

    mockConfig.addProperty(BoolProperty("netConfigEnabled", False));
    mockConfig.addProperty(ListProperty("ifaceNames", List<IString>()));

    auto submitArguments = List<IArgumentInfo>(ArgumentInfo("ifaceName", ctString), ArgumentInfo("config", ctObject));
    mockConfig.addProperty(FunctionProperty("onSubmitConfig", ProcedureInfo(submitArguments)));

    auto retrieveArguments = List<IArgumentInfo>(ArgumentInfo("ifaceName", ctString));
    mockConfig.addProperty(FunctionProperty("onRetrieveConfig", FunctionInfo(ctObject, retrieveArguments)));

    mockConfig.addProperty(BoolProperty("IsStatic", false));

    // TODO(#1361): Set the Root kind once the OpcUaModules tests stop adding daq.root://default_client as a sub-device.
    auto clientDeviceType = DeviceTypeBuilder()
                                .setConnectionStringPrefix("daq.root")
                                .setId("OpenDAQClient")
                                .setName("OpenDAQClient")
                                .setDefaultConfig(mockConfig)
                                .build();

    auto types = Dict<IString, IDeviceType>();
    types.set("OpenDAQClient", clientDeviceType);
    types.set("mock_phys_device", DeviceType("mock_phys_device", "Mock physical device", "Mock", "daqmock", mockConfig));

    *deviceTypes = types.detach();
    return OPENDAQ_SUCCESS;
}

ErrCode MockDeviceModuleImpl::createAuthenticatedDevice(IDevice** /*device*/,
                                                        IString* /*connectionString*/,
                                                        IComponent* /*parent*/,
                                                        IPropertyObject* /*config*/,
                                                        ILoginParameters* /*loginParameters*/)
{
    return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_NOTIMPLEMENTED);
}

ErrCode MockDeviceModuleImpl::getCanonicalConnectionString(IString* connectionString, IString** canonicalConnectionString)
{
    OPENDAQ_PARAM_NOT_NULL(canonicalConnectionString);

    *canonicalConnectionString = StringPtr(connectionString).addRefAndReturn();
    return OPENDAQ_SUCCESS;
}

ErrCode MockDeviceModuleImpl::createDevice2(IDevice** device, IComponent* parent, IConnectionParams* params)
{
    OPENDAQ_PARAM_NOT_NULL(device);
    OPENDAQ_PARAM_NOT_NULL(params);

    const auto paramsPtr = ConnectionParamsPtr::Borrow(params);
    const StringPtr connStr = paramsPtr.getConnectionString();
    const PropertyObjectPtr config = paramsPtr.getConfig();
    DevicePtr devicePtr;
    if (connStr == "daq.root://default_client")
    {
        const ModulePtr deviceModule(MockDeviceModule_Create(ctx));
        const ModulePtr fbModule(MockFunctionBlockModule_Create(ctx));
        auto manager = ModuleManager("[[none]]");

        manager.addModule(deviceModule);
        manager.addModule(fbModule);

        devicePtr = Client(ctx, "client", nullptr, parent);
    }
    else if (connStr == "daqmock://phys_device")
    {
        std::string id = "mockdev";
        if (cnt != 0)
            id += std::to_string(cnt);
        cnt++;
        devicePtr = DevicePtr(MockPhysicalDevice_Create(ctx, parent, StringPtr(id), config));
    }
    else
    {
        return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_INVALIDPARAMETER, "Invalid connection string %s", connStr.getCharPtr());
    }
    *device = devicePtr.detach();

    return OPENDAQ_SUCCESS;
}

ErrCode MockDeviceModuleImpl::getAvailableFunctionBlockTypes(IDict** types)
{
    auto list = Dict<IString, IFunctionBlockType>();
    *types = list.detach();
    return OPENDAQ_SUCCESS;
}

ErrCode MockDeviceModuleImpl::createFunctionBlock(IFunctionBlock** functionBlock, IString* /*id*/, IComponent* /*parent*/, IString* /*localId*/, IPropertyObject* /*config*/)
{
    *functionBlock = nullptr;
    return OPENDAQ_SUCCESS;
}

ErrCode MockDeviceModuleImpl::getAvailableServerTypes(IDict** serverTypes)
{
    *serverTypes = Dict<IString, IServerType>().detach();
    return OPENDAQ_SUCCESS;
}

ErrCode MockDeviceModuleImpl::createServer(IServer** server,
                                           IString* /*serverType*/,
                                           IDevice* /*rootDevice*/,
                                           IPropertyObject* /*config*/)
{
    *server = nullptr;
    return OPENDAQ_SUCCESS;
}

ErrCode MockDeviceModuleImpl::getModuleInfo(daq::IModuleInfo** info)
{
    OPENDAQ_PARAM_NOT_NULL(info);

    *info = ModuleInfo(VersionInfo(0, 0, 0), "MockModule", "mock").detach();
    return OPENDAQ_SUCCESS;
}

ErrCode MockDeviceModuleImpl::createStreaming(IStreaming** /*streaming*/, IString* /*connectionString*/, IPropertyObject* /*config*/)
{
    return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_NOTIMPLEMENTED);
}

ErrCode MockDeviceModuleImpl::createAuthenticatedStreaming(IStreaming** /*streaming*/,
                                                           IString* /*connectionString*/,
                                                           IPropertyObject* /*config*/,
                                                           ILoginParameters* /*loginParameters*/)
{
    return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_NOTIMPLEMENTED);
}

ErrCode MockDeviceModuleImpl::createDevice(IDevice** /*device*/,
                                           IString* /*connectionString*/,
                                           IComponent* /*parent*/,
                                           IPropertyObject* /*config*/)
{
    return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_NOTIMPLEMENTED);
}

ErrCode MockDeviceModuleImpl::createStreaming2(IStreaming** /*streaming*/, IConnectionParams* /*params*/)
{
    return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_NOTIMPLEMENTED);
}

ErrCode MockDeviceModuleImpl::completeServerCapability(daq::Bool* /*succeeded*/, daq::IServerCapability* /*source*/, daq::IServerCapabilityConfig* /*target*/)
{
    return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_NOTIMPLEMENTED);
}

ErrCode MockDeviceModuleImpl::getAvailableStreamingTypes(daq::IDict** /*streamingTypes*/)
{
    return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_NOTIMPLEMENTED);
}

ErrCode MockDeviceModuleImpl::loadLicense(daq::Bool* /*succeeded*/, daq::IDict* /*licenseConfig*/)
{
    return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_NOTIMPLEMENTED);
}

ErrCode MockDeviceModuleImpl::getLicenseConfig(daq::IDict** /*licenseConfig*/)
{
    return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_NOTIMPLEMENTED);
}

ErrCode MockDeviceModuleImpl::licenseLoaded(daq::Bool* /*valid*/)
{
    return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_NOTIMPLEMENTED);
}

OPENDAQ_DEFINE_CLASS_FACTORY_WITH_INTERFACE(INTERNAL_FACTORY, MockDeviceModule, IModule, IContext*, ctx)
