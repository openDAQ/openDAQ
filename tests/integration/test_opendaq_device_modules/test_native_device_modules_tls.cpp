/*
 * Copyright 2022-2026 openDAQ d.o.o.
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

// The TLS channel of the native streaming modules: the client selects it with the wss transport option.
// The tests call the client module directly, with the config of its types. How the module manager selects
// the option and the port is covered by the tests of the core; one test here checks that its selection
// reaches the module.
#if NATIVE_STREAMING_ENABLE_TLS

#include "test_helpers/device_modules.h"
#include "test_helpers/native_tls.h"
#include "test_helpers/test_helpers.h"

#include <native_streaming_protocol/native_streaming_transport_options.h>
#include <opendaq/device_info_internal_ptr.h>
#include <opendaq/utils/connection_string_fields.h>

#include <algorithm>
#include <chrono>
#include <map>
#include <set>
#include <string>
#include <thread>
#include <utility>
#include <vector>

using namespace daq;
using namespace daq::test_helpers::native_tls;

namespace
{

/// @brief a server with the TLS listener at the given port
/// @param plainPortEnabled keeps the plaintext listener alongside; false serves TLS only
InstancePtr createServerInstance(bool plainPortEnabled = true, uint16_t tlsPort = TlsPort)
{
    auto instance = Instance("[[none]]");
    addRefDeviceModule(instance);
    addNativeServerModule(instance);
    instance.addDevice("daqref://device1");

    auto config = secureServerConfig(instance, plainPortEnabled);
    config.setPropertyValue("NativeStreamingTlsPort", tlsPort);
    instance.addServer(ServerTypeId, config);
    return instance;
}

/// @brief a TLS-only server which advertises itself over mDNS, under a path unique to the calling test
InstancePtr createDiscoverableServerInstance(const std::string& path)
{
    auto instance = InstanceBuilder()
                        .setModulePath("[[none]]")
                        .addDiscoveryServer("mdns")
                        .setDefaultRootDeviceLocalId("local")
                        .build();

    addRefDeviceModule(instance);
    instance.addDevice("daqref://device1");
    addNativeServerModule(instance);

    auto config = secureServerConfig(instance, /*plainPortEnabled*/ false);
    config.setPropertyValue("Path", path);
    instance.addServer(ServerTypeId, config).enableDiscovery();

    return instance;
}

ModulePtr createClientModule(const ContextPtr& context)
{
    ModulePtr module;
    createNativeStreamingClientModule(&module, context);
    return module;
}

LoginParametersPtr anonymousLogin()
{
    return LoginParametersBuilder().setAuthenticationMethod(StandardAnonymousAuthenticationMethod()).build();
}

LoginParametersPtr userLogin(const std::string& userName, const std::string& password)
{
    return LoginParametersBuilder()
        .setAuthenticationMethod(StandardUserNamePasswordAuthenticationMethod())
        .setCredentials(Dict<IString, IString>({{"UserName", userName}, {"Password", password}}))
        .build();
}

/// @brief checks the ids, order and ports of the transport options of a capability
void expectOptions(const ServerCapabilityPtr& capability, const std::vector<std::pair<std::string, Int>>& expected)
{
    const DictPtr<IString, ITransportOption> options = capability.getAvailableTransportOptions();

    std::vector<std::pair<std::string, Int>> actual;
    for (const auto& [id, option] : options)
        actual.emplace_back(id.toStdString(), TransportOptionPtr(option).getPort());

    ASSERT_EQ(actual, expected) << capability.getProtocolId();
}

/// @brief checks that the device is connected over the given option at the given port
void expectConnectedOver(const DevicePtr& device, const std::string& optionId, Int port)
{
    expectOptions(device.getInfo().getConfigurationConnectionInfo(), {{optionId, port}});
}

