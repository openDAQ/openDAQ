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
#include <config_protocol/config_client_component_impl.h>
#include <opendaq/mirrored_input_port_impl.h>
#include <config_protocol/config_client_connection_impl.h>
#include <config_protocol/config_client_input_port.h>
#include <opendaq/errors.h>
#include <opendaq/mirrored_input_port_config_ptr.h>
#include <opendaq/streaming_private.h>

namespace daq::config_protocol
{

class ConfigClientInputPortImpl : public ConfigClientComponentBaseImpl<MirroredInputPortBase<IConfigClientObject, IConfigClientInputPort>>
{
public:
    using Super = ConfigClientComponentBaseImpl<MirroredInputPortBase<IConfigClientObject, IConfigClientInputPort>>;

    ConfigClientInputPortImpl(const ConfigProtocolClientCommPtr& configProtocolClientComm,
                              const std::string& remoteGlobalId,
                              const ContextPtr& ctx,
                              const ComponentPtr& parent,
                              const StringPtr& localId,
                              const StringPtr& className = nullptr);

    // IInputPort
    ErrCode INTERFACE_FUNC connect(ISignal* signal) override;
    ErrCode INTERFACE_FUNC disconnect() override;
    ErrCode INTERFACE_FUNC acceptsSignal(ISignal* signal, Bool* accepts) override;
    ErrCode INTERFACE_FUNC acceptsSignals(IList* signals, IList** accepts) override;

    // IInputPortPrivate
    ErrCode INTERFACE_FUNC connectSignalSchedulerNotification(ISignal* signal) override;

    // IConfigClientInputPort
    ErrCode INTERFACE_FUNC assignSignal(ISignal* signal) override;

    // IMirroredInputPortConfig
    ErrCode INTERFACE_FUNC setActiveStreamingSource(IString* streamingConnectionString) override;

    static ErrCode Deserialize(ISerializedObject* serialized, IBaseObject* context, IFunction* factoryCallback, IBaseObject** obj);

protected:
    void handleRemoteCoreObjectInternal(const ComponentPtr& sender, const CoreEventArgsPtr& args) override;
    void onRemoteUpdate(const SerializedObjectPtr& serialized) override;

    ConnectionPtr createConnection(const SignalPtr& signal) override;
    SignalPtr getConnectedSignal();

    [[maybe_unused]]
    bool isSignalFromTheSameComponentTree(const SignalPtr& signal);

    void removed() override;

    StringPtr onGetRemoteId() const override;
};

inline ConfigClientInputPortImpl::ConfigClientInputPortImpl(const ConfigProtocolClientCommPtr& configProtocolClientComm,
                                                            const std::string& remoteGlobalId,
                                                            const ContextPtr& ctx,
                                                            const ComponentPtr& parent,
                                                            const StringPtr& localId,
                                                            const StringPtr&)
    : Super(configProtocolClientComm, remoteGlobalId, ctx, parent, localId)
{
}

inline ErrCode ConfigClientInputPortImpl::connect(ISignal* signal)
{
    OPENDAQ_PARAM_NOT_NULL(signal);

    const ErrCode errCode = daqTry([this, &signal]
    {
        if (!this->deserializationComplete)
            return Super::connect(signal);
        const auto signalPtr = SignalPtr::Borrow(signal);
        const auto mirroredInputPortPrivate = this->template borrowPtr<MirroredInputPortPrivatePtr>();
        if (!isSignalFromTheSameComponentTree(signalPtr))
        {
            const auto loggerComponent = this->clientComm->getDaqContext().getLogger().getOrAddComponent("ConfigClient");
            LOG_W("InputPort \"{}\": connecting to signal \"{}\" from another openDAQ instance — "
                    "may cause unsafe loopbacks or undefined behavior.",
                    this->globalId,
                    signalPtr.getGlobalId());
        }
        {
            auto lock = this->getRecursiveConfigLock2();

            const auto connectedSignal = getConnectedSignal();
            if (connectedSignal == signalPtr)
                return OPENDAQ_IGNORED;
            if (connectedSignal.assigned() && !clientComm->isComponentNested(connectedSignal.getGlobalId()))
                clientComm->disconnectExternalSignalFromServerInputPort(connectedSignal, remoteGlobalId, mirroredInputPortPrivate);
        }

        const auto configObject = signalPtr.asPtrOrNull<IConfigClientObject>(true);
        if (configObject.assigned() && clientComm->isComponentNested(signalPtr.getGlobalId()))
        {
            StringPtr signalRemoteGlobalId;
            checkErrorInfo(configObject->getRemoteGlobalId(&signalRemoteGlobalId));
            clientComm->connectSignal(remoteGlobalId, signalRemoteGlobalId);
        }
        else
        {
            if (clientComm->getProtocolVersion() >= 2)
                clientComm->connectExternalSignalToServerInputPort(signalPtr, remoteGlobalId, mirroredInputPortPrivate);
            else
                return DAQ_MAKE_ERROR_INFO(
                    OPENDAQ_ERR_SIGNAL_NOT_ACCEPTED,
                    "Client-to-device streaming operations are not supported by the protocol version currently in use"
                );
        }

        return Super::connect(signal);
    });
    OPENDAQ_RETURN_IF_FAILED(errCode);
    return errCode;
}

inline ErrCode ConfigClientInputPortImpl::connectSignalSchedulerNotification(ISignal* signal)
{
    return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_NATIVE_CLIENT_CALL_NOT_AVAILABLE);
}

