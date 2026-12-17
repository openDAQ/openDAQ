// ReSharper disable CppClangTidyModernizeAvoidBind
#include <testutils/testutils.h>
#include <gtest/gtest.h>
#include <gmock/gmock.h>
#include <config_protocol/config_protocol_server.h>
#include <config_protocol/config_protocol_client.h>
#include <config_protocol/config_client_device_impl.h>
#include <opendaq/context_factory.h>
#include <opendaq/device_impl.h>
#include <opendaq/synchronization.h>
#include <opendaq/synchronization_impl.h>
#include <opendaq/synchronization_private_ptr.h>
#include <opendaq/sync_interface_base_impl.h>
#include <opendaq/sync_interface_ptr.h>
#include <opendaq/ptp_sync_interface_impl.h>
#include <coreobjects/property_object_internal_ptr.h>
#include <coreobjects/property_object_protected_ptr.h>
#include <coreobjects/user_factory.h>
#include <opendaq/component_deserialize_context_factory.h>
#include <opendaq/component_status_container_private_ptr.h>
#include <opendaq/mock/advanced_components_setup_utils.h>

using namespace daq;
using namespace daq::config_protocol;
using namespace testing;
using namespace std::placeholders;

// Simple test device with Synchronization
class TestDeviceWithSync2Impl : public Device
{
public:
    using Super = Device;

    TestDeviceWithSync2Impl(const ContextPtr& ctx, const ComponentPtr& parent, const StringPtr& localId)
        : Device(ctx, parent, localId)
    {
        initSynchronization();
    }

    class TestSyncInterface : public SyncInterfaceBaseImpl
    {
    public:
        using Super = SyncInterfaceBaseImpl;
        using Super::setSyncSourceStatus;
        using Super::setSyncRoleStatus;

        TestSyncInterface(const TypeManagerPtr& manager,
                          const StringPtr& name,
                          const std::vector<SyncMode> & availableModes = {SyncMode::Off, SyncMode::Input, SyncMode::Output, SyncMode::Auto})
            : Super(manager, name, availableModes)
        {
        }

        ErrCode INTERFACE_FUNC getSyncType(IString** syncType) override
        {
            OPENDAQ_PARAM_NOT_NULL(syncType);
            *syncType = String("test").detach();
            return OPENDAQ_SUCCESS;
        }
    };

    class TestPtpSyncInterface : public PtpSyncInterfaceBaseImpl
    {
    public:
        using Super = PtpSyncInterfaceBaseImpl;

        explicit TestPtpSyncInterface(const TypeManagerPtr& manager)
            : Super(manager)
        {
        }

        using Super::createPortProperties;
    };

    void initSynchronization()
    {
        const auto manager = this->context.getTypeManager();
        auto sync = Synchronization(manager, "testDevice");

        const auto testSyncInterface = createWithImplementation<ISyncInterface, TestSyncInterface>(manager, "TestInterface");
        auto* impl = dynamic_cast<TestSyncInterface*>(testSyncInterface.getObject());
        impl->setSyncSourceStatus(SyncSourceStatus::Synced, "boot");
        sync.asPtr<ISynchronizationPrivate>(true).addInterface(testSyncInterface);

        const auto ptpInterface = createWithImplementation<ISyncInterface, TestPtpSyncInterface>(manager);
        auto* ptpImpl = dynamic_cast<TestPtpSyncInterface*>(ptpInterface.getObject());
        ptpImpl->createPortProperties("eth0");
        sync.asPtr<ISynchronizationPrivate>(true).addInterface(ptpInterface);

        setSynchronization(sync);
    }
};

class ConfigSynchronizationTest : public Test
{
public:
    void SetUp() override
    {
        auto anonymousUser = User("", "");

        serverContext = NullContext();
        serverDevice = createWithImplementation<IDevice, TestDeviceWithSync2Impl>(serverContext, nullptr, "dev");
        serverDevice.asPtr<IPropertyObjectInternal>().enableCoreEventTrigger();

        server = std::make_unique<ConfigProtocolServer>(
            serverDevice,
            std::bind(&ConfigSynchronizationTest::serverNotificationReady, this, std::placeholders::_1),
            anonymousUser,
            ClientType::Control,
            test_utils::dummyExtSigFolder(serverDevice.getContext()));

        clientContext = NullContext();
        client = std::make_unique<ConfigProtocolClient<ConfigClientDeviceImpl>>(
            clientContext,
            std::bind(&ConfigSynchronizationTest::sendRequestAndGetReply, this, std::placeholders::_1),
            std::bind(&ConfigSynchronizationTest::sendNoReplyRequest, this, std::placeholders::_1),
            nullptr,
            nullptr,
            nullptr);

        clientDevice = client->connect();
        clientDevice.asPtr<IPropertyObjectInternal>().enableCoreEventTrigger();
    }

