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

#include <config_protocol/config_protocol.h>
#include <opendaq/component_deserialize_context_ptr.h>
#include <opendaq/device_ptr.h>
#include <opendaq/component_holder_ptr.h>
#include <opendaq/ids_parser.h>
#include <opendaq/deserialize_component_ptr.h>
#include <opendaq/mirrored_signal_private_ptr.h>
#include <config_protocol/config_client_object.h>
#include <coretypes/cloneable.h>
#include <coreobjects/core_event_args_factory.h>
#include <opendaq/custom_log.h>
#include <opendaq/component_private_ptr.h>
#include <config_protocol/config_protocol_streaming_producer.h>
#include <coreobjects/property_object_class_internal_ptr.h>
#include <coreobjects/property_object_class_ptr.h>
#include <opendaq/mirrored_input_port_private_ptr.h>
#include <algorithm>
#include <opendaq/component_update_context_ptr.h>

namespace daq::config_protocol
{

using SendRequestCallback = std::function<PacketBuffer(PacketBuffer&)>;
using SendNoReplyRequestCallback = std::function<void(PacketBuffer&)>;
using ServerNotificationReceivedCallback = std::function<bool(const BaseObjectPtr& obj)>;
using ComponentDeserializeCallback = std::function<ErrCode(ISerializedObject*, IBaseObject*, IFunction*, IBaseObject**)>;

using ConfigProtocolStreamingProducerPtr = std::shared_ptr<ConfigProtocolStreamingProducer>;

class ClientCommand
{
public:
    ClientCommand(const std::string& name);
    ClientCommand(const std::string& name, uint16_t minServerVersion);

    std::string getName() const;
    uint16_t getMinServerVersion() const;

private:
    std::string name;
    uint16_t minServerVersion;
};

class ConfigProtocolClientComm : public std::enable_shared_from_this<ConfigProtocolClientComm>
{
public:
    template <class TRootDeviceImpl>
    friend class ConfigProtocolClient;
    explicit ConfigProtocolClientComm(const ContextPtr& daqContext,
                                      SendRequestCallback sendRequestCallback,
                                      SendNoReplyRequestCallback sendNoReplyRequestCallback,
                                      const ConfigProtocolStreamingProducerPtr& streamingProducer,
                                      ComponentDeserializeCallback rootDeviceDeserializeCallback);

    void setPropertyValue(const std::string& globalId, const std::string& propertyName, const BaseObjectPtr& propertyValue);
    void setProtectedPropertyValue(const std::string& globalId, const std::string& propertyName, const BaseObjectPtr& propertyValue);
    void setPropertySelectionValue(const std::string& globalId, const std::string& propertyName, const BaseObjectPtr& propertyValue);

    BaseObjectPtr getPropertyValue(const std::string& globalId, const std::string& propertyName);
    BaseObjectPtr getSelectionValues(const std::string& globalId, const std::string& path, const std::string& propertyName);
    ListPtr<IBaseObject> getSuggestedValues(const std::string& globalId, const std::string& path, const std::string& propertyName);

    void clearPropertyValue(const std::string& globalId, const std::string& propertyName);
    void clearProtectedPropertyValue(const std::string& globalId, const std::string& propertyName);
    ComponentUpdateContextPtr update(const std::string& globalId, const std::string& serialized, const std::string& path, const ComponentUpdateContextPtr& context);
    BaseObjectPtr callProperty(const std::string& globalId, const std::string& propertyName, const BaseObjectPtr& params);
    void setAttributeValue(const std::string& globalId, const std::string& attributeName, const BaseObjectPtr& attributeValue);
    BaseObjectPtr getLastValue(const std::string& globalId);
    ListPtr<IBaseObject> getLastValueWithTimestamp(const std::string& globalId);
    void lock(const std::string& globalId);
    void unlock(const std::string& globalId);
    void forceUnlock(const std::string& globalId);
    void beginUpdate(const std::string& globalId, const std::string& path = "");
    void endUpdate(const std::string& globalId, const std::string& path = "", const ListPtr<IDict>& props = nullptr);
    void clearPropertyValues(const std::string& globalId, const std::string& path = "");

