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
#include <config_protocol/config_client_property_object_impl.h>
#include <opendaq/component_impl.h>
#include <opendaq/component_status_container_private_ptr.h>
#include <config_protocol/config_protocol_deserialize_context.h>
#include <opendaq/component_holder_ptr.h>

namespace daq::config_protocol
{

template <typename Impl>
class ConfigClientComponentBaseImpl;

using ConfigClientComponentImpl = ConfigClientComponentBaseImpl<ComponentImpl<IComponent, IConfigClientObject>>;

template <class Impl>
class ConfigClientComponentBaseImpl : public ConfigClientPropertyObjectBaseImpl<Impl>
{
public:
    template <class ... Args>
    ConfigClientComponentBaseImpl(const ConfigProtocolClientCommPtr& configProtocolClientComm,
                                  const std::string& remoteGlobalId,
                                  const Args& ... args);

    // Component overrides
    ErrCode INTERFACE_FUNC setActive(Bool active) override;
    ErrCode INTERFACE_FUNC setName(IString* name) override;
    ErrCode INTERFACE_FUNC setDescription(IString* description) override;
    ErrCode INTERFACE_FUNC updateOperationMode(OperationModeType modeType) override;
    ErrCode INTERFACE_FUNC getComponentConfig(IPropertyObject** config) override;

    // IComponentPrivate overrides
    ErrCode INTERFACE_FUNC setParentActive(Bool parentActive, Bool onUpdate) override;

    static ErrCode Deserialize(ISerializedObject* serialized, IBaseObject* context, IFunction* factoryCallback, IBaseObject** obj);
protected:
    template <class Interface, class Implementation>
    static BaseObjectPtr DeserializeConfigComponent(const SerializedObjectPtr& serialized,
                                                    const BaseObjectPtr& context,
                                                    const FunctionPtr& factoryCallback);

    void handleRemoteCoreObjectInternal(const ComponentPtr& sender, const CoreEventArgsPtr& args) override;
    void remoteUpdateStatuses(const SerializedObjectPtr& serializedStatuses);
    void onRemoteUpdate(const SerializedObjectPtr& serialized) override;

    // Applies the server's update to a child component. A child that fails is logged and left as it was,
    // so that its siblings and the rest of this component still update.
    void remoteUpdateChild(const ComponentPtr& child, const SerializedObjectPtr& serialized);

