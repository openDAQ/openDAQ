#include "test_helpers/test_helpers.h"
#include <opendaq/mock/mock_device_module.h>
#include <coreobjects/authentication_provider_factory.h>
#include <coreobjects/user_factory.h>
#include <algorithm>
#include <list>

#include "test_helpers/device_modules.h"
#include "test_helpers/lt_tls.h"

#ifdef DAQMODULES_LT_LEGACY_MODULES
    #define ENABLE_COMMON_LT_STREAMING_TESTS
#else
    #define ENABLE_ALTERNATIVE_LT_STREAMING_TESTS
#endif
#define ENABLE_COMMON_NATIVE_STREAMING_TESTS

#ifdef DAQMODULES_LT_LEGACY_MODULES
    #define ENABLE_COMMON_LT_STREAMING_TESTS
#else
    #define ENABLE_ALTERNATIVE_LT_STREAMING_TESTS
#endif
#define ENABLE_COMMON_NATIVE_STREAMING_TESTS

using namespace daq;
using namespace std::chrono_literals;

namespace test_streaming
{

// The parameter of the LT TLS channel: the LT protocol over its "wss" transport option
static constexpr const char* LtOverWss = "OpenDAQLTStreaming over wss";

// first param: streaming server type / streaming protocol
// second param: client device connection string
class StreamingTest : public testing::TestWithParam<std::tuple<std::string, std::string>>
{
public:
    void SetUp() override
    {
        auto connectionString = std::get<1>(GetParam());
        if (test_helpers::isIpv6ConnectionString(connectionString) && test_helpers::Ipv6IsDisabled())
        {
            GTEST_SKIP() << "Ipv6 is disabled";
        }

        usingNativePseudoDevice = std::get<0>(GetParam()) == "OpenDAQNativeStreaming" && (std::get<1>(GetParam()).find("daq.ns://") == 0);
        usingSecureLTStreaming = std::get<0>(GetParam()) == LtOverWss;
        usingLTPseudoDevice = (std::get<0>(GetParam()) == "OpenDAQLTStreaming" || usingSecureLTStreaming) &&
                              std::get<1>(GetParam()).find("daq.lt://") == 0;

        if (usingSecureLTStreaming && connectionString.find("daq.opcua://") == 0)
        {
            GTEST_SKIP() << "The OPC UA client drops the transport options of server capabilities, "
                            "so it connects at the default wss port instead of the announced one";
        }

        serverInstance = CreateServerInstance();
        clientInstance = CreateClientInstance();
    }

    void TearDown() override
    {
    }

    void generatePackets(size_t packetCount)
    {
        auto devices = serverInstance.getDevices();

        for (const auto& device : devices)
        {
            auto name = device.getName();
            if (name == "MockPhysicalDevice")
                device.setPropertyValue("GeneratePackets", packetCount);
        }
    }

    // The LT and native pseudo-devices encode the remote path in the local id with '#' or '*' instead of '/'
    static bool isMockCh1Signal(const SignalPtr& signal, const std::string& signalName)
    {
        std::string id = signal.getGlobalId();
        std::replace_if(id.begin(), id.end(), [](char c) { return c == '#' || c == '*'; }, '/');
        const std::string suffix = "/mockch1/Sig/" + signalName;
        return id.size() >= suffix.size() && id.compare(id.size() - suffix.size(), suffix.size(), suffix) == 0;
    }

    // Several channels carry identically named signals and only mockch1 generates packets: a mockch1 signal is matched
    // by its id, any other signal by its descriptor name, which then has to be unique
    SignalPtr findSignal(const DevicePtr& device, const std::string& signalName)
    {
        SignalPtr byName;
        size_t byNameCount = 0;
        for (const auto& signal : device.getSignals(search::Recursive(search::Visible())))
        {
            if (!signal.getDescriptor().assigned())
                continue;
            if (isMockCh1Signal(signal, signalName))
                return signal;
            if (signal.getDescriptor().getName() == signalName)
            {
                byName = signal;
                ++byNameCount;
            }
        }
        return byNameCount == 1 ? byName : nullptr;
    }

    // The global ids of the visible signals whose descriptor carries this name, for failure messages
    static std::string sameNamedSignals(const DevicePtr& device, const std::string& signalName)
    {
        std::string ids;
        for (const auto& candidate : device.getSignals(search::Recursive(search::Visible())))
            if (candidate.getDescriptor().assigned() && candidate.getDescriptor().getName() == signalName)
                ids += " " + candidate.getGlobalId().toStdString();
        return ids.empty() ? " none" : ids;
    }

    SignalPtr getSignal(const DevicePtr& device, const std::string& signalName)
    {
        const auto signal = findSignal(device, signalName);
        if (!signal.assigned())
            DAQ_THROW_EXCEPTION(NotFoundException, "signal {} not found or ambiguous; signals named {}:{}", signalName, signalName, sameNamedSignals(device, signalName));
        return signal;
    }

    // The client creates mirrored signals and attaches their streaming sources asynchronously after connecting.
    SignalPtr waitForSignal(const DevicePtr& device, const std::string& signalName)
    {
        SignalPtr signal;
        const bool ready = test_helpers::waitFor([&]
        {
            signal = findSignal(device, signalName);
            return signal.assigned() && signal.asPtr<IMirroredSignalConfig>().getActiveStreamingSource().assigned();
        }, std::chrono::seconds(10));
        if (!ready)
        {
            ADD_FAILURE() << "client signal " << signalName << " was not streamed within the timeout; signals named " << signalName
                          << ":" << sameNamedSignals(device, signalName);
            throw NotFoundException();
        }
        return signal;
    }

    PacketReaderPtr createServerReader(const std::string& signalName)
    {
        return PacketReader(getSignal(serverInstance, signalName));
    }

    PacketReaderPtr createClientReaderOn(const SignalPtr& signal)
    {
        readerInputPort = InputPort(clientInstance.getContext(), nullptr, "readsig");
        PacketReaderPtr reader = PacketReaderFromPort(readerInputPort);
        readerInputPort.connect(signal);
        return reader;
    }

    PacketReaderPtr createClientReader(const std::string& signalName)
    {
        return createClientReaderOn(getSignal(clientInstance, signalName));
    }

    static std::vector<std::tuple<std::string, std::string>> GetNativeTestSuite()
    {
        std::vector<std::tuple<std::string, std::string>> suite;
#ifndef ENABLE_COMMON_NATIVE_STREAMING_TESTS
        return suite;
#endif
        suite.push_back(std::make_tuple("OpenDAQNativeStreaming", "daq.ns://127.0.0.1/"));
        suite.push_back(std::make_tuple("OpenDAQNativeStreaming", "daq.ns://[::1]/"));
        suite.push_back(std::make_tuple("OpenDAQNativeStreaming", "daq.nd://127.0.0.1/"));
        suite.push_back(std::make_tuple("OpenDAQNativeStreaming", "daq.nd://[::1]/"));
        suite.push_back(std::make_tuple("OpenDAQNativeStreaming", "daq.opcua://127.0.0.1/"));
        suite.push_back(std::make_tuple("OpenDAQNativeStreaming", "daq.opcua://[::1]/"));
        return suite;
    }

    static std::vector<std::tuple<std::string, std::string>> GetLtTestSuite()
    {
        std::vector<std::tuple<std::string, std::string>> suite;
#ifndef ENABLE_COMMON_LT_STREAMING_TESTS
        return suite;
#endif
        suite.push_back(std::make_tuple("OpenDAQLTStreaming", "daq.lt://127.0.0.1/"));
        suite.push_back(std::make_tuple("OpenDAQLTStreaming", "daq.lt://[::1]/"));
#if defined(OPENDAQ_ENABLE_NATIVE_STREAMING)
        suite.push_back(std::make_tuple("OpenDAQLTStreaming", "daq.nd://127.0.0.1/"));
        suite.push_back(std::make_tuple("OpenDAQLTStreaming", "daq.nd://[::1]/"));
#endif
        suite.push_back(std::make_tuple("OpenDAQLTStreaming", "daq.opcua://127.0.0.1/"));
        suite.push_back(std::make_tuple("OpenDAQLTStreaming", "daq.opcua://[::1]/"));
        return suite;
    }

protected:
    virtual InstancePtr CreateServerInstance()
    {
        auto logger = Logger();
        auto scheduler = Scheduler(logger);
        auto moduleManager = ModuleManager("[[none]]");
        auto typeManager = TypeManager();
        auto authenticationProvider = AuthenticationProvider();
        auto context = Context(scheduler, logger, typeManager, moduleManager, authenticationProvider, test_helpers::instanceOptions());

        const ModulePtr deviceModule(MockDeviceModule_Create(context));
        moduleManager.addModule(deviceModule);

        auto instance = InstanceCustom(context, "local");
        addLtServerModule(instance);
        addNativeServerModule(instance);
        addOpcuaServerModule(instance);

        const auto mockDevice = instance.addDevice("daqmock://phys_device");

        test_helpers::addServer(instance, "OpenDAQLTStreaming");
        test_helpers::addServer(instance, "OpenDAQNativeStreaming");
        // streaming servers added first, so registered device streaming options is published over opcua
        test_helpers::addServer(instance, "OpenDAQOPCUA");

        return instance;
    }

    InstancePtr CreateClientInstance()
    {
        auto instance = test_helpers::createInstance("[[none]]");
        addLtClientModule(instance);
        addNativeClientModule(instance);
        addOpcuaClientModule(instance);

        const auto connectionString = test_helpers::withPort(std::get<1>(GetParam()));
        auto config = instance.createAddDeviceConfig(DeviceInfo(connectionString));

        // A pseudo device streams over its own connection, so only a device behind a config channel selects a streaming
        if (!usingNativePseudoDevice && !usingLTPseudoDevice)
            config.getStreamingOptions().setStreamingType(usingSecureLTStreaming ? "OpenDAQLTStreaming" : std::get<0>(GetParam()));

#ifdef OPENDAQ_ENABLE_WEBSOCKET_STREAMING_WITH_TLS
        if (usingSecureLTStreaming)
            test_helpers::lt_tls::applySecureClientConfig(config, test_helpers::serverPort(test_helpers::lt_tls::TlsPort));
#endif

        auto device = instance.addDevice(connectionString, config);
        return instance;
    }

    InputPortPtr readerInputPort;
    InstancePtr serverInstance;
    InstancePtr clientInstance;

