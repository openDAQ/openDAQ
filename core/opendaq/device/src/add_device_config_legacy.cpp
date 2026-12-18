#include <opendaq/add_device_config_legacy.h>
#include <opendaq/add_device_config_impl.h>
#include <opendaq/add_device_config_private_ptr.h>
#include <opendaq/add_transport_config_ptr.h>
#include <opendaq/add_transport_config_private_ptr.h>
#include <opendaq/address_info_utils.h>
#include <opendaq/add_component_config_factory.h>
#include <opendaq/connection_string_config.h>
#include <opendaq/container_utils.h>
#include <opendaq/streaming_type_utils.h>
#include <opendaq/streaming_type_factory.h>
#include <opendaq/client_type.h>
#include <opendaq/authentication_method_factory.h>
#include <opendaq/custom_log.h>
#include <coreobjects/property_object_factory.h>
#include <coreobjects/property_factory.h>
#include <coreobjects/property_object_internal_ptr.h>
#include <coreobjects/property_object_protected_ptr.h>
#include <coretypes/listobject_factory.h>
#include <algorithm>

BEGIN_NAMESPACE_OPENDAQ

namespace LegacyAddDeviceConfig
{
static constexpr const char* DeviceSection = "Device";
static constexpr const char* StreamingSection = "Streaming";
static constexpr const char* GeneralSection = "General";

static constexpr const char* StreamingConnectionHeuristic = "StreamingConnectionHeuristic";
static constexpr const char* MinConnections = "MinConnections";
static constexpr const char* MinHops = "MinHops";
static constexpr const char* NotConnected = "NotConnected";

static constexpr const char* PrioritizedStreamingProtocols = "PrioritizedStreamingProtocols";
static constexpr const char* AllowedStreamingProtocols = "AllowedStreamingProtocols";
static constexpr const char* AutomaticallyConnectStreaming = "AutomaticallyConnectStreaming";
static constexpr const char* ScanOnAdd = "ScanOnAdd";
static constexpr const char* Username = "Username";
static constexpr const char* Password = "Password";
static constexpr const char* ClientType = "ClientType";
static constexpr const char* ExclusiveControlDropOthers = "ExclusiveControlDropOthers";
static constexpr const char* PrimaryAddressType = "PrimaryAddressType";
static constexpr const char* IPv4 = "IPv4";
static constexpr const char* IPv6 = "IPv6";

static constexpr const char* NativeStreamingProtocolId = "OpenDAQNativeStreaming";
static constexpr const char* LTStreamingProtocolId = "OpenDAQLTStreaming";

static ListPtr<IString> defaultPrioritizedStreamingProtocols()
{
    return List<IString>(NativeStreamingProtocolId);
}
}

