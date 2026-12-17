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

#include <opendaq/add_device_config_ptr.h>
#include <opendaq/address_info_utils.h>
#include <opendaq/add_component_config_factory.h>
#include <opendaq/add_streaming_config_ptr.h>
#include <opendaq/add_transport_config_private_ptr.h>
#include <coreobjects/property_object_internal_ptr.h>
#include <opendaq/mirrored_device_config_ptr.h>
#include <opendaq/streaming_type_utils.h>
#include <algorithm>
#include <atomic>
#include <map>
#include <optional>
#include <utility>
#include <unordered_set>
#include <opendaq/ids_parser.h>
#include <opendaq/custom_log.h>
#include <opendaq/search_filter_factory.h>
#include <opendaq/mirrored_signal_config_ptr.h>
#include <opendaq/module_manager_utils_ptr.h>
#include <opendaq/remote_operation_scope.h>

#include <opendaq/mirrored_input_port_config_ptr.h>

BEGIN_NAMESPACE_OPENDAQ

class StreamingSourceManager;
using StreamingSourceManagerPtr = std::shared_ptr<StreamingSourceManager>;

class StreamingSourceManager
{
public:
    // Uses the add device config attached to `ownerDevice`. `streamingCredentials` - the credential supplied for the
    // selected Streaming type, which the attached config doesn't contain; can be null.
    explicit StreamingSourceManager(const ContextPtr& context,
                                    const DevicePtr& ownerDevice,
                                    const DictPtr<IString, IString>& streamingCredentials);

    ~StreamingSourceManager();

    // Makes the manager ignore further core events. The owner device calls it when it is removed.
    // The device destroys the manager only after its own lock is released, because destroying it waits for a core event
    // handled on another thread.
    void stop();

private:
    // Failures are ordered by how far an attempt got, so the furthest of several attempts is the result.
    // The attached results come last.
    enum class AttachStreamingResult
    {
        NoStreamingAdvertised,
        NotAdvertised,
        ConnectionFailed,
        Attached,
        AlreadyAttached
    };

    void coreEventCallback(ComponentPtr& sender, CoreEventArgsPtr& eventArgs);

    void componentAdded(const ComponentPtr& sender, const CoreEventArgsPtr& eventArgs);
    void componentUpdated(const ComponentPtr& sender, const CoreEventArgsPtr& eventArgs);

    void enableStreamingForAddedComponent(const ComponentPtr& addedComponent);
    void enableStreamingForUpdatedComponent(const ComponentPtr& updatedComponent);

    static ListPtr<IMirroredDeviceConfig> getAllDevicesRecursively(const MirroredDeviceConfigPtr& device);

    std::vector<AddressInfoPtr> getSuitableAddressesInfo(const ListPtr<IAddressInfo>& availableAddressesInfo,
                                                         const AddressInfoPtr& deviceConnectionAddress);
    static AddressInfoPtr getDeviceConnectionAddress(const DevicePtr& device);
    void completeStreamingConnections(const MirroredDeviceConfigPtr& topDevice);
    static bool hasStreaming(const MirroredDeviceConfigPtr& device, const AddStreamingConfigPtr& config);
    AttachStreamingResult attachStreamingToDevice(const MirroredDeviceConfigPtr& device);
    std::pair<AttachStreamingResult, StreamingPtr> connectStreaming(
        const MirroredDeviceConfigPtr& device,
        const AddStreamingConfigPtr& streamingConfig,
        const AddressInfoPtr& deviceConnectionAddress,
        const std::unordered_map<std::string, ListPtr<IAddressInfo>>& discoveredAddrsByProtocol);
    std::unordered_map<std::string, ListPtr<IAddressInfo>> buildDiscoveredStreamingAddrsByProtocol(const MirroredDeviceConfigPtr& device);
    static AddStreamingConfigPtr StreamingConfigWithCredentials(const AddDeviceConfigPtr& deviceConfig,
                                                                const DictPtr<IString, IString>& streamingCredentials);
    bool isOwnerDevice(const MirroredDeviceConfigPtr& device);
    bool hasRequiredStreaming(const MirroredDeviceConfigPtr& device);
    AddStreamingConfigPtr createNestedStreamingConfig(const MirroredDeviceConfigPtr& device, const StreamingTypePtr& streamingType);

    ContextPtr context;
    WeakRefPtr<IDevice> ownerDeviceRef;
    AddStreamingConfigPtr streamingConfig;
    // With Inherit, the owner device also tries the other advertised types
    const bool inherit;
    const NestedStreamingReuse nestedStreamingReuse;
    const bool nestedStreamingFallback;
    LoggerComponentPtr loggerComponent;

