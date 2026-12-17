#include <opendaq/component_factory.h>
#include <config_protocol/config_client_object_ptr.h>
#include <opendaq/context_factory.h>
#include <coreobjects/property_factory.h>
#include <gtest/gtest.h>
#include <coreobjects/property_object_internal_ptr.h>
#include <opendaq/mock/mock_fb_module.h>
#include <opendaq/instance_factory.h>
#include <opendaq/data_descriptor_factory.h>
#include <opendaq/signal_config_ptr.h>
#include <opendaq/folder_config_ptr.h>
#include <opendaq/input_port_factory.h>
#include <opendaq/signal_factory.h>
#include <opendaq/tags_private_ptr.h>
#include <opendaq/component_status_container_private_ptr.h>
#include <opendaq/component_status_container_ptr.h>
#include <opendaq/device_domain_factory.h>
#include <coreobjects/property_object_factory.h>
#include <opendaq/mock/advanced_components_setup_utils.h>
#include "config_protocol/config_protocol_server.h"
#include "config_protocol/config_protocol_client.h"
#include "config_protocol/config_client_device_impl.h"
#include <coreobjects/user_factory.h>
#include <opendaq/mock/mock_streaming_factory.h>
#include <opendaq/mock/mock_physical_device.h>
#include <opendaq/logger_factory.h>
#include <opendaq/logger_sink_factory.h>
#include <opendaq/logger_sink_last_message_private_ptr.h>
#include <coreobjects/property_object_class_factory.h>
#include <opendaq/add_component_config_factory.h>
#include <opendaq/device_info_factory.h>
#include <opendaq/device_info_internal_ptr.h>
#include <opendaq/transport_option_factory.h>
#include <opendaq/component_type_builder_factory.h>
#include <opendaq/component_private_ptr.h>

using namespace daq;
using namespace daq::config_protocol;

class ConfigCoreEventTest : public testing::Test
{
public:
    void SetUp() override
    {
        serverDevice = test_utils::createTestDevice();
        clientContext = createClientContext();
        connectClient();
    }

    // Creates a client context whose warnings are captured by clientLogSink.
    ContextPtr createClientContext()
    {
        const auto logSink = LastMessageLoggerSink();
        logSink.setLevel(LogLevel::Warn);
        auto logSinks = DefaultSinks(nullptr);
        logSinks.pushBack(logSink);
        clientLogSink = logSink;
        return NullContext(LoggerWithSinks(logSinks));
    }

    // (Re)creates the server and a client using clientContext, and connects the client.
    void connectClient(uint16_t protocolVersion = GetLatestConfigProtocolVersion())
    {
        const auto anonymousUser = User("", "");
        server =
            std::make_unique<ConfigProtocolServer>(serverDevice,
                                                   std::bind(&ConfigCoreEventTest::serverNotificationReady, this, std::placeholders::_1),
                                                   anonymousUser,
                                                   ClientType::Control,
                                                   test_utils::dummyExtSigFolder(serverDevice.getContext()));

        client =
            std::make_unique<ConfigProtocolClient<ConfigClientDeviceImpl>>(
                clientContext,
                std::bind(&ConfigCoreEventTest::sendRequestAndGetReply, this, std::placeholders::_1),
                std::bind(&ConfigCoreEventTest::sendNoReplyRequest, this, std::placeholders::_1),
                nullptr,
                nullptr,
                nullptr
            );

        clientDevice = client->connect(nullptr, protocolVersion);
        clientDevice.asPtr<IPropertyObjectInternal>().enableCoreEventTrigger();
    }

protected:
    DevicePtr serverDevice;
    DevicePtr clientDevice;
    std::unique_ptr<ConfigProtocolServer> server;
    std::unique_ptr<ConfigProtocolClient<ConfigClientDeviceImpl>> client;
    ContextPtr clientContext;
    // The logger passes messages to its sinks on a thread of its own, so a warning arrives some time after the call
    // that logged it: wait for it with a timeout.
    LastMessageLoggerSinkPrivatePtr clientLogSink;
    BaseObjectPtr notificationObj;

    //To simulate disconnected server - notifications from server are dropped
    bool disconnected = false;

    // server handling
    void serverNotificationReady(const PacketBuffer& notificationPacket) const
    {
        if (disconnected)
            return;
        client->triggerNotificationPacket(notificationPacket);
    }

    // client handling
    PacketBuffer sendRequestAndGetReply(const PacketBuffer& requestPacket) const
    {
        auto replyPacket = server->processRequestAndGetReply(requestPacket);
        return replyPacket;
    }

    void sendNoReplyRequest(const PacketBuffer& requestPacket) const
    {
        // callback is not expected to be called within this test group
        assert(false);
        server->processNoReplyRequest(requestPacket);
    }
};

TEST_F(ConfigCoreEventTest, PropertyValueChanged)
{
    const auto clientComponent = client->getDevice().findComponent("IO/AI/Ch");
    const auto serverComponent = serverDevice.findComponent("IO/AI/Ch");

    int callCount = 0;
    clientContext.getOnCoreEvent() +=
        [&](const ComponentPtr& comp, const CoreEventArgsPtr& args)
        {
            ASSERT_EQ(args.getEventId(), static_cast<Int>(CoreEventId::PropertyValueChanged));
            ASSERT_EQ(args.getEventName(), "PropertyValueChanged");
            ASSERT_EQ(comp, clientComponent);
            ASSERT_TRUE(args.getParameters().hasKey("Name"));
            ASSERT_TRUE(args.getParameters().hasKey("Value"));
            ASSERT_TRUE(args.getParameters().hasKey("Path"));
            ASSERT_EQ(comp, args.getParameters().get("Owner"));

            callCount++;
        };
    
    serverComponent.setPropertyValue("StrProp", "foo");
    ASSERT_EQ(clientComponent.getPropertyValue("StrProp"), "foo");
    serverComponent.setPropertyValue("StrProp", "bar");
    ASSERT_EQ(clientComponent.getPropertyValue("StrProp"), "bar");
    serverComponent.clearPropertyValue("StrProp");
    ASSERT_EQ(clientComponent.getPropertyValue("StrProp"), "-");
    ASSERT_EQ(callCount, 3);
}

TEST_F(ConfigCoreEventTest, PropertyChangedNested)
{
    const auto clientComponent = client->getDevice().findComponent("AdvancedPropertiesComponent");
    const auto serverComponent = serverDevice.findComponent("AdvancedPropertiesComponent");

    int callCount = 0;
    
    const auto obj1 = clientComponent.getPropertyValue("ObjectWithMetadata");
    const auto obj2 = clientComponent.getPropertyValue("ObjectWithMetadata.child");

    clientContext.getOnCoreEvent() += [&](const ComponentPtr& comp, const CoreEventArgsPtr& args)
    {
        ASSERT_EQ(args.getEventId(), static_cast<Int>(CoreEventId::PropertyValueChanged));
        ASSERT_EQ(args.getEventName(), "PropertyValueChanged");
        ASSERT_EQ(comp, clientComponent);
        ASSERT_TRUE(args.getParameters().hasKey("Value"));
        ASSERT_EQ(args.getParameters().get("Name"), "String");

        if (callCount == 0)
        {
            ASSERT_EQ(obj1, args.getParameters().get("Owner"));
            ASSERT_EQ("ObjectWithMetadata", args.getParameters().get("Path"));
        }
        else
        {
            ASSERT_EQ(obj2, args.getParameters().get("Owner"));
            ASSERT_EQ("ObjectWithMetadata.child", args.getParameters().get("Path"));
        }

        callCount++;
    };

    serverComponent.setPropertyValue("ObjectWithMetadata.String", "foo");
    serverComponent.setPropertyValue("ObjectWithMetadata.child.String", "bar");

    ASSERT_EQ(clientComponent.getPropertyValue("ObjectWithMetadata.String"), "foo");
    ASSERT_EQ(clientComponent.getPropertyValue("ObjectWithMetadata.child.String"), "bar");

    ASSERT_EQ(callCount, 2);
}

TEST_F(ConfigCoreEventTest, PropertyObjectUpdateEnd)
{
    const auto clientComponent = client->getDevice().findComponent("AdvancedPropertiesComponent");
    const auto serverComponent = serverDevice.findComponent("AdvancedPropertiesComponent");

    int propChangeCount = 0;
    int updateCount = 0;
    int otherCount = 0;
    
    clientContext.getOnCoreEvent() +=
        [&](const ComponentPtr& comp, const CoreEventArgsPtr& args)
        {
            const auto params = args.getParameters();

            if (comp != clientComponent)
                return;

            const StringPtr path = params.get("Path");
            if (path.assigned() && path != "")
                return;

            DictPtr<IString, IBaseObject> updated;
            switch (static_cast<CoreEventId>(args.getEventId()))
            {
                case CoreEventId::PropertyValueChanged:
                    propChangeCount++;
                    break;
                case CoreEventId::PropertyObjectUpdateEnd:
                    updateCount++;
                    updated = params.get("UpdatedProperties");
                    ASSERT_EQ(updated.getCount(), 2u);
                    ASSERT_EQ(args.getEventName(), "PropertyObjectUpdateEnd");
                    ASSERT_EQ(comp, params.get("Owner"));
                    break;
                default:
                    otherCount++;
                    break;
            }            
        };

    serverComponent.beginUpdate();
    serverComponent.setPropertyValue("Integer", 3);
    serverComponent.setPropertyValue("Float", 1);
    serverComponent.endUpdate();
    
    serverComponent.beginUpdate();
    serverComponent.clearPropertyValue("Integer");
    serverComponent.clearPropertyValue("Float");
    serverComponent.endUpdate();

    ASSERT_EQ(propChangeCount, 0);
    ASSERT_EQ(updateCount, 2);
    ASSERT_EQ(otherCount, 0);

    ASSERT_EQ(clientComponent.getPropertyValue("Integer"), serverComponent.getPropertyValue("Integer"));
    ASSERT_EQ(clientComponent.getPropertyValue("Float"), serverComponent.getPropertyValue("Float"));
}


TEST_F(ConfigCoreEventTest, PropertyObjectUpdateEndNested)
{
    const auto clientComponent = client->getDevice().findComponent("AdvancedPropertiesComponent");
    const auto serverComponent = serverDevice.findComponent("AdvancedPropertiesComponent");

    const PropertyObjectPtr serverObj1 = serverComponent.getPropertyValue("ObjectWithMetadata");
    const PropertyObjectPtr serverObj2 = serverComponent.getPropertyValue("ObjectWithMetadata.child");

    const PropertyObjectPtr obj1 = clientComponent.getPropertyValue("ObjectWithMetadata");
    const PropertyObjectPtr obj2 = clientComponent.getPropertyValue("ObjectWithMetadata.child");

    int updateCount = 0;
    
    clientContext.getOnCoreEvent() +=
        [&](const ComponentPtr& comp, const CoreEventArgsPtr& args)
        {
            DictPtr<IString, IBaseObject> updated;
            ASSERT_EQ(args.getEventId(), static_cast<Int>(CoreEventId::PropertyObjectUpdateEnd));
            updateCount++;
            updated = args.getParameters().get("UpdatedProperties");
            ASSERT_EQ(updated.getCount(), 1u);
            ASSERT_EQ(args.getEventName(), "PropertyObjectUpdateEnd");
            if (updateCount == 1)
                ASSERT_EQ(obj1, args.getParameters().get("Owner"));
            else
                ASSERT_EQ(obj2, args.getParameters().get("Owner"));
        };

    serverObj1.beginUpdate();
    serverObj1.setPropertyValue("String", "foo");
    serverObj1.endUpdate();
    
    serverObj2.beginUpdate();
    serverObj2.setPropertyValue("String", "foo");
    serverObj2.endUpdate();

    ASSERT_EQ(updateCount, 2);
    ASSERT_EQ(clientComponent.getPropertyValue("ObjectWithMetadata.String"), serverComponent.getPropertyValue("ObjectWithMetadata.String"));
    ASSERT_EQ(clientComponent.getPropertyValue("ObjectWithMetadata.child.String"), serverComponent.getPropertyValue("ObjectWithMetadata.child.String"));
}

TEST_F(ConfigCoreEventTest, PropertyAdded)
{
    const auto clientComponent = client->getDevice().findComponent("AdvancedPropertiesComponent");
    const auto serverComponent = serverDevice.findComponent("AdvancedPropertiesComponent");

    int addCount = 0;
    clientContext.getOnCoreEvent() +=
        [&](const ComponentPtr& comp, const CoreEventArgsPtr& args)
        {
            ASSERT_EQ(args.getEventId(), static_cast<Int>(CoreEventId::PropertyAdded));
            ASSERT_EQ(args.getEventName(), "PropertyAdded");
            ASSERT_TRUE(args.getParameters().hasKey("Property"));
            ASSERT_EQ(comp, args.getParameters().get("Owner"));
            addCount++;
        };

    serverComponent.addProperty(StringProperty("test1", "foo"));
    serverComponent.addProperty(StringProperty("test2", "bar"));
    serverComponent.addProperty(FloatProperty("test3", 1.123));
    ASSERT_EQ(addCount, 3);

    ASSERT_EQ(clientComponent.getPropertyValue("test1"), serverComponent.getPropertyValue("test1"));
    ASSERT_EQ(clientComponent.getPropertyValue("test2"), serverComponent.getPropertyValue("test2"));
    ASSERT_EQ(clientComponent.getPropertyValue("test3"), serverComponent.getPropertyValue("test3"));
}

