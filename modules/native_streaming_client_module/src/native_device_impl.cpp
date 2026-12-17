#include <native_streaming_client_module/native_device_impl.h>
#include <native_streaming_protocol/native_streaming_constants.h>
#include <native_streaming_client_module/native_streaming_impl.h>
#include <native_streaming_client_module/native_device_utils.h>

#include <opendaq/custom_log.h>
#include <opendaq/device_info_internal_ptr.h>
#include <boost/asio/dispatch.hpp>
#include <cassert>
#include <regex>

#include <opendaq/mirrored_device_ptr.h>
#include <opendaq/component_exceptions.h>
#include <opendaq/exceptions.h>
#include <opendaq/mirrored_device_config_ptr.h>
#include <opendaq/address_info_factory.h>
#include <opendaq/utils/connection_string_fields.h>
#include <native_streaming_protocol/native_streaming_client_handler.h>

BEGIN_NAMESPACE_OPENDAQ_NATIVE_STREAMING_CLIENT_MODULE

using namespace opendaq_native_streaming_protocol;
using namespace config_protocol;

static const std::regex RegexIpv6Hostname(R"(^(.+://)?(\[[a-fA-F0-9:]+(?:\%[a-zA-Z0-9_\.~-]+)?\])(?::(\d+))?(/.*)?$)");
static const std::regex RegexIpv4Hostname(R"(^(.+://)([^:/\s]+))");
static const std::regex RegexPort(":(\\d+)");

NativeDeviceHelper::NativeDeviceHelper(const ContextPtr& context,
                                       NativeStreamingClientHandlerPtr transportProtocolClient,
                                       SizeT configProtocolRequestTimeout,
                                       Bool restoreClientConfigOnReconnect,
                                       std::shared_ptr<boost::asio::io_context> processingIOContextPtr,
                                       std::shared_ptr<boost::asio::io_context> reconnectionProcessingIOContextPtr,
                                       std::thread::id reconnectionProcessingThreadId,
                                       Int reconnectionPeriod,
                                       const TransportOptionPtr& transportOption)
    : processingIOContextPtr(processingIOContextPtr)
    , reconnectionProcessingIOContextPtr(reconnectionProcessingIOContextPtr)
    , reconnectionProcessingThreadId(reconnectionProcessingThreadId)
    , loggerComponent(context.getLogger().getOrAddComponent("NativeDevice"))
    , transportClientHandler(transportProtocolClient)
    , connectionStatus(Enumeration("ConnectionStatusType", "Connected", context.getTypeManager()))
    , acceptNotificationPackets(false) // ignore notification packets by default until the device is connected
    , notificationsWhileConnecting(std::in_place)
    , configProtocolRequestTimeout(std::chrono::milliseconds(configProtocolRequestTimeout))
    , restoreClientConfigOnReconnect(restoreClientConfigOnReconnect)
    , configProtocolReconnectionRetryTimer(std::make_shared<boost::asio::steady_timer>(*reconnectionProcessingIOContextPtr))
    , reconnectionPeriod(std::chrono::milliseconds(reconnectionPeriod))
    , transportOption(transportOption)
{
}

NativeDeviceHelper::~NativeDeviceHelper()
{
    closeConnectionOnRemoval();
}

DevicePtr NativeDeviceHelper::connectAndGetDevice(const ComponentPtr& parent, uint16_t& protocolVersion)
{
    auto device = configProtocolClient->connect(parent, protocolVersion);
    protocolVersion = configProtocolClient->getProtocolVersion();
    deviceRef = device;
    return device;
}

void NativeDeviceHelper::holdNotificationsWhileConnecting()
{
    // Posted ahead of the reconnect's requests, so it runs before their replies; drops what an earlier failed attempt held
    boost::asio::post(*processingIOContextPtr,
                      [deviceHelperWeak = weak_from_this()]
                      {
                          if (const auto deviceHelperSelf = deviceHelperWeak.lock())
                          {
                              // An apply left over from a failed attempt may have started accepting
                              deviceHelperSelf->stopAcceptNotificationPackets();
                              deviceHelperSelf->notificationsWhileConnecting.emplace();
                          }
                      });
}