inline ErrCode ConfigClientInputPortImpl::disconnect()
{
    const ErrCode errCode = daqTry([this]
    {
        assert(this->deserializationComplete);

        clientComm->disconnectSignal(remoteGlobalId);
        return Super::disconnect();
    });
    OPENDAQ_RETURN_IF_FAILED(errCode);
    return errCode;
}

inline ErrCode ConfigClientInputPortImpl::assignSignal(ISignal* signal)
{
    const auto connectedSignal = getConnectedSignal();
    const auto signalPtr = SignalPtr::Borrow(signal);

    if (connectedSignal != signalPtr && connectedSignal.assigned() && !clientComm->isComponentNested(connectedSignal.getGlobalId()))
    {
        const auto mirroredInputPortPrivate = this->template borrowPtr<MirroredInputPortPrivatePtr>();
        clientComm->disconnectExternalSignalFromServerInputPort(connectedSignal, remoteGlobalId, mirroredInputPortPrivate);
    }

    if (signal == nullptr)
        return Super::disconnect();
    return Super::connect(signal);
}

inline ErrCode INTERFACE_FUNC ConfigClientInputPortImpl::acceptsSignal(ISignal* signal, Bool* accepts)
{
    OPENDAQ_PARAM_NOT_NULL(signal);
    OPENDAQ_PARAM_NOT_NULL(accepts);

    const ErrCode errCode = daqTry([this, &signal, &accepts]
    {
        if (clientComm->getProtocolVersion() < 4)
            return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_SERVER_VERSION_TOO_LOW);

        const auto signalPtr = SignalPtr::Borrow(signal);
        const auto configObject = signalPtr.asPtrOrNull<IConfigClientObject>(true);
        if (configObject.assigned() && clientComm->isComponentNested(signalPtr.getGlobalId()))
        {
            StringPtr signalRemoteGlobalId;
            checkErrorInfo(configObject->getRemoteGlobalId(&signalRemoteGlobalId));
            BooleanPtr acceptsPtr = clientComm->acceptsSignal(remoteGlobalId, signalRemoteGlobalId);
            *accepts = acceptsPtr.getValue(False);
            return OPENDAQ_SUCCESS;
        }
        *accepts = True;
        return OPENDAQ_SUCCESS;
    });
    OPENDAQ_RETURN_IF_FAILED(errCode);
    return errCode;
}