TEST_F(ConfigCoreEventTest, PropertyAddedNested)
{
    const auto clientComponent = client->getDevice().findComponent("AdvancedPropertiesComponent");
    const auto serverComponent = serverDevice.findComponent("AdvancedPropertiesComponent");
    
    const PropertyObjectPtr serverObj1 = serverComponent.getPropertyValue("ObjectWithMetadata");
    const PropertyObjectPtr serverObj2 = serverComponent.getPropertyValue("ObjectWithMetadata.child");

    const PropertyObjectPtr obj1 = clientComponent.getPropertyValue("ObjectWithMetadata");
    const PropertyObjectPtr obj2 = clientComponent.getPropertyValue("ObjectWithMetadata.child");

    int addCount = 0;
    clientContext.getOnCoreEvent() +=
        [&](const ComponentPtr& /*comp*/, const CoreEventArgsPtr& args)
        {
            ASSERT_EQ(args.getEventId(), static_cast<Int>(CoreEventId::PropertyAdded));
            ASSERT_EQ(args.getEventName(), "PropertyAdded");
            ASSERT_TRUE(args.getParameters().hasKey("Property"));

            if (addCount == 0)
                ASSERT_EQ(obj1, args.getParameters().get("Owner"));
            else
                ASSERT_EQ(obj2, args.getParameters().get("Owner"));

            addCount++;
        };
    
    serverObj1.addProperty(StringProperty("test", "foo"));
    serverObj2.addProperty(StringProperty("test", "foo"));
    ASSERT_EQ(addCount, 2);
}

TEST_F(ConfigCoreEventTest, PropertyObjectAddedNestedAfterConnect)
{
    const auto clientComponent = client->getDevice().findComponent("AdvancedPropertiesComponent");
    const auto serverComponent = serverDevice.findComponent("AdvancedPropertiesComponent");

    const PropertyObjectPtr serverObj = serverComponent.getPropertyValue("ObjectWithMetadata");
    const PropertyObjectPtr clientObj = clientComponent.getPropertyValue("ObjectWithMetadata");

    int addCount = 0;
    clientContext.getOnCoreEvent() +=
        [&](const ComponentPtr& comp, const CoreEventArgsPtr& args)
        {
            ASSERT_EQ(args.getEventId(), static_cast<Int>(CoreEventId::PropertyAdded));
            ASSERT_EQ(args.getEventName(), "PropertyAdded");
            ASSERT_TRUE(args.getParameters().hasKey("Property"));
            ASSERT_TRUE(args.getParameters().hasKey("Owner"));
            ASSERT_TRUE(args.getParameters().hasKey("Path"));
            ASSERT_EQ(args.getParameters().get("Path"), "ObjectWithMetadata");
            ASSERT_EQ(args.getParameters().get("Owner"), clientObj);
            ASSERT_EQ(comp, clientComponent);
            addCount++;
        };

    auto newNestedObj = PropertyObject();
    newNestedObj.addProperty(StringProperty("InnerString", "InnerValue"));
    serverObj.addProperty(ObjectProperty("NewNestedObj", newNestedObj));

    const PropertyObjectPtr clientNewNestedObj = clientObj.getPropertyValue("NewNestedObj");
    ASSERT_TRUE(clientNewNestedObj.hasProperty("InnerString"));
    ASSERT_EQ(clientNewNestedObj.getPropertyValue("InnerString"), "InnerValue");

    ASSERT_EQ(addCount, 1);
}

TEST_F(ConfigCoreEventTest, SetPropertyValueNestedObjectPropertyAfterConnect)
{
    const auto clientComponent = client->getDevice().findComponent("AdvancedPropertiesComponent");
    const auto serverComponent = serverDevice.findComponent("AdvancedPropertiesComponent");

    // Replace nested PropertyObject value with a new one.
    const auto newChildObj = PropertyObject();
    newChildObj.addProperty(StringProperty("String", "child_new_value"));
    newChildObj.addProperty(IntProperty("Additional", 42));

    ASSERT_THROW(serverComponent.setPropertyValue("ObjectWithMetadata.child", newChildObj), AccessDeniedException) << "Setting the new property object via the method setPropertyValue should is not allowed";
}

TEST_F(ConfigCoreEventTest, PropertyRemoved)
{
    const auto clientComponent = client->getDevice().findComponent("AdvancedPropertiesComponent");
    const auto serverComponent = serverDevice.findComponent("AdvancedPropertiesComponent");

    int removeCount = 0;
    clientContext.getOnCoreEvent() +=
        [&](const ComponentPtr& comp, const CoreEventArgsPtr& args)
        {
            ASSERT_EQ(args.getEventId(), static_cast<Int>(CoreEventId::PropertyRemoved));
            ASSERT_EQ(args.getEventName(), "PropertyRemoved");
            ASSERT_TRUE(args.getParameters().hasKey("Name"));
            ASSERT_EQ(comp, args.getParameters().get("Owner"));
            ASSERT_EQ(comp, clientComponent);
            removeCount++;
        };

    serverComponent.removeProperty("Integer");
    serverComponent.removeProperty("Float");
    serverComponent.removeProperty("String");
    ASSERT_EQ(removeCount, 3);

    ASSERT_FALSE(clientComponent.hasProperty("Integer"));
    ASSERT_FALSE(clientComponent.hasProperty("Float"));
    ASSERT_FALSE(clientComponent.hasProperty("String"));
}

TEST_F(ConfigCoreEventTest, PropertyRemovedNested)
{
    const auto clientComponent = client->getDevice().findComponent("AdvancedPropertiesComponent");
    const auto serverComponent = serverDevice.findComponent("AdvancedPropertiesComponent");
    
    const PropertyObjectPtr serverObj1 = serverComponent.getPropertyValue("ObjectWithMetadata");
    const PropertyObjectPtr serverObj2 = serverComponent.getPropertyValue("ObjectWithMetadata.child");

    const PropertyObjectPtr obj1 = clientComponent.getPropertyValue("ObjectWithMetadata");
    const PropertyObjectPtr obj2 = clientComponent.getPropertyValue("ObjectWithMetadata.child");

    int removeCount = 0;
    clientContext.getOnCoreEvent() +=
        [&](const ComponentPtr& /*comp*/, const CoreEventArgsPtr& args)
        {
            ASSERT_EQ(args.getEventId(), static_cast<Int>(CoreEventId::PropertyRemoved));
            ASSERT_EQ(args.getEventName(), "PropertyRemoved");
            ASSERT_TRUE(args.getParameters().hasKey("Name"));

            if (removeCount == 0)
                ASSERT_EQ(obj1, args.getParameters().get("Owner"));
            else
                ASSERT_EQ(obj2, args.getParameters().get("Owner"));

            removeCount++;
        };
    
    serverObj1.removeProperty("String");
    serverObj2.removeProperty("String");
    ASSERT_EQ(removeCount, 2);
}

TEST_F(ConfigCoreEventTest, ComponentAdded)
{
    int addCount = 0;
    const FolderConfigPtr clientFolder = clientDevice.getItem("FB");
    const FolderConfigPtr serverFolder = serverDevice.getItem("FB");

    clientContext.getOnCoreEvent() +=
        [&](const ComponentPtr& comp, const CoreEventArgsPtr& args)
        {
            ASSERT_EQ(args.getEventId(), static_cast<Int>(CoreEventId::ComponentAdded));
            ASSERT_EQ(args.getEventName(), "ComponentAdded");
            ASSERT_TRUE(args.getParameters().hasKey("Component"));
            ASSERT_EQ(args.getParameters().get("Component"), clientFolder.getItems()[addCount]);
            ASSERT_EQ(comp, clientFolder);
            addCount++;
        };

    const auto fb1 =
        createWithImplementation<IFunctionBlock, test_utils::MockFb1Impl>(serverDevice.getContext(), serverFolder, "newFb1");
    const auto fb2 =
        createWithImplementation<IFunctionBlock, test_utils::MockFb1Impl>(serverDevice.getContext(), serverFolder, "newFb2");
    const auto fb3 =
        createWithImplementation<IFunctionBlock, test_utils::MockFb1Impl>(serverDevice.getContext(), serverFolder, "newFb3");


    serverFolder.addItem(fb1);
    serverFolder.addItem(fb2);
    serverFolder.addItem(fb3);

    ASSERT_TRUE(clientFolder.getItem("newFb1").assigned());
    ASSERT_TRUE(clientFolder.getItem("newFb2").assigned());
    ASSERT_TRUE(clientFolder.getItem("newFb3").assigned());

    ASSERT_EQ(addCount, 3);
}

TEST_F(ConfigCoreEventTest, AddDeviceConfigReachesOldClientInLegacyForm)
{
    const auto deviceType = DeviceTypeBuilder().setId("dev").setName("dev").setConnectionStringPrefix("dev").build();
    const auto setAddDeviceConfig = [&deviceType](const ComponentPtr& component)
    {
        component.asPtr<IComponentPrivate>().setComponentConfig(AddDeviceConfig(deviceType, nullptr, False));
    };
    const auto isLegacy = [](const PropertyObjectPtr& config)
    {
        return config.assigned() && config.hasProperty("General");
    };

    const auto serverFb = serverDevice.getDevices()[0].getFunctionBlocks()[0];
    setAddDeviceConfig(serverFb);
    connectClient(26);

    const auto clientFb = clientDevice.getDevices()[0].getFunctionBlocks()[0];
    ASSERT_TRUE(isLegacy(clientFb.asPtr<IComponentPrivate>().getComponentConfig()));
    ASSERT_TRUE(isLegacy(client->getClientComm()->getComponentConfig(serverFb.getGlobalId())));

    const FolderConfigPtr serverFolder = serverDevice.getItem("FB");
    const auto newFb = createWithImplementation<IFunctionBlock, test_utils::MockFb1Impl>(serverDevice.getContext(), serverFolder, "newFb");
    setAddDeviceConfig(newFb);
    serverFolder.addItem(newFb);

    const FolderConfigPtr clientFolder = clientDevice.getItem("FB");
    ASSERT_TRUE(isLegacy(clientFolder.getItem("newFb").asPtr<IComponentPrivate>().getComponentConfig()));
}

TEST_F(ConfigCoreEventTest, AddDeviceConfigReachesServerInFormOfProtocolVersion)
{
    const auto deviceType =
        DeviceTypeBuilder().setId("dev").setName("dev").setConnectionStringPrefix("dev").setDeviceKind(DeviceKind::Mirrored).build();
    auto streamingTypes = Dict<IString, IStreamingType>();
    streamingTypes.set("other", StreamingTypeBuilder().setId("other").setName("other").setConnectionStringPrefix("other").build());
    streamingTypes.set("linked",
                       StreamingTypeBuilder()
                           .setId("linked")
                           .setName("linked")
                           .setConnectionStringPrefix("linked")
                           .setLinkedDeviceType(deviceType)
                           .build());
    const auto addConfig = AddDeviceConfig(deviceType, streamingTypes, False);
    addConfig.asPtr<IPropertyObject>().addProperty(ObjectProperty("__AuthenticationConfig", PropertyObject()));

    const auto mock = dynamic_cast<test_utils::MockDevice2Impl*>(serverDevice.getObject());

    connectClient(27);
    const auto device = clientDevice.addDevice("mock://test", addConfig);
    const auto uploadedConfig = mock->lastAddDeviceConfig.asPtrOrNull<IAddDeviceConfig>();
    ASSERT_TRUE(uploadedConfig.assigned());
    ASSERT_TRUE(uploadedConfig.asPtr<IPropertyObject>().hasProperty("__AuthenticationConfig"));
    ASSERT_EQ(uploadedConfig.getStreamingOptions().getStreamingType(), "Auto");
    ASSERT_EQ(uploadedConfig.getStreamingOptions().getAvailableStreamingConfigs().getKeyList(), List<IString>("other", "linked"));

    clientDevice.removeDevice(device);
    connectClient(26);
    clientDevice.addDevice("mock://test", addConfig);
    ASSERT_FALSE(mock->lastAddDeviceConfig.supportsInterface<IAddDeviceConfig>());
    const PropertyObjectPtr general = mock->lastAddDeviceConfig.getPropertyValue("General");
    ASSERT_EQ(general.getPropertyValue("PrioritizedStreamingProtocols"),
              List<IString>("linked", "other", "OpenDAQNativeStreaming", "OpenDAQLTStreaming"));
}

