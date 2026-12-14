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
#include <opendaq/module.h>
#include <opendaq/device_ptr.h>
#include <opendaq/function_block_ptr.h>
#include <opendaq/module_manager_ptr.h>
#include <opendaq/context_ptr.h>
#include <coreobjects/property_object_factory.h>
#include <coretypes/intfs.h>
#include <coretypes/validation.h>
#include <opendaq/logger_ptr.h>
#include <opendaq/logger_component_ptr.h>
#include <opendaq/streaming_ptr.h>
#include <opendaq/streaming_type_ptr.h>
#include <opendaq/server_capability_config_ptr.h>
#include <opendaq/custom_log.h>
#include <opendaq/module_info_factory.h>
#include <opendaq/component_type_private.h>
#include <opendaq/component_private_ptr.h>
#include <opendaq/device_info_factory.h>
#include <opendaq/device_info_internal_ptr.h>
#include <coreobjects/property_object_protected_ptr.h>
#include <coretypes/dictobject_factory.h>
#include <opendaq/authentication_method_ptr.h>
#include <opendaq/login_parameters_ptr.h>
#include <opendaq/authentication_config_ptr.h>
#include <opendaq/transport_selection_utils.h>
#include <opendaq/connection_params_factory.h>
#include <coreobjects/exceptions.h>
#include <opendaq/component_type_ptr.h>
#include <coreobjects/property_factory.h>

BEGIN_NAMESPACE_OPENDAQ

class Module : public ImplementationOf<IModule>
{
public:

    /*!
     * @brief Retrieves the module information.
     * @param[out] info The module information.
     */
    ErrCode INTERFACE_FUNC getModuleInfo(IModuleInfo** info) override
    {
        OPENDAQ_PARAM_NOT_NULL(info);

        *info = moduleInfo.addRefAndReturn();
        return OPENDAQ_SUCCESS;
    }

    /*!
     * @brief Returns a list of known devices info.
     * The implementation can start discovery in background and only return the results in this function.
     * @param[out] availableDevices The list of known devices information.
     * @retval OPENDAQ_ERR_INVALIDSTATE when the list contains a device whose device type is of Root kind.
     */
    ErrCode INTERFACE_FUNC getAvailableDevices(IList** availableDevices) override
    {
        OPENDAQ_PARAM_NOT_NULL(availableDevices);

        ListPtr<IDeviceInfo> availableDevicesPtr;
        const ErrCode errCode = wrapHandlerReturn(this, &Module::onGetAvailableDevices, availableDevicesPtr);
        OPENDAQ_RETURN_IF_FAILED(errCode);

        for (const auto& deviceInfo : availableDevicesPtr)
        {
            const auto deviceType = deviceInfo.getDeviceType();
            if (deviceType.assigned() && deviceType.getDeviceKind() == DeviceKind::Root)
                return DAQ_MAKE_ERROR_INFO(
                    OPENDAQ_ERR_INVALIDSTATE,
                    fmt::format(R"(Device "{}" is of Root kind and can't be listed as available)", deviceInfo.getConnectionString()));
        }

        *availableDevices = availableDevicesPtr.detach();
        return errCode;
    }

    /*!
     * @brief Returns a dictionary of known and available device types this module can create.
     * @param[out] deviceTypes The dictionary of known device types.
     */
    ErrCode INTERFACE_FUNC getAvailableDeviceTypes(IDict** deviceTypes) override
    {
        OPENDAQ_PARAM_NOT_NULL(deviceTypes);

        DictPtr<IString, IDeviceType> types;
        const ErrCode errCode = wrapHandlerReturn(this, &Module::onGetAvailableDeviceTypes, types);
        OPENDAQ_RETURN_IF_FAILED(errCode);

        for (const auto& type : types)
        {
            auto componentTypePrivate = type.second.asPtr<IComponentTypePrivate>();
            componentTypePrivate->setModuleInfo(this->moduleInfo);
        }

        *deviceTypes = types.detach();
        return errCode;
    }

