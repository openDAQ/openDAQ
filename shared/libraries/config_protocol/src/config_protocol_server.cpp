#include <config_protocol/config_protocol_server.h>
#include <coreobjects/property_object_protected_ptr.h>
#include <opendaq/ids_parser.h>
#include <config_protocol/config_server_component.h>
#include <config_protocol/config_server_device.h>
#include <config_protocol/config_server_input_port.h>
#include <config_protocol/config_server_signal.h>
#include <coreobjects/core_event_args_factory.h>
#include <coretypes/cloneable.h>
#include <config_protocol/config_server_access_control.h>
#include <opendaq/custom_log.h>
#include <opendaq/remote_operation_scope.h>
#include <config_protocol/config_server_recorder.h>
#include <config_protocol/config_mirrored_ext_sig_impl.h>
#include <config_protocol/config_server_server.h>
#include <utility>
#include <vector>

namespace daq::config_protocol
{

ComponentFinderRootDevice::ComponentFinderRootDevice(DevicePtr rootDevice)
    : rootDevice(std::move(rootDevice))
{
}

ComponentPtr ComponentFinderRootDevice::findComponentInternal(const ComponentPtr& component, const std::string& id)
{
    std::string startStr;
    std::string restStr;
    const bool hasSubComponentStr = IdsParser::splitRelativeId(id, startStr, restStr);
    if (!hasSubComponentStr)
        startStr = id;

    const auto folder = component.asPtrOrNull<IFolder>(true);
    if (!folder.assigned())
        return nullptr;

    ComponentPtr subComponent;
    const auto errCode = folder->getItem(String(startStr), &subComponent);
    if (OPENDAQ_SUCCEEDED(errCode))
    {
        if (hasSubComponentStr)
            return findComponentInternal(subComponent, restStr);
    }
    else if (errCode == OPENDAQ_ERR_NOTFOUND)
    {
        daqClearErrorInfo();
    }
    else
        checkErrorInfo(errCode);

    return subComponent;
}

ComponentPtr ComponentFinderRootDevice::findComponent(const std::string& globalId)
{         
    if (globalId.find("/") != 0)
        DAQ_THROW_EXCEPTION(InvalidParameterException, "Global id must start with /");

    const std::string globalIdWithoutSlash = globalId.substr(1);

    std::string startStr;
    std::string restStr;
    const bool hasSubComponentStr = IdsParser::splitRelativeId(globalIdWithoutSlash, startStr, restStr);
    if (!hasSubComponentStr)
    {
        if (globalIdWithoutSlash == rootDevice.getLocalId())
            return rootDevice;
        return nullptr;
    }

    if (startStr == rootDevice.getLocalId())
        return findComponentInternal(rootDevice, restStr);

    return nullptr;
}

ConfigProtocolServer::ConfigProtocolServer(DevicePtr rootDevice,
                                           NotificationReadyCallback notificationReadyCallback,
                                           const UserPtr& user,
                                           ClientType connectionType,
                                           const FolderConfigPtr& externalSignalsFolder)
    : rootDevice(std::move(rootDevice))
    , daqContext(this->rootDevice.getContext())
    , notificationReadyCallback(std::move(notificationReadyCallback))
    , deserializer(JsonDeserializer())
    , componentFinder(std::make_unique<ComponentFinderRootDevice>(this->rootDevice))
    , user(user)
    , connectionType(connectionType)
    , protocolVersion(0)
    , supportedServerVersions(std::set<uint16_t>({17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27}))
    , streamingConsumer(this->daqContext, externalSignalsFolder)
{
    assert(user.assigned());

    const auto listSerializer = JsonSerializer();
    List<IBaseObject>().serialize(listSerializer);
    emptyCoreEventList = listSerializer.getOutput().toStdString();

    buildRpcDispatchStructure();

    if (daqContext.assigned())
        daqContext.getOnCoreEvent() += event(this, &ConfigProtocolServer::coreEventCallback);
}

ConfigProtocolServer::~ConfigProtocolServer()
{
    if (daqContext.assigned())
        daqContext.getOnCoreEvent() -= event(this, &ConfigProtocolServer::coreEventCallback);
}

template <class SmartPtr>
void ConfigProtocolServer::addHandler(const std::string& name, const RpcHandlerFunction<SmartPtr>& handler)
{
    auto wrappedHandler = [this, handler](const ParamsDictPtr& params)
    {
        RpcContext context;
        context.protocolVersion = this->protocolVersion;
        context.user = this->user;
        context.connectionType = this->connectionType;

        const auto componentGlobalId = static_cast<std::string>(params.getOrDefault("ComponentGlobalId", ""));
        const auto component = findComponent(componentGlobalId);

        if (!component.assigned())
            DAQ_THROW_EXCEPTION(NotFoundException, "Component not found {}", componentGlobalId);

        const auto componentPtr = component.asPtr<typename SmartPtr::DeclaredInterface>();
        return handler(context, componentPtr, params);
    };

    rpcDispatch.insert({name, wrappedHandler});
}

void ConfigProtocolServer::buildRpcDispatchStructure()
{
    using namespace std::placeholders;

    rpcDispatch.insert({"GetComponent", std::bind(&ConfigProtocolServer::getComponent, this,  _1)});
    rpcDispatch.insert({"GetTypeManager", std::bind(&ConfigProtocolServer::getTypeManager, this, _1)});
    rpcDispatch.insert({"GetSerializedRootDevice", std::bind(&ConfigProtocolServer::getSerializedRootDevice, this,  _1)});
    rpcDispatch.insert({"RemoveExternalSignals", std::bind(&ConfigProtocolServer::removeExternalSignals, this,  _1)});

    addHandler<ComponentPtr>("SetPropertyValue", &ConfigServerComponent::setPropertyValue);
    addHandler<ComponentPtr>("GetPropertyValue", &ConfigServerComponent::getPropertyValue);
    addHandler<ComponentPtr>("SetProtectedPropertyValue", &ConfigServerComponent::setProtectedPropertyValue);
    addHandler<ComponentPtr>("SetPropertySelectionValue", &ConfigServerComponent::setPropertySelectionValue);
    addHandler<ComponentPtr>("ClearPropertyValue", &ConfigServerComponent::clearPropertyValue);
    addHandler<ComponentPtr>("ClearProtectedPropertyValue", &ConfigServerComponent::clearProtectedPropertyValue);
    addHandler<ComponentPtr>("GetSuggestedValues", &ConfigServerComponent::getSuggestedValues);
    addHandler<ComponentPtr>("GetSelectionValues", &ConfigServerComponent::getSelectionValues);
    addHandler<ComponentPtr>("CallProperty", &ConfigServerComponent::callProperty);
    addHandler<ComponentPtr>("BeginUpdate", &ConfigServerComponent::beginUpdate);
    addHandler<ComponentPtr>("EndUpdate", &ConfigServerComponent::endUpdate);
    addHandler<ComponentPtr>("SetAttributeValue", &ConfigServerComponent::setAttributeValue);
    addHandler<ComponentPtr>("Update", &ConfigServerComponent::update);
    addHandler<ComponentPtr>("ClearPropertyValues", &ConfigServerComponent::clearPropertyValues);
    
    addHandler<ComponentPtr>("GetAvailableFunctionBlockTypes", &ConfigServerComponent::getAvailableFunctionBlockTypes);
    addHandler<ComponentPtr>("AddFunctionBlock", &ConfigServerComponent::addFunctionBlock);
    addHandler<ComponentPtr>("RemoveFunctionBlock", &ConfigServerComponent::removeFunctionBlock);
    addHandler<ComponentPtr>("GetComponentConfig", &ConfigServerComponent::getComponentConfig);

    addHandler<DevicePtr>("GetInfo", &ConfigServerDevice::getInfo);
    addHandler<DevicePtr>("GetTicksSinceOrigin", &ConfigServerDevice::getTicksSinceOrigin);
    addHandler<DevicePtr>("Lock", &ConfigServerDevice::lock);
    addHandler<DevicePtr>("Unlock", &ConfigServerDevice::unlock);
    addHandler<DevicePtr>("ForceUnlock", &ConfigServerDevice::forceUnlock);
    addHandler<DevicePtr>("getLogFileInfos", &ConfigServerDevice::getLogFileInfos);
    addHandler<DevicePtr>("AddDevice", &ConfigServerDevice::addDevice);
    addHandler<DevicePtr>("AddDevices", &ConfigServerDevice::addDevices);
    addHandler<DevicePtr>("RemoveDevice", &ConfigServerDevice::removeDevice);
    addHandler<DevicePtr>("GetAvailableDeviceTypes", &ConfigServerDevice::getAvailableDeviceTypes);
    addHandler<DevicePtr>("GetLog", &ConfigServerDevice::getLog);
    addHandler<DevicePtr>("GetAvailableDevices", &ConfigServerDevice::getAvailableDevices);
    addHandler<DevicePtr>("SetPropertyValue", &ConfigServerDevice::setPropertyValue);
    addHandler<DevicePtr>("SetProtectedPropertyValue", &ConfigServerDevice::setProtectedPropertyValue);
    addHandler<DevicePtr>("GetAvailableOperationModes", &ConfigServerDevice::getAvailableOperationModes);
    addHandler<DevicePtr>("SetOperationMode", &ConfigServerDevice::setOperationMode);
    addHandler<DevicePtr>("SetOperationModeRecursive", &ConfigServerDevice::setOperationModeRecursive);
    addHandler<DevicePtr>("GetOperationMode", &ConfigServerDevice::getOperationMode);
    addHandler<DevicePtr>("GetDefaultAddDeviceConfig", &ConfigServerDevice::getDefaultAddDeviceConfig);
    addHandler<DevicePtr>("CreateAddDeviceConfig", &ConfigServerDevice::createAddDeviceConfig);

    addHandler<SignalPtr>("GetLastValue", &ConfigServerSignal::getLastValue);
    addHandler<SignalPtr>("GetLastValueWithTimestamp", &ConfigServerSignal::getLastValueWithTimestamp);

    addHandler<InputPortPtr>("ConnectSignal", std::bind(&ConfigProtocolServer::connectSignal, this, _1, _2, _3));
    addHandler<InputPortPtr>("ConnectExternalSignal", std::bind(&ConfigProtocolServer::connectExternalSignal, this, _1, _2, _3));
    addHandler<InputPortPtr>("ChangeInputPortStreamingSource", std::bind(&ConfigProtocolServer::changeInputPortStreamingSource, this, _1, _2, _3));
    addHandler<InputPortPtr>("DisconnectSignal", &ConfigServerInputPort::disconnect);
    addHandler<InputPortPtr>("AcceptsSignal", std::bind(&ConfigProtocolServer::acceptsSignal, this, _1, _2, _3));
    addHandler<InputPortPtr>("AcceptsSignals", std::bind(&ConfigProtocolServer::acceptsSignals, this, _1, _2, _3));

    addHandler<RecorderPtr>("StartRecording", &ConfigServerRecorder::startRecording);
    addHandler<RecorderPtr>("StopRecording", &ConfigServerRecorder::stopRecording);
    addHandler<RecorderPtr>("GetIsRecording", &ConfigServerRecorder::getIsRecording);

    addHandler<ServerPtr>("EnableDiscovery", &ConfigServerServer::enableDiscovery);
    addHandler<ServerPtr>("DisableDiscovery", &ConfigServerServer::disableDiscovery);
}

PacketBuffer ConfigProtocolServer::processRequestAndGetReply(const PacketBuffer& packetBuffer)
{
    return processPacketAndGetReply(packetBuffer);
}

PacketBuffer ConfigProtocolServer::processRequestAndGetReply(void* mem)
{
    const PacketBuffer packetBuffer(mem, false);
    return processPacketAndGetReply(packetBuffer);
}

PacketBuffer ConfigProtocolServer::generateConnectionRejectedReply(uint64_t requestId,
                                                                   ErrCode errCode,
                                                                   const StringPtr& message,
                                                                   const SerializerPtr& serializer)
{
    assert(OPENDAQ_FAILED(errCode));

    const auto jsonReply = prepareErrorResponse(errCode, message, serializer);

    auto reply = PacketBuffer::createConnectionRejectedReply(requestId, jsonReply.getCharPtr(), jsonReply.getLength());
    return reply;
}

void ConfigProtocolServer::processNoReplyRequest(const PacketBuffer& packetBuffer)
{
    processNoReplyPacket(packetBuffer);
}

void ConfigProtocolServer::processNoReplyRequest(void* mem)
{
    const PacketBuffer packetBuffer(mem, false);
    processNoReplyPacket(packetBuffer);
}

void ConfigProtocolServer::sendNotification(const char* json, const size_t jsonSize) const
{
    if (notificationReadyCallback)
    {
        const auto packet = PacketBuffer::createServerNotification(json, jsonSize);
        notificationReadyCallback(packet);
    }
}

void ConfigProtocolServer::sendNotification(const BaseObjectPtr& obj)
{
    StringPtr jsonStr;
    try
    {
        const auto serializer = createSerializer();
        obj.serialize(serializer);

        jsonStr = serializer.getOutput();
    }
    catch (const std::exception& e)
    {
        auto loggerComponent = daqContext.getLogger().getOrAddComponent("ConfigProtocolServer");
        LOG_W("Notification object serialization failed: {}", e.what());
    }

    if (jsonStr.assigned())
        sendNotification(jsonStr.getCharPtr(), jsonStr.getLength());
}

void ConfigProtocolServer::setComponentFinder(std::unique_ptr<IComponentFinder>& componentFinder)
{
    this->componentFinder = std::move(componentFinder);
}

std::unique_ptr<IComponentFinder>& ConfigProtocolServer::getComponentFinder()
{
    return componentFinder;
}

DevicePtr ConfigProtocolServer::getRootDevice()
{
    return rootDevice;
}

PacketBuffer ConfigProtocolServer::processPacketAndGetReply(const PacketBuffer& packetBuffer)
{
    const auto requestId = packetBuffer.getId();
    switch (packetBuffer.getPacketType())
    {
        case PacketType::GetProtocolInfo:
            {
                packetBuffer.parseProtocolInfoRequest();
                auto reply = PacketBuffer::createGetProtocolInfoReply(requestId, 0, supportedServerVersions);
                return reply;
            }
        case PacketType::UpgradeProtocol:
            {
                uint16_t version;
                packetBuffer.parseProtocolUpgradeRequest(version);
                auto reply = PacketBuffer::createUpgradeProtocolReply(requestId, supportedServerVersions.find(version) != supportedServerVersions.end());
                setProtocolVersion(version);
                return reply;
            }
        case PacketType::Rpc:
            {
                const auto jsonRequest = packetBuffer.parseRpcRequestOrReply();
                const auto jsonReply = processRpcAndGetReply(jsonRequest);

                try
                {
                    auto reply = PacketBuffer::createRpcRequestOrReply(requestId, jsonReply.getCharPtr(), jsonReply.getLength());
                    return reply;
                }
                catch (const std::exception& e)
                {
                    auto serializer = createSerializer();
                    const auto errorReply = prepareErrorResponse(OPENDAQ_ERR_GENERALERROR, e.what(), serializer);
                    return PacketBuffer::createRpcRequestOrReply(requestId, errorReply.getCharPtr(), errorReply.getLength());
                }
            }
        default:
            auto reply = PacketBuffer::createInvalidRequestReply(requestId);
            return reply;
    }
}

void ConfigProtocolServer::processNoReplyPacket(const PacketBuffer& packetBuffer)
{
    const auto jsonRequest = packetBuffer.parseNoReplyRpcRequest();
    processNoReplyRpc(jsonRequest);
}

StringPtr ConfigProtocolServer::processRpcAndGetReply(const StringPtr& jsonStr)
{
    auto serializer = createSerializer();

    try
    {
        auto retObj = Dict<IString, IBaseObject>();

        const auto obj = deserializer.deserialize(jsonStr, daqContext.getTypeManager());
        const DictPtr<IString, IBaseObject> dictObj = obj.asPtr<IDict>(true);

        const auto funcName = dictObj.get("Name");
        ParamsDictPtr funcParams = dictObj.getOrDefault("Params");

        const auto retValue = callRpc(funcName, funcParams);

        retObj.set("ErrorCode", OPENDAQ_SUCCESS);
        if (retValue.assigned())
            retObj.set("ReturnValue", retValue);

        retObj.serialize(serializer);
        return serializer.getOutput();
    }
    catch (const daq::DaqException& e)
    {
        return prepareErrorResponse(e.getErrCode(), e.what(), serializer);
    }
    catch (const std::exception& e)
    {
        return prepareErrorResponse(OPENDAQ_ERR_GENERALERROR, e.what(), serializer);
    }

    return prepareErrorResponse(OPENDAQ_ERR_GENERALERROR, "General error during serialization", serializer);
}

StringPtr ConfigProtocolServer::prepareErrorResponse(Int errorCode, const StringPtr& message, const SerializerPtr& serializer)
{
    auto errorObject = Dict<IString, IBaseObject>();
    errorObject.set("ErrorCode", errorCode);
    errorObject.set("ErrorMessage", message);

    serializer.reset();
    errorObject.serialize(serializer);
    return serializer.getOutput();
}

void ConfigProtocolServer::processNoReplyRpc(const StringPtr& jsonStr)
{
    StringPtr funcName;
    try
    {
        const auto obj = deserializer.deserialize(jsonStr, daqContext.getTypeManager());
        const DictPtr<IString, IBaseObject> dictObj = obj.asPtr<IDict>(true);

        funcName = dictObj.get("Name");
        ParamsDictPtr funcParams = dictObj.getOrDefault("Params");

        callRpc(funcName, funcParams);
    }
    catch (const std::exception& e)
    {
        auto loggerComponent = daqContext.getLogger().getOrAddComponent("ConfigProtocolServer");
        LOG_W("RPC call {} failed with: {}", funcName.assigned() ? funcName : "not recognized", e.what());
    }
}

BaseObjectPtr ConfigProtocolServer::callRpc(const StringPtr& name, const ParamsDictPtr& params)
{
    const auto it = rpcDispatch.find(name.toStdString());
    if (it == rpcDispatch.end())
        throw ConfigProtocolException(fmt::format("Invalid function call: {}", name));

    const RemoteOperationScope remoteOperationScope;
    // For every protocol version, as the events of an RPC are sent before its reply also to a client that gets them one by one
    RpcScopeTracker rpcScopeTracker(*this);
    return it->second(params);
}

ComponentPtr ConfigProtocolServer::findComponent(const std::string& componentGlobalId) const
{
    ComponentPtr component;
    if (componentGlobalId == "//root")
        component = rootDevice;
    else
        component = componentFinder->findComponent(componentGlobalId);
    return component;
}

BaseObjectPtr ConfigProtocolServer::getComponent(const ParamsDictPtr& params) const
{
    const auto componentGlobalId = static_cast<std::string>(params.getOrDefault("ComponentGlobalId", ""));
    const auto component = findComponent(componentGlobalId);

    if (!component.assigned())
        DAQ_THROW_EXCEPTION(NotFoundException, "Component not found {}", componentGlobalId);

    ConfigServerAccessControl::protectObject(component, user, Permission::Read);
    return ComponentHolder(component);
}

BaseObjectPtr ConfigProtocolServer::getSerializedRootDevice(const ParamsDictPtr& params)
{
    ConfigServerAccessControl::protectObject(rootDevice, user, Permission::Read);

    auto serializer = createSerializer();
    rootDevice.serialize(serializer);

    return serializer.getOutput();
}

BaseObjectPtr ConfigProtocolServer::connectSignal(const RpcContext& context, const InputPortPtr& inputPort, const ParamsDictPtr& params)
{
    const StringPtr signalId = params.get("SignalId");
    const SignalPtr signal = findComponent(signalId);
    if (signal.assigned() && streamingConsumer.isExternalSignal(signal))
        DAQ_THROW_EXCEPTION(InvalidParameterException, "Mirrored external signal cannot be connected to server input port");
    return ConfigServerInputPort::connect(context, inputPort, signal, params);
}

BaseObjectPtr ConfigProtocolServer::connectExternalSignal(const RpcContext& context,
                                                          const InputPortPtr& inputPort,
                                                          const ParamsDictPtr& params)
{

    // verifies that access to input port is granted for current user before creating mirrored signals
    ConfigServerInputPort::access(context, inputPort);

    const MirroredSignalConfigPtr externalSignal = streamingConsumer.getOrAddExternalSignal(params);
    if (protocolVersion >= 18)
    {
        const StringPtr activeStreamingProtocolId = params.get("ActiveStreamingProtocolId");
        const StringPtr activeStreamingSourceDeviceId = params.get("ActiveStreamingSourceDeviceId");

        auto signals = List<IMirroredSignalConfig>();
        if (const auto domainSignal = externalSignal.getDomainSignal(); domainSignal.assigned())
            signals.pushBack(domainSignal);
        signals.pushBack(externalSignal);

        for (const auto& server : rootDevice.getServers())
        {
            // add/attach signals to all available streaming sources
            if (auto streaming = server.getStreaming(); streaming.assigned())
            {
                for (const auto& signal : signals)
                {
                    ErrCode errCode = daqTry([&]()
                                             {
                                                 streaming.addSignals({signal});
                                             });
                    if (errCode == OPENDAQ_ERR_DUPLICATEITEM)
                    {
                        daqClearErrorInfo();
                    }
                    else if (OPENDAQ_FAILED(errCode))
                    {
                        checkErrorInfo(errCode);
                    }
                }

                if (activeStreamingProtocolId.assigned())
                {
                    for (const auto& signal : signals)
                    {
                        // may change the active streaming source
                        signal.setActiveStreamingSource(activeStreamingProtocolId);
                    }
                }
            }
        }
        // the subscribe will be automatically done while connect is perfmormed
    }

    return ConfigServerInputPort::connect(context, inputPort, externalSignal, params);
}

BaseObjectPtr ConfigProtocolServer::changeInputPortStreamingSource(const RpcContext& context,
                                                                   const InputPortPtr& inputPort,
                                                                   const ParamsDictPtr& params)
{
    ConfigServerInputPort::access(context, inputPort);

    auto externalSignal = inputPort.getSignal();

    if (!externalSignal.assigned() || !externalSignal.supportsInterface<IMirroredExternalSignalPrivate>())
        return nullptr;

    const StringPtr activeStreamingProtocolId = params.get("ActiveStreamingProtocolId");
    const StringPtr activeStreamingSourceDeviceId = params.get("ActiveStreamingSourceDeviceId");

    if (activeStreamingProtocolId.assigned())
    {
        auto signals = List<IMirroredSignalConfig>();
        if (const auto domainSignal = externalSignal.getDomainSignal(); domainSignal.assigned())
            signals.pushBack(domainSignal);
        signals.pushBack(externalSignal);

        for (const auto& signal : signals)
        {
            signal.setActiveStreamingSource(activeStreamingProtocolId);
        }
    }
    return nullptr;
}

BaseObjectPtr ConfigProtocolServer::removeExternalSignals(const ParamsDictPtr& params)
{
    ConfigServerAccessControl::protectLockedComponent(rootDevice);
    ConfigServerAccessControl::protectViewOnlyConnection(connectionType);

    streamingConsumer.removeExternalSignals(params);
    return nullptr;
}

BaseObjectPtr ConfigProtocolServer::acceptsSignal(const RpcContext& context, const InputPortPtr& inputPort, const ParamsDictPtr& params)
{
    const StringPtr signalId = params.get("SignalId");
    const SignalPtr signal = findComponent(signalId);
    return ConfigServerInputPort::accepts(context, inputPort, signal, user);
}

BaseObjectPtr ConfigProtocolServer::acceptsSignals(const RpcContext& context, const InputPortPtr& inputPort, const ParamsDictPtr& params)
{
    const ListPtr<IString> signalIdList = params.get("SignalIdList");
    auto acceptanceList = List<IBoolean>();
    for (const StringPtr& id : signalIdList)
    {
        const SignalPtr signal = findComponent(id);
        acceptanceList.pushBack(ConfigServerInputPort::accepts(context, inputPort, signal, user));
    }
    return acceptanceList;
}

void ConfigProtocolServer::coreEventCallback(ComponentPtr& component, CoreEventArgsPtr& eventArgs)
{
    if (isForwardedCoreEvent(component, eventArgs))
    {
        // The event takes its place in the queue before it is serialized, so that events are sent in the order they were reported
        std::unique_lock lock(coreEventsLock);
        auto& packedEvent = packedCoreEvents.emplace_back();
        lock.unlock();

        serializeCoreEvent(packedEvent, component, eventArgs);

        if (protocolVersion < 20 || activeRpcCounter.load(std::memory_order_acquire) == 0)
            SendOutCoreEvents();
    }
}

// Serializes the event into its place in the queue; called without coreEventsLock, as serializing takes component locks
void ConfigProtocolServer::serializeCoreEvent(std::optional<std::string>& packedEvent, const ComponentPtr& component, const CoreEventArgsPtr& args)
{
    // An event that fails to serialize is left out, yet always gets its text: one without it holds back every event behind it
    std::string json;
    std::string error;
    try
    {
        json = packCoreEvent(component, args);
    }
    catch (const std::exception& e)
    {
        error = e.what();
    }
    catch (...)
    {
        error = "Unknown error";
    }

    {
        std::scoped_lock lock(coreEventsLock);
        packedEvent = std::move(json);
    }
    coreEventSerialized.notify_all();

    if (!error.empty())
    {
        auto loggerComponent = daqContext.getLogger().getOrAddComponent("ConfigProtocolServer");
        LOG_W("Core event \"{}\" was excluded: {}", args.getEventName(), error);
    }
}

bool ConfigProtocolServer::isForwardedCoreEvent(ComponentPtr& component, CoreEventArgsPtr& eventArgs)
{
    const auto coreEventId = static_cast<CoreEventId>(eventArgs.getEventId());

    if (coreEventId == CoreEventId::ConnectionStatusChanged)
    {
        // do not propagate streaming connection statuses change
        if (eventArgs.getParameters().get("StatusName") != "ConfigurationStatus")
            return false;
    }
    else if (coreEventId == CoreEventId::PropertyAdded)
    {
        // filter-out the properties which are not supported by older clients
        if (protocolVersion < 11 &&
            eventArgs.getParameters().get("Property").asPtr<IProperty>().getValue().supportsInterface<IConnectedClientInfo>())
            return false;
    }
    else if ((coreEventId == CoreEventId::StatusAdded || coreEventId == CoreEventId::StatusRemoved) && protocolVersion < 27)
    {
        // Older clients do not know the events
        return false;
    }

    // Older clients don't get the device synchronization, so leave out the events of the object and of the property holding it
    if (const auto params = eventArgs.getParameters(); protocolVersion < 26 && params.hasKey("Path"))
    {
        StringPtr owner = params.get("Path");
        if (owner == "" && params.hasKey("Property"))
            owner = params.get("Property").asPtr<IProperty>().getName();
        else if (owner == "")
            owner = params.getOrDefault("Name", "");
        const auto path = owner.toStdString();
        if (path.substr(0, path.find('.')) == "daqSynchronization")
            return false;
    }
    return streamingConsumer.isForwardedCoreEvent(component, eventArgs);
}

// Returns the serialized event, which is empty for an event that is left out
std::string ConfigProtocolServer::packCoreEvent(const ComponentPtr& component, const CoreEventArgsPtr& args)
{
    const auto globalId = component.assigned() ? component.getGlobalId() : "";
    CoreEventArgsPtr packedArgs;

    switch (static_cast<CoreEventId>(args.getEventId()))
    {
        case CoreEventId::PropertyValueChanged:
        case CoreEventId::PropertyObjectUpdateEnd:
        case CoreEventId::PropertyAdded:
        case CoreEventId::TagsChanged:
        case CoreEventId::PropertyRemoved:
        case CoreEventId::SignalConnected:
        case CoreEventId::ComponentAdded:
        case CoreEventId::PropertyOrderChanged:
            packedArgs = processCoreEventArgs(args);
            break;
        case CoreEventId::ComponentUpdateEnd:
            packedArgs = processUpdateEndCoreEvent(component, args);
            break;
        case CoreEventId::AttributeChanged:
            packedArgs = processAttributeChangedCoreEvent(args);
            if (!packedArgs.assigned())
                return {};
            break;
        case CoreEventId::ComponentRemoved:
        case CoreEventId::SignalDisconnected:
        case CoreEventId::DataDescriptorChanged:
        case CoreEventId::StatusChanged:
        case CoreEventId::StatusAdded:
        case CoreEventId::StatusRemoved:
        case CoreEventId::TypeAdded:
        case CoreEventId::TypeRemoved:
        case CoreEventId::DeviceDomainChanged:
        case CoreEventId::DeviceLockStateChanged:
        case CoreEventId::ConnectionStatusChanged:
        default:
            packedArgs = args;
    }

    for (const auto& [parameterKey, parameterValue] : packedArgs.getParameters())
    {
        if (parameterValue.assigned() && !parameterValue.supportsInterface<ISerializable>())
        {
            // Some core events are not serializable e.g. one containing function/procedure property as argument payload, exclude them now so they will not affect other - serializable ones - later
            auto loggerComponent = daqContext.getLogger().getOrAddComponent("ConfigProtocolServer");
            LOG_W("Component \"{}\" core event \"{}\" was excluded because parameter \"{}\" cannot be serialized", globalId, packedArgs.getEventName(), parameterKey);
            return {};
        }
    }
    
    // Serialized here, by the thread that reports the event, so that sending the queue takes no component locks
    const auto serializer = createSerializer();
    serializer.startList();
    serializer.writeString(globalId);
    packedArgs.serialize(serializer);
    serializer.endList();
    return serializer.getOutput().toStdString();
}

CoreEventArgsPtr ConfigProtocolServer::processCoreEventArgs(const CoreEventArgsPtr& args)
{
    BaseObjectPtr cloned;
    checkErrorInfo(args.getParameters().asPtr<ICloneable>()->clone(&cloned));
    DictPtr<IString, IBaseObject> dict = cloned;

    if (dict.hasKey("Owner"))
        dict.remove("Owner");

    if (dict.hasKey("Signal"))
    {
        const auto globalId = dict.get("Signal").asPtr<IComponent>().getGlobalId();
        dict.set("Signal", globalId);
    }
    
    if (dict.hasKey("DomainSignal"))
    {
        const auto globalId = dict.get("DomainSignal").asPtr<IComponent>().getGlobalId();
        dict.set("DomainSignal", globalId);
    }
    
    if (dict.hasKey("RelatedSignals"))
    {
        ListPtr<IString> globalIds = List<IString>();
        const ListPtr<ISignal> relatedSignals = dict.get("RelatedSignals");
        for (const auto& sig : relatedSignals)
            globalIds.pushBack(sig.getGlobalId());
        dict.set("RelatedSignals", globalIds);
    }

    if (dict.hasKey("Component"))
    {
        const ComponentPtr comp = dict.get("Component");
        dict.set("Component", ComponentHolder(comp));
    }

    return CoreEventArgs(static_cast<CoreEventId>(args.getEventId()), args.getEventName(), cloned);
}

CoreEventArgsPtr ConfigProtocolServer::processUpdateEndCoreEvent(const ComponentPtr& component, const CoreEventArgsPtr& args)
{
    auto dict = Dict<IString, IBaseObject>();

    // A serializer of its own, as a shared one needs a lock that would be held while the locks of the component are taken
    const auto serializer = createSerializer();
    component.serialize(serializer);
    dict.set("SerializedComponent", serializer.getOutput());

    return CoreEventArgs(static_cast<CoreEventId>(args.getEventId()), args.getEventName(), dict);
}

CoreEventArgsPtr ConfigProtocolServer::processAttributeChangedCoreEvent(const CoreEventArgsPtr& args)
{
    auto processedArgs = processCoreEventArgs(args);
    auto params = processedArgs.getParameters();
    assert(params.hasKey("AttributeName"));
    if (params.get("AttributeName") == "Active")
    {
        assert(params.hasKey("Active"));
        if (protocolVersion > 21 && !params.hasKey("LocalActive"))
            return nullptr;

        if (protocolVersion > 23)
            return nullptr;
    }

    return processedArgs;
}

BaseObjectPtr ConfigProtocolServer::getTypeManager(const ParamsDictPtr& params) const
{
    ConfigServerAccessControl::protectObject(rootDevice, user, Permission::Read);

    const auto typeManager = rootDevice.getContext().getTypeManager();
    return typeManager;
}

void ConfigProtocolServer::processClientToServerStreamingPacket(SignalNumericIdType signalNumericId, const PacketPtr& packet)
{
    streamingConsumer.processClientToServerStreamingPacket(signalNumericId, packet);
}

uint16_t ConfigProtocolServer::getProtocolVersion() const
{
    return protocolVersion;
}

void ConfigProtocolServer::setProtocolVersion(uint16_t protocolVersion)
{
    this->protocolVersion = protocolVersion;
}

// Sends the serialized events at the front of the queue as one notification; called with coreEventsLock held
void ConfigProtocolServer::drainReadyCoreEvents()
{
    // Joined as text inside the frame of an empty list, so that the notification stays the one serialized list that clients expect
    std::vector<std::string> notifications;
    std::string json;
    for (; !packedCoreEvents.empty() && packedCoreEvents.front().has_value(); packedCoreEvents.pop_front(), ++sentCoreEventCount)
    {
        const std::string& packedEvent = *packedCoreEvents.front();
        if (packedEvent.empty())
            continue;

        if (json.empty())
            json.assign(emptyCoreEventList, 0, emptyCoreEventList.size() - 2);
        else
            json += ',';
        json.append(packedEvent, 1, packedEvent.size() - 2);

        // A client before protocol 20 applies only a notification of exactly one event and drops any other
        if (protocolVersion < 20)
        {
            json.append(emptyCoreEventList, emptyCoreEventList.size() - 2);
            notifications.push_back(std::move(json));
            json.clear();
        }
    }

    if (!json.empty())
    {
        json.append(emptyCoreEventList, emptyCoreEventList.size() - 2);
        notifications.push_back(std::move(json));
    }

    // sendNotification may throw within the tests, where client code is called directly, so the events are out of the queue by now
    for (const auto& notification : notifications)
        sendNotification(notification.data(), notification.size());
}

void ConfigProtocolServer::SendOutCoreEvents(bool waitForReported)
{
    std::unique_lock lock(coreEventsLock);
    const uint64_t reportedCount = sentCoreEventCount + packedCoreEvents.size();

    drainReadyCoreEvents();
    if (!waitForReported)
        return;

    // An RPC waits for the events reported before its end to be serialized, so that its own events are sent before its reply
    while (sentCoreEventCount < reportedCount)
    {
        coreEventSerialized.wait(lock);
        drainReadyCoreEvents();
    }
}

ConfigProtocolServer::RpcScopeTracker::RpcScopeTracker(ConfigProtocolServer& configServerRef)
    : configServerRef(configServerRef)
{
    this->configServerRef.activeRpcCounter.fetch_add(1, std::memory_order_acq_rel);
}

ConfigProtocolServer::RpcScopeTracker::~RpcScopeTracker()
{
    this->configServerRef.activeRpcCounter.fetch_sub(1, std::memory_order_acq_rel);

    // A destructor must not throw: a failed send is logged, and the client misses those events
    try
    {
        this->configServerRef.SendOutCoreEvents(true);
    }
    catch (const std::exception& e)
    {
        auto loggerComponent = this->configServerRef.daqContext.getLogger().getOrAddComponent("ConfigProtocolServer");
        LOG_W("Core events at the end of an RPC were not sent: {}", e.what());
    }
}

SerializerPtr ConfigProtocolServer::createSerializer()
{
    auto serializer = CreateConfigProtocolSerializer(protocolVersion);
    serializer.setUser(user);
    return serializer;
}

}
