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
#include <opendaq/context_ptr.h>
#include <opendaq/channel_ptr.h>
#include <opendaq/device.h>
#include <opendaq/device_info_factory.h>
#include <opendaq/device_info_ptr.h>
#include <opendaq/device_info_internal_ptr.h>
#include <opendaq/device_ptr.h>
#include <opendaq/signal_container_impl.h>
#include <opendaq/signal_ptr.h>
#include <coreobjects/unit_ptr.h>
#include <coretypes/utility_sync.h>
#include <coretypes/ctutils.h>
#include <opendaq/search_filter_factory.h>
#include <opendaq/io_folder_factory.h>
#include <coreobjects/property_object_impl.h>
#include <coretypes/validation.h>
#include <coretypes/ctutils.h>
#include <opendaq/device_private.h>
#include <tsl/ordered_set.h>
#include <opendaq/component_keys.h>
#include <opendaq/core_opendaq_event_args_factory.h>
#include <coreobjects/property_object_factory.h>
#include <coreobjects/property_factory.h>
#include <opendaq/module_manager_ptr.h>
#include <opendaq/module_manager_utils_ptr.h>
#include <opendaq/streaming_type_ptr.h>
#include <opendaq/sync_component_factory.h>
#include <opendaq/synchronization_factory.h>
#include <opendaq/component_update_context_ptr.h>
#include <set>
#include <coreobjects/user_internal_ptr.h>
#include <opendaq/device_private_ptr.h>
#include <opendaq/user_lock_factory.h>
#include <opendaq/connection_status_container_private_ptr.h>
#include <opendaq/connection_status_container_impl.h>
#include <opendaq/device_network_config.h>
#include <opendaq/option_helpers.h>
#include <opendaq/component_type_builder_factory.h>
#include <opendaq/module_info_factory.h>
#include <opendaq/component_type_private.h>
#include <opendaq/mirrored_device_ptr.h>
#include <opendaq/authentication_config_ptr.h>
#include <opendaq/add_component_config_factory.h>
#include <coreobjects/property_factory.h>
#include <coretypes/function_ptr.h>

BEGIN_NAMESPACE_OPENDAQ
template <typename TInterface = IDevice, typename... Interfaces>
class GenericDevice;

template <typename TInterface, typename... TTraits>
using DeviceBase = GenericDevice<TInterface, TTraits...>;

using Device = DeviceBase<IDevice>;

template <typename TInterface, typename... Interfaces>
class GenericDevice : public SignalContainerImpl<TInterface, IDevicePrivate, IDeviceNetworkConfig, Interfaces...>
{
public:
    using Super = SignalContainerImpl<TInterface, IDevicePrivate, IDeviceNetworkConfig, Interfaces...>;
    using Self = GenericDevice<TInterface, Interfaces...>;

    GenericDevice(const ContextPtr& ctx,
                  const ComponentPtr& parent,
                  const StringPtr& localId,
                  const StringPtr& className = nullptr,
                  const StringPtr& name = nullptr);

    virtual DeviceInfoPtr onGetInfo();

    virtual uint64_t onGetTicksSinceOrigin();

    DictPtr<IString, IFunctionBlockType> onGetAvailableFunctionBlockTypes() override;
    FunctionBlockPtr onAddFunctionBlock(const StringPtr& typeId, const PropertyObjectPtr& config) override;
    void onRemoveFunctionBlock(const FunctionBlockPtr& functionBlock) override;

    virtual ListPtr<IDeviceInfo> onGetAvailableDevices();
    virtual DictPtr<IString, IDeviceType> onGetAvailableDeviceTypes();
    virtual DictPtr<IString, IStreamingType> onGetAvailableStreamingTypes();
    virtual DevicePtr onAddDevice(const StringPtr& connectionString, const PropertyObjectPtr& config);
    virtual void onRemoveDevice(const DevicePtr& device);
    virtual DictPtr<IString, IDevice> onAddDevices(const DictPtr<IString, IPropertyObject>& connectionArgs,
                                                   DictPtr<IString, IInteger> errCodes,
                                                   DictPtr<IString, IErrorInfo> errorInfos);

    virtual PropertyObjectPtr onCreateDefaultAddDeviceConfig();
    virtual AddDeviceConfigPtr onCreateAddDeviceConfig(const DeviceInfoPtr& info, const StringPtr& prefix);
    virtual AddStreamingConfigPtr onCreateAddStreamingConfig(const StringPtr& connectionString);
    virtual AddDeviceConfigPtr onGetAddDeviceConfig();

    ErrCode INTERFACE_FUNC setName(IString* name) override;

    // IDevice
    ErrCode INTERFACE_FUNC getInfo(IDeviceInfo** info) override;
    ErrCode INTERFACE_FUNC getDomain(IDeviceDomain** deviceDomain) override;

    ErrCode INTERFACE_FUNC getInputsOutputsFolder(IFolder** inputsOutputsFolder) override;
    ErrCode INTERFACE_FUNC getCustomComponents(IList** customComponents) override;
    ErrCode INTERFACE_FUNC getSignals(IList** signals, ISearchFilter* searchFilter = nullptr) override;
    ErrCode INTERFACE_FUNC getSignalsRecursive(IList** signals, ISearchFilter* searchFilter = nullptr) override;
    ErrCode INTERFACE_FUNC getChannels(IList** channels, ISearchFilter* searchFilter = nullptr) override;
    ErrCode INTERFACE_FUNC getChannelsRecursive(IList** channels, ISearchFilter* searchFilter = nullptr) override;
    ErrCode INTERFACE_FUNC getSyncComponent(ISyncComponent** syncComponent) override;
    ErrCode INTERFACE_FUNC getSynchronization(ISynchronization** synchronization) override;

    ErrCode INTERFACE_FUNC addServer(IString* typeId, IPropertyObject* config, IServer** server) override;
    ErrCode INTERFACE_FUNC removeServer(IServer* server) override;
    ErrCode INTERFACE_FUNC getServers(IList** servers) override;

    ErrCode INTERFACE_FUNC lock() override;
    ErrCode INTERFACE_FUNC unlock() override;
    ErrCode INTERFACE_FUNC isLocked(Bool* locked) override;

    ErrCode INTERFACE_FUNC getLogFileInfos(IList** logFileInfos) override;
    ErrCode INTERFACE_FUNC getLog(IString** log, IString* id, Int size, Int offset) override;

    ErrCode INTERFACE_FUNC getConnectionStatusContainer(IComponentStatusContainer** statusContainer) override;

    ErrCode INTERFACE_FUNC getAvailableOperationModes(IList** availableOpModes) override;
    ErrCode INTERFACE_FUNC setOperationMode(OperationModeType modeType) override;
    ErrCode INTERFACE_FUNC setOperationModeRecursive(OperationModeType modeType) override;
    ErrCode INTERFACE_FUNC getOperationMode(OperationModeType* modeType) override;

    // IDevicePrivate
    ErrCode INTERFACE_FUNC setAsRoot() override;
    ErrCode INTERFACE_FUNC getDeviceConfig(IPropertyObject** config) override;
    ErrCode INTERFACE_FUNC setDeviceConfig(IPropertyObject* config) override;
    ErrCode INTERFACE_FUNC lock(IUser* user) override;
    ErrCode INTERFACE_FUNC unlock(IUser* user) override;
    ErrCode INTERFACE_FUNC isLockedInternal(Bool* locked) override;
    ErrCode INTERFACE_FUNC forceUnlock() override;
    ErrCode INTERFACE_FUNC setDeviceCredentials(IDict* credentials) override;
    ErrCode INTERFACE_FUNC getDeviceCredentials(IDict** credentials) override;
    ErrCode INTERFACE_FUNC setStreamingCredentials(IDict* credentials) override;
    ErrCode INTERFACE_FUNC getStreamingCredentials(IDict** credentials) override;

    // IDeviceNetworkConfig
    ErrCode INTERFACE_FUNC submitNetworkConfiguration(IString* ifaceName, IPropertyObject* config) override;
    ErrCode INTERFACE_FUNC retrieveNetworkConfiguration(IString* ifaceName, IPropertyObject** config) override;
    ErrCode INTERFACE_FUNC getNetworkConfigurationEnabled(Bool* enabled) override;
    ErrCode INTERFACE_FUNC getNetworkInterfaceNames(IList** ifaceNames) override;

    // Function block devices
    ErrCode INTERFACE_FUNC getAvailableFunctionBlockTypes(IDict** functionBlockTypes) override;
    ErrCode INTERFACE_FUNC addFunctionBlock(IFunctionBlock** functionBlock, IString* typeId, IPropertyObject* config) override;
    ErrCode INTERFACE_FUNC removeFunctionBlock(IFunctionBlock* functionBlock) override;
    ErrCode INTERFACE_FUNC getFunctionBlocks(IList** functionBlocks, ISearchFilter* searchFilter = nullptr) override;

    // Client devices
    ErrCode INTERFACE_FUNC getAvailableDevices(IList** availableDevices) override;
    ErrCode INTERFACE_FUNC getAvailableDeviceTypes(IDict** deviceTypes) override;
    ErrCode INTERFACE_FUNC getAvailableStreamingTypes(IDict** streamingTypes) override;
    ErrCode INTERFACE_FUNC addDevice(IDevice** device, IString* connectionString, IPropertyObject* config = nullptr) override;
    ErrCode INTERFACE_FUNC addDevices(IDict** devices, IDict* connectionArgs, IDict* errCodes = nullptr, IDict* errorInfos = nullptr) override;
    ErrCode INTERFACE_FUNC removeDevice(IDevice* device) override;
    ErrCode INTERFACE_FUNC getDevices(IList** subDevices, ISearchFilter* searchFilter = nullptr) override;
    ErrCode INTERFACE_FUNC createDefaultAddDeviceConfig(IPropertyObject** defaultConfig) override;
    ErrCode INTERFACE_FUNC createAddDeviceConfig(IAddDeviceConfig** config, IDeviceInfo* info, IString* prefix = nullptr) override;
    ErrCode INTERFACE_FUNC createAddStreamingConfig(IAddStreamingConfig** config, IString* connectionString = nullptr) override;
    ErrCode INTERFACE_FUNC getAddDeviceConfig(IAddDeviceConfig** config) override;

    ErrCode INTERFACE_FUNC saveConfiguration(IString** configuration) override;
    ErrCode INTERFACE_FUNC loadConfiguration(IString* configuration, IUpdateParameters* config) override;

    ErrCode INTERFACE_FUNC getTicksSinceOrigin(uint64_t* ticks) override;

    ErrCode INTERFACE_FUNC addStreaming(IStreaming** streaming, IString* connectionString, IPropertyObject* config = nullptr) override;

    // ISerializable
    ErrCode INTERFACE_FUNC getSerializeId(ConstCharPtr* id) const override;

    static ConstCharPtr SerializeId();
    static ErrCode Deserialize(ISerializedObject* serialized, IBaseObject* context, IFunction* factoryCallback, IBaseObject** obj);

    // IComponentPrivate
    ErrCode INTERFACE_FUNC updateOperationMode(OperationModeType modeType) override;
    ErrCode INTERFACE_FUNC setParentActive(Bool parentActive, Bool onUpdate) override;

    // IPropertyObjectInternal
    ErrCode INTERFACE_FUNC enableCoreEventTrigger() override;

protected:
    FolderConfigPtr devices;
    IoFolderConfigPtr ioFolder;
    SyncComponentPtr syncComponent;
    FolderConfigPtr servers;
    LoggerComponentPtr loggerComponent;
    bool isRootDevice;
    UserLockPtr userLock;
    ConnectionStatusContainerPrivatePtr connectionStatusContainer;
    ListPtr<IDeviceInfo> availableDevicesForUpdate;  // one discovery result for all devices of a configuration load

    template <class ChannelImpl, class... Params>
    ChannelPtr createAndAddChannel(const FolderConfigPtr& parentFolder, const StringPtr& localId, Params&&... params);
    template <class ChannelImpl, class... Params>
    ChannelPtr createAndAddChannelWithPermissions(const FolderConfigPtr& parentFolder, const StringPtr& localId, const PermissionsPtr& permissions, Params&&... params);

    void removeChannel(const FolderConfigPtr& parentFolder, const ChannelPtr& channel);
    bool hasChannel(const FolderConfigPtr& parentFolder, const ChannelPtr& channel);

    void addSubDevice(const DevicePtr& device);
    void removeSubDevice(const DevicePtr& device);
    virtual bool allowAddDevicesFromModules();
    virtual bool allowAddFunctionBlocksFromModules();

    void setDeviceDomain(const DeviceDomainPtr& domain);

    DevicePtr createAndAddSubDevice(const StringPtr& connectionString, const PropertyObjectPtr& config);

    IoFolderConfigPtr addIoFolder(const std::string& localId,
                                  const IoFolderConfigPtr& parent = nullptr,
                                  LockingStrategy lockingStrategy = LockingStrategy::OwnLock);

    void serializeCustomObjectValues(const SerializerPtr& serializer, bool forUpdate) override;
    ErrCode serializePropertyValue(const StringPtr& name,
                                   const ObjectPtr<IBaseObject>& value,
                                   ISerializer* serializer,
                                   bool forUpdate) override;
    ErrCode serializeProperty(const PropertyPtr& property, ISerializer* serializer) override;
    void updateDevice(const std::string& deviceId,
                      const SerializedObjectPtr& serializedDevice,
                      const BaseObjectPtr& context);
    void updateIoFolderItem(const FolderPtr& ioFolder,
                            const std::string& localId,
                            const SerializedObjectPtr& item,
                            const BaseObjectPtr& context);

    static void DeserializeVersion(const SerializedObjectPtr& serialized,
                                   const BaseObjectPtr& context,
                                   const FunctionPtr& factoryCallback,
                                   const DeviceInfoPtr& deviceInfo);

    void deserializeCustomObjectValues(const SerializedObjectPtr& serializedObject,
                                       const BaseObjectPtr& context,
                                       const FunctionPtr& factoryCallback) override;

    void updateObject(const SerializedObjectPtr& obj, const BaseObjectPtr& context) override;

    void setDeviceDomainNoCoreEvent(const DeviceDomainPtr& domain);