    /*!
     * @brief Creates a device object that can communicate with the device described in the specified connection string.
     * The device object is not automatically added as a sub-device of the caller, but only returned by reference.
     * @param connectionString Describes the connection info of the device to connect to.
     * If connection string starts with `daq://`, module chooses the optimal server capability based on protocol type
     * @param parent The parent component/device to which the device attaches.
     * @param config A configuration object that contains parameters used to configure a connection and/or device.
     * @param[out] device The device object created to communicate with and control the device.
     * @retval OPENDAQ_ERR_INVALIDPARAMETER when no device type of the module matches the prefix of the connection string.
     */
    ErrCode INTERFACE_FUNC createDevice(IDevice** device, IString* connectionString, IComponent* parent, IPropertyObject* config) override
    {
        OPENDAQ_PARAM_NOT_NULL(connectionString);
        OPENDAQ_PARAM_NOT_NULL(device);

        DictPtr<IString, IDeviceType> types;
        ErrCode errCode = wrapHandlerReturn(this, &Module::onGetAvailableDeviceTypes, types);
        OPENDAQ_RETURN_IF_FAILED_EXCEPT(errCode, OPENDAQ_ERR_NOTIMPLEMENTED);

        ConnectionParamsPtr params;
        errCode = wrapHandlerReturn(this, &Module::createConnectionParams<IDeviceType>, params, connectionString, config, types);
        OPENDAQ_RETURN_IF_FAILED(errCode);

        return createDevice2(device, parent, params);
    }

    /*!
     * @brief Creates a device object that connects to the device the connection parameters describe.
     * The device object is not automatically added as a sub-device of the caller, but only returned by reference.
     * @param[out] device The created device
     * @param parent The parent component of the device
     * @param params The connection parameters
     * @retval OPENDAQ_ERR_INVALIDPARAMETER when the parameters don't fit a device type of the module.
     */
    ErrCode INTERFACE_FUNC createDevice2(IDevice** device, IComponent* parent, IConnectionParams* params) override
    {
        OPENDAQ_PARAM_NOT_NULL(device);
        OPENDAQ_PARAM_NOT_NULL(params);

        const auto paramsPtr = ConnectionParamsPtr::Borrow(params);

        DictPtr<IString, IDeviceType> types;
        ErrCode errCode = wrapHandlerReturn(this, &Module::onGetAvailableDeviceTypes, types);
        OPENDAQ_RETURN_IF_FAILED_EXCEPT(errCode, OPENDAQ_ERR_NOTIMPLEMENTED);

        ComponentTypePtr deviceType;
        errCode = wrapHandlerReturn(this, &Module::checkConnectionParams<IDeviceType>, deviceType, paramsPtr, types);
        OPENDAQ_RETURN_IF_FAILED(errCode);

        ConnectionParamsPtr mergedParams;
        errCode = wrapHandlerReturn(this, &Module::mergeConnectionParamsConfig, mergedParams, paramsPtr, deviceType);
        OPENDAQ_RETURN_IF_FAILED(errCode);

        DevicePtr createdDevice;
        errCode = wrapHandlerReturn(this, &Module::onCreateDevice2, createdDevice, parent, mergedParams);
        OPENDAQ_RETURN_IF_FAILED(errCode);

        // trigger device info initialization
        if (createdDevice.assigned())
            createdDevice.getInfo();

        *device = createdDevice.detach();
        return errCode;
    }

    /*!
     * @brief Returns the canonical form of `connectionString` - the module's own connection-string prefix
     * trimmed off, and every connection parameter made explicit, even ones the original string left implicit.
     * Used by the module manager as a stable identifier for caching authentication credentials against a
     * specific connection within a credential provider.
     * @param connectionString The connection string to canonicalize.
     * @param[out] canonicalConnectionString The canonical connection string.
     */
    ErrCode INTERFACE_FUNC getCanonicalConnectionString(IString* connectionString, IString** canonicalConnectionString) override
    {
        OPENDAQ_PARAM_NOT_NULL(canonicalConnectionString);

        StringPtr canonical;
        const ErrCode errCode = wrapHandlerReturn(this, &Module::onGetCanonicalConnectionString, canonical, connectionString);
        OPENDAQ_RETURN_IF_FAILED(errCode);

        *canonicalConnectionString = canonical.detach();
        return errCode;
    }