TEST_F(ConfigCoreEventTest, ServerComponentAdded)
{
    int addCount = 0;
    const FolderConfigPtr clientFolder = clientDevice.getItem("Srv");
    const FolderConfigPtr serverFolder = serverDevice.getItem("Srv");

    // test if parent assigned for existing server
    ASSERT_EQ(clientFolder.getItems()[0].asPtr<IComponent>().getParent(), clientFolder);

    clientContext.getOnCoreEvent() +=
        [&](const ComponentPtr& comp, const CoreEventArgsPtr& args)
    {
        ASSERT_EQ(args.getEventId(), static_cast<Int>(CoreEventId::ComponentAdded));
        ASSERT_EQ(args.getEventName(), "ComponentAdded");
        ASSERT_TRUE(args.getParameters().hasKey("Component"));
        ASSERT_EQ(args.getParameters().get("Component"), clientFolder.getItems()[addCount + 1]);
        ASSERT_EQ(comp, clientFolder);
        ASSERT_EQ(args.getParameters().get("Component").asPtr<IComponent>().getParent(), clientFolder);
        addCount++;
    };

    const auto srv1 =
        createWithImplementation<IServer, test_utils::MockSrvImpl>(serverDevice.getContext(), serverDevice, "newSrv1");
    const auto srv2 =
        createWithImplementation<IServer, test_utils::MockSrvImpl>(serverDevice.getContext(), serverDevice, "newSrv2");
    const auto srv3 =
        createWithImplementation<IServer, test_utils::MockSrvImpl>(serverDevice.getContext(), serverDevice, "newSrv3");

    serverFolder.addItem(srv1);
    serverFolder.addItem(srv2);
    serverFolder.addItem(srv3);

    ASSERT_TRUE(clientFolder.getItem("newSrv1").assigned());
    ASSERT_TRUE(clientFolder.getItem("newSrv2").assigned());
    ASSERT_TRUE(clientFolder.getItem("newSrv3").assigned());

    ASSERT_EQ(addCount, 3);
}

TEST_F(ConfigCoreEventTest, CustomComponentAdded)
{
    int addCount = 0;
    auto mock = dynamic_cast<test_utils::MockDevice2Impl*>(serverDevice.getObject());

    clientContext.getOnCoreEvent() +=
        [&](const ComponentPtr& comp, const CoreEventArgsPtr& args)
        {
            ASSERT_EQ(args.getEventId(), static_cast<Int>(CoreEventId::ComponentAdded));
            ASSERT_EQ(args.getEventName(), "ComponentAdded");
            ASSERT_TRUE(args.getParameters().hasKey("Component"));
            const auto customComps = clientDevice.getCustomComponents();
            ASSERT_EQ(args.getParameters().get("Component"), customComps[addCount + 1]);
            ASSERT_EQ(comp, clientDevice);
            addCount++;
        };

    const auto comp1 = Component(serverDevice.getContext(), serverDevice, "comp1");
    const auto comp2 = Component(serverDevice.getContext(), serverDevice, "comp2");
    const auto comp3 = Component(serverDevice.getContext(), serverDevice, "comp3");

    mock->addComponentHelper(comp1);
    mock->addComponentHelper(comp2);
    mock->addComponentHelper(comp3);

    ASSERT_TRUE(clientDevice.getItem("comp1").assigned());
    ASSERT_TRUE(clientDevice.getItem("comp2").assigned());
    ASSERT_TRUE(clientDevice.getItem("comp3").assigned());

    ASSERT_EQ(addCount, 3);
}

TEST_F(ConfigCoreEventTest, ComponentRemoved)
{
    int removeCount = 0;
    const FolderConfigPtr clientFolder = clientDevice.getItem("FB");
    const FolderConfigPtr serverFolder = serverDevice.getItem("FB");

    const auto fb1 =
        createWithImplementation<IFunctionBlock, test_utils::MockFb1Impl>(serverDevice.getContext(), serverFolder, "newFb1");
    const auto fb2 =
        createWithImplementation<IFunctionBlock, test_utils::MockFb1Impl>(serverDevice.getContext(), serverFolder, "newFb2");
    const auto fb3 =
        createWithImplementation<IFunctionBlock, test_utils::MockFb1Impl>(serverDevice.getContext(), serverFolder, "newFb3");

    serverFolder.addItem(fb1);
    serverFolder.addItem(fb2);
    serverFolder.addItem(fb3);

    clientContext.getOnCoreEvent() +=
        [&](const ComponentPtr& comp, const CoreEventArgsPtr& args)
        {
            ASSERT_EQ(args.getEventId(), static_cast<Int>(CoreEventId::ComponentRemoved));
            ASSERT_EQ(args.getEventName(), "ComponentRemoved");
            ASSERT_TRUE(args.getParameters().hasKey("Id"));
            ASSERT_EQ(comp, clientFolder);
            removeCount++;
        };

    serverFolder.removeItemWithLocalId("newFb1");
    serverFolder.removeItemWithLocalId("newFb2");
    serverFolder.removeItemWithLocalId("newFb3");

    ASSERT_THROW(clientFolder.getItem("newFb1"), NotFoundException);
    ASSERT_THROW(clientFolder.getItem("newFb2"), NotFoundException);
    ASSERT_THROW(clientFolder.getItem("newFb3"), NotFoundException);
    ASSERT_EQ(removeCount, 3);
}

TEST_F(ConfigCoreEventTest, ServerComponentRemoved)
{
    int removeCount = 0;
    const FolderConfigPtr clientFolder = clientDevice.getItem("Srv");
    const FolderConfigPtr serverFolder = serverDevice.getItem("Srv");

    const auto srv1 =
        createWithImplementation<IServer, test_utils::MockSrvImpl>(serverDevice.getContext(), serverDevice, "newSrv1");
    const auto srv2 =
        createWithImplementation<IServer, test_utils::MockSrvImpl>(serverDevice.getContext(), serverDevice, "newSrv2");
    const auto srv3 =
        createWithImplementation<IServer, test_utils::MockSrvImpl>(serverDevice.getContext(), serverDevice, "newSrv3");

    serverFolder.addItem(srv1);
    serverFolder.addItem(srv2);
    serverFolder.addItem(srv3);

    clientContext.getOnCoreEvent() +=
        [&](const ComponentPtr& comp, const CoreEventArgsPtr& args)
    {
        ASSERT_EQ(args.getEventId(), static_cast<Int>(CoreEventId::ComponentRemoved));
        ASSERT_EQ(args.getEventName(), "ComponentRemoved");
        ASSERT_TRUE(args.getParameters().hasKey("Id"));
        ASSERT_EQ(comp, clientFolder);
        removeCount++;
    };

    serverFolder.removeItemWithLocalId("newSrv1");
    serverFolder.removeItemWithLocalId("newSrv2");
    serverFolder.removeItemWithLocalId("newSrv3");

    ASSERT_THROW(clientFolder.getItem("newSrv1"), NotFoundException);
    ASSERT_THROW(clientFolder.getItem("newSrv2"), NotFoundException);
    ASSERT_THROW(clientFolder.getItem("newSrv3"), NotFoundException);
    ASSERT_EQ(removeCount, 3);
}

TEST_F(ConfigCoreEventTest, CustomComponentRemoved)
{
    int removeCount = 0;
    auto mock = dynamic_cast<test_utils::MockDevice2Impl*>(serverDevice.getObject());
    
    const auto comp1 = Component(serverDevice.getContext(), serverDevice, "comp1");
    const auto comp2 = Component(serverDevice.getContext(), serverDevice, "comp2");
    const auto comp3 = Component(serverDevice.getContext(), serverDevice, "comp3");

    mock->addComponentHelper(comp1);
    mock->addComponentHelper(comp2);
    mock->addComponentHelper(comp3);

    clientContext.getOnCoreEvent() +=
        [&](const ComponentPtr& comp, const CoreEventArgsPtr& args)
        {
            removeCount++;

            ASSERT_EQ(args.getEventId(), static_cast<Int>(CoreEventId::ComponentRemoved));
            ASSERT_EQ(args.getEventName(), "ComponentRemoved");
            ASSERT_TRUE(args.getParameters().hasKey("Id"));
            ASSERT_EQ(static_cast<Int>(clientDevice.getCustomComponents().getCount()), 4 - removeCount);
            ASSERT_EQ(comp, clientDevice);
        };

    mock->removeComponentHelper("comp1");
    mock->removeComponentHelper("comp2");
    mock->removeComponentHelper("comp3");

    ASSERT_THROW(clientDevice.getItem("comp1"), NotFoundException);
    ASSERT_THROW(clientDevice.getItem("comp2"), NotFoundException);
    ASSERT_THROW(clientDevice.getItem("comp3"), NotFoundException);

    ASSERT_EQ(removeCount, 3);
}

TEST_F(ConfigCoreEventTest, SignalConnected)
{
    int connectCount = 0;
    const auto sig = serverDevice.getSignalsRecursive()[0];
    const auto ip = serverDevice.getFunctionBlocks(search::Recursive(search::Any()))[0].getInputPorts()[0];

    clientContext.getOnCoreEvent() +=
        [&](const ComponentPtr& comp, const CoreEventArgsPtr& args)
        {
            ASSERT_EQ(args.getEventId(), static_cast<Int>(CoreEventId::SignalConnected));
            ASSERT_EQ(args.getEventName(), "SignalConnected");
            ASSERT_TRUE(args.getParameters().hasKey("Signal"));
            ASSERT_EQ(args.getParameters().get("Signal"), clientDevice.getSignalsRecursive()[0]);
            ASSERT_EQ(comp, clientDevice.getFunctionBlocks(search::Recursive(search::Any()))[0].getInputPorts()[0]);
            connectCount++;
        };


    ip.connect(sig);
    ip.connect(sig);
    ip.connect(sig);
    
    ASSERT_EQ(connectCount, 3);
}

TEST_F(ConfigCoreEventTest, SignalDisconnected)
{
    int disconnectCount = 0;
    const auto sig = serverDevice.getSignalsRecursive()[0];
    const auto ip = serverDevice.getFunctionBlocks(search::Recursive(search::Any()))[0].getInputPorts()[0];
    
    ip.connect(sig);
    ip.connect(sig);
    ip.connect(sig);

    clientContext.getOnCoreEvent() +=
        [&](const ComponentPtr& comp, const CoreEventArgsPtr& args)
        {
            ASSERT_EQ(args.getEventId(), static_cast<Int>(CoreEventId::SignalDisconnected));
            ASSERT_EQ(args.getEventName(), "SignalDisconnected");
            ASSERT_EQ(comp, clientDevice.getFunctionBlocks(search::Recursive(search::Any()))[0].getInputPorts()[0]);
            disconnectCount++;
        };

    ip.disconnect();
    ip.disconnect();
    ip.disconnect();

    
    ASSERT_EQ(disconnectCount, 1);
}

TEST_F(ConfigCoreEventTest, DataDescriptorChanged)
{
    const auto sig = serverDevice.getSignalsRecursive()[0].asPtr<ISignalConfig>();
    const auto desc1 = DataDescriptorBuilder().setSampleType(SampleType::Float32).setRule(ExplicitDataRule()).build();
    const auto desc2 = DataDescriptorBuilder().setSampleType(SampleType::Float64).setRule(ExplicitDataRule()).build();

    int changeCount = 0;
    DataDescriptorPtr targetDescriptor;

    clientContext.getOnCoreEvent() +=
        [&](const ComponentPtr& comp, const CoreEventArgsPtr& args)
        {
            ASSERT_EQ(args.getEventId(), static_cast<Int>(CoreEventId::DataDescriptorChanged));
            ASSERT_EQ(args.getEventName(), "DataDescriptorChanged");
            ASSERT_TRUE(args.getParameters().hasKey("DataDescriptor"));
            ASSERT_EQ(comp, clientDevice.getSignalsRecursive()[0]);
            ASSERT_EQ(args.getParameters().get("DataDescriptor"), targetDescriptor);
            changeCount++;
        };

    targetDescriptor = desc1;
    sig.setDescriptor(desc1);
    ASSERT_EQ(clientDevice.getSignalsRecursive()[0].getDescriptor(), desc1);
    ASSERT_EQ(changeCount, 1);

    targetDescriptor = desc2;
    sig.setDescriptor(desc2);
    ASSERT_EQ(clientDevice.getSignalsRecursive()[0].getDescriptor(), desc2);
    ASSERT_EQ(changeCount, 2);
}

TEST_F(ConfigCoreEventTest, DataDescriptorUnchanged)
{
    const auto sig = serverDevice.getSignalsRecursive()[0].asPtr<ISignalConfig>();
    const auto desc = DataDescriptorBuilder().setSampleType(SampleType::Float32).setRule(ExplicitDataRule()).build();

    int changeCount = 0;
    clientContext.getOnCoreEvent() +=
        [&](const ComponentPtr& comp, const CoreEventArgsPtr& args)
        {
            ASSERT_EQ(args.getEventId(), static_cast<Int>(CoreEventId::DataDescriptorChanged));
            ASSERT_EQ(args.getEventName(), "DataDescriptorChanged");
            ASSERT_TRUE(args.getParameters().hasKey("DataDescriptor"));
            ASSERT_EQ(comp, clientDevice.getSignalsRecursive()[0]);
            ASSERT_EQ(args.getParameters().get("DataDescriptor"), desc);
            changeCount++;
        };

    sig.setDescriptor(desc);
    sig.setDescriptor(desc);
    sig.setDescriptor(desc);

    ASSERT_EQ(clientDevice.getSignalsRecursive()[0].getDescriptor(), desc);
    ASSERT_EQ(changeCount, 1);
}

