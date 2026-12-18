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
#include <coreobjects/property_object.h>
#include <coretypes/dictobject.h>
#include <opendaq/add_streaming_config.h>

BEGIN_NAMESPACE_OPENDAQ

/*!
 * @ingroup opendaq_add_device_config
 * @{
 */

/*!
 * @brief The topology of streaming connections to nested devices.
 *
 * MinHops connects each device with a streaming connection of its own.
 * MinConnections streams all nested devices through the added device's connection.
 * The topology is a preference: a device that can't stream as it prefers falls back to the other topology.
 */
enum class StreamingTopology : EnumType
{
    MinHops = 0,
    MinConnections
};

/*!
 * @brief What nested devices reuse of the selected streaming config.
 *
 * A nested device connects the selected Streaming type with the default config of that type and the reused parts.
 * With `Settings`, a nested device that does not offer the transport option connects over its own.
 * With `SettingsAndAuthentication` the transport option is required, so credentials are sent over no other option.
 * The connection string and the port of the transport config are never reused.
 * The deprecated `Port` of the type config is a type config value and is reused.
 */
enum class NestedStreamingReuse : EnumType
{
    Defaults = 0,              ///< Nothing
    Settings,                  ///< The type config values and the transport option
    SettingsAndAuthentication  ///< The settings, the authentication method and the credentials
};

/*#
 * [templated(defaultAliasName: AddStreamingOptionsPtr)]
 * [interfaceSmartPtr(IAddStreamingOptions, GenericAddStreamingOptionsPtr)]
 * [interfaceLibrary(IPropertyObject, "coreobjects")]
 * [interfaceSmartPtr(IPropertyObject, GenericPropertyObjectPtr, "<coreobjects/property_object_ptr.h>")]
 */

/*!
 * @brief The streaming options of an add device config.
 *
 * Lists one streaming config per offered Streaming type as a child object named by the Streaming type ID.
 * The configs are created with the options and never removed or replaced.
 * A Streaming type with a reserved ID can't be listed (see `isStreamingTypeIdReserved`).
 *
 * The `StreamingType` selection holds `None`, `Auto`, `Inherit` and the IDs of the listed Streaming types:
 * - `Inherit` is offered only if a listed Streaming type is linked to the Device type, and is then the default. It connects the
 *   linked Streaming type with the type config, transport option, authentication and credentials of the device. If that fails,
 *   the other advertised Streaming types are tried with their default configs.
 * - `Auto` is the default otherwise, and tries the advertised Streaming types with their default configs.
 * - `None` adds the device without streaming. `getStreamingType` then returns null.
 * - An ID connects with that Streaming type and its config.
 *
 * Nested devices:
 * - `NestedStreamingReuse` selects what nested devices reuse of the selected or inherited config.
 * - `NestedStreamingFallback` selects whether nested devices may connect another Streaming type than the selected one.
 * - Both are left out when the device that runs the add does not support them. Their getters then return the values it enforces.
 *
 * Only the selected config is visible, and none while `Auto` or `Inherit` is selected.
 * `StreamingTopology` is visible unless `None` is selected.
 * `NestedStreamingReuse` and `NestedStreamingFallback` are visible only while a Streaming type or `Inherit` is selected.
 * A Streaming type with a reserved ID can't be listed (see `isStreamingTypeIdReserved`).
 *
 * The `StreamingType` selection holds `None`, `Auto` and the IDs of the listed Streaming types:
 * - `Auto` is the default, and chooses the Streaming type at connection time.
 * - `None` adds the device without streaming. `getStreamingType` then returns null.
 * - An ID connects with that Streaming type and its config.
 *
 * Only the selected config is visible. `StreamingTopology` is visible unless `None` is selected.
 */
DECLARE_OPENDAQ_INTERFACE(IAddStreamingOptions, IPropertyObject)
{
    // [templateType(configs, IString, IAddStreamingConfig)]
    /*!
     * @brief Gets the listed streaming configs.
     * @param[out] configs The streaming configs keyed by Streaming type ID
     *
     * `None`, `Auto` and `Inherit` are not included.
     * A Streaming type offered without a config maps to null.
     * The configs are ignored while `Auto` or `Inherit` is selected.
     */
    virtual ErrCode INTERFACE_FUNC getAvailableStreamingConfigs(IDict** configs) = 0;

    /*!
     * @brief Gets the ID of the selected Streaming type.
     * @param[out] typeId The Streaming type ID, `Auto`, `Inherit`, or null when none is selected
     */
    virtual ErrCode INTERFACE_FUNC getStreamingType(IString** typeId) = 0;

    /*!
     * @brief Selects the streaming config listed under a Streaming type ID.
     * @param typeId The Streaming type ID
     * @retval OPENDAQ_ERR_NOTFOUND when the ID is not offered.
     *
     * Null, an empty ID or `None` selects none.
     * The newly selected config becomes visible, while others are hidden.
     */
    virtual ErrCode INTERFACE_FUNC setStreamingType(IString* typeId) = 0;

    /*!
     * @brief Gets the selected streaming config.
     * @param[out] config The streaming config, or null when none, `Auto` or `Inherit` is selected or the selection has no config
     */
    virtual ErrCode INTERFACE_FUNC getStreamingConfig(IAddStreamingConfig** config) = 0;

    /*!
     * @brief Gets the streaming topology.
     * @param[out] topology The streaming topology
     *
     * MinConnections by default.
     */
    virtual ErrCode INTERFACE_FUNC getStreamingTopology(StreamingTopology* topology) = 0;

    /*!
     * @brief Sets the streaming topology.
     * @param topology The streaming topology
     * @retval OPENDAQ_ERR_NOT_SUPPORTED when the device that runs the add does not support the value.
     */
    virtual ErrCode INTERFACE_FUNC setStreamingTopology(StreamingTopology topology) = 0;

    /*!
     * @brief Gets what nested devices reuse of the selected streaming config.
     * @param[out] reuse The reused parts
     *
     * Settings by default.
     */
    virtual ErrCode INTERFACE_FUNC getNestedStreamingReuse(NestedStreamingReuse* reuse) = 0;

    /*!
     * @brief Sets what nested devices reuse of the selected streaming config.
     * @param reuse The reused parts
     * @retval OPENDAQ_ERR_NOT_SUPPORTED when the device that runs the add does not support the value.
     *
     * SettingsAndAuthentication sends the credentials to every nested device that connects the selected Streaming type.
     * The setting has no effect while `None` or `Auto` is selected.
     */
    virtual ErrCode INTERFACE_FUNC setNestedStreamingReuse(NestedStreamingReuse reuse) = 0;

    /*!
     * @brief Gets whether nested devices may connect another Streaming type than the selected one.
     * @param[out] fallback True if nested devices may connect another Streaming type
     *
     * True by default.
     */
    virtual ErrCode INTERFACE_FUNC getNestedStreamingFallback(Bool* fallback) = 0;

    /*!
     * @brief Sets whether nested devices may connect another Streaming type than the selected one.
     * @param fallback True to let nested devices connect another Streaming type
     * @retval OPENDAQ_ERR_NOT_SUPPORTED when the device that runs the add does not support the value.
     *
     * If true, a nested device that does not advertise the selected Streaming type, or can't connect it,
     * tries its other Streaming types with their default configs.
     * If false, such a device gets no streaming connection of its own.
     * The setting has no effect while `None` or `Auto` is selected.
     */
    virtual ErrCode INTERFACE_FUNC setNestedStreamingFallback(Bool fallback) = 0;
};

/*!@}*/

END_NAMESPACE_OPENDAQ