    PacketBuffer sendRequestAndGetReply(const PacketBuffer& requestPacket) const
    {
        return server->processRequestAndGetReply(requestPacket);
    }

    void sendNoReplyRequest(const PacketBuffer& requestPacket) const
    {
        assert(false);
        server->processNoReplyRequest(requestPacket);
    }

    void serverNotificationReady(const PacketBuffer& notificationPacket)
    {
        ++notificationCount;
        client->triggerNotificationPacket(notificationPacket);
    }

    SynchronizationPtr getServerSyncComponent() const
    {
        return serverDevice.getSynchronization();
    }

    SynchronizationPtr getClientSyncComponent() const
    {
        return clientDevice.getSynchronization();
    }

    // Connects another client, which deserializes the server device in its current state.
    DevicePtr connectNewClient(uint16_t protocolVersion = GetLatestConfigProtocolVersion())
    {
        auto newClient = std::make_unique<ConfigProtocolClient<ConfigClientDeviceImpl>>(
            NullContext(),
            std::bind(&ConfigSynchronizationTest::sendRequestAndGetReply, this, std::placeholders::_1),
            std::bind(&ConfigSynchronizationTest::sendNoReplyRequest, this, std::placeholders::_1),
            nullptr,
            nullptr,
            nullptr);

        DevicePtr device = newClient->connect(nullptr, protocolVersion);
        extraClients.push_back(std::move(newClient));
        return device;
    }

protected:
    ContextPtr serverContext;
    ContextPtr clientContext;
    DevicePtr serverDevice;
    DevicePtr clientDevice;
    std::unique_ptr<ConfigProtocolServer> server;
    std::unique_ptr<ConfigProtocolClient<ConfigClientDeviceImpl>> client;
    std::vector<std::unique_ptr<ConfigProtocolClient<ConfigClientDeviceImpl>>> extraClients;
    size_t notificationCount = 0;
};

TEST_F(ConfigSynchronizationTest, Connect)
{
    auto serverSync = getServerSyncComponent();
    auto clientSync = getClientSyncComponent();

    ASSERT_TRUE(serverSync.assigned());
    ASSERT_TRUE(clientSync.assigned());
}

TEST_F(ConfigSynchronizationTest, ClientBelowProtocolVersion26GetsNoSynchronization)
{
    ASSERT_FALSE(connectNewClient(24).getSynchronization().assigned());
    ASSERT_TRUE(connectNewClient(26).getSynchronization().assigned());
}

TEST_F(ConfigSynchronizationTest, ServerSendsNoSynchronizationEventsBelowProtocolVersion26)
{
    const SyncInterfacePtr serverInterface = getServerSyncComponent().getInterfaces().get("TestInterface");
    auto* impl = dynamic_cast<TestDeviceWithSync2Impl::TestSyncInterface*>(serverInterface.getObject());
    ASSERT_NE(impl, nullptr);

    const auto replaceSynchronization = [this]
    {
        const auto sync = Synchronization(serverContext.getTypeManager(), "dev");
        serverDevice.asPtr<IPropertyObjectProtected>(true).setProtectedPropertyValue("daqSynchronization", sync);
    };

    server->setProtocolVersion(24);
    notificationCount = 0;
    getServerSyncComponent().setSource("TestInterface");
    impl->setSyncSourceStatus(SyncSourceStatus::Error, "cable unplugged");
    replaceSynchronization();
    serverDevice.removeProperty("daqSynchronization");
    serverDevice.addProperty(ObjectProperty("daqSynchronization", PropertyObject()));
    ASSERT_EQ(notificationCount, 0u);

    server->setProtocolVersion(26);
    replaceSynchronization();
    ASSERT_GT(notificationCount, 0u);
}