    StreamingTopology streamingTopology;
    AddressType primaryAddressType;
    const bool remoteAdd;
    std::atomic<bool> stopped{false};
};

// The attached add device config doesn't contain the credentials supplied for the streaming, so they are set on the
// device's copy of it.
inline AddStreamingConfigPtr StreamingSourceManager::StreamingConfigWithCredentials(const AddDeviceConfigPtr& deviceConfig,
                                                                                    const DictPtr<IString, IString>& streamingCredentials)
{
    const AddStreamingConfigPtr streamingConfig = getSelectedStreamingConfig(deviceConfig);
    if (streamingConfig.assigned() && streamingCredentials.assigned())
        streamingConfig.getAuthenticationConfig().setSuppliedCredential(streamingCredentials);
    return streamingConfig;
}

inline StreamingSourceManager::StreamingSourceManager(const ContextPtr& context,
                                                      const DevicePtr& ownerDevice,
                                                      const DictPtr<IString, IString>& streamingCredentials)
    : context(context)
    , ownerDeviceRef(ownerDevice)
    , streamingConfig(StreamingConfigWithCredentials(ownerDevice.getAddDeviceConfig(), streamingCredentials))
    , inherit(isInheritSelected(ownerDevice.getAddDeviceConfig()))
    , nestedStreamingReuse(ownerDevice.getAddDeviceConfig().getStreamingOptions().getNestedStreamingReuse())
    , nestedStreamingFallback(ownerDevice.getAddDeviceConfig().getStreamingOptions().getNestedStreamingFallback())
    , loggerComponent(context.getLogger().getOrAddComponent(fmt::format("StreamingSourceManager({})", ownerDevice.getGlobalId())))
    , streamingTopology(ownerDevice.getAddDeviceConfig().getStreamingOptions().getStreamingTopology())
    , primaryAddressType(ownerDevice.getAddDeviceConfig().getPrimaryAddressType())
    , remoteAdd(RemoteOperationScope::IsRemote())
{
    this->context.getOnCoreEvent() += event(this, &StreamingSourceManager::coreEventCallback);
}

inline StreamingSourceManager::~StreamingSourceManager()
{
    this->context.getOnCoreEvent() -= event(this, &StreamingSourceManager::coreEventCallback);
}

inline void StreamingSourceManager::stop()
{
    stopped = true;
}

inline void StreamingSourceManager::coreEventCallback(ComponentPtr& sender, CoreEventArgsPtr& eventArgs)
{
    if (stopped)
        return;

    switch (static_cast<CoreEventId>(eventArgs.getEventId()))
    {
        case CoreEventId::ComponentAdded:
            componentAdded(sender, eventArgs);
            break;
        case CoreEventId::ComponentUpdateEnd:
            componentUpdated(sender, eventArgs);
            break;
        default:
            break;
    }
}

inline void StreamingSourceManager::componentAdded(const ComponentPtr& sender, const CoreEventArgsPtr& eventArgs)
{
    auto ownerDevice = ownerDeviceRef.assigned() ? ownerDeviceRef.getRef() : nullptr;
    if (!ownerDevice.assigned())
        return;
    ComponentPtr addedComponent = eventArgs.getParameters().get("Component");

    auto ownerDeviceGlobalId = ownerDevice.getGlobalId().toStdString();
    auto addedComponentGlobalId = addedComponent.getGlobalId().toStdString();

    if (!IdsParser::isNestedComponentId(ownerDeviceGlobalId, addedComponentGlobalId) &&
        addedComponentGlobalId != ownerDeviceGlobalId)
        return;

    LOG_I("Added Component: {}", addedComponentGlobalId);

    if (auto topAddedDevice = addedComponent.asPtrOrNull<IMirroredDeviceConfig>(); topAddedDevice.assigned())
    {
        completeStreamingConnections(topAddedDevice);

        // enable streaming separately for top added and each nested device with its own streaming sources - from bottom to top
        const auto allDevicesInTree = getAllDevicesRecursively(topAddedDevice);
        for (const auto& device : allDevicesInTree)
            if (device == topAddedDevice || device.getStreamingSources().getCount() > 0)
                enableStreamingForAddedComponent(device);
    }
    else
    {
        enableStreamingForAddedComponent(addedComponent);
    }
}