inline ErrCode INTERFACE_FUNC ConfigClientInputPortImpl::acceptsSignals(IList* signals, IList** accepts)
{
    OPENDAQ_PARAM_NOT_NULL(signals);
    OPENDAQ_PARAM_NOT_NULL(accepts);

    const auto signalList = ListPtr<ISignal>::Borrow(signals);

    const ErrCode errCode = daqTry([this, &signalList, &accepts]
    {
        if (clientComm->getProtocolVersion() < 23)
        {
            // Falback to multi-RPC version
            auto acceptanceList = List<IBoolean>();
            for (const auto& signal : signalList)
            {
                Bool acc = True;
                this->acceptsSignal(signal, &acc);
                acceptanceList.pushBack(acc);
            }
            *accepts = acceptanceList.detach();
            return OPENDAQ_SUCCESS;
        }

        // Build a list of accept flags with initial values equal to the defaults from acceptsSignal method (equivalence).
        SizeT numOfTrue = 0;
        auto acceptanceList = List<IBoolean>();

        ListPtr<IString> signalRemoteIdList = List<IString>();
        for (const auto signal : signalList)
        {
            const auto configObject = signal.asPtrOrNull<IConfigClientObject>(true);
            if (!configObject.assigned() || !clientComm->isComponentNested(signal.getGlobalId()))
            {
                // Theses signals cannot be checked remotely, but should be allowed (equivalence).
                acceptanceList.pushBack(True);
                ++numOfTrue;
                continue;
            }
            StringPtr signalRemoteGlobalId;
            checkErrorInfo(configObject->getRemoteGlobalId(&signalRemoteGlobalId));

            signalRemoteIdList.pushBack(signalRemoteGlobalId);
            // Equivalence
            acceptanceList.pushBack(False);
        }

        ListPtr<IBoolean> remoteAccepts = clientComm->acceptsSignals(remoteGlobalId, signalRemoteIdList);

        SizeT numOfRemote = remoteAccepts.assigned() ? remoteAccepts.getCount() : 0;
        if (numOfRemote + numOfTrue != signalList.getCount())
        {
            throwExceptionFromErrorCode(OPENDAQ_ERR_GENERALERROR, "Failed to get remote responses.");
        }

        SizeT remoteIdx = 0;
        for (SizeT i = 0; i < acceptanceList.getCount(); ++i)
        {
            if (acceptanceList[i] == True)
            {
                continue;
            }
            acceptanceList.setItemAt(i, remoteAccepts[remoteIdx]);
            ++remoteIdx;
        }

        *accepts = acceptanceList.detach();
        return OPENDAQ_SUCCESS;
    });
    OPENDAQ_RETURN_IF_FAILED(errCode);
    return errCode;
}

inline ErrCode ConfigClientInputPortImpl::setActiveStreamingSource(IString* streamingConnectionString)
{
    OPENDAQ_PARAM_NOT_NULL(streamingConnectionString);

    const auto connectionString = StringPtr::Borrow(streamingConnectionString);
    const ErrCode errCode = daqTry([this, &connectionString]
    {
        const auto signalPtr = getConnectedSignal();
        if (clientComm->getProtocolVersion() < 18 || !signalPtr.assigned())
            return Super::setActiveStreamingSource(connectionString);

        const auto signalConfigObject = signalPtr.asPtrOrNull<IConfigClientObject>(true);
        if (signalConfigObject.assigned() && clientComm->isComponentNested(signalPtr.getGlobalId()))
            return Super::setActiveStreamingSource(connectionString);

        const auto mirroredInputPortPrivate = this->template borrowPtr<MirroredInputPortPrivatePtr>();
        const StreamingPtr activeSource = mirroredInputPortPrivate.getActiveStreamingSourceObject();
        for (const auto& source : mirroredInputPortPrivate.getStreamingSourceObjects())
        {
            if (source.getConnectionString() == connectionString && source != activeSource)
            {
                clientComm->changeInputPortStreamingSource(remoteGlobalId, source);
                break;
            }
        }

        return Super::setActiveStreamingSource(connectionString);
    });
    OPENDAQ_RETURN_IF_FAILED(errCode);
    return errCode;
}

inline SignalPtr ConfigClientInputPortImpl::getConnectedSignal()
{
    const auto conn = this->getConnectionNoLock();
    if (conn.assigned())
        return conn.getSignal();

    return nullptr;
}