    /*!
     * @brief Returns a dictionary of known and available function blocks this module can create.
     * @param[out] functionBlockTypes The dictionary of known function blocks types.
     */
    ErrCode INTERFACE_FUNC getAvailableFunctionBlockTypes(IDict** functionBlockTypes) override
    {
        OPENDAQ_PARAM_NOT_NULL(functionBlockTypes);

        DictPtr<IString, IFunctionBlockType> types;
        const ErrCode errCode = wrapHandlerReturn(this, &Module::onGetAvailableFunctionBlockTypes, types);
        OPENDAQ_RETURN_IF_FAILED(errCode);
    
        for (const auto& type : types)
        {
            auto componentTypePrivate = type.second.asPtr<IComponentTypePrivate>();
            componentTypePrivate->setModuleInfo(this->moduleInfo);
        }

        *functionBlockTypes = types.detach();
        return errCode;
    }

    /*!
     * @brief Creates and returns a function block with the specified id.
     * The function block is not automatically added to the FB list of the caller.
     * @param id The id of the function block to create. Ids can be retrieved by calling `getAvailableFunctionBlockTypes()`.
     * @param parent The parent component/folder/device to which the device attaches.
     * @param localId The local id of the function block.
     * @param config Function block configuration. In case of a null value, implementation should use default configuration.
     * @param[out] functionBlock The created function block.
     */
    ErrCode INTERFACE_FUNC createFunctionBlock(IFunctionBlock** functionBlock, IString* id, IComponent* parent, daq::IString* localId, IPropertyObject* config = nullptr) override
    {
        OPENDAQ_PARAM_NOT_NULL(id);
        OPENDAQ_PARAM_NOT_NULL(functionBlock);
        
        DictPtr<IString, IComponentType> types;
        ErrCode errCode = wrapHandlerReturn(this, &Module::onGetAvailableFunctionBlockTypes, types);
        OPENDAQ_RETURN_IF_FAILED_EXCEPT(errCode, OPENDAQ_ERR_NOTIMPLEMENTED);

        ComponentTypePtr type;
        if (types.assigned())
            type = types.getOrDefault(id);

        FunctionBlockPtr block;
        errCode = wrapHandlerReturn(this, &Module::onCreateFunctionBlock, block, id, parent, localId, mergeConfig(config, type));
        OPENDAQ_RETURN_IF_FAILED(errCode);

        if (const auto& componentPrivate = block.asPtrOrNull<IComponentPrivate>(true); componentPrivate.assigned())
            componentPrivate.setComponentConfig(config);

        *functionBlock = block.detach();
        return errCode;
    }

    /*!
     * @brief Returns a dictionary of known and available server types this module can create.
     * @param[out] serverTypes The dictionary of known server types information.
     */
    ErrCode INTERFACE_FUNC getAvailableServerTypes(IDict** serverTypes) override
    {
        OPENDAQ_PARAM_NOT_NULL(serverTypes);

        DictPtr<IString, IServerType> types;
        ErrCode errCode = wrapHandlerReturn(this, &Module::onGetAvailableServerTypes, types);
        OPENDAQ_RETURN_IF_FAILED(errCode);

        for (const auto& type : types)
        {
            auto componentTypePrivate = type.second.asPtr<IComponentTypePrivate>();
            componentTypePrivate->setModuleInfo(this->moduleInfo);
        }

        *serverTypes = types.detach();
        return errCode;
    }