inline void StreamingSourceManager::componentUpdated(const ComponentPtr& sender, const CoreEventArgsPtr& eventArgs)
{
    auto ownerDevice = ownerDeviceRef.assigned() ? ownerDeviceRef.getRef() : nullptr;
    if (!ownerDevice.assigned())
        return;
    ComponentPtr updatedComponent = sender;

    auto ownerDeviceGlobalId = ownerDevice.getGlobalId().toStdString();
    auto updatedComponentGlobalId = updatedComponent.getGlobalId().toStdString();

    if (ownerDeviceGlobalId == updatedComponentGlobalId ||
        IdsParser::isNestedComponentId(ownerDeviceGlobalId, updatedComponentGlobalId) ||
        IdsParser::isNestedComponentId(updatedComponentGlobalId, ownerDeviceGlobalId))
    {
        LOG_I("Updated Component: {};", updatedComponentGlobalId);

        if (ownerDeviceGlobalId == updatedComponentGlobalId ||
            IdsParser::isNestedComponentId(updatedComponentGlobalId, ownerDeviceGlobalId))
        {
            context.getModuleManager().asPtr<IModuleManagerUtils>().completeDeviceCapabilities(ownerDevice);
            completeStreamingConnections(ownerDevice);
            enableStreamingForUpdatedComponent(ownerDevice);
        }
        else
        {
            if (auto updatedDevice = updatedComponent.asPtrOrNull<IMirroredDeviceConfig>(); updatedDevice.assigned())
                completeStreamingConnections(updatedDevice);
            enableStreamingForUpdatedComponent(updatedComponent);
        }
    }
}