TEST_F(ConfigSynchronizationTest, getInterfaces)
{
    auto serverSync = getServerSyncComponent();
    auto clientSync = getClientSyncComponent();

    auto serverInterfaces = serverSync.getInterfaces();
    auto clientInterfaces = clientSync.getInterfaces();

    ASSERT_EQ(serverInterfaces.getCount(), clientInterfaces.getCount());
    ASSERT_EQ(serverInterfaces.getKeyList(), clientInterfaces.getKeyList());
}

TEST_F(ConfigSynchronizationTest, getSource)
{
    auto serverSync = getServerSyncComponent();
    auto clientSync = getClientSyncComponent();

    auto serverSource = serverSync.getSource();
    auto clientSource = clientSync.getSource();

    ASSERT_EQ(serverSource.getId(), clientSource.getId());
}

TEST_F(ConfigSynchronizationTest, setSourceFromClient)
{
    auto serverSync = getServerSyncComponent();
    auto clientSync = getClientSyncComponent();

    // Set selected source from client
    clientSync.setSource("TestInterface");

    // Verify server has the new selected source
    ASSERT_EQ(clientSync.getSource().getId(), "TestInterface");
    ASSERT_EQ(serverSync.getSource().getId(), "TestInterface");
}

#ifdef OPENDAQ_ENABLE_ACCESS_CONTROL

TEST_F(ConfigSynchronizationTest, ReadOnlyUserCannotChangeSynchronization)
{
    serverDevice.getPermissionManager().setPermissions(
        PermissionsBuilder().assign("everyone", PermissionMaskBuilder().read()).build());

    const auto clientSync = getClientSyncComponent();
    ASSERT_THROW(clientSync.setSource("TestInterface"), AccessDeniedException);
    ASSERT_THROW(clientSync.getInterfaces().get("PTP").setMode(SyncMode::Output), AccessDeniedException);

    // The PTP config and each port set their own permissions to inherit, so each is written once
    const PropertyObjectPtr clientConfig = clientSync.getInterfaces().get("PTP").getConfig();
    ASSERT_THROW(clientConfig.setPropertyValue("DomainNumber", 5), AccessDeniedException);
    ASSERT_THROW(clientConfig.setPropertyValue("PortConfiguration.eth0.LogSyncInterval", 3), AccessDeniedException);

    const auto serverSync = getServerSyncComponent();
    ASSERT_EQ(serverSync.getSource().getId(), "InternalClock");
    ASSERT_EQ(serverSync.getInterfaces().get("PTP").getMode(), SyncMode::Off);
    const auto serverConfig = serverSync.getInterfaces().get("PTP").getConfig();
    ASSERT_EQ(serverConfig.getPropertyValue("DomainNumber"), 0);
    ASSERT_EQ(serverConfig.getPropertyValue("PortConfiguration.eth0.LogSyncInterval"), 0);
}

#endif

TEST_F(ConfigSynchronizationTest, GetSourceReferenceDomainId)
{
    auto serverSync = getServerSyncComponent();
    auto clientSync = getClientSyncComponent();

    daq::ListPtr<IString> serverDomainId, clientDomainId;
    ASSERT_ERROR_CODE_EQ(serverSync->getReferenceDomainIds(&serverDomainId), OPENDAQ_SUCCESS);
    ASSERT_ERROR_CODE_EQ(clientSync->getReferenceDomainIds(&clientDomainId), OPENDAQ_SUCCESS);

    ASSERT_EQ(serverDomainId, clientDomainId);
}

TEST_F(ConfigSynchronizationTest, SyncInterfaceGetId)
{
    auto clientSync = getClientSyncComponent();
    auto clientSource = clientSync.getSource();

    ASSERT_EQ(clientSource.getId(), "InternalClock");
}

TEST_F(ConfigSynchronizationTest, SyncInterfaceGetSyncType)
{
    auto serverSync = getServerSyncComponent();
    auto clientSync = getClientSyncComponent();

    auto serverSource = serverSync.getSource();
    auto clientSource = clientSync.getSource();

    ASSERT_EQ(serverSource.getSyncType(), "internal");
    ASSERT_EQ(clientSource.getSyncType(), "internal");
}