void NativeDeviceHelper::applyNotificationsReceivedWhileConnecting()
{
    // The tree may predate the notifications received while connecting; applying them on the processing thread keeps their order
    boost::asio::post(*processingIOContextPtr,
                      [deviceHelperWeak = weak_from_this()]
                      {
                          const auto deviceHelperSelf = deviceHelperWeak.lock();
                          if (!deviceHelperSelf || !deviceHelperSelf->notificationsWhileConnecting)
                              return;

                          auto notifications = std::move(*deviceHelperSelf->notificationsWhileConnecting);
                          deviceHelperSelf->notificationsWhileConnecting.reset();
                          deviceHelperSelf->startAcceptNotificationPackets();
                          for (auto& notification : notifications)
                              deviceHelperSelf->processConfigPacket(std::move(notification));
                      });
}

void NativeDeviceHelper::closeConnectionOnRemoval()
{
    // Stop handling any further incoming notifications
    stopAcceptNotificationPackets();

    // Cancel ongoing reconnection attempt, if still pending
    configProtocolReconnectionRetryTimer->cancel();

    // Replace existing handlers with no-op stubs
    // This detaches the callbacks associated with the removed device from the transport layer client
    if (transportClientHandler)
    {
        transportClientHandler->resetConfigHandlers();
    }

    // Gracefully stop the thread that processes incoming config protocol packets
    if (!processingIOContextPtr->stopped())
    {
        processingIOContextPtr->stop();
    }

    // Gracefully stop the thread responsible for handling reconnection
    if (!reconnectionProcessingIOContextPtr->stopped())
    {
        reconnectionProcessingIOContextPtr->stop();
    }

    // Release the transport layer client - this also automatically closes the connection if it wasn't shared
    // i.e., if it was used exclusively for config protocol communication (which is typically the case)
    transportClientHandler.reset();

    // Immediately fail all pending async config requests with an exception
    cancelPendingConfigRequests(ComponentRemovedException());
}

void NativeDeviceHelper::transportConnectionStatusChangedHandler(const EnumerationPtr& status, const StringPtr& statusMessage)
{
    if (status == "Connected")
    {
        tryConfigProtocolReconnect();
    }
    else
    {
        configProtocolReconnectionRetryTimer->cancel();
        stopAcceptNotificationPackets();
        cancelPendingConfigRequests(ConnectionLostException());
        configProtocolClient->disconnectExternalSignals();

        updateConnectionStatus(status, statusMessage);
    }
}

void NativeDeviceHelper::tryConfigProtocolReconnect()
{
    try
    {
        holdNotificationsWhileConnecting();
        // The held notifications are applied to the server's tree, before the restore's own changes notify
        configProtocolClient->reconnect(restoreClientConfigOnReconnect, [this] { applyNotificationsReceivedWhileConnecting(); });
    }
    catch(const std::exception& e)
    {
        stopAcceptNotificationPackets();
        const auto statusMessage = String(fmt::format("Configuration protocol reconnection failed: {}.", e.what()));
        LOG_E("{}", statusMessage);

        updateConnectionStatus(connectionStatus, statusMessage);

        configProtocolReconnectionRetryTimer->expires_from_now(reconnectionPeriod);
        configProtocolReconnectionRetryTimer->async_wait(
            [deviceHelperWeak = weak_from_this()](const boost::system::error_code& ec)
            {
                if (ec)
                    return;
                if (auto deviceHelperSelf = deviceHelperWeak.lock())
                {
                    auto deviceSelf = deviceHelperSelf->deviceRef.assigned() ? deviceHelperSelf->deviceRef.getRef() : nullptr;
                    if (deviceSelf.assigned())
                        deviceHelperSelf->tryConfigProtocolReconnect();
                }
            }
        );
        return;
    }

    {
        std::scoped_lock lock(requestReplySync);
        configConnectionError.reset();
    }

    // use tmp var to implicitly copy the enumeration type
    auto tmpStatusValue = connectionStatus;
    tmpStatusValue = "Connected";
    updateConnectionStatus(tmpStatusValue, "");
}

bool NativeDeviceHelper::isConfigConnectionUsable()
{
    std::scoped_lock lock(requestReplySync);
    return !configConnectionError;
}