    /*!
     * @brief Creates and returns a server with the specified serverType.
     * @param serverTypeId The id of the server to create. Ids can be retrieved by calling `getAvailableServerTypes()`.
     * @param config Server configuration. In case of a null value, implementation should use default configuration.
     * @param rootDevice Root device.
     * @param[out] server The created server.
     */
    ErrCode INTERFACE_FUNC createServer(daq::IServer** server, IString* serverTypeId, daq::IDevice* rootDevice, IPropertyObject* config) override
    {
        OPENDAQ_PARAM_NOT_NULL(serverTypeId);
        OPENDAQ_PARAM_NOT_NULL(server);

        DictPtr<IString, IComponentType> types;
        ErrCode errCode = wrapHandlerReturn(this, &Module::onGetAvailableServerTypes, types);
        OPENDAQ_RETURN_IF_FAILED_EXCEPT(errCode, OPENDAQ_ERR_NOTIMPLEMENTED);

        ComponentTypePtr type;
        if (types.assigned())
            type = types.getOrDefault(serverTypeId);

        ServerPtr serverInstance;
        errCode = wrapHandlerReturn(this, &Module::onCreateServer, serverInstance, serverTypeId, mergeConfig(config, type), rootDevice);
        OPENDAQ_RETURN_IF_FAILED(errCode);

        *server = serverInstance.detach();
        return errCode;
    }

    /*!
     * @brief Creates and returns a streaming object using the specified connection string and config object.
     * Only valid for a streaming type with no supported authentication method - use `createStreaming2`
     * for one that has at least one.
     * @param connectionString Typically a connection string usually has a well known prefix, such as `daq.lt//`.
     * @param config A config object that contains parameters used to configure a streaming connection.
     * In case of a null value, implementation should use default configuration.
     * @param[out] streaming The created streaming object.
     * @retval OPENDAQ_ERR_INVALIDPARAMETER when no streaming type of the module matches the prefix of the connection string.
     */
    ErrCode INTERFACE_FUNC createStreaming(IStreaming** streaming, IString* connectionString, IPropertyObject* config = nullptr) override
    {
        OPENDAQ_PARAM_NOT_NULL(streaming);
        OPENDAQ_PARAM_NOT_NULL(connectionString);

        DictPtr<IString, IStreamingType> types;
        ErrCode errCode = wrapHandlerReturn(this, &Module::onGetAvailableStreamingTypes, types);
        OPENDAQ_RETURN_IF_FAILED_EXCEPT(errCode, OPENDAQ_ERR_NOTIMPLEMENTED);

        ConnectionParamsPtr params;
        errCode = wrapHandlerReturn(this, &Module::createConnectionParams<IStreamingType>, params, connectionString, config, types);
        OPENDAQ_RETURN_IF_FAILED(errCode);

        return createStreaming2(streaming, params);
    }

    /*!
     * @brief Creates a streaming object that connects to the streaming the connection parameters describe.
     * @param[out] streaming The created streaming
     * @param params The connection parameters
     * @retval OPENDAQ_ERR_INVALIDPARAMETER when the parameters don't fit a streaming type of the module.
     */
    ErrCode INTERFACE_FUNC createStreaming2(IStreaming** streaming, IConnectionParams* params) override
    {
        OPENDAQ_PARAM_NOT_NULL(streaming);
        OPENDAQ_PARAM_NOT_NULL(params);

        const auto paramsPtr = ConnectionParamsPtr::Borrow(params);

        DictPtr<IString, IStreamingType> types;
        ErrCode errCode = wrapHandlerReturn(this, &Module::onGetAvailableStreamingTypes, types);
        OPENDAQ_RETURN_IF_FAILED_EXCEPT(errCode, OPENDAQ_ERR_NOTIMPLEMENTED);

        ComponentTypePtr streamingType;
        errCode = wrapHandlerReturn(this, &Module::checkConnectionParams<IStreamingType>, streamingType, paramsPtr, types);
        OPENDAQ_RETURN_IF_FAILED(errCode);

        ConnectionParamsPtr mergedParams;
        errCode = wrapHandlerReturn(this, &Module::mergeConnectionParamsConfig, mergedParams, paramsPtr, streamingType);
        OPENDAQ_RETURN_IF_FAILED(errCode);

        StreamingPtr createdStreaming;
        errCode = wrapHandlerReturn(this, &Module::onCreateStreaming2, createdStreaming, mergedParams);
        OPENDAQ_RETURN_IF_FAILED(errCode);

        *streaming = createdStreaming.detach();
        return errCode;
    }