/// @brief waits until a connection status of the device has the given value
bool waitForConnectionStatus(const DevicePtr& device,
                             const std::string& statusName,
                             const std::string& value,
                             std::chrono::seconds timeout = std::chrono::seconds(15))
{
    const auto statuses = device.getConnectionStatusContainer();
    const auto deadline = std::chrono::steady_clock::now() + timeout;
    while (std::chrono::steady_clock::now() < deadline)
    {
        if (statuses.getStatus(statusName).getValue().toStdString() == value)
            return true;
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
    return false;
}

/// @brief the native capabilities the module discovers under the given path, by protocol id
/// @param required stops the search as soon as these are all in; a missing one only costs the timeout,
/// so that the test can report which of them never showed up
std::map<std::string, ServerCapabilityPtr> discoverNativeCapabilities(const ModulePtr& module,
                                                                      const std::string& path,
                                                                      const std::set<std::string>& required,
                                                                      std::chrono::seconds timeout = std::chrono::seconds(20))
{
    std::map<std::string, ServerCapabilityPtr> found;
    const auto deadline = std::chrono::steady_clock::now() + timeout;

    while (true)
    {
        found.clear();
        for (const auto& deviceInfo : module.getAvailableDevices())
        {
            for (const auto& capability : deviceInfo.getServerCapabilities())
            {
                if (!test_helpers::isSufix(capability.getConnectionString(), path))
                    continue;
                found[capability.getProtocolId().toStdString()] = capability;
            }
        }

        const bool complete =
            std::all_of(required.begin(), required.end(), [&found](const std::string& id) { return found.count(id) == 1; });

        if (complete || std::chrono::steady_clock::now() >= deadline)
            return found;

        std::this_thread::sleep_for(std::chrono::milliseconds(200));
    }
}

}

class NativeTlsTest : public testing::Test
{
protected:
    PropertyObjectPtr deviceConfig(const char* typeId) const
    {
        return module.getAvailableDeviceTypes().get(typeId).createDefaultConfig();
    }

    PropertyObjectPtr streamingConfig() const
    {
        return module.getAvailableStreamingTypes().get(PlainStreamingId).createDefaultConfig();
    }

    DevicePtr createDevice(const char* typeId,
                           const std::string& connectionString,
                           const PropertyObjectPtr& config,
                           const LoginParametersPtr& login = anonymousLogin()) const
    {
        const auto params = ConnectionParamsBuilder()
                                .setComponentType(module.getAvailableDeviceTypes().get(typeId))
                                .setConnectionString(connectionString)
                                .setConfig(config)
                                .setLoginParameters(login)
                                .build();
        return module.createDevice2(nullptr, params);
    }

    InstancePtr client = Instance("[[none]]");
    ModulePtr module = createClientModule(client.getContext());
};

// The server publishes one capability per protocol, with an option for each listener, plaintext first
TEST_F(NativeTlsTest, ServerPublishesOptionPerListener)
{
    auto server = createServerInstance();
    const auto capabilities = server.getInfo().getServerCapabilities();

    std::set<std::string> ids;
    for (const auto& capability : capabilities)
    {
        ids.insert(capability.getProtocolId().toStdString());
        expectOptions(capability, {{WsOption, PlainPort}, {WssOption, TlsPort}});
        ASSERT_EQ(capability.getPort(), PlainPort) << capability.getProtocolId();
    }

    ASSERT_EQ(ids, (std::set<std::string>{PlainStreamingId, PlainConfigId}));
}

TEST_F(NativeTlsTest, ConnectDevice)
{
    auto server = createServerInstance();

    auto device = createDevice(PlainConfigId, connectionString("daq.nd", TlsPort), selectTls(deviceConfig(PlainConfigId)));

    ASSERT_GT(device.getSignalsRecursive().getCount(), 0u);

    const auto connectionInfo = device.getInfo().getConfigurationConnectionInfo();
    ASSERT_EQ(connectionInfo.getProtocolId(), PlainConfigId);
    ASSERT_EQ(connectionInfo.getPrefix(), "daq.nd");
    expectConnectedOver(device, WssOption, TlsPort);
}

// The credentials go over the TLS channel as they do over the plaintext one
TEST_F(NativeTlsTest, ConnectWithCredentials)
{
    auto users = List<IUser>();
    users.pushBack(User("jure", "jure123"));

    auto server = test_helpers::instanceBuilder()
                      .setModulePath("[[none]]")
                      .setAuthenticationProvider(StaticAuthenticationProvider(false, users))
                      .build();
    addRefDeviceModule(server);
    addNativeServerModule(server);
    server.addDevice("daqref://device1");
    server.addServer(ServerTypeId, secureServerConfig(server));

    const auto deviceConnectionString = connectionString("daq.nd", TlsPort);
    const auto config = selectTls(deviceConfig(PlainConfigId));

    ASSERT_THROW(createDevice(PlainConfigId, deviceConnectionString, config, userLogin("jure", "wrongPass")),
                 AuthenticationFailedException);

    auto device = createDevice(PlainConfigId, deviceConnectionString, config, userLogin("jure", "jure123"));
    expectConnectedOver(device, WssOption, TlsPort);
}