void NativeDeviceHelper::startAcceptNotificationPackets()
{
    acceptNotificationPackets = true;
}

void NativeDeviceHelper::stopAcceptNotificationPackets()
{
    acceptNotificationPackets = false;
}

void NativeDeviceHelper::updateConnectionStatus(const EnumerationPtr& status, const StringPtr& statusMessage)
{
    connectionStatus = status;

    auto deviceSelf = deviceRef.assigned() ? deviceRef.getRef() : nullptr;
    if (!deviceSelf.assigned())
        return;
    deviceSelf.asPtr<INativeDevicePrivate>()->publishConnectionStatus(connectionStatus, statusMessage);
}

void NativeDeviceHelper::setupProtocolClients(const ContextPtr& context)
{
    SendRequestCallback sendRequestCallback =
        [this](const PacketBuffer& packet)
    {
        return this->doConfigRequestAndGetReply(packet);
    };
    SendNoReplyRequestCallback sendNoReplyRequestCallback =
        [this](const PacketBuffer& packet)
    {
        this->doConfigNoReplyRequest(packet);
    };
    HandleDaqPacketCallback handleDaqPacketCallback =
        [this](PacketPtr&& packet, uint32_t signalNumericId)
    {
        // send packet using a temporary copy of the transport client
        // to allow safe disposal of the member variable during device removal.
        if (auto transportClientHandlerTemp = this->transportClientHandler; transportClientHandlerTemp)
        {
            transportClientHandlerTemp->sendStreamingPacket(signalNumericId, std::move(packet));
        }
    };
    DowngradePacketStreamingCallback downgradePacketStreamingCallback =
        [this](Int jsonSerializerVersion)
    {
        // use a temporary copy of the transport client
        // to allow safe disposal of the member variable during device removal.
        if (auto transportClientHandlerTemp = this->transportClientHandler; transportClientHandlerTemp)
        {
            transportClientHandlerTemp->downgradePacketStreamingServer(jsonSerializerVersion);
        }
    };
    configProtocolClient =
        std::make_unique<ConfigProtocolClient<NativeDeviceImpl>>(
            context,
            sendRequestCallback,
            sendNoReplyRequestCallback,
            handleDaqPacketCallback,
            nullptr,
            nullptr,
            downgradePacketStreamingCallback
        );

    // A running client call can outlive this helper, so the callbacks hold what they use instead of reading it through this
    ProcessConfigProtocolPacketCb receiveConfigPacketCb =
        [ioContext = processingIOContextPtr, deviceHelperWeak = weak_from_this()](PacketBuffer&& packetBuffer)
    {
        auto packetBufferPtr = std::make_shared<PacketBuffer>(std::move(packetBuffer));
        boost::asio::dispatch(
            *ioContext,
            [packetBufferPtr, deviceHelperWeak]()
            {
                if (auto deviceHelperSelf = deviceHelperWeak.lock())
                {
                    auto deviceSelf = deviceHelperSelf->deviceRef.assigned() ? deviceHelperSelf->deviceRef.getRef() : nullptr;
                    // if the device connection is in progress or completed and device is still alive
                    if (!deviceHelperSelf->deviceRef.assigned() || deviceSelf.assigned())
                        deviceHelperSelf->processConfigPacket(std::move(*packetBufferPtr));
                }
            }
        );
    };

    OnConnectionStatusChangedCallback transportConnectionStatusChangedCb =
        [ioContext = reconnectionProcessingIOContextPtr, deviceHelperWeak = weak_from_this()](const EnumerationPtr& status,
                                                                                              const StringPtr& statusMessage)
    {
        boost::asio::dispatch(
            *ioContext,
            [status, statusMessage, deviceHelperWeak]()
            {
                if (auto deviceHelperSelf = deviceHelperWeak.lock())
                {
                    auto deviceSelf = deviceHelperSelf->deviceRef.assigned() ? deviceHelperSelf->deviceRef.getRef() : nullptr;
                    if (deviceSelf.assigned())
                        deviceHelperSelf->transportConnectionStatusChangedHandler(status, statusMessage);
                }
            }
        );
    };

    transportClientHandler->setConfigHandlers(receiveConfigPacketCb,
                                              transportConnectionStatusChangedCb);
}