    DictPtr<IString, IFunctionBlockType> getAvailableFunctionBlockTypes(const std::string& globalId, uint16_t minServerVersion = 0);
    ComponentHolderPtr addFunctionBlock(const std::string& globalId,
                                        const StringPtr& typeId,
                                        const PropertyObjectPtr& config = nullptr,
                                        const ComponentPtr& parentComponent = nullptr,
                                        uint16_t minServerVersion = 0);
    void removeFunctionBlock(const std::string& globalId, const StringPtr& functionBlockLocalId, uint16_t minServerVersion = 0);

    uint64_t getTicksSinceOrigin(const std::string& globalId);
    ListPtr<IDeviceInfo> getAvailableDevices(const std::string& globalId);
    DictPtr<IString, IDeviceType> getAvailableDeviceTypes(const std::string& globalId);
    ComponentHolderPtr addDevice(const std::string& globalId,
                                 const StringPtr& connectionString,
                                 const PropertyObjectPtr& config,
                                 const ComponentPtr& parentComponent);
    DictPtr<IString, IComponentHolder> addDevices(const std::string& globalId,
                                                  const DictPtr<IString, IPropertyObject>& connectionArgs,
                                                  Bool doGetErrCodes,
                                                  Bool doGetErrorInfos,
                                                  const ComponentPtr& parentComponent);
    void removeDevice(const std::string& globalId, const StringPtr& deviceLocalId);
    void connectSignal(const std::string& globalId, const std::string& globaSignallId);
    void disconnectSignal(const std::string& globalId);
    BooleanPtr acceptsSignal(const std::string& globalId, const std::string& globaSignallId);
    ListPtr<IBoolean> acceptsSignals(const std::string& globalId, const ListPtr<IString>& globaSignallIdVector);
    DeviceInfoPtr getInfo(const std::string& globalId);
    TypeManagerPtr getTypeManager();
    ListPtr<ILogFileInfo> getLogFileInfos(const std::string& globalId);
    StringPtr getLog(const std::string& globalId, const StringPtr& id, Int size, Int offset);

    ListPtr<IString> getAvailableOperationModes(const std::string& globalId);
    void setOperationMode(const std::string& globalId, const StringPtr& modeType);
    void setOperationModeRecursive(const std::string& globalId, const StringPtr& modeType);
    StringPtr getOperationMode(const std::string& globalId);

    PropertyObjectPtr getComponentConfig(const std::string& globalId);
    PropertyObjectPtr getDefaultAddDeviceConfig(const std::string& globalId);
    AddDeviceConfigPtr createAddDeviceConfig(const std::string& globalId, const DeviceInfoPtr& info, const StringPtr& prefix);

    void startRecording(const std::string& globalId);
    void stopRecording(const std::string& globalId);
    BooleanPtr getIsRecording(const std::string& globalId);

    void enableDiscovery(const std::string& globalId);
    void disableDiscovery(const std::string& globalId);

    bool getConnected() const;
    ContextPtr getDaqContext();

    static SignalPtr findSignalByRemoteGlobalId(const DevicePtr& device, const std::string& remoteGlobalId);

    void setRootDevice(const DevicePtr& rootDevice);
    DevicePtr getRootDevice() const;

    void connectDomainSignals(const ComponentPtr& component);
    void connectInputPorts(const ComponentPtr& component);
    void disconnectExternalSignals();