TEST_F(ConfigCoreEventTest, ComponentAttributeChanged)
{
    int activeChangeCount = 0;
    int otherChangeCount = 0;
    clientContext.getOnCoreEvent() +=
        [&](const ComponentPtr& /*comp*/, const CoreEventArgsPtr& args)
        {
            auto eventId = args.getEventId();
            if (eventId == static_cast<int>(CoreEventId::AttributeChanged))
            {
                ASSERT_EQ(args.getEventName(), "AttributeChanged");

                auto attrName = args.getParameters().get("AttributeName");
                if (attrName == "LocalActive" || attrName == "Active")
                   activeChangeCount++;
                else
                   otherChangeCount++;
            }
            else if (eventId == static_cast<int>(CoreEventId::PropertyValueChanged))
            {
                ASSERT_EQ(args.getEventName(), "PropertyValueChanged");
                ASSERT_EQ(args.getParameters().get("Name"), "name");
                otherChangeCount++;
            }
        };

    serverDevice.asPtr<IComponentPrivate>().unlockAllAttributes();

    serverDevice.setName("name1");
    serverDevice.setDescription("desc1");
    serverDevice.setActive(false);
    serverDevice.setVisible(false);

    ASSERT_EQ(clientDevice.getName(), "name1");
    ASSERT_EQ(clientDevice.getDescription(), "desc1");
    ASSERT_EQ(clientDevice.getActive(), false);
    ASSERT_EQ(clientDevice.getVisible(), false);

    serverDevice.setName("name2");
    serverDevice.setDescription("desc2");
    serverDevice.setActive(true);
    serverDevice.setVisible(true);
    
    ASSERT_EQ(clientDevice.getName(), "name2");
    ASSERT_EQ(clientDevice.getDescription(), "desc2");
    ASSERT_EQ(clientDevice.getActive(), true);
    ASSERT_EQ(clientDevice.getVisible(), true);

    ASSERT_EQ(otherChangeCount, 8);
    ASSERT_GE(activeChangeCount, 2);
}

TEST_F(ConfigCoreEventTest, ComponentActiveChangedRecursive)
{
    int changeCount = 0;
    clientContext.getOnCoreEvent() +=
        [&](const ComponentPtr& /*comp*/, const CoreEventArgsPtr& args)
        {
            ASSERT_EQ(args.getEventId(), static_cast<Int>(CoreEventId::AttributeChanged));
            ASSERT_EQ(args.getEventName(), "AttributeChanged");
            changeCount++;
        };

    serverDevice.asPtr<IComponentPrivate>().unlockAllAttributes();

    const auto components = clientDevice.getItems(search::Recursive(search::Any()));

    serverDevice.setActive(false);

    for (const auto& comp : components)
    {
        ASSERT_TRUE(comp.getLocalActive());
        ASSERT_FALSE(comp.getParentActive()) << comp.getGlobalId();
        ASSERT_FALSE(comp.getActive());
    }

    serverDevice.setActive(true);
    for (const auto& comp : components)
        ASSERT_TRUE(comp.getActive());
    printf("components: %zu\n", components.getCount());
    printf("changeCount: %d\n", changeCount);
    ASSERT_GE(changeCount, 2);
}

TEST_F(ConfigCoreEventTest, ComponentActiveChangedRecursiveClientCall)
{
    int changeCount = 0;
    clientContext.getOnCoreEvent() +=
        [&](const ComponentPtr& /*comp*/, const CoreEventArgsPtr& args)
        {
            ASSERT_EQ(args.getEventId(), static_cast<Int>(CoreEventId::AttributeChanged));
            ASSERT_EQ(args.getEventName(), "AttributeChanged");
            changeCount++;
        };

    serverDevice.asPtr<IComponentPrivate>().unlockAllAttributes();

    const auto components = clientDevice.getItems(search::Recursive(search::Any()));

    clientDevice.setActive(false);
    for (const auto& comp : components)
    {
        ASSERT_TRUE(comp.getLocalActive());
        ASSERT_FALSE(comp.getParentActive());
        ASSERT_FALSE(comp.getActive());
    }
    clientDevice.setActive(true);
    for (const auto& comp : components)
        ASSERT_TRUE(comp.getActive());
    printf("components: %zu\n", components.getCount());
    printf("changeCount: %d\n", changeCount);
    ASSERT_GE(changeCount, 2);
}

TEST_F(ConfigCoreEventTest, DomainSignalAttributeChanged)
{
    const FolderConfigPtr serverSigFolder = serverDevice.getItem("Sig");
    const auto domainSig = Signal(serverDevice.getContext(), serverSigFolder, "testDomainSig");

    serverSigFolder.addItem(domainSig);

    int changeCount = 0;
    clientContext.getOnCoreEvent() +=
        [&](const ComponentPtr& /*comp*/, const CoreEventArgsPtr& args)
        {
            const FolderPtr sigFolder = clientDevice.getItem("Sig");
            ASSERT_EQ(args.getEventId(), static_cast<Int>(CoreEventId::AttributeChanged));
            ASSERT_EQ(args.getEventName(), "AttributeChanged");
            ASSERT_TRUE(args.getParameters().hasKey("DomainSignal"));
            ASSERT_EQ(args.getParameters().get("DomainSignal"), sigFolder.getItem("testDomainSig"));
            changeCount++;
        };

    const SignalConfigPtr sig = serverDevice.getSignalsRecursive()[0];
    sig.setDomainSignal(domainSig);
    sig.setDomainSignal(domainSig);

    ASSERT_EQ(changeCount, 1);
}

TEST_F(ConfigCoreEventTest, RelatedSignalsAttributeChanged)
{
    const FolderConfigPtr serverSigFolder = serverDevice.getItem("Sig");

    const auto relatedSig1 = Signal(serverDevice.getContext(), serverSigFolder, "relatedSig1");
    const auto relatedSig2 = Signal(serverDevice.getContext(), serverSigFolder, "relatedSig2");

    serverSigFolder.addItem(relatedSig1);
    serverSigFolder.addItem(relatedSig2);

    int changeCount = 0;
    clientContext.getOnCoreEvent() +=
        [&](const ComponentPtr& /*comp*/, const CoreEventArgsPtr& args)
        {
            const FolderPtr sigFolder = clientDevice.getItem("Sig");
            ASSERT_EQ(args.getEventId(), static_cast<Int>(CoreEventId::AttributeChanged));
            ASSERT_EQ(args.getEventName(), "AttributeChanged");
            ASSERT_TRUE(args.getParameters().hasKey("RelatedSignals"));
            changeCount++;
        };

    const SignalConfigPtr sig = serverDevice.getSignalsRecursive()[0];
    const SignalPtr clientSig = clientDevice.getSignalsRecursive()[0];

    const FolderPtr clientSigFolder = clientDevice.getItem("Sig");
    const SignalPtr clientRelatedSig1 = clientSigFolder.getItem("relatedSig1");
    const SignalPtr clientRelatedSig2 = clientSigFolder.getItem("relatedSig2");

    sig.addRelatedSignal(relatedSig1);
    ASSERT_EQ(clientSig.getRelatedSignals()[0], clientRelatedSig1);

    sig.addRelatedSignal(relatedSig2);
    ASSERT_EQ(clientSig.getRelatedSignals()[1], clientRelatedSig2);
    sig.removeRelatedSignal(relatedSig2);
    ASSERT_EQ(clientSig.getRelatedSignals().getCount(), 1u);
    ASSERT_EQ(clientSig.getRelatedSignals()[0], clientRelatedSig1);

    sig.setRelatedSignals(List<ISignal>(relatedSig2));
    ASSERT_EQ(clientSig.getRelatedSignals()[0], clientRelatedSig2);

    ASSERT_EQ(changeCount, 4);
}

TEST_F(ConfigCoreEventTest, TagsChanged)
{
    int changeCount = 0;
    clientContext.getOnCoreEvent() +=
        [&](const ComponentPtr& /*comp*/, const CoreEventArgsPtr& args)
        {
            ASSERT_EQ(args.getEventId(), static_cast<Int>(CoreEventId::TagsChanged));
            ASSERT_EQ(args.getEventName(), "TagsChanged");
            changeCount++;
        };

    const auto tagsPrivate = serverDevice.getTags().asPtr<ITagsPrivate>();

    tagsPrivate.add("Tag1");
    tagsPrivate.add("Tag1");
    tagsPrivate.add("Tag2");
    tagsPrivate.add("Tag2");


    ASSERT_TRUE(clientDevice.getTags().contains("Tag1"));
    ASSERT_TRUE(clientDevice.getTags().contains("Tag2"));
    ASSERT_EQ(changeCount, 2);
}

TEST_F(ConfigCoreEventTest, StatusChanged)
{
    const auto typeManager = serverDevice.getContext().getTypeManager();
    const auto statusInitValue = Enumeration("StatusType", "Status0", typeManager);
    const auto statusValue = Enumeration("StatusType", "Status1", typeManager);

    const auto statusContainer = serverDevice.getStatusContainer().asPtr<IComponentStatusContainerPrivate>();

    int changeCount = 0;
    clientContext.getOnCoreEvent() +=
        [&](const ComponentPtr& comp, const CoreEventArgsPtr& args)
    {
        ASSERT_EQ(args.getEventId(), static_cast<int>(CoreEventId::StatusChanged));
        ASSERT_EQ(args.getEventName(), "StatusChanged");
        ASSERT_TRUE(args.getParameters().hasKey("TestStatus"));
        ASSERT_TRUE(args.getParameters().hasKey("Message"));
        ASSERT_EQ(comp, clientDevice);

        if (changeCount != 3)
        {
            ASSERT_EQ(args.getParameters().get("Message"), "");
        }
        else
        {
            ASSERT_EQ(args.getParameters().get("Message"), "Msg");
        }

        if (changeCount != 1)
        {
            ASSERT_EQ(args.getParameters().get("TestStatus"), statusValue);
            ASSERT_EQ(args.getParameters().get("TestStatus"), "Status1");
        }
        else
        {
            ASSERT_EQ(args.getParameters().get("TestStatus"), statusInitValue);
            ASSERT_EQ(args.getParameters().get("TestStatus"), "Status0");
        }
        changeCount++;
    };

    ASSERT_EQ(clientDevice.getStatusContainer().getStatus("TestStatus"), "Status0");
    
    statusContainer.setStatus("TestStatus", statusValue);
    statusContainer.setStatus("TestStatus", statusValue);
    statusContainer.setStatus("TestStatus", statusInitValue);
    statusContainer.setStatus("TestStatus", statusValue);
    statusContainer.setStatusWithMessage("TestStatus", statusValue, "Msg");

    ASSERT_EQ(changeCount, 4);
}

TEST_F(ConfigCoreEventTest, StatusAdded)
{
    const auto statusValue = Enumeration("StatusType", "Status1", serverDevice.getContext().getTypeManager());
    const auto statusContainer = serverDevice.getStatusContainer().asPtr<IComponentStatusContainerPrivate>();

    int addCount = 0;
    clientContext.getOnCoreEvent() +=
        [&](const ComponentPtr& comp, const CoreEventArgsPtr& args)
    {
        ASSERT_EQ(args.getEventId(), static_cast<int>(CoreEventId::StatusAdded));
        ASSERT_EQ(args.getEventName(), "StatusAdded");
        ASSERT_EQ(args.getParameters().get("StatusName"), "AddedStatus");
        ASSERT_EQ(args.getParameters().get("StatusValue"), "Status1");
        ASSERT_EQ(args.getParameters().get("Message"), "Msg");
        ASSERT_EQ(comp, clientDevice);
        addCount++;
    };

    statusContainer.addStatusWithMessage("AddedStatus", statusValue, "Msg");

    const auto clientStatuses = clientDevice.getStatusContainer();
    ASSERT_EQ(clientStatuses.getStatus("AddedStatus"), "Status1");
    ASSERT_EQ(clientStatuses.getStatusMessage("AddedStatus"), "Msg");
    ASSERT_EQ(addCount, 1);
}

TEST_F(ConfigCoreEventTest, StatusRemoved)
{
    const auto statusContainer = serverDevice.getStatusContainer().asPtr<IComponentStatusContainerPrivate>();

    int removeCount = 0;
    clientContext.getOnCoreEvent() +=
        [&](const ComponentPtr& comp, const CoreEventArgsPtr& args)
    {
        ASSERT_EQ(args.getEventId(), static_cast<int>(CoreEventId::StatusRemoved));
        ASSERT_EQ(args.getEventName(), "StatusRemoved");
        ASSERT_EQ(args.getParameters().get("StatusName"), "TestStatus");
        ASSERT_EQ(comp, clientDevice);
        removeCount++;
    };

    statusContainer.removeStatus("TestStatus");

    ASSERT_FALSE(clientDevice.getStatusContainer().getStatuses().hasKey("TestStatus"));
    ASSERT_EQ(removeCount, 1);
}

TEST_F(ConfigCoreEventTest, StatusAddedAndRemovedNotSentToOlderClient)
{
    connectClient(26);

    int eventCount = 0;
    clientContext.getOnCoreEvent() +=
        [&](const ComponentPtr& /*comp*/, const CoreEventArgsPtr& args)
    {
        if (args.getEventId() == static_cast<int>(CoreEventId::StatusAdded) ||
            args.getEventId() == static_cast<int>(CoreEventId::StatusRemoved))
            eventCount++;
    };

    const auto statusContainer = serverDevice.getStatusContainer().asPtr<IComponentStatusContainerPrivate>();
    statusContainer.addStatus("AddedStatus", Enumeration("StatusType", "Status1", serverDevice.getContext().getTypeManager()));
    statusContainer.removeStatus("TestStatus");

    const auto clientStatuses = clientDevice.getStatusContainer().getStatuses();
    ASSERT_FALSE(clientStatuses.hasKey("AddedStatus"));
    ASSERT_TRUE(clientStatuses.hasKey("TestStatus"));
    ASSERT_EQ(eventCount, 0);
}

