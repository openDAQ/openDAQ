#include "test_helpers.h"
#include <gtest/gtest.h>
#include <opendaq/module_impl.h>
#include <opendaq/instance_factory.h>
#include <opendaq/component_type_builder_factory.h>
#include <opendaq/device_type_factory.h>
#include <opendaq/function_block_type_factory.h>
#include <opendaq/server_type_factory.h>
#include <opendaq/streaming_type_factory.h>
#include <opendaq/connection_params_factory.h>
#include <opendaq/transport_option_factory.h>
#include <opendaq/login_parameters_factory.h>
#include <opendaq/authentication_method_factory.h>

using ModuleCallbacksTest = testing::Test;

BEGIN_NAMESPACE_OPENDAQ

class TestModuleImpl : public Module
{
public:

    static PropertyObjectPtr CreatePartialConfigObject()
    {
        PropertyObjectPtr partial = PropertyObject();
        auto childObj1 = PropertyObject();
        childObj1.addProperty(StringProperty("foo", "bar"));
        partial.addProperty(ObjectProperty("child", childObj1));
        return partial;
    }

    static PropertyObjectPtr CreateInvalidConfigObject()
    {
        PropertyObjectPtr invalid = PropertyObject();
        auto childObj1 = PropertyObject();
        invalid.addProperty(BoolProperty("foo", false));
        childObj1.addProperty(IntProperty("foo", 1));
        childObj1.addProperty(StringProperty("invalid", "bar"));
        invalid.addProperty(ObjectProperty("invalidchild", childObj1));
        return invalid;
    }

    TestModuleImpl()
        : Module("name", VersionInfo(1, 0, 0), NullContext(), "id")
    {
        obj = PropertyObject();
        obj.addProperty(StringProperty("foo", "bar"));

        auto childObj1 = PropertyObject();
        childObj1.addProperty(StringProperty("foo", "bar"));

        auto childObj2 = PropertyObject();
        childObj2.addProperty(StringProperty("foo", "bar"));

        childObj1.addProperty(ObjectProperty("child", childObj2));
        obj.addProperty(ObjectProperty("child", childObj1));
    }

    void configValid(const PropertyObjectPtr& config, const PropertyObjectPtr& reference) 
    {
        ASSERT_EQ(config.getAllProperties().getCount(), reference.getAllProperties().getCount());
        for (const auto& prop : reference.getAllProperties())
        {
            const auto name = prop.getName();
            ASSERT_TRUE(config.hasProperty(name));
            if (prop.getValueType() == ctObject)
                configValid(config.getPropertyValue(name), reference.getPropertyValue(name));
        }
    }

    ListPtr<IDeviceInfo> onGetAvailableDevices() override
    {
        return availableDevices;
    }

    ComponentTypePtr createConnectableType(const ComponentTypeBuilderPtr& builder) const
    {
        return builder.setId("id")
            .setName("name")
            .setDescription("desc")
            .setConnectionStringPrefix("daqtest")
            .setDefaultConfig(obj)
            .addAuthenticationMethod(StandardAnonymousAuthenticationMethod())
            .setAvailableTransportOptions(Dict<IString, ITransportOption>({{"tls", TransportOptionBuilder("tls").build()}}))
            .build();
    }

    DictPtr<IString, IDeviceType> onGetAvailableDeviceTypes() override
    {
        return Dict<IString, IDeviceType>({{"id", createConnectableType(DeviceTypeBuilder()).asPtr<IDeviceType>()}});
    }

    DevicePtr onCreateDevice(const StringPtr& connectionString, const ComponentPtr& parent, const PropertyObjectPtr& config) override
    {
        configValid(config, obj);
        return {};
    }

    DictPtr<IString, IFunctionBlockType> onGetAvailableFunctionBlockTypes() override
    {
        const ServerTypePtr type = ServerTypeBuilder().setId("id").setName("name").setDescription("desc").setDefaultConfig(obj).build();
        return Dict<IString, IServerType>({{"id", type}});
    }

    FunctionBlockPtr onCreateFunctionBlock(const StringPtr& id, const ComponentPtr& parent, const StringPtr& localId, const PropertyObjectPtr& config) override
    {
        configValid(config, obj);
        return {};
    }

    DictPtr<IString, IServerType> onGetAvailableServerTypes() override
    {
        const ServerTypePtr type = ServerTypeBuilder().setId("id").setName("name").setDescription("desc").setDefaultConfig(obj).build();
        return Dict<IString, IServerType>({{"id", type}});
    }

    ServerPtr onCreateServer(const StringPtr& serverType, const PropertyObjectPtr& serverConfig, const DevicePtr& rootDevice) override
    {
        configValid(serverConfig, obj);
        return {};
    }

    DictPtr<IString, IStreamingType> onGetAvailableStreamingTypes() override
    {
        return Dict<IString, IStreamingType>({{"id", createConnectableType(StreamingTypeBuilder()).asPtr<IStreamingType>()}});
    }

