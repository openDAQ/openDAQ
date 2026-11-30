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
#include <coreobjects/property.h>
#include <coreobjects/mutex.h>
#include <coreobjects/object_lock_guard.h>

BEGIN_NAMESPACE_OPENDAQ

/*!
 * @ingroup objects_property_object
 * @addtogroup objects_property_object_obj PropertyObjectInternal
 * @{
 */

enum class LockingStrategy : EnumType
{
    OwnLock = 0,        // Object locks its own mutex. The default for components.
    InheritLock,        // Object locks its owner's mutex, or its own while it has no owner. The default for property objects.
    ForwardOwnerLockOwn // Object locks its own mutex, but forwards the `getMutexOwner` request to its owner/parent.
};

/*#
 * [interfaceSmartPtr(ILockGuard, LockGuardPtr, "<coreobjects/object_lock_guard_ptr.h>")]
 */

DECLARE_OPENDAQ_INTERFACE(IPropertyObjectInternal, IBaseObject)
{
    virtual ErrCode INTERFACE_FUNC checkForReferences(IProperty* property, Bool* isReferenced) = 0;
    virtual ErrCode INTERFACE_FUNC checkForReferencesNoLock(IProperty* property, Bool* isReferenced) = 0;
    virtual ErrCode INTERFACE_FUNC enableCoreEventTrigger() = 0;
    virtual ErrCode INTERFACE_FUNC disableCoreEventTrigger() = 0;
    virtual ErrCode INTERFACE_FUNC getCoreEventTrigger(IProcedure** trigger) = 0;
    virtual ErrCode INTERFACE_FUNC setCoreEventTrigger(IProcedure* trigger) = 0;
    virtual ErrCode INTERFACE_FUNC clone(IPropertyObject** cloned) = 0;
    virtual ErrCode INTERFACE_FUNC setPath(IString* path) = 0;
    virtual ErrCode INTERFACE_FUNC getPath(IString** path) = 0;
    virtual ErrCode INTERFACE_FUNC isUpdating(Bool* updating) = 0;
    virtual ErrCode INTERFACE_FUNC hasUserReadAccess(IBaseObject* userContext, Bool * hasAccessOut) = 0;

    virtual ErrCode INTERFACE_FUNC getPropertyValueNoLock(IString* name, IBaseObject** value) = 0;
    virtual ErrCode INTERFACE_FUNC getPropertySelectionValueNoLock(IString* name, IBaseObject** value) = 0;
    virtual ErrCode INTERFACE_FUNC setPropertyValueNoLock(IString* name, IBaseObject* value) = 0;
    virtual ErrCode INTERFACE_FUNC setProtectedPropertyValueNoLock(IString* name, IBaseObject* value) = 0;
    virtual ErrCode INTERFACE_FUNC clearPropertyValueNoLock(IString* name) = 0;

    /*!
     *  @brief Gets a lock guard that locks the object's mutex without recursion.
     *
     *  While it is held, the thread must not call a method that takes the object's lock: the property value
     *  getters and setters, `getProperty`, `hasProperty`, `getAllProperties` and `getVisibleProperties` all do,
     *  so only their `NoLock` variants may be used. `clone` has no `NoLock` variant.
     */
    virtual ErrCode INTERFACE_FUNC getLockGuard(ILockGuard** lockGuard) = 0;

    /*!
     *  @brief Gets a lock guard that locks the object's mutex. The mutex is wrapped to be recursive,
     *  allowing for multiple locks to be instantiated on the same thread. Fails if a non-recursive lock
     *  was already created on this thread.
     *
     *  Re-entry is tracked by the mutex, so a thread that holds the recursive lock guard of any object
     *  sharing the mutex can take this one as well. Release the guard on the thread that created it:
     *  released on another thread, it throws `InvalidStateException` from its destructor, which ends the process.
     */
    virtual ErrCode INTERFACE_FUNC getRecursiveLockGuard(ILockGuard** lockGuard) = 0;

    /*!
     * @brief Sets the locking strategy of the object and the mutex that all its lock guards lock: its own
     * mutex with `OwnLock` and `ForwardOwnerLockOwn`, the mutex of its mutex owner with `InheritLock`.
     * The nested property objects and child components that inherit their lock switch to the mutex the
     * new strategy resolves to. Set it before other threads use the object or the objects below it, as a
     * thread that holds the previous mutex does not exclude a thread that locks the new one.
     * @retval OPENDAQ_ERR_INVALID_OPERATION if the object has an owner and the strategy differs from its current one;
     * setting the strategy it has updates its mutex.
     *
     * Property objects default to `InheritLock`, so an object stored in an object-type property shares the
     * lock of the object that holds it. Components default to `OwnLock`. A clone keeps the strategy of its source.
     */
    virtual ErrCode INTERFACE_FUNC setLockingStrategy(LockingStrategy strategy) = 0;
    /*!
     * @brief Gets the locking strategy of the object.
     */
    virtual ErrCode INTERFACE_FUNC getLockingStrategy(LockingStrategy* strategy) = 0;
    /*!
     * @brief Gets the mutex that all the object's lock guards lock. Returns the mutex of the mutex owner
     * if using the `InheritLock` strategy.
     */
    virtual ErrCode INTERFACE_FUNC getMutex(IMutex** mutex) = 0;
    /*
     * @brief Gets a reference to the owner of the mutex locked by the object. If the object's locking
     * strategy is not `OwnLock`, returns the closest ancestor with the `OwnLock` strategy.
     */
    virtual ErrCode INTERFACE_FUNC getMutexOwner(IPropertyObjectInternal** owner) = 0;

    /*!
     * @brief Gets a property as `IPropertyObject::getProperty` does, without locking the object's mutex.
     * @param propertyName The name of the property. Child properties are addressed with a dot ("Child.Value").
     * @param[out] property The property, bound to the object.
     *
     * Call it only while holding the object's lock.
     */
    virtual ErrCode INTERFACE_FUNC getPropertyNoLock(IString* propertyName, IProperty** property) = 0;

    // [elementType(properties, IProperty)]
    /*!
     * @brief Gets all properties as `IPropertyObject::getAllProperties` does, without locking the object's mutex.
     * @param[out] properties The list of properties, bound to the object.
     *
     * Call it only while holding the object's lock.
     */
    virtual ErrCode INTERFACE_FUNC getAllPropertiesNoLock(IList** properties) = 0;

    /*!
     * @brief Checks for a property as `IPropertyObject::hasProperty` does, without locking the object's mutex.
     * @param propertyName The name of the property. Child properties are addressed with a dot ("Child.Value").
     * @param[out] hasProperty True if the property exists.
     *
     * Call it only while holding the object's lock.
     */
    virtual ErrCode INTERFACE_FUNC hasPropertyNoLock(IString* propertyName, Bool* hasProperty) = 0;

    // [elementType(properties, IProperty)]
    /*!
     * @brief Gets the visible properties as `IPropertyObject::getVisibleProperties` does, without locking the object's mutex.
     * @param[out] properties The list of visible properties, bound to the object.
     *
     * Call it only while holding the object's lock.
     */
    virtual ErrCode INTERFACE_FUNC getVisiblePropertiesNoLock(IList** properties) = 0;
};

/*!@}*/

END_NAMESPACE_OPENDAQ