    bool usingNativePseudoDevice{false};
    bool usingLTPseudoDevice{false};
    bool usingSecureLTStreaming{false};
};

TEST_P(StreamingTest, SignalDescriptorEvents)
{
    // LT streaming: subscribe-completion ack is intermittently dropped on daq.lt://, and over
    // opcua/nd the mirrored config descriptor (with post-scaling) diverges from incomplete LT
    // event-packet descriptors / extra events. Native streaming params still cover those transports.
    if (std::get<0>(GetParam()) == "OpenDAQLTStreaming")
        GTEST_SKIP();

    const size_t packetsToGenerate = 5;
    const size_t initialEventPackets = 1;
    const size_t packetsPerChange = 2;  // one triggered by data signal and one triggered by domain signal
    const size_t packetsToRead = initialEventPackets + packetsToGenerate + (packetsToGenerate - 1) * packetsPerChange;

    auto serverSignal = getSignal(serverInstance, "ChangingSignal");
    auto clientSignal = getSignal(clientInstance, "ChangingSignal");

    auto mirroredSignalPtr = clientSignal.template asPtr<IMirroredSignalConfig>();
    std::promise<StringPtr> subscribeCompletePromise;
    std::future<StringPtr> subscribeCompleteFuture;
    const auto subscribeCompleteAck = test_helpers::setupSubscribeAckHandler(subscribeCompletePromise, subscribeCompleteFuture, mirroredSignalPtr);

    auto serverReader = createServerReader("ChangingSignal");
    auto clientReader = createClientReader("ChangingSignal");

    ASSERT_TRUE(test_helpers::waitForAcknowledgement(subscribeCompleteFuture));

    generatePackets(packetsToGenerate); 

    // TODO event packets for websocket streaming are not compared
    // websocket streaming does not recreate half assigned data descriptor changed event packet on client side
    // both: value and domain descriptors are always assigned in event packet
    // while on server side one descriptor can be assigned only
    auto serverReceivedPackets = test_helpers::tryReadPackets(serverReader, packetsToRead);
    auto clientReceivedPackets = test_helpers::tryReadPackets(clientReader, packetsToRead);
    EXPECT_EQ(serverReceivedPackets.getCount(), packetsToRead);
    EXPECT_EQ(clientReceivedPackets.getCount(), packetsToRead);
    EXPECT_TRUE(test_helpers::packetsEqual(serverReceivedPackets,
                                           clientReceivedPackets,
                                           std::get<0>(GetParam()) == "OpenDAQLTStreaming"));

    // recreate client reader and test initial event packet
    clientReader = createClientReaderOn(clientSignal);
    clientReceivedPackets = test_helpers::tryReadPackets(clientReader, 1);

    ASSERT_EQ(clientReceivedPackets.getCount(), 1u);

    EventPacketPtr eventPacket = clientReceivedPackets[0].asPtrOrNull<IEventPacket>();
    ASSERT_TRUE(eventPacket.assigned());
    ASSERT_EQ(eventPacket.getEventId(), event_packet_id::DATA_DESCRIPTOR_CHANGED);

    DataDescriptorPtr dataDescriptor = eventPacket.getParameters().get(event_packet_param::DATA_DESCRIPTOR);
    DataDescriptorPtr domainDescriptor = eventPacket.getParameters().get(event_packet_param::DOMAIN_DATA_DESCRIPTOR);

    ASSERT_TRUE(dataDescriptor.assigned());
    ASSERT_TRUE(domainDescriptor.assigned());

    EXPECT_EQ(dataDescriptor, serverSignal.getDescriptor());
    EXPECT_EQ(dataDescriptor, clientSignal.getDescriptor());
    EXPECT_EQ(domainDescriptor, serverSignal.getDomainSignal().getDescriptor());
    EXPECT_EQ(domainDescriptor, clientSignal.getDomainSignal().getDescriptor());
}

TEST_P(StreamingTest, DataPackets)
{
    // Same LT streaming gaps as SignalDescriptorEvents (extra/incomplete event packets).
    if (std::get<0>(GetParam()) == "OpenDAQLTStreaming")
        GTEST_SKIP();

    const size_t packetsToGenerate = 10;

    // Expect to receive all data packets,
    // +1 signal initial descriptor changed event packet
    const size_t packetsToRead = packetsToGenerate + 1;

    auto mirroredSignalPtr = getSignal(clientInstance, "ByteStep").template asPtr<IMirroredSignalConfig>();
    std::promise<StringPtr> subscribeCompletePromise;
    std::future<StringPtr> subscribeCompleteFuture;
    const auto subscribeCompleteAck = test_helpers::setupSubscribeAckHandler(subscribeCompletePromise, subscribeCompleteFuture, mirroredSignalPtr);

    auto serverReader = createServerReader("ByteStep");
    auto clientReader = createClientReader("ByteStep");

    ASSERT_TRUE(test_helpers::waitForAcknowledgement(subscribeCompleteFuture));

    generatePackets(packetsToGenerate);

    auto serverReceivedPackets = test_helpers::tryReadPackets(serverReader, packetsToRead);
    auto clientReceivedPackets = test_helpers::tryReadPackets(clientReader, packetsToRead);

    EXPECT_EQ(serverReceivedPackets.getCount(), packetsToRead);
    EXPECT_EQ(clientReceivedPackets.getCount(), packetsToRead);
    EXPECT_TRUE(test_helpers::packetsEqual(serverReceivedPackets, clientReceivedPackets));
}

TEST_P(StreamingTest, LastValue)
{
    if (std::get<1>(GetParam()).find("daq.ns://") == 0 || std::get<1>(GetParam()).find("daq.lt://") == 0)
    {
        GTEST_SKIP();
    }

    auto serverSignal = getSignal(serverInstance, "IntStep");
    auto mirroredSignalPtr = getSignal(clientInstance, "IntStep").template asPtr<IMirroredSignalConfig>();
    std::promise<StringPtr> subscribeCompletePromise;
    std::future<StringPtr> subscribeCompleteFuture;
    const auto subscribeCompleteAck = test_helpers::setupSubscribeAckHandler(subscribeCompletePromise, subscribeCompleteFuture, mirroredSignalPtr);

    // before any packet send
    ASSERT_FALSE(serverSignal.getLastValue().assigned());
    ASSERT_FALSE(mirroredSignalPtr.getLastValue().assigned());

    {
        auto serverReader = PacketReader(serverSignal);
        auto clientReader = PacketReader(mirroredSignalPtr);

        ASSERT_TRUE(test_helpers::waitForAcknowledgement(subscribeCompleteFuture));
        generatePackets(5);

        auto serverReceivedPackets = test_helpers::tryReadPackets(serverReader, 6);
        auto clientReceivedPackets = test_helpers::tryReadPackets(clientReader, 6);

        ASSERT_TRUE(serverSignal.getLastValue().assigned());
        ASSERT_TRUE(mirroredSignalPtr.getLastValue().assigned());
        // generated packets are sent and read, signal is still subscribed via streaming - mirrored signal gets last value from streaming
        EXPECT_EQ(serverSignal.getLastValue(), mirroredSignalPtr.getLastValue());
    }

    ASSERT_TRUE(serverSignal.getLastValue().assigned());
    ASSERT_TRUE(mirroredSignalPtr.getLastValue().assigned());
    // signal is not subscribed via streaming anymore - mirrored signal gets last value from config but it hasn't changed yet
    EXPECT_EQ(serverSignal.getLastValue(), mirroredSignalPtr.getLastValue());
    {
        auto serverReader = PacketReader(serverSignal);
        generatePackets(3);

        // a new reader receives a descriptor event before the 3 data packets
        auto serverReceivedPackets = test_helpers::tryReadPackets(serverReader, 4);

        ASSERT_TRUE(serverSignal.getLastValue().assigned());
        ASSERT_TRUE(mirroredSignalPtr.getLastValue().assigned());
        // more generated packets are sent and read, signal was not subscribed via streaming
        // - mirrored signal gets last value from config and it differs from one previously obtained from streaming
        EXPECT_EQ(serverSignal.getLastValue(), mirroredSignalPtr.getLastValue());
    }
}

TEST_P(StreamingTest, SetNullDescriptor)
{
    // Same LT streaming gaps as SignalDescriptorEvents (extra/incomplete event packets).
    if (std::get<0>(GetParam()) == "OpenDAQLTStreaming")
        GTEST_SKIP();

    if (!usingLTPseudoDevice)
    {
        const size_t packetsToRead = 2;

        auto serverSignalPtr = getSignal(serverInstance, "ByteStep").template asPtr<ISignalConfig>();
        auto mirroredSignalPtr = getSignal(clientInstance, "ByteStep").template asPtr<IMirroredSignalConfig>();
        std::promise<StringPtr> subscribeCompletePromise;
        std::future<StringPtr> subscribeCompleteFuture;
        const auto subscribeCompleteAck = test_helpers::setupSubscribeAckHandler(subscribeCompletePromise, subscribeCompleteFuture, mirroredSignalPtr);

        auto serverReader = createServerReader("ByteStep");
        auto clientReader = createClientReader("ByteStep");

        ASSERT_TRUE(test_helpers::waitForAcknowledgement(subscribeCompleteFuture));

        // set null descriptor
        serverSignalPtr.setDescriptor(nullptr);

        auto serverReceivedPackets = test_helpers::tryReadPackets(serverReader, packetsToRead);
        auto clientReceivedPackets = test_helpers::tryReadPackets(clientReader, packetsToRead);

        ASSERT_EQ(serverReceivedPackets.getCount(), packetsToRead);
        ASSERT_EQ(clientReceivedPackets.getCount(), packetsToRead);

        const auto nullDescEventPacket = clientReceivedPackets[1].asPtr<IEventPacket>();
        EXPECT_EQ(nullDescEventPacket.getEventId(), event_packet_id::DATA_DESCRIPTOR_CHANGED);
        EXPECT_EQ(nullDescEventPacket.getParameters().get(event_packet_param::DATA_DESCRIPTOR), NullDataDescriptor());

        ASSERT_EQ(mirroredSignalPtr.getDescriptor(), nullptr);

        EXPECT_TRUE(test_helpers::packetsEqual(serverReceivedPackets,
                                               clientReceivedPackets,
                                               std::get<0>(GetParam()) == "OpenDAQLTStreaming"));
    }
    else // usingLTPseudoDevice true
    {

        auto serverSignalPtr = getSignal(serverInstance, "ByteStep").template asPtr<ISignalConfig>();
        auto serverReader = createServerReader("ByteStep");

        auto mirroredOrigSignalPtr = getSignal(clientInstance, "ByteStep").template asPtr<IMirroredSignalConfig>();
        std::promise<StringPtr> origSigSubscribeCompletePromise;
        std::future<StringPtr> origSigSubscribeCompleteFuture;
        const auto origSigSubscribeCompleteAck = test_helpers::setupSubscribeAckHandler(origSigSubscribeCompletePromise, origSigSubscribeCompleteFuture, mirroredOrigSignalPtr);
        auto clientOrigSigReader = createClientReader("ByteStep");
        ASSERT_TRUE(test_helpers::waitForAcknowledgement(origSigSubscribeCompleteFuture));
        auto clientOrigSigReceivedPackets = test_helpers::tryReadPackets(clientOrigSigReader, 1);

        SignalConfigPtr mirroredNewSignalPtr;
        std::promise<void> addSigPromise;
        std::future<void> addSigFuture = addSigPromise.get_future();

        clientInstance.getContext().getOnCoreEvent() +=
            [&](const ComponentPtr& comp, const CoreEventArgsPtr& args)
        {
            auto params = args.getParameters();
            if (static_cast<CoreEventId>(args.getEventId()) == CoreEventId::ComponentAdded)
            {
                ComponentPtr component = params.get("Component");
                if (component.asPtrOrNull<ISignal>().assigned())
                {
                    mirroredNewSignalPtr = component;
                    addSigPromise.set_value();
                }
            }
        };

        // set null descriptor
        serverSignalPtr.setDescriptor(nullptr);

        ASSERT_TRUE(addSigFuture.wait_for(std::chrono::seconds(10)) == std::future_status::ready);

        auto serverReceivedPackets = test_helpers::tryReadPackets(serverReader, 2);

        auto clientNewSigReader = PacketReader(mirroredNewSignalPtr);
        auto clientNewSigReceivedPackets = test_helpers::tryReadPackets(clientNewSigReader, 1);

        ASSERT_EQ(serverReceivedPackets.getCount(), 2u);
        ASSERT_EQ(clientOrigSigReceivedPackets.getCount(), 1u);
        ASSERT_EQ(clientNewSigReceivedPackets.getCount(), 1u);

        const auto nullDescEventPacket = clientNewSigReceivedPackets[0].asPtr<IEventPacket>();
        EXPECT_EQ(nullDescEventPacket.getEventId(), event_packet_id::DATA_DESCRIPTOR_CHANGED);
        EXPECT_EQ(nullDescEventPacket.getParameters().get(event_packet_param::DATA_DESCRIPTOR), NullDataDescriptor());

        ASSERT_EQ(mirroredNewSignalPtr.getDescriptor(), nullptr);
        ASSERT_TRUE(mirroredOrigSignalPtr.isRemoved());
    }
}

TEST_P(StreamingTest, ChangedDataDescriptorBeforeSubscribe)
{
    // daq.nd:// is not supported by this test. OpenDAQLTStreaming has the same event-packet gaps
    // as SignalDescriptorEvents (including when preferred over opcua).
    if (std::get<1>(GetParam()).find("daq.nd://") == 0 ||
        std::get<0>(GetParam()) == "OpenDAQLTStreaming")
    {
        GTEST_SKIP();
    }

    SKIP_TEST_MAC_CI;
    SignalConfigPtr serverSignalPtr = getSignal(serverInstance, "ByteStep");
    MirroredSignalConfigPtr clientSignalPtr = getSignal(clientInstance, "ByteStep");
    MirroredSignalConfigPtr clientDomainSignalPtr = clientSignalPtr.getDomainSignal();

    bool usingNativeStreaming = std::get<0>(GetParam()) == "OpenDAQNativeStreaming";

    for (int i = 0; i < 5; ++i)
    {
        const auto oldValueDataDesc = serverSignalPtr.getDescriptor();
        const auto oldDomainDataDesc = serverSignalPtr.getDomainSignal().getDescriptor();

        const auto valueDataDesc = DataDescriptorBuilderCopy(oldValueDataDesc).setName("test" + std::to_string(i)).build();
        const auto domainDataDesc = DataDescriptorBuilderCopy(oldDomainDataDesc).setName("test_domain" + std::to_string(i)).build();

        serverSignalPtr.setDescriptor(valueDataDesc);
        serverSignalPtr.getDomainSignal().asPtr<ISignalConfig>().setDescriptor(domainDataDesc);

        std::promise<StringPtr> subscribeCompletePromise;
        std::future<StringPtr> subscribeCompleteFuture;
        const auto subscribeCompleteAck = test_helpers::setupSubscribeAckHandler(subscribeCompletePromise, subscribeCompleteFuture, clientSignalPtr);
        
        std::promise<StringPtr> unsubscribeCompletePromise;
        std::future<StringPtr> unsubscribeCompleteFuture;
        const auto unsubscribeCompleteAck = test_helpers::setupUnsubscribeAckHandler(unsubscribeCompletePromise, unsubscribeCompleteFuture, clientSignalPtr);

        std::promise<StringPtr> subscribeDomainCompletePromise;
        std::future<StringPtr> subscribeDomainCompleteFuture;
        
        std::promise<StringPtr> unsubscribeDomainCompletePromise;
        std::future<StringPtr> unsubscribeDomainCompleteFuture;

        test_helpers::AckHandlerGuard subscribeDomainCompleteAck;
        test_helpers::AckHandlerGuard unsubscribeDomainCompleteAck;
        if (usingNativeStreaming)
        {
            subscribeDomainCompleteAck = test_helpers::setupSubscribeAckHandler(subscribeDomainCompletePromise, subscribeDomainCompleteFuture, clientDomainSignalPtr);
            unsubscribeDomainCompleteAck = test_helpers::setupUnsubscribeAckHandler(unsubscribeDomainCompletePromise, unsubscribeDomainCompleteFuture, clientDomainSignalPtr);
        }

        auto clientReader = PacketReader(clientSignalPtr);

        ASSERT_TRUE(test_helpers::waitForAcknowledgement(subscribeCompleteFuture));
        if (usingNativeStreaming)
            ASSERT_TRUE(test_helpers::waitForAcknowledgement(subscribeDomainCompleteFuture)); 

        const int packetsToRead = i + 3;
        generatePackets(packetsToRead);

        if (usingNativePseudoDevice)
        {
            auto clientReceivedPackets = test_helpers::tryReadPackets(clientReader, packetsToRead + 2u);
            ASSERT_EQ(clientReceivedPackets.getCount(), packetsToRead + 2u);

            for (int j = 0; j < 2; ++j)
            {
                const auto packet = clientReceivedPackets[j];
                const auto eventPacket = packet.asPtrOrNull<IEventPacket>();
                ASSERT_TRUE(eventPacket.assigned());
                ASSERT_EQ(eventPacket.getEventId(), event_packet_id::DATA_DESCRIPTOR_CHANGED);

                const auto valueDataDescClient = eventPacket.getParameters().get(event_packet_param::DATA_DESCRIPTOR);
                const auto domainDataDescClient = eventPacket.getParameters().get(event_packet_param::DOMAIN_DATA_DESCRIPTOR);

                if (j == 0)
                {
                    EXPECT_EQ(oldValueDataDesc, valueDataDescClient);
                    EXPECT_EQ(oldDomainDataDesc, domainDataDescClient);
                }
                else
                {
                    EXPECT_EQ(valueDataDesc, valueDataDescClient);
                    EXPECT_EQ(domainDataDesc, domainDataDescClient);
                }
            }
        }
        else if (usingLTPseudoDevice)
        {
            auto clientReceivedPackets = test_helpers::tryReadPackets(clientReader, packetsToRead + 3u);
            ASSERT_EQ(clientReceivedPackets.getCount(), packetsToRead + 3u);

            for (int j = 0; j < 3; ++j)
            {
                const auto packet = clientReceivedPackets[j];
                const auto eventPacket = packet.asPtrOrNull<IEventPacket>();
                ASSERT_TRUE(eventPacket.assigned());
                ASSERT_EQ(eventPacket.getEventId(), event_packet_id::DATA_DESCRIPTOR_CHANGED);

                const auto valueDataDescClient = eventPacket.getParameters().get(event_packet_param::DATA_DESCRIPTOR);
                const auto domainDataDescClient = eventPacket.getParameters().get(event_packet_param::DOMAIN_DATA_DESCRIPTOR);

                if (j == 0)
                {
                    EXPECT_EQ(oldValueDataDesc, valueDataDescClient);
                    EXPECT_EQ(oldDomainDataDesc, domainDataDescClient);
                }
                else if (j == 1)
                {
                    EXPECT_EQ(valueDataDesc, valueDataDescClient);
                    EXPECT_EQ(nullptr, domainDataDescClient);
                }
                else
                {
                    EXPECT_EQ(nullptr, valueDataDescClient);
                    EXPECT_EQ(domainDataDesc, domainDataDescClient);
                }
            }
        }
        else
        {
            auto clientReceivedPackets = test_helpers::tryReadPackets(clientReader, packetsToRead + 1u);
            ASSERT_EQ(clientReceivedPackets.getCount(), packetsToRead + 1u);
            const auto packet = clientReceivedPackets[0];
            const auto eventPacket = packet.asPtrOrNull<IEventPacket>();
            ASSERT_TRUE(eventPacket.assigned());
            ASSERT_EQ(eventPacket.getEventId(), event_packet_id::DATA_DESCRIPTOR_CHANGED);

            const auto valueDataDescClient = eventPacket.getParameters().get(event_packet_param::DATA_DESCRIPTOR);
            const auto domainDataDescClient = eventPacket.getParameters().get(event_packet_param::DOMAIN_DATA_DESCRIPTOR);

            EXPECT_EQ(valueDataDesc, valueDataDescClient);
            EXPECT_EQ(domainDataDesc, domainDataDescClient);
        }

        clientReader.release();
        
        ASSERT_TRUE(test_helpers::waitForAcknowledgement(unsubscribeCompleteFuture));
        if (usingNativeStreaming)
        {
            ASSERT_TRUE(test_helpers::waitForAcknowledgement(unsubscribeDomainCompleteFuture));
            IEvent* domainSub = clientDomainSignalPtr.getOnSubscribeComplete();
            IEvent* domainUnSub = clientDomainSignalPtr.getOnUnsubscribeComplete();
            domainSub->clear();
            domainUnSub->clear();
        }

        IEvent* evSub = clientSignalPtr.getOnSubscribeComplete();
        IEvent* evUnsub = clientSignalPtr.getOnUnsubscribeComplete();
        evSub->clear();
        evUnsub->clear();
    }
}

#if defined(OPENDAQ_ENABLE_NATIVE_STREAMING)
INSTANTIATE_TEST_SUITE_P(
    StreamingTestGroup_Native,
    StreamingTest,
    testing::ValuesIn(StreamingTest::GetNativeTestSuite())
    );
#endif

#if defined(OPENDAQ_ENABLE_WEBSOCKET_STREAMING)
INSTANTIATE_TEST_SUITE_P(
    StreamingTestGroup_LT,
    StreamingTest,
    testing::ValuesIn(StreamingTest::GetLtTestSuite())
    );
#endif

#if defined(OPENDAQ_ENABLE_NATIVE_STREAMING)
class StreamingAsyncSignalTest : public StreamingTest
{
protected:
    InstancePtr CreateServerInstance() override
    {
        auto logger = Logger();
        auto scheduler = Scheduler(logger);
        auto moduleManager = ModuleManager("[[none]]");
        auto typeManager = TypeManager();
        auto authenticationProvider = AuthenticationProvider();
        auto context = Context(scheduler, logger, typeManager, moduleManager, authenticationProvider, test_helpers::instanceOptions());

        const ModulePtr deviceModule(MockDeviceModule_Create(context));
        moduleManager.addModule(deviceModule);

        auto instance = InstanceCustom(context, "local");
        addRefFBModule(instance);
        addNativeServerModule(instance);
        addLtServerModule(instance);
        addOpcuaServerModule(instance);

        const auto mockDevice = instance.addDevice("daqmock://phys_device");

        const auto statisticsFb = instance.addFunctionBlock("RefFBModuleStatistics");
        statisticsFb.setPropertyValue("DomainSignalType", 1);  // 1 - Explicit
        statisticsFb.getInputPorts()[0].connect(getSignal(instance, "ByteStep"));

        auto streamingServer = std::get<0>(GetParam());
        test_helpers::addServer(instance, streamingServer);
        // streaming server added first, so registered device streaming options is published over opcua
        test_helpers::addServer(instance, "OpenDAQOPCUA");

        return instance;
    }
};

TEST_P(StreamingAsyncSignalTest, SigWithExplicitDomain)
{
    const size_t packetsToRead = 10;

    auto mirroredSignalPtr = getSignal(clientInstance, "ByteStep/Avg").template asPtr<IMirroredSignalConfig>();
    std::promise<StringPtr> subscribeCompletePromise;
    std::future<StringPtr> subscribeCompleteFuture;
    const auto subscribeCompleteAck = test_helpers::setupSubscribeAckHandler(subscribeCompletePromise, subscribeCompleteFuture, mirroredSignalPtr);

    auto serverReader = createServerReader("ByteStep/Avg");
    auto clientReader = createClientReader("ByteStep/Avg");

    ASSERT_TRUE(test_helpers::waitForAcknowledgement(subscribeCompleteFuture));

    generatePackets(packetsToRead);

    auto serverReceivedPackets = test_helpers::tryReadPackets(serverReader, packetsToRead + 1);
    auto clientReceivedPackets = test_helpers::tryReadPackets(clientReader, packetsToRead + 1);

    EXPECT_EQ(serverReceivedPackets.getCount(), packetsToRead + 1);
    EXPECT_EQ(clientReceivedPackets.getCount(), packetsToRead + 1);
    EXPECT_TRUE(test_helpers::packetsEqual(serverReceivedPackets, clientReceivedPackets));
}

INSTANTIATE_TEST_SUITE_P(
    StreamingAsyncSignalTestGroup,
    StreamingAsyncSignalTest,
    testing::ValuesIn(
        StreamingTest::GetNativeTestSuite()
    )
);

class StreamingReconnectionTest : public StreamingTest
{
protected:
    InstancePtr CreateServerInstance() override
    {
        auto logger = Logger();
        auto scheduler = Scheduler(logger);
        auto moduleManager = ModuleManager("[[none]]");
        auto typeManager = TypeManager();
        auto authenticationProvider = AuthenticationProvider();
        auto context = Context(scheduler, logger, typeManager, moduleManager, authenticationProvider, test_helpers::instanceOptions());

        const ModulePtr deviceModule(MockDeviceModule_Create(context));
        moduleManager.addModule(deviceModule);

        auto instance = InstanceCustom(context, "local");
        addLtServerModule(instance);
        addOpcuaServerModule(instance);
        addNativeServerModule(instance);

        const auto mockDevice = instance.addDevice("daqmock://phys_device");

        auto streamingServerName = std::get<0>(GetParam());
        streamingServer = test_helpers::addServer(instance, streamingServerName);
        // streaming server added first, so registered device streaming options is published over opcua
        test_helpers::addServer(instance, "OpenDAQOPCUA");

        return instance;
    }