PacketBuffer NativeDeviceHelper::doConfigRequestAndGetReply(const PacketBuffer& reqPacket)
{
    auto reqId = reqPacket.getId();

    // future/promise mechanism is used since transport client works asynchronously
    // register the request first to ensure connection loss or device removal will be reported
    auto future = registerConfigRequest(reqId);

    // send packet using a temporary copy of the transport client
    // to allow safe disposal of the member variable during device removal.
    if (auto transportClientHandlerTemp = this->transportClientHandler; transportClientHandlerTemp)
    {
        transportClientHandlerTemp->sendConfigRequest(reqPacket);
    }
    else
    {
        unregisterConfigRequest(reqId);
        DAQ_THROW_EXCEPTION(ComponentRemovedException);
    }

    if (future.wait_for(configProtocolRequestTimeout) == std::future_status::ready)
    {
        return future.get();
    }
    else // std::future_status::timeout
    {
        unregisterConfigRequest(reqId);
        LOG_E("Native configuration protocol request id {} timed out", reqId);
        if (isConfigConnectionUsable())
        {
            DAQ_THROW_EXCEPTION(GeneralErrorException, "Native configuration protocol request id {} timed out", reqId);
        }
        else
        {
            DAQ_THROW_EXCEPTION(ConnectionLostException, "Native configuration protocol request id {} timed out due to disconnection", reqId);
        }
    }
}

std::future<PacketBuffer> NativeDeviceHelper::registerConfigRequest(uint64_t requestId)
{
    std::unique_lock lock(requestReplySync);
    throwIfConfigConnectionUnusable(lock);
    replyPackets.insert({requestId, std::promise<PacketBuffer>()});
    return replyPackets.at(requestId).get_future();
}

void NativeDeviceHelper::throwIfConfigConnectionUnusable([[maybe_unused]] const std::unique_lock<std::mutex>& requestReplyLock)
{
    assert(requestReplyLock.owns_lock() && requestReplyLock.mutex() == &requestReplySync);

    // using a thread id is a hacky way to disable all config requests
    // except those related to reconnection until reconnection is finished
    if (configConnectionError && std::this_thread::get_id() != reconnectionProcessingThreadId)
        throw *configConnectionError;
}

void NativeDeviceHelper::unregisterConfigRequest(uint64_t requestId)
{
    std::scoped_lock lock(requestReplySync);
    replyPackets.erase(requestId);
}

void NativeDeviceHelper::cancelPendingConfigRequests(const DaqException& e)
{
    std::scoped_lock lock(requestReplySync);
    configConnectionError = e;
    for (auto it = replyPackets.begin(); it != replyPackets.end(); )
    {
        auto& replyPromise = it->second;
        LOG_W("Cancel config request id {}: {}", it->first, e.what());
        replyPromise.set_exception(std::make_exception_ptr(e));
        it = replyPackets.erase(it);
    }
}

void NativeDeviceHelper::processConfigPacket(PacketBuffer&& packet)
{
    if (packet.getPacketType() == ServerNotification)
    {
        // notifications are applied once connected, held while connecting or reconnecting, and dropped otherwise
        if (acceptNotificationPackets)
        {
            // a malformed or unsupported notification must not tear down the client,
            // so failures are logged and the notification is dropped
            try
            {
                configProtocolClient->triggerNotificationPacket(packet);
            }
            catch (const std::exception& e)
            {
                LOG_E("Failed to process notification packet from server: {}\n{}\n", e.what(), packet.parseServerNotification());
#ifdef DS_CI_RUNNER
                throw;
#endif
            }
            catch (...)
            {
                LOG_E("Failed to process notification packet from server: \n{}\n", packet.parseServerNotification());
#ifdef DS_CI_RUNNER
                throw;
#endif
            }
        }
        else if (notificationsWhileConnecting)
        {
            notificationsWhileConnecting->push_back(std::move(packet));
        }
        else
        {
            LOG_W("Notification packet from server ignored: \n{}\n", packet.parseServerNotification());
        }
    }
    else
    {
        std::scoped_lock lock(requestReplySync);
        if(auto it = replyPackets.find(packet.getId()); it != replyPackets.end())
        {
            it->second.set_value(std::move(packet));
            replyPackets.erase(it);
        }
        else
        {
            LOG_E("Received reply for unknown request id {}, reply type {:#x} [{}]",
                packet.getId(),
                static_cast<uint8_t>(packet.getPacketType()),
                packet.getPacketType()
            );
        }
    }
}