    StreamingPtr onCreateStreaming(const StringPtr& connectionString, const PropertyObjectPtr& config) override
    {
        configValid(config, obj);
        return {};
    }

    PropertyObjectPtr obj;
    ListPtr<IDeviceInfo> availableDevices = List<IDeviceInfo>();
};

class TestConnectionParamsModuleImpl final : public TestModuleImpl
{
public:
    DevicePtr onCreateDevice2(const ComponentPtr& parent, const ConnectionParamsPtr& params) override
    {
        deviceParams = params;
        return {};
    }

    StreamingPtr onCreateStreaming2(const ConnectionParamsPtr& params) override
    {
        streamingParams = params;
        return {};
    }

    ConnectionParamsPtr deviceParams;
    ConnectionParamsPtr streamingParams;
};


TEST_F(ModuleCallbacksTest, TestDeviceCallback)
{
    const auto _module = createWithImplementation<IModule, TestModuleImpl>();

    ASSERT_FALSE(_module.createDevice("daqtest://", nullptr, nullptr).assigned());
    ASSERT_FALSE(_module.createDevice("daqtest://", nullptr, PropertyObject()).assigned());
    ASSERT_FALSE(_module.createDevice("daqtest://", nullptr, TestModuleImpl::CreatePartialConfigObject()).assigned());
    ASSERT_FALSE(_module.createDevice("daqtest://", nullptr, TestModuleImpl::CreateInvalidConfigObject()).assigned());
}

TEST_F(ModuleCallbacksTest, TestFBCallback)
{
    const auto _module = createWithImplementation<IModule, TestModuleImpl>();
    ASSERT_FALSE(_module.createFunctionBlock("id", nullptr, "", nullptr).assigned());
    ASSERT_FALSE(_module.createFunctionBlock("id", nullptr, "", PropertyObject()).assigned());
    ASSERT_FALSE(_module.createFunctionBlock("id", nullptr, "", TestModuleImpl::CreatePartialConfigObject()).assigned());
    ASSERT_FALSE(_module.createFunctionBlock("id", nullptr, "", TestModuleImpl::CreateInvalidConfigObject()).assigned());
}

TEST_F(ModuleCallbacksTest, TestServerCallback)
{
    const auto _module = createWithImplementation<IModule, TestModuleImpl>();
    ASSERT_FALSE(_module.createServer("id", nullptr, nullptr).assigned());
    ASSERT_FALSE(_module.createServer("id", nullptr, PropertyObject()).assigned());
    ASSERT_FALSE(_module.createServer("id", nullptr, TestModuleImpl::CreatePartialConfigObject()).assigned());
    ASSERT_FALSE(_module.createServer("id", nullptr, TestModuleImpl::CreateInvalidConfigObject()).assigned());
}

TEST_F(ModuleCallbacksTest, TestStreamingCallback)
{
    const auto _module = createWithImplementation<IModule, TestModuleImpl>();
    ASSERT_FALSE(_module.createStreaming("daqtest://", nullptr).assigned());
    ASSERT_FALSE(_module.createStreaming("daqtest://", PropertyObject()).assigned());
    ASSERT_FALSE(_module.createStreaming("daqtest://", TestModuleImpl::CreatePartialConfigObject()).assigned());
    ASSERT_FALSE(_module.createStreaming("daqtest://", TestModuleImpl::CreateInvalidConfigObject()).assigned());
}

TEST_F(ModuleCallbacksTest, RootDeviceListed)
{
    const auto _module = createWithImplementation<IModule, TestModuleImpl>();
    auto impl = reinterpret_cast<TestModuleImpl*>(_module.getObject());

    const auto info = DeviceInfo("daqtest://dev");
    info.setDeviceType(DeviceTypeBuilder().setId("id").setDeviceKind(DeviceKind::Adapter).build());
    impl->availableDevices.pushBack(info);
    ASSERT_EQ(_module.getAvailableDevices().getCount(), 1u);

    const auto rootInfo = DeviceInfo("daqtest.root://dev");
    rootInfo.setDeviceType(DeviceTypeBuilder().setId("root").setDeviceKind(DeviceKind::Root).build());
    impl->availableDevices.pushBack(rootInfo);
    ListPtr<IDeviceInfo> devices;
    ASSERT_EQ(_module->getAvailableDevices(&devices), OPENDAQ_ERR_INVALIDSTATE);
    daqClearErrorInfo();
}

