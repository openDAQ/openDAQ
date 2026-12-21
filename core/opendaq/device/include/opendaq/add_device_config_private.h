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
    /*!
     * @brief Creates a config bound by type ID to the given types, with the values of this config.
     * @param deviceTypes The available Device types, keyed by ID
     * @param streamingTypes The available Streaming types, keyed by ID
     * @param[out] bound The bound config
     * @retval OPENDAQ_ERR_NOTFOUND when the Device type is not among the given types.
     * @retval OPENDAQ_ERR_INVALIDVALUE when the values of this config don't fit the given types.
     *
     * The bound config is created from the default configs of the given types, and takes the values set in this config.
     * - `ConnectionString` and the supplied credentials are not kept.
     * - The transport config lists all of the type's options at the type's ports.
     * - Only the selected Streaming type is listed, and none for `Auto`. `None` is selected when it is not among the given types.
     * - `Inherit` lists the Streaming type linked to the Device type. Without one, `Auto` is selected.
     * - The deprecated `Username` and `Password` of a type config are reset when its authentication config has the `UserNamePassword`
     *   method, which supplies the credential instead. Other types keep them, as their modules read the credential from the type config.
     */
    virtual ErrCode INTERFACE_FUNC bind(IDict* deviceTypes, IDict* streamingTypes, IAddDeviceConfig** bound) = 0;

    /*!
     * @brief Sets the config's `ConnectionString` and the config's values from a connection string.
     * @param connectionString The connection string
     * @retval OPENDAQ_ERR_INVALIDPARAMETER when the connection string can't be parsed, has another prefix than the Device type, is empty or
     * is only a prefix. The config is then unchanged.
     *
     * `ConnectionString` is set to the connection string without its options.
     * A `daq://` address is accepted with any Device type.
     *
     * Each option sets the type config property of the same name. Options without such a property are ignored.
     * A `Username` option also replaces the supplied credential, as `applyLegacyCredentials` does.
     *
     * `PrimaryAddressType` and the transport config are not changed.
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
