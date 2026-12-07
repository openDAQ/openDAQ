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

#include <coretypes/coretypes.h>

BEGIN_NAMESPACE_OPENDAQ

/*#
 * [interfaceSmartPtr(IEnumeration, EnumerationPtr, "<coretypes/enumeration_ptr.h>")]
 */

/*!
 * @ingroup opendaq_components
 * @addtogroup opendaq_component_status_container Component status container private
 * @{
 */

/*!
 * @brief Provides access to private methods of the Component status container.
 *
 * Said methods allow for adding new statuses and setting a value for existing statuses stored in
 * the component status container. Device connection statuses, however, are managed independently
 * via IConnectionStatusContainerPrivate.
 *
 * "StatusChanged" Core events are triggered whenever there is a change in the status of the openDAQ Component,
 * "StatusAdded" Core events whenever a status is added, and "StatusRemoved" Core events whenever a status is removed.
 */
DECLARE_OPENDAQ_INTERFACE(IComponentStatusContainerPrivate, IBaseObject)
{
    /*!
     * @brief Adds the new status with given name and initial value.
     * @param name The name of the component status.
     * @param initialValue The initial value of the component status.
     * @retval OPENDAQ_ERR_ALREADYEXISTS if a status with the given name exists.
     *
     * Triggers a "StatusAdded" core event, which configuration protocol clients receive as well.
     */
    virtual ErrCode INTERFACE_FUNC addStatus(IString* name, IEnumeration* initialValue) = 0;

    /*!
     * @brief Sets the value for the existing component status.
     * @param name The name of the component status.
     * @param value The new value of the component status.
     */
    virtual ErrCode INTERFACE_FUNC setStatus(IString* name, IEnumeration* value) = 0;

    /*!
     * @brief Adds the new status with given name, initial value, and message.
     * @param name The name of the component status.
     * @param initialValue The initial value of the component status.
     * @param message The message of the component status.
     * @retval OPENDAQ_ERR_ALREADYEXISTS if a status with the given name exists.
     *
     * Triggers a "StatusAdded" core event, which configuration protocol clients receive as well.
     */
    virtual ErrCode INTERFACE_FUNC addStatusWithMessage(IString* name, IEnumeration* initialValue, IString* message) = 0;

    /*!
     * @brief Sets the value for the existing component status with a message.
     * @param name The name of the component status.
     * @param value The new value of the component status.
     * @param message The new message of the component status.
     */
    virtual ErrCode INTERFACE_FUNC setStatusWithMessage(IString* name, IEnumeration* value, IString* message) = 0;

    /*!
     * @brief Removes the status with the given name, together with its message.
     * @param name The name of the component status.
     * @retval OPENDAQ_ERR_NOTFOUND if there is no status with the given name.
     *
     * Triggers a "StatusRemoved" core event, which configuration protocol clients receive as well.
     */
    virtual ErrCode INTERFACE_FUNC removeStatus(IString* name) = 0;
};
/*!@}*/

END_NAMESPACE_OPENDAQ