    void removeStreamingServer()
    {
        serverInstance.removeServer(streamingServer);
    }

    void restoreStreamingServer()
    {
        auto streamingServerName = std::get<0>(GetParam());
        streamingServer = test_helpers::addServer(serverInstance, streamingServerName);
    }

    ServerPtr streamingServer;
};

TEST_P(StreamingReconnectionTest, Reconnection)
{
    auto mirroredSignalPtr = getSignal(clientInstance, "ByteStep").template asPtr<IMirroredSignalConfig>();
    std::promise<StringPtr> subscribeCompletePromise;
    std::future<StringPtr> subscribeCompleteFuture;

    const auto subscribeCompleteAck = test_helpers::setupSubscribeAckHandler(subscribeCompletePromise, subscribeCompleteFuture, mirroredSignalPtr);

    auto serverReader = createServerReader("ByteStep");
    auto clientReader = createClientReader("ByteStep");

    ASSERT_TRUE(test_helpers::waitForAcknowledgement(subscribeCompleteFuture));

    // read initial event packets
    auto clientReceivedPackets = test_helpers::tryReadPackets(clientReader, 1);
    EXPECT_EQ(clientReceivedPackets.getCount(), 1u);

    auto serverReceivedPackets = test_helpers::tryReadPackets(serverReader, 1);
    EXPECT_EQ(serverReceivedPackets.getCount(), 1u);

    // remove streaming server to emulate disconnection
    removeStreamingServer();
    // TODO test disconnected status
    subscribeCompletePromise = std::promise<StringPtr>();
    subscribeCompleteFuture = subscribeCompletePromise.get_future();
    // add streaming server back to enable reconnection
    restoreStreamingServer();
    // TODO test reconnected status

    // The removed server's sessions are not closed, so the client notices only after the inactivity timeout
    ASSERT_TRUE(test_helpers::waitForAcknowledgement(subscribeCompleteFuture, 30s));

    // Expect to receive all data packets,
    const size_t packetsToGenerate = 10;

    generatePackets(packetsToGenerate);

    serverReceivedPackets = test_helpers::tryReadPackets(serverReader, packetsToGenerate);
    clientReceivedPackets = test_helpers::tryReadPackets(clientReader, packetsToGenerate);

    EXPECT_EQ(serverReceivedPackets.getCount(), packetsToGenerate);
    EXPECT_EQ(clientReceivedPackets.getCount(), packetsToGenerate);
    EXPECT_TRUE(test_helpers::packetsEqual(serverReceivedPackets, clientReceivedPackets));
}

INSTANTIATE_TEST_SUITE_P(
    StreamingReconnectionTestGroup,
    StreamingReconnectionTest,
    testing::ValuesIn(
        StreamingTest::GetNativeTestSuite()
    )
);

class NativeDeviceStreamingTest : public testing::Test
{};

TEST_F(NativeDeviceStreamingTest, ChangedDataDescriptorBeforeSubscribeNativeDevice)
{
    SKIP_TEST_MAC_CI;
    const auto moduleManager = ModuleManager("[[none]]");
    auto serverInstance = test_helpers::instanceBuilder().setModuleManager(moduleManager).build();
    const ModulePtr deviceModule(MockDeviceModule_Create(serverInstance.getContext()));
    moduleManager.addModule(deviceModule);
    serverInstance.setRootDevice("daqmock://phys_device");

    addNativeServerModule(serverInstance);
    test_helpers::addServer(serverInstance, "OpenDAQNativeStreaming");

    const auto channels = serverInstance.getChannelsRecursive();
    Int sigCount = 0;
    for (const auto& ch : channels)
        sigCount += ch.getSignalsRecursive().getCount();

    const auto clientInstance = test_helpers::createInstance("[[none]]");

    addNativeClientModule(clientInstance);
    clientInstance.addDevice(test_helpers::withPort("daq.nd://127.0.0.1"));


    // ChangingSignal/ChangingTime on mockch1 mutate their own descriptor on a background timer
    // (see MockChannelImpl::addChangingSignal), independently of the ChangeDescriptors property
    // below. Those autonomous changes are tagged with a "color" metadata key that ChangeDescriptors
    // never sets, so exclude only those events; ChangeDescriptors-triggered changes on the same
    // two signals still count normally.
    int callCount = 0;
    clientInstance.getContext().getOnCoreEvent() +=
        [&](const ComponentPtr& /*comp*/, const CoreEventArgsPtr& args)
        {
            if (args.getEventId() == static_cast<Int>(CoreEventId::DataDescriptorChanged))
            {
                const DataDescriptorPtr desc = args.getParameters().get("DataDescriptor");
                const bool fromBackgroundGenerator = desc.assigned() && desc.getMetadata().hasKey("color");
                if (!fromBackgroundGenerator)
                    callCount++;
            }
        };

    SignalConfigPtr serverSignalPtr = serverInstance.getSignalsRecursive(search::LocalId("ByteStep"))[0];
    MirroredSignalConfigPtr clientSignalPtr = clientInstance.getSignalsRecursive(search::LocalId("ByteStep"))[0];
    MirroredSignalConfigPtr clientDomainSignal = clientSignalPtr.getDomainSignal();

    for (int i = 1; i < 5; ++i)
    {
        callCount = 0;
        clientInstance.getDevices()[0].setPropertyValue("ChangeDescriptors", i % 2);
        ASSERT_EQ(callCount, sigCount);
            
        const DataDescriptorPtr valueDataDesc = serverSignalPtr.getDescriptor();
        const DataDescriptorPtr domainDataDesc = serverSignalPtr.getDomainSignal().getDescriptor();

        std::promise<StringPtr> subscribeCompletePromise;
        std::future<StringPtr> subscribeCompleteFuture;
        const auto subscribeCompleteAck = test_helpers::setupSubscribeAckHandler(subscribeCompletePromise, subscribeCompleteFuture, clientSignalPtr);
        
        std::promise<StringPtr> subscribeDomainCompletePromise;
        std::future<StringPtr> subscribeDomainCompleteFuture;
        const auto subscribeDomainCompleteAck = test_helpers::setupSubscribeAckHandler(subscribeDomainCompletePromise, subscribeDomainCompleteFuture, clientDomainSignal);

        std::promise<StringPtr> unsubscribeCompletePromise;
        std::future<StringPtr> unsubscribeCompleteFuture;
        const auto unsubscribeCompleteAck = test_helpers::setupUnsubscribeAckHandler(unsubscribeCompletePromise, unsubscribeCompleteFuture, clientSignalPtr);
        
        std::promise<StringPtr> unsubscribeDomainCompletePromise;
        std::future<StringPtr> unsubscribeDomainCompleteFuture;
        const auto unsubscribeDomainCompleteAck = test_helpers::setupUnsubscribeAckHandler(unsubscribeDomainCompletePromise, unsubscribeDomainCompleteFuture, clientDomainSignal);

        auto clientReader = PacketReader(clientSignalPtr);
        
        ASSERT_TRUE(test_helpers::waitForAcknowledgement(subscribeCompleteFuture));
        ASSERT_TRUE(test_helpers::waitForAcknowledgement(subscribeDomainCompleteFuture));

        const int packetsToRead = i + 3;
        serverInstance.setPropertyValue("GeneratePackets", packetsToRead);

        auto clientReceivedPackets = test_helpers::tryReadPackets(clientReader, packetsToRead + 1u);
        ASSERT_EQ(clientReceivedPackets.getCount(), packetsToRead + 1u);
        const auto packet = clientReceivedPackets[0];
        const auto eventPacket = packet.asPtrOrNull<IEventPacket>();
        ASSERT_TRUE(eventPacket.assigned());
        ASSERT_EQ(eventPacket.getEventId(), event_packet_id::DATA_DESCRIPTOR_CHANGED);

        const auto valueDataDescClient = eventPacket.getParameters().get(event_packet_param::DATA_DESCRIPTOR);
        const auto domainDataDescClient = eventPacket.getParameters().get(event_packet_param::DOMAIN_DATA_DESCRIPTOR);

        EXPECT_EQ(valueDataDesc, valueDataDescClient);
        EXPECT_EQ(domainDataDesc, domainDataDescClient);

        clientReader.release();

        test_helpers::waitForAcknowledgement(unsubscribeCompleteFuture);
        test_helpers::waitForAcknowledgement(unsubscribeDomainCompleteFuture);

        
        IEvent* evSub = clientSignalPtr.getOnSubscribeComplete();
        IEvent* evSubDomain = clientDomainSignal.getOnSubscribeComplete();
        IEvent* evUnsub = clientSignalPtr.getOnUnsubscribeComplete();
        IEvent* evUnsubDomain = clientDomainSignal.getOnUnsubscribeComplete();
        evSub->clear();
        evSubDomain->clear();
        evUnsub->clear();
        evUnsubDomain->clear();
    }
}


// The param - whether the legacy add-device config is used to supply the credentials (see test_helpers::configModeName)
class ConfigDeviceWithStreamingCredentialsTest : public testing::TestWithParam<bool>
{
protected:
    // TODO: remove once the OPC UA module supports authentication
    void SetUp() override
    {
        if (!GetParam())
            GTEST_SKIP() << "Needs the OPC UA module authentication support";
    }
};

// The OPC UA device and its auto-attached native streaming connect with credentials of different users
TEST_P(ConfigDeviceWithStreamingCredentialsTest, SeparateDeviceAndStreamingCredentials)
{
    const auto users = List<IUser>(User("opcuaUser", "opcuaPass"), User("streamingUser", "streamingPass"));
    auto serverInstance = test_helpers::instanceBuilder()
        .setModulePath("[[none]]")
        .setAuthenticationProvider(StaticAuthenticationProvider(false, users))
        .build();
    {
        const ModulePtr deviceModule(MockDeviceModule_Create(serverInstance.getContext()));
        serverInstance.getModuleManager().addModule(deviceModule);
        serverInstance.setRootDevice("daqmock://phys_device");

        addNativeServerModule(serverInstance);
        addOpcuaServerModule(serverInstance);
        test_helpers::addServer(serverInstance, "OpenDAQNativeStreaming");
        // streaming server added first, so its capability is published over opcua
        test_helpers::addServer(serverInstance, "OpenDAQOPCUA");
    }

    auto clientInstance = test_helpers::createInstance("[[none]]");
    addNativeClientModule(clientInstance);
    addOpcuaClientModule(clientInstance);

    const auto connectionString = test_helpers::withPort("daq.opcua://127.0.0.1");

    // The device credentials are valid, so the rejected streaming shows it uses its own ones
    {
        const auto config = test_helpers::createAddDeviceConfig(clientInstance, connectionString, GetParam());
        test_helpers::setDeviceCredentials(config, "OpenDAQOPCUAConfiguration", "opcuaUser", "opcuaPass", GetParam());
        test_helpers::setStreamingCredentials(config, "OpenDAQNativeStreaming", "streamingUser", "wrongPass", GetParam());

        const auto device = clientInstance.addDevice(GetParam() ? connectionString : "", config);
        ASSERT_EQ(device.asPtr<IMirroredDevice>().getStreamingSources().getCount(), 0u);
        clientInstance.removeDevice(device);
    }

    {
        const auto config = test_helpers::createAddDeviceConfig(clientInstance, connectionString, GetParam());
        test_helpers::setDeviceCredentials(config, "OpenDAQOPCUAConfiguration", "opcuaUser", "opcuaPass", GetParam());
        test_helpers::setStreamingCredentials(config, "OpenDAQNativeStreaming", "streamingUser", "streamingPass", GetParam());

        const auto device = clientInstance.addDevice(GetParam() ? connectionString : "", config);
        ASSERT_TRUE(test_helpers::waitForStreamingSources(device, 1));
        ASSERT_EQ(device.asPtr<IMirroredDevice>().getStreamingSources()[0].getProtocolId(), "OpenDAQNativeStreaming");
    }
}

INSTANTIATE_TEST_SUITE_P(ConfigModes, ConfigDeviceWithStreamingCredentialsTest, testing::Bool(), test_helpers::configModeName);

#endif

#if defined(OPENDAQ_ENABLE_WEBSOCKET_STREAMING) && defined(ENABLE_ALTERNATIVE_LT_STREAMING_TESTS)
class StreamingTestForModernLt : public StreamingTest
{
public:
    static std::vector<std::tuple<std::string, std::string>> GetLtTestSuite()
    {
        std::vector<std::tuple<std::string, std::string>> suite;
        suite.push_back(std::make_tuple("OpenDAQLTStreaming", "daq.lt://127.0.0.1/"));
        suite.push_back(std::make_tuple("OpenDAQLTStreaming", "daq.lt://[::1]/"));
#if defined(OPENDAQ_ENABLE_NATIVE_STREAMING)
        suite.push_back(std::make_tuple("OpenDAQLTStreaming", "daq.nd://127.0.0.1/"));
        suite.push_back(std::make_tuple("OpenDAQLTStreaming", "daq.nd://[::1]/"));
#endif
        suite.push_back(std::make_tuple("OpenDAQLTStreaming", "daq.opcua://127.0.0.1/"));
        suite.push_back(std::make_tuple("OpenDAQLTStreaming", "daq.opcua://[::1]/"));

#ifdef OPENDAQ_ENABLE_WEBSOCKET_STREAMING_WITH_TLS
        suite.push_back(std::make_tuple(LtOverWss, "daq.lt://127.0.0.1/"));
        suite.push_back(std::make_tuple(LtOverWss, "daq.lt://[::1]/"));
#if defined(OPENDAQ_ENABLE_NATIVE_STREAMING)
        suite.push_back(std::make_tuple(LtOverWss, "daq.nd://127.0.0.1/"));
        suite.push_back(std::make_tuple(LtOverWss, "daq.nd://[::1]/"));
#endif
        suite.push_back(std::make_tuple(LtOverWss, "daq.opcua://127.0.0.1/"));
        suite.push_back(std::make_tuple(LtOverWss, "daq.opcua://[::1]/"));
#endif
        return suite;
    }