inline void StreamingSourceManager::enableStreamingForAddedComponent(const ComponentPtr& addedComponent)
{
    auto ownerDevice = ownerDeviceRef.assigned() ? ownerDeviceRef.getRef() : nullptr;
    if (!ownerDevice.assigned())
        return;

    auto isAncestorOrAddedComponent = Function(
        [addedComponentId = addedComponent.getGlobalId()](const BaseObjectPtr& obj)
        {
            const auto comp = obj.asPtr<IComponent>();
            return IdsParser::isNestedComponentId(comp.getGlobalId(), addedComponentId) || comp.getGlobalId() == addedComponentId;
        }
    );
    auto ancestorDevices = ownerDevice.getDevices(search::Recursive(search::Custom(isAncestorOrAddedComponent)));
    ancestorDevices.pushFront(ownerDevice);

    // collect all relevant streaming sources for the added component by retrieving sources from itself (if it is device)
    // and all its ancestor devices, saving by priority in order from bottom to the top;
    // i.e. the sources of added component (or its closest ancestor device) will be the first ones in the saved vector
    std::vector<StreamingPtr> allStreamingSources;
    for (const auto& ancestorDevice : ancestorDevices)
    {
        if (auto mirroredDevice = ancestorDevice.asPtrOrNull<IMirroredDevice>(); mirroredDevice.assigned())
        {
            auto streamingSources = mirroredDevice.getStreamingSources().toVector();
            // prepend to the result vector
            allStreamingSources.insert(allStreamingSources.begin(), streamingSources.begin(), streamingSources.end());
        }
    }

    if (allStreamingSources.empty())
        return;

    auto addSignalToStreamings = [this, &allStreamingSources](const SignalPtr& signal)
    {
        if (!signal.getPublic())
            return;
        for (const auto& streaming : allStreamingSources)
        {
            ErrCode errCode = daqTry([&]()
                                     {
                                         // does not guarantee that signal will be added, as some signals,
                                         // e.g. private ones (by default), may be silently ignored
                                         streaming.addSignals({signal});
                                     });
            if (OPENDAQ_SUCCEEDED(errCode))
            {
                LOG_D("Signal \"{}\" added to streaming \"{}\"", signal.getGlobalId(), streaming.getConnectionString());
            }
            else if (errCode == OPENDAQ_ERR_DUPLICATEITEM)
            {
                daqClearErrorInfo();
            }
            else
            {
                checkErrorInfo(errCode);
            }
        }
    };

    auto activateStreamingForSignal = [this, &allStreamingSources](const SignalPtr& signal)
    {
        if (!signal.getPublic())
            return;
        auto mirroredSignalConfigPtr = signal.template asPtr<IMirroredSignalConfig>();
        if (!mirroredSignalConfigPtr.getActiveStreamingSource().assigned())
        {
            // streaming sources were created (by completeStreamingConnections) and ordered by priority above,
            // set the highest-priority source as active for signal, if relevant
            auto signalStreamingSources = mirroredSignalConfigPtr.getStreamingSources();
            for (const auto& streaming : allStreamingSources)
            {
                auto connectionString = streaming.getConnectionString();
                auto it = std::find(signalStreamingSources.begin(), signalStreamingSources.end(), connectionString);
                if (it != signalStreamingSources.end())
                {
                    mirroredSignalConfigPtr.setActiveStreamingSource(connectionString);
                    LOG_D("Set active streaming source \"{}\" for signal \"{}\"", connectionString, signal.getGlobalId());
                    break;
                }
            }
        }
    };

    // setup streaming sources for all signals of the new component
    ListPtr<ISignal> addedSignals = List<ISignal>();
    if (auto addedSignal = addedComponent.asPtrOrNull<ISignal>(); addedSignal.assigned())
        addedSignals.pushBack(addedSignal);
    else if (auto addedFolder = addedComponent.asPtrOrNull<IFolder>(); addedFolder.assigned())
        addedSignals = addedFolder.getItems(search::Recursive(search::InterfaceId(ISignal::Id)));

    // add all signals before activating any: activation may subscribe a listened signal along with its domain signal, which must already be added
    for (const auto& signal : addedSignals)
        addSignalToStreamings(signal);
    for (const auto& signal : addedSignals)
        activateStreamingForSignal(signal);

    auto setupStreamingForInputPort = [this, &allStreamingSources](const InputPortPtr& inputPort)
    {
        for (const auto& streaming : allStreamingSources)
        {
            if (!streaming.getClientToDeviceStreamingEnabled())
                continue;
            ErrCode errCode = daqTry([&]()
                                     {
                                         streaming.addInputPorts({inputPort});
                                     });
            if (OPENDAQ_SUCCEEDED(errCode))
            {
                LOG_I("InputPort \"{}\" added to streaming \"{}\"", inputPort.getGlobalId(), streaming.getConnectionString());
            }
            else if (errCode != OPENDAQ_ERR_DUPLICATEITEM)
            {
                checkErrorInfo(errCode);
            }
            else
            {
                daqClearErrorInfo();
            }
        }
        auto mirroredInputPortConfigPtr = inputPort.template asPtr<IMirroredInputPortConfig>();
        if (!mirroredInputPortConfigPtr.getActiveStreamingSource().assigned())
        {
            // streaming sources were created (by completeStreamingConnections) and ordered by priority above,
            // set the highest-priority source as active for inputPort, if relevant
            auto inputPortStreamingSources = mirroredInputPortConfigPtr.getStreamingSources();
            for (const auto& streaming : allStreamingSources)
            {
                if (!streaming.getClientToDeviceStreamingEnabled())
                    continue;
                auto connectionString = streaming.getConnectionString();
                auto it = std::find(inputPortStreamingSources.begin(), inputPortStreamingSources.end(), connectionString);
                if (it != inputPortStreamingSources.end())
                {
                    mirroredInputPortConfigPtr.setActiveStreamingSource(connectionString);
                    LOG_I("Set active streaming source \"{}\" for inputPort \"{}\"", connectionString, inputPort.getGlobalId());
                    break;
                }
            }
        }
    };

    // setup streaming sources for all input ports of the new component
    if (auto addedInputPort = addedComponent.asPtrOrNull<IInputPort>(); addedInputPort.assigned())
    {
        setupStreamingForInputPort(addedInputPort);
    }
    else if (auto addedFolder = addedComponent.asPtrOrNull<IFolder>(); addedFolder.assigned())
    {
        ListPtr<IInputPort> nestedInputPorts = addedFolder.getItems(search::Recursive(search::InterfaceId(IInputPort::Id)));
        for (const auto& nestedInputPort : nestedInputPorts)
            setupStreamingForInputPort(nestedInputPort);
    }
}

inline void StreamingSourceManager::enableStreamingForUpdatedComponent(const ComponentPtr& updatedComponent)
{
    // setup streaming sources for all nested signals which do not have any, assuming these are newly added signals
    if (auto updatedSignal = updatedComponent.asPtrOrNull<IMirroredSignalConfig>(); updatedSignal.assigned())
    {
        if (updatedSignal.getStreamingSources().getCount() == 0)
            enableStreamingForAddedComponent(updatedSignal);
    }
    else if (auto updatedFolder = updatedComponent.asPtrOrNull<IFolder>(); updatedFolder.assigned())
    {
        auto isNewlyAddedDomainSignal = Function(
            [](const BaseObjectPtr& obj)
            {
                auto signal = obj.asPtrOrNull<IMirroredSignalConfig>();
                return signal.assigned()
                       && signal.getStreamingSources().getCount() == 0
                       && !signal.getDomainSignal().assigned();
            }
        );
        auto isNewlyAddedValueSignal = Function(
            [](const BaseObjectPtr& obj)
            {
                auto signal = obj.asPtrOrNull<IMirroredSignalConfig>();
                return signal.assigned()
                       && signal.getStreamingSources().getCount() == 0
                       && signal.getDomainSignal().assigned();
            }
        );

        ListPtr<IMirroredSignalConfig> nestedAddedDomainSignals =
            updatedFolder.getItems(search::Recursive(search::Custom(isNewlyAddedDomainSignal)));
        ListPtr<IMirroredSignalConfig> nestedAddedValueSignals =
            updatedFolder.getItems(search::Recursive(search::Custom(isNewlyAddedValueSignal)));

        // setup streaming sources for domain signals first
        for (const auto& nestedDomainSignal : nestedAddedDomainSignals)
            enableStreamingForAddedComponent(nestedDomainSignal);
        for (const auto& nestedValueSignal : nestedAddedValueSignals)
            enableStreamingForAddedComponent(nestedValueSignal);
    }
}