TEST_F(ConfigSynchronizationTest, SyncInterfaceGetReferenceDomainId)
{
    auto serverSync = getServerSyncComponent();
    auto clientSync = getClientSyncComponent();

    auto serverSource = serverSync.getSource();
    auto clientSource = clientSync.getSource();

    ASSERT_EQ(serverSource.getReferenceDomainId(), clientSource.getReferenceDomainId());
}

TEST_F(ConfigSynchronizationTest, SyncInterfacePropertyAccess)
{
    auto clientSync = getClientSyncComponent();
    auto clientSource = clientSync.getSource();
    auto propObj = clientSource.asPtr<IPropertyObject>(true);

    // Test reading properties via property object interface
    ASSERT_EQ(propObj.getPropertyValue("Id"), "InternalClock");
    ASSERT_NO_THROW(propObj.getPropertyValue("Mode"));
    ASSERT_NO_THROW(propObj.getPropertyValue("ReferenceDomainId"));
}

TEST_F(ConfigSynchronizationTest, SetSyncInterfaceModeViaProperty)
{
    auto serverSync = getServerSyncComponent();
    auto clientSync = getClientSyncComponent();
    clientSync.setSource("TestInterface");

    const auto serverSource = serverSync.getSource();
    const auto clientSource = clientSync.getSource();

    ASSERT_EQ(serverSource.getId(), clientSource.getId());

    // Get initial mode
    ASSERT_EQ(serverSource.getMode(), SyncMode::Auto);
    ASSERT_EQ(serverSource.getMode(), clientSource.getMode());

    // Set mode on client
    clientSource.setMode(SyncMode::Input);
    ASSERT_EQ(serverSource.getMode(), SyncMode::Input);
    ASSERT_EQ(serverSource.getMode(), clientSource.getMode());
}

TEST_F(ConfigSynchronizationTest, InitialStatusMatchesOnConnect)
{
    // TestInterface's status is set to "Synced" before the device is even created (simulating
    // a driver that already knows its status at boot), so a freshly connecting client should
    // see that status right away, not just on a later change.
    auto serverSync = getServerSyncComponent();
    auto clientSync = getClientSyncComponent();

    const SyncInterfacePtr serverInterface = serverSync.getInterfaces().get("TestInterface");
    const SyncInterfacePtr clientInterface = clientSync.getInterfaces().get("TestInterface");

    const auto serverStatus = serverInterface.getStatusContainer().getStatus("SyncSourceStatus");
    const auto clientStatus = clientInterface.getStatusContainer().getStatus("SyncSourceStatus");

    ASSERT_EQ(serverStatus.getValue(), "Synced");
    ASSERT_EQ(clientStatus.getValue(), "Synced");
}

TEST_F(ConfigSynchronizationTest, StatusChangeRaisesCoreEventOnClient)
{
    const SyncInterfacePtr serverInterface = getServerSyncComponent().getInterfaces().get("TestInterface");
    auto* impl = dynamic_cast<TestDeviceWithSync2Impl::TestSyncInterface*>(serverInterface.getObject());
    ASSERT_NE(impl, nullptr);

    StringPtr eventPath;
    clientContext.getOnCoreEvent() += [&](const ComponentPtr& /*comp*/, const CoreEventArgsPtr& args)
    {
        if (args.getEventName() == "StatusChanged")
            eventPath = args.getParameters().getOrDefault("Path");
    };

    impl->setSyncSourceStatus(SyncSourceStatus::Error, "cable unplugged");

    ASSERT_TRUE(eventPath.assigned()) << "No StatusChanged event was raised on the client";
    ASSERT_EQ(eventPath, serverInterface.asPtr<IPropertyObjectInternal>(true).getPath());
}

TEST_F(ConfigSynchronizationTest, ReconnectReadsChangedStatus)
{
    const SyncInterfacePtr serverInterface = getServerSyncComponent().getInterfaces().get("TestInterface");
    auto* impl = dynamic_cast<TestDeviceWithSync2Impl::TestSyncInterface*>(serverInterface.getObject());
    ASSERT_NE(impl, nullptr);

    // The client misses the change and reads it only on reconnect
    serverDevice.asPtr<IPropertyObjectInternal>().disableCoreEventTrigger();
    impl->setSyncSourceStatus(SyncSourceStatus::Error, "cable unplugged");
    serverDevice.asPtr<IPropertyObjectInternal>().enableCoreEventTrigger();

    const auto clientStatuses = getClientSyncComponent().getInterfaces().get("TestInterface").getStatusContainer();
    ASSERT_EQ(clientStatuses.getStatus("SyncSourceStatus").getValue(), "Synced");

    client->reconnect(False);

    const auto statusesAfter = getClientSyncComponent().getInterfaces().get("TestInterface").getStatusContainer();
    ASSERT_EQ(statusesAfter.getStatus("SyncSourceStatus").getValue(), "Error");
    ASSERT_EQ(statusesAfter.getStatusMessage("SyncSourceStatus"), "cable unplugged");
}