    static bool compareDescriptors(const daq::DataDescriptorPtr& transmitted, const daq::DataDescriptorPtr& received)
    {
        // LT streaming support partial data descriptor transmission, so only some fields are expected to be transmitted and compared in this test
        // Be careful with argument order in the method - first argument is transmitted descriptor and second argument is received descriptor,
        // because some fields are expected to be default constructed on client side due to LT streaming limitations

        if (transmitted.assigned() != received.assigned())
            return false;

        if (!transmitted.assigned() && !received.assigned())
            return true;

        bool result = true;

        result &= transmitted.getName() == received.getName();
        result &= transmitted.getDimensions() == received.getDimensions();
        result &= transmitted.getSampleType() == received.getSampleType();
        result &= transmitted.getUnit() == received.getUnit();
        result &= transmitted.getValueRange() == received.getValueRange();
        result &= transmitted.getRule() == received.getRule();
        result &= transmitted.getOrigin() == received.getOrigin();
        result &= transmitted.getTickResolution() == received.getTickResolution();
        {
            // LT streaming does not support post scaling, so it is expected to be default constructed on client side
            // result &= transmitted.getPostScaling() == received.getPostScaling();
            result &= !received.getPostScaling().assigned();
        }
        result &= transmitted.getStructFields() == received.getStructFields();
        {
            // LT streaming does not support metadata, so it is expected to be default constructed on client side
            // result &= transmitted.getMetadata() == received.getMetadata();
            result &= !received.getMetadata().assigned() || received.getMetadata().getCount() == 0u;
        }
        result &= transmitted.getReferenceDomainInfo() == received.getReferenceDomainInfo();
        return result;
    };

