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
 * Only the selected config is visible.
 * `StreamingTopology` is visible only while `None` is not selected.
 * The `StreamingType` selection holds `None`, `Auto` and `Inherit`, followed by the IDs of the listed Streaming types.
 * `Inherit` is offered only if a listed Streaming type is linked to the Device type. It is then the default.
 * `Inherit` connects the linked Streaming type with the type config, transport option, authentication and credentials of the device.
 * If that fails, the other advertised Streaming types are tried with their default configs.
 * Nested devices connect as with `Auto`.
 * `Auto` is the default otherwise. It tries the advertised Streaming types with their default configs.
 * A device is added without streaming while `None` is selected.
 * No config is visible while `Auto` or `Inherit` is selected.
 * `getStreamingType` returns null instead of `None`.
 * The listed configs are created with the options and never removed or replaced.
 * A Streaming type with a reserved ID can't be listed (see `isStreamingTypeIdReserved`).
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
     */
    virtual ErrCode INTERFACE_FUNC setStreamingTopology(StreamingTopology topology) = 0;
};

/*!@}*/

END_NAMESPACE_OPENDAQ