TEST_F(ConfigCoreEventTest, ConnectionStatusChanged)
{
    const StreamingPtr mockStreaming = MockStreaming("MockStreaming", serverDevice.getContext());
    const auto typeManager = serverDevice.getContext().getTypeManager();
    const auto statusInitValue = Enumeration("ConnectionStatusType", "Connected", typeManager);
    const auto statusValue = Enumeration("ConnectionStatusType", "Reconnecting", typeManager);

    const auto connectionStatusContainer = serverDevice.getConnectionStatusContainer().asPtr<IConnectionStatusContainerPrivate>();
    connectionStatusContainer.addStreamingConnectionStatus("StreamingConnStr", statusInitValue, mockStreaming);

    int changeCount = 0;
    clientContext.getOnCoreEvent() +=
        [&](const ComponentPtr& comp, const CoreEventArgsPtr& args)
    {
        ASSERT_EQ(args.getEventId(), static_cast<int>(CoreEventId::ConnectionStatusChanged));
        ASSERT_EQ(args.getEventName(), "ConnectionStatusChanged");
        ASSERT_TRUE(args.getParameters().hasKey("StatusName"));
        ASSERT_EQ(args.getParameters().get("StatusName"), "ConfigurationStatus");
        ASSERT_TRUE(args.getParameters().hasKey("ProtocolType"));
        ASSERT_EQ(args.getParameters().get("ProtocolType"), (Int)ProtocolType::Configuration);
        ASSERT_TRUE(args.getParameters().hasKey("ConnectionString"));
        ASSERT_EQ(args.getParameters().get("ConnectionString"), "ConfigConnStr");
        ASSERT_TRUE(args.getParameters().hasKey("StreamingObject"));
        ASSERT_FALSE(args.getParameters().get("StreamingObject").assigned());
        ASSERT_EQ(comp, clientDevice);

        ASSERT_TRUE(args.getParameters().hasKey("StatusValue"));
        ASSERT_TRUE(args.getParameters().hasKey("Message"));
        ASSERT_TRUE(args.getParameters().get("Message").assigned());
        if (changeCount != 3)
        {
            ASSERT_EQ(args.getParameters().get("Message"), "");
        }
        else
        {
            ASSERT_EQ(args.getParameters().get("Message"), "Msg");
        }

        if (changeCount != 1)
        {
            ASSERT_EQ(args.getParameters().get("StatusValue"), statusValue);
            ASSERT_EQ(args.getParameters().get("StatusValue"), "Reconnecting");
        }
        else
        {
            ASSERT_EQ(args.getParameters().get("StatusValue"), statusInitValue);
            ASSERT_EQ(args.getParameters().get("StatusValue"), "Connected");
        }
        changeCount++;
    };

    ASSERT_EQ(clientDevice.getConnectionStatusContainer().getStatus("ConfigurationStatus"), "Connected");

    connectionStatusContainer.updateConnectionStatus("ConfigConnStr", statusValue, nullptr);
    connectionStatusContainer.updateConnectionStatus("ConfigConnStr", statusValue, nullptr);
    connectionStatusContainer.updateConnectionStatus("ConfigConnStr", statusInitValue, nullptr);
    connectionStatusContainer.updateConnectionStatus("ConfigConnStr", statusValue, nullptr);
    connectionStatusContainer.updateConnectionStatusWithMessage("ConfigConnStr", statusValue, nullptr, "Msg");

    // core events with streaming connection status change are not forwarded to client
    connectionStatusContainer.updateConnectionStatus("StreamingConnStr", statusValue, mockStreaming);
    connectionStatusContainer.updateConnectionStatus("StreamingConnStr", statusInitValue, mockStreaming);
    connectionStatusContainer.updateConnectionStatus("StreamingConnStr", statusValue, mockStreaming);
    connectionStatusContainer.updateConnectionStatusWithMessage("StreamingConnStr", statusValue, mockStreaming, "Msg");

    ASSERT_EQ(changeCount, 4);
}

TEST_F(ConfigCoreEventTest, TypeAdded)
{
    const auto typeManager = serverDevice.getContext().getTypeManager();

    int addCount = 0;
    clientContext.getOnCoreEvent() +=
        [&](const ComponentPtr& comp, const CoreEventArgsPtr& args)
    {
        ASSERT_EQ(args.getEventId(), static_cast<int>(CoreEventId::TypeAdded));
        ASSERT_TRUE(args.getParameters().hasKey("Type"));
        ASSERT_FALSE(comp.assigned());
        addCount++;
    };

    const auto statusType = EnumerationType("StatusType1", List<IString>("Status0", "Status1"));
    typeManager.addType(statusType);
    
    const auto structType1 = StructType("StructType1", List<IString>("Field0"), List<IType>(SimpleType(ctString)));
    typeManager.addType(structType1);

    const auto structType2 = StructType("StructType2", List<IString>("Field0"), List<IType>(SimpleType(ctString)));
    typeManager.addType(structType2);

    ASSERT_EQ(addCount, 3);

    const auto clientTypeManager = clientContext.getTypeManager();
    ASSERT_TRUE(clientTypeManager.hasType("StatusType1"));
    ASSERT_TRUE(clientTypeManager.hasType("StructType1"));
    ASSERT_TRUE(clientTypeManager.hasType("StructType2"));
}

TEST_F(ConfigCoreEventTest, TypeAddedConflictingKeepsLocalAndWarns)
{
    const auto clientTypeManager = clientContext.getTypeManager();
    const auto localClass = PropertyObjectClassBuilder(clientTypeManager, "ConflictingClass")
                                .addProperty(StringProperty("LocalProp", ""))
                                .build();
    clientTypeManager.addType(localClass);

    const auto serverTypeManager = serverDevice.getContext().getTypeManager();
    const auto serverClass = PropertyObjectClassBuilder(serverTypeManager, "ConflictingClass")
                                 .addProperty(StringProperty("ServerProp", ""))
                                 .build();

    clientLogSink.waitForMessage(0);
    serverTypeManager.addType(serverClass);

    ASSERT_TRUE(clientTypeManager.getType("ConflictingClass") == localClass);
    ASSERT_TRUE(clientLogSink.waitForMessage(5000));
    const std::string message = clientLogSink.getLastMessage();
    ASSERT_NE(message.find("Type ConflictingClass received from the server differs from the local definition"), std::string::npos);
}

TEST_F(ConfigCoreEventTest, TypeAddedConflictingEnumerationKeepsLocalAndWarns)
{
    const auto clientTypeManager = clientContext.getTypeManager();
    const auto localEnum = EnumerationType("ConflictingEnum", List<IString>("A", "B"));
    clientTypeManager.addType(localEnum);

    clientLogSink.waitForMessage(0);
    const auto serverTypeManager = serverDevice.getContext().getTypeManager();
    serverTypeManager.addType(EnumerationType("ConflictingEnum", List<IString>("A", "B", "C")));

    ASSERT_TRUE(clientTypeManager.getType("ConflictingEnum") == localEnum);
    ASSERT_TRUE(clientLogSink.waitForMessage(5000));
    const std::string message = clientLogSink.getLastMessage();
    ASSERT_NE(message.find("Type ConflictingEnum received from the server differs from the local definition"), std::string::npos);
}

TEST_F(ConfigCoreEventTest, TypeAddedIdenticalToLocalDoesNotWarn)
{
    const auto clientTypeManager = clientContext.getTypeManager();
    const auto localClass = PropertyObjectClassBuilder(clientTypeManager, "IdenticalClass")
                                .addProperty(StringProperty("Prop", ""))
                                .build();
    clientTypeManager.addType(localClass);

    const auto serverTypeManager = serverDevice.getContext().getTypeManager();
    const auto serverClass = PropertyObjectClassBuilder(serverTypeManager, "IdenticalClass")
                                 .addProperty(StringProperty("Prop", ""))
                                 .build();

    clientLogSink.waitForMessage(0);
    serverTypeManager.addType(serverClass);

    ASSERT_TRUE(clientTypeManager.getType("IdenticalClass") == localClass);
    ASSERT_FALSE(clientLogSink.waitForMessage(200));
}

TEST_F(ConfigCoreEventTest, ConnectWithConflictingLocalTypeKeepsLocalAndWarns)
{
    const auto serverTypeManager = serverDevice.getContext().getTypeManager();
    serverTypeManager.addType(PropertyObjectClassBuilder(serverTypeManager, "ConflictingClass")
                                  .addProperty(StringProperty("ServerProp", ""))
                                  .build());

    clientContext = createClientContext();
    const auto clientTypeManager = clientContext.getTypeManager();
    const auto localClass = PropertyObjectClassBuilder(clientTypeManager, "ConflictingClass")
                                .addProperty(StringProperty("LocalProp", ""))
                                .build();
    clientTypeManager.addType(localClass);

    connectClient();

    ASSERT_TRUE(clientTypeManager.getType("ConflictingClass") == localClass);
    ASSERT_TRUE(clientLogSink.waitForMessage(5000));
    const std::string message = clientLogSink.getLastMessage();
    ASSERT_NE(message.find("Type ConflictingClass received from the server differs from the local definition"), std::string::npos);
}

TEST_F(ConfigCoreEventTest, ConnectWithIdenticalLocalTypeDoesNotWarn)
{
    const auto serverTypeManager = serverDevice.getContext().getTypeManager();
    serverTypeManager.addType(PropertyObjectClassBuilder(serverTypeManager, "IdenticalClass")
                                  .addProperty(StringProperty("Prop", ""))
                                  .build());

    clientContext = createClientContext();
    const auto clientTypeManager = clientContext.getTypeManager();
    const auto localClass = PropertyObjectClassBuilder(clientTypeManager, "IdenticalClass")
                                .addProperty(StringProperty("Prop", ""))
                                .build();
    clientTypeManager.addType(localClass);

    connectClient();

    ASSERT_TRUE(clientTypeManager.getType("IdenticalClass") == localClass);
    ASSERT_FALSE(clientLogSink.waitForMessage(200));
}

TEST_F(ConfigCoreEventTest, TypeRemoved)
{
    const auto typeManager = serverDevice.getContext().getTypeManager();
    
    const auto clientTypeManager = clientContext.getTypeManager();

    const auto statusType = EnumerationType("StatusType1", List<IString>("Status0", "Status1"));
    typeManager.addType(statusType);
    
    const auto structType1 = StructType("StructType1", List<IString>("Field0"), List<IType>(SimpleType(ctString)));
    typeManager.addType(structType1);

    const auto structType2 = StructType("StructType2", List<IString>("Field0"), List<IType>(SimpleType(ctString)));
    typeManager.addType(structType2);

    int removeCount = 0;
    clientContext.getOnCoreEvent() +=
        [&](const ComponentPtr& comp, const CoreEventArgsPtr& args)
    {
        ASSERT_EQ(args.getEventId(), static_cast<int>(CoreEventId::TypeRemoved));
        ASSERT_TRUE(args.getParameters().hasKey("TypeName"));
        ASSERT_FALSE(comp.assigned());
        removeCount++;
    };

    typeManager.removeType("StatusType1");
    typeManager.removeType("StructType1");
    typeManager.removeType("StructType2");

    ASSERT_EQ(removeCount, 3);

    ASSERT_FALSE(clientTypeManager.hasType("StatusType1"));
    ASSERT_FALSE(clientTypeManager.hasType("StructType1"));
    ASSERT_FALSE(clientTypeManager.hasType("StructType2"));
}

TEST_F(ConfigCoreEventTest, ComponentUpdateEndValueChanged)
{
    serverDevice.addProperty(StringProperty("String", "foo"));
    serverDevice.addProperty(IntProperty("Int", 0));
    serverDevice.addProperty(FloatProperty("Float", 1.123));
    
    serverDevice.asPtr<IPropertyObjectInternal>().disableCoreEventTrigger();
    serverDevice.setPropertyValue("String", "bar");
    serverDevice.setPropertyValue("Int", 1);
    serverDevice.asPtr<IPropertyObjectInternal>().enableCoreEventTrigger();

    const auto serializer = JsonSerializer();
    serverDevice.asPtr<IUpdatable>().serializeForUpdate(serializer);
    const auto out = serializer.getOutput();

    int updateCount = 0;
    clientContext.getOnCoreEvent() +=
        [&](const ComponentPtr& /*comp*/, const CoreEventArgsPtr& args)
        {
            ASSERT_EQ(args.getEventName(), "ComponentUpdateEnd");
            updateCount++;
        };

    const auto deserializer = JsonDeserializer();
    const auto str = serializer.getOutput();
    deserializer.update(serverDevice, serializer.getOutput());

    ASSERT_EQ(clientDevice.getPropertyValue("String"), serverDevice.getPropertyValue("String"));
    ASSERT_EQ(clientDevice.getPropertyValue("Int"), serverDevice.getPropertyValue("Int"));
    ASSERT_EQ(updateCount, 1);
}

