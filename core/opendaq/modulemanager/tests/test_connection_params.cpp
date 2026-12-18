#include <opendaq/connection_params_factory.h>
#include <opendaq/transport_option_factory.h>
#include <opendaq/login_parameters_factory.h>
#include <opendaq/authentication_method_factory.h>
#include <coreobjects/property_object_factory.h>
#include <opendaq/component_type_builder_factory.h>
#include <gtest/gtest.h>

using namespace daq;

class ConnectionParamsTest : public testing::Test
{
protected:
    const ComponentTypePtr type =
        DeviceTypeBuilder().setId("OpenDAQNativeConfiguration").setName("Native").setConnectionStringPrefix("daq.nd").build();
};

TEST_F(ConnectionParamsTest, Build)
{
    const auto config = PropertyObject();
    const auto option = TransportOptionBuilder("tls").setPort(7443).build();
    const auto loginParameters = LoginParametersBuilder().setAuthenticationMethod(StandardAnonymousAuthenticationMethod()).build();

    const auto params = ConnectionParamsBuilder()
                            .setComponentType(type)
                            .setConnectionString("daq.nd://127.0.0.1:7443")
                            .setConfig(config)
                            .setTransportOption(option)
                            .setLoginParameters(loginParameters)
                            .setPortExplicit(True)
                            .build();

    ASSERT_EQ(params.getComponentType(), type);
    ASSERT_EQ(params.getConnectionString(), "daq.nd://127.0.0.1:7443");
    ASSERT_EQ(params.getConfig(), config);
    ASSERT_EQ(params.getTransportOption(), option);
    ASSERT_EQ(params.getLoginParameters(), loginParameters);
    ASSERT_TRUE(params.getPortExplicit());
}

TEST_F(ConnectionParamsTest, Defaults)
{
    const auto params = ConnectionParamsBuilder().setComponentType(type).setConnectionString("daq.nd://127.0.0.1").build();

    ASSERT_TRUE(params.getConfig().assigned());
    ASSERT_EQ(params.getConfig().getAllProperties().getCount(), 0u);
    ASSERT_FALSE(params.getTransportOption().assigned());
    ASSERT_FALSE(params.getLoginParameters().assigned());
    ASSERT_FALSE(params.getPortExplicit());
}

TEST_F(ConnectionParamsTest, BuildWithoutComponentTypeOrConnectionStringFails)
{
    ASSERT_THROW(ConnectionParamsBuilder().setConnectionString("daq.nd://127.0.0.1").build(), InvalidParameterException);
    ASSERT_THROW(ConnectionParamsBuilder().setComponentType(type).build(), InvalidParameterException);
}