    virtual StreamingPtr onAddStreaming(const StringPtr& connectionString, const PropertyObjectPtr& config);
    virtual ServerPtr onAddServer(const StringPtr& typeId, const PropertyObjectPtr& config);
    virtual void onRemoveServer(const ServerPtr& server);

    virtual ListPtr<ILogFileInfo> onGetLogFileInfos();
    virtual StringPtr onGetLog(const StringPtr& id, Int size, Int offset);

    virtual void onSubmitNetworkConfiguration(const StringPtr& ifaceName, const PropertyObjectPtr& config);
    virtual PropertyObjectPtr onRetrieveNetworkConfiguration(const StringPtr& ifaceName);
    virtual Bool onGetNetworkConfigurationEnabled();
    virtual ListPtr<IString> onGetNetworkInterfaceNames();

    virtual std::set<OperationModeType> onGetAvailableOperationModes();
    virtual OperationModeType onGetDefaultOperationMode();

    ListPtr<ILockGuard> getTreeLockGuard();
    ErrCode updateOperationModeNoCoreEvent(OperationModeType modeType);
    ErrCode updateOperationModeInternal(OperationModeType modeType);

    DevicePtr getParentDevice();
    OperationModeType getOperationMode();

    void setSynchronization(const SynchronizationPtr& sync);

    class DeviceInfoPtrWrapper : public DeviceInfoPtr
    {
    public:
        explicit DeviceInfoPtrWrapper(GenericDevice* owner) : owner(owner) 
        { 
            checkErrorInfo(owner->addCoreProperty(ObjectProperty("DaqDeviceInfo", PropertyObject())));
        }
        DeviceInfoPtrWrapper& operator=(const DeviceInfoPtrWrapper&) = delete;
        DeviceInfoPtrWrapper& operator=(const DeviceInfoPtr& info)
        {
            // getInfo copies the pointer under the same lock
            auto lock = owner->getRecursiveConfigLock2();
            setDeviceInfo(info);
            DeviceInfoPtr::operator=(info);
            return *this;
        }
    
    private:
        friend GenericDevice;
        GenericDevice* owner;
        void setDeviceInfo(const DeviceInfoPtr& info) 
        {
            if (!info.assigned())
                return;
            StringPtr ownerName;
            checkErrorInfo(owner->getName(&ownerName));
            info.asPtr<IPropertyObjectProtected>(true).setProtectedPropertyValue(String("name"), ownerName);
            checkErrorInfo(owner->setDeviceInfo(info));
        }
    };

    DeviceInfoPtrWrapper deviceInfo;

private:
    void getChannelsFromFolder(ListPtr<IChannel>& channelList, const FolderPtr& folder, const SearchFilterPtr& searchFilter, bool filterChannels = true);
    ListPtr<ISignal> getSignalsRecursiveInternal(const SearchFilterPtr& searchFilter);
    ListPtr<IChannel> getChannelsRecursiveInternal(const SearchFilterPtr& searchFilter);
    ListPtr<IFunctionBlock> getFunctionBlocksRecursive(const SearchFilterPtr& searchFilter);
    ListPtr<IDevice> getDevicesRecursive(const SearchFilterPtr& searchFilter);
    ErrCode lockInternal(IUser* user);
    ErrCode unlockInternal(IUser* user);
    ErrCode forceUnlockInternal();
    ErrCode revertLockedDevices(ListPtr<IDevice> devices, const std::vector<bool>& targetLockStatuses, size_t deviceCount, IUser* user, bool doLock);
    DeviceTypePtr getDeviceTypeFromPrefixOrNull(const StringPtr& prefix);
    StringPtr getDevicePrefixOrEmpty(const DevicePtr& device);
    ModuleInfoPtr getModuleInfoFromDeviceType();
    void removeDeviceIfNotStatic(const StringPtr& deviceId);
    void removeRemappedDevices(const SerializedObjectPtr& obj, const BaseObjectPtr& context);
    DevicePtr findConnectedDeviceForRemap(const StringPtr& manufacturer, const StringPtr& serialNumber, const StringPtr& connectionString);
    ErrCode setDeviceInfo(const DeviceInfoPtr& deviceInfo);

    DeviceDomainPtr deviceDomain;
    OperationModeType operationMode {OperationModeType::Unknown};
    ListPtr<IInteger> availableOperationModes;
    DictPtr<IString, IString> deviceCredentials;
    DictPtr<IString, IString> streamingCredentials;
};

template <typename TInterface, typename... Interfaces>
GenericDevice<TInterface, Interfaces...>::GenericDevice(const ContextPtr& ctx,
                                                        const ComponentPtr& parent,
                                                        const StringPtr& localId,
                                                        const StringPtr& className,
                                                        const StringPtr& name)
    : Super(ctx, parent, localId, className, name)
    , loggerComponent(this->context.getLogger().assigned() ? this->context.getLogger().getOrAddComponent(this->globalId)
                                                           : throw ArgumentNullException("Logger must not be null"))
    , isRootDevice(false)
    , userLock(UserLock())
    , connectionStatusContainer(createWithImplementation<IConnectionStatusContainerPrivate, ConnectionStatusContainerImpl>(
          this->context,
          [&](const CoreEventArgsPtr& args)
          {
              if (!this->coreEventMuted)
                  this->triggerCoreEvent(args);
          }))
    , deviceInfo(this)
{
    this->defaultComponents.insert("Dev");
    this->defaultComponents.insert("IO");
    this->defaultComponents.insert("Synchronization");
    this->defaultComponents.insert("Srv");
    this->allowNonDefaultComponents = true;

    devices = this->template addFolder<IDevice>("Dev", nullptr, LockingStrategy::ForwardOwnerLockOwn);
    ioFolder = this->addIoFolder("IO", nullptr, LockingStrategy::ForwardOwnerLockOwn);

    auto syncComponentObj = SyncComponent(ctx, this->template thisPtr<ComponentPtr>(), "Synchronization");
    syncComponentObj.template asPtr<IPropertyObjectInternal>().setLockingStrategy(LockingStrategy::ForwardOwnerLockOwn);
    syncComponent = this->addExistingComponent(syncComponentObj.detach());

    servers = this->template addFolder<IServer>("Srv", nullptr, LockingStrategy::ForwardOwnerLockOwn);

    devices.asPtr<IComponentPrivate>().lockAllAttributes();
    ioFolder.asPtr<IComponentPrivate>().lockAllAttributes();
    servers.asPtr<IComponentPrivate>().lockAllAttributes();

    devices.asPtr<IComponentPrivate>().unlockAttributes(List<IString>("Active"));
    ioFolder.asPtr<IComponentPrivate>().unlockAttributes(List<IString>("Active"));
    servers.asPtr<IComponentPrivate>().unlockAttributes(List<IString>("Active"));
}

template <typename TInterface, typename... Interfaces>
DeviceInfoPtr GenericDevice<TInterface, Interfaces...>::onGetInfo()
{
    return deviceInfo;
}

template <typename TInterface, typename... Interfaces>
ErrCode GenericDevice<TInterface, Interfaces...>::setDeviceInfo(const DeviceInfoPtr& deviceInfo)
{
    if (!deviceInfo.assigned())
        return OPENDAQ_IGNORED;

    const ErrCode errCode = Self::setProtectedPropertyValue(String("DaqDeviceInfo"), deviceInfo);
    OPENDAQ_RETURN_IF_FAILED(errCode);
    return errCode;
}

template <typename TInterface, typename... Interfaces>
ErrCode GenericDevice<TInterface, Interfaces...>::getInfo(IDeviceInfo** info)
{
    OPENDAQ_PARAM_NOT_NULL(info);

    if (this->isComponentRemoved)
        return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_COMPONENT_REMOVED);

    {
        auto lock = this->getRecursiveConfigLock2();
        if (this->deviceInfo.assigned())
        {
            *info = this->deviceInfo.addRefAndReturn();
            return OPENDAQ_SUCCESS;
        }
    }

    // The module handler runs without the config lock; a concurrent first call keeps the info assigned first
    DeviceInfoPtr devInfo;
    OPENDAQ_RETURN_IF_FAILED(wrapHandlerReturn(this, &Self::onGetInfo, devInfo));

    auto lock = this->getRecursiveConfigLock2();
    if (!this->deviceInfo.assigned() && devInfo.assigned())
        this->deviceInfo = devInfo;

    *info = this->deviceInfo.addRefAndReturn();
    return OPENDAQ_SUCCESS;
}

template <typename TInterface, typename... Interfaces>
ErrCode GenericDevice<TInterface, Interfaces...>::enableCoreEventTrigger()
{
    // Materialize DaqDeviceInfo while still muted.
    DeviceInfoPtr info;
    const ErrCode errCode = getInfo(&info);
    OPENDAQ_RETURN_IF_FAILED(errCode);
    return Super::enableCoreEventTrigger();
}

template <typename TInterface, typename... Interfaces>
ErrCode GenericDevice<TInterface, Interfaces...>::getDomain(IDeviceDomain** deviceDomain)
{
    OPENDAQ_PARAM_NOT_NULL(deviceDomain);

    if (this->isComponentRemoved)
        return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_COMPONENT_REMOVED);

    auto lock = this->getRecursiveConfigLock2();

    *deviceDomain = this->deviceDomain.addRefAndReturn();
    return OPENDAQ_SUCCESS;
}

template <typename TInterface, typename ... Interfaces>
ErrCode GenericDevice<TInterface, Interfaces...>::setAsRoot()
{
    if (this->isComponentRemoved)
        return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_COMPONENT_REMOVED);

    auto lock = this->getRecursiveConfigLock2();

    this->isRootDevice = true;
    this->updateOperationModeInternal(this->onGetDefaultOperationMode());
    return OPENDAQ_SUCCESS;
}

template <typename TInterface, typename ... Interfaces>
ErrCode GenericDevice<TInterface, Interfaces...>::setDeviceConfig(IPropertyObject* config)
{
    return this->setComponentConfig(config);
}

template <typename TInterface, typename... Interfaces>
ErrCode GenericDevice<TInterface, Interfaces...>::setDeviceCredentials(IDict* credentials)
{
    auto lock = this->getRecursiveConfigLock2();
    deviceCredentials = credentials;
    return OPENDAQ_SUCCESS;
}

template <typename TInterface, typename... Interfaces>
ErrCode GenericDevice<TInterface, Interfaces...>::getDeviceCredentials(IDict** credentials)
{
    OPENDAQ_PARAM_NOT_NULL(credentials);

    auto lock = this->getRecursiveConfigLock2();
    *credentials = deviceCredentials.addRefAndReturn();
    return OPENDAQ_SUCCESS;
}

template <typename TInterface, typename... Interfaces>
ErrCode GenericDevice<TInterface, Interfaces...>::setStreamingCredentials(IDict* credentials)
{
    auto lock = this->getRecursiveConfigLock2();
    streamingCredentials = credentials;
    return OPENDAQ_SUCCESS;
}

template <typename TInterface, typename... Interfaces>
ErrCode GenericDevice<TInterface, Interfaces...>::getStreamingCredentials(IDict** credentials)
{
    OPENDAQ_PARAM_NOT_NULL(credentials);

    auto lock = this->getRecursiveConfigLock2();
    *credentials = streamingCredentials.addRefAndReturn();
    return OPENDAQ_SUCCESS;
}

template <typename TInterface, typename... Interfaces>
ErrCode GenericDevice<TInterface, Interfaces...>::lock(IUser* user)
{
    auto lock = this->getRecursiveConfigLock2();

    ListPtr<IDevice> devices;
    ErrCode status = this->getDevices(&devices, search::Any());
    OPENDAQ_RETURN_IF_FAILED(status);

    std::vector<bool> lockStatuses(devices.getCount());

    for (SizeT i = 0; i < devices.getCount(); i++)
        lockStatuses[i] = devices[i].isLocked();

    for (SizeT i = 0; i < devices.getCount(); i++)
    {
        status = devices[i].asPtr<IDevicePrivate>(true)->lock(user);

        if (OPENDAQ_FAILED(status))
        {
            ObjectPtr<IErrorInfo> errorInfo;
            daqGetErrorInfo(&errorInfo);
            daqClearErrorInfo();

            const auto revertStatus = revertLockedDevices(devices, lockStatuses, i, user, false);
            OPENDAQ_RETURN_IF_FAILED(revertStatus);

            daqSetErrorInfo(errorInfo);
            return DAQ_EXTEND_ERROR_INFO(status);
        }
    }

    status = lockInternal(user);
    OPENDAQ_RETURN_IF_FAILED(status);

    if (!this->coreEventMuted && this->coreEvent.assigned())
        this->triggerCoreEvent(CoreEventArgsDeviceLockStateChanged(true));

    return status;
}

template <typename TInterface, typename... Interfaces>
ErrCode GenericDevice<TInterface, Interfaces...>::unlock(IUser* user)
{
    auto lock = this->getRecursiveConfigLock2();

    ErrCode status = unlockInternal(user);
    OPENDAQ_RETURN_IF_FAILED(status);

    ListPtr<IDevice> devices;
    status = this->getDevices(&devices, search::Any());
    OPENDAQ_RETURN_IF_FAILED(status);

    std::vector<bool> lockStatuses(devices.getCount());

    for (SizeT i = 0; i < devices.getCount(); i++)
        lockStatuses[i] = devices[i].isLocked();

    for (SizeT i = 0; i < devices.getCount(); i++)
    {
        status = devices[i].asPtr<IDevicePrivate>()->unlock(user);

        if (OPENDAQ_FAILED(status))
        {
            ObjectPtr<IErrorInfo> errorInfo;
            daqGetErrorInfo(&errorInfo);
            daqClearErrorInfo();

            const auto revertStatus = revertLockedDevices(devices, lockStatuses, i, user, true);
            OPENDAQ_RETURN_IF_FAILED(revertStatus);

            daqSetErrorInfo(errorInfo);
            return DAQ_EXTEND_ERROR_INFO(status);
        }
    }

    if (!this->coreEventMuted && this->coreEvent.assigned())
        this->triggerCoreEvent(CoreEventArgsDeviceLockStateChanged(false));

    return OPENDAQ_SUCCESS;
}

template <typename TInterface, typename... Interfaces>
ErrCode GenericDevice<TInterface, Interfaces...>::isLockedInternal(Bool* locked)
{
    OPENDAQ_PARAM_NOT_NULL(locked);
    *locked = this->userLock.isLocked();
    return OPENDAQ_SUCCESS;
}