TEST_F(ConfigSynchronizationTest, ReconnectRemovesStatusTheServerNoLongerHas)
{
    const SyncInterfacePtr serverInterface = getServerSyncComponent().getInterfaces().get("PTP");

    // The client misses the removal and reads it only on reconnect
    serverDevice.asPtr<IPropertyObjectInternal>().disableCoreEventTrigger();
    serverInterface.getStatusContainer().asPtr<IComponentStatusContainerPrivate>(true).removeStatus("eth0");
    serverDevice.asPtr<IPropertyObjectInternal>().enableCoreEventTrigger();

    const auto clientStatuses = getClientSyncComponent().getInterfaces().get("PTP").getStatusContainer();
    ASSERT_TRUE(clientStatuses.getStatuses().hasKey("eth0"));

    client->reconnect(False);

    const auto statusesAfter = getClientSyncComponent().getInterfaces().get("PTP").getStatusContainer();
    ASSERT_FALSE(statusesAfter.getStatuses().hasKey("eth0"));
    ASSERT_TRUE(statusesAfter.getStatuses().hasKey("SyncSourceStatus"));
}

TEST_F(ConfigSynchronizationTest, ReconnectRestoreClientConfigRestoresSynchronization)
{
    getClientSyncComponent().setSource("TestInterface");

    serverDevice.asPtr<IPropertyObjectInternal>().disableCoreEventTrigger();
    getServerSyncComponent().setSource("InternalClock");
    serverDevice.asPtr<IPropertyObjectInternal>().enableCoreEventTrigger();
    ASSERT_EQ(getClientSyncComponent().getSource().getId(), "TestInterface");

    client->reconnect(True);

    ASSERT_EQ(getServerSyncComponent().getSource().getId(), "TestInterface");
}

TEST_F(ConfigSynchronizationTest, StatusesAndSyncTypeReachClientBehindGateway)
{
    // Server device -> gateway, which mirrors it and serves it again -> far client
    const auto gatewayContext = NullContext();
    const auto gatewayClient = std::make_unique<ConfigProtocolClient<ConfigClientDeviceImpl>>(
        gatewayContext,
        [this](const PacketBuffer& request) { return server->processRequestAndGetReply(request); },
        [](const PacketBuffer&) {},
        nullptr,
        nullptr,
        nullptr);

    const DevicePtr gatewayDevice = createWithImplementation<IDevice, Device>(gatewayContext, nullptr, "GatewayDevice");
    const FolderConfigPtr gatewayDevices = gatewayDevice.asPtr<IFolder>().getItem("Dev");
    gatewayDevices.addItem(gatewayClient->connect(gatewayDevices));

    const auto gatewayServer = std::make_unique<ConfigProtocolServer>(
        gatewayDevice,
        [](const PacketBuffer&) {},
        User("", ""),
        ClientType::Control,
        test_utils::dummyExtSigFolder(gatewayContext));

    const auto farClient = std::make_unique<ConfigProtocolClient<ConfigClientDeviceImpl>>(
        NullContext(),
        [&gatewayServer](const PacketBuffer& request) { return gatewayServer->processRequestAndGetReply(request); },
        [](const PacketBuffer&) {},
        nullptr,
        nullptr,
        nullptr);
    const DevicePtr farDevice = farClient->connect();

    const SyncInterfacePtr farInterface = farDevice.getDevices()[0].getSynchronization().getInterfaces().get("TestInterface");
    ASSERT_EQ(farInterface.getSyncType(), "test");

    const auto farStatuses = farInterface.getStatusContainer();
    ASSERT_TRUE(farStatuses.getStatuses().hasKey("SyncSourceStatus")) << "The gateway did not pass the statuses on";
    ASSERT_EQ(farStatuses.getStatus("SyncSourceStatus").getValue(), "Synced");
    ASSERT_EQ(farStatuses.getStatusMessage("SyncSourceStatus"), "boot");
}