    BaseObjectPtr deserializeConfigComponent(const StringPtr& typeId,
                                             const SerializedObjectPtr& serObj,
                                             const BaseObjectPtr& context,
                                             const FunctionPtr& factoryCallback);
    bool isComponentNested(const StringPtr& componentGlobalId);
    void connectExternalSignalToServerInputPort(const SignalPtr& signal,
                                                const StringPtr& inputPortRemoteGlobalId,
                                                const MirroredInputPortPrivatePtr& mirroredInputPortPrivate);
    void disconnectExternalSignalFromServerInputPort(const SignalPtr& signal,
                                                     const StringPtr& inputPortRemoteGlobalId,
                                                     const MirroredInputPortPrivatePtr& mirroredInputPortPrivate);
    void changeInputPortStreamingSource(const StringPtr& inputPortRemoteGlobalId,
                                        const MirroredInputPortPrivatePtr& mirroredInputPortPrivate);

    uint16_t getProtocolVersion() const;
    SerializerPtr createSerializer() const;

private:
    ContextPtr daqContext;
    std::atomic<uint64_t> id;
    SendRequestCallback sendRequestCallback;
    SendNoReplyRequestCallback sendNoReplyRequestCallback;
    ComponentDeserializeCallback rootDeviceDeserializeCallback;
    bool connected;
    WeakRefPtr<IDevice> rootDeviceRef;
    uint16_t protocolVersion;
    std::weak_ptr<ConfigProtocolStreamingProducer> streamingProducerRef;
    LoggerComponentPtr loggerComponent;

    void requireMinServerVersion(const ClientCommand& command);
    ComponentDeserializeContextPtr createDeserializeContext(const std::string& remoteGlobalId,
                                                            const ContextPtr& context,
                                                            const ComponentPtr& root = nullptr,
                                                            const ComponentPtr& parent = nullptr,
                                                            const StringPtr& localId = nullptr,
                                                            IntfID* intfID = nullptr);
    BaseObjectPtr createRpcRequest(const StringPtr& name, const ParamsDictPtr& params) const;
    StringPtr createRpcRequestJson(const StringPtr& name, const ParamsDictPtr& params);
    PacketBuffer createRpcRequestPacketBuffer(uint64_t id, const StringPtr& name, const ParamsDictPtr& params);
    PacketBuffer createNoReplyRpcRequestPacketBuffer(const StringPtr& name, const ParamsDictPtr& params);
    BaseObjectPtr parseRpcOrRejectReply(const StringPtr& jsonReply,
                                        const ComponentDeserializeContextPtr& context = nullptr,
                                        bool isGetRootDeviceReply = false);
    BaseObjectPtr parseRpcOrRejectReplyLocal(const StringPtr& jsonReply);
    static BaseObjectPtr getRpcReturnValue(const ParamsDictPtr& reply);
    uint64_t generateId();

    BaseObjectPtr sendComponentCommand(const StringPtr& globalId,
                                       const ClientCommand& command,
                                       ParamsDictPtr& params,
                                       const ComponentPtr& parentComponent = nullptr);
    BaseObjectPtr sendComponentCommand(const StringPtr& globalId,
                                       const ClientCommand& command,
                                       const ComponentPtr& parentComponent = nullptr);
    BaseObjectPtr sendComponentCommandInternal(const ClientCommand& command,
                                               const ParamsDictPtr& params,
                                               const ComponentPtr& parentComponent = nullptr,
                                               bool isGetRootDeviceCommand = false);
    BaseObjectPtr sendComponentCommandLocal(const StringPtr& globalId, const ClientCommand& command);
    BaseObjectPtr sendCommand(const ClientCommand& command, const ParamsDictPtr& params = nullptr);
    void sendNoReplyCommand(const ClientCommand& command, const ParamsDictPtr& params = nullptr);

    BaseObjectPtr requestRootDevice(const ComponentPtr& parentComponent);
    StringPtr requestSerializedRootDevice();

    static SignalPtr findSignalByRemoteGlobalIdWithComponent(const ComponentPtr& component, const std::string& remoteGlobalId);