TEST_F(NativeTlsTest, ConnectPseudoDevice)
{
    auto server = createServerInstance();

    auto device = createDevice(PlainStreamingId, connectionString("daq.ns", TlsPort), selectTls(deviceConfig(PlainStreamingId)));

    ASSERT_GT(device.getSignals(search::Recursive(search::Any())).getCount(), 0u);
    expectConnectedOver(device, WssOption, TlsPort);
}

// the client accepts whatever certificate the server presents
TEST_F(NativeTlsTest, AcceptsServerOfAnyAuthority)
{
    auto server = Instance("[[none]]");
    addRefDeviceModule(server);
    addNativeServerModule(server);
    server.addDevice("daqref://device1");

    // signed by an authority the client has never been told about
    auto serverConfig = secureServerConfig(server);
    serverConfig.setPropertyValue("TlsCertificatePath", OtherCaCert);
    serverConfig.setPropertyValue("TlsPrivateKeyPath", OtherCaKey);
    server.addServer(ServerTypeId, serverConfig);

    auto device = createDevice(PlainConfigId, connectionString("daq.nd", TlsPort), selectTls(deviceConfig(PlainConfigId)));
    ASSERT_GT(device.getSignalsRecursive().getCount(), 0u);
}

// Both listeners serve at once. Without a config the client connects over ws at its default port.
TEST_F(NativeTlsTest, PlaintextChannelStillWorksAlongside)
{
    auto server = createServerInstance();

    auto secureDevice = createDevice(PlainConfigId, connectionString("daq.nd", TlsPort), selectTls(deviceConfig(PlainConfigId)));
    auto plainDevice = createDevice(PlainConfigId, connectionString("daq.nd", PlainPort), nullptr);

    expectConnectedOver(secureDevice, WssOption, TlsPort);
    expectConnectedOver(plainDevice, WsOption, PlainPort);
}

TEST_F(NativeTlsTest, TlsOnlyServer)
{
    auto server = createServerInstance(/*plainPortEnabled*/ false);

    std::set<std::string> ids;
    for (const auto& capability : server.getInfo().getServerCapabilities())
    {
        ids.insert(capability.getProtocolId().toStdString());
        expectOptions(capability, {{WssOption, TlsPort}});
        ASSERT_EQ(capability.getPort(), TlsPort) << capability.getProtocolId();
    }
    ASSERT_EQ(ids, (std::set<std::string>{PlainStreamingId, PlainConfigId}));

    auto device = createDevice(PlainConfigId, connectionString("daq.nd", TlsPort), selectTls(deviceConfig(PlainConfigId)));
    expectConnectedOver(device, WssOption, TlsPort);
}

// The module connects at the port of its config. Nothing listens on the port the connection string names.
TEST_F(NativeTlsTest, ConnectsAtPortOfConfig)
{
    constexpr uint16_t listeningPort = 7500;
    auto server = createServerInstance(/*plainPortEnabled*/ false, listeningPort);

    auto device = createDevice(PlainConfigId, connectionString("daq.nd", TlsPort), selectTls(deviceConfig(PlainConfigId), listeningPort));

    ASSERT_GT(device.getSignalsRecursive().getCount(), 0u);
    expectConnectedOver(device, WssOption, listeningPort);
}

TEST_F(NativeTlsTest, ServerRefusesTlsWithoutSecrets)
{
    auto instance = Instance("[[none]]");
    addNativeServerModule(instance);

    auto config = instance.getAvailableServerTypes().get(ServerTypeId).createDefaultConfig();
    config.setPropertyValue("EnableTlsTransport", True);

    ASSERT_THROW(instance.addServer(ServerTypeId, config), InvalidParameterException);
}

TEST_F(NativeTlsTest, CapabilitiesRemovedForBothListeners)
{
    auto instance = Instance("[[none]]");
    addNativeServerModule(instance);

    auto server = instance.addServer(ServerTypeId, secureServerConfig(instance));
    ASSERT_EQ(instance.getInfo().getServerCapabilities().getCount(), 2u);

    instance.removeServer(server);
    ASSERT_EQ(instance.getInfo().getServerCapabilities().getCount(), 0u);

    // both listeners are free again, which a leaked capability would also prevent
    ASSERT_NO_THROW(instance.addServer(ServerTypeId, secureServerConfig(instance)));
}

