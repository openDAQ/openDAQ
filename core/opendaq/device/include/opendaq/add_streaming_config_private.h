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
#include <opendaq/add_streaming_config.h>

BEGIN_NAMESPACE_OPENDAQ

/*#
 * [interfaceSmartPtr(IAddStreamingConfig, AddStreamingConfigPtr, "<opendaq/add_streaming_config_ptr.h>")]
 */

/*!
 * @ingroup opendaq_add_device_config
 * @addtogroup opendaq_add_streaming_config_private Add streaming config private
 * @{
 */

/*!
 * @brief Provides access to private methods of the add streaming config.
 */
DECLARE_OPENDAQ_INTERFACE(IAddStreamingConfigPrivate, IBaseObject)
{
    // [templateType(streamingTypes, IString, IStreamingType)]
    // [templateType(capabilities, IServerCapability)]
    /*!
     * @brief Creates a config bound by type ID to the given types, with the values of this config.
     * @param streamingTypes The available Streaming types, keyed by ID
     * @param capabilities The server capabilities of the device
     * @param[out] bound The bound config
     * @retval OPENDAQ_ERR_NOTFOUND when the Streaming type is not among the given types.
     *
     * The bound config is created from the default configs of the given type and the capabilities, with the values of this config applied.
     * The transport config lists its options with the capabilities and the port of this config's `ConnectionString`.
     * The port of `ConnectionString` selects the option that the capability advertises at it, unless the option or the port is explicit.
     * Unset values take the current defaults of the given type.
     * The supplied credential of the authentication config is not kept.
     * The deprecated `Username` and `Password` of the type config are reset to their defaults when the authentication config
     * has the `UserNamePassword` method, as the credential of such a type is supplied through the authentication config.
     * A type without that method keeps them: its module has no authentication config to get the credential from, so it
     * still reads them from the type config.
     */
    virtual ErrCode INTERFACE_FUNC bind(IDict* streamingTypes, IList* capabilities, IAddStreamingConfig** bound) = 0;

    /*!
     * @brief Sets the config's `ConnectionString` and the config's values from a connection string.
     * @param connectionString The connection string
     * @retval OPENDAQ_ERR_INVALIDPARAMETER when the connection string can't be parsed, has another prefix than the Streaming type, is empty
     * or is only a prefix.
     *
     * The rules are those of `IAddDeviceConfigPrivate::setConnectionString`, with the Streaming type's prefix and without
     * `PrimaryAddressType`.
     */
    virtual ErrCode INTERFACE_FUNC setConnectionString(IString* connectionString) = 0;
};

/*!@}*/

END_NAMESPACE_OPENDAQ