    template <class Interface, class F>
    void forEachComponent(const ComponentPtr& component, const F& f);
    [[maybe_unused]]
    void setRemoteGlobalIds(const ComponentPtr& component, const StringPtr& parentRemoteId);

    void setProtocolVersion(uint16_t protocolVersion);
    std::tuple<uint32_t, StringPtr, StringPtr> getExternalSignalParams(const SignalPtr& signal,
                                                                       const ConfigProtocolStreamingProducerPtr& streamingProducer);
    StringPtr getSerializedSignal(const SignalPtr& signal);
};

using ConfigProtocolClientCommPtr = std::shared_ptr<ConfigProtocolClientComm>;

template <class TRootDeviceImpl>
class ConfigProtocolClient
{
public:
    // sendRequestCallback is called from this object when a request is available
    // it should send the packet and return reply packet
    //
    // serverNotificationReceivedCallback is used by external code if for any reason needs to preprocess
    // server notification. it should return false when the notification should be handled by the ConfigProtocolClient

    explicit ConfigProtocolClient(const ContextPtr& daqContext,
                                  const SendRequestCallback& sendRequestCallback,
                                  const SendNoReplyRequestCallback& sendNoReplyRequestCallback,
                                  const HandleDaqPacketCallback& handleDaqPacketCallback,
                                  const SendPreprocessedPacketsCallback& sendPreprocessedPacketsCb,
                                  const ServerNotificationReceivedCallback& serverNotificationReceivedCallback,
                                  const DowngradePacketStreamingCallback& downgradePacketStreamingCallback = nullptr);

    // called from client module
    DevicePtr connect(const ComponentPtr& parent = nullptr, uint16_t protocolVersion = GetLatestConfigProtocolVersion());
    // onServerTreeApplied runs after the server's tree is applied and before the client configuration is restored
    void reconnect(Bool restoreClientConfigOnReconnect, const std::function<void()>& onServerTreeApplied = nullptr);
    void disconnectExternalSignals();
    uint16_t getProtocolVersion() const;

    DevicePtr getDevice();
    ConfigProtocolClientCommPtr getClientComm();

    // called from transport layer when notification packet is available. This will call serverNotificationReceivedCallback and
    // triggerNotificationObject method
    void triggerNotificationPacket(const PacketBuffer& packet);

private:
    ContextPtr daqContext;
    SendRequestCallback sendRequestCallback;
    SendNoReplyRequestCallback sendNoReplyRequestCallback;
    ServerNotificationReceivedCallback serverNotificationReceivedCallback;
    DeserializerPtr deserializer;
    ConfigProtocolStreamingProducerPtr streamingProducer;
    DowngradePacketStreamingCallback downgradePacketStreamingCallback;

    ConfigProtocolClientCommPtr clientComm;
    
    ComponentPtr findComponent(std::string globalId);

    void protocolHandshake(uint16_t protocolVersion);
    void enumerateTypes();