TEST_F(NativeTlsTest, SubscribeReadUnsubscribeOverTls)
{
    SKIP_TEST_MAC_CI;
    auto server = createServerInstance();

    auto device = createDevice(PlainStreamingId, connectionString("daq.ns", TlsPort), selectTls(deviceConfig(PlainStreamingId)));

    auto signal = device.getSignalsRecursive()[0].template asPtr<IMirroredSignalConfig>();
    auto domainSignal = signal.getDomainSignal().template asPtr<IMirroredSignalConfig>();
    ASSERT_TRUE(domainSignal.assigned());

    const StringPtr streamingSource = signal.getActiveStreamingSource();
    ASSERT_TRUE(streamingSource.assigned());
    ASSERT_EQ(domainSignal.getActiveStreamingSource(), streamingSource);

    test_helpers::SignalAckListener acks(signal);
    test_helpers::SignalAckListener domainAcks(domainSignal);

    StreamReaderPtr reader = daq::StreamReader<double, uint64_t>(signal, ReadTimeoutType::Any);

    ASSERT_TRUE(acks.waitForSubscribeAck());
    ASSERT_EQ(acks.subscribeAckStreaming(), streamingSource);
    ASSERT_TRUE(domainAcks.waitForSubscribeAck());
    ASSERT_EQ(domainAcks.subscribeAckStreaming(), streamingSource);

    // the first read only picks up the descriptor changes
    {
        daq::SizeT count = 0;
        reader.read(nullptr, &count, 1000);
    }

    double samples[100];
    for (int i = 0; i < 5; ++i)
    {
        daq::SizeT count = 100;
        reader.read(samples, &count, 5000);
        EXPECT_GT(count, 0u) << "iteration " << i;
    }

    reader.release();

    ASSERT_TRUE(acks.waitForUnsubscribeAck());
    ASSERT_EQ(acks.unsubscribeAckStreaming(), streamingSource);
    ASSERT_TRUE(domainAcks.waitForUnsubscribeAck());
    ASSERT_EQ(domainAcks.unsubscribeAckStreaming(), streamingSource);
}

TEST_F(NativeTlsTest, StreamingOverTls)
{
    auto server = createServerInstance();

    const auto streamingConnectionString = connectionString("daq.ns", TlsPort);
    const auto params = ConnectionParamsBuilder()
                            .setComponentType(module.getAvailableStreamingTypes().get(PlainStreamingId))
                            .setConnectionString(streamingConnectionString)
                            .setConfig(selectTls(streamingConfig()))
                            .setLoginParameters(anonymousLogin())
                            .build();
    const auto streaming = module.createStreaming2(params);

    ASSERT_EQ(streaming.getConnectionString(), streamingConnectionString);
}

TEST_F(NativeTlsTest, ConnectThroughInstanceAtPortOfTransportConfig)
{
    constexpr uint16_t listeningPort = 7500;
    auto server = createServerInstance(/*plainPortEnabled*/ false, listeningPort);
    client.getModuleManager().addModule(module);

    const auto config = client.createAddDeviceConfig(DeviceInfo("daq.nd://127.0.0.1"));
    config.getTransportConfig().setTransportOption(WssOption);
    config.getTransportConfig().setPort(listeningPort);

    auto device = client.addDevice("", config);
    expectConnectedOver(device, WssOption, listeningPort);
}

TEST_F(NativeTlsTest, SavedWssSelectionConnectsAfterBindAndUpdate)
{
    auto server = createServerInstance();
    client.getModuleManager().addModule(module);

    const std::string deviceConnectionString = "daq.nd://127.0.0.1";
    const auto saved = client.createAddDeviceConfig(DeviceInfo(deviceConnectionString));
    saved.getTransportConfig().setTransportOption(WssOption);
    const auto serializer = JsonSerializer();
    saved.asPtr<IUpdatable>().serializeForUpdate(serializer);
    const auto json = serializer.getOutput();

    AddDeviceConfigPtr bound;
    const ModuleManagerUtilsPtr managerUtils = client.getModuleManager().asPtr<IModuleManagerUtils>();
    const auto bind = [&](const SerializedObjectPtr& savedConfig) { bound = managerUtils.createBoundAddDeviceConfig(savedConfig); };
    JsonDeserializer().callCustomProc(bind, json);
    ASSERT_EQ(bound.getConnectionString(), "");
    ASSERT_EQ(bound.getTransportConfig().getTransportOption().getId(), WssOption);

    auto device = client.addDevice(deviceConnectionString, bound);
    expectConnectedOver(device, WssOption, TlsPort);
    client.removeDevice(device);

    const auto updated = client.createAddDeviceConfig(DeviceInfo(deviceConnectionString));
    JsonDeserializer().update(updated.asPtr<IUpdatable>(), json, nullptr);
    ASSERT_EQ(updated.getTransportConfig().getTransportOption().getId(), WssOption);

    device = client.addDevice(deviceConnectionString, updated);
    expectConnectedOver(device, WssOption, TlsPort);
}