TEST_F(ConfigCoreEventTest, ComponentUpdateEndPropertyAddedRemoved)
{
    serverDevice.addProperty(FloatProperty("Temp", 1.123));

    serverDevice.asPtr<IPropertyObjectInternal>().disableCoreEventTrigger();
    serverDevice.addProperty(StringProperty("String", "foo"));
    serverDevice.addProperty(IntProperty("Int", 0));
    serverDevice.addProperty(FloatProperty("Float", 1.123));
    serverDevice.removeProperty("Temp");
    
    serverDevice.setPropertyValue("String", "bar");
    serverDevice.setPropertyValue("Int", 1);
    serverDevice.asPtr<IPropertyObjectInternal>().enableCoreEventTrigger();
    
    const auto serializer = JsonSerializer();
    serverDevice.serialize(serializer);
    const auto out = serializer.getOutput();

    int updateCount = 0;
    clientContext.getOnCoreEvent() +=
        [&](const ComponentPtr& /*comp*/, const CoreEventArgsPtr& args)
        {
            ASSERT_EQ(args.getEventName(), "ComponentUpdateEnd");
            updateCount++;
        };

    const auto deserializer = JsonDeserializer();
    deserializer.update(serverDevice, serializer.getOutput());

    ASSERT_EQ(clientDevice.getPropertyValue("String"), serverDevice.getPropertyValue("String"));
    ASSERT_EQ(clientDevice.getPropertyValue("Int"), serverDevice.getPropertyValue("Int"));
    ASSERT_EQ(clientDevice.getPropertyValue("Float"), serverDevice.getPropertyValue("Float"));
    ASSERT_FALSE(clientDevice.hasProperty("Temp"));

    ASSERT_EQ(updateCount, 1);
}

TEST_F(ConfigCoreEventTest, ComponentUpdateEndFbAdded)
{
    const FolderConfigPtr clientFolder = clientDevice.getItem("FB");
    const FolderConfigPtr serverFolder = serverDevice.getItem("FB");

    serverDevice.asPtr<IPropertyObjectInternal>().disableCoreEventTrigger();

    const auto fb1 =
        createWithImplementation<IFunctionBlock, test_utils::MockFb1Impl>(serverDevice.getContext(), serverFolder, "newFb1");
    const auto fb2 =
        createWithImplementation<IFunctionBlock, test_utils::MockFb1Impl>(serverDevice.getContext(), serverFolder, "newFb2");
    const auto fb3 =
        createWithImplementation<IFunctionBlock, test_utils::MockFb1Impl>(serverDevice.getContext(), serverFolder, "newFb3");

    serverFolder.addItem(fb1);
    serverFolder.addItem(fb2);
    serverFolder.addItem(fb3);

    serverDevice.asPtr<IPropertyObjectInternal>().enableCoreEventTrigger();
    
    const auto serializer = JsonSerializer();
    serverFolder.serialize(serializer);
    const auto out = serializer.getOutput();

    int updateCount = 0;
    clientContext.getOnCoreEvent() +=
        [&](const ComponentPtr& /*comp*/, const CoreEventArgsPtr& args)
        {
            ASSERT_EQ(args.getEventName(), "ComponentUpdateEnd");
            updateCount++;
        };

    const auto deserializer = JsonDeserializer();
    deserializer.update(serverFolder, serializer.getOutput());

    
    ASSERT_TRUE(clientFolder.hasItem("newFb1"));
    ASSERT_TRUE(clientFolder.hasItem("newFb2"));
    ASSERT_TRUE(clientFolder.hasItem("newFb3"));

    ASSERT_TRUE(clientFolder.getItem("newFb1").supportsInterface(IFunctionBlock::Id));

    const auto clientFb1 = clientFolder.getItem("newFb1");
    const auto clientFb2 = clientFolder.getItem("newFb2");
    const auto clientFb3 = clientFolder.getItem("newFb3");
    ASSERT_EQ(fb1.getGlobalId(), clientFb1.asPtr<IConfigClientObject>().getRemoteGlobalId());
    ASSERT_EQ(fb2.getGlobalId(), clientFb2.asPtr<IConfigClientObject>().getRemoteGlobalId());
    ASSERT_EQ(fb3.getGlobalId(), clientFb3.asPtr<IConfigClientObject>().getRemoteGlobalId());

    ASSERT_EQ(updateCount, 1);
}

TEST_F(ConfigCoreEventTest, ComponentUpdateEndDeviceFBModified)
{
    const FolderConfigPtr serverFolder1 = serverDevice.getItem("FB");
    const FolderConfigPtr clientFolder1 = clientDevice.getItem("FB");
    const FolderConfigPtr serverFolder2 = serverDevice.getDevices()[0].getItem("FB");
    const FolderConfigPtr clientFolder2 = clientDevice.getDevices()[0].getItem("FB");

    serverDevice.asPtr<IPropertyObjectInternal>().disableCoreEventTrigger();

    serverFolder2.removeItemWithLocalId("fb");
    const auto fb1 =
        createWithImplementation<IFunctionBlock, test_utils::MockFb1Impl>(serverDevice.getContext(), serverFolder1, "newFb1");
    serverFolder1.addItem(fb1);

    serverDevice.asPtr<IPropertyObjectInternal>().enableCoreEventTrigger();
    
    ASSERT_FALSE(clientFolder1.hasItem("newFb1"));
    ASSERT_TRUE(clientFolder2.hasItem("fb"));

    const auto serializer = JsonSerializer();
    serverDevice.serialize(serializer);
    const auto out = serializer.getOutput();

    int updateCount = 0;
    clientContext.getOnCoreEvent() +=
        [&](const ComponentPtr& /*comp*/, const CoreEventArgsPtr& args)
        {
            ASSERT_EQ(args.getEventName(), "ComponentUpdateEnd");
            updateCount++;
        };

    const auto deserializer = JsonDeserializer();
    deserializer.update(serverDevice, serializer.getOutput());

    ASSERT_TRUE(clientFolder1.hasItem("newFb1"));
    ASSERT_FALSE(clientFolder2.hasItem("fb"));

    const auto clientFb1 = clientFolder1.getItem("newFb1");
    ASSERT_EQ(fb1.getGlobalId(), clientFb1.asPtr<IConfigClientObject>().getRemoteGlobalId());

    ASSERT_EQ(updateCount, 1);
}

TEST_F(ConfigCoreEventTest, ComponentUpdateEndDeviceSubDeviceChannelSignalModified)
{
    const FolderConfigPtr serverDeviceFolder = serverDevice.getItem("Dev");
    const FolderConfigPtr serverSigFolder = serverDevice.getItem("Sig");
    const FolderConfigPtr serverIOFolder = serverDevice.getItem("IO");

    const FolderConfigPtr clientDeviceFolder = clientDevice.getItem("Dev");
    const FolderConfigPtr clientSigFolder = clientDevice.getItem("Sig");
    const FolderConfigPtr clientIOFolder = clientDevice.getItem("IO");

    serverDevice.asPtr<IPropertyObjectInternal>().disableCoreEventTrigger();
    
    serverDeviceFolder.removeItemWithLocalId("dev");
    serverSigFolder.removeItemWithLocalId("sig_device");
    serverIOFolder.removeItemWithLocalId("AI");
    
    const auto dev = createWithImplementation<IDevice, test_utils::MockDevice2Impl>(serverDevice.getContext(), serverDeviceFolder, "new_dev");
    const auto io = IoFolder(serverDevice.getContext(), serverIOFolder, "new_io");
    const auto sig = Signal(serverDevice.getContext(), serverSigFolder, "new_sig");

    serverDeviceFolder.addItem(dev);
    serverIOFolder.addItem(io);
    serverSigFolder.addItem(sig);

    const auto ch = createWithImplementation<IChannel, test_utils::MockChannel2Impl>(serverDevice.getContext(), io, "new_ch");
    io.addItem(ch);

    serverDevice.asPtr<IPropertyObjectInternal>().enableCoreEventTrigger();
    
    ASSERT_TRUE(clientDeviceFolder.hasItem("dev"));
    ASSERT_FALSE(clientDeviceFolder.hasItem("new_dev"));
    ASSERT_TRUE(clientSigFolder.hasItem("sig_device"));
    ASSERT_FALSE(clientSigFolder.hasItem("new_sig"));
    ASSERT_TRUE(clientIOFolder.hasItem("AI"));
    ASSERT_FALSE(clientIOFolder.hasItem("new_io"));

    const auto serializer = JsonSerializer();
    serverDevice.serialize(serializer);
    const auto out = serializer.getOutput();

    int updateCount = 0;
    clientContext.getOnCoreEvent() +=
        [&](const ComponentPtr& /*comp*/, const CoreEventArgsPtr& args)
        {
            ASSERT_EQ(args.getEventName(), "ComponentUpdateEnd");
            updateCount++;
        };

    const auto deserializer = JsonDeserializer();
    deserializer.update(serverDevice, serializer.getOutput());
        
    ASSERT_FALSE(clientDeviceFolder.hasItem("dev"));
    ASSERT_TRUE(clientDeviceFolder.hasItem("new_dev"));
    ASSERT_FALSE(clientSigFolder.hasItem("sig_device"));
    ASSERT_TRUE(clientSigFolder.hasItem("new_sig"));
    ASSERT_FALSE(clientIOFolder.hasItem("AI"));
    ASSERT_TRUE(clientIOFolder.hasItem("new_io"));
    ASSERT_TRUE(clientIOFolder.getItem("new_io").asPtr<IFolder>().hasItem("new_ch"));

    const auto clientDev = clientDeviceFolder.getItem("new_dev");
    const auto clientIo = clientIOFolder.getItem("new_io");
    const auto clientSig = clientSigFolder.getItem("new_sig");
    ASSERT_EQ(dev.getGlobalId(), clientDev.asPtr<IConfigClientObject>().getRemoteGlobalId());
    ASSERT_EQ(io.getGlobalId(), clientIo.asPtr<IConfigClientObject>().getRemoteGlobalId());
    ASSERT_EQ(sig.getGlobalId(), clientSig.asPtr<IConfigClientObject>().getRemoteGlobalId());

    ASSERT_EQ(updateCount, 1);
}

TEST_F(ConfigCoreEventTest, ComponentUpdateEndDeviceCustomCompModified)
{
    auto mock = dynamic_cast<test_utils::MockDevice2Impl*>(serverDevice.getObject());

    serverDevice.asPtr<IPropertyObjectInternal>().disableCoreEventTrigger();

    mock->removeComponentHelper("AdvancedPropertiesComponent");

    const auto comp = Component(serverDevice.getContext(), serverDevice, "new_comp");
    const auto folder = Folder(serverDevice.getContext(), serverDevice, "new_folder");
    const auto childComp = Component(serverDevice.getContext(), folder, "new_child_comp");
    folder.addItem(childComp);

    mock->addComponentHelper(comp);
    mock->addComponentHelper(folder);

    serverDevice.asPtr<IPropertyObjectInternal>().enableCoreEventTrigger();

    ASSERT_TRUE(clientDevice.hasItem("AdvancedPropertiesComponent"));
    ASSERT_FALSE(clientDevice.hasItem("new_comp"));
    ASSERT_FALSE(clientDevice.hasItem("new_folder"));

    const auto serializer = JsonSerializer();
    serverDevice.serialize(serializer);
    const auto out = serializer.getOutput();

    int updateCount = 0;
    clientContext.getOnCoreEvent() +=
        [&](const ComponentPtr& /*comp*/, const CoreEventArgsPtr& args)
        {
            ASSERT_EQ(args.getEventName(), "ComponentUpdateEnd");
            updateCount++;
        };

    const auto deserializer = JsonDeserializer();
    deserializer.update(serverDevice, serializer.getOutput());
    
    ASSERT_FALSE(clientDevice.hasItem("AdvancedPropertiesComponent"));
    ASSERT_TRUE(clientDevice.hasItem("new_comp"));
    ASSERT_TRUE(clientDevice.hasItem("new_folder"));
    ASSERT_TRUE(clientDevice.getItem("new_folder").asPtr<IFolder>().hasItem("new_child_comp"));

    const auto clientComp = clientDevice.getItem("new_comp");
    const FolderPtr clientFolder = clientDevice.getItem("new_folder");
    const auto clientChildComp = clientFolder.getItem("new_child_comp");
    ASSERT_EQ(comp.getGlobalId(), clientComp.asPtr<IConfigClientObject>().getRemoteGlobalId());
    ASSERT_EQ(folder.getGlobalId(), clientFolder.asPtr<IConfigClientObject>().getRemoteGlobalId());
    ASSERT_EQ(childComp.getGlobalId(), clientChildComp.asPtr<IConfigClientObject>().getRemoteGlobalId());

    ASSERT_EQ(updateCount, 1);
}