template <typename TInterface, typename... Interfaces>
ErrCode GenericDevice<TInterface, Interfaces...>::forceUnlock()
{
    auto lock = this->getRecursiveConfigLock2();

    ErrCode status = forceUnlockInternal();
    OPENDAQ_RETURN_IF_FAILED(status);

    ListPtr<IDevice> devices;
    status = this->getDevices(&devices, search::Any());
    OPENDAQ_RETURN_IF_FAILED(status);

    for (SizeT i = 0; i < devices.getCount(); i++)
    {
        status = devices[i].asPtr<IDevicePrivate>()->forceUnlock();
        OPENDAQ_RETURN_IF_FAILED(status);
    }

    if (!this->coreEventMuted && this->coreEvent.assigned())
        this->triggerCoreEvent(CoreEventArgsDeviceLockStateChanged(false));

    return OPENDAQ_SUCCESS;
}

template <typename TInterface, typename ... Interfaces>
ErrCode GenericDevice<TInterface, Interfaces...>::submitNetworkConfiguration(IString* ifaceName, IPropertyObject* config)
{
    OPENDAQ_PARAM_NOT_NULL(ifaceName);
    OPENDAQ_PARAM_NOT_NULL(config);

    if (!this->isRootDevice)
        return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_INVALIDSTATE, "Device must be set as root to manage network configuration.");

    const auto ifaceNamePtr = StringPtr::Borrow(ifaceName);
    const auto configPtr = PropertyObjectPtr::Borrow(config);
    const ErrCode errCode = wrapHandler(this, &Self::onSubmitNetworkConfiguration, ifaceNamePtr, configPtr);
    OPENDAQ_RETURN_IF_FAILED(errCode);

    return errCode;
}

template <typename TInterface, typename ... Interfaces>
ErrCode GenericDevice<TInterface, Interfaces...>::retrieveNetworkConfiguration(IString* ifaceName, IPropertyObject** config)
{
    OPENDAQ_PARAM_NOT_NULL(ifaceName);
    OPENDAQ_PARAM_NOT_NULL(config);

    if (!this->isRootDevice)
        return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_INVALIDSTATE, "Device must be set as root to manage network configuration.");

    PropertyObjectPtr configPtr;
    const auto ifaceNamePtr = StringPtr::Borrow(ifaceName);
    const ErrCode errCode = wrapHandlerReturn(this, &Self::onRetrieveNetworkConfiguration, configPtr, ifaceNamePtr);
    OPENDAQ_RETURN_IF_FAILED(errCode);

    *config = configPtr.detach();
    return errCode;
}

template <typename TInterface, typename ... Interfaces>
ErrCode GenericDevice<TInterface, Interfaces...>::getNetworkConfigurationEnabled(Bool* enabled)
{
    OPENDAQ_PARAM_NOT_NULL(enabled);

    const ErrCode errCode = wrapHandlerReturn(this, &Self::onGetNetworkConfigurationEnabled, *enabled);
    OPENDAQ_RETURN_IF_FAILED(errCode);
    return errCode;
}

template <typename TInterface, typename ... Interfaces>
ErrCode GenericDevice<TInterface, Interfaces...>::getNetworkInterfaceNames(IList** ifaceNames)
{
    OPENDAQ_PARAM_NOT_NULL(ifaceNames);

    if (!this->isRootDevice)
        return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_INVALIDSTATE, "Device must be set as root to manage network configuration.");

    ListPtr<IString> ifaceNamesPtr;
    const ErrCode errCode = wrapHandlerReturn(this, &Self::onGetNetworkInterfaceNames, ifaceNamesPtr);
    OPENDAQ_RETURN_IF_FAILED(errCode);

    *ifaceNames = ifaceNamesPtr.detach();
    return errCode;
}

template <typename TInterface, typename ... Interfaces>
ErrCode GenericDevice<TInterface, Interfaces...>::getInputsOutputsFolder(IFolder** inputsOutputsFolder)
{
    OPENDAQ_PARAM_NOT_NULL(inputsOutputsFolder);

    if (this->isComponentRemoved)
        return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_COMPONENT_REMOVED);

    *inputsOutputsFolder = ioFolder.addRefAndReturn();
    return OPENDAQ_SUCCESS;
}

template <typename TInterface, typename... Interfaces>
ErrCode GenericDevice<TInterface, Interfaces...>::getCustomComponents(IList** customComponents)
{
    OPENDAQ_PARAM_NOT_NULL(customComponents);

    if (this->isComponentRemoved)
        return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_COMPONENT_REMOVED);

    auto componentsList = List<IComponent>();
    for (const auto& component : this->components)
    {
        if (!this->defaultComponents.count(component.getLocalId()))
            componentsList.pushBack(component);
    }

    *customComponents = componentsList.detach();
    return OPENDAQ_SUCCESS;
}

template <typename TInterface, typename... Interfaces>
ErrCode GenericDevice<TInterface, Interfaces...>::getSignals(IList** signals, ISearchFilter* searchFilter)
{
    OPENDAQ_PARAM_NOT_NULL(signals);

    if (this->isComponentRemoved)
        return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_COMPONENT_REMOVED);

    if (!searchFilter)
        return this->signals->getItems(signals);

    const auto searchFilterPtr = SearchFilterPtr::Borrow(searchFilter);
    if(searchFilterPtr.supportsInterface<IRecursiveSearch>())
    {
        const ErrCode errCode = daqTry([&]
        {
            *signals = getSignalsRecursiveInternal(searchFilter).detach();
            return OPENDAQ_SUCCESS;
        });
        OPENDAQ_RETURN_IF_FAILED(errCode);
        return errCode;
    }

    return this->signals->getItems(signals, searchFilter);
}

template <typename TInterface, typename ... Interfaces>
ErrCode GenericDevice<TInterface, Interfaces...>::getSignalsRecursive(IList** signals, ISearchFilter* searchFilter)
{
    OPENDAQ_PARAM_NOT_NULL(signals);

    if (this->isComponentRemoved)
        return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_COMPONENT_REMOVED);

    const ErrCode errCode = daqTry([&]
    {
        SearchFilterPtr filter;
        if (!searchFilter)
            filter = search::Recursive(search::Visible());
        else
            filter = search::Recursive(searchFilter);

        *signals = getSignalsRecursiveInternal(filter).detach();
        return OPENDAQ_SUCCESS;
    });
    OPENDAQ_RETURN_IF_FAILED(errCode);
    return errCode;
}

template <typename TInterface, typename... Interfaces>
ListPtr<ISignal> GenericDevice<TInterface, Interfaces...>::getSignalsRecursiveInternal(const SearchFilterPtr& searchFilter)
{
    tsl::ordered_set<SignalPtr, ComponentHash, ComponentEqualTo> allSignals;

    ListPtr<IChannel> chList = List<IChannel>();
    getChannelsFromFolder(chList, this->ioFolder, searchFilter, false);
    for (const auto& ch : chList)
        if (searchFilter.visitChildren(ch))
            for (const auto& signal : ch.getSignals(searchFilter))
                allSignals.insert(signal);

    for (const SignalPtr& devSig : this->signals.getItems(searchFilter))
        allSignals.insert(devSig);

    for (const FunctionBlockPtr& functionBlock : this->functionBlocks.getItems(search::Any()))
        if (searchFilter.visitChildren(functionBlock))
            for (const auto& signal : functionBlock.getSignals(searchFilter))
                allSignals.insert(signal);

    for (const DevicePtr& device : this->devices.getItems(search::Any()))
        if (searchFilter.visitChildren(device))
            for (const auto& signal : device.getSignals(searchFilter))
                allSignals.insert(signal);

    // Copy tsl set to openDAQ list
    auto signalList = List<ISignal>();
    for (const auto& signal : allSignals)
        signalList.pushBack(signal);

    return signalList;
}

template <typename TInterface, typename... Interfaces>
template <class ChannelImpl, class... Params>
ChannelPtr GenericDevice<TInterface, Interfaces...>::createAndAddChannel(const FolderConfigPtr& parentFolder,
                                                                         const StringPtr& localId,
                                                                         Params&&... params)
{
    auto ch = createWithImplementation<IChannel, ChannelImpl>(
        this->context,
        parentFolder,
        localId,
        std::forward<Params>(params)...
    );

    parentFolder.addItem(ch);
    return ch;
}

template <typename TInterface, typename... Interfaces>
template <class ChannelImpl, class... Params>
ChannelPtr GenericDevice<TInterface, Interfaces...>::createAndAddChannelWithPermissions(const FolderConfigPtr& parentFolder,
                                                                                        const StringPtr& localId,
                                                                                        const PermissionsPtr& permissions,
                                                                                        Params&&... params)
{
    ChannelPtr ch = createWithImplementation<IChannel, ChannelImpl>(this->context, parentFolder, localId, std::forward<Params>(params)...);

    ch.getPermissionManager().setPermissions(permissions);

    parentFolder.addItem(ch);
    return ch;
}

template <typename TInterface, typename ... Interfaces>
void GenericDevice<TInterface, Interfaces...>::removeChannel(const FolderConfigPtr& parentFolder, const ChannelPtr& channel)
{
    if (parentFolder == nullptr)
    {
        const auto folder = channel.getParent().asPtr<IFolderConfig>();
        folder.removeItem(channel);
    }
    else
        parentFolder.removeItem(channel);
}

template <typename TInterface, typename... Interfaces>
bool GenericDevice<TInterface, Interfaces...>::hasChannel(const FolderConfigPtr& parentFolder, const ChannelPtr& channel)
{
    if (parentFolder == nullptr)
    {
        const auto folder = channel.getParent().asPtr<IFolderConfig>();
        return folder.hasItem(channel.getLocalId());
    }
    else
        return parentFolder.hasItem(channel.getLocalId());
}

template <typename TInterface, typename... Interfaces>
ErrCode GenericDevice<TInterface, Interfaces...>::getTicksSinceOrigin(uint64_t* ticks)
{
    OPENDAQ_PARAM_NOT_NULL(ticks);

    if (this->isComponentRemoved)
        return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_COMPONENT_REMOVED);

    ErrCode errCode = wrapHandlerReturn(this, &Self::onGetTicksSinceOrigin, *ticks);
    OPENDAQ_RETURN_IF_FAILED(errCode);

    return errCode;
}

template <typename TInterface, typename... Interfaces>
uint64_t GenericDevice<TInterface, Interfaces...>::onGetTicksSinceOrigin()
{
    return 0;
}

template <typename TInterface, typename... Interfaces>
ErrCode INTERFACE_FUNC GenericDevice<TInterface, Interfaces...>::getSerializeId(ConstCharPtr* id) const
{
    OPENDAQ_PARAM_NOT_NULL(id);

    *id = SerializeId();

    return OPENDAQ_SUCCESS;
}

template <typename TInterface, typename... Interfaces>
ConstCharPtr GenericDevice<TInterface, Interfaces...>::SerializeId()
{
    return "Device";
}

template <typename TInterface, typename... Interfaces>
ErrCode GenericDevice<TInterface, Interfaces...>::Deserialize(ISerializedObject* serialized,
                                                              IBaseObject* context,
                                                              IFunction* factoryCallback,
                                                              IBaseObject** obj)
{
    OPENDAQ_PARAM_NOT_NULL(obj);

    const ErrCode errCode = daqTry([&obj, &serialized, &context, &factoryCallback]()
    {
        *obj = Super::DeserializeComponent(
            serialized,
            context,
            factoryCallback,
            [](const SerializedObjectPtr&,
                const ComponentDeserializeContextPtr& deserializeContext,
                const StringPtr& className) -> BaseObjectPtr
            {
                return createWithImplementation<IDevice, Device>(
                    deserializeContext.getContext(),
                    deserializeContext.getParent(),
                    deserializeContext.getLocalId(),
                    className);
            }).detach();
    });
    OPENDAQ_RETURN_IF_FAILED(errCode);
    return errCode;
}

template <typename TInterface, typename... Interfaces>
ErrCode GenericDevice<TInterface, Interfaces...>::getAvailableFunctionBlockTypes(IDict** functionBlockTypes)
{
    return this->getAvailableFunctionBlockTypesInternal(functionBlockTypes);
}

template <typename TInterface, typename... Interfaces>
DictPtr<IString, IFunctionBlockType> GenericDevice<TInterface, Interfaces...>::onGetAvailableFunctionBlockTypes()
{
    auto availableTypes = Dict<IString, IFunctionBlockType>();

    if (!this->isRootDevice && !this->allowAddFunctionBlocksFromModules())
        return availableTypes;

    auto lock = this->getRecursiveConfigLock2();
    const ModuleManagerUtilsPtr managerUtils = this->context.getModuleManager().template asPtr<IModuleManagerUtils>();
    return managerUtils.getAvailableFunctionBlockTypes().detach();
}

template <typename TInterface, typename... Interfaces>
ErrCode GenericDevice<TInterface, Interfaces...>::addFunctionBlock(IFunctionBlock** functionBlock, IString* typeId, IPropertyObject* config)
{
    return this->addFunctionBlockInternal(functionBlock, typeId, config);
}

template <typename TInterface, typename... Interfaces>
FunctionBlockPtr GenericDevice<TInterface, Interfaces...>::onAddFunctionBlock(const StringPtr& typeId,
                                                                              const PropertyObjectPtr& config)
{
    if (!this->isRootDevice && !allowAddFunctionBlocksFromModules())
        DAQ_THROW_EXCEPTION(NotSupportedException, "Device does not support adding nested function blocks.");

    auto lock = this->getRecursiveConfigLock2();
    const ModuleManagerUtilsPtr managerUtils = this->context.getModuleManager().template asPtr<IModuleManagerUtils>();
    FunctionBlockPtr fb = managerUtils.createFunctionBlock(typeId, this->functionBlocks, config);
    this->functionBlocks.addItem(fb);

    return fb;
}

template <typename TInterface, typename... Interfaces>
ErrCode GenericDevice<TInterface, Interfaces...>::removeFunctionBlock(IFunctionBlock* functionBlock)
{
    return this->removeFunctionBlockInternal(functionBlock);
}