TEST_F(ConfigSynchronizationTest, StatusChangedPropagatesToClient)
{
    auto serverSync = getServerSyncComponent();
    auto clientSync = getClientSyncComponent();

    const SyncInterfacePtr serverInterface = serverSync.getInterfaces().get("TestInterface");
    const SyncInterfacePtr clientInterface = clientSync.getInterfaces().get("TestInterface");

    auto* impl = dynamic_cast<TestDeviceWithSync2Impl::TestSyncInterface*>(serverInterface.getObject());
    ASSERT_NE(impl, nullptr);

    impl->setSyncSourceStatus(SyncSourceStatus::Error, "cable unplugged");

    const auto serverStatusContainer = serverInterface.getStatusContainer();
    const auto clientStatusContainer = clientInterface.getStatusContainer();

    ASSERT_EQ(serverStatusContainer.getStatus("SyncSourceStatus").getValue(), "Error");
    ASSERT_EQ(clientStatusContainer.getStatus("SyncSourceStatus").getValue(), "Error");

    ASSERT_EQ(serverStatusContainer.getStatusMessage("SyncSourceStatus"), "cable unplugged");
    ASSERT_EQ(clientStatusContainer.getStatusMessage("SyncSourceStatus"), "cable unplugged");
}

TEST_F(ConfigSynchronizationTest, SaveLoadFromClient)
{
    auto serverSync = getServerSyncComponent();
    auto clientSync = getClientSyncComponent();
    const auto clientSyncUpdatable = clientSync.asPtr<IUpdatable>(true);

    ASSERT_EQ(clientSync.getSource().getId(), "InternalClock");
    ASSERT_EQ(serverSync.getSource().getId(), "InternalClock");

    auto serializer = JsonSerializer();
    ASSERT_ERROR_CODE_EQ(clientSyncUpdatable->serializeForUpdate(serializer), OPENDAQ_SUCCESS);

    // Change the source from the client, verify the server followed
    clientSync.setSource("TestInterface");
    ASSERT_EQ(clientSync.getSource().getId(), "TestInterface");
    ASSERT_EQ(serverSync.getSource().getId(), "TestInterface");

    // Restore from the client - the server should be driven back to its saved state too
    const auto deserializer = JsonDeserializer();
    deserializer.update(clientSyncUpdatable, serializer.getOutput(), nullptr);

    ASSERT_EQ(clientSync.getSource().getId(), "InternalClock");
    ASSERT_EQ(serverSync.getSource().getId(), "InternalClock");
}

TEST_F(ConfigSynchronizationTest, SaveLoadSourceModeFromClient)
{
    auto serverSync = getServerSyncComponent();
    auto clientSync = getClientSyncComponent();
    const auto clientSyncUpdatable = clientSync.asPtr<IUpdatable>(true);

    clientSync.setSource("TestInterface");
    clientSync.getInterfaces().get("TestInterface").setMode(SyncMode::Input);
    ASSERT_EQ(serverSync.getInterfaces().get("TestInterface").getMode(), SyncMode::Input);

    auto serializer = JsonSerializer();
    ASSERT_ERROR_CODE_EQ(clientSyncUpdatable->serializeForUpdate(serializer), OPENDAQ_SUCCESS);

    clientSync.setSource("InternalClock");
    ASSERT_EQ(serverSync.getSource().getId(), "InternalClock");

    const auto deserializer = JsonDeserializer();
    deserializer.update(clientSyncUpdatable, serializer.getOutput(), nullptr);

    ASSERT_EQ(serverSync.getSource().getId(), "TestInterface");
    ASSERT_EQ(serverSync.getInterfaces().get("TestInterface").getMode(), SyncMode::Input) << "The server did not restore the saved mode of the source";
    ASSERT_EQ(clientSync.getInterfaces().get("TestInterface").getMode(), SyncMode::Input) << "The client did not follow the restored mode of the source";
}