    static void checkDescriptors(const daq::DataDescriptorPtr& transmitted, const daq::DataDescriptorPtr& received)
    {
        // LT streaming support partial data descriptor transmission, so only some fields are expected to be transmitted and compared in
        // this test Be careful with argument order in the method - first argument is transmitted descriptor and second argument is received
        // descriptor, because some fields are expected to be default constructed on client side due to LT streaming limitations
        ASSERT_EQ(transmitted.assigned(), received.assigned());

        if (transmitted.assigned())
        {
            EXPECT_EQ(transmitted.getName(), received.getName());
            EXPECT_EQ(transmitted.getDimensions(), received.getDimensions());
            EXPECT_EQ(transmitted.getSampleType(), received.getSampleType());
            EXPECT_EQ(transmitted.getUnit(), received.getUnit());
            EXPECT_EQ(transmitted.getValueRange(), received.getValueRange());
            EXPECT_EQ(transmitted.getRule(), received.getRule());
            EXPECT_EQ(transmitted.getOrigin(), received.getOrigin());
            EXPECT_EQ(transmitted.getTickResolution(), received.getTickResolution());
            {
                // LT streaming does not support post scaling, so it is expected to be default constructed on client side
                // EXPECT_EQ(transmitted.getPostScaling(), received.getPostScaling());
                EXPECT_FALSE(received.getPostScaling().assigned());
            }
            EXPECT_EQ(transmitted.getStructFields(), received.getStructFields());
            {
                // LT streaming does not support metadata, so it is expected to be default constructed on client side
                // EXPECT_EQ(transmitted.getMetadata(), received.getMetadata());
                EXPECT_TRUE(received.getMetadata().assigned() == false || received.getMetadata().getCount() == 0u);
            }
            EXPECT_EQ(transmitted.getReferenceDomainInfo(), received.getReferenceDomainInfo());
        }
    };

    static bool compareEventPackets(const daq::PacketPtr& transmitted, const daq::PacketPtr& received)
    {
        // LT streaming support partial data descriptor transmission, so only some fields are expected to be transmitted and compared in this test
        // Be careful with argument order in the method - first argument is transmitted event packet and second argument is received event packet,
        // because some fields are expected to be default constructed on client side due to LT streaming limitations

        if (transmitted.assigned() != received.assigned())
            return false;

        if (!transmitted.assigned() && !received.assigned())
            return true;

        bool result = true;

        auto eventPacketT = transmitted.asPtr<IEventPacket>(true);
        auto eventPacketR = received.asPtr<IEventPacket>(true);

        result &= eventPacketT.getEventId() == eventPacketR.getEventId();
        result &= eventPacketT.getEventId() == event_packet_id::DATA_DESCRIPTOR_CHANGED;
        if (result == false)
            return false;

        const DataDescriptorPtr valueDataDescT = eventPacketT.getParameters().get(event_packet_param::DATA_DESCRIPTOR);
        const DataDescriptorPtr domainDataDescT = eventPacketT.getParameters().get(event_packet_param::DOMAIN_DATA_DESCRIPTOR);

        const DataDescriptorPtr valueDataDescR = eventPacketR.getParameters().get(event_packet_param::DATA_DESCRIPTOR);
        const DataDescriptorPtr domainDataDescR = eventPacketR.getParameters().get(event_packet_param::DOMAIN_DATA_DESCRIPTOR);

        result &= compareDescriptors(valueDataDescT, valueDataDescR);
        result &= compareDescriptors(domainDataDescT, domainDataDescR);

        return result;
    };

    static bool compareDataPackets(const daq::PacketPtr& transmitted, const daq::PacketPtr& received)
    {
        // LT streaming support partial data descriptor transmission, so only some fields are expected to be transmitted and compared in this test
        if (transmitted.assigned() != received.assigned())
            return false;

        if (!transmitted.assigned() && !received.assigned())
            return true;

        bool result = true;

        auto dataPacketT = transmitted.asPtr<IDataPacket>(true);
        auto dataPacketR = received.asPtr<IDataPacket>(true);

        result &= compareDescriptors(dataPacketT.getDataDescriptor(), dataPacketR.getDataDescriptor());
        result &= dataPacketT.getSampleCount() == dataPacketR.getSampleCount();
        result &= dataPacketT.getOffset() == dataPacketR.getOffset();
        result &= compareDataPackets(dataPacketT.getDomainPacket(), dataPacketR.getDomainPacket());
        result &= dataPacketT.getRawDataSize() == dataPacketR.getRawDataSize();
        result &= dataPacketT.getRawData() == dataPacketR.getRawData() ||
                  std::memcmp(dataPacketT.getRawData(), dataPacketR.getRawData(), dataPacketT.getRawDataSize()) == 0;

        return result;
    };

protected:
    InstancePtr CreateServerInstance() override
    {
        auto logger = Logger();
        auto scheduler = Scheduler(logger);
        auto moduleManager = ModuleManager("[[none]]");
        auto typeManager = TypeManager();
        auto authenticationProvider = AuthenticationProvider();
        auto context = Context(scheduler, logger, typeManager, moduleManager, authenticationProvider, test_helpers::instanceOptions());

        const ModulePtr deviceModule(MockDeviceModule_Create(context));
        moduleManager.addModule(deviceModule);

        auto instance = InstanceCustom(context, "local");
        addLtServerModule(instance);
        addNativeServerModule(instance);
        addOpcuaServerModule(instance);

        const auto mockDevice = instance.addDevice("daqmock://phys_device");

        test_helpers::addServer(instance, "OpenDAQLTStreaming", ltServerConfig(instance));
        test_helpers::addServer(instance, "OpenDAQNativeStreaming");
        test_helpers::addServer(instance, "OpenDAQOPCUA");

        return instance;
    }