template <typename TInterface, typename... Interfaces>
void GenericDevice<TInterface, Interfaces...>::onRemoveFunctionBlock(const FunctionBlockPtr& functionBlock)
{
    if (!this->isRootDevice && !allowAddFunctionBlocksFromModules())
        DAQ_THROW_EXCEPTION(InvalidOperationException, "Device does not allow adding/removing function blocks.");

    auto types = onGetAvailableFunctionBlockTypes();
    auto typeId = functionBlock.getFunctionBlockType().getId();
    if (!types.hasKey(typeId))
        DAQ_THROW_EXCEPTION(InvalidOperationException, "Function block being removed is a static-type. Its type is not in the list of available function block types.");

    auto lock = this->getRecursiveConfigLock2();
    this->functionBlocks.removeItem(functionBlock);
}

template <typename TInterface, typename... Interfaces>
ErrCode GenericDevice<TInterface, Interfaces...>::getFunctionBlocks(IList** functionBlocks, ISearchFilter* searchFilter)
{
    OPENDAQ_PARAM_NOT_NULL(functionBlocks);

    if (this->isComponentRemoved)
        return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_COMPONENT_REMOVED);

    if (!searchFilter)
        return this->functionBlocks->getItems(functionBlocks);

    const auto searchFilterPtr = SearchFilterPtr::Borrow(searchFilter);
    if(searchFilterPtr.supportsInterface<IRecursiveSearch>())
    {
        const ErrCode errCode = daqTry([&]
        {
            *functionBlocks = getFunctionBlocksRecursive(searchFilter).detach();
            return OPENDAQ_SUCCESS;
        });
        OPENDAQ_RETURN_IF_FAILED(errCode);
        return errCode;
    }

    return this->functionBlocks->getItems(functionBlocks, searchFilter);
}

template <typename TInterface, typename ... Interfaces>
ListPtr<IFunctionBlock> GenericDevice<TInterface, Interfaces...>::getFunctionBlocksRecursive(const SearchFilterPtr& searchFilter)
{
    tsl::ordered_set<FunctionBlockPtr, ComponentHash, ComponentEqualTo> allFbs;

    for (const FunctionBlockPtr& fb : this->functionBlocks.getItems(search::Any()))
        if (searchFilter.acceptsObject(fb))
            allFbs.insert(fb);

    for (const DevicePtr& dev : this->devices.getItems(search::Any()))
        if (searchFilter.visitChildren(dev))
            for (const auto& fb : dev.getFunctionBlocks(searchFilter))
                allFbs.insert(fb);

    auto fbList = List<IFunctionBlock>();
    for (const auto& ch : allFbs)
        fbList.pushBack(ch);

    return fbList;
}

template <typename TInterface, typename... Interfaces>
ErrCode GenericDevice<TInterface, Interfaces...>::getChannels(IList** channels, ISearchFilter* searchFilter)
{
    OPENDAQ_PARAM_NOT_NULL(channels);

    if (this->isComponentRemoved)
        return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_COMPONENT_REMOVED);

    if (!searchFilter)
    {
        ListPtr<IChannel> chList = List<IChannel>();
        getChannelsFromFolder(chList, this->ioFolder, search::Visible());
        *channels = chList.detach();
        return OPENDAQ_SUCCESS;
    }

    const auto searchFilterPtr = SearchFilterPtr::Borrow(searchFilter);
    if(searchFilterPtr.supportsInterface<IRecursiveSearch>())
    {
        const ErrCode errCode = daqTry([&]
        {
            *channels = getChannelsRecursiveInternal(searchFilter).detach();
            return OPENDAQ_SUCCESS;
        });
        OPENDAQ_RETURN_IF_FAILED(errCode);
        return errCode;
    }

    ListPtr<IChannel> chList = List<IChannel>();
    getChannelsFromFolder(chList, this->ioFolder, searchFilter);
    *channels = chList.detach();
    return OPENDAQ_SUCCESS;
}

template <typename TInterface, typename ... Interfaces>
ErrCode GenericDevice<TInterface, Interfaces...>::getChannelsRecursive(IList** channels, ISearchFilter* searchFilter)
{
    OPENDAQ_PARAM_NOT_NULL(channels);

    if (this->isComponentRemoved)
        return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_COMPONENT_REMOVED);

    const ErrCode errCode = daqTry([&]
    {
        SearchFilterPtr filter;
        if (!searchFilter)
            filter = search::Recursive(search::Visible());
        else
            filter = search::Recursive(searchFilter);

        *channels = getChannelsRecursiveInternal(filter).detach();
    });
    OPENDAQ_RETURN_IF_FAILED(errCode);
    return errCode;
}

template <typename TInterface, typename... Interfaces>
ErrCode GenericDevice<TInterface, Interfaces...>::addServer(IString* typeId, IPropertyObject* config, IServer** server)
{
    OPENDAQ_PARAM_NOT_NULL(server);
    OPENDAQ_PARAM_NOT_NULL(typeId);

    if (this->isComponentRemoved)
        return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_COMPONENT_REMOVED);

    ServerPtr serverPtr;
    const ErrCode errCode = wrapHandlerReturn(this, &Self::onAddServer, serverPtr, typeId, config);
    OPENDAQ_RETURN_IF_FAILED(errCode);

    *server = serverPtr.detach();
    return errCode;
}

template <typename TInterface, typename... Interfaces>
ErrCode GenericDevice<TInterface, Interfaces...>::removeServer(IServer* server)
{
    OPENDAQ_PARAM_NOT_NULL(server);

    if (this->isComponentRemoved)
        return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_COMPONENT_REMOVED);

    const auto serverPtr = ServerPtr::Borrow(server);
    const ErrCode errCode = wrapHandler(this, &Self::onRemoveServer, serverPtr);
    OPENDAQ_RETURN_IF_FAILED(errCode);

    return errCode;
}

template <typename TInterface, typename... Interfaces>
ErrCode GenericDevice<TInterface, Interfaces...>::getServers(IList** servers)
{
    OPENDAQ_PARAM_NOT_NULL(servers);

    if (this->isComponentRemoved)
        return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_COMPONENT_REMOVED);

    return this->servers->getItems(servers);
}

template <typename TInterface, typename... Interfaces>
ErrCode GenericDevice<TInterface, Interfaces...>::lock()
{
    return this->lock(nullptr);
}

template <typename TInterface, typename... Interfaces>
ErrCode GenericDevice<TInterface, Interfaces...>::unlock()
{
    return this->unlock(nullptr);
}

template <typename TInterface, typename... Interfaces>
ErrCode GenericDevice<TInterface, Interfaces...>::isLocked(Bool* locked)
{
    OPENDAQ_PARAM_NOT_NULL(locked);

    auto lock = this->getRecursiveConfigLock2();
    return isLockedInternal(locked);
}

template <typename TInterface, typename... Interfaces>
ListPtr<ILogFileInfo> GenericDevice<TInterface, Interfaces...>::onGetLogFileInfos()
{
    return List<ILogFileInfo>();
}

template <typename TInterface, typename... Interfaces>
ErrCode GenericDevice<TInterface, Interfaces...>::getLogFileInfos(IList** logFileInfos)
{
    OPENDAQ_PARAM_NOT_NULL(logFileInfos);

    ListPtr<ILogFileInfo> logFileInfosPtr;
    const ErrCode errCode = wrapHandlerReturn(this, &Self::onGetLogFileInfos, logFileInfosPtr);
    OPENDAQ_RETURN_IF_FAILED(errCode);

    *logFileInfos = logFileInfosPtr.detach();
    return errCode;
}

template <typename TInterface, typename... Interfaces>
StringPtr GenericDevice<TInterface, Interfaces...>::onGetLog(const StringPtr& /* id */, Int /* size */, Int /* offset */)
{
    return "";
}

template <typename TInterface, typename... Interfaces>
void GenericDevice<TInterface, Interfaces...>::onSubmitNetworkConfiguration(const StringPtr& /*ifaceName*/, const PropertyObjectPtr& /*config*/)
{
    DAQ_THROW_EXCEPTION(NotImplementedException);
}

template <typename TInterface, typename... Interfaces>
PropertyObjectPtr GenericDevice<TInterface, Interfaces...>::onRetrieveNetworkConfiguration(const StringPtr& /*ifaceName*/)
{
    DAQ_THROW_EXCEPTION(NotImplementedException);
}

template <typename TInterface, typename... Interfaces>
Bool GenericDevice<TInterface, Interfaces...>::onGetNetworkConfigurationEnabled()
{
    return False;
}

template <typename TInterface, typename... Interfaces>
ListPtr<IString> GenericDevice<TInterface, Interfaces...>::onGetNetworkInterfaceNames()
{
    DAQ_THROW_EXCEPTION(NotImplementedException);
}

template <typename TInterface, typename... Interfaces>
ErrCode GenericDevice<TInterface, Interfaces...>::getLog(IString** log, IString* id, Int size, Int offset)
{
    OPENDAQ_PARAM_NOT_NULL(log);
    OPENDAQ_PARAM_NOT_NULL(id);

    if (offset < 0)
        return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_INVALID_ARGUMENT, "Offset must be greater than or equal to 0.");

    if (size < -1)
        return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_INVALID_ARGUMENT, "Size must be greater than or equal to -1.");

    StringPtr logPtr;
    const ErrCode errCode = wrapHandlerReturn(this, &Self::onGetLog, logPtr, id, size, offset);
    OPENDAQ_RETURN_IF_FAILED(errCode);

    *log = logPtr.detach();
    return errCode;
}

template <typename TInterface, typename ... Interfaces>
ListPtr<IChannel> GenericDevice<TInterface, Interfaces...>::getChannelsRecursiveInternal(const SearchFilterPtr& searchFilter)
{
    tsl::ordered_set<ChannelPtr, ComponentHash, ComponentEqualTo> allChannels;

    ListPtr<IChannel> chList = List<IChannel>();
    getChannelsFromFolder(chList, this->ioFolder, searchFilter);
    for (const ChannelPtr& ch : chList)
        allChannels.insert(ch);

    for (const DevicePtr& dev : this->devices.getItems(search::Any()))
        if (searchFilter.visitChildren(dev))
            for (const ChannelPtr& ch : dev.getChannels(searchFilter))
                allChannels.insert(ch);

    chList = List<IChannel>();
    for (const auto& ch : allChannels)
        chList.pushBack(ch);

    return chList;
}

template <typename TInterface, typename... Interfaces>
ErrCode GenericDevice<TInterface, Interfaces...>::getConnectionStatusContainer(IComponentStatusContainer** statusContainer)
{
    OPENDAQ_PARAM_NOT_NULL(statusContainer);

    auto ret = this->connectionStatusContainer.template asPtr<IComponentStatusContainer>();
    *statusContainer = ret.detach();

    return OPENDAQ_SUCCESS;
}

template <typename TInterface, typename... Interfaces>
ListPtr<ILockGuard> GenericDevice<TInterface, Interfaces...>::getTreeLockGuard()
{
    auto lockGuardList = List<ILockGuard>();

    LockGuardPtr lockGuard;
    this->getRecursiveLockGuard(&lockGuard);
    lockGuardList.pushBack(lockGuard);

    auto excludeIds =
        search::Or(search::Or(search::InterfaceId(IDevice::Id), search::InterfaceId(ISignal::Id)), search::InterfaceId(IInputPort::Id));

    ListPtr<IComponent> items;
    this->getItems(&items, search::Recursive(search::Not(excludeIds)));
    if (!items.assigned())
        return lockGuardList;

    for (const auto& item : items)
    {
        auto objProtected = item.template asPtrOrNull<IPropertyObjectInternal>(true);
        if (objProtected.assigned())
            lockGuardList.pushBack(objProtected.getRecursiveLockGuard());
    }

    return lockGuardList;
}

template <typename TInterface, typename... Interfaces>
std::set<OperationModeType> GenericDevice<TInterface, Interfaces...>::onGetAvailableOperationModes()
{
    return {OperationModeType::Operation};
}

template <typename TInterface, typename... Interfaces>
OperationModeType GenericDevice<TInterface, Interfaces...>::onGetDefaultOperationMode()
{
    // Devices that do not list Operation start in SafeOperation
    if (this->onGetAvailableOperationModes().count(OperationModeType::Operation))
        return OperationModeType::Operation;
    return OperationModeType::SafeOperation;
}

template <typename TInterface, typename... Interfaces>
ErrCode GenericDevice<TInterface, Interfaces...>::getAvailableOperationModes(IList** availableOpModes)
{
    OPENDAQ_PARAM_NOT_NULL(availableOpModes);

    if (!this->availableOperationModes.assigned())
    {
        std::set<OperationModeType> modes;
        const ErrCode errCode = wrapHandlerReturn(this, &Self::onGetAvailableOperationModes, modes);
        OPENDAQ_RETURN_IF_FAILED(errCode);

        this->availableOperationModes = List<IInteger>();
        for (auto mode : modes)
            availableOperationModes.pushBack(static_cast<Int>(mode));

        this->availableOperationModes.freeze();
    }

    *availableOpModes = this->availableOperationModes.addRefAndReturn();
    return OPENDAQ_SUCCESS;
}

template <typename TInterface, typename... Interfaces>
ErrCode GenericDevice<TInterface, Interfaces...>::updateOperationModeNoCoreEvent(OperationModeType modeType)
{
    const ErrCode errCode = wrapHandler(this, &Self::onOperationModeChanged, modeType);
    OPENDAQ_RETURN_IF_FAILED(errCode);

    this->operationMode = modeType;
    return errCode;
}

template <typename TInterface, typename... Interfaces>
ErrCode GenericDevice<TInterface, Interfaces...>::updateOperationModeInternal(OperationModeType modeType)
{
    const ErrCode errCode = this->updateOperationModeNoCoreEvent(modeType);
    OPENDAQ_RETURN_IF_FAILED(errCode);
    if (!this->coreEventMuted && this->coreEvent.assigned())
        this->triggerCoreEvent(CoreEventArgsDeviceOperationModeChanged(static_cast<Int>(modeType)));
    return errCode;
}

template <typename TInterface, typename... Interfaces>
ErrCode GenericDevice<TInterface, Interfaces...>::updateOperationMode(OperationModeType /*modeType*/)
{
    // This method gets called when a device is added to the IFolder. Device ignores its parent's operation mode and
    // enters default operation mode.
    return this->updateOperationModeInternal(this->onGetDefaultOperationMode());
}