    ErrCode INTERFACE_FUNC completeServerCapability(Bool* succeeded, IServerCapability* source, IServerCapabilityConfig* target) override
    {
        OPENDAQ_PARAM_NOT_NULL(target);
        OPENDAQ_PARAM_NOT_NULL(source);

        *succeeded = false;
        ErrCode errCode = wrapHandlerReturn(this, &Module::onCompleteServerCapability, *succeeded, source, target);
        OPENDAQ_RETURN_IF_FAILED(errCode);

        return errCode;
    }

    ErrCode INTERFACE_FUNC getAvailableStreamingTypes(IDict** streamingTypes) override
    {
        OPENDAQ_PARAM_NOT_NULL(streamingTypes);

        DictPtr<IString, IStreamingType> types;
        ErrCode errCode = wrapHandlerReturn(this, &Module::onGetAvailableStreamingTypes, types);
        OPENDAQ_RETURN_IF_FAILED(errCode);

        for (const auto& type : types)
        {
            auto componentTypePrivate = type.second.asPtr<IComponentTypePrivate>();
            componentTypePrivate->setModuleInfo(this->moduleInfo);
        }

        *streamingTypes = types.detach();
        return errCode;
    }

    // Helpers

    /*!
     * @brief Retrieves information about known devices.
     * The implementation can start discovery in background and only return the results in this function.
     * @returns The list of known devices information.
     */
    virtual ListPtr<IDeviceInfo> onGetAvailableDevices()
    {
        return List<IDeviceInfo>();
    }

    /*!
     * @brief Retrieves a dictionary of known and available device types this module can create.
     * @returns A dictionary of known device types information.
     */
    virtual DictPtr<IString, IDeviceType> onGetAvailableDeviceTypes()
    {
        return Dict<IString, IDeviceType>();
    }

    /*!
     * @brief Creates a device object that can communicate with the device described in the specified connection string.
     * The device object is not automatically added as a sub-device of the caller, but only returned by reference.
     * @param connectionString Describes the connection info of the device to connect to.
     * @param parent The parent component/device to which the device attaches.
     * @param config A configuration object that contains parameters used to configure a device in the form of key-value pairs.
     * @returns The device object created to communicate with and control the device.
     */
    virtual DevicePtr onCreateDevice(const StringPtr& connectionString, const ComponentPtr& parent, const PropertyObjectPtr& config)
    {
        return nullptr;
    }

    /*!
     * @brief Creates a device object that connects to the device the connection parameters describe.
     * @param parent The parent component of the device
     * @param params The connection parameters, with the type config merged into the type's defaults
     * @returns The created device
     *
     * Calls `onCreateDevice` unless overridden.
     * Throws NotSupportedException when the parameters carry login parameters.
     * Throws NotSupportedException when they carry a transport option and the config has no TransportOption property.
     */
    virtual DevicePtr onCreateDevice2(const ComponentPtr& parent, const ConnectionParamsPtr& params)
    {
        checkLegacyConnectionParams(params);
        return onCreateDevice(params.getConnectionString(), parent, params.getConfig());
    }

    /*!
     * @brief Returns the canonical form of `connectionString` - the module's own connection-string prefix
     * trimmed off, and every connection parameter (port, path, etc.) made explicit, even ones the original
     * string left unspecified and the module fell back to a default for. Meant to be used as a stable
     * identifier for caching authentication credentials against a specific connection within a credential
     * provider - two connection strings that differ only in how much they left implicit still resolve
     * to the exact same canonical string, and so the same cache entry.
     * @param connectionString The connection string to canonicalize.
     * @returns The canonical connection string. The base implementation performs no canonicalization at
     * all - it returns `connectionString` unchanged - so a module that doesn't yet support authentication
     * (and so has no need for a caching identifier) doesn't need to override this.
     */
    virtual StringPtr onGetCanonicalConnectionString(const StringPtr& connectionString)
    {
        return connectionString;
    }