namespace detail
{

static void copyValues(const PropertyObjectPtr& target, const PropertyObjectPtr& source)
{
    for (const auto& prop : target.getAllProperties())
    {
        const auto name = prop.getName();
        if (!source.hasProperty(name))
            continue;

        const auto sourceValue = source.getPropertyValue(name);
        if (target.getPropertyValue(name) == sourceValue)
            continue;

        const auto valueType = prop.getValueType();
        if (valueType == ctObject)
            copyValues(target.getPropertyValue(name), sourceValue);
        else if (valueType == ctFunc || valueType == ctProc)
            target.asPtr<IPropertyObjectProtected>().setProtectedPropertyValue(name, sourceValue);
        else
            target.setPropertyValue(name, sourceValue);
    }
}

static PropertyObjectPtr sectionOf(const PropertyObjectPtr& obj,
                                   const StringPtr& name,
                                   const PropertyObjectPtr& fallback = PropertyObject())
{
    return obj.hasProperty(name) ? PropertyObjectPtr(obj.getPropertyValue(name)) : fallback;
}

static PropertyObjectPtr createGeneral(const PropertyObjectPtr& source, Bool scanOnAdd)
{
    auto general = createLegacyGeneralConfig(scanOnAdd);
    copyValues(general, source);
    return general;
}

static PropertyObjectPtr generalOf(const PropertyObjectPtr& legacyConfig, Bool scanOnAdd)
{
    return createGeneral(sectionOf(legacyConfig, LegacyAddDeviceConfig::GeneralSection, legacyConfig), scanOnAdd);
}

static void translateTypeConfig(const PropertyObjectPtr& target, const PropertyObjectPtr& source, const PropertyObjectPtr& general)
{
    try
    {
        copyValues(target, source);
    }
    catch (const DaqException& e)
    {
        DAQ_THROW_EXCEPTION(InvalidValueException, "{}", e.what());
    }

    for (const auto name : {LegacyAddDeviceConfig::Username,
                            LegacyAddDeviceConfig::Password,
                            LegacyAddDeviceConfig::ClientType,
                            LegacyAddDeviceConfig::ExclusiveControlDropOthers})
        if (target.hasProperty(name) && target.getPropertyValue(name) == general.getProperty(name).getDefaultValue())
            target.setPropertyValue(name, general.getPropertyValue(name));
}

static PropertyObjectPtr toLegacyTypeConfig(const PropertyObjectPtr& typeConfig, const AuthenticationConfigPtr& authenticationConfig)
{
    const PropertyObjectPtr legacyTypeConfig = typeConfig.asPtr<IPropertyObjectInternal>().clone();
    if (!authenticationConfig.assigned())
        return legacyTypeConfig;

    const auto credential = authenticationConfig.getSuppliedCredential();
    if (credential.getCount() == 0)
        return legacyTypeConfig;

    // The legacy form holds a supplied credential only as the user name and password of the type config
    if (authenticationConfig.getAuthenticationMethod().getId() != StandardUserNamePasswordId ||
        !legacyTypeConfig.hasProperty(LegacyAddDeviceConfig::Username) || !legacyTypeConfig.hasProperty(LegacyAddDeviceConfig::Password))
    {
        DAQ_THROW_EXCEPTION(NotSupportedException,
                            "The legacy add device config holds a supplied credential only as the user name and password of a type config "
                            "with Username and Password");
    }

    legacyTypeConfig.setPropertyValue(LegacyAddDeviceConfig::Username, credential.getOrDefault("UserName", ""));
    legacyTypeConfig.setPropertyValue(LegacyAddDeviceConfig::Password, credential.getOrDefault("Password", ""));
    return legacyTypeConfig;
}

}

PropertyObjectPtr createLegacyGeneralConfig(Bool scanOnAdd)
{
    auto obj = PropertyObject();

    const auto streamingConnectionHeuristicProp = SelectionProperty(
        LegacyAddDeviceConfig::StreamingConnectionHeuristic,
        List<IString>(LegacyAddDeviceConfig::MinConnections, LegacyAddDeviceConfig::MinHops, LegacyAddDeviceConfig::NotConnected),
        0);
    obj.addProperty(streamingConnectionHeuristicProp);

    obj.addProperty(
        ListProperty(LegacyAddDeviceConfig::PrioritizedStreamingProtocols, LegacyAddDeviceConfig::defaultPrioritizedStreamingProtocols()));

    obj.addProperty(ListProperty(LegacyAddDeviceConfig::AllowedStreamingProtocols, List<IString>()));

    obj.addProperty(BoolProperty(LegacyAddDeviceConfig::AutomaticallyConnectStreaming, true));

    obj.addProperty(
        BoolPropertyBuilder(LegacyAddDeviceConfig::ScanOnAdd, scanOnAdd)
            .setDescription("Scans the network when adding the device; when off, a daq:// connection string needs an earlier scan")
            .build());

    obj.addProperty(StringProperty(LegacyAddDeviceConfig::Username, ""));
    obj.addProperty(StringProperty(LegacyAddDeviceConfig::Password, ""));

    ClientTypeTools::DefineConfigProperties(obj);

    obj.addProperty(
        StringPropertyBuilder(LegacyAddDeviceConfig::PrimaryAddressType, "")
            .setDescription(
                "Specifies the primary address type for establishing configuration and streaming protocols connections "
                "while using smart connection string with \"daq://\" prefix. "
                "Acceptable values are \"IPv4\" or \"IPv6\"; if left blank, any address type may be used. "
                "If no addresses of the specified type are available, the first available address of the alternate type will be used.")
            .build());

    return obj.detach();
}

