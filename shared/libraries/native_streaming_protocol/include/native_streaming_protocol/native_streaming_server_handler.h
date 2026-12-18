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

#pragma once

#include <native_streaming_protocol/server_session_handler.h>
#include <native_streaming_protocol/streaming_manager.h>

#include <opendaq/context_ptr.h>
#include <opendaq/logger_ptr.h>
#include <opendaq/logger_component_ptr.h>
#include <opendaq/signal_ptr.h>

#include <tsl/ordered_map.h>
#include <native_streaming/server.hpp>

BEGIN_NAMESPACE_OPENDAQ_NATIVE_STREAMING_PROTOCOL

static const SizeT UNLIMITED_CONFIGURATION_CONNECTIONS = 0;

using OnClientConnectedCallback = std::function<void(const std::string& clientId, const std::string& address, bool isStreamingConnection, ClientType clientType, const std::string& hostName)>;
using OnClientDisconnectedCallback = std::function<void(const std::string& clientId)>;

using ConfigServerCallbacks = std::pair<ProcessConfigProtocolPacketCb, OnPacketBufferReceivedCallback>;
using SetUpConfigProtocolServerCb = std::function<ConfigServerCallbacks(SendConfigProtocolPacketCb cb, const UserPtr& user, ClientType connectionType)>;

class NativeStreamingServerHandler : public std::enable_shared_from_this<NativeStreamingServerHandler>
{
public:
    explicit NativeStreamingServerHandler(const ContextPtr& context,
                                          std::shared_ptr<boost::asio::io_context> ioContextPtr,
                                          const ListPtr<ISignal>& signalsList,
                                          OnSignalSubscribedCallback signalSubscribedHandler,
                                          OnSignalUnsubscribedCallback signalUnsubscribedHandler,
                                          SetUpConfigProtocolServerCb setUpConfigProtocolServerCb,
                                          OnClientConnectedCallback clientConnectedHandler,
                                          OnClientDisconnectedCallback clientDisconnectedHandler,
                                          const PropertyObjectPtr& config = NativeStreamingServerHandler::createDefaultConfig());
    ~NativeStreamingServerHandler();

    void startServer(uint16_t port);

#if NATIVE_STREAMING_ENABLE_TLS

    /// @brief starts a TLS listener alongside, or instead of, the plaintext one
    /// @param port port to listen on, distinct from the plaintext port
    /// @param certFile path to the server certificate chain (PEM)
    /// @param keyFile path to the server private key (PEM)
    /// @param caFile path to the trusted CA certificates (PEM) used to verify client certificates.
    /// When non-empty, clients must present a certificate signed by one of them
    /// @throw InvalidParameterException the port is unusable, or a secret is missing or malformed
    void startTlsServer(uint16_t port,
                        const std::string& certFile,
                        const std::string& keyFile,
                        const std::string& caFile = {});

#endif

    void stopServer();

    void addSignal(const SignalPtr& signal);
    void removeComponentSignals(const StringPtr& componentId);

    void sendPacket(const std::string& signalId, PacketPtr&& packet);
    void processStreamingPackets(const tsl::ordered_map<std::string, PacketBufferData>& packetIndices, const std::vector<IPacket*>& packets);
    void sendAvailableStreamingPackets();

    static PropertyObjectPtr createDefaultConfig();

    // streaming-to-device subscriptions
    void doSubscribeSignal(const StringPtr& signalStringId, bool subscribe);

    void resetStreamingToDeviceHandlers();
    void setStreamingToDeviceHandlers(const OnSignalAvailableCallback& signalAvailableHandler,
                                      const OnSignalUnavailableCallback& signalUnavailableHandler,
                                      const OnPacketCallback& packetHandler,
                                      const OnSignalSubscriptionAckCallback& signalSubscriptionAckCallback);

protected:
    /// @brief creates the transport server and its callbacks on first use.
    void ensureServer();