inline ListPtr<IMirroredDeviceConfig> StreamingSourceManager::getAllDevicesRecursively(const MirroredDeviceConfigPtr& device)
{
    auto result = List<IMirroredDeviceConfig>();

    const auto childDevices = device.getDevices();
    for (const auto& childDevice : childDevices)
    {
        auto subDevices = getAllDevicesRecursively(childDevice);
        for (const auto& subDevice : subDevices)
        {
            result.pushBack(subDevice);
        }
    }

    result.pushBack(device);

    return result;
}

inline std::vector<AddressInfoPtr> StreamingSourceManager::getSuitableAddressesInfo(const ListPtr<IAddressInfo>& availableAddressesInfo,
                                                                                    const AddressInfoPtr& deviceConnectionAddress)
{
    auto sorted = sortAddressInfos(availableAddressesInfo, primaryAddressType);
    if (deviceConnectionAddress.assigned())
    {
        const auto isConnectionAddress = [&deviceConnectionAddress](const AddressInfoPtr& addressInfo)
        {
            return addressInfo.getAddress() == deviceConnectionAddress.getAddress();
        };
        std::stable_partition(sorted.begin(), sorted.end(), isConnectionAddress);
    }

    return sorted;
}

inline AddressInfoPtr StreamingSourceManager::getDeviceConnectionAddress(const DevicePtr& device)
{
    const auto configurationConnectionInfo = device.getInfo().getConfigurationConnectionInfo();
    const auto deviceInfoConnectionString = device.getInfo().getConnectionString();

    if (!configurationConnectionInfo.assigned())
        return nullptr;

    const auto deviceConnectionString =
        (deviceInfoConnectionString.assigned() && deviceInfoConnectionString.getLength())
            ? deviceInfoConnectionString
            : configurationConnectionInfo.getConnectionString();

    for (const auto& addressInfo : configurationConnectionInfo.getAddressInfo())
    {
        if (deviceConnectionString == addressInfo.getConnectionString())
            return addressInfo;
    }

    return nullptr;
}

