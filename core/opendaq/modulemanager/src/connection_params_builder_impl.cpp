#include <opendaq/connection_params_builder_impl.h>
#include <opendaq/connection_params_factory.h>

BEGIN_NAMESPACE_OPENDAQ

ErrCode ConnectionParamsBuilderImpl::build(IConnectionParams** params)
{
    OPENDAQ_PARAM_NOT_NULL(params);

    const auto builderPtr = this->borrowPtr<ConnectionParamsBuilderPtr>();

    return daqTry([&]()
    {
        *params = ConnectionParamsFromBuilder(builderPtr).detach();
        return OPENDAQ_SUCCESS;
    });
}

ErrCode ConnectionParamsBuilderImpl::setComponentType(IComponentType* componentType)
{
    this->componentType = componentType;
    return OPENDAQ_SUCCESS;
}

ErrCode ConnectionParamsBuilderImpl::getComponentType(IComponentType** componentType)
{
    OPENDAQ_PARAM_NOT_NULL(componentType);

    *componentType = this->componentType.addRefAndReturn();
    return OPENDAQ_SUCCESS;
}

ErrCode ConnectionParamsBuilderImpl::setConnectionString(IString* connectionString)
{
    this->connectionString = connectionString;
    return OPENDAQ_SUCCESS;
}

ErrCode ConnectionParamsBuilderImpl::getConnectionString(IString** connectionString)
{
    OPENDAQ_PARAM_NOT_NULL(connectionString);

    *connectionString = this->connectionString.addRefAndReturn();
    return OPENDAQ_SUCCESS;
}

ErrCode ConnectionParamsBuilderImpl::setConfig(IPropertyObject* config)
{
    this->config = config;
    return OPENDAQ_SUCCESS;
}

ErrCode ConnectionParamsBuilderImpl::getConfig(IPropertyObject** config)
{
    OPENDAQ_PARAM_NOT_NULL(config);

    *config = this->config.addRefAndReturn();
    return OPENDAQ_SUCCESS;
}

ErrCode ConnectionParamsBuilderImpl::setTransportOption(ITransportOption* transportOption)
{
    this->transportOption = transportOption;
    return OPENDAQ_SUCCESS;
}

ErrCode ConnectionParamsBuilderImpl::getTransportOption(ITransportOption** transportOption)
{
    OPENDAQ_PARAM_NOT_NULL(transportOption);

    *transportOption = this->transportOption.addRefAndReturn();
    return OPENDAQ_SUCCESS;
}

ErrCode ConnectionParamsBuilderImpl::setLoginParameters(ILoginParameters* loginParameters)
{
    this->loginParameters = loginParameters;
    return OPENDAQ_SUCCESS;
}

ErrCode ConnectionParamsBuilderImpl::getLoginParameters(ILoginParameters** loginParameters)
{
    OPENDAQ_PARAM_NOT_NULL(loginParameters);

    *loginParameters = this->loginParameters.addRefAndReturn();
    return OPENDAQ_SUCCESS;
}

ErrCode ConnectionParamsBuilderImpl::setPortExplicit(Bool portExplicit)
{
    this->portExplicit = portExplicit;
    return OPENDAQ_SUCCESS;
}

ErrCode ConnectionParamsBuilderImpl::getPortExplicit(Bool* portExplicit)
{
    OPENDAQ_PARAM_NOT_NULL(portExplicit);

    *portExplicit = this->portExplicit;
    return OPENDAQ_SUCCESS;
}

OPENDAQ_DEFINE_CLASS_FACTORY_WITH_INTERFACE(LIBRARY_FACTORY, ConnectionParamsBuilder, IConnectionParamsBuilder)

END_NAMESPACE_OPENDAQ
