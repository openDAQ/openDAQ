#include <opendaq/connection_params_impl.h>
#include <opendaq/connection_params_builder_ptr.h>
#include <opendaq/connection_params_factory.h>
#include <coreobjects/property_object_factory.h>

BEGIN_NAMESPACE_OPENDAQ

ConnectionParamsImpl::ConnectionParamsImpl(IConnectionParamsBuilder* builder)
{
    const auto builderPtr = ConnectionParamsBuilderPtr::Borrow(builder);

    componentType = builderPtr.getComponentType();
    if (!componentType.assigned())
    {
        DAQ_THROW_EXCEPTION(InvalidParameterException, "Component type must be assigned when creating connection parameters");
    }

    connectionString = builderPtr.getConnectionString();
    if (!connectionString.assigned())
    {
        DAQ_THROW_EXCEPTION(InvalidParameterException, "Connection string must be assigned when creating connection parameters");
    }

    const auto builderConfig = builderPtr.getConfig();
    config = builderConfig.assigned() ? builderConfig : PropertyObject();
    transportOption = builderPtr.getTransportOption();
    loginParameters = builderPtr.getLoginParameters();
    portExplicit = builderPtr.getPortExplicit();
}

ErrCode ConnectionParamsImpl::getComponentType(IComponentType** componentType)
{
    OPENDAQ_PARAM_NOT_NULL(componentType);

    *componentType = this->componentType.addRefAndReturn();
    return OPENDAQ_SUCCESS;
}

ErrCode ConnectionParamsImpl::getConnectionString(IString** connectionString)
{
    OPENDAQ_PARAM_NOT_NULL(connectionString);

    *connectionString = this->connectionString.addRefAndReturn();
    return OPENDAQ_SUCCESS;
}

ErrCode ConnectionParamsImpl::getConfig(IPropertyObject** config)
{
    OPENDAQ_PARAM_NOT_NULL(config);

    *config = this->config.addRefAndReturn();
    return OPENDAQ_SUCCESS;
}

ErrCode ConnectionParamsImpl::getTransportOption(ITransportOption** transportOption)
{
    OPENDAQ_PARAM_NOT_NULL(transportOption);

    *transportOption = this->transportOption.addRefAndReturn();
    return OPENDAQ_SUCCESS;
}

ErrCode ConnectionParamsImpl::getLoginParameters(ILoginParameters** loginParameters)
{
    OPENDAQ_PARAM_NOT_NULL(loginParameters);

    *loginParameters = this->loginParameters.addRefAndReturn();
    return OPENDAQ_SUCCESS;
}

ErrCode ConnectionParamsImpl::getPortExplicit(Bool* portExplicit)
{
    OPENDAQ_PARAM_NOT_NULL(portExplicit);

    *portExplicit = this->portExplicit;
    return OPENDAQ_SUCCESS;
}

OPENDAQ_DEFINE_CLASS_FACTORY_WITH_INTERFACE_AND_CREATEFUNC(
    LIBRARY_FACTORY, ConnectionParams,
    IConnectionParams, createConnectionParamsFromBuilder,
    IConnectionParamsBuilder*, builder
)

END_NAMESPACE_OPENDAQ