    /*!
     * @brief Retrieves a dictionary of known and available function blocks this module can create.
     * @returns A dictionary of known function blocks information.
     */
    virtual DictPtr<IString, IFunctionBlockType> onGetAvailableFunctionBlockTypes()
    {
        return Dict<IString, IFunctionBlockType>();
    }

    /*!
     * @brief Creates and returns a function block with the specified id.
     * The function block is not automatically added to the FB list of the caller.
     * @param id The id of the function block to create. Ids can be retrieved by calling `getAvailableFunctionBlockTypes()`.
     * @param parent The parent component/folder/device to which the device attaches.
     * @returns The created function block.
     */
    virtual FunctionBlockPtr onCreateFunctionBlock(const StringPtr& id, const ComponentPtr& parent, const StringPtr& localId, const PropertyObjectPtr& config)
    {
        DAQ_THROW_EXCEPTION(NotFoundException);
    }

    /*!
     * @brief Retrieves a dictionary of known and available server types this module can create.
     * @returns The dictionary of known server types information.
     */
    virtual DictPtr<IString, IServerType> onGetAvailableServerTypes()
    {
        return Dict<IString, IServerType>();
    }

    virtual DictPtr<IString, IStreamingType> onGetAvailableStreamingTypes()
    {
        return Dict<IString, IStreamingType>();
    }

    virtual ServerPtr onCreateServer(const StringPtr& serverType, const PropertyObjectPtr& serverConfig, const DevicePtr& rootDevice)
    {
        return nullptr;
    }

    /*!
     * @brief Creates and returns a streaming object using the specified connection string and config object.
     * @param connectionString Typically a connection string usually has a well known prefix, such as `daq.lt//`.
     * @param config A config object that contains parameters used to configure a streaming connection.
     * @returns The created streaming object.
     */
    virtual StreamingPtr onCreateStreaming(const StringPtr& connectionString, const PropertyObjectPtr& config)
    {
        return nullptr;
    }

    /*!
     * @brief Creates a streaming object that connects to the streaming the connection parameters describe.
     * @param params The connection parameters, with the type config merged into the type's defaults
     * @returns The created streaming
     *
     * Calls `onCreateStreaming` unless overridden.
     * Throws NotSupportedException when the parameters carry login parameters.
     * Throws NotSupportedException when they carry a transport option and the config has no TransportOption property.
     */
    virtual StreamingPtr onCreateStreaming2(const ConnectionParamsPtr& params)
    {
        checkLegacyConnectionParams(params);
        return onCreateStreaming(params.getConnectionString(), params.getConfig());
    }

    virtual Bool onCompleteServerCapability(const ServerCapabilityPtr& source, const ServerCapabilityConfigPtr& target)
    {
        return false;
    }

    virtual ErrCode INTERFACE_FUNC loadLicense(Bool* succeded, IDict* licenseConfig) override
    {
        OPENDAQ_PARAM_NOT_NULL(succeded);
        OPENDAQ_PARAM_NOT_NULL(licenseConfig);

        Bool loadedLicense;
        ErrCode errCode = wrapHandlerReturn(this, &Module::onLoadLicense, loadedLicense, licenseConfig);
        OPENDAQ_RETURN_IF_FAILED(errCode);

        *succeded = loadedLicense;
        return errCode;
    }

    virtual Bool onLoadLicense(IDict* licenseConfig)
    {
        return true;
    }

    virtual ErrCode INTERFACE_FUNC getLicenseConfig(IDict** licenseConfig) override
    {
        OPENDAQ_PARAM_NOT_NULL(licenseConfig);

        DictPtr<IString, IString> licenseConfigLocal;
        ErrCode errCode = wrapHandlerReturn(this, &Module::onGetLicenseConfig, licenseConfigLocal);
        OPENDAQ_RETURN_IF_FAILED(errCode);

        *licenseConfig = licenseConfigLocal.detach();
        return errCode;
    }