inline void StreamingSourceManager::completeStreamingConnections(const MirroredDeviceConfigPtr& topDevice)
{
    // An ancestor counts when its state is past result
    const auto ancestorPasses = [this](const MirroredDeviceConfigPtr& device, AttachStreamingResult result)
    {
        const auto ownerDevice = ownerDeviceRef.assigned() ? ownerDeviceRef.getRef() : nullptr;
        if (!ownerDevice.assigned() || device.getGlobalId() == ownerDevice.getGlobalId())
            return false;

        const auto state = [this](const MirroredDeviceConfigPtr& parentDevice)
        {
            if (hasRequiredStreaming(parentDevice))
                return AttachStreamingResult::AlreadyAttached;
            const auto capabilities = parentDevice.getInfo().getServerCapabilities();
            return std::any_of(capabilities.begin(), capabilities.end(), isStreamingCapability)
                       ? AttachStreamingResult::NotAdvertised
                       : AttachStreamingResult::NoStreamingAdvertised;
        };

        for (auto parent = device.getParent(); parent.assigned(); parent = parent.getParent())
        {
            if (const auto parentDevice = parent.asPtrOrNull<IMirroredDeviceConfig>();
                parentDevice.assigned() && state(parentDevice) > result)
                return true;
            if (parent.getGlobalId() == ownerDevice.getGlobalId())
                break;
        }
        return false;
    };

    const auto protocol = [this]() -> std::string
    {
        return streamingConfig.assigned() ? fmt::format(" for {} protocol", streamingConfig.getStreamingType().getConnectionStringPrefix())
                                          : "";
    };

    const auto isAttached = [](AttachStreamingResult result) { return result >= AttachStreamingResult::Attached; };

    const auto warnNoStreaming = [this, &protocol, &isAttached](const MirroredDeviceConfigPtr& device, AttachStreamingResult result)
    {
        if (isAttached(result))
            return;

        if (result == AttachStreamingResult::NoStreamingAdvertised && !streamingConfig.assigned())
        {
            LOG_D("Device {} advertises no streaming", device.getGlobalId());
            return;
        }

        const auto reason = [this, result]() -> std::string
        {
            switch (result)
            {
                case AttachStreamingResult::NoStreamingAdvertised:
                    return "the device advertises no streaming";
                case AttachStreamingResult::NotAdvertised:
                    return streamingConfig.assigned() ? "the device does not advertise it"
                                                      : "the device advertises no loaded streaming protocol";
                case AttachStreamingResult::ConnectionFailed:
                    return "no advertised address connected";
                case AttachStreamingResult::Attached:
                case AttachStreamingResult::AlreadyAttached:
                    break;
            }
            return "";
        };

        LOG_W("Device {} failed to automatically add streaming connection{}: {}", device.getGlobalId(), protocol(), reason());
    };

    if (streamingTopology == StreamingTopology::MinHops)
    {
        // The order of handling nested devices is important since we need to establish streaming connections
        // for the leaf devices first. The custom function is used to get the list of sub-devices
        // recursively, because using the recursive search filter does not guarantee the required order
        const auto allDevicesInTree = getAllDevicesRecursively(topDevice);
        std::vector<std::pair<MirroredDeviceConfigPtr, AttachStreamingResult>> devicesWithoutStreaming;
        for (const auto& device : allDevicesInTree)
            if (const auto result = attachStreamingToDevice(device); !isAttached(result))
                devicesWithoutStreaming.emplace_back(device, result);

        for (const auto& [device, result] : devicesWithoutStreaming)
        {
            if (ancestorPasses(device, AttachStreamingResult::Attached))
            {
                LOG_I("MinHops fallback: device {} has no streaming connection of its own{}, it streams through its parent",
                      device.getGlobalId(),
                      protocol());
            }
            else
                warnNoStreaming(device, result);
        }
    }
    // slight hack: MinConnections fallback is limited to not break existing setups
    else if (const auto fallbackLimit = AttachStreamingResult::NoStreamingAdvertised; !ancestorPasses(topDevice, fallbackLimit))
    {
        const auto attachWithFallback = [&](const MirroredDeviceConfigPtr& device, const auto& self) -> void
        {
            const auto result = attachStreamingToDevice(device);
            if (isAttached(result))
                return;

            warnNoStreaming(device, result);

            if (result > fallbackLimit)
                return;

            const auto childDevices = device.getDevices();
            if (childDevices.getCount() == 0)
                return;

            LOG_I("MinConnections fallback: device {} has no streaming connection{}, its nested devices connect their own",
                  device.getGlobalId(),
                  protocol());
            for (const auto& childDevice : childDevices)
                self(childDevice, self);
        };
        attachWithFallback(topDevice, attachWithFallback);
    }
}

inline bool StreamingSourceManager::hasStreaming(const MirroredDeviceConfigPtr& device, const AddStreamingConfigPtr& config)
{
    const auto getPrefix = [](const std::string& connectionString)
    {
        const auto end = connectionString.find("://");
        return connectionString.substr(0, end);
    };

    const auto sources = device.getStreamingSources();

    // Without a selected config, any streaming source counts
    if (!config.assigned())
        return sources.getCount() > 0;

    const std::string selectedPrefix = config.getStreamingType().getConnectionStringPrefix();
    for (const auto& source : sources)
        if (getPrefix(source.getConnectionString()) == selectedPrefix)
            return true;
    return false;
}

inline bool StreamingSourceManager::isOwnerDevice(const MirroredDeviceConfigPtr& device)
{
    const auto ownerDevice = ownerDeviceRef.assigned() ? ownerDeviceRef.getRef() : nullptr;
    return ownerDevice.assigned() && device.getGlobalId() == ownerDevice.getGlobalId();
}

// The owner device needs a source of the selected type. For a nested device, and with Inherit, any source counts.
inline bool StreamingSourceManager::hasRequiredStreaming(const MirroredDeviceConfigPtr& device)
{
    return hasStreaming(device, (inherit || !isOwnerDevice(device)) ? nullptr : streamingConfig);
}