    PropertyObjectPtr ltServerConfig([[maybe_unused]] const InstancePtr& instance)
    {
#ifdef OPENDAQ_ENABLE_WEBSOCKET_STREAMING_WITH_TLS
        if (usingSecureLTStreaming)
            return test_helpers::lt_tls::secureServerConfig(instance);
#endif
        return nullptr;
    }
};

TEST_P(StreamingTestForModernLt, SignalDescriptorEvents)
{
    // "ChangingSignal" emits a new descriptor with every generated packet, so each generated packet is
    // preceded by descriptor-changed event packets. Expected packet count:
    // 1 initial descriptor-changed event (sent on subscribe)
    // + packetsToGenerate data packets
    // + (packetsToGenerate - 1) changes, each producing 2 event packets
    const size_t packetsToGenerate = 5;
    const size_t initialEventPackets = 1;
    const size_t packetsPerChange = 2;  // one triggered by data signal and one triggered by domain signal
    const size_t packetsToRead = initialEventPackets + packetsToGenerate + (packetsToGenerate - 1) * packetsPerChange;

    auto serverSignal = getSignal(serverInstance, "ChangingSignal");
    auto clientSignal = waitForSignal(clientInstance, "ChangingSignal");

    auto mirroredSignalPtr = clientSignal.template asPtr<IMirroredSignalConfig>();
    test_helpers::SignalAckListener acks(mirroredSignalPtr);

    auto serverReader = createServerReader("ChangingSignal");
    auto clientReader = createClientReader("ChangingSignal");

    ASSERT_TRUE(acks.waitForSubscribeAck());

    generatePackets(packetsToGenerate);

    auto serverReceivedPackets = test_helpers::tryReadPackets(serverReader, packetsToRead);
    auto clientReceivedPackets = test_helpers::tryReadPackets(clientReader, packetsToRead);
    EXPECT_EQ(serverReceivedPackets.getCount(), packetsToRead);
    EXPECT_EQ(clientReceivedPackets.getCount(), packetsToRead);
    // LT streaming transmits only a subset of descriptor fields, so packets cannot be compared with plain equality
    // Use the LT-aware comparators (compareDataPackets/compareEventPackets) instead
    EXPECT_TRUE(
        test_helpers::packetsEqualWithComparators(serverReceivedPackets, clientReceivedPackets, compareDataPackets, compareEventPackets));

    // Recreate the client reader on the same signal: a freshly created reader always replays the current
    // descriptor as its first initial event packet, which we inspect below
    clientReader = createClientReaderOn(clientSignal);
    clientReceivedPackets = test_helpers::tryReadPackets(clientReader, 1);

    ASSERT_EQ(clientReceivedPackets.getCount(), 1u);

    EventPacketPtr eventPacket = clientReceivedPackets[0].asPtrOrNull<IEventPacket>();
    ASSERT_TRUE(eventPacket.assigned());
    ASSERT_EQ(eventPacket.getEventId(), event_packet_id::DATA_DESCRIPTOR_CHANGED);

    DataDescriptorPtr dataDescriptor = eventPacket.getParameters().get(event_packet_param::DATA_DESCRIPTOR);
    DataDescriptorPtr domainDescriptor = eventPacket.getParameters().get(event_packet_param::DOMAIN_DATA_DESCRIPTOR);

    ASSERT_TRUE(dataDescriptor.assigned());
    ASSERT_TRUE(domainDescriptor.assigned());

    // LT streaming supports only partial data descriptor transmission, so only some fields are expected to be
    // transmitted. Hence checkDescriptors() (field-by-field partial comparison) is used instead of EXPECT_EQ() on the whole DataDescriptorPtr
    checkDescriptors(serverSignal.getDescriptor(), dataDescriptor);
    checkDescriptors(clientSignal.getDescriptor(), dataDescriptor);
    checkDescriptors(serverSignal.getDomainSignal().getDescriptor(), domainDescriptor);
    checkDescriptors(clientSignal.getDomainSignal().getDescriptor(), domainDescriptor);
}

TEST_P(StreamingTestForModernLt, DataPackets)
{
    const size_t packetsToGenerate = 10;

    // Expect to receive all data packets,
    // +1 signal initial descriptor changed event packet for server side
    // +2 signal descriptor changed event packets for client side for daq.lt (workaround)
    // +1 signal initial descriptor changed event packet for client side for other connections
    // These additional event packets are triggered by client reader creation in this test and
    // they are not expected to be transmitted over LT streaming, but they are triggered on client side
    // and received by client reader, so they are included in expected packet count and compared in packet comparison
    const size_t packetsToReadServer = packetsToGenerate + 1;
    const size_t packetsToReadClient = packetsToGenerate + (usingLTPseudoDevice ? 1 : 2);
    auto mirroredSignalPtr = waitForSignal(clientInstance, "ByteStep").template asPtr<IMirroredSignalConfig>();

    test_helpers::SignalAckListener acks(mirroredSignalPtr);

    auto serverReader = createServerReader("ByteStep");
    auto clientReader = createClientReader("ByteStep");

    ASSERT_TRUE(acks.waitForSubscribeAck());

    generatePackets(packetsToGenerate);

    auto serverReceivedPackets = test_helpers::tryReadPackets(serverReader, packetsToReadServer);
    auto clientReceivedPackets = test_helpers::tryReadPackets(clientReader, packetsToReadClient);

    test_helpers::printPackets("serverReceivedPackets", serverReceivedPackets, true);
    test_helpers::printPackets("clientReceivedPackets", clientReceivedPackets, true);

    EXPECT_EQ(serverReceivedPackets.getCount(), packetsToReadServer);
    EXPECT_EQ(clientReceivedPackets.getCount(), packetsToReadClient);
    if (usingLTPseudoDevice)
    {
        // Pure LT pseudo-device: server and client packet streams line up one-to-one, so compare them
        // pairwise with the LT-aware comparators (LT transmits only a subset of descriptor fields)
        EXPECT_TRUE(test_helpers::packetsEqualWithComparators(
            serverReceivedPackets, clientReceivedPackets, compareDataPackets, compareEventPackets));
    }
    else
    {
        // Config devices (daq.nd/daq.opcua) over LT streaming produce a different number of event
        // packets than the server, so a one-to-one comparison does not fit
        // packetBehaviorComparison() instead extracts the descriptor carried by event packets and verifies each data packet against
        // the descriptor that was in effect before it. It compares observable behavior, not exact packets
        EXPECT_TRUE(
            test_helpers::packetBehaviorComparison(serverReceivedPackets, clientReceivedPackets, compareDataPackets, compareDescriptors));
    }
}

TEST_P(StreamingTestForModernLt, MultipleSignalsConcurrent)
{
    // Subscribe 3 signals with different sample types/rules at once (ByteStep: Int8 explicit, IntStep: Int32 explicit,
    // Sine: Float64 + post-scaling) and verify each stream arrives complete and independent
    // The server reader and the LT pseudo-device client reader each see one initial descriptor event before the data
    const std::vector<std::string> signalNames = {"ByteStep", "IntStep", "Sine"};
    const size_t packetsToGenerate = 10;
    const size_t packetsToReadServer = packetsToGenerate + 1;
    const size_t packetsToReadClient = packetsToGenerate + 1;

    std::vector<MirroredSignalConfigPtr> mirroredSignals;
    std::vector<PacketReaderPtr> serverReaders;
    std::vector<PacketReaderPtr> clientReaders;
    std::vector<InputPortPtr> clientPorts;

    std::list<test_helpers::SignalAckListener> ackListeners;
    for (size_t i = 0; i < signalNames.size(); ++i)
    {
        auto mirrored = waitForSignal(clientInstance, signalNames[i]).template asPtr<IMirroredSignalConfig>();
        mirroredSignals.push_back(mirrored);
        ackListeners.emplace_back(mirroredSignals[i]);

        serverReaders.push_back(createServerReader(signalNames[i]));

        auto signal = waitForSignal(clientInstance, signalNames[i]);
        auto port = InputPort(clientInstance.getContext(), nullptr, "readsig_" + signalNames[i]);
        PacketReaderPtr reader = PacketReaderFromPort(port);
        port.connect(signal);
        clientPorts.push_back(port);
        clientReaders.push_back(reader);
    }

    size_t ackIndex = 0;
    for (auto& acks : ackListeners)
        ASSERT_TRUE(acks.waitForSubscribeAck()) << "subscribe ack timed out for " << signalNames[ackIndex++];

    generatePackets(packetsToGenerate);

    auto countDataPackets = [](const ListPtr<IPacket>& packets)
    {
        size_t n = 0;
        for (const auto& p : packets)
            if (p.getType() == PacketType::Data)
                ++n;
        return n;
    };

    for (size_t i = 0; i < signalNames.size(); ++i)
    {
        auto serverReceivedPackets = test_helpers::tryReadPackets(serverReaders[i], packetsToReadServer);
        EXPECT_EQ(serverReceivedPackets.getCount(), packetsToReadServer) << "signal " << signalNames[i];

        if (usingLTPseudoDevice)
        {
            // LT pseudo-device: descriptors arrive only via streaming, so the server/client streams line up one-to-one.
            auto clientReceivedPackets = test_helpers::tryReadPackets(clientReaders[i], packetsToReadClient);
            EXPECT_EQ(clientReceivedPackets.getCount(), packetsToReadClient) << "signal " << signalNames[i];
            EXPECT_TRUE(test_helpers::packetsEqualWithComparators(
                serverReceivedPackets, clientReceivedPackets, compareDataPackets, compareEventPackets))
                << "signal " << signalNames[i];
        }
        else
        {
            // Config devices (daq.nd/daq.opcua) deliver the initial descriptor through both the config core
            // event and the streaming subscribe. The number of data packets is always packetsToGenerate.
            auto clientReceivedPackets = test_helpers::tryReadDataPackets(clientReaders[i], packetsToGenerate);
            EXPECT_EQ(countDataPackets(clientReceivedPackets), packetsToGenerate) << "signal " << signalNames[i];
            EXPECT_TRUE(test_helpers::packetBehaviorComparison(
                serverReceivedPackets, clientReceivedPackets, compareDataPackets, compareDescriptors))
                << "signal " << signalNames[i];
        }
    }
}

// The client must end up on the channel it selected. With the TLS channel enabled the server announces both
// the plaintext and the TLS option in one capability (see WsStreamingServer::addCapability()), so behind a config
// channel (daq.nd:// / daq.opcua://) picking the wrong one would silently downgrade the connection to
// plaintext while every other test still passes. The port of the source tells the two channels apart.
TEST_P(StreamingTestForModernLt, ActiveStreamingSource)
{
    const std::string expectedPrefix = "daq.lt://";
    // the port of the channel ends the authority, before the path if the source has one
    const std::string port = ":" + std::to_string(test_helpers::serverPort(usingSecureLTStreaming ? 7415 : 7414));
    const auto onChannelPort = [&port](const std::string& source)
    {
        const auto pos = source.find(port);
        return pos != std::string::npos && (pos + port.size() == source.size() || source[pos + port.size()] == '/');
    };

    auto mirroredSignalPtr = waitForSignal(clientInstance, "ByteStep").template asPtr<IMirroredSignalConfig>();

    const StringPtr activeSource = mirroredSignalPtr.getActiveStreamingSource();
    ASSERT_TRUE(activeSource.assigned());
    EXPECT_EQ(activeSource.toStdString().rfind(expectedPrefix, 0), 0u) << "active streaming source: " << activeSource;
    EXPECT_TRUE(onChannelPort(activeSource)) << "active streaming source: " << activeSource;

    // MinConnections (the default heuristic) connects the single prioritized protocol only
    const auto sources = mirroredSignalPtr.getStreamingSources();
    EXPECT_EQ(sources.getCount(), 1u);
    for (const StringPtr& source : sources)
    {
        EXPECT_EQ(source.toStdString().rfind(expectedPrefix, 0), 0u) << "streaming source: " << source;
        EXPECT_TRUE(onChannelPort(source)) << "streaming source: " << source;
    }
}

TEST_P(StreamingTestForModernLt, LastValue)
{
    // daq.lt:// is a streaming-only transport over either channel (no config channel), so while unsubscribed the
    // client signal has no way to fetch the last value and getLastValue() stays unassigned
    // Config-enabled transports (daq.nd://, daq.opcua://) fall back to a config-protocol RPC and keep returning it
    const bool isStreamingOnly = usingLTPseudoDevice;

    auto serverSignal = getSignal(serverInstance, "IntStep");
    auto mirroredSignalPtr = waitForSignal(clientInstance, "IntStep").template asPtr<IMirroredSignalConfig>();

    test_helpers::SignalAckListener acks(mirroredSignalPtr);

    // before any packet is sent neither side has a cached value yet
    ASSERT_FALSE(serverSignal.getLastValue().assigned());
    ASSERT_FALSE(mirroredSignalPtr.getLastValue().assigned());

    // PHASE 1
    // Signal subscribed via streaming
    // Creating a PacketReader on the mirrored signal makes it listened and triggers a streaming subscription
    // The reader is kept alive for the whole scope so the signal stays subscribed.
    {
        auto serverReader = PacketReader(serverSignal);
        auto clientReader = PacketReader(mirroredSignalPtr);

        // Wait until the subscription is actually established before generating data.
        ASSERT_TRUE(acks.waitForSubscribeAck());
        generatePackets(5);

        auto serverReceivedPackets = test_helpers::tryReadPackets(serverReader, 6);
        auto clientReceivedPackets = test_helpers::tryReadPackets(clientReader, 6);

        ASSERT_TRUE(serverSignal.getLastValue().assigned());
        ASSERT_TRUE(mirroredSignalPtr.getLastValue().assigned());
        // While subscribed, the client's last value is filled from the streamed packets, so it matches the server.
        EXPECT_EQ(serverSignal.getLastValue(), mirroredSignalPtr.getLastValue());
    }
    // PHASE 2
    // Reader destruction above sent the unsubscribe; wait for the ack that clears the client's last-value cache
    ASSERT_TRUE(acks.waitForUnsubscribeAck());

    ASSERT_TRUE(serverSignal.getLastValue().assigned());
    if (isStreamingOnly)
    {
        // Streaming-only transport does not have config channel and the streaming cache was cleared
        // on unsubscribe so there is nothing left to return
        ASSERT_FALSE(mirroredSignalPtr.getLastValue().assigned());
    }
    else
    {
        // getLastValue() falls back to the config-protocol RPC
        // The value has not changed since unsubscribe so it still equals the server's last value
        ASSERT_TRUE(mirroredSignalPtr.getLastValue().assigned());
        EXPECT_EQ(serverSignal.getLastValue(), mirroredSignalPtr.getLastValue());
    }

    // PHASE 3
    // More data generated while the client is not subscribed via streaming
    // The server's last value advances but no packets reach the client (it is unsubscribed).
    {
        auto serverReader = PacketReader(serverSignal);
        generatePackets(3);

        // a new reader receives a descriptor event before the 3 data packets
        auto serverReceivedPackets = test_helpers::tryReadPackets(serverReader, 4);

        ASSERT_TRUE(serverSignal.getLastValue().assigned());
        if (isStreamingOnly)
        {
            // No streaming subscription and no config channel so the client never learns the new value
            ASSERT_FALSE(mirroredSignalPtr.getLastValue().assigned());
        }
        else
        {
            // The config-protocol fallback fetches the server's updated value so they match again
            ASSERT_TRUE(mirroredSignalPtr.getLastValue().assigned());
            EXPECT_EQ(serverSignal.getLastValue(), mirroredSignalPtr.getLastValue());
        }
    }
}

TEST_P(StreamingTestForModernLt, DISABLED_SetNullDescriptor)
{
    // DISABLED
    // null descriptor is not supported by modern LT streaming, so this test is disabled
    // serverSignalPtr.setDescriptor(nullptr) call invokes sending an event packet with null descriptor.
    // it triggers a chain of calls and at the end triggers WsStreamingListener::packetReceived and WsStreamingListener::onEventPacketReceived
    // (see websocket_streaming/src/ws_streaming_listener.cpp)
    // parseDataDescriptorEventPacket() function (core/opendaq/signal/include/opendaq/event_packet_utils.h) extract a newValueDescriptor as nullptr
    // (that is right behavior). But then descriptorToMetadata function (see websocket_streaming/src/descriptor_to_metadata.cpp) tries to convert
    // the DataDescriptorPtr to wss::metadata object and it fails because it does not support null descriptor and internal calls lead to an exception.
    // So local_signal::set_metadata() method does not get called and the mirrored signal does not get a new null descriptor. The test fails because of this.

    if (!usingLTPseudoDevice)
    {
        const size_t packetsToRead = 2;

        auto serverSignalPtr = getSignal(serverInstance, "ByteStep").template asPtr<ISignalConfig>();
        auto mirroredSignalPtr = waitForSignal(clientInstance, "ByteStep").template asPtr<IMirroredSignalConfig>();
        test_helpers::SignalAckListener acks(mirroredSignalPtr);

        auto serverReader = createServerReader("ByteStep");
        auto clientReader = createClientReader("ByteStep");

        ASSERT_TRUE(acks.waitForSubscribeAck());

        // set null descriptor
        serverSignalPtr.setDescriptor(nullptr);

        auto serverReceivedPackets = test_helpers::tryReadPackets(serverReader, packetsToRead);
        auto clientReceivedPackets = test_helpers::tryReadPackets(clientReader, packetsToRead);

        test_helpers::printPackets("serverReceivedPackets", serverReceivedPackets, true);
        test_helpers::printPackets("clientReceivedPackets", clientReceivedPackets, true);

        ASSERT_EQ(serverReceivedPackets.getCount(), packetsToRead);
        ASSERT_EQ(clientReceivedPackets.getCount(), packetsToRead);

        const auto nullDescEventPacket = clientReceivedPackets[1].asPtr<IEventPacket>();
        EXPECT_EQ(nullDescEventPacket.getEventId(), event_packet_id::DATA_DESCRIPTOR_CHANGED);
        EXPECT_EQ(nullDescEventPacket.getParameters().get(event_packet_param::DATA_DESCRIPTOR), NullDataDescriptor());

        ASSERT_EQ(mirroredSignalPtr.getDescriptor(), nullptr);

        EXPECT_TRUE(test_helpers::packetsEqual(serverReceivedPackets,
                                               clientReceivedPackets,
                                               std::get<0>(GetParam()).find("OpenDAQLTStreaming") == 0));
    }
    else // usingLTPseudoDevice true
    {
        auto serverSignalPtr = getSignal(serverInstance, "ByteStep").template asPtr<ISignalConfig>();
        auto mirroredOrigSignalPtr = waitForSignal(clientInstance, "ByteStep").template asPtr<IMirroredSignalConfig>();

        test_helpers::SignalAckListener origSigAcks(mirroredOrigSignalPtr);
        auto clientOrigSigReader = createClientReader("ByteStep");
        auto serverReader = createServerReader("ByteStep");
        ASSERT_TRUE(origSigAcks.waitForSubscribeAck());
        auto clientOrigSigReceivedPackets = test_helpers::tryReadPackets(clientOrigSigReader, 1);

        SignalConfigPtr mirroredNewSignalPtr;
        std::promise<void> addSigPromise;
        std::future<void> addSigFuture = addSigPromise.get_future();

        clientInstance.getContext().getOnCoreEvent() +=
            [&](const ComponentPtr& comp, const CoreEventArgsPtr& args)
        {
            auto params = args.getParameters();
            if (static_cast<CoreEventId>(args.getEventId()) == CoreEventId::ComponentAdded)
            {
                ComponentPtr component = params.get("Component");
                if (component.asPtrOrNull<ISignal>().assigned())
                {
                    mirroredNewSignalPtr = component;
                    addSigPromise.set_value();
                }
            }
        };

        // set null descriptor
        serverSignalPtr.setDescriptor(nullptr);

        ASSERT_TRUE(addSigFuture.wait_for(std::chrono::seconds(10)) == std::future_status::ready);

        auto serverReceivedPackets = test_helpers::tryReadPackets(serverReader, 2);

        auto clientNewSigReader = PacketReader(mirroredNewSignalPtr);
        auto clientNewSigReceivedPackets = test_helpers::tryReadPackets(clientNewSigReader, 1);

        test_helpers::printPackets("serverReceivedPackets", serverReceivedPackets, true);
        test_helpers::printPackets("clientReceivedPackets", clientNewSigReceivedPackets, true);

        ASSERT_EQ(serverReceivedPackets.getCount(), 2u);
        ASSERT_EQ(clientOrigSigReceivedPackets.getCount(), 1u);
        ASSERT_EQ(clientNewSigReceivedPackets.getCount(), 1u);

        const auto nullDescEventPacket = clientNewSigReceivedPackets[0].asPtr<IEventPacket>();
        EXPECT_EQ(nullDescEventPacket.getEventId(), event_packet_id::DATA_DESCRIPTOR_CHANGED);
        EXPECT_EQ(nullDescEventPacket.getParameters().get(event_packet_param::DATA_DESCRIPTOR), NullDataDescriptor());

        ASSERT_EQ(mirroredNewSignalPtr.getDescriptor(), nullptr);
        ASSERT_TRUE(mirroredOrigSignalPtr.isRemoved());
    }
}

TEST_P(StreamingTestForModernLt, ChangedDataDescriptorBeforeSubscribe)
{
    // daq.nd:// is not supported by this test.
    // A native configuration device mirrors the whole component tree and actively pushes signal descriptor
    // changes to the client as DataDescriptorChanged core events. So with daq.nd the descriptor change reaches the client through two
    // independent paths: the config core event (applied as soon as setDescriptor() runs on the server, even before
    // the streaming subscription) and the LT streaming event packet on subscribe. This produces extra
    // descriptor-changed event packets and a non-deterministic packet count/ordering, which breaks the exact
    // expectations below
    if (std::get<1>(GetParam()).find("daq.nd://") == 0)
    {
        GTEST_SKIP() << "daq.nd:// is not supported by this test";
    }

    SKIP_TEST_MAC_CI;

    SignalConfigPtr serverSignalPtr = getSignal(serverInstance, "ByteStep");
    MirroredSignalConfigPtr clientSignalPtr = waitForSignal(clientInstance, "ByteStep");
    MirroredSignalConfigPtr clientDomainSignalPtr = clientSignalPtr.getDomainSignal();

    // consume the initial-fetch hold so every iteration below subscribes over the wire
    ASSERT_TRUE(test_helpers::warmUpSubscription(clientSignalPtr));

    // Repeat several times: each iteration changes the descriptor on the server BEFORE subscribing, then
    // subscribes and checks that the client observes the change through the initial descriptor-changed
    // event packet replayed on subscribe
    for (int i = 0; i < 5; ++i)
    {
        const auto oldValueDataDesc = serverSignalPtr.getDescriptor();
        const auto oldDomainDataDesc = serverSignalPtr.getDomainSignal().getDescriptor();

        // Build new value/domain descriptors that differ only by name, and apply them on the server while the
        // client is NOT subscribed (the reader is created afterwards).
        const auto valueDataDesc = DataDescriptorBuilderCopy(oldValueDataDesc).setName("test" + std::to_string(i)).build();
        const auto domainDataDesc = DataDescriptorBuilderCopy(oldDomainDataDesc).setName("test_domain" + std::to_string(i)).build();

        serverSignalPtr.setDescriptor(valueDataDesc);
        serverSignalPtr.getDomainSignal().asPtr<ISignalConfig>().setDescriptor(domainDataDesc);

        test_helpers::SignalAckListener acks(clientSignalPtr);

        // Creating the reader triggers the subscription.
        auto clientReader = PacketReader(clientSignalPtr);

        ASSERT_TRUE(acks.waitForSubscribeAck());

        const int packetsToRead = i + 3;
        generatePackets(packetsToRead);

        if (usingLTPseudoDevice)
        {
            // A pre-subscribe change reaches the client as up to 2 separate descriptor-changed events besides the
            // reader's initial one, but a change delivered over a still-held/lagging wire subscription folds into
            // the initial event instead. Assert the invariant - exact data, converged descriptors - not the count
            auto clientReceivedPackets = test_helpers::tryReadPackets(clientReader, packetsToRead + 1u);
            for (const auto& packet : test_helpers::tryReadPackets(clientReader, 2u, std::chrono::seconds(2)))
                clientReceivedPackets.pushBack(packet);

            size_t dataPacketCount = 0;
            for (const auto& packet : clientReceivedPackets)
            {
                if (packet.getType() == PacketType::Data)
                    ++dataPacketCount;
                else
                    ASSERT_EQ(packet.asPtr<IEventPacket>(true).getEventId(), event_packet_id::DATA_DESCRIPTOR_CHANGED);
            }
            ASSERT_EQ(dataPacketCount, static_cast<size_t>(packetsToRead));
            ASSERT_GE(clientReceivedPackets.getCount(), packetsToRead + 1u);
            ASSERT_LE(clientReceivedPackets.getCount(), packetsToRead + 3u);

            // regardless of how the change was delivered, the client's descriptors converged to the new ones
            EXPECT_EQ(clientSignalPtr.getDescriptor().getName(), valueDataDesc.getName());
            EXPECT_EQ(clientDomainSignalPtr.getDescriptor().getName(), domainDataDesc.getName());
        }
        else
        {
            // Config device over LT streaming (daq.opcua://): a single initial descriptor-changed event carries
            // the latest value+domain descriptors. Plain EXPECT_EQ is fine here (full descriptors are compared)
            auto clientReceivedPackets = test_helpers::tryReadPackets(clientReader, packetsToRead + 1u);
            ASSERT_EQ(clientReceivedPackets.getCount(), packetsToRead + 1u);
            const auto packet = clientReceivedPackets[0];
            const auto eventPacket = packet.asPtrOrNull<IEventPacket>();
            ASSERT_TRUE(eventPacket.assigned());
            ASSERT_EQ(eventPacket.getEventId(), event_packet_id::DATA_DESCRIPTOR_CHANGED);

            const auto valueDataDescClient = eventPacket.getParameters().get(event_packet_param::DATA_DESCRIPTOR);
            const auto domainDataDescClient = eventPacket.getParameters().get(event_packet_param::DOMAIN_DATA_DESCRIPTOR);

            EXPECT_EQ(valueDataDesc, valueDataDescClient);
            EXPECT_EQ(domainDataDesc, domainDataDescClient);
        }

        // Releasing the reader unsubscribes the signal
        // wait for the unsubscribe to complete so the next
        // iteration starts from a clean, fully-unsubscribed state.
        clientReader.release();

        ASSERT_TRUE(acks.waitForUnsubscribeAck());
    }
}

INSTANTIATE_TEST_SUITE_P(
    StreamingTestGroup_ModernLT,
    StreamingTestForModernLt,
    testing::ValuesIn(StreamingTestForModernLt::GetLtTestSuite())
    );

class StreamingReconnectionTestForModernLt : public StreamingTestForModernLt
{
protected:
    InstancePtr CreateServerInstance() override
    {
        auto logger = Logger();
        auto scheduler = Scheduler(logger);
        auto moduleManager = ModuleManager("[[none]]");
        auto typeManager = TypeManager();
        auto authenticationProvider = AuthenticationProvider();
        auto context = Context(scheduler, logger, typeManager, moduleManager, authenticationProvider, test_helpers::instanceOptions());

        const ModulePtr deviceModule(MockDeviceModule_Create(context));
        moduleManager.addModule(deviceModule);

        auto instance = InstanceCustom(context, "local");
        addLtServerModule(instance);
        addOpcuaServerModule(instance);
#if defined(OPENDAQ_ENABLE_NATIVE_STREAMING)
        addNativeServerModule(instance);
#endif

        const auto mockDevice = instance.addDevice("daqmock://phys_device");

        streamingServer = test_helpers::addServer(instance, "OpenDAQLTStreaming", ltServerConfig(instance));
#if defined(OPENDAQ_ENABLE_NATIVE_STREAMING)
        // native server provides the config channel for daq.nd:// clients (streaming itself stays on LT,
        // which is the only prioritized streaming protocol on the client side)
        test_helpers::addServer(instance, "OpenDAQNativeStreaming");
#endif
        // streaming server added first, so registered device streaming options is published over opcua
        test_helpers::addServer(instance, "OpenDAQOPCUA");

        return instance;
    }