DictPtr<IString, IAuthenticationMethod> getLegacyAuthenticationMethods(const PropertyObjectPtr& typeConfig)
{
    auto methods = Dict<IString, IAuthenticationMethod>();
    if (typeConfig.assigned() && typeConfig.hasProperty(LegacyAddDeviceConfig::Username) &&
        typeConfig.hasProperty(LegacyAddDeviceConfig::Password))
        methods.set(StandardUserNamePasswordId, StandardUserNamePasswordAuthenticationMethod());
    return methods;
}

PropertyObjectPtr createLegacyAddDeviceConfig(const DictPtr<IString, IDeviceType>& deviceTypes,
                                              const DictPtr<IString, IStreamingType>& streamingTypes,
                                              Bool scanOnAdd)
{
    auto deviceSection = PropertyObject();
    for (const auto& [id, type] : deviceTypes)
        deviceSection.addProperty(ObjectProperty(id, type.createDefaultConfig()));

    auto streamingSection = PropertyObject();
    for (const auto& [id, type] : streamingTypes)
        streamingSection.addProperty(ObjectProperty(id, type.createDefaultConfig()));

    auto config = PropertyObject();
    config.addProperty(ObjectProperty(LegacyAddDeviceConfig::DeviceSection, deviceSection.detach()));
    config.addProperty(ObjectProperty(LegacyAddDeviceConfig::StreamingSection, streamingSection.detach()));
    config.addProperty(ObjectProperty(LegacyAddDeviceConfig::GeneralSection, createLegacyGeneralConfig(scanOnAdd).detach()));
    return config.detach();
}

void applyLegacyCredentials(const AuthenticationConfigPtr& authenticationConfig, const PropertyObjectPtr& typeConfig)
{
    if (!authenticationConfig.assigned() || !typeConfig.assigned() || !typeConfig.hasProperty(LegacyAddDeviceConfig::Username))
        return;

    const StringPtr username = typeConfig.getPropertyValue(LegacyAddDeviceConfig::Username);
    if (username.getLength() == 0 || !authenticationConfig.getAvailableAuthenticationMethods().hasKey(StandardUserNamePasswordId))
        return;

    const StringPtr password =
        typeConfig.hasProperty(LegacyAddDeviceConfig::Password) ? StringPtr(typeConfig.getPropertyValue(LegacyAddDeviceConfig::Password)) : String("");
    authenticationConfig.setAuthenticationMethod(StandardUserNamePasswordId);
    authenticationConfig.setSuppliedCredential(Dict<IString, IString>({{"UserName", username}, {"Password", password}}));
}