    // this should handle server component updates
    void triggerNotificationObject(const BaseObjectPtr& object);
    CoreEventArgsPtr unpackCoreEvents(const CoreEventArgsPtr& args);
    void handleNonComponentEvent(const CoreEventArgsPtr& args) const;
    static bool IsSameTypeDefinition(const TypePtr& lhs, const TypePtr& rhs);
    void warnTypeDefinitionConflict(const StringPtr& typeName) const;
};

template<class TRootDeviceImpl>
ConfigProtocolClient<TRootDeviceImpl>::ConfigProtocolClient(const ContextPtr& daqContext,
                                                            const SendRequestCallback& sendRequestCallback,
                                                            const SendNoReplyRequestCallback& sendNoReplyRequestCallback,
                                                            const HandleDaqPacketCallback& handleDaqPacketCallback,
                                                            const SendPreprocessedPacketsCallback& sendPreprocessedPacketsCb,
                                                            const ServerNotificationReceivedCallback& serverNotificationReceivedCallback,
                                                            const DowngradePacketStreamingCallback& downgradePacketStreamingCallback)
    : daqContext(daqContext)
    , sendRequestCallback(sendRequestCallback)
    , serverNotificationReceivedCallback(serverNotificationReceivedCallback)
    , deserializer(JsonDeserializer())
    , streamingProducer(std::make_shared<ConfigProtocolStreamingProducer>(daqContext, handleDaqPacketCallback, sendPreprocessedPacketsCb))
    , downgradePacketStreamingCallback(downgradePacketStreamingCallback)
    , clientComm(
          std::make_shared<ConfigProtocolClientComm>(
              daqContext,
              sendRequestCallback,
              sendNoReplyRequestCallback,
              streamingProducer,
              [](ISerializedObject* serialized, IBaseObject* context, IFunction* factoryCallback, IBaseObject** obj)
              {
                  return TRootDeviceImpl::template Deserialize<TRootDeviceImpl>(serialized, context, factoryCallback, obj);
              }))
{
}

template<class TRootDeviceImpl>
void ConfigProtocolClient<TRootDeviceImpl>::protocolHandshake(uint16_t protocolVersion)
{
    auto getProtocolInfoRequestPacketBuffer = PacketBuffer::createGetProtocolInfoRequest(clientComm->generateId());
    const auto replyPacketBuffer = sendRequestCallback(getProtocolInfoRequestPacketBuffer);

    if (replyPacketBuffer.getPacketType() == PacketType::ConnectionRejected)
        clientComm->parseRpcOrRejectReply(replyPacketBuffer.parseConnectionRejectedReply(), nullptr);

    const std::set<uint16_t> supportedClientVersions = GetSupportedConfigProtocolVersions();

    uint16_t currentVersion;
    std::set<uint16_t> supportedServerVersions;
    replyPacketBuffer.parseProtocolInfoReply(currentVersion, supportedServerVersions);

    if (protocolVersion != GetLatestConfigProtocolVersion())
    {
        if (std::find(supportedClientVersions.begin(), supportedClientVersions.end(), protocolVersion) == supportedClientVersions.end())
            throw ConfigProtocolException("Protocol not supported on client");

        if (std::find(supportedServerVersions.begin(), supportedServerVersions.end(), protocolVersion) == supportedServerVersions.end())
            throw ConfigProtocolException("Protocol not supported on server");
    }
    else
    {
        std::set<uint16_t> commonVersions;
        std::set_intersection(supportedClientVersions.begin(),
                              supportedClientVersions.end(),
                              supportedServerVersions.begin(),
                              supportedServerVersions.end(),
                              std::inserter(commonVersions, commonVersions.begin()));

        if (commonVersions.empty())
            throw ConfigProtocolException("Cannot handshake a common protocol version");

        protocolVersion = *commonVersions.rbegin();
    }

    auto upgradeProtocolRequestPacketBuffer = PacketBuffer::createUpgradeProtocolRequest(clientComm->generateId(), protocolVersion);
    const auto upgradeProtocolReplyPacketBuffer = sendRequestCallback(upgradeProtocolRequestPacketBuffer);

    bool success;
    upgradeProtocolReplyPacketBuffer.parseProtocolUpgradeReply(success);

    if (!success)
        throw ConfigProtocolException("Protocol upgrade failed");

    clientComm->setProtocolVersion(protocolVersion);
    const auto loggerComponent = daqContext.getLogger().getOrAddComponent("ConfigProtocolClient");
    LOG_I("Config protocol version {} used", protocolVersion);

    // enable signal reading within basic client-to-device streaming
    if (protocolVersion < 18)
        streamingProducer->enableReading();

    // downgrade packet streaming serializer to version 1
    if (protocolVersion < 10 && downgradePacketStreamingCallback)
        downgradePacketStreamingCallback(1);
}

template<class TRootDeviceImpl>
uint16_t ConfigProtocolClient<TRootDeviceImpl>::getProtocolVersion() const
{
    return clientComm->getProtocolVersion();
}

template<class TRootDeviceImpl>
void ConfigProtocolClient<TRootDeviceImpl>::enumerateTypes()
{
    const auto localTypeManager = daqContext.getTypeManager();
    const TypeManagerPtr typeManager = clientComm->getTypeManager();
    const auto types = typeManager.getTypes();

    for (const auto& typeName : types)
    {
        auto type = typeManager.getType(typeName);
        try
        {
            if (localTypeManager.hasType(typeName))
            {
                if (IsSameTypeDefinition(localTypeManager.getType(typeName), type))
                {
                    const auto loggerComponent = daqContext.getLogger().getOrAddComponent("ConfigProtocolClient");
                    LOG_D("Type {} already exists in local type manager", typeName);
                }
                else
                {
                    warnTypeDefinitionConflict(typeName);
                }
                continue;
            }

            if (const auto typePtr = type.asPtrOrNull<IPropertyObjectClassInternal>(true); typePtr.assigned())
                type = typePtr.clone(localTypeManager);

            const ErrCode errCode = localTypeManager->addType(type);
            if (OPENDAQ_FAILED(errCode))
            {
                StringPtr message;
                const ErrCode err = daqGetErrorInfoMessage(&message);
                if (err == errCode)
                    daqClearErrorInfo();
                else
                    message = nullptr;

                const auto loggerComponent = daqContext.getLogger().getOrAddComponent("ConfigProtocolClient");
                LOG_W("Couldn't add type {} to local type manager: {}", type.getName(), message.assigned() ? message: "Unknown error");
            }
        }
        catch (const std::exception& e)
        {
            const auto loggerComponent = daqContext.getLogger().getOrAddComponent("ConfigProtocolClient");
            LOG_W("Couldn't add type {} to local type manager: {}", type.getName(), e.what());
        }
        catch (...)
        {
            const auto loggerComponent = daqContext.getLogger().getOrAddComponent("ConfigProtocolClient");
            LOG_W("Couldn't add type {} to local type manager!", type.getName());
        }
    }
}

template<class TRootDeviceImpl>
void ConfigProtocolClient<TRootDeviceImpl>::reconnect(Bool restoreClientConfigOnReconnect, const std::function<void()>& onServerTreeApplied)
{
    if (!clientComm->getConnected())
        throw ConfigProtocolException("The 'reconnect' called without a prior successful 'connect' call.");

    auto rootDevice = clientComm->getRootDevice();
    if (!rootDevice.assigned())
        DAQ_THROW_EXCEPTION(NotAssignedException, "Root device is not assigned.");

    protocolHandshake(clientComm->getProtocolVersion());
    enumerateTypes();

    const bool restoreLocalConfig = restoreClientConfigOnReconnect && !rootDevice.isLocked();
    StringPtr serializedClientRootDevice;
    if (restoreLocalConfig)
    {
        const auto serializer = clientComm->createSerializer();
        rootDevice.asPtr<IUpdatable>().serializeForUpdate(serializer);
        serializedClientRootDevice = serializer.getOutput();
    }

    const StringPtr serializedServerRootDevice = clientComm->requestSerializedRootDevice();

    auto dict = Dict<IString, IBaseObject>();
    dict.set("SerializedComponent", serializedServerRootDevice);

    auto args = CoreEventArgs(CoreEventId::ComponentUpdateEnd, nullptr, dict);
    rootDevice.asPtr<IConfigClientObject>()->handleRemoteCoreEvent(rootDevice, args);

    if (onServerTreeApplied)
        onServerTreeApplied();

    if (restoreLocalConfig)
    {
        const auto deserializer = JsonDeserializer();
        deserializer.update(rootDevice.asPtr<IUpdatable>(), serializedClientRootDevice);
    }
}

template<class TRootDeviceImpl>
void ConfigProtocolClient<TRootDeviceImpl>::disconnectExternalSignals()
{
    clientComm->disconnectExternalSignals();
}

template<class TRootDeviceImpl>
DevicePtr ConfigProtocolClient<TRootDeviceImpl>::connect(const ComponentPtr& parent, uint16_t protocolVersion)
{
    protocolHandshake(protocolVersion);
    enumerateTypes();

    const ComponentHolderPtr deviceHolder = clientComm->requestRootDevice(parent);
    auto device = deviceHolder.getComponent();
    device.asPtr<IComponentPrivate>(true).setComponentConfig(nullptr);

    clientComm->setRootDevice(device);
    clientComm->connectDomainSignals(device);
    clientComm->connectInputPorts(device);

    clientComm->connected = true;

    return device;
}

template<class TRootDeviceImpl>
DevicePtr ConfigProtocolClient<TRootDeviceImpl>::getDevice()
{
    return clientComm->getRootDevice();
}

template<class TRootDeviceImpl>
ConfigProtocolClientCommPtr ConfigProtocolClient<TRootDeviceImpl>::getClientComm()
{
    return clientComm;
}

template<class TRootDeviceImpl>
void ConfigProtocolClient<TRootDeviceImpl>::triggerNotificationPacket(const PacketBuffer& packet)
{
    const auto json = packet.parseServerNotification();

    const auto deserializeContext = clientComm->createDeserializeContext(std::string{}, daqContext, clientComm->getRootDevice(), nullptr, nullptr, nullptr);
    const auto obj = deserializer.deserialize(json, deserializeContext,
                                              [this](const StringPtr& typeId, const SerializedObjectPtr& object, const BaseObjectPtr& context, const FunctionPtr& factoryCallback)
                                              {
                                                  return clientComm->deserializeConfigComponent(typeId, object, context, factoryCallback);
                                              });
    // handle notifications in callback provided in constructor
    const bool processed = serverNotificationReceivedCallback ? serverNotificationReceivedCallback(obj) : false;
    // if callback not processed by callback, process it internally
    if (!processed)
        triggerNotificationObject(obj);
}

template<class TRootDeviceImpl>
ComponentPtr ConfigProtocolClient<TRootDeviceImpl>::findComponent(std::string globalId)
{
    auto rootDevice = clientComm->getRootDevice();
    if (!rootDevice.assigned())
        DAQ_THROW_EXCEPTION(NotAssignedException, "Root device is not assigned.");

    if (globalId.empty())
        return nullptr;

    globalId.erase(globalId.begin(), globalId.begin() + rootDevice.getLocalId().getLength() + 1);
    if (globalId.find_first_of('/') == 0)
        globalId.erase(globalId.begin(), globalId.begin() + 1);

    return rootDevice.findComponent(globalId);
}

template<class TRootDeviceImpl>
void ConfigProtocolClient<TRootDeviceImpl>::triggerNotificationObject(const BaseObjectPtr& object)
{
    ListPtr<IBaseObject> packedEvent = object.asPtrOrNull<IList>();
    if (!packedEvent.assigned() || packedEvent.getCount() % 2 != 0)
        return;

    for (SizeT i = 0; i < packedEvent.getCount(); i += 2)
    {
        const ComponentPtr component = findComponent(packedEvent[i]);
        const CoreEventArgsPtr argsPtr = unpackCoreEvents(packedEvent[i + 1]);
        if (component.assigned())
        {
            component.asPtr<IConfigClientObject>()->handleRemoteCoreEvent(component, argsPtr);
        }
        else
        {
            try
            {
                handleNonComponentEvent(argsPtr);
            }
            catch([[maybe_unused]] const std::exception& e)
            {
                const auto loggerComponent = daqContext.getLogger().getOrAddComponent("ConfigProtocolClient");
                LOG_D("Failed to handle non-component event {}: {}", argsPtr.getEventName(), e.what());
            }
            catch(...)
            {
                const auto loggerComponent = daqContext.getLogger().getOrAddComponent("ConfigProtocolClient");
                LOG_D("Failed to handle non-component event {}", argsPtr.getEventName());
            }
        }
    }
}

template <class TRootDeviceImpl>
void ConfigProtocolClient<TRootDeviceImpl>::handleNonComponentEvent(const CoreEventArgsPtr& args) const
{
    const auto params = args.getParameters();
    switch (static_cast<CoreEventId>(args.getEventId()))
    {
        case CoreEventId::TypeAdded:
        {
            const TypePtr type = params.get("Type");
            const auto typeManager = daqContext.getTypeManager();
            const auto typeName = type.getName();

            if (!typeManager.hasType(typeName))
            {
                typeManager.addType(type);
                break;
            }

            // Deserializing the event normally registers the type already, unless one of the same name
            // was registered from another source (a locally loaded module or another connected device).
            if (!IsSameTypeDefinition(typeManager.getType(typeName), type))
                warnTypeDefinitionConflict(typeName);
            break;
        }
        case CoreEventId::TypeRemoved:
            daqContext.getTypeManager().removeType(params.get("TypeName"));
            break;
        default:
            break;
    }
}

template <class TRootDeviceImpl>
bool ConfigProtocolClient<TRootDeviceImpl>::IsSameTypeDefinition(const TypePtr& lhs, const TypePtr& rhs)
{
    if (lhs == rhs)
        return true;

    // A property object class compares by pointer, so classes are compared by their serialized definitions
    const auto lhsClass = lhs.asPtrOrNull<IPropertyObjectClass>(true);
    const auto rhsClass = rhs.asPtrOrNull<IPropertyObjectClass>(true);
    if (!lhsClass.assigned() || !rhsClass.assigned())
        return false;

    const auto serializer = JsonSerializer();
    lhsClass.serialize(serializer);
    const auto lhsDefinition = serializer.getOutput();

    serializer.reset();
    rhsClass.serialize(serializer);
    return lhsDefinition == serializer.getOutput();
}

template <class TRootDeviceImpl>
void ConfigProtocolClient<TRootDeviceImpl>::warnTypeDefinitionConflict(const StringPtr& typeName) const
{
    const auto loggerComponent = daqContext.getLogger().getOrAddComponent("ConfigProtocolClient");
    LOG_W("Type {} received from the server differs from the local definition; the local definition is kept", typeName);
}

template<class TRootDeviceImpl>
CoreEventArgsPtr ConfigProtocolClient<TRootDeviceImpl>::unpackCoreEvents(const CoreEventArgsPtr& args)
{
    BaseObjectPtr cloned;
    checkErrorInfo(args.getParameters().asPtr<ICloneable>()->clone(&cloned));
    DictPtr<IString, IBaseObject> dict = cloned;

    if (dict.hasKey("Signal"))
    {
        const auto globalId = dict.get("Signal");
        dict.set("Signal", findComponent(globalId));
    }

    if (dict.hasKey("DomainSignal"))
    {
        const auto globalId = dict.get("DomainSignal");
        dict.set("DomainSignal", findComponent(globalId));
    }

    if (dict.hasKey("RelatedSignals"))
    {
        ListPtr<ISignal> signals = List<ISignal>();
        const ListPtr<IString> relatedSignals = dict.get("RelatedSignals");
        for (const auto& id : relatedSignals)
            signals.pushBack(findComponent(id));
        dict.set("RelatedSignals", signals);
    }

    if (dict.hasKey("Component"))
    {
        const ComponentHolderPtr compHolder = dict.get("Component");
        const ComponentPtr comp = compHolder.getComponent();

        dict.set("Component", comp);
    }

    return CoreEventArgs(static_cast<CoreEventId>(args.getEventId()), args.getEventName(), dict);
}

}