TEST_F(ModuleCallbacksTest, CreateDevice2AndCreateStreaming2PassParams)
{
    const auto _module = createWithImplementation<IModule, TestConnectionParamsModuleImpl>();
    auto impl = reinterpret_cast<TestConnectionParamsModuleImpl*>(_module.getObject());

    const auto option = TransportOptionBuilder("tls").setPort(7443).build();
    const auto loginParameters = LoginParametersBuilder().setAuthenticationMethod(StandardAnonymousAuthenticationMethod()).build();
    const auto paramsBuilder = ConnectionParamsBuilder()
                                   .setConnectionString("daqtest://dev:7443")
                                   .setConfig(TestModuleImpl::CreatePartialConfigObject())
                                   .setTransportOption(option)
                                   .setLoginParameters(loginParameters)
                                   .setPortExplicit(True);
    const ComponentTypePtr deviceType = _module.getAvailableDeviceTypes().get("id");
    const ComponentTypePtr streamingType = _module.getAvailableStreamingTypes().get("id");

    _module.createDevice2(nullptr, paramsBuilder.setComponentType(deviceType).build());
    _module.createStreaming2(paramsBuilder.setComponentType(streamingType).build());

    ASSERT_EQ(impl->deviceParams.getComponentType(), deviceType);
    ASSERT_EQ(impl->streamingParams.getComponentType(), streamingType);
    for (const auto& passed : {impl->deviceParams, impl->streamingParams})
    {
        ASSERT_EQ(passed.getConnectionString(), "daqtest://dev:7443");
        impl->configValid(passed.getConfig(), impl->obj);
        ASSERT_EQ(passed.getTransportOption(), option);
        ASSERT_EQ(passed.getLoginParameters(), loginParameters);
        ASSERT_TRUE(passed.getPortExplicit());
    }
}

TEST_F(ModuleCallbacksTest, LegacyCreateRejectsLoginParametersAndTransportOption)
{
    const auto _module = createWithImplementation<IModule, TestModuleImpl>();

    const auto withLoginParameters =
        ConnectionParamsBuilder()
            .setConnectionString("daqtest://dev")
            .setLoginParameters(LoginParametersBuilder().setAuthenticationMethod(StandardAnonymousAuthenticationMethod()).build());
    const auto withTransportOption =
        ConnectionParamsBuilder().setConnectionString("daqtest://dev").setTransportOption(TransportOptionBuilder("tls").build());

    for (const auto& paramsBuilder : {withLoginParameters, withTransportOption})
    {
        ASSERT_THROW(_module.createDevice2(nullptr, paramsBuilder.setComponentType(_module.getAvailableDeviceTypes().get("id")).build()),
                     NotSupportedException);
        ASSERT_THROW(_module.createStreaming2(paramsBuilder.setComponentType(_module.getAvailableStreamingTypes().get("id")).build()),
                     NotSupportedException);
    }
}

TEST_F(ModuleCallbacksTest, Create2RejectsParamsThatDontFitTheType)
{
    const auto _module = createWithImplementation<IModule, TestModuleImpl>();
    const ComponentTypePtr deviceType = _module.getAvailableDeviceTypes().get("id");
    const ComponentTypePtr streamingType = _module.getAvailableStreamingTypes().get("id");
    const auto otherType = DeviceTypeBuilder().setId("other").setName("name").setConnectionStringPrefix("daqtest").build();

    const auto rejectedDeviceParams = {
        ConnectionParamsBuilder().setComponentType(streamingType).setConnectionString("daqtest://dev"),
        ConnectionParamsBuilder().setComponentType(otherType).setConnectionString("daqtest://dev"),
        ConnectionParamsBuilder().setComponentType(deviceType).setConnectionString("other://dev"),
        ConnectionParamsBuilder()
            .setComponentType(deviceType)
            .setConnectionString("daqtest://dev")
            .setTransportOption(TransportOptionBuilder("plain").build()),
        ConnectionParamsBuilder()
            .setComponentType(deviceType)
            .setConnectionString("daqtest://dev")
            .setLoginParameters(LoginParametersBuilder()
                                    .setAuthenticationMethod(StandardUserNamePasswordAuthenticationMethod())
                                    .setCredentials(Dict<IString, IString>({{"UserName", "user"}, {"Password", "pass"}}))
                                    .build()),
    };
    for (const auto& paramsBuilder : rejectedDeviceParams)
    {
        ASSERT_THROW(_module.createDevice2(nullptr, paramsBuilder.build()), InvalidParameterException);
    }

    ASSERT_THROW(
        _module.createStreaming2(ConnectionParamsBuilder().setComponentType(deviceType).setConnectionString("daqtest://dev").build()),
        InvalidParameterException);
}

TEST_F(ModuleCallbacksTest, CreateDeviceAndCreateStreamingReachCreate2)
{
    const auto _module = createWithImplementation<IModule, TestConnectionParamsModuleImpl>();
    auto impl = reinterpret_cast<TestConnectionParamsModuleImpl*>(_module.getObject());

    _module.createDevice("daqtest://dev", nullptr, nullptr);
    _module.createStreaming("daqtest://dev", nullptr);

    for (const auto& passed : {impl->deviceParams, impl->streamingParams})
    {
        ASSERT_EQ(passed.getComponentType().getId(), "id");
        ASSERT_EQ(passed.getConnectionString(), "daqtest://dev");
        impl->configValid(passed.getConfig(), impl->obj);
        ASSERT_FALSE(passed.getTransportOption().assigned());
        ASSERT_FALSE(passed.getLoginParameters().assigned());
    }
}

END_NAMESPACE_OPENDAQ