TEST_F(ConfigSynchronizationTest, ConnectWithSourceInInputMode)
{
    auto serverSync = getServerSyncComponent();
    serverSync.setSource("PTP");
    serverSync.getInterfaces().get("PTP").setMode(SyncMode::Input);

    const DevicePtr newClientDevice = connectNewClient();
    const auto newClientSync = newClientDevice.getSynchronization();
    ASSERT_EQ(newClientSync.getSource().getId(), "PTP");
    ASSERT_EQ(newClientSync.getInterfaces().get("PTP").getMode(), SyncMode::Input);
    ASSERT_EQ(newClientSync.getInterfaces().get("InternalClock").getMode(), SyncMode::Off);
}

TEST_F(ConfigSynchronizationTest, RoleStatusChangedPropagatesToClient)
{
    auto serverSync = getServerSyncComponent();
    auto clientSync = getClientSyncComponent();

    const SyncInterfacePtr serverInterface = serverSync.getInterfaces().get("TestInterface");
    const SyncInterfacePtr clientInterface = clientSync.getInterfaces().get("TestInterface");

    auto* impl = dynamic_cast<TestDeviceWithSync2Impl::TestSyncInterface*>(serverInterface.getObject());
    ASSERT_NE(impl, nullptr);

    impl->setSyncRoleStatus(SyncRoleStatus::Input, "locked as input");

    const auto serverStatusContainer = serverInterface.getStatusContainer();
    const auto clientStatusContainer = clientInterface.getStatusContainer();

    ASSERT_EQ(serverStatusContainer.getStatus("SyncRoleStatus").getValue(), "Input");
    ASSERT_EQ(clientStatusContainer.getStatus("SyncRoleStatus").getValue(), "Input");

    ASSERT_EQ(serverStatusContainer.getStatusMessage("SyncRoleStatus"), "locked as input");
    ASSERT_EQ(clientStatusContainer.getStatusMessage("SyncRoleStatus"), "locked as input");
}

TEST_F(ConfigSynchronizationTest, PtpInterfaceNestedPropertiesVisibleOnClient)
{
    auto serverSync = getServerSyncComponent();
    auto clientSync = getClientSyncComponent();

    const SyncInterfacePtr serverInterface = serverSync.getInterfaces().get("PTP");
    const SyncInterfacePtr clientInterface = clientSync.getInterfaces().get("PTP");

    const auto serverConfig = serverInterface.getConfig();
    const auto clientConfig = clientInterface.getConfig();

    ASSERT_EQ(serverConfig.getPropertyValue("TransportProtocol"), clientConfig.getPropertyValue("TransportProtocol"));
    ASSERT_EQ(clientConfig.getPropertyValue("TransportProtocol"), "IEEE802_3");

    ASSERT_EQ(serverConfig.getPropertyValue("PortConfiguration.eth0.DelayMechanism"), clientConfig.getPropertyValue("PortConfiguration.eth0.DelayMechanism"));
    ASSERT_EQ(clientConfig.getPropertyValue("PortConfiguration.eth0.DelayMechanism"), "E2E");
}

TEST_F(ConfigSynchronizationTest, PtpInterfaceNestedPropertyChangeFromClientPropagatesToServer)
{
    auto serverSync = getServerSyncComponent();
    auto clientSync = getClientSyncComponent();

    const SyncInterfacePtr serverInterface = serverSync.getInterfaces().get("PTP");
    const SyncInterfacePtr clientInterface = clientSync.getInterfaces().get("PTP");

    const auto serverConfig = serverInterface.getConfig();
    const auto clientConfig = clientInterface.getConfig();

    clientConfig.setPropertyValue("PortConfiguration.eth0.DelayMechanism", "P2P");
    clientConfig.setPropertyValue("TransportProtocol", "UDP_IPV4");

    ASSERT_EQ(serverConfig.getPropertyValue("PortConfiguration.eth0.DelayMechanism"), "P2P");
    ASSERT_EQ(serverConfig.getPropertyValue("TransportProtocol"), "UDP_IPV4");
}

TEST_F(ConfigSynchronizationTest, ConnectWithNonDefaultSource)
{
    getServerSyncComponent().setSource("PTP");

    // "Source" sorts before "SourceSelection", so the server sends SourceSelection first
    // for a new client to accept a source other than the clock.
    DevicePtr newClientDevice;
    ASSERT_NO_THROW(newClientDevice = connectNewClient()) << "A client failed to add a device whose source is PtpSyncInterface";
    ASSERT_EQ(newClientDevice.getSynchronization().getSource().getId(), "PTP");
}