TEST_F(ConfigCoreEventTest, ComponentUpdateEndFBSubFbSignalIPModified)
{
    const auto serverFB = serverDevice.getFunctionBlocks(search::Recursive(search::Any()))[0];
    const auto clientFB = clientDevice.getFunctionBlocks(search::Recursive(search::Any()))[0];

    const FolderConfigPtr serverFBFolder = serverFB.getItem("FB");
    const FolderConfigPtr serverSigFolder = serverFB.getItem("Sig");
    const FolderConfigPtr serverIPFolder = serverFB.getItem("IP");

    const FolderConfigPtr clientFBFolder = clientFB.getItem("FB");
    const FolderConfigPtr clientSigFolder = clientFB.getItem("Sig");
    const FolderConfigPtr clientIPFolder = clientFB.getItem("IP");
    
    const auto fb = createWithImplementation<IFunctionBlock, test_utils::MockFb1Impl>(serverDevice.getContext(), serverFBFolder, "fb");
    serverFBFolder.addItem(fb);

    serverDevice.asPtr<IPropertyObjectInternal>().disableCoreEventTrigger();

    serverFBFolder.removeItemWithLocalId("fb");
    serverSigFolder.removeItemWithLocalId("sig1");
    serverIPFolder.removeItemWithLocalId("ip");

    const auto fbNew = createWithImplementation<IFunctionBlock, test_utils::MockFb2Impl>(serverDevice.getContext(), serverFBFolder, "new_fb");
    const auto ipNew = InputPort(serverDevice.getContext(), serverIPFolder, "new_ip");
    const auto sigNew = Signal(serverDevice.getContext(), serverSigFolder, "new_sig");

    serverFBFolder.addItem(fbNew);
    serverIPFolder.addItem(ipNew);
    serverSigFolder.addItem(sigNew);

    serverDevice.asPtr<IPropertyObjectInternal>().enableCoreEventTrigger();
    const auto serializer = JsonSerializer();
    serverDevice.serialize(serializer);
    const auto out = serializer.getOutput();
    
    ASSERT_TRUE(clientFBFolder.hasItem("fb"));
    ASSERT_FALSE(clientFBFolder.hasItem("new_fb"));
    ASSERT_TRUE(clientSigFolder.hasItem("sig1"));
    ASSERT_FALSE(clientSigFolder.hasItem("new_sig"));
    ASSERT_TRUE(clientIPFolder.hasItem("ip"));
    ASSERT_FALSE(clientIPFolder.hasItem("new_ip"));

    int updateCount = 0;
    clientContext.getOnCoreEvent() +=
        [&](const ComponentPtr& /*comp*/, const CoreEventArgsPtr& args)
        {
            ASSERT_EQ(args.getEventName(), "ComponentUpdateEnd");
            updateCount++;
        };

    const auto deserializer = JsonDeserializer();
    deserializer.update(serverDevice, serializer.getOutput());

    ASSERT_FALSE(clientFBFolder.hasItem("fb"));
    ASSERT_TRUE(clientFBFolder.hasItem("new_fb"));
    ASSERT_FALSE(clientSigFolder.hasItem("sig1"));
    ASSERT_TRUE(clientSigFolder.hasItem("new_sig"));
    ASSERT_FALSE(clientIPFolder.hasItem("ip"));
    ASSERT_TRUE(clientIPFolder.hasItem("new_ip"));

    const auto clientFbNew = clientFBFolder.getItem("new_fb");
    const auto clientIpNew = clientIPFolder.getItem("new_ip");
    const auto clientSigNew = clientSigFolder.getItem("new_sig");
    ASSERT_EQ(fbNew.getGlobalId(), clientFbNew.asPtr<IConfigClientObject>().getRemoteGlobalId());
    ASSERT_EQ(ipNew.getGlobalId(), clientIpNew.asPtr<IConfigClientObject>().getRemoteGlobalId());
    ASSERT_EQ(sigNew.getGlobalId(), clientSigNew.asPtr<IConfigClientObject>().getRemoteGlobalId());

    ASSERT_EQ(updateCount, 1);
}

TEST_F(ConfigCoreEventTest, ComponentUpdateEndDeviceIPConnectDisconnect)
{
    const FolderConfigPtr serverFolder = serverDevice.getFunctionBlocks(search::Recursive(search::Any()))[0].getItem("IP");
    const FolderConfigPtr clientFolder = clientDevice.getFunctionBlocks(search::Recursive(search::Any()))[0].getItem("IP");
    
    const auto serverIpNew = InputPort(serverDevice.getContext(), serverFolder, "new_ip");
    const auto serverIp = serverFolder.getItem("ip").asPtr<IInputPortConfig>();

    serverFolder.addItem(serverIpNew);

    serverDevice.asPtr<IPropertyObjectInternal>().disableCoreEventTrigger();

    serverIp.disconnect();
    serverIpNew.connect(serverDevice.getSignals()[0]);

    serverDevice.asPtr<IPropertyObjectInternal>().enableCoreEventTrigger();

    ASSERT_FALSE(clientFolder.getItem("new_ip").asPtr<IInputPort>().getConnection().assigned());
    ASSERT_TRUE(clientFolder.getItem("ip").asPtr<IInputPort>().getConnection().assigned());

    const auto serializer = JsonSerializer();
    serverDevice.serialize(serializer);
    const auto out = serializer.getOutput();

    int updateCount = 0;
    clientContext.getOnCoreEvent() +=
        [&](const ComponentPtr& /*comp*/, const CoreEventArgsPtr& args)
        {
            ASSERT_EQ(args.getEventName(), "ComponentUpdateEnd");
            updateCount++;
        };

    const auto deserializer = JsonDeserializer();
    deserializer.update(serverDevice, serializer.getOutput());
    
    ASSERT_TRUE(clientFolder.getItem("new_ip").asPtr<IInputPort>().getConnection().assigned());
    ASSERT_FALSE(clientFolder.getItem("ip").asPtr<IInputPort>().getConnection().assigned());

    ASSERT_EQ(updateCount, 1);
}

TEST_F(ConfigCoreEventTest, ComponentUpdateEndFBIPConnectDisconnect)
{
    const auto serverFB = serverDevice.getFunctionBlocks(search::Recursive(search::Any()))[0];
    const auto clientFB = clientDevice.getFunctionBlocks(search::Recursive(search::Any()))[0];

    const FolderConfigPtr serverFolder = serverFB.getItem("IP");
    const FolderConfigPtr clientFolder = clientFB.getItem("IP");
    
    const auto serverIpNew = InputPort(serverDevice.getContext(), serverFolder, "new_ip");
    const auto serverIp = serverFolder.getItem("ip").asPtr<IInputPortConfig>();

    serverFolder.addItem(serverIpNew);

    serverDevice.asPtr<IPropertyObjectInternal>().disableCoreEventTrigger();

    serverIp.disconnect();
    serverIpNew.connect(serverDevice.getSignals()[0]);

    serverDevice.asPtr<IPropertyObjectInternal>().enableCoreEventTrigger();

    ASSERT_FALSE(clientFolder.getItem("new_ip").asPtr<IInputPort>().getConnection().assigned());
    ASSERT_TRUE(clientFolder.getItem("ip").asPtr<IInputPort>().getConnection().assigned());

    const auto serializer = JsonSerializer();
    serverFB.serialize(serializer);
    const auto out = serializer.getOutput();

    int updateCount = 0;
    clientContext.getOnCoreEvent() +=
        [&](const ComponentPtr& /*comp*/, const CoreEventArgsPtr& args)
        {
            ASSERT_EQ(args.getEventName(), "ComponentUpdateEnd");
            updateCount++;
        };

    const auto deserializer = JsonDeserializer();
    deserializer.update(serverFB, serializer.getOutput());
    
    ASSERT_TRUE(clientFolder.getItem("new_ip").asPtr<IInputPort>().getConnection().assigned());
    ASSERT_FALSE(clientFolder.getItem("ip").asPtr<IInputPort>().getConnection().assigned());

    ASSERT_EQ(updateCount, 1);
}

TEST_F(ConfigCoreEventTest, ComponentUpdateEndFolderIPConnectDisconnect)
{
    const auto serverDevFolder = serverDevice.getItem("Dev");
    const auto clientDevFolder = clientDevice.getItem("Dev");

    const FolderConfigPtr serverFolder = serverDevice.getFunctionBlocks(search::Recursive(search::Any()))[0].getItem("IP");
    const FolderConfigPtr clientFolder = clientDevice.getFunctionBlocks(search::Recursive(search::Any()))[0].getItem("IP");
    
    const auto serverIpNew = InputPort(serverDevice.getContext(), serverFolder, "new_ip");
    const auto serverIp = serverFolder.getItem("ip").asPtr<IInputPortConfig>();

    serverFolder.addItem(serverIpNew);

    serverDevice.asPtr<IPropertyObjectInternal>().disableCoreEventTrigger();

    serverIp.disconnect();
    serverIpNew.connect(serverDevice.getSignals()[0]);

    serverDevice.asPtr<IPropertyObjectInternal>().enableCoreEventTrigger();

    ASSERT_FALSE(clientFolder.getItem("new_ip").asPtr<IInputPort>().getConnection().assigned());
    ASSERT_TRUE(clientFolder.getItem("ip").asPtr<IInputPort>().getConnection().assigned());

    const auto serializer = JsonSerializer();
    serverDevice.serialize(serializer);
    const auto out = serializer.getOutput();

    int updateCount = 0;
    clientContext.getOnCoreEvent() +=
        [&](const ComponentPtr& /*comp*/, const CoreEventArgsPtr& args)
        {
            ASSERT_EQ(args.getEventName(), "ComponentUpdateEnd");
            updateCount++;
        };

    const auto deserializer = JsonDeserializer();
    deserializer.update(serverDevice, serializer.getOutput());
    
    ASSERT_TRUE(clientFolder.getItem("new_ip").asPtr<IInputPort>().getConnection().assigned());
    ASSERT_FALSE(clientFolder.getItem("ip").asPtr<IInputPort>().getConnection().assigned());

    ASSERT_EQ(updateCount, 1);
}

TEST_F(ConfigCoreEventTest, ComponentUpdateEndDomainSignalChanged)
{
    const FolderConfigPtr serverSigFolder = serverDevice.getItem("Sig");
    const FolderConfigPtr clientSigFolder = clientDevice.getItem("Sig");

    const SignalConfigPtr serverDeviceSig = serverSigFolder.getItem("sig_device");
    const SignalConfigPtr serverDeviceTimeSig = Signal(serverDevice.getContext(), serverSigFolder, "sig_device_time");
    const SignalConfigPtr serverSubDeviceSig = serverDevice.getDevices()[0].getItem("Sig").asPtr<IFolder>().getItem("sig_device");
    
    serverSigFolder.addItem(serverDeviceTimeSig);
    serverDeviceSig.setDomainSignal(serverDeviceTimeSig);

    const SignalPtr clientDeviceSig = clientSigFolder.getItem("sig_device");
    const SignalPtr clientDeviceTimeSig = clientSigFolder.getItem("sig_device_time");
    const SignalPtr clientSubDeviceSig = clientDevice.getDevices()[0].getItem("Sig").asPtr<IFolder>().getItem("sig_device");

    serverDevice.asPtr<IPropertyObjectInternal>().disableCoreEventTrigger();

    serverDeviceSig.setDomainSignal(nullptr);
    serverSubDeviceSig.setDomainSignal(serverDeviceTimeSig);

    serverDevice.asPtr<IPropertyObjectInternal>().enableCoreEventTrigger();

    ASSERT_EQ(clientDeviceSig.getDomainSignal(), clientDeviceTimeSig);
    ASSERT_EQ(clientSubDeviceSig.getDomainSignal(), nullptr);

    const auto serializer = JsonSerializer();
    serverDevice.serialize(serializer);
    const auto out = serializer.getOutput();

    int updateCount = 0;
    clientContext.getOnCoreEvent() +=
        [&](const ComponentPtr& /*comp*/, const CoreEventArgsPtr& args)
        {
            ASSERT_EQ(args.getEventName(), "ComponentUpdateEnd");
            updateCount++;
        };

    const auto deserializer = JsonDeserializer();
    deserializer.update(serverDevice, serializer.getOutput());
    
    ASSERT_EQ(clientSubDeviceSig.getDomainSignal(), clientDeviceTimeSig);
    ASSERT_EQ(clientDeviceSig.getDomainSignal(), nullptr);

    ASSERT_EQ(updateCount, 1);
}

TEST_F(ConfigCoreEventTest, ComponentUpdateEndDescriptorChanged)
{
    const FolderConfigPtr serverSigFolder = serverDevice.getItem("Sig");
    const FolderConfigPtr clientSigFolder = clientDevice.getItem("Sig");

    const SignalConfigPtr serverDeviceSig = serverDevice.getItem("Sig").asPtr<IFolder>().getItem("sig_device");
    const SignalPtr clientDeviceSig = clientDevice.getItem("Sig").asPtr<IFolder>().getItem("sig_device");

    auto serverDesc = serverDeviceSig.getDescriptor();

    serverDevice.asPtr<IPropertyObjectInternal>().disableCoreEventTrigger();

    const auto newDesc = DataDescriptorBuilder().setSampleType(SampleType::ComplexFloat64).setName("Foo").build();
    serverDeviceSig.setDescriptor(newDesc);

    serverDevice.asPtr<IPropertyObjectInternal>().enableCoreEventTrigger();

    ASSERT_EQ(clientDeviceSig.getDescriptor(), serverDesc);

    const auto serializer = JsonSerializer();
    serverDevice.serialize(serializer);
    const auto out = serializer.getOutput();

    int updateCount = 0;
    clientContext.getOnCoreEvent() +=
        [&](const ComponentPtr& /*comp*/, const CoreEventArgsPtr& args)
        {
            ASSERT_EQ(args.getEventName(), "ComponentUpdateEnd");
            updateCount++;
        };

    const auto deserializer = JsonDeserializer();
    deserializer.update(serverDevice, serializer.getOutput());
    
    ASSERT_EQ(clientDeviceSig.getDescriptor(), newDesc);

    ASSERT_EQ(updateCount, 1);
}

