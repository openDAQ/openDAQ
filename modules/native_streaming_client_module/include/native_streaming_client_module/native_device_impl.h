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

#include <native_streaming_client_module/common.h>

#include <config_protocol/config_protocol_client.h>
#include <config_protocol/config_client_device_impl.h>

#include <native_streaming_protocol/native_streaming_client_handler.h>
#include <native_streaming_protocol/native_streaming_constants.h>

#include <opendaq/context_ptr.h>
#include <opendaq/streaming_ptr.h>
#include <opendaq/transport_option_ptr.h>

#include <atomic>
#include <future>
#include <mutex>
#include <optional>
#include <vector>

BEGIN_NAMESPACE_OPENDAQ_NATIVE_STREAMING_CLIENT_MODULE

class NativeDeviceImpl;

class NativeDeviceHelper : public std::enable_shared_from_this<NativeDeviceHelper>
{
public:
    explicit NativeDeviceHelper(const ContextPtr& context,
                                opendaq_native_streaming_protocol::NativeStreamingClientHandlerPtr transportProtocolClient,
                                SizeT configProtocolRequestTimeout,
                                Bool restoreClientConfigOnReconnect,
                                std::shared_ptr<boost::asio::io_context> processingIOContextPtr,
                                std::shared_ptr<boost::asio::io_context> reconnectionProcessingIOContextPtr,
                                std::thread::id reconnectionProcessingThreadId,
                                Int reconnectionPeriod,
                                const TransportOptionPtr& transportOption);
    ~NativeDeviceHelper();

    void setupProtocolClients(const ContextPtr& context);
    DevicePtr connectAndGetDevice(const ComponentPtr& parent, uint16_t& protocolVersion);
    // Applies the notifications received while connecting or reconnecting, in order, then the later ones as they arrive
    void applyNotificationsReceivedWhileConnecting();

    void closeConnectionOnRemoval();

    opendaq_native_streaming_protocol::NativeStreamingClientHandlerPtr getTransportClientHandler() const;

    /// @brief the transport option the connection uses, at the port it is connected to
    TransportOptionPtr getTransportOption() const;

private:
    void transportConnectionStatusChangedHandler(const EnumerationPtr& status, const StringPtr& statusMessage);
    config_protocol::PacketBuffer doConfigRequestAndGetReply(const config_protocol::PacketBuffer& reqPacket);
    void doConfigNoReplyRequest(const config_protocol::PacketBuffer& reqPacket);
    void sendConfigRequest(const config_protocol::PacketBuffer& reqPacket);
    std::future<config_protocol::PacketBuffer> registerConfigRequest(uint64_t requestId);
    void unregisterConfigRequest(uint64_t requestId);
    void cancelPendingConfigRequests(const DaqException& e);
    void processConfigPacket(config_protocol::PacketBuffer&& packet);
    void updateConnectionStatus(const EnumerationPtr& status, const StringPtr& statusMessage);
    void tryConfigProtocolReconnect();
    void holdNotificationsWhileConnecting();
    void startAcceptNotificationPackets();
    void stopAcceptNotificationPackets();
    bool isConfigConnectionUsable();
    void throwIfConfigConnectionUnusable(const std::unique_lock<std::mutex>& requestReplyLock);

    std::shared_ptr<boost::asio::io_context> processingIOContextPtr;
    std::shared_ptr<boost::asio::io_context> reconnectionProcessingIOContextPtr;
    std::thread::id reconnectionProcessingThreadId;

    LoggerComponentPtr loggerComponent;
    std::unique_ptr<config_protocol::ConfigProtocolClient<NativeDeviceImpl>> configProtocolClient;
    opendaq_native_streaming_protocol::NativeStreamingClientHandlerPtr transportClientHandler;
    std::unordered_map<uint64_t, std::promise<config_protocol::PacketBuffer>> replyPackets;
    // exception the pending requests were cancelled with, until the config protocol reconnects; guarded by requestReplySync
    std::optional<DaqException> configConnectionError;
    WeakRefPtr<IDevice> deviceRef;
    EnumerationPtr connectionStatus;
    std::atomic_bool acceptNotificationPackets;
    // Engaged while a connect or reconnect is in progress; holds the notifications received meanwhile, on the processing thread only
    std::optional<std::vector<config_protocol::PacketBuffer>> notificationsWhileConnecting;
    std::chrono::milliseconds configProtocolRequestTimeout;
    Bool restoreClientConfigOnReconnect;
    std::mutex requestReplySync;

    std::shared_ptr<boost::asio::steady_timer> configProtocolReconnectionRetryTimer;
    std::chrono::milliseconds reconnectionPeriod;
    TransportOptionPtr transportOption;
};

DECLARE_OPENDAQ_INTERFACE(INativeDevicePrivate, IBaseObject)
{
    virtual void INTERFACE_FUNC publishConnectionStatus(const EnumerationPtr& status, const StringPtr& statusMessage) = 0;
    virtual void INTERFACE_FUNC completeInitialization(std::shared_ptr<NativeDeviceHelper> deviceHelper, const StringPtr& connectionString) = 0;
    virtual void INTERFACE_FUNC updateDeviceInfo(const StringPtr& connectionString) = 0;
};

class NativeDeviceImpl final : public config_protocol::GenericConfigClientDeviceImpl<config_protocol::ConfigClientDeviceBase<INativeDevicePrivate>>
{
public:
    using Super = config_protocol::GenericConfigClientDeviceImpl<config_protocol::ConfigClientDeviceBase<INativeDevicePrivate>>;

    explicit NativeDeviceImpl(const config_protocol::ConfigProtocolClientCommPtr& configProtocolClientComm,
                              const std::string& remoteGlobalId,
                              const ContextPtr& ctx,
                              const ComponentPtr& parent,
                              const StringPtr& localId,
                              const StringPtr& className = nullptr);
    ~NativeDeviceImpl() override;

    // INativeDevicePrivate
    void INTERFACE_FUNC publishConnectionStatus(const EnumerationPtr& status, const StringPtr& statusMessage) override;
    void INTERFACE_FUNC completeInitialization(std::shared_ptr<NativeDeviceHelper> deviceHelper, const StringPtr& connectionString) override;
    void INTERFACE_FUNC updateDeviceInfo(const StringPtr& connectionString) override;

    // IComponentPrivate
    ErrCode INTERFACE_FUNC setComponentConfig(IPropertyObject* config) override;
    ErrCode INTERFACE_FUNC getComponentConfig(IPropertyObject** config) override;

protected:
    void removed() override;
    bool isAddedToLocalComponentTree() override;
    void onRemoteUpdate(const SerializedObjectPtr& serialized) override;

private:
    void attachDeviceHelper(std::shared_ptr<NativeDeviceHelper> deviceHelper);
    void disconnectAndCleanUp();

    std::shared_ptr<NativeDeviceHelper> deviceHelper;
    StringPtr connectionString;
};

class ConnectionStringUtils
{
public:
    static StringPtr GetHostType(const StringPtr& url);
    static StringPtr GetHost(const StringPtr& url);
    static StringPtr GetPort(const StringPtr& url);
    static StringPtr GetPath(const StringPtr& url);
    // The connection string with its host replaced by a transport host, which may lack the brackets of an IPv6 address
    static StringPtr ReplaceHost(const StringPtr& url, const std::string& host);
    // A url that names no port is returned unchanged
    static StringPtr ReplacePort(const StringPtr& url, Int port);
};

END_NAMESPACE_OPENDAQ_NATIVE_STREAMING_CLIENT_MODULE