// The config of a nested device for the selected type: its default config with the reused parts of streamingConfig
inline AddStreamingConfigPtr StreamingSourceManager::createNestedStreamingConfig(const MirroredDeviceConfigPtr& device,
                                                                                 const StreamingTypePtr& streamingType)
{
    const auto nestedConfig = AddStreamingConfig(streamingType);
    if (nestedStreamingReuse == NestedStreamingReuse::Defaults)
        return nestedConfig;

    const bool withAuthentication = nestedStreamingReuse == NestedStreamingReuse::SettingsAndAuthentication;
    const auto ownerDevice = ownerDeviceRef.assigned() ? ownerDeviceRef.getRef() : nullptr;
    const auto transportConfig = streamingConfig.getTransportConfig();
    const auto prefix = streamingType.getConnectionStringPrefix();
    TransportOptionPtr transportOption;
    // Nested devices connect over the transport option that streamingConfig resolves to for the owner device
    if (transportConfig.assigned() && ownerDevice.assigned())
    {
        const auto capability = findCapabilityWithPrefix(ownerDevice.getInfo().getServerCapabilities(), prefix);
        transportOption = transportConfig.template asPtr<IAddTransportConfigPrivate>().resolve(capability, -1);
    }

    // Credentials are sent over that option only. Without them, a nested device that does not offer it uses its own.
    const auto nestedCapability = findCapabilityWithPrefix(device.getInfo().getServerCapabilities(), prefix);
    const bool offered = transportOption.assigned() && nestedCapability.assigned() &&
                         nestedCapability.getAvailableTransportOptions().hasKey(transportOption.getId());
    if (!withAuthentication && !offered)
        transportOption = nullptr;

    const auto authenticationConfig = withAuthentication ? streamingConfig.getAuthenticationConfig() : nullptr;
    applyStreamingSettings(nestedConfig, streamingConfig.getTypeConfig(), transportOption, authenticationConfig);
    if (authenticationConfig.assigned() && authenticationConfig.getSuppliedCredential().assigned())
        nestedConfig.getAuthenticationConfig().setSuppliedCredential(authenticationConfig.getSuppliedCredential());

    return nestedConfig;
}

inline StreamingSourceManager::AttachStreamingResult StreamingSourceManager::attachStreamingToDevice(const MirroredDeviceConfigPtr& device)
{
    if (hasRequiredStreaming(device))
        return AttachStreamingResult::AlreadyAttached;

    const auto capabilities = device.getInfo().getServerCapabilities();
    if (std::none_of(capabilities.begin(), capabilities.end(), isStreamingCapability))
        return AttachStreamingResult::NoStreamingAdvertised;

    // Owner device: streamingConfig, alone unless Inherit. Nested device: the selected type with the reused parts.
    const auto getConfigsToTry = [this, &device]()
    {
        const bool owner = isOwnerDevice(device);
        std::vector<AddStreamingConfigPtr> configs;
        if (owner && streamingConfig.assigned() && !inherit)
        {
            configs.push_back(streamingConfig);
            return configs;
        }

        const StringPtr selectedTypeId = streamingConfig.assigned() ? streamingConfig.getStreamingType().getId() : nullptr;
        // A nested device tries other types than the selected one only if it may fall back
        const bool otherTypes = owner || nestedStreamingFallback || !selectedTypeId.assigned();
        const ModuleManagerUtilsPtr managerUtils = this->context.getModuleManager().template asPtr<IModuleManagerUtils>();
        const auto loadedTypes = getListableStreamingTypes(managerUtils.getAvailableStreamingTypes(), loggerComponent);
        const auto advertisedTypes = getAdvertisedStreamingTypes(device.getInfo().getServerCapabilities(), loadedTypes);
        for (const auto& streamingType : orderStreamingTypes(advertisedTypes, device.getMirroredDeviceType()))
        {
            if (streamingType.getId() == selectedTypeId)
                configs.insert(configs.begin(), owner ? streamingConfig : createNestedStreamingConfig(device, streamingType));
            else if (otherTypes)
                configs.push_back(AddStreamingConfig(streamingType));
        }

        return configs;
    };

    const auto configsToTry = getConfigsToTry();
    if (configsToTry.empty())
        return AttachStreamingResult::NotAdvertised;

    // Get the full address information used for device configuration connection
    const auto deviceConnectionAddress = getDeviceConnectionAddress(device);

    // Build a map of discovered addresses by protocol ID for quick lookup
    const auto discoveredAddrsByProtocol = buildDiscoveredStreamingAddrsByProtocol(device);

    // add the first streaming that connects as the only streaming source
    auto result = AttachStreamingResult::NotAdvertised;
    for (const auto& config : configsToTry)
    {
        const auto [configResult, streaming] = connectStreaming(device, config, deviceConnectionAddress, discoveredAddrsByProtocol);
        result = std::max(result, configResult);
        if (streaming.assigned())
        {
            streaming.setActive(true);
            device.addStreamingSource(streaming);
            LOG_I("Device {} has automatically added streaming connection {}", device.getGlobalId(), streaming.getConnectionString());
            return AttachStreamingResult::Attached;
        }
    }

    return result;
}