template <typename TInterface, typename... Interfaces>
ErrCode GenericDevice<TInterface, Interfaces...>::setParentActive(Bool parentActive, Bool onUpdate)
{
    if (this->isRootDevice)
        return OPENDAQ_IGNORED;
    return Super::setParentActive(parentActive, onUpdate);
}

template <typename TInterface, typename... Interfaces>
ErrCode GenericDevice<TInterface, Interfaces...>::setOperationMode(OperationModeType modeType)
{
    if (this->onGetAvailableOperationModes().count(modeType) == 0)
        return OPENDAQ_IGNORED;

    auto lockGuardList = this->getTreeLockGuard();

    ErrCode errCode = this->updateOperationModeInternal(modeType);
    OPENDAQ_RETURN_IF_FAILED(errCode);

    for (const auto& component : this->components)
    {
        if (component == this->devices)
            continue;

        auto componentPrivate = component.template asPtrOrNull<IComponentPrivate>(true);
        if (!componentPrivate.assigned())
            continue;

        errCode = componentPrivate->updateOperationMode(modeType);
        OPENDAQ_RETURN_IF_FAILED(errCode);
    }

    return OPENDAQ_SUCCESS;
}

template <typename TInterface, typename... Interfaces>
ErrCode GenericDevice<TInterface, Interfaces...>::setOperationModeRecursive(OperationModeType modeType)
{
    ErrCode errCode = setOperationMode(modeType);
    OPENDAQ_RETURN_IF_FAILED(errCode);

    for (const DevicePtr & dev: this->devices.getItems(search::Any()))
    {
        errCode = dev->setOperationModeRecursive(modeType);
        OPENDAQ_RETURN_IF_FAILED(errCode);
    }
    return OPENDAQ_SUCCESS;
}

template <typename TInterface, typename... Interfaces>
ErrCode GenericDevice<TInterface, Interfaces...>::getOperationMode(OperationModeType* modeType)
{
    OPENDAQ_PARAM_NOT_NULL(modeType);
    *modeType = this->operationMode;
    return OPENDAQ_SUCCESS;
}

template <typename TInterface, typename... Interfaces>
void GenericDevice<TInterface, Interfaces...>::getChannelsFromFolder(ListPtr<IChannel>& channelList, const FolderPtr& folder, const SearchFilterPtr& searchFilter, bool filterChannels)
{
    for (const auto& item : folder.getItems(search::Any()))
    {
        if (item.supportsInterface<IChannel>())
        {
            if (filterChannels && !searchFilter.acceptsObject(item))
                continue;

            channelList.pushBack(item);
        }
        else if (item.supportsInterface<IIoFolderConfig>() && searchFilter.visitChildren(item))
            getChannelsFromFolder(channelList, item, searchFilter, filterChannels);
    }
}

template <typename TInterface, typename... Interfaces>
ErrCode GenericDevice<TInterface, Interfaces...>::getAvailableDevices(IList** availableDevices)
{
    OPENDAQ_PARAM_NOT_NULL(availableDevices);

    if (this->isComponentRemoved)
        return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_COMPONENT_REMOVED);

    ListPtr<IDeviceInfo> availableDevicesPtr;
    const ErrCode errCode = wrapHandlerReturn(this, &Self::onGetAvailableDevices, availableDevicesPtr);
    OPENDAQ_RETURN_IF_FAILED(errCode);

    *availableDevices = availableDevicesPtr.detach();
    return errCode;
}

template <typename TInterface, typename... Interfaces>
ListPtr<IDeviceInfo> GenericDevice<TInterface, Interfaces...>::onGetAvailableDevices()
{
    if (!allowAddDevicesFromModules())
        return List<IDeviceInfo>();

    auto lock = this->getRecursiveConfigLock2();
    const ModuleManagerUtilsPtr managerUtils = this->context.getModuleManager().template asPtr<IModuleManagerUtils>();
    return managerUtils.getAvailableDevices();
}

template <typename TInterface, typename... Interfaces>
ErrCode GenericDevice<TInterface, Interfaces...>::getAvailableDeviceTypes(IDict** deviceTypes)
{
    OPENDAQ_PARAM_NOT_NULL(deviceTypes);

    if (this->isComponentRemoved)
        return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_COMPONENT_REMOVED);

    DictPtr<IString, IDeviceType> dict;
    const ErrCode errCode = wrapHandlerReturn(this, &GenericDevice<TInterface, Interfaces...>::onGetAvailableDeviceTypes, dict);
    OPENDAQ_RETURN_IF_FAILED(errCode);

    *deviceTypes = dict.detach();
    return errCode;
}

template <typename TInterface, typename... Interfaces>
DictPtr<IString, IDeviceType> GenericDevice<TInterface, Interfaces...>::onGetAvailableDeviceTypes()
{
    if (!allowAddDevicesFromModules())
        return Dict<IString, IDeviceType>();

    auto lock = this->getRecursiveConfigLock2();
    const ModuleManagerUtilsPtr managerUtils = this->context.getModuleManager().template asPtr<IModuleManagerUtils>();
    return managerUtils.getAvailableDeviceTypes();
}

template <typename TInterface, typename... Interfaces>
ErrCode GenericDevice<TInterface, Interfaces...>::getAvailableStreamingTypes(IDict** streamingTypes)
{
    OPENDAQ_PARAM_NOT_NULL(streamingTypes);

    if (this->isComponentRemoved)
        return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_COMPONENT_REMOVED);

    DictPtr<IString, IStreamingType> dict;
    const ErrCode errCode = wrapHandlerReturn(this, &GenericDevice<TInterface, Interfaces...>::onGetAvailableStreamingTypes, dict);
    OPENDAQ_RETURN_IF_FAILED(errCode);

    *streamingTypes = dict.detach();
    return errCode;
}

template <typename TInterface, typename... Interfaces>
DictPtr<IString, IStreamingType> GenericDevice<TInterface, Interfaces...>::onGetAvailableStreamingTypes()
{
    return Dict<IString, IStreamingType>();
}

template <typename TInterface, typename... Interfaces>
ErrCode GenericDevice<TInterface, Interfaces...>::addDevice(IDevice** device, IString* connectionString, IPropertyObject* config)
{
    OPENDAQ_PARAM_NOT_NULL(connectionString);
    OPENDAQ_PARAM_NOT_NULL(device);

    if (this->isComponentRemoved)
        return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_COMPONENT_REMOVED);

    DevicePtr devicePtr;
    const ErrCode errCode = wrapHandlerReturn(this, &Self::onAddDevice, devicePtr, connectionString, config);
    OPENDAQ_RETURN_IF_FAILED(errCode);

    *device = devicePtr.detach();
    return errCode;
}

template <typename TInterface, typename... Interfaces>
ErrCode GenericDevice<TInterface, Interfaces...>::addDevices(IDict** devices, IDict* connectionArgs, IDict* errCodes, IDict* errorInfos)
{
    OPENDAQ_PARAM_NOT_NULL(connectionArgs);
    OPENDAQ_PARAM_NOT_NULL(devices);

    if (this->isComponentRemoved)
        return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_COMPONENT_REMOVED);

    DictPtr<IString, IPropertyObject> connectionArgsDictPtr = DictPtr<IString, IPropertyObject>::Borrow(connectionArgs);
    if (connectionArgsDictPtr.getCount() == 0)
        return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_INVALIDPARAMETER, "None connection arguments provided");

    DictPtr<IString, IDevice> devicesDictPtr;
    const ErrCode errCode = wrapHandlerReturn(this, &Self::onAddDevices, devicesDictPtr, connectionArgs, errCodes, errorInfos);
    OPENDAQ_RETURN_IF_FAILED(errCode);

    if (!devicesDictPtr.assigned())
        return OPENDAQ_IGNORED;

    SizeT addedDevicesCount = 0;
    for (const auto& [_, device] : devicesDictPtr)
        addedDevicesCount += device.assigned();

    *devices = devicesDictPtr.detach();
    if (addedDevicesCount == connectionArgsDictPtr.getCount())
        return OPENDAQ_SUCCESS;
    else if (addedDevicesCount == 0)
        return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_GENERALERROR, "No devices were added");
    else
        return OPENDAQ_PARTIAL_SUCCESS;
}

template <typename TInterface, typename... Interfaces>
DevicePtr GenericDevice<TInterface, Interfaces...>::onAddDevice(const StringPtr& connectionString, const PropertyObjectPtr& config)
{
    if (!allowAddDevicesFromModules())
        return nullptr;

    auto lock = this->getRecursiveConfigLock2();

    const ModuleManagerUtilsPtr managerUtils = this->context.getModuleManager().template asPtr<IModuleManagerUtils>();
    auto device = managerUtils.createDevice(connectionString, devices, config);
    addSubDevice(device);

    return device;
}

template <typename TInterface, typename... Interfaces>
ErrCode GenericDevice<TInterface, Interfaces...>::addStreaming(IStreaming** streaming, IString* connectionString, IPropertyObject* config)
{
    OPENDAQ_PARAM_NOT_NULL(connectionString);
    OPENDAQ_PARAM_NOT_NULL(streaming);

    if (this->isComponentRemoved)
        return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_COMPONENT_REMOVED);

    StreamingPtr streamingPtr;
    const ErrCode errCode = wrapHandlerReturn(this, &Self::onAddStreaming, streamingPtr, connectionString, config);
    OPENDAQ_RETURN_IF_FAILED(errCode);

    *streaming = streamingPtr.detach();
    return errCode;
}

template <typename TInterface, typename... Interfaces>
StreamingPtr GenericDevice<TInterface, Interfaces...>::onAddStreaming(const StringPtr& /*connectionString*/, const PropertyObjectPtr& /*config*/)
{
    DAQ_THROW_EXCEPTION(NotImplementedException);
}

template <typename TInterface, typename... Interfaces>
ServerPtr GenericDevice<TInterface, Interfaces...>::onAddServer(const StringPtr& typeId, const PropertyObjectPtr& config)
{
    const ModuleManagerUtilsPtr managerUtils = this->context.getModuleManager().template asPtr<IModuleManagerUtils>();
    ServerPtr server = managerUtils.createServer(typeId, this->template thisPtr<DevicePtr>(), config);

    auto lock = this->getRecursiveConfigLock2();
    if (!this->isRootDevice)
        DAQ_THROW_EXCEPTION(NotFoundException, "Device does not allow adding/removing servers.");
    this->servers.addItem(server);

    return server;
}

template <typename TInterface, typename... Interfaces>
void GenericDevice<TInterface, Interfaces...>::onRemoveServer(const ServerPtr& server)
{
    auto lock = this->getRecursiveConfigLock2();

    if (!this->isRootDevice)
        DAQ_THROW_EXCEPTION(NotFoundException, "Device does not allow adding/removing servers.");

    this->servers.removeItem(server);
}

template <typename TInterface, typename... Interfaces>
ErrCode GenericDevice<TInterface, Interfaces...>::removeDevice(IDevice* device)
{
    OPENDAQ_PARAM_NOT_NULL(device);

    if (this->isComponentRemoved)
        return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_COMPONENT_REMOVED);

    const auto devicePtr = DevicePtr::Borrow(device);
    const ErrCode errCode = wrapHandler(this, &Self::onRemoveDevice, devicePtr);
    OPENDAQ_RETURN_IF_FAILED(errCode);

    return errCode;
}

template <typename TInterface, typename... Interfaces>
void GenericDevice<TInterface, Interfaces...>::onRemoveDevice(const DevicePtr& device)
{
    auto lock = this->getRecursiveConfigLock2();

    DeviceTypePtr removedDeviceType;
    if (const auto mirroredDevice = device.asPtrOrNull<IMirroredDevice>(); mirroredDevice.assigned())
    {
        removedDeviceType = mirroredDevice.getMirroredDeviceType();
    }
    else
    {
        auto info = device.getInfo();
        if (!info.assigned())
            DAQ_THROW_EXCEPTION(InvalidStateException, "Device with ID {} is missing its device info object.", device.getLocalId());

        removedDeviceType = info.getDeviceType();
    }

    if (removedDeviceType.assigned())
    {
        auto types = onGetAvailableDeviceTypes();
        auto typeId = removedDeviceType.getId();
        if (!types.hasKey(typeId))
            DAQ_THROW_EXCEPTION(InvalidOperationException, "Device being removed is a static-type. Its type is not in the list of available device types.");
    }

    this->devices.removeItem(device);
}

template <typename TInterface, typename ... Interfaces>
DictPtr<IString, IDevice> GenericDevice<TInterface, Interfaces...>::onAddDevices(const DictPtr<IString, IPropertyObject>& connectionArgs,
                                                                                 DictPtr<IString, IInteger> errCodes,
                                                                                 DictPtr<IString, IErrorInfo> errorInfos)
{
    if (!allowAddDevicesFromModules())
    {
        for (const auto& [connectionString, _] : connectionArgs)
        {
            ObjectPtr<IErrorInfo> errorInfo;
            ErrCode errCode = DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_NOT_SUPPORTED, "Addition devices from modules not supported.");
            daqGetErrorInfo(&errorInfo);
            daqClearErrorInfo();
            if (errCodes.assigned())
                errCodes[connectionString] = errCode;
            if (errorInfos.assigned())
                errorInfos[connectionString] = errorInfo;
        }
        return nullptr;
    }

    auto lock = this->getRecursiveConfigLock2();

    const ModuleManagerUtilsPtr managerUtils = this->context.getModuleManager().template asPtr<IModuleManagerUtils>();
    auto createdDevices = managerUtils.createDevices(connectionArgs, devices, errCodes, errorInfos);

    auto addedDevices = Dict<IString, IDevice>();
    for (const auto& [connectionString, device] : createdDevices)
    {
        addedDevices[connectionString] = nullptr;
        if (device.assigned())
        {
            ErrCode errCode = OPENDAQ_SUCCESS;
            ObjectPtr<IErrorInfo> errorInfo = nullptr;
            try
            {
                addSubDevice(device);
                addedDevices[connectionString] = device;
            }
            catch (const DaqException& e)
            {
                errCode = errorFromException(e, this->getThisAsBaseObject());
                daqGetErrorInfo(&errorInfo);
                daqClearErrorInfo();
            }
            catch (const std::exception& e)
            {
                errCode = DAQ_ERROR_FROM_STD_EXCEPTION(e, this->getThisAsBaseObject(), OPENDAQ_ERR_GENERALERROR);
                daqGetErrorInfo(&errorInfo);
                daqClearErrorInfo();
            }
            catch (...)
            {
                errCode = DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_GENERALERROR, "Unknown error occurred while adding device: " + connectionString);
                daqGetErrorInfo(&errorInfo);
                daqClearErrorInfo();
            }
            if (errCodes.assigned())
                errCodes[connectionString] = errCode;
            if (errorInfos.assigned())
                errorInfos[connectionString] = errorInfo;
        }
    }

    return addedDevices;
}

