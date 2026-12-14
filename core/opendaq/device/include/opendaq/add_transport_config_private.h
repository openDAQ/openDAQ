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
#include <opendaq/add_transport_config.h>

BEGIN_NAMESPACE_OPENDAQ

/*!
 * @ingroup opendaq_add_device_config
 * @addtogroup opendaq_add_transport_config_private Add transport config private
 * @{
 */

/*!
 * @brief Tells which parts of the add transport config the user wrote.
 */
DECLARE_OPENDAQ_INTERFACE(IAddTransportConfigPrivate, IBaseObject)
{
    /*!
     * @brief Tells whether the user wrote the port.
     * @param[out] isSet True when the port is explicit
     */
    virtual ErrCode INTERFACE_FUNC isPortSet(Bool* isSet) = 0;

    /*!
     * @brief Tells whether the user selected the transport option.
     * @param[out] isSet True when the option is explicit
     *
     * The option is explicit when the user wrote it.
     */
    virtual ErrCode INTERFACE_FUNC isTransportOptionSet(Bool* isSet) = 0;
};

/*!@}*/

END_NAMESPACE_OPENDAQ