void NativeDeviceHelper::doConfigNoReplyRequest(const config_protocol::PacketBuffer& reqPacket)
{
    sendConfigRequest(reqPacket);
}

void NativeDeviceHelper::sendConfigRequest(const config_protocol::PacketBuffer& reqPacket)
{
    {
        std::unique_lock lock(requestReplySync);
        throwIfConfigConnectionUnusable(lock);
    }

    // send packet using a temporary copy of the transport client
    // to allow safe disposal of the member variable during device removal.
    if (auto transportClientHandlerTemp = this->transportClientHandler; transportClientHandlerTemp)
    {
        transportClientHandlerTemp->sendConfigRequest(reqPacket);
    }
    else
    {
        DAQ_THROW_EXCEPTION(ComponentRemovedException);
    }
}

NativeDeviceImpl::NativeDeviceImpl(const config_protocol::ConfigProtocolClientCommPtr& configProtocolClientComm,
                                   const std::string& remoteGlobalId,
                                   const ContextPtr& ctx,
                                   const ComponentPtr& parent,
                                   const StringPtr& localId,
                                   const StringPtr& className)
    : Super(configProtocolClientComm, remoteGlobalId, ctx, parent, localId, className)
{
}

NativeDeviceImpl::~NativeDeviceImpl()
{
    disconnectAndCleanUp();
}

// INativeDevicePrivate
void NativeDeviceImpl::publishConnectionStatus(const EnumerationPtr& status, const StringPtr& statusMessage)
{
    // Called from the transport thread; the statuses are already gone when the device is being torn down
    const StringPtr statusName = "ConnectionStatus";
    ErrCode errCode = this->statusContainer.asPtr<IComponentStatusContainerPrivate>()->setStatusWithMessage(statusName, status, statusMessage);
    if (errCode == OPENDAQ_ERR_NOTFOUND)
    {
        daqClearErrorInfo();
        return;
    }
    checkErrorInfo(errCode);

    errCode = this->connectionStatusContainer->updateConnectionStatusWithMessage(deviceInfo.getConnectionString(), status, nullptr, statusMessage);
    if (errCode == OPENDAQ_ERR_NOTFOUND)
    {
        daqClearErrorInfo();
        return;
    }
    checkErrorInfo(errCode);
}

void NativeDeviceImpl::completeInitialization(std::shared_ptr<NativeDeviceHelper> deviceHelper, const StringPtr& connectionString)
{
    attachDeviceHelper(deviceHelper);
    this->connectionString = connectionString;
    updateDeviceInfo(connectionString);

    const auto statusInitValue = Enumeration("ConnectionStatusType", "Connected", this->context.getTypeManager());
    this->statusContainer.asPtr<IComponentStatusContainerPrivate>().addStatus("ConnectionStatus", statusInitValue);
    this->connectionStatusContainer.addConfigurationConnectionStatus(deviceInfo.getConnectionString(), statusInitValue);

    // Only a fully initialized device applies notifications
    this->deviceHelper->applyNotificationsReceivedWhileConnecting();
}

void NativeDeviceImpl::removed()
{
    if (this->deviceHelper)
        this->deviceHelper->closeConnectionOnRemoval();
    Super::removed();
}

ErrCode NativeDeviceImpl::setComponentConfig(IPropertyObject* config)
{
    OPENDAQ_RETURN_IF_FAILED(Super::setComponentConfig(config));

    if (!deviceHelper)
        return OPENDAQ_IGNORED;

    DeviceInfoPtr deviceInfo;
    OPENDAQ_RETURN_IF_FAILED(getInfo(&deviceInfo));

    ListPtr<IString> alternativeAddresses;
    const ErrCode errCode = collectAlternativeAddresses(componentConfig, 
                                                        deviceInfo,
                                                        CONST_NATIVE_CONFIG_ID, 
                                                        alternativeAddresses);
    OPENDAQ_RETURN_IF_FAILED(errCode);

    if (errCode == OPENDAQ_SUCCESS)
        deviceHelper->getTransportClientHandler()->setAlternativeAddresses(alternativeAddresses);

    return OPENDAQ_SUCCESS;
}