AddDeviceConfigPtr fromLegacyAddDeviceConfig(const PropertyObjectPtr& input,
                                             const DeviceTypePtr& deviceType,
                                             const DictPtr<IString, IStreamingType>& streamingTypes,
                                             Bool scanOnAdd,
                                             const LoggerComponentPtr& loggerComponent,
                                             const DeviceInfoPtr& deviceInfo)
{
    const auto legacyConfig = input.assigned() ? input : PropertyObject();
    const auto general = detail::generalOf(legacyConfig, scanOnAdd);
    const auto streamingSection = detail::sectionOf(legacyConfig, LegacyAddDeviceConfig::StreamingSection);
    const auto loadedTypes = streamingTypes.assigned() ? streamingTypes : Dict<IString, IStreamingType>();

    const bool hasStreamingSection = legacyConfig.hasProperty(LegacyAddDeviceConfig::StreamingSection);
    auto candidates = Dict<IString, IStreamingType>();
    for (const auto& [typeId, streamingType] : loadedTypes)
        if (!hasStreamingSection || streamingSection.hasProperty(typeId))
            candidates.set(typeId, streamingType);

    auto config = AddDeviceConfig(deviceType, getListableStreamingTypes(candidates, loggerComponent), scanOnAdd, deviceInfo);
    config.setScanOnAdd(general.getPropertyValue(LegacyAddDeviceConfig::ScanOnAdd));
    const auto options = config.getStreamingOptions();
    const auto streamingConfigs = options.assigned() ? options.getAvailableStreamingConfigs() : Dict<IString, IAddStreamingConfig>();

    const auto deviceSection = detail::sectionOf(legacyConfig, LegacyAddDeviceConfig::DeviceSection);
    detail::translateTypeConfig(config.getTypeConfig(), detail::sectionOf(deviceSection, deviceType.getId(), legacyConfig), general);
    applyLegacyCredentials(config.getAuthenticationConfig(), config.getTypeConfig());
    for (const auto& [typeId, streamingConfig] : streamingConfigs)
    {
        detail::translateTypeConfig(streamingConfig.getTypeConfig(), detail::sectionOf(streamingSection, typeId), general);
        applyLegacyCredentials(streamingConfig.getAuthenticationConfig(), streamingConfig.getTypeConfig());
    }

    // Applied again, as the translated legacy values replaced the options the Add device config was created with
    const StringPtr connectionString = AddDeviceConfigImpl::selectConnectionString(deviceType, deviceInfo);
    if (connectionString.assigned() && connectionString.getLength() > 0 && !utils::isPrefix(connectionString))
        config.asPtr<IAddDeviceConfigPrivate>().setConnectionString(connectionString);

    const StringPtr addressType = general.getPropertyValue(LegacyAddDeviceConfig::PrimaryAddressType);
    if (addressType == LegacyAddDeviceConfig::IPv6)
        config.setPrimaryAddressType(AddressType::IPv6);
    else if (addressType == LegacyAddDeviceConfig::IPv4)
        config.setPrimaryAddressType(AddressType::IPv4);
    else if (addressType.getLength() > 0)
    {
        LOG_W(R"(Primary address type "{}" is unknown, the default is used)", addressType);
    }

    if (!options.assigned())
        return config;

    const StringPtr heuristic = general.getPropertySelectionValue(LegacyAddDeviceConfig::StreamingConnectionHeuristic);
    options.setStreamingTopology((heuristic == LegacyAddDeviceConfig::MinHops) ? StreamingTopology::MinHops
                                                                               : StreamingTopology::MinConnections);
    options.setStreamingType(nullptr);
    // Nested devices use a legacy config with its credentials
    options.setNestedStreamingReuse(NestedStreamingReuse::SettingsAndAuthentication);
    if (heuristic == LegacyAddDeviceConfig::NotConnected ||
        !static_cast<Bool>(general.getPropertyValue(LegacyAddDeviceConfig::AutomaticallyConnectStreaming)))
        return config;

    const ListPtr<IString> prioritized = general.getPropertyValue(LegacyAddDeviceConfig::PrioritizedStreamingProtocols);
    const ListPtr<IString> allowed = general.getPropertyValue(LegacyAddDeviceConfig::AllowedStreamingProtocols);
    auto selectable = Dict<IString, IStreamingType>();
    for (const auto& [typeId, streamingConfig] : streamingConfigs)
        if ((allowed.getCount() == 0) || (std::find(allowed.begin(), allowed.end(), typeId) != allowed.end()))
            selectable.set(typeId, streamingConfig.getStreamingType());

    const auto isSelectable = [&selectable](const StringPtr& typeId)
    {
        return selectable.hasKey(typeId);
    };
    const auto preferred = std::find_if(prioritized.begin(), prioritized.end(), isSelectable);
    const auto selected = (preferred != prioritized.end()) ? selectable.get(*preferred) : selectStreamingType(selectable, deviceType);
    if (selected.assigned())
        options.setStreamingType(selected.getId());
    // A legacy config lets nested devices connect every prioritized protocol that is allowed
    options.setNestedStreamingFallback(std::count_if(prioritized.begin(), prioritized.end(), isSelectable) > 1);

    return config;
}

Bool getLegacyScanOnAdd(const PropertyObjectPtr& legacyConfig, Bool scanOnAdd)
{
    const auto general = detail::generalOf(legacyConfig.assigned() ? legacyConfig : PropertyObject(), scanOnAdd);
    return general.getPropertyValue(LegacyAddDeviceConfig::ScanOnAdd);
}

DictPtr<IString, IStreamingType> getLegacyStreamingTypes(const PropertyObjectPtr& legacyConfig,
                                                         const ListPtr<IServerCapability>& capabilities)
{
    const auto streamingSection =
        detail::sectionOf(legacyConfig.assigned() ? legacyConfig : PropertyObject(), LegacyAddDeviceConfig::StreamingSection);
    auto streamingTypes = Dict<IString, IStreamingType>();
    for (const auto& property : streamingSection.getAllProperties())
    {
        const StringPtr id = property.getName();
        const auto hasProtocolId = [&id](const ServerCapabilityPtr& capability)
        {
            return capability.getProtocolId() == id;
        };
        const auto capability = std::find_if(capabilities.begin(), capabilities.end(), hasProtocolId);
        const StringPtr prefix = (capability != capabilities.end()) ? getServerCapabilityPrefix(*capability) : StringPtr("");
        const PropertyObjectPtr entry = streamingSection.getPropertyValue(id);
        const auto methods = getLegacyAuthenticationMethods(entry);
        streamingTypes.set(id, StreamingTypeWithAuthenticationMethods(id, id, "", prefix, methods, entry));
    }

    return streamingTypes;
}

