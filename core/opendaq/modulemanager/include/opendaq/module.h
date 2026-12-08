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
#include <opendaq/context.h>
#include <opendaq/device.h>
#include <opendaq/function_block.h>
#include <opendaq/server.h>
#include <opendaq/streaming.h>
#include <coretypes/listobject.h>
#include <coretypes/stringobject.h>
#include <opendaq/server_capability_config.h>
#include <opendaq/module_info.h>
#include <opendaq/authentication_method.h>
#include <opendaq/login_parameters.h>
#include <opendaq/connection_params.h>

BEGIN_NAMESPACE_OPENDAQ

/*#
 * [interfaceLibrary(IPropertyObject, "coreobjects")]
 * [interfaceLibrary(IAuthenticationMethod, "opendaq")]
 * [interfaceSmartPtr(IAuthenticationMethod, AuthenticationMethodPtr, "<opendaq/authentication_method_ptr.h>")]
 * [interfaceLibrary(ILoginParameters, "opendaq")]
 * [interfaceSmartPtr(ILoginParameters, LoginParametersPtr, "<opendaq/login_parameters_ptr.h>")]
 * [interfaceLibrary(IConnectionParams, "opendaq")]
 * [interfaceSmartPtr(IConnectionParams, ConnectionParamsPtr, "<opendaq/connection_params_ptr.h>")]
 */

/*!
 * @ingroup opendaq_modules
 * @addtogroup opendaq_module Module
 * @{
 */

/*!
 *  @brief A module is an object that provides device and function block factories.
 *  The object is usually implemented in an external dynamic link / shared library.
 *  IModuleManager is responsible for loading all modules.
 */