inline ErrCode ConfigClientInputPortImpl::Deserialize(ISerializedObject* serialized,
                                                      IBaseObject* context,
                                                      IFunction* factoryCallback,
                                                      IBaseObject** obj)
{
    OPENDAQ_PARAM_NOT_NULL(context);

    const ErrCode errCode = daqTry([&obj, &serialized, &context, &factoryCallback]()
    {
        *obj = DeserializeConfigComponent<IInputPortConfig, ConfigClientInputPortImpl>(serialized, context, factoryCallback).detach();
    });
    OPENDAQ_RETURN_IF_FAILED(errCode);
    return errCode;
}

inline void ConfigClientInputPortImpl::handleRemoteCoreObjectInternal(const ComponentPtr& sender, const CoreEventArgsPtr& args)
{
    switch (static_cast<CoreEventId>(args.getEventId()))
    {
        case CoreEventId::SignalConnected:
            {
                const SignalPtr signal = args.getParameters().get("Signal");
                checkErrorInfo(this->assignSignal(signal));
            }
            break;
        case CoreEventId::SignalDisconnected:
            checkErrorInfo(this->assignSignal(nullptr));
            break;
        case CoreEventId::ComponentUpdateEnd:
        case CoreEventId::AttributeChanged:
        case CoreEventId::TagsChanged:
        case CoreEventId::PropertyValueChanged:
        case CoreEventId::PropertyObjectUpdateEnd:
        case CoreEventId::PropertyAdded:
        case CoreEventId::PropertyRemoved:
        case CoreEventId::DataDescriptorChanged:
        case CoreEventId::ComponentAdded:
        case CoreEventId::ComponentRemoved:
        case CoreEventId::StatusChanged:
        case CoreEventId::TypeAdded:
        case CoreEventId::TypeRemoved:
        case CoreEventId::DeviceDomainChanged:
        case CoreEventId::ConnectionStatusChanged:
        default:
            break;
    }

    Super::handleRemoteCoreObjectInternal(sender, args);
}

inline void ConfigClientInputPortImpl::onRemoteUpdate(const SerializedObjectPtr& serialized)
{
    ConfigClientComponentBaseImpl::onRemoteUpdate(serialized);
    if (serialized.hasKey("signalId"))
    {
        serializedSignalId = serialized.readString("signalId");
    }
    else
        serializedSignalId.release();
}

inline ConnectionPtr ConfigClientInputPortImpl::createConnection(const SignalPtr& signal)
{
    const auto connection = createWithImplementation<IConnection, ConfigClientConnectionImpl>(this->template thisPtr<InputPortPtr>(), signal, this->context);
    return connection;
}

inline StringPtr ConfigClientInputPortImpl::onGetRemoteId() const
{
    return String(remoteGlobalId).detach();
}

inline bool ConfigClientInputPortImpl::isSignalFromTheSameComponentTree(const SignalPtr& signal)
{
    auto portGlobalId = this->globalId.toStdString();
    auto signalGlobalId = signal.getGlobalId().toStdString();

    size_t portTreeRootIdEnd = portGlobalId.find('/', 1);
    size_t signalTreeRootIdEnd = signalGlobalId.find('/', 1);

    if (portTreeRootIdEnd == std::string::npos || signalTreeRootIdEnd == std::string::npos || portTreeRootIdEnd != signalTreeRootIdEnd)
        return false;

    std::string portTreeRootId = portGlobalId.substr(1, portTreeRootIdEnd - 1);
    std::string signalTreeRootId = signalGlobalId.substr(1, signalTreeRootIdEnd - 1);

    return portTreeRootId == signalTreeRootId;
}

inline void ConfigClientInputPortImpl::removed()
{
    const auto connectedSignal = getConnectedSignal();

    if (connectedSignal.assigned() && !clientComm->isComponentNested(connectedSignal.getGlobalId()))
    {
        const auto mirroredInputPortPrivate = this->template borrowPtr<MirroredInputPortPrivatePtr>();
        clientComm->disconnectExternalSignalFromServerInputPort(connectedSignal, remoteGlobalId, mirroredInputPortPrivate);
    }
    Super::removed();
}

}