    virtual DictPtr<IString, IString> onGetLicenseConfig()
    {
        return nullptr;
    }

    virtual ErrCode INTERFACE_FUNC licenseLoaded(Bool* valid) override
    {
        OPENDAQ_PARAM_NOT_NULL(valid);

        Bool validLocal;
        ErrCode errCode = wrapHandlerReturn(this, &Module::onLicenseLoaded, validLocal);
        OPENDAQ_RETURN_IF_FAILED(errCode);

        *valid = validLocal;
        return errCode;
    }

    virtual Bool onLicenseLoaded()
    {
        return true;
    }

protected:
    ModuleInfoPtr moduleInfo;

    ContextPtr context;

    LoggerPtr logger;
    LoggerComponentPtr loggerComponent;

    Module(StringPtr name, VersionInfoPtr version, ContextPtr context, StringPtr id = nullptr)
        : moduleInfo(ModuleInfo(version, name, id))
        , context(std::move(context))
        , logger(this->context.getLogger())
        , loggerComponent(
              this->logger.assigned()
                  ? this->logger.getOrAddComponent(this->moduleInfo.getName().assigned() ? this->moduleInfo.getName() : "UnknownModule")
                  : throw ArgumentNullException("Logger must not be null"))
    {
    }

    template <typename PopulatePropertiesFunc, typename DiscoveredDeviceT>
    static DeviceInfoPtr populateDiscoveredDeviceInfo(PopulatePropertiesFunc populateProperties,
                                                      const DiscoveredDeviceT& discoveredDevice,
                                                      const ServerCapabilityPtr& cap,
                                                      const DeviceTypePtr& deviceType)
    {
        PropertyObjectPtr deviceInfo = DeviceInfo("");
        populateProperties(deviceInfo, discoveredDevice, ConnectedClientInfo());

        deviceInfo.asPtr<IDeviceInfoInternal>().addServerCapability(cap);
        deviceInfo.asPtr<IPropertyObjectProtected>().setProtectedPropertyValue("connectionString", cap.getConnectionString());
        deviceInfo.asPtr<IDeviceInfoConfig>().setDeviceType(deviceType);

        return deviceInfo;
    }

private:
    template <typename ComponentTypeT>
    ComponentTypePtr checkConnectionParams(const ConnectionParamsPtr& params, const DictPtr<IString, ComponentTypeT>& types) const
    {
        const ComponentTypePtr type = params.getComponentType();
        const StringPtr typeId = type.getId();
        if (!type.supportsInterface<ComponentTypeT>())
        {
            const auto kind = (std::is_same_v<ComponentTypeT, IDeviceType>) ? "device" : "streaming";
            DAQ_THROW_EXCEPTION(InvalidParameterException, R"(The type "{}" is not a {} type)", typeId, kind);
        }

        if (!types.assigned() || !types.hasKey(typeId))
        {
            DAQ_THROW_EXCEPTION(InvalidParameterException, R"(The module has no type "{}")", typeId);
        }

        const auto moduleType = types.get(typeId);
        const StringPtr prefix = getPrefixFromConnectionString(params.getConnectionString());
        if (prefix != moduleType.getConnectionStringPrefix())
        {
            DAQ_THROW_EXCEPTION(InvalidParameterException,
                                R"(Prefix "{}" differs from the prefix "{}" of the type "{}")",
                                prefix,
                                moduleType.getConnectionStringPrefix(),
                                typeId);
        }

        const TransportOptionPtr transportOption = params.getTransportOption();
        if (transportOption.assigned() && !moduleType.getAvailableTransportOptions().hasKey(transportOption.getId()))
        {
            DAQ_THROW_EXCEPTION(
                InvalidParameterException, R"(The type "{}" has no transport option "{}")", typeId, transportOption.getId());
        }

        const LoginParametersPtr loginParameters = params.getLoginParameters();
        if (loginParameters.assigned())
        {
            const StringPtr methodId = loginParameters.getAuthenticationMethod().getId();
            const AuthenticationConfigPtr authenticationConfig = moduleType.createAuthenticationConfig();
            if (!authenticationConfig.assigned() || !authenticationConfig.getAvailableAuthenticationMethods().hasKey(methodId))
            {
                DAQ_THROW_EXCEPTION(InvalidParameterException, R"(The type "{}" has no authentication method "{}")", typeId, methodId);
            }
        }

        return moduleType;
    }

