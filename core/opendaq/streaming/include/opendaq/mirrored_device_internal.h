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
#include <coretypes/baseobject.h>
#include <coretypes/dictobject.h>

BEGIN_NAMESPACE_OPENDAQ

/*!
 * @ingroup opendaq_streamings
 * @addtogroup opendaq_streaming_device Mirrored Device
 * @{
 */

/*!
 * @brief Internal functions of a mirrored device used by openDAQ core. This interface should never be used in
 * client application or module code.
 */
DECLARE_OPENDAQ_INTERFACE(IMirroredDeviceInternal, IBaseObject)
{
    // [templateType(streamingCredentials, IString, IString)]
    /*!
     * @brief Starts the device's streaming manager, which connects the device's streaming sources as selected in the
     * add device config attached to the device.
     * @param streamingCredentials The credential supplied for the selected Streaming type, which the attached config
     * doesn't contain. Can be null. The device keeps it privately, it can't be read back.
     *
     * The module manager calls it once, after the device is connected and the add device config is attached to it.
     *
     * When the attached config selects no Streaming type, nothing is started and `OPENDAQ_IGNORED` is returned. Otherwise the streaming manager starts listening
     * to the core events of the context right away: as the device and its nested devices are added or updated, it
     * connects their streaming sources of the selected type, with the streaming mode and the primary address type of
     * the config. It stops when the device is removed.
     *
     * @retval OPENDAQ_IGNORED when the attached config selects no Streaming type.
     * @retval OPENDAQ_ERR_INVALIDSTATE when the streaming manager was already started.
     */
    virtual ErrCode INTERFACE_FUNC startStreamingManager(IDict* streamingCredentials) = 0;
};
/*!@}*/

END_NAMESPACE_OPENDAQ