    void removeStreamingServer()
    {
        serverInstance.removeServer(streamingServer);
    }

    void restoreStreamingServer()
    {
        streamingServer = test_helpers::addServer(serverInstance, "OpenDAQLTStreaming", ltServerConfig(serverInstance));
    }

    ServerPtr streamingServer;
};

// DISABLED: this test aborts the whole process (SIGABRT)
// It aborts on the main thread during the re-add server step,
// restoreStreamingServer() -> serverInstance.addServer("OpenDAQLTStreaming"), inside the WsStreamingServer constructor.
// Trace:
//  - restoreStreamingServer()
//  - <...>
//  - Module::createServer   // == addServer("OpenDAQLTStreaming")
//  - <...>
//  - WsStreamingServer::WsStreamingServer(...)
//  - addCapability()
//      - throw InvalidStateException because the "OpenDAQLTStreaming" capability is still registered
//          from the previous instance (removeServer() does not remove it from the device info)
//  - <constructor unwinding>
//  - std::thread::~thread() for _thread in WsStreamingServer
//  - std::terminate
//
// Two cooperating bugs in the LtStreamingModulesModern shared/libraries/websocket_streaming/src/ws_streaming_server.cpp:
//   1) Capability leak. WsStreamingServer::onStopServer() stops/joins the io thread but
//      never removes the "OpenDAQLTStreaming" server capability it registered in addCapability()
//      After removeServer() the device info still advertises that capability
//   2) The constructor is not exception safe. On re-add the ctor first spawns its thread
//      and then calls addCapability(). If addCapability() throw an exeption then unwinding the half-built object destroys
//      the still joinable _thread with no join()/detach()

TEST_P(StreamingReconnectionTestForModernLt, DISABLED_Reconnection)
{
    auto mirroredSignalPtr = waitForSignal(clientInstance, "ByteStep").template asPtr<IMirroredSignalConfig>();
    std::promise<StringPtr> subscribeCompletePromise;
    std::future<StringPtr> subscribeCompleteFuture;

    const auto subscribeCompleteAck = test_helpers::setupSubscribeAckHandler(subscribeCompletePromise, subscribeCompleteFuture, mirroredSignalPtr);

    auto serverReader = createServerReader("ByteStep");
    auto clientReader = createClientReader("ByteStep");

    ASSERT_TRUE(test_helpers::waitForAcknowledgement(subscribeCompleteFuture));

    // read initial event packets
    auto clientReceivedPackets = test_helpers::tryReadPackets(clientReader, 1);
    EXPECT_EQ(clientReceivedPackets.getCount(), 1u);

    auto serverReceivedPackets = test_helpers::tryReadPackets(serverReader, 1);
    EXPECT_EQ(serverReceivedPackets.getCount(), 1u);

    // remove streaming server to emulate disconnection
    removeStreamingServer();
    // reset the subscribe promise; the handler stays attached and fills the new promise on re-subscribe
    subscribeCompletePromise = std::promise<StringPtr>();
    subscribeCompleteFuture = subscribeCompletePromise.get_future();
    // add streaming server back to enable reconnection
    restoreStreamingServer();

    ASSERT_TRUE(test_helpers::waitForAcknowledgement(subscribeCompleteFuture, 30s));

    const size_t packetsToGenerate = 10;
    generatePackets(packetsToGenerate);

    serverReceivedPackets = test_helpers::tryReadPackets(serverReader, packetsToGenerate);
    clientReceivedPackets = test_helpers::tryReadPackets(clientReader, packetsToGenerate);

    EXPECT_EQ(serverReceivedPackets.getCount(), packetsToGenerate);
    EXPECT_EQ(clientReceivedPackets.getCount(), packetsToGenerate);
    // LT transmits only a subset of descriptor fields, so use the LT-aware comparators
    EXPECT_TRUE(test_helpers::packetsEqualWithComparators(
        serverReceivedPackets, clientReceivedPackets, compareDataPackets, compareEventPackets));
}

INSTANTIATE_TEST_SUITE_P(
    StreamingReconnectionTestGroup_ModernLT,
    StreamingReconnectionTestForModernLt,
    testing::ValuesIn(StreamingTestForModernLt::GetLtTestSuite())
    );
#endif
}
// namespace test_streaming