    void initSessionHandler(SessionPtr session);
    void handleTransportLayerProps(const PropertyObjectPtr& propertyObject, std::shared_ptr<ServerSessionHandler> sessionHandler);
    void setUpTransportLayerPropsCallback(std::shared_ptr<ServerSessionHandler> sessionHandler);
    void setUpConfigProtocolCallbacks(std::shared_ptr<ServerSessionHandler> sessionHandler,
                                      config_protocol::PacketBuffer&& firstPacketBuffer);
    void connectConfigProtocol(std::shared_ptr<ServerSessionHandler> sessionHandler,
                               config_protocol::PacketBuffer&& firstPacketBuffer);
    void reportConnectError(std::shared_ptr<ServerSessionHandler> sessionHandler,
                            config_protocol::PacketBuffer& firstPacketBuffer,
                            ErrCode errorCode,
                            const std::string& message);
    bool isConnectionLimitReached();
    bool isControlConnectionRejected(std::shared_ptr<ServerSessionHandler> sessionHandler);
    bool isExclusiveControlConnectionRejected(std::shared_ptr<ServerSessionHandler> sessionHandler);
    void incrementConfigConnectionCount(std::shared_ptr<ServerSessionHandler> sessionHandler);
    void decrementConfigConnectionCount(std::shared_ptr<ServerSessionHandler> sessionHandler);
    void setUpStreamingInitCallback(std::shared_ptr<ServerSessionHandler> sessionHandler);
    void releaseSessionHandler(SessionPtr session);
    std::shared_ptr<ServerSessionHandler> releaseSessionHandlerInternal(SessionPtr session,
                                                                        bool enableSyncLock,
                                                                        std::vector<std::string>& disconnectedClientIds);
    void handleStreamingInit(std::shared_ptr<ServerSessionHandler> sessionHandler);
    bool handleSignalSubscription(const SignalNumericIdType& signalNumericId,
                                  const SignalPtr& signal,
                                  bool subscribe,
                                  const std::string& clientId);
    bool onAuthenticate(const daq::native_streaming::Authentication& authentication, std::shared_ptr<void>& userContextOut);
    void onSessionError(const std::string &errorMessage, SessionPtr session);
    void releaseOtherControlConnectionsInternal(std::shared_ptr<ServerSessionHandler> currentSessionHandler,
                                                std::vector<std::shared_ptr<ServerSessionHandler>>& releasedSessionHandlers,
                                                std::vector<std::string>& disconnectedClientIds);
    ClientType parseClientTypeProp(const PropertyObjectPtr& propertyObject);
    bool parseExclusiveControlDropOthersProp(const PropertyObjectPtr& propertyObject);

    void handleClientSignal(const SignalNumericIdType& signalNumericId,
                            const StringPtr& signalStringId,
                            const StringPtr& serializedSignal,
                            bool available,
                            const std::string& clientId);

    void handleClientSignalSubscribeAck(const SignalNumericIdType& signalNumericId,
                                        bool subscribed,
                                        const std::string& clientId);

    void onPacketBufferReceived(const packet_streaming::PacketBufferPtr& packetBuffer, const std::string& clientId);

    ContextPtr context;
    std::shared_ptr<boost::asio::io_context> ioContextPtr;
    LoggerPtr logger;
    LoggerComponentPtr loggerComponent;

    std::shared_ptr<daq::native_streaming::Server> server;
    StreamingManager streamingManager;

    using Clients = std::unordered_map<std::string, std::shared_ptr<ServerSessionHandler>>;
    Clients sessionHandlers;

    OnSignalSubscribedCallback signalSubscribedHandler;
    OnSignalUnsubscribedCallback signalUnsubscribedHandler;
    SetUpConfigProtocolServerCb setUpConfigProtocolServerCb;
    OnClientConnectedCallback clientConnectedHandler;
    OnClientDisconnectedCallback clientDisconnectedHandler;

    std::mutex sync;
    size_t connectedClientIndex;

    SizeT maxAllowedConfigConnections;
    SizeT configConnectionsCount;
    SizeT controlConnectionsCount;
    SizeT exclusiveControlConnectionsCount;
    SizeT streamingPacketSendTimeout;
    SizeT packetStreamingReleaseThreshold;
    SizeT cacheablePacketPayloadSizeMax;

    // streaming-to-device callbacks
    OnSignalAvailableCallback signalAvailableHandler;
    OnSignalUnavailableCallback signalUnavailableHandler;
    OnPacketCallback packetHandler;
    OnSignalSubscriptionAckCallback signalSubscriptionAckCallback;
};

END_NAMESPACE_OPENDAQ_NATIVE_STREAMING_PROTOCOL