template <typename TInterface, typename ... Interfaces>
PropertyObjectPtr GenericDevice<TInterface, Interfaces...>::onCreateDefaultAddDeviceConfig()
{
    PropertyObjectPtr obj;
    const ModuleManagerUtilsPtr manager = this->context.getModuleManager().template asPtr<IModuleManagerUtils>();
    checkErrorInfo(manager->createDefaultAddDeviceConfig(&obj));

    return obj;
}

template <typename TInterface, typename ... Interfaces>
ErrCode GenericDevice<TInterface, Interfaces...>::setName(IString* name)
{
    DeviceInfoPtr info;
    OPENDAQ_RETURN_IF_FAILED(getInfo(&info));

    if (info.assigned())
    {
        auto protected_ = info.asPtr<IPropertyObjectProtected>();
        OPENDAQ_RETURN_IF_FAILED(protected_->setProtectedPropertyValue(String("name"), name));
    }

    return Super::setName(name);
}

template <typename TInterface, typename... Interfaces>
ErrCode GenericDevice<TInterface, Interfaces...>::getDevices(IList** subDevices, ISearchFilter* searchFilter)
{
    OPENDAQ_PARAM_NOT_NULL(subDevices);

    if (this->isComponentRemoved)
        return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_COMPONENT_REMOVED);

    if (!searchFilter)
        return devices->getItems(subDevices);

    const auto searchFilterPtr = SearchFilterPtr::Borrow(searchFilter);
    if(searchFilterPtr.supportsInterface<IRecursiveSearch>())
    {
        const ErrCode errCode = daqTry([&]
        {
            *subDevices = getDevicesRecursive(searchFilter).detach();
            return OPENDAQ_SUCCESS;
        });
        OPENDAQ_RETURN_IF_FAILED(errCode);
        return errCode;
    }

    return devices->getItems(subDevices, searchFilter);
}

template <typename TInterface, typename ... Interfaces>
ErrCode GenericDevice<TInterface, Interfaces...>::createDefaultAddDeviceConfig(IPropertyObject** defaultConfig)
{
    OPENDAQ_PARAM_NOT_NULL(defaultConfig);

    auto defaultConfigPtr = PropertyObject();
    const ErrCode errCode = wrapHandlerReturn(this, &Self::onCreateDefaultAddDeviceConfig, defaultConfigPtr);
    OPENDAQ_RETURN_IF_FAILED(errCode);

    *defaultConfig = defaultConfigPtr.detach();
    return errCode;
}

template <typename TInterface, typename... Interfaces>
AddDeviceConfigPtr GenericDevice<TInterface, Interfaces...>::onCreateAddDeviceConfig(const DeviceInfoPtr& info, const StringPtr& prefix)
{
    if (!allowAddDevicesFromModules())
    {
        DAQ_THROW_EXCEPTION(NotSupportedException, "Adding devices from modules is not supported.");
    }

    auto lock = this->getRecursiveConfigLock2();
    const ModuleManagerUtilsPtr managerUtils = this->context.getModuleManager().template asPtr<IModuleManagerUtils>();
    return managerUtils.createAddDeviceConfig(info, prefix);
}

template <typename TInterface, typename... Interfaces>
ErrCode GenericDevice<TInterface, Interfaces...>::createAddDeviceConfig(IAddDeviceConfig** config, IDeviceInfo* info, IString* prefix)
{
    OPENDAQ_PARAM_NOT_NULL(config);
    OPENDAQ_PARAM_NOT_NULL(info);

    if (this->isComponentRemoved)
        return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_COMPONENT_REMOVED);

    AddDeviceConfigPtr configPtr;
    const ErrCode errCode =
        wrapHandlerReturn(this, &Self::onCreateAddDeviceConfig, configPtr, DeviceInfoPtr::Borrow(info), StringPtr::Borrow(prefix));
    OPENDAQ_RETURN_IF_FAILED(errCode);

    *config = configPtr.detach();
    return errCode;
}

template <typename TInterface, typename... Interfaces>
AddStreamingConfigPtr GenericDevice<TInterface, Interfaces...>::onCreateAddStreamingConfig(const StringPtr& /*connectionString*/)
{
    DAQ_THROW_EXCEPTION(NotSupportedException, "Adding streamings is not supported.");
}

template <typename TInterface, typename... Interfaces>
ErrCode GenericDevice<TInterface, Interfaces...>::createAddStreamingConfig(IAddStreamingConfig** config, IString* connectionString)
{
    OPENDAQ_PARAM_NOT_NULL(config);

    if (this->isComponentRemoved)
        return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_COMPONENT_REMOVED);

    AddStreamingConfigPtr configPtr;
    const ErrCode errCode = wrapHandlerReturn(this, &Self::onCreateAddStreamingConfig, configPtr, StringPtr::Borrow(connectionString));
    OPENDAQ_RETURN_IF_FAILED(errCode);

    *config = configPtr.detach();
    return errCode;
}

template <typename TInterface, typename... Interfaces>
AddDeviceConfigPtr GenericDevice<TInterface, Interfaces...>::onGetAddDeviceConfig()
{
    if (this->isRootDevice && !this->parent.assigned())
        return nullptr;

    PropertyObjectPtr componentConfig;
    checkErrorInfo(this->getComponentConfig(&componentConfig));

    const auto addDeviceConfig = componentConfig.asPtrOrNull<IAddDeviceConfig>();
    if (!addDeviceConfig.assigned())
        return nullptr;

    return addDeviceConfig.template asPtr<IPropertyObjectInternal>().clone().template asPtr<IAddDeviceConfig>();
}

template <typename TInterface, typename... Interfaces>
ErrCode GenericDevice<TInterface, Interfaces...>::getAddDeviceConfig(IAddDeviceConfig** config)
{
    OPENDAQ_PARAM_NOT_NULL(config);

    if (this->isComponentRemoved)
        return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_COMPONENT_REMOVED);

    AddDeviceConfigPtr configPtr;
    const ErrCode errCode = wrapHandlerReturn(this, &Self::onGetAddDeviceConfig, configPtr);
    OPENDAQ_RETURN_IF_FAILED(errCode);

    *config = configPtr.detach();
    return errCode;
}

template <typename TInterface, typename... Interfaces>
ErrCode GenericDevice<TInterface, Interfaces...>::getSyncComponent(ISyncComponent** sync)
{
    OPENDAQ_PARAM_NOT_NULL(sync);
    *sync = syncComponent.addRefAndReturn();
    return OPENDAQ_SUCCESS;
}

template <typename TInterface, typename... Interfaces>
void GenericDevice<TInterface, Interfaces...>::setSynchronization(const SynchronizationPtr& synchronization)
{
    if (!synchronization.assigned())
        return;

    const auto syncPropName = String("daqSynchronization");
    if (this->objPtr.hasProperty(syncPropName))
        DAQ_THROW_EXCEPTION(AlreadyExistsException, "The device synchronization is already set");

    checkErrorInfo(this->addCoreProperty(ObjectPropertyBuilder(syncPropName, PropertyObject()).setVisible(false).build()));
    checkErrorInfo(this->setProtectedPropertyValue(syncPropName, synchronization));
}

template <typename TInterface, typename... Interfaces>
ErrCode GenericDevice<TInterface, Interfaces...>::getSynchronization(ISynchronization** sync)
{
    OPENDAQ_PARAM_NOT_NULL(sync);

    if (this->isComponentRemoved)
        return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_COMPONENT_REMOVED);

    const auto syncPropName = String("daqSynchronization");

    Bool syncFound = False;
    OPENDAQ_RETURN_IF_FAILED(this->hasProperty(syncPropName, &syncFound));

    if (syncFound)
    {
        BaseObjectPtr objPtr;
        OPENDAQ_RETURN_IF_FAILED(this->getPropertyValue(syncPropName, &objPtr));

        *sync = objPtr.asPtrOrNull<ISynchronization>().detach();
        return OPENDAQ_SUCCESS;
    }

    *sync = nullptr;
    return OPENDAQ_IGNORED;
}

template <typename TInterface, typename... Interfaces>
ErrCode GenericDevice<TInterface, Interfaces...>::getDeviceConfig(IPropertyObject** config)
{
    return this->getComponentConfig(config);
}

template <typename TInterface, typename ... Interfaces>
ListPtr<IDevice> GenericDevice<TInterface, Interfaces...>::getDevicesRecursive(const SearchFilterPtr& searchFilter)
{
    tsl::ordered_set<DevicePtr, ComponentHash, ComponentEqualTo> allDevices;

    for (const DevicePtr& dev : this->devices.getItems(search::Any()))
        if (searchFilter.acceptsObject(dev))
            allDevices.insert(dev);

    for (const DevicePtr& dev : this->devices.getItems(search::Any()))
        if (searchFilter.visitChildren(dev))
            for (const DevicePtr& childDev : dev.getDevices(searchFilter))
                allDevices.insert(childDev);

    auto devList = List<IDevice>();
    for (const auto& dev : allDevices)
        devList.pushBack(dev);

    return devList;
}

template <typename TInterface, typename... Interfaces>
ErrCode GenericDevice<TInterface, Interfaces...>::lockInternal(IUser* user)
{
    return userLock->lock(user);
}

template <typename TInterface, typename... Interfaces>
ErrCode GenericDevice<TInterface, Interfaces...>::unlockInternal(IUser* user)
{
    DevicePtr parentDevice = getParentDevice();

    if (parentDevice.assigned() && parentDevice.asPtr<IDevicePrivate>().isLockedInternal())
        return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_DEVICE_LOCKED);

    return userLock->unlock(user);
}


template <typename TInterface, typename... Interfaces>
ErrCode GenericDevice<TInterface, Interfaces...>::forceUnlockInternal()
{
    DevicePtr parentDevice = getParentDevice();

    if (parentDevice.assigned() && parentDevice.asPtr<IDevicePrivate>().isLockedInternal())
        return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_DEVICE_LOCKED);

    return userLock->forceUnlock();
}

template <typename TInterface, typename... Interfaces>
ErrCode GenericDevice<TInterface, Interfaces...>::revertLockedDevices(
    ListPtr<IDevice> devices, const std::vector<bool>& targetLockStatuses, size_t deviceCount, IUser* user, bool doLock)
{
    ErrCode status = OPENDAQ_SUCCESS;

    for (size_t i = 0; i < deviceCount; i++)
    {
        if (targetLockStatuses[i] != doLock)
            continue;

        if (doLock)
            status = devices[i].asPtr<IDevicePrivate>(true)->lock(user);
        else
            status = devices[i].asPtr<IDevicePrivate>(true)->unlock(user);

        OPENDAQ_RETURN_IF_FAILED(status);
    }

    return status;
}

template <typename TInterface, typename ... Interfaces>
DeviceTypePtr GenericDevice<TInterface, Interfaces...>::getDeviceTypeFromPrefixOrNull(const StringPtr& prefix)
{
    if (!prefix.assigned() || prefix == "")
        return nullptr;

    for (const auto& [_, type]: onGetAvailableDeviceTypes())
    {
        StringPtr typePrefix = type.getConnectionStringPrefix();
        if (prefix == typePrefix)
            return type;
    }

    return nullptr;
}

template <typename TInterface, typename ... Interfaces>
StringPtr GenericDevice<TInterface, Interfaces...>::getDevicePrefixOrEmpty(const DevicePtr& device)
{
    if (!device.assigned())
        return "";

    DeviceTypePtr type;
    if (auto mirroredDev = device.asPtrOrNull<IMirroredDevice>(); mirroredDev.assigned())
    {
        type = mirroredDev.getMirroredDeviceType();
    }
    else
    {
        auto info = device.getInfo();
        if (!info.assigned())
            return "";

        type = info.getDeviceType();
    }

    if (!type.assigned())
        return "";

    return type.getConnectionStringPrefix();
}

template <typename TInterface, typename ... Interfaces>
ModuleInfoPtr GenericDevice<TInterface, Interfaces...>::getModuleInfoFromDeviceType()
{
    if (deviceInfo.assigned())
    {
        const auto deviceType = deviceInfo.getDeviceType();
        if (deviceType.assigned())
            return deviceType.getModuleInfo();
    }

    return nullptr;
}

template <typename TInterface, typename ... Interfaces>
void GenericDevice<TInterface, Interfaces...>::removeDeviceIfNotStatic(const StringPtr& deviceId)
{
    DevicePtr device = devices.getItem(deviceId);

    auto prefix = getDevicePrefixOrEmpty(device);
    auto type = getDeviceTypeFromPrefixOrNull(prefix);
    if (!type.assigned())
    {
        LOG_E("Failed to remove device with ID {} from device with ID {}. "
              "Devices without a registered type can not be removed", deviceId, this->localId);
        return;
    }

    checkErrorInfo(this->removeDevice(device));
}

template <typename TInterface, typename... Interfaces>
DevicePtr GenericDevice<TInterface, Interfaces...>::getParentDevice()
{
    ComponentPtr current = this->template thisPtr<ComponentPtr>().getParent();

    while (current.assigned())
    {
        if (current.asPtrOrNull<IDevice>().assigned())
            return current;

        current = current.getParent();
    }

    return nullptr;
}

template <typename TInterface, typename... Interfaces>
OperationModeType GenericDevice<TInterface, Interfaces...>::getOperationMode()
{
    return this->operationMode;
}

template <typename TInterface, typename ... Interfaces>
ErrCode GenericDevice<TInterface, Interfaces...>::saveConfiguration(IString** configuration)
{
    OPENDAQ_PARAM_NOT_NULL(configuration);

    if (this->isComponentRemoved)
        return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_COMPONENT_REMOVED);

    const ErrCode errCode = daqTry([this, &configuration]
    {
        const auto prettyPrint = getPrettyPrintOnSaveConfig(this->context.getOptions());
        auto serializer = JsonSerializer(prettyPrint);

        const ErrCode errCode = this->serializeForUpdate(serializer);
        OPENDAQ_RETURN_IF_FAILED(errCode);

        return serializer->getOutput(configuration);
    });
    OPENDAQ_RETURN_IF_FAILED(errCode);
    return errCode;
}