DECLARE_OPENDAQ_INTERFACE(IModule, IBaseObject)
{
    /*!
     * @brief Retrieves the module information.
     * @param[out] info The module information.
     */
    virtual ErrCode INTERFACE_FUNC getModuleInfo(IModuleInfo** info) = 0;

    /*!
     * @brief Returns a list of known devices info.
     * The implementation can start discovery in background and only return the results in this function.
     * @param[out] availableDevices The list of known devices information.
     *
     * The list must not contain devices of Root kind, as they can't be added.
     */
    // [elementType(availableDevices, IDeviceInfo)]
    virtual ErrCode INTERFACE_FUNC getAvailableDevices(IList** availableDevices) = 0;

    /*!
     * @brief Returns a dictionary of known and available device types this module can create.
     * @param[out] deviceTypes The dictionary of known device types.
     */
    // [templateType(deviceTypes, IString, IDeviceType)]
    virtual ErrCode INTERFACE_FUNC getAvailableDeviceTypes(IDict** deviceTypes) = 0;

    /*!
     * @brief Creates a device object that can communicate with the device described in the specified connection string.
     * The device object is not automatically added as a sub-device of the caller, but only returned by reference.
     * Only valid for a device type with no supported authentication method - use `createAuthenticatedDevice` for one
     * that has at least one.
     * @param[out] device The device object created to communicate with and control the device.
     * @param connectionString Describes the connection info of the device to connect to.
     * @param parent The parent component/device to which the device attaches.
     * @param config A configuration object that contains parameters used to configure a device in the form of key-value pairs.
     */
    virtual ErrCode INTERFACE_FUNC createDevice(IDevice** device, IString* connectionString, IComponent* parent, IPropertyObject* config = nullptr) = 0;

    /*!
     * @brief Returns a dictionary of known and available function block types this module can create.
     * @param[out] functionBlockTypes The dictionary of known function block types.
     */
    // [templateType(functionBlockTypes, IString, IFunctionBlockType)]
    virtual ErrCode INTERFACE_FUNC getAvailableFunctionBlockTypes(IDict** functionBlockTypes) = 0;

    /*!
     * @brief Creates and returns a function block with the specified id.
     * The function block is not automatically added to the FB list of the caller.
     * @param id The id of the function block to create. Ids can be retrieved by calling `getAvailableFunctionBlockTypes()`.
     * @param parent The parent component/device to which the device attaches.
     * @param localId The local id of the function block.
     * @param config Function block configuration. In case of a null value, implementation should use default configuration.
     * @param[out] functionBlock The created function block.
     */
    virtual ErrCode INTERFACE_FUNC createFunctionBlock(IFunctionBlock** functionBlock, IString* id, IComponent* parent, IString* localId, IPropertyObject* config = nullptr) = 0;

    /*!
     * @brief Returns a dictionary of known and available servers types that this module can create.
     * @param[out] serverTypes The dictionary of known server types.
     */
    // [templateType(serverTypes, IString, IServerType)]
    virtual ErrCode INTERFACE_FUNC getAvailableServerTypes(IDict** serverTypes) = 0;

    /*!
     * @brief Creates and returns a server with the specified server type.
     * @param serverTypeId The id of the server type to create. ServerType can be retrieved by calling `getAvailableServerTypes()`.
     * @param config Server configuration. In case of a null value, implementation should use default configuration.
     * @param rootDevice Root device.
     * @param[out] server The created server.
     */
    virtual ErrCode INTERFACE_FUNC createServer(IServer** server, IString* serverTypeId, IDevice* rootDevice, IPropertyObject* config = nullptr) = 0;


    /*!
     * @brief Creates and returns a streaming object using the specified connection string and config object.
     * Only valid for a streaming type with no supported authentication method - use `createAuthenticatedStreaming`
     * for one that has at least one.
     * @param connectionString Typically a connection string usually has a well known prefix, such as `daq.lt//`.
     * @param config A config object that contains parameters used to configure a streaming connection.
     * In case of a null value, implementation should use default configuration.
     * @param[out] streaming The created streaming object.
     */
    virtual ErrCode INTERFACE_FUNC createStreaming(IStreaming** streaming, IString* connectionString, IPropertyObject* config = nullptr) = 0;

    virtual ErrCode INTERFACE_FUNC completeServerCapability(Bool* succeeded, IServerCapability* source, IServerCapabilityConfig* target) = 0;

    /*!
     * @brief Returns a dictionary of known and available streaming types that this module (client) can create.
     * @param[out] streamingTypes The dictionary of known streaming types.
     */
    // [templateType(streamingTypes, IString, IStreamingType)]
    virtual ErrCode INTERFACE_FUNC getAvailableStreamingTypes(IDict** streamingTypes) = 0;

    // [templateType(licenseConfig, IString, IString)]
    /*!
    * @brief Used for loading a license, when the module requires one. Licenses can specify the degree to which the module is unlocked to the user
    *        (i.e. which and/or how many concurrent function blocks from this modules are accessible with the license).
    * @param[out] succeeded License was accepted.
    * @param licenseConfig Any information relevant to load the license (i.e. a path to the license file).
    */
    virtual ErrCode INTERFACE_FUNC loadLicense(Bool* succeeded, IDict* licenseConfig) = 0;

    // [templateType(licenseConfig, IString, IString)]
    /*!
     * @brief Used to retrieve the license config template.
     * @param[out] licenseConfig Previously used config.
     */
    virtual ErrCode INTERFACE_FUNC getLicenseConfig(IDict** licenseConfig) = 0;

    /*!
     * @brief Check whether the module license is loaded.
     * @param[out] loaded True, if the module license is loaded.
     *
     * Always return True if no license is required by the module.
     */
    virtual ErrCode INTERFACE_FUNC licenseLoaded(Bool* loaded) = 0;

    /*!
     * @brief Creates a device object that can communicate with the device described in the specified connection
     * string, authenticating the connection with the method and credentials carried by `loginParameters` - already resolved
     * by the module manager (from a supplied credential or a credential provider) before this is called, so the
     * implementation only needs to verify them, never to resolve them itself.
     * The device object is not automatically added as a sub-device of the caller, but only returned by reference.
     * @param[out] device The device object created to communicate with and control the device.
     * @param connectionString Describes the connection info of the device to connect to.
     * @param parent The parent component/device to which the device attaches.
     * @param config A configuration object that contains parameters used to configure a device in the form of
     * key-value pairs - the type config, same as for `createDevice`.
     * @param loginParameters The authentication method and resolved credentials to authenticate the connection with.
     * @retval OPENDAQ_ERR_AUTHENTICATION_FAILED only when the endpoint itself rejected the credentials.
     * @retval OPENDAQ_ERR_NOT_SUPPORTED when the device type has no supported authentication method.
     */
    virtual ErrCode INTERFACE_FUNC createAuthenticatedDevice(IDevice** device,
                                                             IString* connectionString,
                                                             IComponent* parent,
                                                             IPropertyObject* config,
                                                             ILoginParameters* loginParameters) = 0;

    /*!
     * @brief Creates and returns a streaming object using the specified connection string and config object,
     * authenticating the connection with the method and credentials carried by `loginParameters` - already resolved
     * by the module manager (from a supplied credential or a credential provider) before this is called, so
     * the implementation only needs to verify them, never to resolve them itself.
     * @param[out] streaming The created streaming object.
     * @param connectionString Typically a connection string usually has a well known prefix, such as `daq.lt//`.
     * @param config A config object that contains parameters used to configure a streaming connection, same
     * as for `createStreaming`.
     * @param loginParameters The authentication method and resolved credentials to authenticate the connection with.
     * @retval OPENDAQ_ERR_AUTHENTICATION_FAILED only when the endpoint itself rejected the credentials.
     * @retval OPENDAQ_ERR_NOT_SUPPORTED when the streaming type has no supported authentication method.
     */
    virtual ErrCode INTERFACE_FUNC createAuthenticatedStreaming(IStreaming** streaming,
                                                                IString* connectionString,
                                                                IPropertyObject* config,
                                                                ILoginParameters* loginParameters) = 0;

    /*!
     * @brief Returns the canonical form of `connectionString` - the module's own connection-string prefix
     * trimmed off, and every connection parameter (port, path, etc.) made explicit, even ones the original
     * string left unspecified and the module fell back to a default for. Used by the module manager as a
     * stable identifier for caching authentication credentials against a specific connection within a
     * credential provider - two connection strings that differ only in how much they left implicit still
     * resolve to the exact same canonical string, and so the same cache entry.
     * @param connectionString The connection string to canonicalize.
     * @param[out] canonicalConnectionString The canonical connection string. The base implementation performs
     * no canonicalization at all - it returns `connectionString` unchanged - so a module that doesn't yet
     * support authentication (and so has no need for a caching identifier) doesn't need to override it.
     */
    virtual ErrCode INTERFACE_FUNC getCanonicalConnectionString(IString* connectionString, IString** canonicalConnectionString) = 0;

    /*!
     * @brief Creates a device object that connects to the device the connection parameters describe.
     * @param[out] device The created device
     * @param parent The parent component of the device
     * @param params The connection parameters
     *
     * The device is not added as a sub-device of the parent, only returned.
     */
    virtual ErrCode INTERFACE_FUNC createDevice2(IDevice** device, IComponent* parent, IConnectionParams* params) = 0;

    /*!
     * @brief Creates a streaming object that connects to the streaming the connection parameters describe.
     * @param[out] streaming The created streaming
     * @param params The connection parameters
     * @retval OPENDAQ_ERR_INVALIDPARAMETER when no streaming type matches the connection string.
     */
    virtual ErrCode INTERFACE_FUNC createStreaming2(IStreaming** streaming, IConnectionParams* params) = 0;
};
/*!@}*/

END_NAMESPACE_OPENDAQ