// Through the module manager: the add device config selects wss, also for the automatic streaming
TEST_F(NativeTlsTest, ConnectThroughInstance)
{
    auto server = createServerInstance();
    client.getModuleManager().addModule(module);

    const std::string deviceConnectionString = "daq.nd://127.0.0.1/";
    auto config = client.createAddDeviceConfig(DeviceInfo(deviceConnectionString));
    config.getTransportConfig().setTransportOption(WssOption);

    auto device = client.addDevice("", config);
    expectConnectedOver(device, WssOption, TlsPort);

    const auto sources = device.asPtr<IMirroredDevice>().getStreamingSources();
    ASSERT_EQ(sources.getCount(), 1u);
    ASSERT_EQ(utils::ConnectionStringFields::parse(sources[0].getConnectionString()).port.value_or(PlainPort), TlsPort);
}

TEST_F(NativeTlsTest, StreamingConfigOfDeviceTakesOptionAtPortOfConnectionString)
{
    constexpr uint16_t listeningPort = 7500;
    auto server = createServerInstance(/*plainPortEnabled*/ true, listeningPort);
    client.getModuleManager().addModule(module);

    const auto device = client.addDevice("daq.nd://127.0.0.1");
    expectConnectedOver(device, WsOption, PlainPort);

    const auto transportConfig = device.createAddStreamingConfig(connectionString("daq.ns", listeningPort)).getTransportConfig();
    ASSERT_EQ(transportConfig.getTransportOption().getId(), WssOption);
    ASSERT_EQ(transportConfig.getPort(), listeningPort);
}

TEST_F(NativeTlsTest, AutoStreamingUsesUnadvertisedExplicitOptionOfDevice)
{
    auto server = createServerInstance();
    const auto serverInfo = server.getInfo().asPtr<IDeviceInfoInternal>(true);
    serverInfo.removeServerCapability(PlainStreamingId);
    serverInfo.addServerCapability(
        ServerCapability(PlainStreamingId, PlainStreamingId, ProtocolType::Streaming)
            .setPrefix("daq.ns")
            .setConnectionType("TCP/IP")
            .setAvailableTransportOptions(Dict<IString, ITransportOption>({{WsOption, NativeTransportOption(WsOption, PlainPort)}})));
    client.getModuleManager().addModule(module);

    const auto config = client.createAddDeviceConfig(DeviceInfo("daq.nd://127.0.0.1/"));
    config.getTransportConfig().setTransportOption(WssOption);
    const auto device = client.addDevice("", config);

    const auto sources = device.asPtr<IMirroredDevice>().getStreamingSources();
    ASSERT_EQ(sources.getCount(), 1u);
    ASSERT_EQ(utils::ConnectionStringFields::parse(sources[0].getConnectionString()).port.value_or(PlainPort), TlsPort);
}

// A server with only the TLS listener: the device can get back only over TLS
TEST_F(NativeTlsTest, ReconnectsOverTls)
{
    SKIP_TEST_MAC_CI;
    auto server = createServerInstance(/*plainPortEnabled*/ false);

    auto device = createDevice(PlainConfigId, connectionString("daq.nd", TlsPort), selectTls(deviceConfig(PlainConfigId)));

    server.release();
    ASSERT_TRUE(waitForConnectionStatus(device, "ConfigurationStatus", "Reconnecting"));

    server = createServerInstance(/*plainPortEnabled*/ false);
    ASSERT_TRUE(waitForConnectionStatus(device, "ConfigurationStatus", "Connected"));
}