// retrieves the local configuration object without triggering an RPC call
ErrCode NativeDeviceImpl::getComponentConfig(IPropertyObject** config)
{
    OPENDAQ_PARAM_NOT_NULL(config);
    *config = this->componentConfig.addRefAndReturn();

    return OPENDAQ_SUCCESS;
}

bool NativeDeviceImpl::isAddedToLocalComponentTree()
{
    return true;
}

void NativeDeviceImpl::onRemoteUpdate(const SerializedObjectPtr& serialized)
{
    Super::onRemoteUpdate(serialized);

    // A remote update replaces the device info with the server's; restore this client's connection to it.
    if (!connectionString.assigned())
        return;

    // A reconnect may go through an alternative address, which the connection info then reports
    const auto transport = deviceHelper ? deviceHelper->getTransportClientHandler() : nullptr;
    updateDeviceInfo(transport ? ConnectionStringUtils::ReplaceHost(connectionString, transport->getHost()) : connectionString);
}

void NativeDeviceImpl::attachDeviceHelper(std::shared_ptr<NativeDeviceHelper> deviceHelper)
{
    this->deviceHelper = deviceHelper;
}

NativeStreamingClientHandlerPtr NativeDeviceHelper::getTransportClientHandler() const
{
    return transportClientHandler;
}

TransportOptionPtr NativeDeviceHelper::getTransportOption() const
{
    return transportOption;
}

void NativeDeviceImpl::disconnectAndCleanUp()
{
    if (this->deviceHelper)
        this->deviceHelper->closeConnectionOnRemoval();
}

void NativeDeviceImpl::updateDeviceInfo(const StringPtr& connectionString)
{
    uint16_t configProtocolVersion = clientComm->getProtocolVersion();

    DeviceInfoPtr deviceInfo;
    checkErrorInfo(getInfo(&deviceInfo));

    if (clientComm->getProtocolVersion() < 8)
    {
        auto changeableFields = List<IString>();
        if (deviceInfo.hasProperty("userName"))
            changeableFields.pushBack("userName");
        if (deviceInfo.hasProperty("location"))
            changeableFields.pushBack("location");
        
        auto newDeviceInfo = DeviceInfoWithChanegableFields(changeableFields);
        auto deviceInfoInternal = newDeviceInfo.asPtr<IPropertyObjectProtected>(true);
    
        for (const auto& prop : deviceInfo.getAllProperties())
        {
            const auto propName = prop.getName();
            if (!newDeviceInfo.hasProperty(propName))
                if (const auto internalProp = prop.asPtrOrNull<IPropertyInternal>(true); internalProp.assigned())
                    newDeviceInfo.addProperty(internalProp.clone());                

            if (const auto propValue = deviceInfo.getPropertyValue(propName); propValue.assigned())
                deviceInfoInternal->setProtectedPropertyValue(propName, propValue);
        }

        this->deviceInfo = deviceInfo = newDeviceInfo;
    }

    if (!deviceInfo.hasProperty("NativeConfigProtocolVersion"))
    {
        auto propBuilder = IntPropertyBuilder("NativeConfigProtocolVersion", clientComm->getProtocolVersion()).setReadOnly(true);
        deviceInfo.addProperty(propBuilder.build());
    }

    // Set the connection info for the device, at the port the connection uses, which the device config may have changed
    const TransportOptionPtr transportOption = deviceHelper ? deviceHelper->getTransportOption() : nullptr;
    const StringPtr connectedString =
        transportOption.assigned() ? ConnectionStringUtils::ReplacePort(connectionString, transportOption.getPort()) : connectionString;
    const auto host = ConnectionStringUtils::GetHost(connectionString);
    const auto addressInfo = AddressInfoBuilder().setAddress(host)
                                    .setReachabilityStatus(AddressReachabilityStatus::Reachable)
                                    .setType(ConnectionStringUtils::GetHostType(connectionString))
                                    .setConnectionString(connectedString)
                                    .build();

    ServerCapabilityConfigPtr connectionInfo = ServerCapability(CONST_NATIVE_CONFIG_ID,
                                                                CONST_NATIVE_CONFIG_ID,
                                                                ProtocolType::ConfigurationAndStreaming);
    connectionInfo.setConnectionType("TCP/IP")
                  .addAddress(host)
                  .setPrefix(CONST_NATIVE_CONFIG_PREFIX)
                  .setConnectionString(connectedString)
                  .setProtocolVersion(std::to_string(configProtocolVersion))
                  .addAddressInfo(addressInfo);

    // The connection info lists only the option the connection uses, at the port it is connected to
    if (transportOption.assigned())
    {
        auto options = Dict<IString, ITransportOption>();
        options.set(transportOption.getId(), transportOption);
        connectionInfo.setAvailableTransportOptions(options);
    }

    connectionInfo.freeze();

    auto deviceInfoProtected = deviceInfo.asPtr<IPropertyObjectProtected>(true);
    // The connection string stays the one the device was added with, so a saved configuration does not follow a failover
    deviceInfoProtected.setProtectedPropertyValue("connectionString", this->connectionString);
    deviceInfoProtected.setProtectedPropertyValue("configurationConnectionInfo", connectionInfo);
}

