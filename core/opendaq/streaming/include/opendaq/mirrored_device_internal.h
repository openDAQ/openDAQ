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
     * @brief Starts the streaming manager of the device, which connects the streaming sources selected in the attached add
     * device config.
     * @param streamingCredentials The credential supplied for the selected Streaming type, or null. It is passed separately, as the
     * attached config doesn't hold it. The device keeps it, and it can't be read back.
     * @retval OPENDAQ_IGNORED when the attached config selects no Streaming type. Nothing is started.
     * @retval OPENDAQ_ERR_INVALIDSTATE when the streaming manager was already started.
     *
     * The module manager calls it once, after it has connected the device and attached the add device config.
     *
     * The streaming manager listens to the core events of the context until the device is removed.
     * When the device or a nested device is added or updated, it connects their streaming sources with the Streaming type, the
     * streaming topology and the primary address type of the config.
     */
    virtual ErrCode INTERFACE_FUNC startStreamingManager(IDict* streamingCredentials) = 0;
};
/*!@}*/

END_NAMESPACE_OPENDAQ