// A TLS-only server announces only the wss service
TEST_F(NativeTlsTest, TlsOnlyServerIsDiscoveredAtTlsPort)
{
    const std::string path = "/test/native_tls/discovery_tls_only/";
    auto server = createDiscoverableServerInstance(path);

    const auto found = discoverNativeCapabilities(module, path, {PlainConfigId, PlainStreamingId});
    ASSERT_EQ(found.count(PlainConfigId), 1u);
    ASSERT_EQ(found.count(PlainStreamingId), 1u);

    for (const auto& [id, capability] : found)
    {
        expectOptions(capability, {{WssOption, TlsPort}});
        ASSERT_EQ(capability.getPort(), TlsPort) << id;

        const std::string capabilityConnectionString = capability.getConnectionString().toStdString();
        ASSERT_NE(capabilityConnectionString.find(":" + std::to_string(TlsPort)), std::string::npos)
            << id << " " << capabilityConnectionString;
    }
}

TEST_F(NativeTlsTest, DiscoveredTransportOptionsInTypeOrder)
{
    const auto info = DeviceInfo("", "transport order");
    info.setManufacturer("TransportOrderMan");
    info.setSerialNumber("TransportOrderSer");

    auto server = InstanceBuilder()
                      .setModulePath("[[none]]")
                      .addDiscoveryServer("mdns")
                      .setDefaultRootDeviceLocalId("local")
                      .setDefaultRootDeviceInfo(info)
                      .build();
    addRefDeviceModule(server);
    server.addDevice("daqref://device1");
    addNativeServerModule(server);
    server.addServer(ServerTypeId, secureServerConfig(server)).enableDiscovery();

    auto instance = Instance("[[none]]");
    addNativeClientModule(instance);

    DeviceInfoPtr discovered;
    for (const auto& deviceInfo : instance.getAvailableDevices())
        if (deviceInfo.getConnectionString() == "daq://TransportOrderMan_TransportOrderSer")
            discovered = deviceInfo;
    ASSERT_TRUE(discovered.assigned());

    const auto deviceTypes = instance.getAvailableDeviceTypes();
    for (const auto& protocolId : {PlainConfigId, PlainStreamingId})
    {
        const auto capability = discovered.getServerCapability(protocolId);
        ASSERT_EQ(capability.getAvailableTransportOptions().getKeyList(),
                  deviceTypes.get(protocolId).getAvailableTransportOptions().getKeyList())
            << protocolId;
        expectOptions(capability, {{WsOption, PlainPort}, {WssOption, TlsPort}});
        ASSERT_EQ(capability.getAvailableTransportOptions().get(WssOption).getSecurityMode(), SecurityMode::Encrypted);

        const Int port = capability.getPort();
        ASSERT_EQ(port, PlainPort);
        for (const auto& connectionString : capability.getConnectionStrings())
            ASSERT_EQ(utils::ConnectionStringFields::parse(connectionString).port.value_or(port), port) << connectionString;
        for (const auto& addressInfo : capability.getAddressInfo())
            ASSERT_EQ(utils::ConnectionStringFields::parse(addressInfo.getConnectionString()).port.value_or(port), port) << addressInfo.getConnectionString();
    }

    ASSERT_TRUE(instance.addDevice(discovered.getConnectionString()).assigned());
}

TEST_F(NativeTlsTest, DiscoveredServerWithoutIdentityListsBothTransports)
{
    auto server = InstanceBuilder()
                      .setModulePath("[[none]]")
                      .addDiscoveryServer("mdns")
                      .setDefaultRootDeviceLocalId("local")
                      .setDefaultRootDeviceInfo(DeviceInfo("", "no identity"))
                      .build();
    addRefDeviceModule(server);
    server.addDevice("daqref://device1");
    addNativeServerModule(server);
    server.addServer(ServerTypeId, secureServerConfig(server)).enableDiscovery();

    auto instance = Instance("[[none]]");
    addNativeClientModule(instance);

    std::map<std::string, size_t> discoveredCount;
    for (const auto& deviceInfo : instance.getAvailableDevices())
    {
        // Devices with an identity elsewhere on the network can serve on the same ports
        if (deviceInfo.getSerialNumber().getLength() > 0)
            continue;

        for (const auto& capability : deviceInfo.getServerCapabilities())
        {
            const Int port = capability.getPort();
            if (port != PlainPort && port != TlsPort)
                continue;

            expectOptions(capability, {{WsOption, PlainPort}, {WssOption, TlsPort}});
            ++discoveredCount[capability.getProtocolId().toStdString()];
        }
    }

    ASSERT_EQ(discoveredCount.size(), 2u);
    ASSERT_GT(discoveredCount[PlainConfigId], 0u);
    ASSERT_EQ(discoveredCount[PlainConfigId], discoveredCount[PlainStreamingId]);
}

#endif