AddStreamingConfigPtr fromLegacyAddStreamingConfig(const PropertyObjectPtr& config, const StreamingTypePtr& streamingType)
{
    auto addStreamingConfig = AddStreamingConfig(streamingType);
    if (config.assigned() && config.hasProperty(LegacyAddDeviceConfig::DeviceSection) &&
        config.hasProperty(LegacyAddDeviceConfig::StreamingSection) && config.hasProperty(LegacyAddDeviceConfig::GeneralSection))
    {
        const auto general = detail::createGeneral(config.getPropertyValue(LegacyAddDeviceConfig::GeneralSection), False);
        const PropertyObjectPtr streamingSection = config.getPropertyValue(LegacyAddDeviceConfig::StreamingSection);
        detail::translateTypeConfig(addStreamingConfig.getTypeConfig(), detail::sectionOf(streamingSection, streamingType.getId()), general);
    }
    else if (config.assigned())
    {
        addStreamingConfig.asPtr<IPropertyObjectProtected>().setProtectedPropertyValue("TypeConfig", config.asPtr<IPropertyObjectInternal>().clone());
    }

    applyLegacyCredentials(addStreamingConfig.getAuthenticationConfig(), addStreamingConfig.getTypeConfig());
    return addStreamingConfig;
}

PropertyObjectPtr toLegacyAddDeviceConfig(const AddDeviceConfigPtr& config)
{
    auto deviceSection = PropertyObject();
    deviceSection.addProperty(ObjectProperty(config.getDeviceType().getId(),
                                             detail::toLegacyTypeConfig(config.getTypeConfig(), config.getAuthenticationConfig())));

    auto streamingSection = PropertyObject();
    auto general = createLegacyGeneralConfig(config.getScanOnAdd());

    const auto addressType = getAddressTypeName(config.getPrimaryAddressType());
    general.setPropertyValue(LegacyAddDeviceConfig::PrimaryAddressType, addressType);

    const auto options = config.getStreamingOptions();
    if (options.assigned())
    {
        // With Inherit, the section of the linked type holds the device's type config and credential
        const AddStreamingConfigPtr inheritedConfig = isInheritSelected(config) ? getSelectedStreamingConfig(config) : nullptr;
        const StringPtr inheritedTypeId = inheritedConfig.assigned() ? inheritedConfig.getStreamingType().getId() : nullptr;

        const auto streamingConfigs = options.getAvailableStreamingConfigs();
        for (const auto& [typeId, streamingConfig] : streamingConfigs)
        {
            if (!streamingConfig.assigned())
                continue;

            const bool inherited = typeId == inheritedTypeId;
            streamingSection.addProperty(ObjectProperty(
                typeId,
                detail::toLegacyTypeConfig(inherited ? config.getTypeConfig() : streamingConfig.getTypeConfig(),
                                           inherited ? config.getAuthenticationConfig() : streamingConfig.getAuthenticationConfig())));
        }

        // Auto and Inherit both try the listed types in order
        const StringPtr selectedTypeId = options.getStreamingType();
        if (selectedTypeId.assigned() && (selectedTypeId == streaming_selection::Auto || selectedTypeId == streaming_selection::Inherit))
        {
            auto listedTypes = Dict<IString, IStreamingType>();
            for (const auto& [typeId, streamingConfig] : streamingConfigs)
                if (streamingConfig.assigned())
                    listedTypes.set(typeId, streamingConfig.getStreamingType());

            auto prioritized = List<IString>();
            for (const auto& streamingType : orderStreamingTypes(listedTypes, config.getDeviceType()))
                prioritized.pushBack(streamingType.getId());
            const auto wellKnownTypeIds =
                List<IString>(LegacyAddDeviceConfig::NativeStreamingProtocolId, LegacyAddDeviceConfig::LTStreamingProtocolId);
            for (const auto& typeId : wellKnownTypeIds)
                if (!listedTypes.hasKey(typeId))
                    prioritized.pushBack(typeId);

            general.setPropertyValue(LegacyAddDeviceConfig::PrioritizedStreamingProtocols, prioritized);
        }
        else if (selectedTypeId.assigned() && !streaming_selection::isPseudoTypeId(selectedTypeId))
            general.setPropertyValue(LegacyAddDeviceConfig::PrioritizedStreamingProtocols, List<IString>(selectedTypeId));
        else
            general.setPropertyValue(LegacyAddDeviceConfig::AutomaticallyConnectStreaming, False);

        const auto heuristic = (options.getStreamingTopology() == StreamingTopology::MinHops) ? LegacyAddDeviceConfig::MinHops
                                                                                              : LegacyAddDeviceConfig::MinConnections;
        general.setPropertySelectionValue(LegacyAddDeviceConfig::StreamingConnectionHeuristic, heuristic);
    }
    else if (const auto kind = config.getDeviceType().getDeviceKind(); kind != DeviceKind::Adapter && kind != DeviceKind::Root)
        general.setPropertyValue(LegacyAddDeviceConfig::AutomaticallyConnectStreaming, False);

    auto legacyConfig = PropertyObject();
    legacyConfig.addProperty(ObjectProperty(LegacyAddDeviceConfig::DeviceSection, deviceSection.detach()));
    legacyConfig.addProperty(ObjectProperty(LegacyAddDeviceConfig::StreamingSection, streamingSection.detach()));
    legacyConfig.addProperty(ObjectProperty(LegacyAddDeviceConfig::GeneralSection, general.detach()));
    return legacyConfig.detach();
}