    StringPtr getPrefixFromConnectionString(const StringPtr& connectionString) const
    {
        try
        {
            std::string str = connectionString;
            return str.substr(0, str.find("://"));
        }
        catch(...)
        {
            LOG_W("Connection string has no prefix denoted by the \"://\" delimiter")
        }

        return "";
    }

    static void populateDefaultConfig(const PropertyObjectPtr& defaultObj, const PropertyObjectPtr& userInput)
    {
        for (const auto& prop : defaultObj.getAllProperties())
            {
                const auto propName = prop.getName();

                if (userInput.hasProperty(propName))
                {
                    const auto userProp = userInput.getProperty(propName);
                    const auto defaultProp = defaultObj.getProperty(propName);

                    if (userProp.getValueType() != defaultProp.getValueType())
                        continue;

                    if (userProp.getValueType() == ctObject)
                        populateDefaultConfig(defaultProp.getValue(), userProp.getValue());
                    else
                        defaultObj.setPropertyValue(propName, userProp.getValue());
                }
            }
    }

    PropertyObjectPtr mergeConfig(const PropertyObjectPtr& userConfig, const ComponentTypePtr& type) const
    {
        PropertyObjectPtr configIn = userConfig.assigned() ? userConfig : PropertyObject();
        PropertyObjectPtr configOut;

        try
        {
            auto errorGuard = DAQ_ERROR_GUARD();
            configOut = type.assigned() ? type.createDefaultConfig() : PropertyObject();
            populateDefaultConfig(configOut, configIn);
        }
        catch (const DaqException& e)
        {
            LOG_W("Failed to merge configuration: {}", e.what())
            return configIn;
        }
        catch (const std::exception& e)
        {
            LOG_W("Failed to merge configuration: {}", e.what())
            return configIn;
        }

        return configOut;
    }

    static void checkLegacyConnectionParams(const ConnectionParamsPtr& params)
    {
        if (params.getLoginParameters().assigned())
        {
            DAQ_THROW_EXCEPTION(NotSupportedException, "The module does not support login parameters");
        }
        if (params.getTransportOption().assigned() && !transport_selection::HasTransportOptionProperty(params.getConfig()))
        {
            DAQ_THROW_EXCEPTION(NotSupportedException, "The module does not support transport options");
        }
    }

    template <typename ComponentTypeT>
    ConnectionParamsPtr createConnectionParams(const StringPtr& connectionString,
                                               const PropertyObjectPtr& config,
                                               const DictPtr<IString, ComponentTypeT>& types) const
    {
        const StringPtr prefix = getPrefixFromConnectionString(connectionString);
        ComponentTypePtr type;
        if (types.assigned() && prefix.getLength() != 0)
        {
            for (const auto& [_, candidate] : types)
            {
                if (candidate.getConnectionStringPrefix() == prefix)
                {
                    type = candidate;
                    break;
                }
            }
        }

        if (!type.assigned())
        {
            DAQ_THROW_EXCEPTION(InvalidParameterException, R"(No type matches the connection string "{}")", connectionString);
        }

        return ConnectionParamsBuilder().setComponentType(type).setConnectionString(connectionString).setConfig(config).build();
    }

    ConnectionParamsPtr mergeConnectionParamsConfig(const ConnectionParamsPtr& params, const ComponentTypePtr& type) const
    {
        return ConnectionParamsBuilder()
            .setComponentType(type)
            .setConnectionString(params.getConnectionString())
            .setConfig(mergeConfig(params.getConfig(), type))
            .setTransportOption(params.getTransportOption())
            .setLoginParameters(params.getLoginParameters())
            .build();
    }
};

END_NAMESPACE_OPENDAQ