template <typename TInterface, typename ... Interfaces>
ErrCode GenericDevice<TInterface, Interfaces...>::loadConfiguration(IString* configuration, IUpdateParameters* config)
{
    OPENDAQ_PARAM_NOT_NULL(configuration);

    if (this->isComponentRemoved)
        return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_COMPONENT_REMOVED);

    const ErrCode errCode = daqTry([this, &configuration, &config]
    {
        const auto deserializer = JsonDeserializer();

        auto updatable = this->template borrowInterface<IUpdatable>();

        deserializer.update(updatable, configuration, config);

        return OPENDAQ_SUCCESS;
    });
    OPENDAQ_RETURN_IF_FAILED(errCode);
    return errCode;
}

template <class TInterface, class... Interfaces>
DevicePtr GenericDevice<TInterface, Interfaces...>::createAndAddSubDevice(const StringPtr& connectionString, const PropertyObjectPtr& config)
{
    const ModuleManagerUtilsPtr manager = this->context.getModuleManager().template asPtr<IModuleManagerUtils>();
    try
    {
        const auto device = manager.createDevice(connectionString, devices, config);
        if (device.assigned())
            addSubDevice(device);
        return device;
    }
    catch (NotFoundException&)
    {
        LOG_W("{}: Device with connection string \"{}\" is not available", this->globalId, connectionString);
    }
    catch (const std::exception& e)
    {
        LOG_W("{}: Failed to create device with connection string \"{}\" - \"{}\"", this->globalId, connectionString, e.what());
    }

    return nullptr;
}

template <class TInterface, class... Interfaces>
void GenericDevice<TInterface, Interfaces...>::addSubDevice(const DevicePtr& device)
{
    if (device.getParent() != devices)
        DAQ_THROW_EXCEPTION(InvalidParameterException, "Invalid parent of device");

    try
    {
        devices.addItem(device);
    }
    catch (DuplicateItemException&)
    {
        DAQ_THROW_EXCEPTION(DuplicateItemException, "Device with the same local ID already exists.");
    }
}

template <class TInterface, class... Interfaces>
void GenericDevice<TInterface, Interfaces...>::removeSubDevice(const DevicePtr& device)
{
    devices.removeItem(device);
}

template <typename TInterface, typename ... Interfaces>
bool GenericDevice<TInterface, Interfaces...>::allowAddDevicesFromModules()
{
    return false;
}

template <typename TInterface, typename ... Interfaces>
bool GenericDevice<TInterface, Interfaces...>::allowAddFunctionBlocksFromModules()
{
    return false;
}

template <typename TInterface, typename ... Interfaces>
void GenericDevice<TInterface, Interfaces...>::setDeviceDomain(const DeviceDomainPtr& domain)
{
    setDeviceDomainNoCoreEvent(domain);

    if (!this->coreEventMuted && this->coreEvent.assigned())
        this->triggerCoreEvent(CoreEventArgsDeviceDomainChanged(domain));
}

template <typename TInterface, typename... Interfaces>
inline IoFolderConfigPtr GenericDevice<TInterface, Interfaces...>::addIoFolder(const std::string& localId,
                                                                               const IoFolderConfigPtr& parent,
                                                                               LockingStrategy lockingStrategy)
{
    if (!parent.assigned())
    {
        this->validateComponentNotExists(localId);

        auto folder = IoFolder(this->context, this->template thisPtr<ComponentPtr>(), localId);
        if (lockingStrategy != LockingStrategy::OwnLock)
            folder.template asPtr<IPropertyObjectInternal>().setLockingStrategy(lockingStrategy);

        this->components.push_back(folder);

        if (!this->coreEventMuted && this->coreEvent.assigned())
        {
            // Enabled before ComponentAdded is reported, so that a change a listener makes to the new component is reported as an event of its own
            folder.template asPtr<IPropertyObjectInternal>().enableCoreEventTrigger();
            this->triggerCoreEvent(CoreEventArgsComponentAdded(folder));
        }

        return folder;
    }

    auto folder = IoFolder(this->context, parent, localId);
    if (lockingStrategy != LockingStrategy::OwnLock)
        folder.template asPtr<IPropertyObjectInternal>().setLockingStrategy(lockingStrategy);

    parent.addItem(folder);
    return folder;
}

template <typename TInterface, typename... Interfaces>
ErrCode GenericDevice<TInterface, Interfaces...>::serializePropertyValue(const StringPtr& name,
                                                                         const ObjectPtr<IBaseObject>& value,
                                                                         ISerializer* serializer,
                                                                         bool forUpdate)
{
    Int version;
    OPENDAQ_RETURN_IF_FAILED(serializer->getVersion(&version));

    if (name == "daqSynchronization" && version < 4)
        return OPENDAQ_IGNORED;
    return Super::serializePropertyValue(name, value, serializer, forUpdate);
}

template <typename TInterface, typename... Interfaces>
ErrCode GenericDevice<TInterface, Interfaces...>::serializeProperty(const PropertyPtr& property, ISerializer* serializer)
{
    Int version;
    OPENDAQ_RETURN_IF_FAILED(serializer->getVersion(&version));

    if (property.getName() == "daqSynchronization" && version < 4)
        return OPENDAQ_IGNORED;
    return Super::serializeProperty(property, serializer);
}

template <typename TInterface, typename ... Interfaces>
void GenericDevice<TInterface, Interfaces...>::serializeCustomObjectValues(const SerializerPtr& serializer, bool forUpdate)
{
    const auto moduleInfo = getModuleInfoFromDeviceType();
    if (moduleInfo.assigned() && moduleInfo.getVersionInfo().assigned())
    {
        const auto version = moduleInfo.getVersionInfo();

        serializer.key("__version");
        version.serialize(serializer);
    }

    if (isRootDevice)
    {
        serializer.key("isRootDevice");
        serializer.writeBool(isRootDevice);
    }

    Super::serializeCustomObjectValues(serializer, forUpdate);

    this->serializeFolder(serializer, ioFolder, "IO", forUpdate);
    this->serializeFolder(serializer, devices, "Dev", forUpdate);
    this->serializeFolder(serializer, servers, "Srv", forUpdate);

    for (const auto& component : this->components)
    {
        if (!this->defaultComponents.count(component.getLocalId()))
        {
            serializer->key(component.getLocalId().getCharPtr());
            if (forUpdate)
                component.template asPtr<IUpdatable>(true).serializeForUpdate(serializer);
            else
                component.serialize(serializer);
        }
    }

    DeviceInfoPtr deviceInfo;
    checkErrorInfo(this->getInfo(&deviceInfo));

    if (!forUpdate)
    {
        if (deviceDomain.assigned())
        {
            serializer.key("deviceDomain");
            deviceDomain.serialize(serializer);
        }

        {
            ListPtr<IInteger> availableOpModes;
            this->getAvailableOperationModes(&availableOpModes);
            if (availableOpModes.assigned())
            {
                serializer.key("AvailableOperationModes");
                availableOpModes.serialize(serializer);
            }
        }

        {
            OperationModeType mode;
            ErrCode errCode = this->getOperationMode(&mode);
            if (OPENDAQ_SUCCEEDED(errCode))
            {
                serializer.key("OperationMode");
                serializer.writeInt(static_cast<Int>(mode));
            }
            else
            {
                daqClearErrorInfo();
            }
        }
    }
    else
    {
        if (deviceInfo.assigned())
        {
            const auto connectionString = deviceInfo.getConnectionString();
            if (connectionString.getLength() != 0)
            {
                serializer.key("connectionString");
                serializer.writeString(connectionString);
            }

            const auto manufacturer = deviceInfo.getManufacturer();
            const auto serialNumber = deviceInfo.getSerialNumber();
            if (manufacturer.getLength() != 0 && serialNumber.getLength() != 0)
            {
                serializer.key("manufacturer");
                serializer.writeString(manufacturer);

                serializer.key("serialNumber");
                serializer.writeString(serialNumber);
            }
        }
    }

    if (deviceInfo.assigned() && serializer.getVersion() < 4)
    {
        serializer.key("deviceInfo");
        if (forUpdate)
            deviceInfo.template asPtr<IUpdatable>(true).serializeForUpdate(serializer);
        else
            deviceInfo.serialize(serializer);
    }

    if (syncComponent.assigned())
    {
        serializer.key("Synchronization");
        if (forUpdate)
            syncComponent.template asPtr<IUpdatable>(true).serializeForUpdate(serializer);
        else
            syncComponent.serialize(serializer);
    }

    if (!forUpdate)
    {
        serializer.key("UserLock");
        userLock.serialize(serializer);
    }

    if (connectionStatusContainer.asPtr<IComponentStatusContainer>().getStatuses().getCount() > 0)
    {
        serializer.key("connectionStatuses");
        connectionStatusContainer.serialize(serializer);
    }
}

template <typename TInterface, typename... Interfaces>
void GenericDevice<TInterface, Interfaces...>::updateDevice(const std::string& deviceId,
                                                            const SerializedObjectPtr& serializedDevice,
                                                            const BaseObjectPtr& context)
{
    try
    {
        ComponentUpdateContextPtr contextPtr = ComponentUpdateContextPtr::Borrow(context);
        auto options = contextPtr.getDeviceUpdateOptionsWithLocalIdOrNull(deviceId);

        DeviceUpdateMode mode = DeviceUpdateMode::Load;
        if (options.assigned())
            mode = options.getUpdateMode();

        if (mode == DeviceUpdateMode::Skip)
            return;

        const bool deviceExists = devices.hasItem(deviceId);
        if (!deviceExists)
        {
            switch (mode)
            {
                case DeviceUpdateMode::UpdateOnly:
                case DeviceUpdateMode::Remove:
                    return;
                default:
                    break;
            }
        }
        else
        {
            switch (mode)
            {
                case DeviceUpdateMode::Remap:
                    LOG_E("Remapped device not pre-removed {}.", deviceId);
                    removeDeviceIfNotStatic(deviceId);
                    break;  // Remove, but continue with adding the remapped device.
                case DeviceUpdateMode::Remove:
                    removeDeviceIfNotStatic(deviceId);
                    return;  // Early return since device is removed and should not be updated
                case DeviceUpdateMode::Load:
                case DeviceUpdateMode::UpdateOnly:
                {
                    DevicePtr device = devices.getItem(deviceId);
                    const auto updatableDevice = device.template asPtr<IUpdatable>(true);
                    updatableDevice.updateInternal(serializedDevice, context);
                    return;
                }
                default:
                    break;
            }
        }
        
        SerializedObjectPtr savedConfig;
        if (serializedDevice.hasKey("deviceConfig"))
            savedConfig = serializedDevice.readSerializedObject("deviceConfig");
        else if (serializedDevice.hasKey("ComponentConfig"))
            savedConfig = serializedDevice.readSerializedObject("ComponentConfig");

        PropertyObjectPtr deviceConfig;
        if (savedConfig.assigned())
        {
            const ModuleManagerUtilsPtr managerUtils = this->context.getModuleManager().template asPtr<IModuleManagerUtils>();
            deviceConfig = managerUtils.createBoundAddDeviceConfig(savedConfig, this->template thisPtr<DevicePtr>());
        }

        if (!deviceConfig.assigned())
        {
            deviceConfig = onCreateDefaultAddDeviceConfig();
            if (savedConfig.assigned())
                deviceConfig.template asPtr<IUpdatable>(true).updateInternal(savedConfig, context);
        }

        // FIXME: DeviceUpdateOptions could hold the whole IAddDeviceConfig, open for editing, instead of only its authentication config
        const auto addDeviceConfig = deviceConfig.template asPtrOrNull<IAddDeviceConfig>(true);
        const auto addDeviceAuthenticationConfig = addDeviceConfig.assigned() ? addDeviceConfig.getAuthenticationConfig() : nullptr;
        if (addDeviceAuthenticationConfig.assigned() && options.assigned())
        {
            // The saved authentication method is already selected by binding the saved config. A caller may have changed it
            // or/and called `setSuppliedCredential` on the one parsed onto the matching DeviceUpdateOptions node, to
            // bulk-supply credentials across a whole device tree without needing a registered ICredentialProvider.
            const AuthenticationConfigPtr authenticationConfig = options.getAuthenticationConfig();
            if (authenticationConfig.assigned())
            {
                addDeviceAuthenticationConfig.setAuthenticationMethod(authenticationConfig.getSelectedAuthenticationMethod().getId());
                addDeviceAuthenticationConfig.setSuppliedCredential(authenticationConfig.getSuppliedCredential());
            }
        }

        DeviceInfoPtr discoveredDeviceInfo;
        StringPtr manufacturer;
        StringPtr serialNumber;
        StringPtr connectionString;

        if (mode == DeviceUpdateMode::Remap)
        {
            manufacturer = options.getNewManufacturer();
            serialNumber = options.getNewSerialNumber();
        }
        else if (serializedDevice.hasKey("manufacturer") && serializedDevice.hasKey("serialNumber"))
        {
            manufacturer = serializedDevice.readString("manufacturer");
            serialNumber = serializedDevice.readString("serialNumber");
        }

        if (manufacturer.assigned() && manufacturer != "" && serialNumber.assigned() && serialNumber != "")
        {
            if (!availableDevicesForUpdate.assigned())
                availableDevicesForUpdate = onGetAvailableDevices();
            for (const auto& availableDevice : availableDevicesForUpdate)
            {
                const auto capabilities = availableDevice.getServerCapabilities();
                if (!capabilities.assigned() || !capabilities.getCount())
                    continue;

                Bool deviceFound = false;
                availableDevice.getManufacturer()->equals(manufacturer, &deviceFound);
                if (!deviceFound)
                    continue;

                availableDevice.getSerialNumber()->equals(serialNumber, &deviceFound);
                if (!deviceFound)
                    continue;

                discoveredDeviceInfo = availableDevice;
                break;
            }
        }

        if (discoveredDeviceInfo.assigned())
            connectionString = discoveredDeviceInfo.getConnectionString();
        else if (mode == DeviceUpdateMode::Remap)
            connectionString = options.getNewConnectionString();
        else if (serializedDevice.hasKey("connectionString"))
            connectionString = serializedDevice.readString("connectionString");

        if (connectionString == "")
        {
            if (mode == DeviceUpdateMode::Remap)
            {
                LOG_E("Unable to remap device with ID {}.", deviceId);
            }
            else
            {
                LOG_E("No connection string found for device {} when loading setup", deviceId);
            }
            return;
        }

        DevicePtr device;
        if (mode == DeviceUpdateMode::Remap)
        {
            device = findConnectedDeviceForRemap(manufacturer, serialNumber, connectionString);

            if (!device.assigned())
                device = onAddDevice(connectionString, deviceConfig);
        }
        else
        {
            device = onAddDevice(connectionString, deviceConfig);
        }

        if (!device.assigned())
        {
            LOG_E("Failed to add missing Device with ID {} while updating parent Device with ID {}", deviceId, this->localId)
            return;
        }

        if (mode == DeviceUpdateMode::Remap)
            contextPtr.addDeviceRemapping(deviceId, device.getLocalId());

        const auto updatableDevice = device.template asPtr<IUpdatable>(true);
        updatableDevice.updateInternal(serializedDevice, context);
    }
    catch (const std::exception& e)
    {
        LOG_W("Failed to update device: {}", e.what());
    }
}