StringPtr ConnectionStringUtils::ReplaceHost(const StringPtr& url, const std::string& host)
{
    const std::string urlString = url;
    const std::string oldHost = GetHost(url);
    const auto pos = urlString.find(oldHost, urlString.find("://") + 3);
    const bool needsBrackets = host.find(':') != std::string::npos && host.front() != '[';
    const std::string newHost = needsBrackets ? "[" + host + "]" : host;
    return urlString.substr(0, pos) + newHost + urlString.substr(pos + oldHost.size());
}

StringPtr ConnectionStringUtils::GetHostType(const StringPtr& url)
{
    std::string urlString = url.toStdString();
    std::smatch match;

    if (std::regex_search(urlString, match, RegexIpv6Hostname))
        return String("IPv6");
    if (std::regex_search(urlString, match, RegexIpv4Hostname))
        return String("IPv4");
    DAQ_THROW_EXCEPTION(InvalidParameterException, "Host type not found in url: {}", url);
}

StringPtr ConnectionStringUtils::GetHost(const StringPtr& url)
{
    std::string urlString = url.toStdString();
    std::smatch match;

    if (std::regex_search(urlString, match, RegexIpv6Hostname))
        return String(match[2]);
    if (std::regex_search(urlString, match, RegexIpv4Hostname))
        return String(match[2]);
    DAQ_THROW_EXCEPTION(InvalidParameterException, "Host name not found in url: {}", url);
}

StringPtr ConnectionStringUtils::GetPort(const StringPtr& url)
{
    std::string urlString = url.toStdString();
    std::smatch match;

    std::string host = GetHost(url).toStdString();
    std::string suffix = urlString.substr(urlString.find(host) + host.size());

    Int port = opendaq_native_streaming_protocol::DEFAULT_PORT;

    if (std::regex_search(suffix, match, RegexPort))
        port = std::stoi(match[1]);

    return String(std::to_string(port));
}

StringPtr ConnectionStringUtils::GetPath(const StringPtr& url)
{
    std::string urlString = url.toStdString();

    std::string host = GetHost(url).toStdString();
    std::string suffix = urlString.substr(urlString.find(host) + host.size());
    auto pos = suffix.find("/");

    if (pos != std::string::npos)
    {
        return String(suffix.substr(pos));
    }
    else
    {
        return String("/");
    }
}

StringPtr ConnectionStringUtils::ReplacePort(const StringPtr& url, Int port)
{
    auto fields = utils::ConnectionStringFields::tryParse(url.toStdString());
    if (!fields.has_value() || !fields->port.has_value())
        return url;

    fields->port = static_cast<uint16_t>(port);
    return String(fields->toString());
}

END_NAMESPACE_OPENDAQ_NATIVE_STREAMING_CLIENT_MODULE
