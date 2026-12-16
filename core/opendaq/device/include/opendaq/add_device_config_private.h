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
#include <coretypes/serialized_object.h>
#include <opendaq/add_device_config.h>

BEGIN_NAMESPACE_OPENDAQ

/*#
 * [interfaceSmartPtr(IAddDeviceConfig, AddDeviceConfigPtr, "<opendaq/add_device_config_ptr.h>")]
 */

/*!
 * @ingroup opendaq_add_device_config
 * @addtogroup opendaq_add_device_config_private Add device config private
 * @{
 */

/*!
 * @brief Provides access to private methods of the add device config.
 */
DECLARE_OPENDAQ_INTERFACE(IAddDeviceConfigPrivate, IBaseObject)
{
    // [templateType(deviceTypes, IString, IDeviceType)]
    // [templateType(streamingTypes, IString, IStreamingType)]
    // [templateType(capabilities, IServerCapability)]
    /*!
     * @brief Creates a config bound by type ID to the given types, with the values of this config.
     * @param deviceTypes The available Device types, keyed by ID
     * @param streamingTypes The available Streaming types, keyed by ID
     * @param capabilities The server capabilities of the device
     * @param[out] bound The bound config
     * @retval OPENDAQ_ERR_NOTFOUND when the Device type is not among the given types.
     * @retval OPENDAQ_ERR_INVALIDVALUE when the values of this config don't fit the given types.
     *
     * The bound config is created from the default configs of the given types and the capabilities, with the values of this config applied.
     * The transport config lists its options with the capabilities and the port of this config's `ConnectionString`.
     * The port of `ConnectionString` selects the option that the capability advertises at it, unless the option or the port is explicit.
     * Unset values take the current defaults of the given types.
     * A Mirrored Device type lists only the selected Streaming type.
     * It selects `None` when the selected Streaming type is not among the given types.
     * With capabilities, a selected Streaming type that no capability advertises counts as not given.
     * The supplied credentials of the authentication configs are not kept.
     * The deprecated `Username` and `Password` of a type config are reset to their defaults when its authentication config
     * has the `UserNamePassword` method, as the credential of such a type is supplied through the authentication config.
     * A type without that method keeps them: its module has no authentication config to get the credential from, so it
     * still reads them from the type config.
     */
    virtual ErrCode INTERFACE_FUNC bind(IDict* deviceTypes, IDict* streamingTypes, IList* capabilities, IAddDeviceConfig** bound) = 0;

    /*!
     * @brief Marks the config of an add that a remote client makes.
     * @param remote True for an add triggered by a remote client
     *
     * The credential provider is asked for the credentials of such an add only when it supports a remote add (see
     * `ICredentialProvider::getRemoteAddSupported`). The mark is never serialized; a clone keeps it, a bound config doesn't.
     */
    virtual ErrCode INTERFACE_FUNC setRemote(Bool remote) = 0;

    /*!
     * @brief Gets whether the config is of an add that a remote client makes.
     * @param[out] remote True for an add triggered by a remote client; false by default
     */
    virtual ErrCode INTERFACE_FUNC getRemote(Bool* remote) = 0;

    /*!
     * @brief Sets the config's `ConnectionString` and the config's values from a connection string.
     * @param connectionString The connection string
     * @retval OPENDAQ_ERR_INVALIDPARAMETER when the connection string can't be parsed, has another prefix than the Device type, is empty or
     * is only a prefix.
     *
     * A `daq://` address is accepted with any Device type.
     * A connection string rejected with this error leaves the config unchanged.
     * `ConnectionString` is set to the connection string without its options.
     *
     * Each connection string option that the type config has sets that property.
     * Other options are ignored.
     * A `Username` option then supplies the type config's credential as `applyLegacyCredentials` does.
     * Without one, the supplied credential is kept.
     *
     * `PrimaryAddressType` and the transport config are kept.
     */
    virtual ErrCode INTERFACE_FUNC setConnectionString(IString* connectionString) = 0;
};

/*!@}*/

//[factory(Hide)]
OPENDAQ_DECLARE_CLASS_FACTORY_WITH_INTERFACE(
    LIBRARY_FACTORY, BoundAddDeviceConfig, IAddDeviceConfig,
    ISerializedObject*, saved,
    IDict*, deviceTypes,
    IDict*, streamingTypes,
    Bool, scanOnAdd
)

END_NAMESPACE_OPENDAQ