    // Nested function block add and remove shared by remote devices, function blocks and servers; templates so plain components never instantiate them.
    template <class T = Impl>
    FunctionBlockPtr addFunctionBlockRemote(const StringPtr& typeId, const PropertyObjectPtr& config, uint16_t minServerVersion);
    template <class T = Impl>
    void removeFunctionBlockRemote(const FunctionBlockPtr& functionBlock, uint16_t minServerVersion);

private:
    void componentUpdateEnd(const CoreEventArgsPtr& args);
    void attributeChanged(const CoreEventArgsPtr& args);
    void tagsChanged(const CoreEventArgsPtr& args);
    void statusChanged(const ComponentPtr& sender, const CoreEventArgsPtr& args);
};

template <class Impl>
template <class ... Args>
ConfigClientComponentBaseImpl<Impl>::ConfigClientComponentBaseImpl(const ConfigProtocolClientCommPtr& configProtocolClientComm,
                                                                   const std::string& remoteGlobalId,
                                                                   const Args&... args)
    : ConfigClientPropertyObjectBaseImpl<Impl>(configProtocolClientComm, remoteGlobalId, args ...)
{
}

template <class Impl>
ErrCode ConfigClientComponentBaseImpl<Impl>::setActive(Bool active)
{
    if (this->localActive == (bool) active)
        return OPENDAQ_IGNORED;

    const ErrCode errCode = daqTry([this, &active]
    {
        this->clientComm->setAttributeValue(this->remoteGlobalId, "Active", active); 
    });
    OPENDAQ_RETURN_IF_FAILED(errCode);
    return errCode;
}

template <class Impl>
ErrCode ConfigClientComponentBaseImpl<Impl>::setParentActive(Bool parentActive, Bool onUpdate)
{
    ErrCode errCode = Impl::setParentActive(parentActive, onUpdate);
    OPENDAQ_RETURN_IF_FAILED(errCode);

    if (!onUpdate)
    {
        if (this->clientComm->getProtocolVersion() > 21)
            return errCode;

        const bool muted = this->coreEventMuted;
        if (!muted)
            Impl::disableCoreEventTrigger();

        errCode = Impl::setActive(parentActive);

        if (!muted)
            Impl::enableCoreEventTrigger();
        return errCode;
    }

    return OPENDAQ_SUCCESS;
}

template <class Impl>
ErrCode ConfigClientComponentBaseImpl<Impl>::setName(IString* name)
{
    OPENDAQ_PARAM_NOT_NULL(name);

    auto nameStr = StringPtr::Borrow(name);

    if (this->name == nameStr)
        return OPENDAQ_IGNORED;

    const ErrCode errCode = daqTry([this, &name]
    {
        this->clientComm->setAttributeValue(this->remoteGlobalId, "Name", name); 
    });
    OPENDAQ_RETURN_IF_FAILED(errCode);
    return errCode;
}

template <class Impl>
ErrCode ConfigClientComponentBaseImpl<Impl>::setDescription(IString* description)
{
    OPENDAQ_PARAM_NOT_NULL(description);

    auto descriptionStr = StringPtr::Borrow(description);

    if (this->description == descriptionStr)
        return OPENDAQ_IGNORED;

    const ErrCode errCode = daqTry([this, &description]
    {
        this->clientComm->setAttributeValue(this->remoteGlobalId, "Description", description); 
    });
    OPENDAQ_RETURN_IF_FAILED(errCode);
    return errCode;
}

template <class Impl>
ErrCode ConfigClientComponentBaseImpl<Impl>::updateOperationMode(OperationModeType)
{
    return OPENDAQ_IGNORED;
}

template <class Impl>
ErrCode ConfigClientComponentBaseImpl<Impl>::getComponentConfig(IPropertyObject** config)
{
    OPENDAQ_PARAM_NOT_NULL(config);

    return daqTry([this, config] 
    { 
        if (this->clientComm->getProtocolVersion() < 16)
            *config = this->clientComm->getComponentConfig(this->remoteGlobalId).detach();
        else
            checkErrorInfo(Impl::getComponentConfig(config));   
    });
}

template <class Impl>
ErrCode ConfigClientComponentBaseImpl<Impl>::Deserialize(ISerializedObject* serialized,
    IBaseObject* context,
    IFunction* factoryCallback,
    IBaseObject** obj)
{
    OPENDAQ_PARAM_NOT_NULL(context);

    const ErrCode errCode = daqTry([&obj, &serialized, &context, &factoryCallback]
    {
        *obj = DeserializeConfigComponent<IComponent, ConfigClientComponentImpl>(serialized, context, factoryCallback).detach();
    });
    OPENDAQ_RETURN_IF_FAILED(errCode);
    return errCode;
}

template <class Impl>
template <class Interface, class Implementation>
BaseObjectPtr ConfigClientComponentBaseImpl<Impl>::DeserializeConfigComponent(const SerializedObjectPtr& serialized,
    const BaseObjectPtr& context,
    const FunctionPtr& factoryCallback)
{
    return Impl::DeserializeComponent(
        serialized,
        context,
        factoryCallback,
        [](const SerializedObjectPtr& serialized, const ComponentDeserializeContextPtr& deserializeContext, const StringPtr& className)
        {
            const auto ctx = deserializeContext.asPtr<IConfigProtocolDeserializeContext>();

            return createWithImplementation<Interface, Implementation>(
                ctx->getClientComm(),
                ctx->getRemoteGlobalId(),
                deserializeContext.getContext(),
                deserializeContext.getParent(),
                deserializeContext.getLocalId(),
                className);
        });
}

template <class Impl>
void ConfigClientComponentBaseImpl<Impl>::handleRemoteCoreObjectInternal(const ComponentPtr& sender, const CoreEventArgsPtr& args)
{
    switch (static_cast<CoreEventId>(args.getEventId()))
    {
        case CoreEventId::ComponentUpdateEnd:
            componentUpdateEnd(args);
            break;
        case CoreEventId::AttributeChanged:
            attributeChanged(args);
            break;
        case CoreEventId::TagsChanged:
            tagsChanged(args);
            break;
        case CoreEventId::StatusChanged:
        case CoreEventId::StatusAdded:
        case CoreEventId::StatusRemoved:
            statusChanged(sender, args);
            break;
        case CoreEventId::PropertyValueChanged:
        case CoreEventId::PropertyObjectUpdateEnd:
        case CoreEventId::PropertyAdded:
        case CoreEventId::PropertyRemoved:
        case CoreEventId::SignalConnected:
        case CoreEventId::SignalDisconnected:
        case CoreEventId::DataDescriptorChanged:
        case CoreEventId::ComponentAdded:
        case CoreEventId::ComponentRemoved:
        case CoreEventId::TypeAdded:
        case CoreEventId::TypeRemoved:
        case CoreEventId::DeviceDomainChanged:
        case CoreEventId::ConnectionStatusChanged:
        default:
            break;
    }

    ConfigClientPropertyObjectBaseImpl<Impl>::handleRemoteCoreObjectInternal(sender, args);
}

template <class Impl>
void ConfigClientComponentBaseImpl<Impl>::remoteUpdateStatuses(const SerializedObjectPtr& serializedStatuses)
{
    DictPtr<IString, IEnumeration> statusDict = Dict<IString, IEnumeration>();
    DictPtr<IString, IString> messagesDict = Dict<IString, IString>();
    if (serializedStatuses.assigned() && serializedStatuses.hasKey("statuses"))
    {
        const auto deserializeContext = createWithImplementation<IComponentDeserializeContext, ConfigProtocolDeserializeContextImpl>(
            this->clientComm, std::string{}, this->context, nullptr, nullptr, nullptr, nullptr);

        statusDict = serializedStatuses.readObject("statuses", deserializeContext, nullptr);
        if (serializedStatuses.hasKey("messages"))
            messagesDict = serializedStatuses.readObject("messages", deserializeContext, nullptr);
    }

    const auto statuses = this->statusContainer.getStatuses();
    const auto statusContainerPrivate = this->statusContainer.template asPtr<IComponentStatusContainerPrivate>(true);

    // A recreated server component may no longer have a status; "ConnectionStatus" is this client's own
    for (const auto& [name, _] : statuses)
        if (name != "ConnectionStatus" && !statusDict.hasKey(name))
            statusContainerPrivate.removeStatus(name);

    for (const auto& [name, value] : statusDict)
    {
        StringPtr msg = messagesDict.getOrDefault(name, "");
        if (statuses.hasKey(name))
            statusContainerPrivate.setStatusWithMessage(name, value, msg);
        else
            statusContainerPrivate.addStatusWithMessage(name, value, msg);
    }
}

template <class Impl>
template <class T>
FunctionBlockPtr ConfigClientComponentBaseImpl<Impl>::addFunctionBlockRemote(const StringPtr& typeId,
                                                                             const PropertyObjectPtr& config,
                                                                             uint16_t minServerVersion)
{
    const ComponentHolderPtr fbHolder = this->clientComm->addFunctionBlock(this->remoteGlobalId, typeId, config, this->functionBlocks, minServerVersion);

    FunctionBlockPtr fb = fbHolder.getComponent();
    if (!this->functionBlocks.hasItem(fb.getLocalId()))
    {
        this->clientComm->connectDomainSignals(fb);
        this->addNestedFunctionBlock(fb);
        this->clientComm->connectInputPorts(fb);
        return fb;
    }

    return this->functionBlocks.getItem(fb.getLocalId());
}

template <class Impl>
template <class T>
void ConfigClientComponentBaseImpl<Impl>::removeFunctionBlockRemote(const FunctionBlockPtr& functionBlock, uint16_t minServerVersion)
{
    if (!functionBlock.assigned())
        DAQ_THROW_EXCEPTION(InvalidParameterException);

    this->clientComm->removeFunctionBlock(this->remoteGlobalId, functionBlock.getLocalId(), minServerVersion);

    if (this->functionBlocks.hasItem(functionBlock.getLocalId()))
        this->removeNestedFunctionBlock(functionBlock);
}

template <class Impl>
void ConfigClientComponentBaseImpl<Impl>::remoteUpdateChild(const ComponentPtr& child, const SerializedObjectPtr& serialized)
{
    const ErrCode errCode = child.template asPtr<IConfigClientObject>()->remoteUpdate(serialized);
    if (OPENDAQ_FAILED(errCode))
    {
        const auto loggerComponent = this->clientComm->getDaqContext().getLogger().getOrAddComponent("ConfigClient");
        LOG_W("Component {} failed to apply the server's update (0x{:08X}): {}",
              child.getGlobalId(),
              static_cast<uint32_t>(errCode),
              getErrorInfoMessage(errCode, true));
    }
}

template <class Impl>
void ConfigClientComponentBaseImpl<Impl>::onRemoteUpdate(const SerializedObjectPtr& serialized)
{
    ConfigClientPropertyObjectBaseImpl<Impl>::onRemoteUpdate(serialized);

    bool activeChanged;
    {
        auto lock = this->getRecursiveConfigLock2();

        const bool oldActive = this->active;
        if (serialized.hasKey("active"))
            this->localActive = serialized.readBool("active");
        else
            this->localActive = true;

        this->active = this->parentActive && this->localActive;
        activeChanged = oldActive != this->active;

        const bool newVisible = serialized.hasKey("visible") ? static_cast<bool>(serialized.readBool("visible")) : true;
        const StringPtr newDescription = serialized.hasKey("description") ? serialized.readString("description") : String("");
        const StringPtr newName = serialized.hasKey("name") ? serialized.readString("name") : String("");

        std::lock_guard attributeLock(this->attributeSync);
        this->visible = newVisible;
        this->description = newDescription;
        this->name = newName;
    }

    if (activeChanged)
        this->notifyActiveChanged(true);

    // A component without statuses is serialized without the key, which then removes all of them
    remoteUpdateStatuses(serialized.hasKey("statuses") ? serialized.readSerializedObject("statuses") : nullptr);
}

template <class Impl>
void ConfigClientComponentBaseImpl<Impl>::componentUpdateEnd(const CoreEventArgsPtr& args)
{
    const StringPtr str = args.getParameters().get("SerializedComponent");

    const bool muted = this->coreEventMuted;
    const auto thisPtr = this->template borrowPtr<ComponentPtr>();
    const auto propInternalPtr = this->template borrowPtr<PropertyObjectInternalPtr>();
    if (!muted)
        propInternalPtr.disableCoreEventTrigger();
    
    this->deserializationComplete = false;

    const auto deserializer = JsonDeserializer();
    deserializer.callCustomProc([&](const SerializedObjectPtr& serialized) { checkErrorInfo(this->remoteUpdate(serialized)); }, str);
    this->clientComm->connectInputPorts(thisPtr);
    this->clientComm->connectDomainSignals(thisPtr);

    this->deserializationComplete = true;

    if (!muted && this->coreEvent.assigned())
    {
        const CoreEventArgsPtr argsNew = createWithImplementation<ICoreEventArgs, CoreEventArgsImpl>(CoreEventId::ComponentUpdateEnd, Dict<IString, IBaseObject>());
        this->triggerCoreEvent(argsNew);
        propInternalPtr.enableCoreEventTrigger();
    }
}

template <class Impl>
void ConfigClientComponentBaseImpl<Impl>::attributeChanged(const CoreEventArgsPtr& args)
{
    const std::string attrName = args.getParameters().get("AttributeName");
    const bool relock = this->lockedAttributes.erase(attrName);

    if (attrName == "Active")
    {
        // keep this for backwards compatibility with older protocol versions, but prefer "LocalActive" if available
        const auto parameters = args.getParameters();
        if (parameters.hasKey("LocalActive"))
        {
            // new style
            const Bool localActive = parameters.get("LocalActive");
            checkErrorInfo(Impl::setActive(localActive));
        }
        else
        {
            // old style, kept for compatibility with older protocol versions
            const Bool active = parameters.get("Active");
            checkErrorInfo(Impl::setActive(active));
        }
    }
    else if (attrName == "LocalActive")
    {
        const auto parameters = args.getParameters();
        const Bool localActive = parameters.get("LocalActive");
        checkErrorInfo(Impl::setActive(localActive));
    }
    else if (attrName == "Name")
    {
        const StringPtr name = args.getParameters().get("Name");
        checkErrorInfo(Impl::setName(name));
    }
    else if (attrName == "Description")
    {
        const StringPtr description = args.getParameters().get("Description");
        checkErrorInfo(Impl::setDescription(description));
    }
    else if (attrName == "Visible")
    {
        const Bool visible = args.getParameters().get("Visible");
        checkErrorInfo(Impl::setVisible(visible));
    }

    if (relock)
        this->lockedAttributes.insert(attrName);
}

template <class Impl>
void ConfigClientComponentBaseImpl<Impl>::tagsChanged(const CoreEventArgsPtr& args)
{
    TagsPtr tags;
    checkErrorInfo(Impl::getTags(&tags));
    const TagsPtr newTags = args.getParameters().get("Tags");
    tags.asPtr<ITagsPrivate>().replace(newTags.getList());
}

template <class Impl>
void ConfigClientComponentBaseImpl<Impl>::statusChanged(const ComponentPtr& sender, const CoreEventArgsPtr& args)
{
    const DictPtr<IString, IBaseObject> params = args.getParameters();

    // The status belongs to a nested property object, such as an ISyncInterface, so the event goes to that object
    if (const StringPtr path = params.getOrDefault("Path"); path.assigned() && path.getLength() != 0)
    {
        // The object can be missing on the client, for example after it was removed on the server
        BaseObjectPtr obj;
        if (const ErrCode errCode = this->getPropertyValue(path, &obj); OPENDAQ_FAILED(errCode))
        {
            daqClearErrorInfo();
            const auto loggerComponent = this->clientComm->getDaqContext().getLogger().getOrAddComponent("ConfigClient");
            LOG_D("Status change for \"{}\" ignored, the client has no such object", path);
            return;
        }

        if (const auto configObj = obj.asPtrOrNull<IConfigClientObject>(); configObj.assigned())
            configObj->handleRemoteCoreEvent(sender, args);
        return;
    }

    ComponentStatusContainerPtr statusContainer;
    checkErrorInfo(Impl::getStatusContainer(&statusContainer));

    // The client may already have, or no longer have, the status, for example after a reconnect
    const auto containerPrivate = statusContainer.template asPtr<IComponentStatusContainerPrivate>(true);
    if (static_cast<CoreEventId>(args.getEventId()) == CoreEventId::StatusAdded)
    {
        checkErrorInfoExcept(containerPrivate->addStatusWithMessage(params.get("StatusName").template asPtr<IString>(),
                                                                    params.get("StatusValue").template asPtr<IEnumeration>(),
                                                                    params.get("Message").template asPtr<IString>()),
                             OPENDAQ_ERR_ALREADYEXISTS);
        return;
    }
    if (static_cast<CoreEventId>(args.getEventId()) == CoreEventId::StatusRemoved)
    {
        checkErrorInfoExcept(containerPrivate->removeStatus(params.get("StatusName").template asPtr<IString>()), OPENDAQ_ERR_NOTFOUND);
        return;
    }

    StringPtr msg = params.getOrDefault("Message", "");

    for (const auto& [key, value] : params)
    {
        if (value.getCoreType() == CoreType::ctEnumeration)
        {
            statusContainer.template asPtr<IComponentStatusContainerPrivate>().setStatusWithMessage(
                key, value.template asPtr<IEnumeration>(true), msg);
            msg = String("");
        }
    }
}

}