template <typename TInterface, typename... Interfaces>
DevicePtr GenericDevice<TInterface, Interfaces...>::findConnectedDeviceForRemap(const StringPtr& manufacturer,
                                                                                const StringPtr& serialNumber,
                                                                                const StringPtr& connectionString)
{
    for (const DevicePtr& device : devices.getItems())
    {
        const auto info = device.getInfo();
        if (!info.assigned())
            continue;

        if (manufacturer.assigned() && manufacturer != "" && serialNumber.assigned() && serialNumber != "")
        {
            const StringPtr deviceManufacturer = info.getManufacturer();
            const StringPtr deviceSerialNumber = info.getSerialNumber();

            if (deviceManufacturer.assigned() && deviceSerialNumber.assigned())
            {
                Bool manufacturerMatch = deviceManufacturer.equals(manufacturer);
                Bool serialMatch = deviceSerialNumber.equals(serialNumber);

                if (manufacturerMatch && serialMatch)
                    return device;
            }
        }

        if (connectionString.assigned() && connectionString != "")
        {
            // Try to match to the primary connection string of the existing device
            StringPtr deviceConnectionString = nullptr;
            ServerCapabilityPtr configConnectionInfo = info.getConfigurationConnectionInfo();
            if (configConnectionInfo.assigned() && configConnectionInfo.getConnectionString() != "")
            {
                deviceConnectionString = configConnectionInfo.getConnectionString();
            }
            else
            {
                deviceConnectionString = info.getConnectionString();
            }

            if (deviceConnectionString.assigned())
            {
                Bool connStringMatch = deviceConnectionString.equals(connectionString);
                if (connStringMatch)
                    return device;
            }
        }
    }
    return nullptr;
}

template <typename TInterface, typename... Interfaces>
void GenericDevice<TInterface, Interfaces...>::updateIoFolderItem(const FolderPtr& parentIoFolder,
                                                                  const std::string& localId,
                                                                  const SerializedObjectPtr& serializedItem,
                                                                  const BaseObjectPtr& context)
{
    if (!parentIoFolder.hasItem(localId))
        return;

    const auto item = parentIoFolder.getItem(localId);
    if (item.supportsInterface<IChannel>())
    {
        const auto updatableChannel = item.asPtr<IUpdatable>(true);

        updatableChannel.updateInternal(serializedItem, context);
    }
    else if (item.supportsInterface<IFolder>())
    {
        const auto updatableFolder = item.asPtr<IUpdatable>(true);
        updatableFolder.updateInternal(serializedItem, context);

        this->updateFolder(serializedItem,
                           "IoFolder",
                           "",
                           [this, &item, &context](const std::string& itemId, const SerializedObjectPtr& obj)
                           {
                               updateIoFolderItem(item, itemId, obj, context);
                           });
    }
}

template <typename TInterface, typename... Interfaces>
void GenericDevice<TInterface, Interfaces...>::DeserializeVersion(const SerializedObjectPtr& serialized,
                                                                  const BaseObjectPtr& context,
                                                                  const FunctionPtr& factoryCallback,
                                                                  const DeviceInfoPtr& deviceInfo)
{
    if (!deviceInfo.assigned())
        return;

    if (!serialized.hasKey("__version"))
        return;

    if (serialized.getType("__version") != ctObject)
        return;

    const auto version = serialized.readObject("__version", context, factoryCallback);

    if (!version.assigned())
        return;

    auto devType = deviceInfo.getDeviceType();
    auto hasDevType = devType.assigned();
    if (!hasDevType)
    {
        devType = DeviceTypeBuilder().setName("__unknown").setId("__unknown").setConnectionStringPrefix("__unknown").build();
    }

    auto moduleInfo = devType.getModuleInfo();
    if (!moduleInfo.assigned())
        moduleInfo = ModuleInfo(version, "__unknown", "_unknown");

    checkErrorInfo(devType.template asPtr<IComponentTypePrivate>(true)->setModuleInfo(moduleInfo));
    if (!hasDevType)
        deviceInfo.template asPtr<IDeviceInfoConfig>(true).setDeviceType(devType);
}

template <typename TInterface, typename... Interfaces>
void GenericDevice<TInterface, Interfaces...>::deserializeCustomObjectValues(const SerializedObjectPtr& serializedObject,
                                                                             const BaseObjectPtr& context,
                                                                             const FunctionPtr& factoryCallback)
{
    Super::deserializeCustomObjectValues(serializedObject, context, factoryCallback);

    // Backward compatibility: older payloads used a dedicated "deviceInfo" key.
    // New format serializes DeviceInfo as the normal DaqDeviceInfo nested property.
    if (serializedObject.hasKey("deviceInfo"))
        this->deviceInfo = serializedObject.readObject("deviceInfo", context, factoryCallback);

    if (serializedObject.hasKey("isRootDevice"))
        isRootDevice = serializedObject.readBool("isRootDevice");

    if (serializedObject.hasKey("deviceDomain"))
        deviceDomain = serializedObject.readObject("deviceDomain");

    if (serializedObject.hasKey("Synchronization"))
        this->template deserializeDefaultFolder<ISyncComponent>(serializedObject, context, factoryCallback, syncComponent, "Synchronization");

    if (serializedObject.hasKey("connectionStatuses"))
    {
        const auto deserializeContext = context.asPtr<IComponentDeserializeContext>(true);
        auto intfID = deserializeContext.getIntfID();
        const auto triggerCoreEvent = [this](const CoreEventArgsPtr& args)
        {
            if (!this->coreEventMuted)
                this->triggerCoreEvent(args);
        };
        const auto clonedDeserializeContext = deserializeContext.clone(deserializeContext.getParent(),
                                                                    deserializeContext.getLocalId(),
                                                                    &intfID,
                                                                    triggerCoreEvent);
        connectionStatusContainer = serializedObject.readObject("connectionStatuses", clonedDeserializeContext, factoryCallback);
    }

    if (serializedObject.hasKey("UserLock"))
        userLock = serializedObject.readObject("UserLock", context);
    else
        userLock.forceUnlock();

    if (serializedObject.hasKey("AvailableOperationModes"))
    {
        this->availableOperationModes = serializedObject.readObject("AvailableOperationModes");
        this->availableOperationModes.freeze();
    }

    if (serializedObject.hasKey("OperationMode"))
    {
        Int mode = serializedObject.readInt("OperationMode");
        this->operationMode = static_cast<OperationModeType>(mode);
    }

    this->template deserializeDefaultFolder<IComponent>(serializedObject, context, factoryCallback, ioFolder, "IO");
    this->template deserializeDefaultFolder<IDevice>(serializedObject, context, factoryCallback, devices, "Dev");
    this->template deserializeDefaultFolder<IComponent>(serializedObject, context, factoryCallback, servers, "Srv");

    const std::set<std::string> ignoredKeys{"__type", "deviceInfo", "deviceDomain", "properties", "propValues"};

    const auto keys = serializedObject.getKeys();
    for (const auto& key : serializedObject.getKeys())
    {
        if (!this->defaultComponents.count(key) && !ignoredKeys.count(key) && serializedObject.getType(key) == ctObject)
        {
            const auto deserializeContext = context.asPtr<IComponentDeserializeContext>(true);
            const auto newDeserializeContext = deserializeContext.clone(this->template borrowPtr<ComponentPtr>(), key, nullptr);
            const BaseObjectPtr obj = serializedObject.readObject(key, newDeserializeContext, factoryCallback);
            if (const auto component = obj.asPtrOrNull<IComponent>(); component.assigned())
                this->addExistingComponent(component);
        }
    }
}

template <typename TInterface, typename... Interfaces>
void GenericDevice<TInterface, Interfaces...>::removeRemappedDevices(const SerializedObjectPtr& devicesFolder, const BaseObjectPtr& context)
{
    devicesFolder.checkObjectType("Folder");
    ComponentUpdateContextPtr contextPtr = ComponentUpdateContextPtr::Borrow(context);

    auto serializedItems = this->getSerializedItems(devicesFolder);
    for (const auto& item : serializedItems)
    {
        item.second.checkObjectType("Device");

        auto options = contextPtr.getDeviceUpdateOptionsWithLocalIdOrNull(item.first);
        if (!options.assigned())
            continue;

        DeviceUpdateMode mode = options.getUpdateMode();
        if (mode != DeviceUpdateMode::Remap)
            continue;

        // Remove device that will be remapped to sth else
        if (devices.hasItem(item.first))
            this->removeDeviceIfNotStatic(item.first);
    }
}

template <typename TInterface, typename... Interfaces>
void GenericDevice<TInterface, Interfaces...>::updateObject(const SerializedObjectPtr& obj, const BaseObjectPtr& context)
{
    Super::updateObject(obj, context);
    ComponentUpdateContextPtr contextPtr = ComponentUpdateContextPtr::Borrow(context);

    if (obj.hasKey("Dev"))
    {
        const auto devicesFolder = obj.readSerializedObject("Dev");

        devicesFolder.checkObjectType("Folder");

        // Remove devices with Remap update mode in advance (enables A->B and B->A case)
        this->removeRemappedDevices(devicesFolder, context);

        // Assume none of the currently connected devices are referenced by the serialized configuration
        std::set<std::string> devicesWithoutReference;
        for (const auto device: devices.getItems())
            devicesWithoutReference.insert(device.getLocalId().toStdString());

        auto remapping = contextPtr.getInternalState().get("DeviceMapping").asPtr<IDict, DictPtr<IString, IString>>();

        Finally clearAvailableDevices([this] { availableDevicesForUpdate.release(); });
        this->updateFolder(devicesFolder,
                           "Folder",
                           "Device",
                           [this, &context, &devicesWithoutReference, &remapping](const std::string& localId, const SerializedObjectPtr& obj)
                           {
                               updateDevice(localId, obj, context);

                               // Device is referenced directly (has its own configuration)
                               devicesWithoutReference.erase(localId);

                               // Another device replaced the one with localId via remapping
                               if (remapping.hasKey(localId))
                                   devicesWithoutReference.erase(remapping.get(localId));
                           });

        // Remove devices that are not in the setup and are not targets of remapping.
        // Removing after folder update allows us to remap to existing device without first removing it (A->B with B already connected case).
        Bool removeUnreferencedDevices = contextPtr.getUpdateParameters().getRemoveUnusedDevices();
        if (removeUnreferencedDevices == True)
        {
            for (const auto& deviceId : devicesWithoutReference)
                this->removeDeviceIfNotStatic(deviceId);
        }
    }

    if (obj.hasKey("IO"))
    {
        const auto ioFolder = obj.readSerializedObject("IO");
        ioFolder.checkObjectType("IoFolder");

        this->updateFolder(ioFolder,
                           "IoFolder",
                           "",
                           [this, &context](const std::string& localId, const SerializedObjectPtr& obj)
                           { updateIoFolderItem(this->ioFolder, localId, obj, context); });
    }

    // Servers are not created or removed by an update; only those present under the same local ID are updated.
    if (obj.hasKey("Srv"))
    {
        this->updateFolder(obj.readSerializedObject("Srv"),
                           "Folder",
                           "",
                           [this, &context](const std::string& localId, const SerializedObjectPtr& obj)
                           {
                               if (servers.hasItem(localId))
                                   servers.getItem(localId).template asPtr<IUpdatable>(true).updateInternal(obj, context);
                           });
    }

    const auto keys = obj.getKeys();
    for (const auto& key: keys)
    {
        if (!this->defaultComponents.count(key))
        {
            auto compIterator = std::find_if(
                this->components.begin(), this->components.end(), [&key](const ComponentPtr& comp) { return comp.getLocalId() == key; });
            if (compIterator != this->components.end())
            {
                const auto componentObject = obj.readSerializedObject(key);
                const auto updatableComponent = compIterator->template asPtr<IUpdatable>(true);
                updatableComponent.updateInternal(componentObject, context);
            }
        }
    }

    if (obj.hasKey("deviceDomain"))
        setDeviceDomainNoCoreEvent(obj.readObject("deviceDomain"));

    // Backward compatibility with older update payloads that used a dedicated "deviceInfo" key.
    // New updates carry DeviceInfo via the normal DaqDeviceInfo property value.
    if (obj.hasKey("deviceInfo"))
    {
        DeviceInfoPtr info;
        checkErrorInfo(this->getInfo(&info));

        if (auto updatableDeviceInfo = info.asPtrOrNull<IUpdatable>(true); updatableDeviceInfo.assigned())
        {
            const auto deviceInfoObject = obj.readSerializedObject("deviceInfo");
            updatableDeviceInfo.updateInternal(deviceInfoObject, context);
        }
    }

}

template <typename TInterface, typename ... Interfaces>
void GenericDevice<TInterface, Interfaces...>::setDeviceDomainNoCoreEvent(const DeviceDomainPtr& domain)
{
    // getDomain copies the pointer under the same lock
    auto lock = this->getRecursiveConfigLock2();
    this->deviceDomain = domain;
}

OPENDAQ_REGISTER_DESERIALIZE_FACTORY(Device)

END_NAMESPACE_OPENDAQ