TEST_F(ConfigCoreEventTest, DomainChanged)
{
    int changeCount = 0;
    auto mock = dynamic_cast<test_utils::MockDevice2Impl*>(serverDevice.getObject());

    clientContext.getOnCoreEvent() +=
        [&](const ComponentPtr& comp, const CoreEventArgsPtr& args)
        {
            ASSERT_EQ(args.getEventId(), static_cast<Int>(CoreEventId::DeviceDomainChanged));
            ASSERT_EQ(args.getEventName(), "DeviceDomainChanged");
            ASSERT_TRUE(args.getParameters().hasKey("DeviceDomain"));
            ASSERT_EQ(comp, clientDevice);
            changeCount++;
        };

    DeviceDomainPtr domain1 = DeviceDomain(Ratio(1, 1), "foo", Unit("test"));
    DeviceDomainPtr domain2 = DeviceDomain(Ratio(1, 1), "bar", Unit("test1"));

    mock->setDeviceDomainHelper(domain1);
    ASSERT_EQ(clientDevice.getDomain().getOrigin(), "foo");

    mock->setDeviceDomainHelper(domain2);
    ASSERT_EQ(clientDevice.getDomain().getOrigin(), "bar");

    mock->setDeviceDomainHelper(domain1);
    ASSERT_EQ(clientDevice.getDomain().getOrigin(), "foo");

    ASSERT_EQ(changeCount, 3);
}

TEST_F(ConfigCoreEventTest, ReconnectComponentUpdateEnd)
{
    serverDevice.asPtr<IPropertyObjectInternal>().disableCoreEventTrigger();
    serverDevice.addProperty(StringProperty("String", "foo"));

    int updateCount = 0;
    clientContext.getOnCoreEvent() +=
        [&](const ComponentPtr& /*comp*/, const CoreEventArgsPtr& args)
    {
        ASSERT_EQ(args.getEventName(), "ComponentUpdateEnd");
        updateCount++;
    };

    client->reconnect(False);
    ASSERT_EQ(updateCount, 1);

    ASSERT_EQ(clientDevice.getPropertyValue("String"), serverDevice.getPropertyValue("String"));
}

TEST_F(ConfigCoreEventTest, ReconnectRestoreClientConfig)
{
    serverDevice.addProperty(StringProperty("String", "foo"));
    serverDevice.asPtr<IPropertyObjectInternal>().disableCoreEventTrigger();
    serverDevice.setPropertyValue("String", "test");
    serverDevice.asPtr<IPropertyObjectInternal>().enableCoreEventTrigger();

    ASSERT_EQ(serverDevice.getPropertyValue("String"), "test");
    ASSERT_EQ(clientDevice.getPropertyValue("String"), "foo");

    int updateCount = 0;
    clientContext.getOnCoreEvent() +=
        [&](const ComponentPtr& /*comp*/, const CoreEventArgsPtr& args)
    {
        ASSERT_EQ(args.getEventName(), "ComponentUpdateEnd");
        updateCount++;
    };

    client->reconnect(True);
    ASSERT_EQ(updateCount, 2);

    ASSERT_EQ(clientDevice.getPropertyValue("String"), "foo");
    ASSERT_EQ(serverDevice.getPropertyValue("String"), "foo");
}

TEST_F(ConfigCoreEventTest, ReconnectRestoreClientConfigWithChangedDevice)
{
    ASSERT_EQ(serverDevice.getDevices(search::Recursive(search::Any())).getCount(), 2u);
    ASSERT_EQ(clientDevice.getDevices(search::Recursive(search::Any())).getCount(), 2u);

    disconnected = true;

    const FolderConfigPtr devicesFolder = serverDevice.getItem("Dev");
    devicesFolder.addItem(MockPhysicalDevice_Create(serverDevice.getContext(), devicesFolder, String("mock_phys_dev_new"), nullptr));

    ASSERT_EQ(serverDevice.getDevices(search::Recursive(search::Any())).getCount(), 3u);
    ASSERT_EQ(clientDevice.getDevices(search::Recursive(search::Any())).getCount(), 2u);

    int updateCount = 0;
    clientContext.getOnCoreEvent() += [&](const ComponentPtr& /*comp*/, const CoreEventArgsPtr& args)
    {
        ASSERT_EQ(args.getEventName(), "ComponentUpdateEnd");
        updateCount++;
    };

    client->reconnect(True);

    disconnected = false;

    ASSERT_EQ(serverDevice.getDevices(search::Recursive(search::Any())).getCount(), 3u);
    ASSERT_EQ(clientDevice.getDevices(search::Recursive(search::Any())).getCount(), 3u);
}

TEST_F(ConfigCoreEventTest, ReconnectRestoreClientConfigBelowProtocolVersion26KeepsDeviceInfo)
{
    connectClient(24);
    client->reconnect(True);
    ASSERT_EQ(serverDevice.getInfo().getLocation(), "loc");
}

TEST_F(ConfigCoreEventTest, ReconnectComponentUpdateEndDeviceInfo)
{
    serverDevice.asPtr<IPropertyObjectInternal>().disableCoreEventTrigger();
    serverDevice.addProperty(StringProperty("String", "foo"));

    const auto info = DeviceInfo(serverDevice.getInfo().getConnectionString(), "");
    info.setManufacturer("test");
    info.setSerialNumber("test");
    auto mock = dynamic_cast<test_utils::MockDevice2Impl*>(serverDevice.getObject());
    mock->setDeviceInfoHelper(info);

    const auto infoTest = serverDevice.getInfo();

    client->reconnect(False);

    ASSERT_EQ(clientDevice.getInfo().getSerialNumber(), "test");
    ASSERT_EQ(clientDevice.getInfo().getManufacturer(), "test");
}

// The client gets the transport options of a server capability as transport option objects, not as remote Property objects
TEST_F(ConfigCoreEventTest, ReconnectDeviceInfoWithTransportOptions)
{
    auto capability = ServerCapability("protocol_id", "Protocol name", ProtocolType::Configuration);
    capability.setAvailableTransportOptions(Dict<IString, ITransportOption>(
        {{"ws", TransportOptionBuilder("ws").setPort(7420).build()},
         {"wss", TransportOptionBuilder("wss").setPort(7422).setSecurityMode(SecurityMode::Encrypted).build()}}));

    const auto info = DeviceInfo(serverDevice.getInfo().getConnectionString(), "");
    info.asPtr<IDeviceInfoInternal>().addServerCapability(capability);
    auto mock = dynamic_cast<test_utils::MockDevice2Impl*>(serverDevice.getObject());
    mock->setDeviceInfoHelper(info);

    connectClient();

    const auto capabilities = clientDevice.getInfo().getServerCapabilities();
    ASSERT_EQ(capabilities.getCount(), 1u);

    const auto options = capabilities[0].getAvailableTransportOptions();
    ASSERT_EQ(options.getKeyList(), List<IString>("ws", "wss"));
    ASSERT_EQ(options.get("ws").getPort(), 7420);
    ASSERT_EQ(options.get("wss").getPort(), 7422);
    ASSERT_EQ(options.get("wss").getSecurityMode(), SecurityMode::Encrypted);
}

TEST_F(ConfigCoreEventTest, ReconnectComponentUpdateEndSubDeviceAddedProperty)
{
    const auto serverSubDevice = serverDevice.getDevices(search::Recursive(search::LocalId("mock_phys_dev")))[0];
    serverSubDevice.asPtr<IPropertyObjectInternal>().disableCoreEventTrigger();
    serverSubDevice.addProperty(StringProperty("AddedOnServer", "foo"));

    const auto clientSubDevice = clientDevice.getDevices(search::Recursive(search::LocalId("mock_phys_dev")))[0];
    ASSERT_FALSE(clientSubDevice.hasProperty("AddedOnServer"));

    client->reconnect(False);

    ASSERT_TRUE(clientSubDevice.hasProperty("AddedOnServer"));
    ASSERT_EQ(clientSubDevice.getPropertyValue("AddedOnServer"), "foo");
}

TEST_F(ConfigCoreEventTest, ReconnectComponentUpdateEndSubDeviceReplacedProperty)
{
    // Added while core events flow, so the client already holds the original property before the reconnect.
    const auto serverSubDevice = serverDevice.getDevices(search::Recursive(search::LocalId("mock_phys_dev")))[0];
    serverSubDevice.addProperty(StringProperty("ReplacedOnServer", "foo"));

    const auto clientSubDevice = clientDevice.getDevices(search::Recursive(search::LocalId("mock_phys_dev")))[0];
    ASSERT_EQ(clientSubDevice.getProperty("ReplacedOnServer").getValueType(), ctString);

    serverSubDevice.asPtr<IPropertyObjectInternal>().disableCoreEventTrigger();
    serverSubDevice.removeProperty("ReplacedOnServer");
    serverSubDevice.addProperty(IntProperty("ReplacedOnServer", 5));

    client->reconnect(False);

    ASSERT_TRUE(clientSubDevice.hasProperty("ReplacedOnServer"));
    ASSERT_EQ(clientSubDevice.getProperty("ReplacedOnServer").getValueType(), ctInt);
    ASSERT_EQ(clientSubDevice.getPropertyValue("ReplacedOnServer"), 5);
}

TEST_F(ConfigCoreEventTest, ReconnectComponentUpdateEndLogsSubDeviceThatFails)
{
    // A type the client already has locally wins over the server's definition of the same name. A value only
    // the server's definition knows then makes the sub-device's update throw on reconnect.
    const auto serverTypeManager = serverDevice.getContext().getTypeManager();
    serverTypeManager.addType(EnumerationType("SubDeviceEnum", List<IString>("A", "B", "C")));

    const auto serverSubDevice = serverDevice.getDevices(search::Recursive(search::LocalId("mock_phys_dev")))[0];
    serverSubDevice.addProperty(EnumerationProperty("EnumProp", Enumeration("SubDeviceEnum", "A", serverTypeManager)));

    const auto logSink = LastMessageLoggerSink();
    logSink.setLevel(LogLevel::Warn);
    auto logSinks = DefaultSinks(nullptr);
    logSinks.pushBack(logSink);
    const auto logger = LoggerWithSinks(logSinks);
    const LastMessageLoggerSinkPrivatePtr lastMessage = logSink.asPtr<ILastMessageLoggerSinkPrivate>();

    // Connect a new client whose context already has the conflicting type.
    clientContext = NullContext(logger);
    clientContext.getTypeManager().addType(EnumerationType("SubDeviceEnum", List<IString>("A", "B")));
    client = std::make_unique<ConfigProtocolClient<ConfigClientDeviceImpl>>(
        clientContext,
        [this](const PacketBuffer& requestPacket) { return sendRequestAndGetReply(requestPacket); },
        [this](const PacketBuffer& requestPacket) { sendNoReplyRequest(requestPacket); },
        nullptr,
        nullptr,
        nullptr);
    clientDevice = client->connect();

    const auto clientSubDevice = clientDevice.getDevices(search::Recursive(search::LocalId("mock_phys_dev")))[0];
    ASSERT_EQ(clientSubDevice.getPropertyValue("EnumProp").asPtr<IEnumeration>().getValue(), "A");

    serverSubDevice.asPtr<IPropertyObjectInternal>().disableCoreEventTrigger();
    serverSubDevice.setPropertyValue("EnumProp", Enumeration("SubDeviceEnum", "C", serverTypeManager));

    client->reconnect(False);

    // The logger is asynchronous and the reconnect logs the type conflict before the update failure, its last warning
    std::string message;
    while (message.find("failed to apply the server's update") == std::string::npos)
    {
        ASSERT_TRUE(lastMessage.waitForMessage(2000)) << message;
        message = lastMessage.getLastMessage().toStdString();
    }
    ASSERT_NE(message.find(clientSubDevice.getGlobalId().toStdString()), std::string::npos) << message;
}

TEST_F(ConfigCoreEventTest, ComponentSetActiveWithParentNonActive)
{
    serverDevice.asPtr<IComponentPrivate>().unlockAllAttributes();

    const auto subDev = clientDevice.getDevices(search::Recursive(search::LocalId("mock_phys_dev")))[0];
    const auto sig = subDev.getSignalsRecursive(search::LocalId("devicetimesig"))[0];

    ASSERT_TRUE(subDev.getActive());
    ASSERT_TRUE(sig.getActive());

    sig.setActive(false);
    subDev.setActive(false);

    sig.setActive(true);
    subDev.setActive(true);

    ASSERT_TRUE(sig.getActive());
}

TEST_F(ConfigCoreEventTest, DeviceLockUnlock)
{
    int callCount = 0;
    const auto srvSubDev = serverDevice.getDevices(search::Recursive(search::LocalId("mock_phys_dev")))[0];
    const auto clSubDev = clientDevice.getDevices(search::Recursive(search::LocalId("mock_phys_dev")))[0];

    clientContext.getOnCoreEvent() +=
        [&](const ComponentPtr& comp, const CoreEventArgsPtr& args)
    {
        ASSERT_EQ(args.getEventId(), static_cast<Int>(CoreEventId::DeviceLockStateChanged));
        ASSERT_EQ(args.getEventName(), "DeviceLockStateChanged");
        ASSERT_EQ(comp, clSubDev);
        ASSERT_TRUE(args.getParameters().hasKey("IsLocked"));

        if (callCount == 0)
        {
            ASSERT_EQ(args.getParameters().get("IsLocked"), True);
        }
        else
        {
            ASSERT_EQ(args.getParameters().get("IsLocked"), False);
        }

        callCount++;
    };

    ASSERT_FALSE(clSubDev.isLocked());

    srvSubDev.lock();
    ASSERT_TRUE(clSubDev.isLocked());

    srvSubDev.unlock();
    ASSERT_FALSE(clSubDev.isLocked());

    ASSERT_EQ(callCount, 2);
}
