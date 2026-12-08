#include "mock_module.h"

#include <coretypes/impl.h>
#include <coretypes/stringobject.h>
#include <coretypes/listobject_factory.h>
#include <coretypes/validation.h>
#include <coretypes/dictobject_factory.h>
#include <opendaq/module_info_factory.h>

using namespace daq;

MockModuleImpl::MockModuleImpl()
    : moduleId(String("mock"))
{
}

MockModuleImpl::MockModuleImpl(StringPtr id)
    : moduleId(id)
{
}

ErrCode MockModuleImpl::getAvailableDevices(IList** availableDevices)
{
    OPENDAQ_PARAM_NOT_NULL(availableDevices);

    *availableDevices = List<IDeviceInfo>().detach();
    return OPENDAQ_SUCCESS;
}

ErrCode MockModuleImpl::getAvailableDeviceTypes(IDict** deviceTypes)
{
    OPENDAQ_PARAM_NOT_NULL(deviceTypes);

    *deviceTypes = Dict<IString, IDeviceType>().detach();
    return OPENDAQ_SUCCESS;
}

ErrCode MockModuleImpl::createDevice2(IDevice** device, IComponent* parent, IConnectionParams* params)
{
    return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_NOTFOUND);
}

ErrCode MockModuleImpl::createAuthenticatedDevice(IDevice** /*device*/,
                                                  IString* /*connectionString*/,
                                                  IComponent* /*parent*/,
                                                  IPropertyObject* /*config*/,
                                                  ILoginParameters* /*loginParameters*/)
{
    return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_NOTIMPLEMENTED);
}

ErrCode MockModuleImpl::getCanonicalConnectionString(IString* connectionString, IString** canonicalConnectionString)
{
    OPENDAQ_PARAM_NOT_NULL(canonicalConnectionString);

    *canonicalConnectionString = StringPtr(connectionString).addRefAndReturn();
    return OPENDAQ_SUCCESS;
}

ErrCode MockModuleImpl::getAvailableFunctionBlockTypes(IDict** functionBlockTypes)
{
    OPENDAQ_PARAM_NOT_NULL(functionBlockTypes);

    *functionBlockTypes = Dict<IString, IFunctionBlockType>().detach();
    return OPENDAQ_SUCCESS;
}

ErrCode MockModuleImpl::createFunctionBlock(IFunctionBlock** functionBlock, IString* id, IComponent* parent, daq::IString* localId, daq::IPropertyObject* config)
{
    return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_NOTFOUND);
}

ErrCode MockModuleImpl::getAvailableServerTypes(IDict** serverTypes)
{
    return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_NOTIMPLEMENTED);
}

ErrCode MockModuleImpl::createServer(daq::IServer** server,
                                     daq::IString* serverType,
                                     daq::IDevice* rootDevice,
                                     daq::IPropertyObject* config)
{
    return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_NOTIMPLEMENTED);
}

ErrCode MockModuleImpl::getModuleInfo(IModuleInfo** info)
{
    OPENDAQ_PARAM_NOT_NULL(info);

    *info = ModuleInfo(VersionInfo(0, 0, 0), "MockModule", moduleId).detach();

    return OPENDAQ_SUCCESS;
}

ErrCode MockModuleImpl::createStreaming(IStreaming** /*streaming*/, IString* /*connectionString*/, IPropertyObject* /*config*/)
{
    return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_NOTIMPLEMENTED);
}

ErrCode MockModuleImpl::createAuthenticatedStreaming(IStreaming** /*streaming*/,
                                                     IString* /*connectionString*/,
                                                     IPropertyObject* /*config*/,
                                                     ILoginParameters* /*loginParameters*/)
{
    return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_NOTIMPLEMENTED);
}

ErrCode MockModuleImpl::createDevice(IDevice** /*device*/,
                                     IString* /*connectionString*/,
                                     IComponent* /*parent*/,
                                     IPropertyObject* /*config*/)
{
    return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_NOTIMPLEMENTED);
}

ErrCode MockModuleImpl::createStreaming2(IStreaming** /*streaming*/, IConnectionParams* /*params*/)
{
    return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_NOTIMPLEMENTED);
}

ErrCode MockModuleImpl::completeServerCapability(daq::Bool* /*succeeded*/, daq::IServerCapability* /*source*/, daq::IServerCapabilityConfig* /*target*/)
{
    return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_NOTIMPLEMENTED);
}

daq::ErrCode MockModuleImpl::getAvailableStreamingTypes(daq::IDict** streamingTypes)
{
    return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_NOTIMPLEMENTED);
}

daq::ErrCode MockModuleImpl::loadLicense(Bool* succeeded, IDict* licenseConfig)
{
    return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_NOTIMPLEMENTED);
}

daq::ErrCode MockModuleImpl::getLicenseConfig(IDict** licenseConfig)
{
    return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_NOTIMPLEMENTED);
}

daq::ErrCode MockModuleImpl::licenseLoaded(Bool* loaded)
{
    return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_NOTIMPLEMENTED);
}



OPENDAQ_DEFINE_CLASS_FACTORY_WITH_INTERFACE(INTERNAL_FACTORY, MockModule, IModule)