void checkLegacyTransportOptions(const AddDeviceConfigPtr& config)
{
    const auto checkOption = [](const ComponentTypePtr& type, const AddTransportConfigPtr& transportConfig)
    {
        if (!transportConfig.assigned())
            return;

        const StringPtr id = transportConfig.getTransportOption().getId();
        if (id != type.getAvailableTransportOptions().getKeyList().getItemAt(0))
        {
            DAQ_THROW_EXCEPTION(NotSupportedException,
                                R"(Transport option "{}" of the type "{}" can't be translated into a legacy config)",
                                id,
                                type.getId());
        }
    };

    checkOption(config.getDeviceType(), config.getTransportConfig());

    const auto options = config.getStreamingOptions();
    const auto streamingConfig = options.assigned() ? options.getStreamingConfig() : nullptr;
    if (!streamingConfig.assigned())
        return;

    const auto streamingTransportConfig = streamingConfig.getTransportConfig();
    checkOption(streamingConfig.getStreamingType(), streamingTransportConfig);
    if (streamingTransportConfig.assigned() &&
        streamingTransportConfig.getPort() != streamingTransportConfig.getTransportOption().getPort())
    {
        DAQ_THROW_EXCEPTION(NotSupportedException,
                            R"(Port {} of the type "{}" can't be translated into a legacy config)",
                            streamingTransportConfig.getPort(),
                            streamingConfig.getStreamingType().getId());
    }
}

StringPtr toLegacyConnectionString(const AddDeviceConfigPtr& config, const StringPtr& connectionString)
{
    const std::string str = connectionString.toStdString();
    const auto transportConfig = config.getTransportConfig();
    auto fields = utils::ConnectionStringFields::tryParse(str);
    if (!transportConfig.assigned() || !fields.has_value() || fields->isSmart() || fields->addressKind == utils::AddressKind::Unknown)
        return connectionString;

    const Int defaultPort = firstValue(config.getDeviceType().getAvailableTransportOptions()).getPort();
    const Int port = transportConfig.asPtr<IAddTransportConfigPrivate>().resolve(nullptr, getAddressPort(connectionString)).getPort();
    if (port >= 0 && (fields->port.has_value() || port != defaultPort))
        fields->port = static_cast<uint16_t>(port);

    fields->options.clear();
    const auto optionsPos = str.find('?');
    return fields->toString() + ((optionsPos == std::string::npos) ? "" : str.substr(optionsPos));
}

END_NAMESPACE_OPENDAQ
