#include <copendaq.h>

#include <gtest/gtest.h>

#include <opendaq/opendaq.h>
#include <opendaq/component_type_builder_factory.h>

class COpendaqModuleManagerTest : public testing::Test
{
    void SetUp() override
    {
        daqList* sinks = nullptr;
        daqList_createList(&sinks);

        daqLoggerSink* sink = nullptr;
        daqLoggerSink_createStdErrLoggerSink(&sink);
        daqList_pushBack(sinks, sink);

        daqLogger* logger = nullptr;
        daqLogger_createLogger(&logger, sinks, daqLogLevel::daqLogLevelDebug);

        daqTypeManager* typeManager = nullptr;
        daqTypeManager_createTypeManager(&typeManager);

        daqDict *options = nullptr, *discoveryServers = nullptr;
        daqDict_createDict(&options);
        daqDict_createDict(&discoveryServers);

        daqContext_createContext(&ctx, nullptr, logger, typeManager, nullptr, nullptr, options, discoveryServers);

        daqBaseObject_releaseRef(discoveryServers);
        daqBaseObject_releaseRef(options);
        daqBaseObject_releaseRef(typeManager);
        daqBaseObject_releaseRef(logger);
        daqBaseObject_releaseRef(sink);
        daqBaseObject_releaseRef(sinks);
    }

    void TearDown() override
    {
        daqBaseObject_releaseRef(ctx);
    }

protected:
    daqContext* ctx = nullptr;
};

// Even just constructing and destroying the ModuleManager produces leaks on some platforms
TEST_F(COpendaqModuleManagerTest, DISABLED_ModuleManager)
{
    daqModuleManager* moduleManager = nullptr;

    daqString* path = nullptr;
    daqString_createString(&path, ".");
    daqModuleManager_createModuleManager(&moduleManager, path);
    ASSERT_NE(moduleManager, nullptr);

    daqModuleManager_loadModules(moduleManager, ctx);

    daqList* modules = nullptr;
    daqModuleManager_getModules(moduleManager, &modules);

    ASSERT_NE(modules, nullptr);
    daqSizeT size = 0;
    daqList_getCount(modules, &size);
    ASSERT_GT(size, 0u);

    daqModule* module = nullptr;
    daqList_getItemAt(modules, 0, (daqBaseObject**) &module);
    ASSERT_NE(module, nullptr);

    daqModuleInfo* info = nullptr;
    daqModule_getModuleInfo(module, &info);
    ASSERT_NE(info, nullptr);

    daqString* name = nullptr;
    daqModuleInfo_getId(info, &name);
    ASSERT_NE(name, nullptr);

    daqBaseObject_releaseRef(name);
    daqBaseObject_releaseRef(info);
    daqBaseObject_releaseRef(module);
    daqBaseObject_releaseRef(modules);
    daqBaseObject_releaseRef(moduleManager);
    daqBaseObject_releaseRef(path);
}

TEST_F(COpendaqModuleManagerTest, ConnectionParams)
{
    const daq::ComponentTypePtr type = daq::DeviceTypeBuilder().setId("OpenDAQNativeConfiguration").setName("Native").build();
    const daq::StringPtr connectionString = "daq.nd://127.0.0.1:7443";
    const auto config = daq::PropertyObject();
    const auto option = daq::TransportOptionBuilder("tls").setPort(7443).build();
    const auto loginParameters =
        daq::LoginParametersBuilder().setAuthenticationMethod(daq::StandardAnonymousAuthenticationMethod()).build();

    daqConnectionParamsBuilder* builder = nullptr;
    ASSERT_EQ(daqConnectionParamsBuilder_createConnectionParamsBuilder(&builder), DAQ_SUCCESS);
    const auto builderPtr = daq::ConnectionParamsBuilderPtr::Adopt((daq::IConnectionParamsBuilder*) builder);
    daqConnectionParamsBuilder_setComponentType(builder, (daqComponentType*) type.getObject());
    daqConnectionParamsBuilder_setConnectionString(builder, (daqString*) connectionString.getObject());
    daqConnectionParamsBuilder_setConfig(builder, (daqPropertyObject*) config.getObject());
    daqConnectionParamsBuilder_setTransportOption(builder, (daqTransportOption*) option.getObject());
    daqConnectionParamsBuilder_setLoginParameters(builder, (daqLoginParameters*) loginParameters.getObject());
    daqConnectionParamsBuilder_setPortExplicit(builder, True);

    daqConnectionParams* params = nullptr;
    ASSERT_EQ(daqConnectionParamsBuilder_build(builder, &params), DAQ_SUCCESS);
    const auto paramsPtr = daq::ConnectionParamsPtr::Adopt((daq::IConnectionParams*) params);

    daqComponentType* paramsType = nullptr;
    daqConnectionParams_getComponentType(params, &paramsType);
    ASSERT_EQ(daq::ComponentTypePtr::Adopt((daq::IComponentType*) paramsType), type);

    daqString* paramsConnectionString = nullptr;
    daqConnectionParams_getConnectionString(params, &paramsConnectionString);
    ASSERT_EQ(daq::StringPtr::Adopt((daq::IString*) paramsConnectionString), connectionString);

    daqPropertyObject* paramsConfig = nullptr;
    daqConnectionParams_getConfig(params, &paramsConfig);
    ASSERT_EQ(daq::PropertyObjectPtr::Adopt((daq::IPropertyObject*) paramsConfig), config);

    daqTransportOption* paramsOption = nullptr;
    daqConnectionParams_getTransportOption(params, &paramsOption);
    ASSERT_EQ(daq::TransportOptionPtr::Adopt((daq::ITransportOption*) paramsOption), option);

    daqLoginParameters* paramsLoginParameters = nullptr;
    daqConnectionParams_getLoginParameters(params, &paramsLoginParameters);
    ASSERT_EQ(daq::LoginParametersPtr::Adopt((daq::ILoginParameters*) paramsLoginParameters), loginParameters);

    daqBool paramsPortExplicit = False;
    daqConnectionParams_getPortExplicit(params, &paramsPortExplicit);
    ASSERT_TRUE(paramsPortExplicit);
}

TEST_F(COpendaqModuleManagerTest, CreateDevice2AndCreateStreaming2)
{
    const auto instance = daq::Instance();
    daq::ModulePtr refModule;
    for (const auto& module : instance.getModuleManager().getModules())
    {
        const auto id = module.getModuleInfo().getId();
        if (id.assigned() && id == "ReferenceDevice")
            refModule = module;
    }
    ASSERT_TRUE(refModule.assigned());

    const auto params = daq::ConnectionParamsBuilder()
                            .setComponentType(refModule.getAvailableDeviceTypes().get("daqref"))
                            .setConnectionString("daqref://device0")
                            .build();
    auto* module = (daqModule*) refModule.getObject();

    daqDevice* device = nullptr;
    ASSERT_EQ(daqModule_createDevice2(module, &device, nullptr, (daqConnectionParams*) params.getObject()), DAQ_SUCCESS);
    ASSERT_TRUE(daq::DevicePtr::Adopt((daq::IDevice*) device).assigned());

    daqStreaming* streaming = nullptr;
    ASSERT_EQ(daqModule_createStreaming2(module, &streaming, (daqConnectionParams*) params.getObject()), DAQ_ERR_INVALIDPARAMETER);
    daqClearErrorInfo();
}
