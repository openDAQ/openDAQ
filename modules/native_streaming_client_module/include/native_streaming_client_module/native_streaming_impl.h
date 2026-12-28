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
#include <opendaq/streaming_impl.h>
#include <native_streaming_client_module/common.h>

#include <native_streaming_protocol/native_streaming_client_handler.h>
#include <native_streaming_protocol/packet_reader_wakeup.h>
#include <opendaq/packet_reader_ptr.h>

#include <atomic>

BEGIN_NAMESPACE_OPENDAQ_NATIVE_STREAMING_CLIENT_MODULE

DECLARE_OPENDAQ_INTERFACE(INativeStreamingPrivate, IBaseObject)
{
    virtual void INTERFACE_FUNC upgradeToSafeProcessingCallbacks() = 0;
};

class NativeStreamingImpl : public StreamingImpl<INativeStreamingPrivate>
{
public:
    using Super = StreamingImpl<INativeStreamingPrivate>;
    explicit NativeStreamingImpl(
        const StringPtr& connectionString,
        const ContextPtr& context,
        opendaq_native_streaming_protocol::NativeStreamingClientHandlerPtr transportClientHandler,
        std::shared_ptr<boost::asio::io_context> processingIOContextPtr,
        Int streamingInitTimeout,
        const ProcedurePtr& onDeviceSignalAvailableCallback,
        const ProcedurePtr& onDeviceSignalUnavailableCallback,
        opendaq_native_streaming_protocol::OnConnectionStatusChangedCallback onDeviceConnectionStatusChangedCb,
        bool isClientToDeviceStreamingSupported = false);

    ~NativeStreamingImpl();

    // INativeStreamingPrivate
    void INTERFACE_FUNC upgradeToSafeProcessingCallbacks() override;

    // IStreamingPrivate
    ErrCode INTERFACE_FUNC setOwnerDevice(const DevicePtr& device) override;

protected:
    void onSetActive(bool active) override;
    void onAddSignal(const MirroredSignalConfigPtr& signal) override;
    void onRemoveSignal(const MirroredSignalConfigPtr& signal) override;
    void onSubscribeSignal(const StringPtr& signalStreamingId) override;
    void onUnsubscribeSignal(const StringPtr& signalStreamingId) override;

    void signalAvailableHandler(const StringPtr& signalStringId, const StringPtr& serializedSignal);
    void signalUnavailableHandler(const StringPtr& signalStringId);

    void updateConnectionStatus(const EnumerationPtr& status, const StringPtr& statusMessage) override;
    void processTransportConnectionStatus(const EnumerationPtr& status, const StringPtr& statusMessage);

    void initClientHandlerCallbacks();
    void upgradeClientHandlerCallbacks();

    // Packets collected on the transport thread and handed to the processing thread one burst at a time.
    // Transport-side code captures only this queue and reaches the streaming through the guarded processing handler.
    struct PacketQueue
    {
        std::vector<StreamingPacket> packets;
        bool flushScheduled = false;
        NativeStreamingImpl* streaming = nullptr;
        WeakRefPtr<IStreaming> streamingRef;
        std::shared_ptr<boost::asio::io_context> processingContext;
        std::shared_ptr<boost::asio::io_context> transportContext;
    };
    static void queuePacket(const std::shared_ptr<PacketQueue>& queue, const StringPtr& signalStringId, const PacketPtr& packet);
    static void flushPacketQueue(PacketQueue& queue);

    void stopProcessingOperations();
    void requestStreamingOnReconnection();

    opendaq_native_streaming_protocol::NativeStreamingClientHandlerPtr transportClientHandler;

    // pseudo device callbacks
    ProcedurePtr onDeviceSignalAvailableCallback;
    ProcedurePtr onDeviceSignalUnavailableCallback;
    opendaq_native_streaming_protocol::OnConnectionStatusChangedCallback onDeviceConnectionStatusChangedCb;

    std::shared_ptr<boost::asio::io_context> processingIOContextPtr;

    std::shared_ptr<PacketQueue> packetQueue;  // its contents are touched only on the transport thread
    static constexpr size_t maxQueuedPackets = 4096;

    std::promise<void> protocolInitPromise;
    std::future<void> protocolInitFuture;

    std::chrono::milliseconds streamingInitTimeout;
    std::shared_ptr<boost::asio::io_context> timerContextPtr;
    std::shared_ptr<boost::asio::steady_timer> protocolInitTimer;
};

using NativeStreamingBasicImpl = NativeStreamingImpl;

class NativeStreamingToDeviceImpl : public NativeStreamingImpl
{
public:
    using Super = NativeStreamingImpl;
    using Self = NativeStreamingToDeviceImpl;

    explicit NativeStreamingToDeviceImpl(const StringPtr& connectionString,
                                         const ContextPtr& context,
                                         opendaq_native_streaming_protocol::NativeStreamingClientHandlerPtr transportClientHandler,
                                         std::shared_ptr<boost::asio::io_context> processingIOContextPtr,
                                         Int streamingInitTimeout);

    ~NativeStreamingToDeviceImpl();

    // INativeStreamingPrivate
    void INTERFACE_FUNC upgradeToSafeProcessingCallbacks() override;

protected:
    void onRegisterStreamedClientSignal(const SignalPtr& signal) override;
    void onUnregisterStreamedClientSignal(const SignalPtr& signal) override;

private:
    void initStreamingToDeviceCallbacks();
    void upgradeStreamingToDeviceCallbacks();

    void signalSubscribeHandler(const SignalPtr& signal);
    void signalUnsubscribeHandler(const SignalPtr& signal);

    void startReadThread();

    void readingThreadFunc();
    void stopReadThread();

    std::vector<std::pair<SignalPtr, PacketReaderPtr>> signalReaders;
    std::mutex readersSync;

    std::shared_ptr<opendaq_native_streaming_protocol::PacketReaderWakeup> readWakeup;
    std::atomic<bool> readThreadRunning;
    std::chrono::milliseconds readThreadSleepTime;
    std::thread readerThread;
};

END_NAMESPACE_OPENDAQ_NATIVE_STREAMING_CLIENT_MODULE
