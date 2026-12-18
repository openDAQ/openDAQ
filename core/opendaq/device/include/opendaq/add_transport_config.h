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
#include <opendaq/transport_option.h>

BEGIN_NAMESPACE_OPENDAQ

/*#
 * [templated(defaultAliasName: AddTransportConfigPtr)]
 * [interfaceSmartPtr(IAddTransportConfig, GenericAddTransportConfigPtr)]
 * [interfaceLibrary(IPropertyObject, "coreobjects")]
 * [interfaceSmartPtr(IPropertyObject, GenericPropertyObjectPtr, "<coreobjects/property_object_ptr.h>")]
 * [interfaceSmartPtr(ITransportOption, TransportOptionPtr, "<opendaq/transport_option_ptr.h>")]
 */

/*!
 * @ingroup opendaq_add_device_config
 * @addtogroup opendaq_add_transport_config Add transport config
 * @{
 */

/*!
 * @brief Selects the transport option and the port that a device or a streaming connects over.
 *
 * The `TransportOption` selection reads as the ID of the selected option.
 * `TransportOption` and `Port` are implicit until they are written.
 * An implicit option reads as the first listed option.
 * An implicit port reads as the port of the selected option, so it follows the selection.
 * Writing a port other than -1 makes it explicit, also when it equals the option's port, and makes the shown option explicit too.
 * Selecting another option keeps an explicit port, unless the option has no port.
 * While an option without a port is selected, `Port` is not visible and can't be made explicit.
 * Selecting null or an empty string, or clearing `TransportOption`, makes the option and the port implicit again.
 * Writing -1 or clearing `Port` makes only the port implicit again.
 *
 * `AvailableTransportOptions` holds one object per listed option, named by its ID.
 * The listed options are read-only.
 * A config created for a discovered device lists only the type's options that the device's server capability lists, at its ports.
 * They are listed in the capability's order, so its first option is the default.
 * Without such options, it lists all of the type's options at the type's ports.
 * The first of them is then at the port it would connect at.
 *
 * The option and the port to connect at are resolved when the device or the streaming is added.
 * The server capabilities known at that time are used.
 * A server capability without transport options advertises the type's first option at its port.
 * A server capability is ignored when the connection string has a port that is none of its ports.
 *
 * The option is the first one that applies:
 * - The explicit option.
 * - The option advertised at the port of the connection string.
 * - The first advertised option that the type has.
 * - The type's first option.
 *
 * The port is the first one that applies:
 * - The explicit port.
 * - The port the option is advertised at.
 * - The port saved by the last add with a discovered device, when the connection string has that port.
 * - The port of the connection string, when none of the type's options is advertised and the option is the type's first.
 * - The type's port of the option.
 *
 * Without a discovered device, an option other than the type's first thus connects at the type's port, unless the port is explicit or saved.
 *
 * When connecting to a discovered device, the used option is stored as explicit, and will be used on subsequent loads,
 * even if the device then does not advertise the option.
 * The port is different - the port of the discovered device will be prioritized,
 * but the used port will be saved as fallback in case the device is not visible on load.
 * Selecting an option drops the saved port, and `IDevice::getAddDeviceConfig` returns the config without it.
 * A resolved port never becomes explicit.
 * An add never changes the given config.
 *
 * The saved form of a config holds only the explicit option, the explicit port and the saved port.
 * Loading a saved option that the config doesn't list fails with `OPENDAQ_ERR_NOTFOUND` and leaves the config unchanged.
 */
DECLARE_OPENDAQ_INTERFACE(IAddTransportConfig, IPropertyObject)
{
    // [templateType(transportOptions, IString, ITransportOption)]
    /*!
     * @brief Gets the listed transport options.
     * @param[out] transportOptions The options keyed by ID, in the listed order
     */
    virtual ErrCode INTERFACE_FUNC getAvailableTransportOptions(IDict** transportOptions) = 0;

    /*!
     * @brief Selects a listed transport option.
     * @param id The ID of the option, or null or an empty string to make the option and the port implicit again
     * @retval OPENDAQ_ERR_NOTFOUND when no listed option has the ID.
     */
    virtual ErrCode INTERFACE_FUNC setTransportOption(IString* id) = 0;

    /*!
     * @brief Gets the selected transport option.
     * @param[out] transportOption The selected option
     */
    virtual ErrCode INTERFACE_FUNC getTransportOption(ITransportOption** transportOption) = 0;

    /*!
     * @brief Sets the port to connect at, whichever option is selected.
     * @param port The port, or -1 to make the port follow the selected option again
     * @retval OPENDAQ_ERR_INVALIDPARAMETER when the port is neither -1 nor between 0 and 65535.
     * @retval OPENDAQ_ERR_INVALIDSTATE when the port is not -1 and the selected option has no port.
     */
    virtual ErrCode INTERFACE_FUNC setPort(Int port) = 0;

    /*!
     * @brief Gets the explicit port, or the listed port of the selected option.
     * @param[out] port The port
     *
     * The port an add connects at can differ from an implicit port, as it is resolved at the add.
     */
    virtual ErrCode INTERFACE_FUNC getPort(Int* port) = 0;
};

/*!@}*/

END_NAMESPACE_OPENDAQ