inline std::pair<StreamingSourceManager::AttachStreamingResult, StreamingPtr> StreamingSourceManager::connectStreaming(
    const MirroredDeviceConfigPtr& device,
    const AddStreamingConfigPtr& streamingConfig,
    const AddressInfoPtr& deviceConnectionAddress,
    const std::unordered_map<std::string, ListPtr<IAddressInfo>>& discoveredAddrsByProtocol)
{
    auto result = AttachStreamingResult::NotAdvertised;

    const ModuleManagerUtilsPtr managerUtils = this->context.getModuleManager().template asPtr<IModuleManagerUtils>();
    const auto requiredStreamingPrefix = streamingConfig.getStreamingType().getConnectionStringPrefix();

    // connect via all allowed streaming capabilities of the config's type
    for (const auto& cap : device.getInfo().getServerCapabilities())
    {
        if (cap.getProtocolType() != ProtocolType::Streaming)
            continue;

        LOG_D("Device {} has streaming capability: name [{}] id [{}] string [{}] prefix [{}]",
              device.getGlobalId(),
              cap.getProtocolName(),
              cap.getProtocolId(),
              cap.getConnectionString(),
              cap.getPrefix());

        const StringPtr capabilityProtocolId = cap.getProtocolId();
        if (getServerCapabilityPrefix(cap) != requiredStreamingPrefix)
            continue;

        // Prioritize discovery addresses if available for this protocol
        ListPtr<IAddressInfo> addressesToUse =
            (discoveredAddrsByProtocol.count(capabilityProtocolId) > 0) ? discoveredAddrsByProtocol.at(capabilityProtocolId) : cap.getAddressInfo();

        const auto suitableAddressesInfo = getSuitableAddressesInfo(addressesToUse, deviceConnectionAddress);

        auto streamingConnectionStrings = List<IString>();
        for (const auto& addressInfo : suitableAddressesInfo)
            streamingConnectionStrings.pushBack(addressInfo.getConnectionString());
        if (streamingConnectionStrings.empty())
            streamingConnectionStrings.pushBack(cap.getConnectionString());

        // try all suitable addresses until the first successful streaming connection
        result = AttachStreamingResult::ConnectionFailed;
        for (const auto& connectionString : streamingConnectionStrings)
        {
            if (!connectionString.assigned())
                continue;

            StreamingPtr streaming;
            auto errCode = daqTry(
                [&]()
                {
                    const RemoteOperationScope remoteOperationScope(remoteAdd);
                    streaming = managerUtils.createStreaming(connectionString, streamingConfig, device);
                    return OPENDAQ_SUCCESS;
                });
            if (OPENDAQ_FAILED(errCode))
                daqClearErrorInfo();
            if (streaming.assigned())
                return {AttachStreamingResult::Attached, streaming};
        }
    }

    return {result, nullptr};
}

inline std::unordered_map<std::string, ListPtr<IAddressInfo>>
StreamingSourceManager::buildDiscoveredStreamingAddrsByProtocol(const MirroredDeviceConfigPtr& device)
{
    std::unordered_map<std::string, ListPtr<IAddressInfo>> output;

    const ModuleManagerUtilsPtr managerUtils = this->context.getModuleManager().template asPtr<IModuleManagerUtils>();
    const auto deviceInfo = device.getInfo();
    const StringPtr deviceManufacturer = deviceInfo.getManufacturer();
    const StringPtr deviceSerialNumber = deviceInfo.getSerialNumber();

    if (deviceManufacturer.assigned() && deviceManufacturer.getLength() > 0 &&
        deviceSerialNumber.assigned() && deviceSerialNumber.getLength() > 0)
    {
        // Try to get discovery info for this device to prioritize real/discovered addresses
        DeviceInfoPtr discoveryInfo;
        const auto errCode = managerUtils->getDiscoveryInfo(&discoveryInfo, deviceManufacturer, deviceSerialNumber);
        if (OPENDAQ_FAILED(errCode))
            daqClearErrorInfo();

        if (discoveryInfo.assigned())
        {
            for (const auto& discoveryCap : discoveryInfo.getServerCapabilities())
            {
                if (discoveryCap.getProtocolType() != ProtocolType::Streaming)
                    continue;

                output[discoveryCap.getProtocolId().toStdString()] = discoveryCap.getAddressInfo();
            }
        }
    }
    return output;
}

END_NAMESPACE_OPENDAQ
