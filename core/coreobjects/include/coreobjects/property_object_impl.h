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
#include <coreobjects/core_event_args_factory.h>
#include <coreobjects/end_update_event_args_factory.h>
#include <coreobjects/eval_value_ptr.h>
#include <coreobjects/exceptions.h>
#include <coreobjects/object_keys.h>
#include <coreobjects/ownable_ptr.h>
#include <coreobjects/permission_manager_factory.h>
#include <coreobjects/permission_manager_internal_ptr.h>
#include <coreobjects/permission_mask_builder_factory.h>
#include <coreobjects/permissions_builder_factory.h>
#include <coreobjects/property_factory.h>
#include <coreobjects/property_internal_ptr.h>
#include <coreobjects/property_object.h>
#include <coreobjects/property_object_class_ptr.h>
#include <coreobjects/property_object_factory.h>
#include <coreobjects/property_object_internal_ptr.h>
#include <coreobjects/property_object_protected.h>
#include <coreobjects/property_object_protected_ptr.h>
#include <coreobjects/property_object_ptr.h>
#include <coreobjects/property_ptr.h>
#include <coreobjects/property_value_event_args_factory.h>
#include <coreobjects/object_lock_guard_ptr.h>
#include <coretypes/cloneable.h>
#include <coretypes/coretypes.h>
#include <coretypes/enumeration_factory.h>
#include <coretypes/type_manager_ptr.h>
#include <coretypes/updatable.h>
#include <coretypes/validation.h>
#include <tsl/ordered_map.h>
#include <cmath>
#include <limits>
#include <map>
#include <set>
#include <utility>
#include <coretypes/recursive_search_ptr.h>
#include <coreobjects/mutex_factory.h>
#include <coreobjects/mutex_impl.h>
#include <coreobjects/property_object_utils.h>

BEGIN_NAMESPACE_OPENDAQ

using PropertyOrderedMap = tsl::ordered_map<StringPtr, PropertyPtr, StringHash, StringEqualTo>;

struct PropertyNameInfo
{
    StringPtr name;
    Int index{};
};

namespace config_protocol
{
    class ConfigClientDeviceInfoImpl;
    
    template <typename Impl>
    class ConfigClientPropertyObjectBaseImpl;
}

template <typename PropObjInterface, typename... Interfaces>
class GenericPropertyObjectImpl : public ImplementationOfWeak<PropObjInterface,
                                                              IOwnable,
                                                              IFreezable,
                                                              ISerializable,
                                                              IUpdatable,
                                                              IPropertyObjectProtected,
                                                              IPropertyObjectInternal,
                                                              Interfaces...>
{
public:
    explicit GenericPropertyObjectImpl();
    explicit GenericPropertyObjectImpl(const TypeManagerPtr& manager,
                                       const StringPtr& className,
                                       const ProcedurePtr& triggerCoreEvent = nullptr);

    virtual ErrCode INTERFACE_FUNC getClassName(IString** className) override;

    virtual ErrCode INTERFACE_FUNC setPropertyValue(IString* propertyName, IBaseObject* value) override;
    virtual ErrCode INTERFACE_FUNC setPropertyValueNoLock(IString* propertyName, IBaseObject* value) override;
    virtual ErrCode INTERFACE_FUNC getPropertyValue(IString* propertyName, IBaseObject** value) override;
    virtual ErrCode INTERFACE_FUNC getPropertyValueNoLock(IString* propertyName, IBaseObject** value) override;
    virtual ErrCode INTERFACE_FUNC getPropertySelectionValue(IString* propertyName, IBaseObject** value) override;
    virtual ErrCode INTERFACE_FUNC getPropertySelectionValueNoLock(IString* propertyName, IBaseObject** value) override;
    virtual ErrCode INTERFACE_FUNC setPropertySelectionValue(IString* propertyName, IBaseObject* value) override;
    virtual ErrCode INTERFACE_FUNC clearPropertyValue(IString* propertyName) override;
    virtual ErrCode INTERFACE_FUNC clearPropertyValueNoLock(IString* propertyName) override;
    virtual ErrCode INTERFACE_FUNC clearPropertyValues() override;

    virtual ErrCode INTERFACE_FUNC hasProperty(IString* propertyName, Bool* hasProperty) override;
    virtual ErrCode INTERFACE_FUNC getProperty(IString* propertyName, IProperty** property) override;
    virtual ErrCode INTERFACE_FUNC addProperty(IProperty* property) override;
    virtual ErrCode INTERFACE_FUNC removeProperty(IString* propertyName) override;

    virtual ErrCode INTERFACE_FUNC getVisibleProperties(IList** properties) override;
    virtual ErrCode INTERFACE_FUNC getAllProperties(IList** properties) override;

    virtual ErrCode INTERFACE_FUNC setPropertyOrder(IList* orderedPropertyNames) override;

    virtual ErrCode INTERFACE_FUNC getOnPropertyValueWrite(IString* propertyName, IEvent** event) override;
    virtual ErrCode INTERFACE_FUNC getOnPropertyValueRead(IString* propertyName, IEvent** event) override;
    virtual ErrCode INTERFACE_FUNC getOnAnyPropertyValueWrite(IEvent** event) override;
    virtual ErrCode INTERFACE_FUNC getOnAnyPropertyValueRead(IEvent** event) override;

    virtual ErrCode INTERFACE_FUNC beginUpdate() override;
    virtual ErrCode INTERFACE_FUNC endUpdate() override;
    virtual ErrCode INTERFACE_FUNC getUpdating(Bool* updating) override;

    virtual ErrCode INTERFACE_FUNC getOnEndUpdate(IEvent** event) override;
    virtual ErrCode INTERFACE_FUNC getPermissionManager(IPermissionManager** permissionManager) override;
    virtual ErrCode INTERFACE_FUNC findProperties(IList** properties, ISearchFilter* propertyFilter, ISearchFilter* componentFilter = nullptr) override;

    // IPropertyObjectInternal
    virtual ErrCode INTERFACE_FUNC checkForReferences(IProperty* property, Bool* isReferenced) override;
    virtual ErrCode INTERFACE_FUNC checkForReferencesNoLock(IProperty* property, Bool* isReferenced) override;
    virtual ErrCode INTERFACE_FUNC enableCoreEventTrigger() override;
    virtual ErrCode INTERFACE_FUNC disableCoreEventTrigger() override;
    virtual ErrCode INTERFACE_FUNC getCoreEventTrigger(IProcedure** trigger) override;
    virtual ErrCode INTERFACE_FUNC setCoreEventTrigger(IProcedure* trigger) override;
    virtual ErrCode INTERFACE_FUNC clone(IPropertyObject** cloned) override;
    virtual ErrCode INTERFACE_FUNC setPath(IString* path) override;
    virtual ErrCode INTERFACE_FUNC getPath(IString** path) override;
    virtual ErrCode INTERFACE_FUNC isUpdating(Bool* updating) override;
    virtual ErrCode INTERFACE_FUNC hasUserReadAccess(IBaseObject* userContext, Bool* hasAccessOut) override;
    virtual ErrCode INTERFACE_FUNC getLockGuard(ILockGuard** lockGuard) override;
    virtual ErrCode INTERFACE_FUNC getRecursiveLockGuard(ILockGuard** lockGuard) override;
    virtual ErrCode INTERFACE_FUNC setLockingStrategy(LockingStrategy strategy) override;
    virtual ErrCode INTERFACE_FUNC getLockingStrategy(LockingStrategy* strategy) override;
    virtual ErrCode INTERFACE_FUNC getMutex(IMutex** mutex) override;
    virtual ErrCode INTERFACE_FUNC getMutexOwner(IPropertyObjectInternal** owner) override;
    virtual ErrCode INTERFACE_FUNC getPropertyNoLock(IString* propertyName, IProperty** property) override;
    virtual ErrCode INTERFACE_FUNC getAllPropertiesNoLock(IList** properties) override;
    virtual ErrCode INTERFACE_FUNC hasPropertyNoLock(IString* propertyName, Bool* hasProperty) override;
    virtual ErrCode INTERFACE_FUNC getVisiblePropertiesNoLock(IList** properties) override;

    // IUpdatable
    virtual ErrCode INTERFACE_FUNC updateInternal(ISerializedObject* obj, IBaseObject* context) override;
    virtual ErrCode INTERFACE_FUNC update(ISerializedObject* obj, IBaseObject* config) override;
    virtual ErrCode INTERFACE_FUNC serializeForUpdate(ISerializer* serializer) override;
    virtual ErrCode INTERFACE_FUNC updateEnded(IBaseObject* context) override;

    // ISerializable
    virtual ErrCode INTERFACE_FUNC serialize(ISerializer* serializer) override;
    virtual ErrCode INTERFACE_FUNC getSerializeId(ConstCharPtr* id) const override;

    virtual ErrCode INTERFACE_FUNC toString(CharPtr* str) override;

    static ConstCharPtr SerializeId();
    static ErrCode Deserialize(ISerializedObject* serialized, IBaseObject* context, IFunction* factoryCallback, IBaseObject** obj);

    // IOwnable
    virtual ErrCode INTERFACE_FUNC setOwner(IPropertyObject* newOwner) override;

    [[nodiscard]]
    WeakRefPtr<IPropertyObject> getOwner() const;

    // IFreezable
    virtual ErrCode INTERFACE_FUNC freeze() override;
    virtual ErrCode INTERFACE_FUNC isFrozen(Bool* isFrozen) const override;

    // IPropertyObjectProtected
    virtual ErrCode INTERFACE_FUNC setProtectedPropertyValue(IString* propertyName, IBaseObject* value) override;
    virtual ErrCode INTERFACE_FUNC setProtectedPropertyValueNoLock(IString* propertyName, IBaseObject* value) override;
    virtual ErrCode INTERFACE_FUNC setProtectedPropertySelectionValue(IString* propertyName, IBaseObject* value) override;
    virtual ErrCode INTERFACE_FUNC clearProtectedPropertyValue(IString* propertyName) override;
    virtual ErrCode INTERFACE_FUNC clearProtectedPropertyValues() override;
    
    using PropertyValueEventEmitter = EventEmitter<PropertyObjectPtr, PropertyValueEventArgsPtr>;
    using EndUpdateEventEmitter = EventEmitter<PropertyObjectPtr, EndUpdateEventArgsPtr>;

    struct CloneParameters
    {
        const std::unordered_map<StringPtr, PropertyValueEventEmitter>& valueWriteEvents;
        const std::unordered_map<StringPtr, PropertyValueEventEmitter>& valueReadEvents;
        const EndUpdateEventEmitter& endUpdateEvent;
        const ProcedurePtr& triggerCoreEvent;
        const PropertyOrderedMap& localProperties;
        const std::unordered_map<StringPtr, BaseObjectPtr, StringHash, StringEqualTo>& propValues;
        const std::vector<StringPtr>& customOrder;
        const PermissionManagerPtr& permissionManager;
        const std::set<StringPtr>& corePropertyNames;
    };

    void configureClonedMembers(const CloneParameters& parameters);
    void configureClonedMembers(const std::unordered_map<StringPtr, PropertyValueEventEmitter>& valueWriteEvents,
                                const std::unordered_map<StringPtr, PropertyValueEventEmitter>& valueReadEvents,
                                const EndUpdateEventEmitter& endUpdateEvent,
                                const ProcedurePtr& triggerCoreEvent,
                                const PropertyOrderedMap& localProperties,
                                const std::unordered_map<StringPtr, BaseObjectPtr, StringHash, StringEqualTo>& propValues,
                                const std::vector<StringPtr>& customOrder,
                                const PermissionManagerPtr& permissionManager,
                                const std::set<StringPtr>& corePropertyNames);
      
    // TODO: Make remove friend classes once private methods are properly exposed in protected scope.
    template <typename TInterface, typename... TInterfaces>
    friend class DeviceInfoConfigImpl;
    friend class config_protocol::ConfigClientDeviceInfoImpl;
    friend class AuthenticationConfigImpl;

    template <class Impl>
    friend class config_protocol::ConfigClientPropertyObjectBaseImpl;

protected:
    // Lists IPropertyObject first, which checkIsChildObjectProperty requires of an object-type property value
    static ErrCode getNestableInterfaceIds(SizeT* idCount, IntfID** ids);

    struct UpdatingAction
    {
        bool setValue;
        bool protectedAccess;
        BaseObjectPtr value;
    };

    // Using vector to preserve write order when the same property is changed twice within an update
    using UpdatingActions = std::vector<std::pair<std::string, UpdatingAction>>;

    /**
     * Gets a lock for the configuration of the object. Can be used to lock the sync mutex in a function
     * that is called during a property value read/write event to prevent deadlocks. The lock behaves
     * similarly to a lock guard created with recursive mutex.
     *
     * Locks the mutex of the mutex owner if the locking strategy is set to `InheritLock`.
     */
    std::unique_ptr<RecursiveConfigLockGuard> getRecursiveConfigLock();
    
    /**
     * Gets a lock to be used in the data acquisition loop, or in other performance-critical parts of
     * a module implementation. The lock is not recursive in comparison to the config lock and should
     * be used with caution to prevent deadlocks.
     *
     * Locks the mutex of the mutex owner if the locking strategy is set to `InheritLock`.
     */
    std::lock_guard<std::mutex> getAcquisitionLock();
    
    /**
     * Gets a unique lock wrapping the object's mutex.
     *
     * Locks the mutex of the mutex owner if the locking strategy is set to `InheritLock`.
     */
    std::unique_lock<std::mutex> getUniqueLock();

    /**
     * Gets a lock for the configuration of the object. Can be used to lock the sync mutex in a function
     * that is called during a property value read/write event to prevent deadlocks. The lock behaves
     * similarly to a lock guard created with recursive mutex.
     *
     * Locks the mutex of the mutex owner if the locking strategy is set to `InheritLock`.
     */
    LockGuardPtr getRecursiveConfigLock2();
    
    /**
     * Gets a lock to be used in the data acquisition loop, or in other performance-critical parts of
     * a module implementation. The lock is not recursive in comparison to the config lock and should
     * be used with caution to prevent deadlocks.
     *
     * Locks the mutex of the mutex owner if the locking strategy is set to `InheritLock`.
     */
    std::lock_guard<MutexPtr> getAcquisitionLock2();
    
    /**
     * Gets a unique lock wrapping the object's mutex.
     *
     * Locks the mutex of the mutex owner if the locking strategy is set to `InheritLock`.
     */
    std::unique_lock<MutexPtr> getUniqueLock2();
    
    PropertyObjectPtr objPtr;
    std::atomic<bool> coreEventMuted;

    bool isFrozen();
    void unfreeze();
    StringPtr getPath() const;
    TypeManagerPtr getTypeManager();
    CloneParameters getCloneParameters();

    // Sets the mutex every lock getter locks from the strategy and the mutex owner, then updates the children that inherit it
    // Not thread-safe: called when the strategy or the owner changes, before other threads use the object
    virtual ErrCode updateMutex();
    // Updates the mutex of a child that inherits it, or forwards its children past it; a child with its own lock is left as is
    static ErrCode updateChildMutex(const BaseObjectPtr& child);
    // True when obj locks the same mutex, so holding this object's lock also covers obj
    bool sharesLock(const BaseObjectPtr& obj);
    void internalDispose(bool) override;
    ErrCode setPropertyOrderInternal(IList* orderedPropertyNames, bool isUpdating = false);

    // Serialization

    virtual ErrCode serializeCustomValues(ISerializer* serializer, bool forUpdate);
    virtual ErrCode serializePropertyValue(const StringPtr& name, const ObjectPtr<IBaseObject>& value, ISerializer* serializer, bool forUpdate = false);
    virtual ErrCode serializeProperty(const PropertyPtr& property, ISerializer* serializer);
    // Older peers can't read them, so serializers below this version leave out the property and its value
    virtual Int getMinSerializerVersion(const StringPtr& propertyName);

    // Update
    virtual void endApplyUpdate();
    virtual void beginApplyUpdate();
    virtual void beginApplyProperties(const UpdatingActions& propsAndValues, bool parentUpdating);
    virtual void endApplyProperties(const UpdatingActions& propsAndValues, bool parentUpdating);
    bool isParentUpdating();
    virtual void onUpdatableUpdateEnd(const BaseObjectPtr& context);

    template <class F>
    static PropertyObjectPtr DeserializePropertyObject(const SerializedObjectPtr& serialized,
                                                       const BaseObjectPtr& context,
                                                       const FunctionPtr& factoryCallback,
                                                       F&& f);

    virtual void callBeginUpdateOnChildren();
    virtual void callEndUpdateOnChildren();

    virtual PropertyObjectPtr getPropertyObjectParent();
    virtual PropertyObjectPtr cloneChildPropertyObject(const PropertyPtr& prop);

    ErrCode addCoreProperty(IProperty* property);

    // Gets the property value, if stored in local value dictionary (propValues)
    // Parses brackets, if the property is a list
    // Returns OPENDAQ_ERR_NOTFOUND and sets the error info, if no value is stored
    ErrCode readLocalValue(const StringPtr& name, BaseObjectPtr& value) const;

private:
    // The object's own mutex, locked while the object does not inherit one
    MutexPtr ownMutex;
    // Mutex that every lock getter locks: ownMutex, or the mutex owner's when inheriting. Those getters should
    // be used instead of locking this mutex directly unless a different type of lock is needed.
    MutexPtr sync;
    std::mutex* getLocalMutex();
    LockingStrategy lockingStrategy;

    StringPtr className;
    PropertyObjectClassPtr objectClass;
    
    const std::string AnyReadEventName = "DAQ_AnyReadEvent";
    const std::string AnyWriteEventName = "DAQ_AnyWriteEvent";

    std::unordered_map<StringPtr, PropertyValueEventEmitter> valueWriteEvents;
    std::unordered_map<StringPtr, PropertyValueEventEmitter> valueReadEvents;
    EndUpdateEventEmitter endUpdateEvent;
    ProcedurePtr triggerCoreEvent;

    PropertyUpdateStack updatePropertyStack;

    std::unordered_map<StringPtr, BaseObjectPtr, StringHash, StringEqualTo> propValues;
    PropertyOrderedMap localProperties;
    std::set<StringPtr> corePropertyNames;

    WeakRefPtr<IPropertyObject> owner;
    int updateCount;
    UpdatingActions updatingPropsAndValues;
    WeakRefPtr<ITypeManager> manager;
    std::vector<StringPtr> customOrder;
    StringPtr path;
    PermissionManagerPtr permissionManager;
    bool frozen;

    ErrCode setPropertyValueInternal(IString* name, IBaseObject* value, bool triggerEvent, bool protectedAccess, bool batch, bool isUpdating = false);
    ErrCode setPropertySelectionValueInternal(IString* propertyName, IBaseObject* value, bool protectedAccess);
    ErrCode clearPropertyValueInternal(IString* name, bool protectedAccess, bool batch, bool isUpdating = false);
    ErrCode clearPropertyValuesInternal(bool protectedAccess);
    ErrCode getPropertyValueInternal(IString* propertyName, IBaseObject** value, Bool retrieveUpdatingValue = false);
    ErrCode getPropertySelectionValueInternal(IString* propertyName, IBaseObject** value, bool lock);
    ErrCode checkForReferencesInternal(IProperty* property, Bool* isReferenced);

    static void DeserializePropertyValues(const SerializedObjectPtr& serialized,
                                          const BaseObjectPtr& context,
                                          const FunctionPtr& factoryCallback,
                                          PropertyObjectPtr& propObjPtr);

    static void DeserializeLocalProperties(const SerializedObjectPtr& serialized,
                                           const BaseObjectPtr& context,
                                           const FunctionPtr& factoryCallback,
                                           PropertyObjectPtr& propObjPtr);

    static void DeserializePropertyOrder(const SerializedObjectPtr& serialized,
                                         const BaseObjectPtr& context,
                                         const FunctionPtr& factoryCallback,
                                         PropertyObjectPtr& propObjPtr);

    static ErrCode setPropertyFromSerialized(const StringPtr& propName,
                                             const PropertyObjectPtr& propObj,
                                             const SerializedObjectPtr& serialized,
                                             const TypeManagerPtr& typeManager);

    ErrCode serializePropertyValues(ISerializer* serializer, bool forUpdate = false);
    ErrCode serializeLocalProperties(ISerializer* serializer);

    // Does not bind property to object and does not look up reference property
    PropertyPtr getUnboundProperty(const StringPtr& name);
    PropertyPtr getUnboundPropertyOrNull(const StringPtr& name) const;

    bool shouldWriteLocalValue(const StringPtr& name, const BaseObjectPtr& value) const;
    // Adds the value to the local list of values (`propValues`)
    bool writeLocalValue(const StringPtr& name, const BaseObjectPtr& value, bool forceWrite = false);

    
    // Child property handling - Used when a property is queried in the "parent.child" format
    static bool isChildProperty(const StringPtr& name);
    static void splitOnFirstDot(const StringPtr& input, StringPtr& head, StringPtr& tail);
    static void splitOnLastDot(const StringPtr& input, StringPtr& head, StringPtr& tail);

    static bool checkIsChildObjectProperty(const PropertyPtr& prop);
    void setChildPropertyObject(const StringPtr& propName, const PropertyObjectPtr& cloned);
    void configureClonedObj(const StringPtr& objPropName, const PropertyObjectPtr& obj);

    void triggerCoreEventInternal(const CoreEventArgsPtr& args);

    // Gets the property, as well as its value. Gets the referenced property, if the property is a refProp
    ErrCode getPropertyAndValueInternal(const StringPtr& name, BaseObjectPtr& value, PropertyPtr& property, bool triggerEvent = true, bool retrieveUpdatingValue = false);
    // NoLock paths pass lock = false and must not reach anything that takes the object's lock
    ErrCode getPropertiesInternal(Bool includeInvisible, Bool bind, IList** list, Bool includeCoreProperties = false, bool lock = true);
    ErrCode getPropertyInternal(IString* propertyName, IProperty** property, bool lock);
    ErrCode hasPropertyInternal(IString* propertyName, Bool* hasProperty, bool lock);

    static PropertyNameInfo getPropertyNameInfo(const StringPtr& name);

    // Checks if the value is a container type, or base `IPropertyObject`. Only such values can be set in `setProperty`
    static ErrCode checkContainerType(const PropertyPtr& prop, const BaseObjectPtr& value);

    // Checks if the property is a struct type, and checks its fields for type/name compatibility
    static ErrCode checkStructType(const PropertyPtr& prop, const BaseObjectPtr& value);

    // Checks if the property is a enumeration type and checks for type/name compatibility
    static ErrCode checkEnumerationType(const PropertyPtr& prop, const BaseObjectPtr& value);

    // Checks if value is a correct key into the list/dictionary of selection values
    static ErrCode checkSelectionValues(const PropertyPtr& prop, const BaseObjectPtr& value);

    // Called when `setPropertyValue` successfully sets a new value
    [[maybe_unused]]
    ErrCode callPropertyValueWrite(const PropertyPtr& prop, 
                                   BaseObjectPtr& newValue, 
                                   PropertyEventType changeType, 
                                   bool isUpdating);

    // Called at the end of `getPropertyValue`
    BaseObjectPtr callPropertyValueRead(const PropertyPtr& prop, const BaseObjectPtr& readValue);

    // Checks if property and value type match. If not, attempts to convert the value
    static ErrCode checkPropertyTypeAndConvert(const PropertyPtr& prop, BaseObjectPtr& value);

    // Sets `this` as owner of `value`, if `value` is ownable
    void setOwnerToPropertyValue(const BaseObjectPtr& value);

    // Gets the index integer value between two square brackets
    static int parseIndex(char const* lBracket);

    // Gets the property name without the index as the `propName` output parameter
    // Returns the index in the form of [index], eg. [0]
    static ConstCharPtr getPropNameWithoutIndex(const StringPtr& name, StringPtr& propName);

    // Child property handling - Used when a property is queried in the "parent.child" format
    ErrCode getChildPropertyValue(const StringPtr& childName, const StringPtr& subName, BaseObjectPtr& value);

    static PropertyPtr checkForRefPropAndGetBoundProp(PropertyPtr& prop, const PropertyObjectPtr& objPtr, bool* isReferenced = nullptr);

    // Checks whether the property is a reference property that references an already referenced property
    static bool hasDuplicateReferences(const PropertyPtr& prop, const PropertyObjectPtr& objPtr);

    // Coercion/Validation
    static void coercePropertyWrite(const PropertyPtr& prop, ObjectPtr<IBaseObject>& valuePtr, const PropertyObjectPtr& objPtr);
    static void validatePropertyWrite(const PropertyPtr& prop, ObjectPtr<IBaseObject>& valuePtr, const PropertyObjectPtr& objPtr);
    static void coerceMinMax(const PropertyPtr& prop, ObjectPtr<IBaseObject>& valuePtr);
    static Bool checkIsReferenced(const StringPtr& referencedPropName, const PropertyInternalPtr& prop);

    // Update
    ErrCode updateObjectProperties(const PropertyObjectPtr& propObj,
                                   const SerializedObjectPtr& serialized,
                                   const ListPtr<IProperty>& props);

    ErrCode beginUpdateInternal(bool deep);
    ErrCode endUpdateInternal(bool deep);
    ErrCode getUpdatingInternal(Bool* updating);

    static bool hasUserReadAccess(const BaseObjectPtr& userContext, const BaseObjectPtr& obj);

    ErrCode addPropertyInternal(IProperty* property, bool isCoreProperty = false);

};

using PropertyObjectImpl = GenericPropertyObjectImpl<IPropertyObject>;

template <class PropObjInterface, class... Interfaces>
GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::GenericPropertyObjectImpl()
    : coreEventMuted(true)
    , ownMutex(Mutex())
    , sync(ownMutex)
    // A nested property object is part of its owner's state and is guarded by the owner's lock; components set OwnLock
    , lockingStrategy(LockingStrategy::InheritLock)
    , className(nullptr)
    , objectClass(nullptr)
    , updateCount(0)
    , path("")
    , frozen(false)
{
    this->internalAddRef();
    objPtr = this->template borrowPtr<PropertyObjectPtr>();

    this->permissionManager = PermissionManager();
    this->permissionManager.setPermissions(object_utils::UnrestrictedPermissions);

    PropertyValueEventEmitter readEmitter;
    PropertyValueEventEmitter writeEmitter;
    valueReadEvents.emplace(AnyReadEventName, readEmitter);
    valueWriteEvents.emplace(AnyWriteEventName, writeEmitter);
}

template <typename PropObjInterface, typename... Interfaces>
GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::GenericPropertyObjectImpl(const TypeManagerPtr& manager,
                                                                                      const StringPtr& className,
                                                                                      const ProcedurePtr& triggerCoreEvent)
    : GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::GenericPropertyObjectImpl()
{
    this->triggerCoreEvent = triggerCoreEvent;
    this->manager = manager;

    if (className.assigned() && className != "")
    {
        this->className = className;
        if (!manager.assigned())
            DAQ_THROW_EXCEPTION(ManagerNotAssignedException);

        const TypePtr type = manager.getType(className);

        if (!type.assigned())
            DAQ_THROW_EXCEPTION(NotFoundException, "Class with name {} is not available in module manager", className);

        const auto objClass = type.asPtrOrNull<IPropertyObjectClass>();
        if (!objClass.assigned())
            DAQ_THROW_EXCEPTION(InvalidTypeException, "Type with name {} is not a property object class", className);

        objectClass = objClass;

        for (const auto& prop : objectClass.getProperties(true))
        {
            if (checkIsChildObjectProperty(prop))
            {
                setChildPropertyObject(prop.getName(), cloneChildPropertyObject(prop));
            }
        }
    }
}

template <typename PropObjInterface, typename ... Interfaces>
bool GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::isFrozen()
{
    return frozen;
}

template <typename PropObjInterface, typename ... Interfaces>
void GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::unfreeze()
{
    frozen = false;
}

template <typename PropObjInterface, typename ... Interfaces>
StringPtr GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::getPath() const
{
    return path;
}

template <typename PropObjInterface, typename ... Interfaces>
TypeManagerPtr GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::getTypeManager()
{
    return manager.getRef();
}

template <typename PropObjInterface, typename... Interfaces>
typename GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::CloneParameters GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::getCloneParameters()
{
    return CloneParameters{
        valueWriteEvents,
        valueReadEvents,
        endUpdateEvent,
        triggerCoreEvent,
        localProperties,
        propValues,
        customOrder,
        permissionManager,
        corePropertyNames
    };
}

template <typename PropObjInterface, typename ... Interfaces>
ErrCode GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::updateMutex()
{
    return daqTry([this]() -> ErrCode
    {
        // ForwardOwnerLockOwn forwards only getMutexOwner, so only an inheriting object with a parent locks another object's mutex
        if (lockingStrategy != LockingStrategy::InheritLock || !getPropertyObjectParent().assigned())
        {
            sync = ownMutex;
        }
        else
        {
            PropertyObjectInternalPtr mutexOwner;
            OPENDAQ_RETURN_IF_FAILED(getMutexOwner(&mutexOwner));
            MutexPtr mutex;
            OPENDAQ_RETURN_IF_FAILED(mutexOwner->getMutex(&mutex));
            sync = std::move(mutex);
        }

        for (const auto& [_, value] : propValues)
            OPENDAQ_RETURN_IF_FAILED(updateChildMutex(value));

        return OPENDAQ_SUCCESS;
    });
}

template <typename PropObjInterface, typename ... Interfaces>
ErrCode GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::updateChildMutex(const BaseObjectPtr& child)
{
    const auto childInternal = child.assigned() ? child.asPtrOrNull<IPropertyObjectInternal>(true) : nullptr;
    if (!childInternal.assigned())
        return OPENDAQ_SUCCESS;

    LockingStrategy strategy;
    OPENDAQ_RETURN_IF_FAILED(childInternal->getLockingStrategy(&strategy));

    // Setting the strategy the child already has updates its mutex from its own parent chain, then its children's
    return childInternal->setLockingStrategy(strategy);
}

template <typename PropObjInterface, typename ... Interfaces>
bool GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::sharesLock(const BaseObjectPtr& obj)
{
    const auto objInternal = obj.asPtrOrNull<IPropertyObjectInternal>(true);
    return objInternal.assigned() && objInternal.getMutex().getObject() == sync.getObject();
}

template <class PropObjInterface, class... Interfaces>
void GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::internalDispose(bool)
{
    for (auto& [_, value] : propValues)
    {
        if (value.assigned())
        {
            OwnablePtr ownablePtr = value.template asPtrOrNull<IOwnable>(true);
            if (ownablePtr.assigned())
                ownablePtr.setOwner(nullptr);
        }
    }
    propValues.clear();

    owner.release();
    className.release();
    objectClass.release();
}

template <class PropObjInterface, class... Interfaces>
ErrCode GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::getClassName(IString** className)
{
    OPENDAQ_PARAM_NOT_NULL(className);

    if (this->className.assigned())
    {
        *className = this->className.addRefAndReturn();
    }
    else
    {
        *className = String("").detach();
    }

    return OPENDAQ_SUCCESS;
}

#if defined(__GNUC__) && __GNUC__ >= 12
    #pragma GCC diagnostic push
    #pragma GCC diagnostic ignored "-Wdangling-pointer"
#endif

template <class PropObjInterface, class... Interfaces>
bool GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::isChildProperty(const StringPtr& name)
{
    auto chr = strchr(name.getCharPtr(), '.');
    return chr != nullptr;
}

template <typename PropObjInterface, typename... Interfaces>
void GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::splitOnFirstDot(const StringPtr& input,
                                                                                 StringPtr& head,
                                                                                 StringPtr& tail)
{
    const std::string inputStr = input;
    head = input;

    size_t pos = inputStr.find('.');
    if (pos == std::string::npos)
        return;
    
    head = inputStr.substr(0, pos);
    tail = inputStr.substr(pos + 1);
}

template <typename PropObjInterface, typename... Interfaces>
void GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::splitOnLastDot(const StringPtr& input,
                                                                                StringPtr& head,
                                                                                StringPtr& tail)
{
    const std::string inputStr = input;
    head = input;

    size_t pos = inputStr.rfind('.');
    if (pos == std::string::npos)
        return;

    head = inputStr.substr(0, pos);
    tail = inputStr.substr(pos + 1);
}

template <typename PropObjInterface, typename... Interfaces>
ErrCode GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::getChildPropertyValue(const StringPtr& childName,
                                                                                          const StringPtr& subName,
                                                                                          BaseObjectPtr& value)
{
    PropertyPtr prop;
    StringPtr name;

    auto err = daqTry([&]() -> auto
    {
        prop = getUnboundProperty(childName);

        prop = checkForRefPropAndGetBoundProp(prop, objPtr);
        name = prop.getName();
        return OPENDAQ_SUCCESS;
    });

    OPENDAQ_RETURN_IF_FAILED(err);

    if (!prop.assigned())
    {
        return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_NOTFOUND, fmt::format(R"(Property "{}" does not exist)", name));
    }

    BaseObjectPtr childProp;
    err = getPropertyValueInternal(name, &childProp);
    OPENDAQ_RETURN_IF_FAILED(err);

    // Our lock is held here; it covers a child that shares our mutex, any other child is read through its locking getter
    err = daqTry([&]() -> auto
    {
        if (sharesLock(childProp))
            value = childProp.template asPtr<IPropertyObjectInternal>(true).getPropertyValueNoLock(subName);
        else
            value = childProp.template asPtr<IPropertyObject, PropertyObjectPtr>(true).getPropertyValue(subName);
    });
    OPENDAQ_RETURN_IF_FAILED(err);
    return err;
}

#if defined(__GNUC__) && __GNUC__ >= 12
    #pragma GCC diagnostic pop
#endif

template <class PropObjInterface, class... Interfaces>
ErrCode GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::callPropertyValueWrite(const PropertyPtr& prop,
                                                                                           BaseObjectPtr& newValue,
                                                                                           PropertyEventType changeType,
                                                                                           bool isUpdating)
{
    const auto name = prop.getName();
    const auto defaultValue = prop.getDefaultValue();

    if (!updatePropertyStack.registerPropertyUpdating(name, newValue))
        return OPENDAQ_IGNORED;

    const bool isBaseStackLevel = updatePropertyStack.isBaseStackLevel(name);
    if (isBaseStackLevel)
    {
        if (newValue.assigned() && !shouldWriteLocalValue(name, newValue))
        {
            updatePropertyStack.unregisterPropertyUpdating(name);
            return OPENDAQ_IGNORED;
        }
    }

    BaseObjectPtr oldValue;
    ErrCode errCode = readLocalValue(name, oldValue);
    if (errCode == OPENDAQ_ERR_NOTFOUND)
    {
        daqClearErrorInfo();
        oldValue = defaultValue;
    }
    errCode = OPENDAQ_SUCCESS;

    PropertyValueEventArgsPtr args;
    if (changeType == PropertyEventType::Clear)
        args = PropertyValueEventArgs(prop, defaultValue, oldValue, changeType, isUpdating);
    else
        args = PropertyValueEventArgs(prop, newValue, oldValue, changeType, isUpdating);

    if (!localProperties.count(name))
    {
        const PropertyValueEventEmitter propEvent{prop.asPtr<IPropertyInternal>(true).getClassOnPropertyValueWrite()};
        if (propEvent.hasListeners())
            propEvent(objPtr, args);
    }

    if (valueWriteEvents.find(name) != valueWriteEvents.end())
    {
        if (valueWriteEvents[name].hasListeners())
            errCode = daqTry([&] { valueWriteEvents[name](objPtr, args); });
    }

    if (valueWriteEvents[AnyWriteEventName].hasListeners())
    {
        const ErrCode anyWriteErr = daqTry([&] { valueWriteEvents[AnyWriteEventName](objPtr, args); });
        if (OPENDAQ_SUCCEEDED(errCode))
            errCode = anyWriteErr;
    }

    bool shouldUpdate = updatePropertyStack.unregisterPropertyUpdating(name);
    // If the event execution failed, forward the error code
    OPENDAQ_RETURN_IF_FAILED(errCode);

    if (shouldUpdate)
    {
        // setting the final value is only done in the top level of the stack
        if (changeType == PropertyEventType::Clear && args.getValue() == defaultValue)
            return OPENDAQ_SUCCESS;

        if (newValue == args.getValue())
            return OPENDAQ_SUCCESS;
        
        // if the value changed, we have to validate new value before setting it
        newValue = args.getValue();
        return setPropertyValueInternal(name, newValue, false, true, false);
    }
    return OPENDAQ_IGNORED;
}

template <typename PropObjInterface, typename... Interfaces>
BaseObjectPtr GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::callPropertyValueRead(const PropertyPtr& prop,
                                                                                                const BaseObjectPtr& readValue)
{
    if (!prop.assigned())
    {
        return readValue;
    }

    auto args = PropertyValueEventArgs(prop, readValue, readValue, PropertyEventType::Read, False);

    if (!localProperties.count(prop.getName()))
    {
        const PropertyValueEventEmitter propEvent{prop.asPtr<IPropertyInternal>().getClassOnPropertyValueRead()};
        if (propEvent.hasListeners())
        {
            propEvent(objPtr, args);
        }
    }

    const auto name = prop.getName();
    if (valueReadEvents.find(name) != valueReadEvents.end())
    {
        if (valueReadEvents[name].hasListeners())
        {
            valueReadEvents[name](objPtr, args);
        }
    }

    if (valueReadEvents[AnyReadEventName].hasListeners())
    {
        valueReadEvents[AnyReadEventName](objPtr, args);
    }

    return args.getValue();
}

template <class PropObjInterface, class... Interfaces>
void GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::coercePropertyWrite(const PropertyPtr& prop,
                                                                                     ObjectPtr<IBaseObject>& valuePtr,
                                                                                     const PropertyObjectPtr& objPtr)
{
    if (prop.assigned() && valuePtr.assigned())
    {
        const auto coercer = prop.asPtr<IPropertyInternal>().getCoercerNoLock();
        if (coercer.assigned())
        {
            try
            {
                valuePtr = coercer.coerceNoLock(objPtr, valuePtr);
            }
            catch (const DaqException&)
            {
                throw;
            }
            catch (...)
            {
                DAQ_THROW_EXCEPTION(CoerceFailedException);
            }
        }
    }
}

template <class PropObjInterface, class... Interfaces>
void GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::validatePropertyWrite(const PropertyPtr& prop,
                                                                                       ObjectPtr<IBaseObject>& valuePtr,
                                                                                       const PropertyObjectPtr& objPtr)
{
    if (prop.assigned() && valuePtr.assigned())
    {
        const auto validator = prop.asPtr<IPropertyInternal>().getValidatorNoLock();
        if (validator.assigned())
        {
            try
            {
                validator.validateNoLock(objPtr, valuePtr);
            }
            catch (const DaqException&)
            {
                throw;
            }
            catch (...)
            {
                DAQ_THROW_EXCEPTION(ValidateFailedException);
            }
        }
    }
}

template <class PropObjInterface, typename... Interfaces>
void GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::coerceMinMax(const PropertyPtr& prop, ObjectPtr<IBaseObject>& valuePtr)
{
    if (!prop.assigned() || !valuePtr.assigned())
        return;

    const auto propInternal = prop.asPtr<IPropertyInternal>();
    const auto min = propInternal.getMinValueNoLock();
    if (min.assigned())
    {
        try
        {
            if (valuePtr < min)
                valuePtr = min;
        }
        catch (...)
        {
        }
    }

    const auto max = propInternal.getMaxValueNoLock();
    if (max.assigned())
    {
        try
        {
            if (valuePtr > max)
                valuePtr = max;
        }
        catch (...)
        {
        }
    }
}

template <class PropObjInterface, typename... Interfaces>
ErrCode GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::setProtectedPropertyValue(IString* propertyName, IBaseObject* value)
{
    auto lock = getRecursiveConfigLock2();
    return setPropertyValueInternal(propertyName, value, true, true, updateCount > 0);
}

template <typename PropObjInterface, typename ... Interfaces>
ErrCode GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::setProtectedPropertyValueNoLock(IString* propertyName, IBaseObject* value)
{
    return setPropertyValueInternal(propertyName, value, true, true, updateCount > 0);
}

template <class PropObjInterface, class... Interfaces>
ErrCode GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::setPropertyValue(IString* propertyName, IBaseObject* value)
{
    auto lock = getRecursiveConfigLock2();
    return setPropertyValueNoLock(propertyName, value);
}

template <typename PropObjInterface, typename... Interfaces>
ErrCode GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::setPropertyValueNoLock(IString* propertyName, IBaseObject* value)
{
    return setPropertyValueInternal(propertyName, value, true, false, updateCount > 0);
}

template <typename PropObjInterface, typename... Interfaces>
ErrCode GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::checkContainerType(const PropertyPtr& prop, const BaseObjectPtr& value)
{
    if (!value.assigned())
        return OPENDAQ_SUCCESS;

    auto coreType = value.getCoreType();
    if (coreType == ctObject)
    {
        auto inspect = value.asPtrOrNull<IInspectable>(true);
        if (inspect.assigned() && !inspect.getInterfaceIds().empty())
        {
            return inspect.getInterfaceIds()[0] == IPropertyObject::Id;
        }

        return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_INVALIDTYPE, "Only base Property Object object-type values are allowed");
    }

    auto iterate = [](const IterablePtr<IBaseObject>& it, CoreType type)
    {
        for (const auto& key : it)
        {
            if (key.getCoreType() != type)
                return false;
        }
        return true;
    };

    const auto propInternal = prop.asPtr<IPropertyInternal>(true);
    if (coreType == ctDict)
    {
        const auto dict = value.asPtr<IDict>();
        const auto keyType = propInternal.getKeyTypeNoLock();
        const auto itemType = propInternal.getItemTypeNoLock();

        IterablePtr<IBaseObject> it;
        dict->getKeys(&it);
        if (!iterate(it, keyType))
            return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_INVALIDTYPE, fmt::format(R"(Invalid dictionary key type for property "{}")", prop.getName()));

        dict->getValues(&it);
        if (!iterate(it, itemType))
            return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_INVALIDTYPE, fmt::format(R"(Invalid dictionary item type for property "{}")", prop.getName()));
    } 
    else if (coreType == ctList)
    {
        const auto itemType = propInternal.getItemTypeNoLock();

        if (itemType != ctUndefined && !iterate(value, itemType))
            return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_INVALIDTYPE, fmt::format(R"(Invalid list item type for property "{}")", prop.getName()));
    }

    return OPENDAQ_SUCCESS;
}

template <typename PropObjInterface, typename... Interfaces>
ErrCode GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::checkStructType(const PropertyPtr& prop, const BaseObjectPtr& value)
{
    if (prop.getValueType() != ctStruct)
        return OPENDAQ_SUCCESS;

    auto structPtr = value.asPtrOrNull<IStruct>();
    if (!structPtr.assigned())
        return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_INVALIDSTATE, fmt::format(R"(Set value is not a struct for property "{}")", prop.getName()));

    StructTypePtr structType = prop.asPtr<IPropertyInternal>().getStructTypeNoLock();
    StructTypePtr valueStructType = structPtr.getStructType();

    if (structType != valueStructType)
        return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_INVALIDSTATE, fmt::format(R"(Set value StructureType is different from the default for property "{}")", prop.getName()));

    return OPENDAQ_SUCCESS;
}

template <typename PropObjInterface, typename... Interfaces>
ErrCode GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::checkEnumerationType(const PropertyPtr& prop,
                                                                                         const BaseObjectPtr& value)
{
    const auto propInternal = prop.asPtr<IPropertyInternal>();
    if (propInternal.getValueTypeNoLock() != ctEnumeration)
        return OPENDAQ_SUCCESS;

    auto enumerationPtr = value.asPtrOrNull<IEnumeration>();
    if (!enumerationPtr.assigned())
        return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_INVALIDSTATE, fmt::format(R"(Set value is not an enumeration for property "{}")", prop.getName()));

    auto propEnumerationPtr = propInternal.getDefaultValueNoLock().asPtrOrNull<IEnumeration>();
    if (!propEnumerationPtr.assigned())
        return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_INVALIDSTATE, fmt::format(R"(Property default value is not an enumeration for property "{}")", prop.getName()));

    EnumerationTypePtr valueEnumerationType = enumerationPtr.getEnumerationType();
    EnumerationTypePtr propEnumerationType = propEnumerationPtr.getEnumerationType();

    if (propEnumerationType != valueEnumerationType)
        return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_INVALIDSTATE, fmt::format(R"(Set value EnumerationType is different from the default for property "{}")", prop.getName()));

    return OPENDAQ_SUCCESS;
}

template <typename PropObjInterface, typename... Interfaces>
ErrCode GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::checkSelectionValues(const PropertyPtr& prop,
                                                                                         const BaseObjectPtr& value)
{
    const auto selectionValues = prop.asPtr<IPropertyInternal>(true).getSelectionValuesNoLock();
    if (selectionValues.assigned())
    {
        const PropertyType propType = prop.getPropertyType();
        if (propType == PropertyType::IndexSelection)
        {
            if (const auto list = selectionValues.asPtrOrNull<IList>(true); list.assigned())
            {
                const SizeT key = value;
                if (key < list.getCount())
                    return OPENDAQ_SUCCESS;
            }
        }
        else if (propType == PropertyType::Selection)
        {
            if (const auto list = selectionValues.asPtrOrNull<IList>(true); list.assigned())
            {
                if (prop.getValueType() == ctFloat)
                {
                    const double valueDouble = value;
                    const double preScale =  std::max({1.0, std::abs(valueDouble)});
                    for (const double& item : list)
                    {
                        const double scale = std::max({preScale, std::abs(item)});
                        if (std::abs(item - valueDouble) <= std::numeric_limits<double>::epsilon() * scale)
                            return OPENDAQ_SUCCESS;
                    }
                }
                else 
                {
                    for (const auto& item : list)
                    {
                        if (item == value)
                            return OPENDAQ_SUCCESS;
                    }
                }
            }
        }
        else if (propType == PropertyType::SparseSelection)
        {
            if (const auto dict = selectionValues.asPtrOrNull<IDict>(true); dict.assigned() && dict.hasKey(value))
                return OPENDAQ_SUCCESS;
        }
        return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_NOTFOUND, fmt::format(R"(Value is not a key/index of selection values for property "{}")", prop.getName()));
    }

    return OPENDAQ_SUCCESS;
}

template <class PropObjInterface, typename... Interfaces>
ErrCode GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::setPropertyValueInternal(IString* name,
                                                                                             IBaseObject* value,
                                                                                             bool triggerEvent,
                                                                                             bool protectedAccess,
                                                                                             bool batch,
                                                                                             bool isUpdating)
{
    OPENDAQ_PARAM_NOT_NULL(name);
    OPENDAQ_PARAM_NOT_NULL(value);

    if (frozen)
        return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_FROZEN);

    auto propName = StringPtr::Borrow(name);
    auto valuePtr = BaseObjectPtr::Borrow(value);

    const ErrCode errCode = daqTry([&]()
    {
        const auto isChildProp = isChildProperty(propName);

        if (batch && !isChildProp)
        {
            updatingPropsAndValues.emplace_back(std::make_pair(propName, UpdatingAction{true, protectedAccess, valuePtr.asPtr<IBaseObject>()}));
            return OPENDAQ_SUCCESS;
        }

        StringPtr subName;
        if (isChildProp)
        {
            splitOnFirstDot(propName, propName, subName);
        }

        PropertyPtr prop = getUnboundProperty(propName);
        prop = checkForRefPropAndGetBoundProp(prop, objPtr);

        if (!prop.assigned())
            return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_NOTFOUND, fmt::format(R"(Property "{}" not found.)", propName));

        propName = prop.getName();

        if (isChildProp)
        {
            BaseObjectPtr childProp;
            const ErrCode err = getPropertyValueInternal(propName, &childProp);
            OPENDAQ_RETURN_IF_FAILED(err);

            // Our lock is held here; it covers a child that shares our mutex, any other child is written through its locking setter
            if (sharesLock(childProp))
            {
                const auto childInternal = childProp.template asPtr<IPropertyObjectInternal>(true);
                if (protectedAccess)
                    childInternal.setProtectedPropertyValueNoLock(subName, valuePtr);
                else
                    childInternal.setPropertyValueNoLock(subName, valuePtr);
            }
            else if (protectedAccess)
            {
                const auto childPropAsPropertyObject = childProp.template asPtr<IPropertyObjectProtected>(true);
                childPropAsPropertyObject.setProtectedPropertyValue(subName, valuePtr);
            }
            else
            {
                const auto childPropAsPropertyObject = childProp.template asPtr<IPropertyObject, PropertyObjectPtr>(true);
                childPropAsPropertyObject.setPropertyValue(subName, valuePtr);
            }

            return OPENDAQ_SUCCESS;
        }

        const auto propInternal = prop.asPtr<IPropertyInternal>();
        // TODO: If function type, check if return value is correct type.
        if (!protectedAccess)
        {
            if (propInternal.getReadOnlyNoLock() || propInternal.getValueTypeNoLock() == ctObject)
            {
                return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_ACCESSDENIED, fmt::format(R"(Property "{}" is read only)", propName));
            }
        }

        OPENDAQ_RETURN_IF_FAILED(checkPropertyTypeAndConvert(prop, valuePtr));
        OPENDAQ_RETURN_IF_FAILED(checkContainerType(prop, valuePtr));
        OPENDAQ_RETURN_IF_FAILED(checkSelectionValues(prop, valuePtr));
        OPENDAQ_RETURN_IF_FAILED(checkStructType(prop, valuePtr));
        OPENDAQ_RETURN_IF_FAILED(checkEnumerationType(prop, valuePtr));

        coercePropertyWrite(prop, valuePtr, objPtr);
        validatePropertyWrite(prop, valuePtr, objPtr);
        coerceMinMax(prop, valuePtr);

        const auto ct = propInternal.getValueTypeNoLock();
        if (ct == ctList || ct == ctDict)
        {
            BaseObjectPtr clonedValue;
            OPENDAQ_RETURN_IF_FAILED(valuePtr.asPtr<ICloneable>()->clone(&clonedValue));

            valuePtr = clonedValue.detach();
        }
        else if (ct == ctObject)
        {
            configureClonedObj(propName, valuePtr);
        }

        if (triggerEvent)
        {
            BaseObjectPtr newValue = valuePtr;
            ErrCode err = callPropertyValueWrite(prop, newValue, PropertyEventType::Update, isUpdating);
            OPENDAQ_RETURN_IF_FAILED(err);

            if (err == OPENDAQ_IGNORED)
                return OPENDAQ_SUCCESS;

            if (valuePtr == newValue)
            {
                writeLocalValue(propName, newValue);
                setOwnerToPropertyValue(newValue);
            }

            if (!isUpdating)
                triggerCoreEventInternal(CoreEventArgsPropertyValueChanged(objPtr, propName, newValue, path));
        }
        else
        {
            if (!writeLocalValue(propName, valuePtr))
                return OPENDAQ_IGNORED;
            setOwnerToPropertyValue(valuePtr);
        }

        return OPENDAQ_SUCCESS;
    });

    OPENDAQ_RETURN_IF_FAILED(errCode, fmt::format(R"(Failed to set property value "{}")", propName));
    return errCode;
}

template <class PropObjInterface, class... Interfaces>
ErrCode GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::checkPropertyTypeAndConvert(const PropertyPtr& prop,
                                                                                                BaseObjectPtr& value)
{
    if (!prop.assigned() || !value.assigned())
        return OPENDAQ_SUCCESS;

    if (value.supportsInterface<IEvalValue>())
        return OPENDAQ_SUCCESS;

    const ErrCode errCode = daqTry([&]()
    {
        const auto propInternal = prop.asPtr<IPropertyInternal>();
        const auto propCoreType = propInternal.getValueTypeNoLock();
        const auto valueCoreType = value.getCoreType();

        if (propCoreType != valueCoreType)
        {
            if (propCoreType == ctEnumeration)
            {
                const auto enumVal = propInternal.getDefaultValueNoLock().asPtrOrNull<IEnumeration>();
                if (!enumVal.assigned())
                    return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_INVALIDSTATE,
                                               fmt::format(R"(Default value of enumeration property {} is not assigned)", prop.getName()));

                const auto type = enumVal.getEnumerationType();
                const Int intVal = value.convertTo(ctInt);
                value = EnumerationWithIntValueAndType(type, intVal);
            }
            else
                value = value.convertTo(propCoreType);
        }
        return OPENDAQ_SUCCESS;
    });

    OPENDAQ_RETURN_IF_FAILED(errCode, fmt::format(R"(Value type is different than Property type and conversion failed for property "{}")", prop.getName()));
    return errCode;
}

template <class PropObjInterface, class... Interfaces>
bool GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::shouldWriteLocalValue(const StringPtr& name, const BaseObjectPtr& value) const
{
    auto it = propValues.find(name);
    if (it != propValues.end())
    {
        return it->second != value;
    }
    else
    {
        try
        {
            // Reached from setPropertyValueNoLock, so the lookup takes no lock
            return objPtr.template asPtr<IPropertyObjectInternal>(true).getPropertyNoLock(name).template asPtr<IPropertyInternal>().getDefaultValueNoLock() != value;
        }
        catch(...)
        {
        }
    }
    return true;
}

template <class PropObjInterface, class... Interfaces>
bool GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::writeLocalValue(const StringPtr& name, const BaseObjectPtr& value, bool forceWrite)
{
    auto it = propValues.find(name);
    if (it != propValues.end())
    {
        if (it->second == value)
            return false;
        it->second = value;
    }
    else if (forceWrite)
    {
        propValues.emplace(name, value);
    }
    else
    {
        bool shouldWrite = true;
        try
        {
            shouldWrite = objPtr.template asPtr<IPropertyObjectInternal>(true).getPropertyNoLock(name).template asPtr<IPropertyInternal>().getDefaultValueNoLock() != value;
        }
        catch (...)
        {
        }

        if (shouldWrite)
            propValues.emplace(name, value);
        else
            return false;
    }

    return true;
}

template <class PropObjInterface, class... Interfaces>
void GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::setOwnerToPropertyValue(const BaseObjectPtr& value)
{
    if (!value.assigned())
        return;

    auto ownablePtr = value.asPtrOrNull<IOwnable>(true);
    if (ownablePtr.assigned())
    {
        const ErrCode errCode = ownablePtr->setOwner(this->template borrowThis<GenericPropertyObjectPtr, IPropertyObject>());
        if (OPENDAQ_FAILED(errCode))
        {
            DAQ_EXTEND_ERROR_INFO(errCode, "Failed to set owner to property value");
            checkErrorInfo(errCode);
        }
    }
}

template <class PropObjInterface, class... Interfaces>
PropertyPtr GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::getUnboundProperty(const StringPtr& name)
{
    const auto res = localProperties.find(name);
    if (res == localProperties.end())
    {
        if (objectClass == nullptr)
            DAQ_THROW_EXCEPTION(NotFoundException, R"(Property with name {} does not exist.)", name);

        return objectClass.getProperty(name);
    }

    return res->second;
}

template <class PropObjInterface, class... Interfaces>
PropertyPtr GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::getUnboundPropertyOrNull(const StringPtr& name) const
{
    const auto res = localProperties.find(name);
    if (res != localProperties.cend())
        return res->second;

    if (objectClass == nullptr)
        return nullptr;

    PropertyPtr property;
    const auto errCode = objectClass->getProperty(name, &property);
    if (errCode == OPENDAQ_ERR_NOTFOUND)
    {
        daqClearErrorInfo();
        return nullptr;
    }

    checkErrorInfo(errCode);
    return property;
}

template <class PropObjInterface, class... Interfaces>
PropertyPtr GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::checkForRefPropAndGetBoundProp(PropertyPtr& prop,
                                                                                                       const PropertyObjectPtr& objPtr,
                                                                                                       bool* isReferenced)
{
    if (!prop.assigned())
    {
        return prop;
    }

    PropertyInternalPtr boundProp = prop.asPtr<IPropertyInternal>(true).cloneWithOwner(objPtr);
    auto refProp = boundProp.getReferencedPropertyNoLock();
    if (refProp.assigned())
    {
        CoreType ct = refProp.getCoreType();

        if (ct != ctObject)
            throw std::invalid_argument("Invalid reference to property");

        if (isReferenced)
            *isReferenced = true;

        return checkForRefPropAndGetBoundProp(refProp, objPtr);
    }

    if (isReferenced)
        *isReferenced = false;
    return boundProp;
}

template <typename PropObjInterface, typename... Interfaces>
PropertyObjectPtr GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::cloneChildPropertyObject(const PropertyPtr& prop)
{
    const auto cloneable = prop.getDefaultValue().asPtrOrNull<IPropertyObjectInternal>();

    if (!cloneable.assigned())
        return nullptr;

    return cloneable.clone();
}

template <typename PropObjInterface, typename... Interfaces>
ErrCode GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::getNestableInterfaceIds(SizeT* idCount, IntfID** ids)
{
    OPENDAQ_PARAM_NOT_NULL(idCount);

    using Ids = typename GenericPropertyObjectImpl::InterfaceIds;
    *idCount = Ids::Count() + 1;
    if (ids == nullptr)
        return OPENDAQ_SUCCESS;

    **ids = IPropertyObject::Id;
    (*ids)++;
    Ids::AddInterfaceIds(*ids);
    return OPENDAQ_SUCCESS;
}

template <typename PropObjInterface, typename ... Interfaces>
bool GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::checkIsChildObjectProperty(const PropertyPtr& prop)
{
    const auto propPtrInternal = prop.asPtr<IPropertyInternal>();
    if (propPtrInternal.assigned() && propPtrInternal.getValueTypeUnresolved() == ctObject && prop.getDefaultValue().assigned())
    {
        const auto defaultValue = prop.getDefaultValue();
        const auto inspect = defaultValue.asPtrOrNull<IInspectable>();
        if (inspect.assigned() && !inspect.getInterfaceIds().empty() && !(inspect.getInterfaceIds()[0] == IPropertyObject::Id))
            DAQ_THROW_EXCEPTION(InvalidTypeException, "Only base Property Object object-type values are allowed");

        return true;
    }

    return false;
}

template <typename PropObjInterface, typename ... Interfaces>
void GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::setChildPropertyObject(const StringPtr& propName, const PropertyObjectPtr& cloned)
{
    writeLocalValue(propName, cloned, true);
    setOwnerToPropertyValue(cloned);
    configureClonedObj(propName, cloned);
}

template <typename PropObjInterface, typename... Interfaces>
void GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::configureClonedObj(const StringPtr& objPropName,
                                                                                    const PropertyObjectPtr& obj)
{
    if (!coreEventMuted)
    {
        if (const auto objInternal = obj.asPtrOrNull<IPropertyObjectInternal>(true); objInternal.assigned())
        {
            const auto childPath = path != "" ? path + "." + objPropName : objPropName;
            objInternal.setPath(childPath);
            objInternal.setCoreEventTrigger(triggerCoreEvent);
            objInternal.enableCoreEventTrigger();
        }
    }
}

template <typename PropObjInterface, typename... Interfaces>
bool GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::hasDuplicateReferences(const PropertyPtr& prop, const PropertyObjectPtr& objPtr)
{
    auto refEval = prop.asPtr<IPropertyInternal>().getReferencedPropertyUnresolved();
    if (refEval.assigned())
    {
        auto refNames = refEval.getPropertyReferences();
        for (auto refPropName : refNames)
        {
            if (objPtr.hasProperty(refPropName) && objPtr.getProperty(refPropName).getIsReferenced())
                return true;
        }
    }

    return false;
}

template <class PropObjInterface, class... Interfaces>
ErrCode GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::readLocalValue(const StringPtr& name, BaseObjectPtr& value) const
{
    PropertyNameInfo info = getPropertyNameInfo(name);

    const auto it = propValues.find(info.name);
    if (it != propValues.cend())
    {
        if (info.index != -1)
        {
            if (it->second.getCoreType() != ctList)
            {
                return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_INVALIDPARAMETER, fmt::format(R"(Could not access the index as the value is not a list for property "{}")", name));
            }

            ListPtr<IBaseObject> list = it->second;
            if (info.index >= (int) list.getCount())
            {
                return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_OUTOFRANGE, fmt::format(R"(The index parameter is out of bounds of the list for property "{}")", name));
            }
            value = list[std::size_t(info.index)];
        }
        else
        {
            value = it->second;
        }
        return OPENDAQ_SUCCESS;
    }

    return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_NOTFOUND, fmt::format(R"(Property value "{}" not found)", name));
}

template <class PropObjInterface, class... Interfaces>
int GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::parseIndex(char const* lBracket)
{
    auto last = strchr(lBracket, ']');
    if (last != nullptr)
    {
        char* end;
        int index = strtol(lBracket + 1, &end, 10);

        if (end != last)
        {
            DAQ_THROW_EXCEPTION(InvalidParameterException, "Could not parse the property index.");
        }

        return index;
    }
    DAQ_THROW_EXCEPTION(InvalidParameterException, "No matching ] found.");
}

#if defined(__GNUC__) && __GNUC__ >= 12
    #pragma GCC diagnostic push
    #pragma GCC diagnostic ignored "-Wdangling-pointer"
#endif

template <class PropObjInterface, class... Interfaces>
PropertyNameInfo GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::getPropertyNameInfo(const StringPtr& name)
{
    PropertyNameInfo nameInfo;

    auto propNameData = name.getCharPtr();
    auto first = strchr(propNameData, '[');
    if (first != nullptr)
    {
        nameInfo.index = parseIndex(first);
        nameInfo.name = String(propNameData, first - propNameData);
    }
    else
    {
        nameInfo.index = -1;
        nameInfo.name = name;
    }

    return nameInfo;
}

template <class PropObjInterface, class... Interfaces>
ConstCharPtr GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::getPropNameWithoutIndex(const StringPtr& name,
                                                                                                 StringPtr& propName)
{
    auto propNameData = name.getCharPtr();
    auto first = strchr(propNameData, '[');

    if (first == nullptr)
    {
        propName = String(propNameData);
    }
    else
    {
        propName = String(propNameData, first - propNameData);
    }
    return first;
}

template <typename PropObjInterface, typename... Interfaces>
void GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::triggerCoreEventInternal(const CoreEventArgsPtr& args)
{
    if (!coreEventMuted && triggerCoreEvent.assigned())
        triggerCoreEvent(args);
}

template <class PropObjInterface, class... Interfaces>
ErrCode GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::getPropertyAndValueInternal(const StringPtr& name,
                                                                                                BaseObjectPtr& value,
                                                                                                PropertyPtr& property,
                                                                                                bool triggerEvent,
                                                                                                bool retrieveUpdatingValue)
{
    StringPtr propName;
    ConstCharPtr bracket = getPropNameWithoutIndex(name, propName);

    property = getUnboundPropertyOrNull(propName);

    if (!property.assigned())
    {
        return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_NOTFOUND, fmt::format(R"(Property "{}" does not exist)", propName));
    }

    bool isRef;
    property = checkForRefPropAndGetBoundProp(property, objPtr, &isRef);

    // TODO: Extract this to own function
    if (bracket != nullptr)
    {
        if (isRef)
        {
            propName = property.getName() + std::string(bracket);
        }
        else
        {
            propName = name;
        }
    }
    else if (isRef)
    {
        propName = property.getName();
    }

    ErrCode res = OPENDAQ_SUCCESS;

    if (retrieveUpdatingValue && updatePropertyStack.getPropertyValue(propName, value))
    {
        if (!value.assigned())
            value = property.getDefaultValue();
    }
    else
    {
        res = readLocalValue(propName, value);
    }

    OPENDAQ_RETURN_IF_FAILED_EXCEPT(res, OPENDAQ_ERR_NOTFOUND);
    if (res == OPENDAQ_ERR_NOTFOUND)
    {
        daqClearErrorInfo();
        const auto propInternal = property.asPtr<IPropertyInternal>();
        res = propInternal->getDefaultValueNoLock(&value);

        if (OPENDAQ_FAILED(res))
            daqClearErrorInfo();

        if (!value.assigned())
            return OPENDAQ_SUCCESS;

        CoreType coreType = value.getCoreType();
        if (coreType == ctList && bracket != nullptr)
        {
            int index = parseIndex(bracket);
            ListPtr<IBaseObject> list = value;
            if (index >= static_cast<int>(list.getCount()))
            {
                return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_OUTOFRANGE, fmt::format(R"(The index parameter is out of bounds of the list for property "{}")", propName));
            }
            value = list[std::size_t(index)];
        }
    }

    CoreType coreType = value.getCoreType();
    if (coreType == ctList || coreType == ctDict)
    {
        BaseObjectPtr clonedValue;
        value.asPtr<ICloneable>()->clone(&clonedValue);
        value = clonedValue.detach();
    }

    if (triggerEvent)
        value = callPropertyValueRead(property, value);

    return OPENDAQ_SUCCESS;
}

#if defined(__GNUC__) && __GNUC__ >= 12
#pragma GCC diagnostic pop
#endif

template <class PropObjInterface, class... Interfaces>
ErrCode GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::getPropertyValue(IString* propertyName, IBaseObject** value)
{
    auto lock = getRecursiveConfigLock2();
    return getPropertyValueNoLock(propertyName, value);
}

template <typename PropObjInterface, typename ... Interfaces>
ErrCode GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::getPropertyValueNoLock(IString* propertyName, IBaseObject** value)
{
    return getPropertyValueInternal(propertyName, value, true);
}

template <class PropObjInterface, class... Interfaces>
ErrCode GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::getPropertySelectionValue(IString* propertyName, IBaseObject** value)
{
    return getPropertySelectionValueInternal(propertyName, value, true);
}

template <typename PropObjInterface, typename... Interfaces>
ErrCode GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::getPropertySelectionValueNoLock(IString* propertyName,
                                                                                                    IBaseObject** value)
{
    return getPropertySelectionValueInternal(propertyName, value, false);
}

template <class PropObjInterface, typename... Interfaces>
ErrCode GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::setPropertySelectionValue(IString* propertyName, IBaseObject* value)
{
    auto lock = getRecursiveConfigLock2();
    return setPropertySelectionValueInternal(propertyName, value, false);
}

template <class PropObjInterface, typename... Interfaces>
ErrCode GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::setProtectedPropertySelectionValue(IString* propertyName, IBaseObject* value)
{
    auto lock = getRecursiveConfigLock2();
    return setPropertySelectionValueInternal(propertyName, value, true);
}

template <typename PropObjInterface, typename... Interfaces>
ErrCode GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::setPropertySelectionValueInternal(IString* propertyName,
                                                                                                      IBaseObject* value,
                                                                                                      bool protectedAccess)
{
    OPENDAQ_PARAM_NOT_NULL(propertyName);
    OPENDAQ_PARAM_NOT_NULL(value);

    const ErrCode errCode = daqTry([&]()
    {
        const auto propName = StringPtr::Borrow(propertyName);
        const auto valuePtr = BaseObjectPtr::Borrow(value);

        if (isChildProperty(propName))
        {
            StringPtr childName;
            StringPtr subName;
            splitOnFirstDot(propName, childName, subName);

            BaseObjectPtr childProp;
            const ErrCode err = getPropertyValueInternal(childName, &childProp);
            OPENDAQ_RETURN_IF_FAILED(err);

            if (protectedAccess)
            {
                const auto childPropAsPropertyObject = childProp.template asPtr<IPropertyObjectProtected>(true);
                return childPropAsPropertyObject->setProtectedPropertySelectionValue(subName, value);
            }
            else
            {
                const auto childPropAsPropertyObject = childProp.template asPtr<IPropertyObject, PropertyObjectPtr>(true);
                return childPropAsPropertyObject->setPropertySelectionValue(subName, value);
            }
        }

        PropertyPtr prop = getUnboundProperty(propName);
        prop = checkForRefPropAndGetBoundProp(prop, objPtr);

        if (!prop.assigned())
            return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_NOTFOUND, fmt::format(R"(Property "{}" not found)", propName));
        
        const auto propInternal = prop.asPtr<IPropertyInternal>(true);
        const auto selectionValues = propInternal.getSelectionValuesNoLock();
        BaseObjectPtr indexOrKey;
        PropertyType propType = prop.getPropertyType();

        if (propType == PropertyType::IndexSelection)
        {
            if (!selectionValues.assigned())
                return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_INVALIDPROPERTY, 
                                           fmt::format(R"(Index selection property "{}" has no selection values assigned)", propName));

            const auto valuesList = selectionValues.template asPtrOrNull<IList>(true);
            if (!valuesList.assigned())
                return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_INVALIDPROPERTY, 
                                           fmt::format(R"(Index selection property "{}" values is not a list)", propName));

            for (SizeT i = 0; i < valuesList.getCount(); ++i)
            {
                if (valuesList.getItemAt(i) == valuePtr)
                {
                    indexOrKey = Int(i);
                    break;
                }
            }

            if (!indexOrKey.assigned())
                return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_NOTFOUND, fmt::format(R"(Value not found in selection values of property "{}")", propName));
        }
        else if (propType == PropertyType::SparseSelection)
        {
            if (!selectionValues.assigned())
                return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_INVALIDPROPERTY, 
                                           fmt::format(R"(Sparse selection property "{}" has no selection values assigned)", propName));

            const auto valuesDict = selectionValues.template asPtrOrNull<IDict>(true);
            if (!valuesDict.assigned())
                return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_INVALIDPROPERTY, 
                                           fmt::format(R"(Sparse selection property "{}" values is not a dictionary)", propName));

            for (const auto& [key, value] : valuesDict)
            {
                if (value == valuePtr)
                {
                    indexOrKey = key;
                    break;
                }
            }

            if (!indexOrKey.assigned())
                return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_NOTFOUND, fmt::format(R"(Value not found in sparse selection values of property "{}")", propName));
        }
        else if (propType == PropertyType::Selection)
        {
            indexOrKey = valuePtr;
        }
        else 
        {
            return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_INVALIDPROPERTY, fmt::format(R"(Property "{}" is not an index selection or sparse selection property)", propName));
        }

        return setPropertyValueInternal(propertyName, indexOrKey, true, protectedAccess, updateCount > 0);
    });
    OPENDAQ_RETURN_IF_FAILED(errCode, "Failed to set property selection value");
    return errCode;
}

template <class PropObjInterface, typename... Interfaces>
ErrCode GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::clearProtectedPropertyValue(IString* propertyName)
{
    auto lock = getRecursiveConfigLock2();
    return clearPropertyValueInternal(propertyName, true, updateCount > 0);
}

template <typename PropObjInterface, typename ... Interfaces>
void GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::configureClonedMembers(const CloneParameters& parameters)
{
    configureClonedMembers(parameters.valueWriteEvents,
                           parameters.valueReadEvents,
                           parameters.endUpdateEvent,
                           parameters.triggerCoreEvent,
                           parameters.localProperties,
                           parameters.propValues,
                           parameters.customOrder,
                           parameters.permissionManager,
                           parameters.corePropertyNames);
}

template <typename PropObjInterface, typename... Interfaces>
void GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::configureClonedMembers(
    const std::unordered_map<StringPtr, PropertyValueEventEmitter>& valueWriteEvents,
    const std::unordered_map<StringPtr, PropertyValueEventEmitter>& valueReadEvents,
    const EndUpdateEventEmitter& endUpdateEvent,
    const ProcedurePtr& triggerCoreEvent,
    const PropertyOrderedMap& localProperties,
    const std::unordered_map<StringPtr, BaseObjectPtr, StringHash, StringEqualTo>& propValues,
    const std::vector<StringPtr>& customOrder,
    const PermissionManagerPtr& permissionManager,
    const std::set<StringPtr>& corePropertyNames)
{
    this->valueWriteEvents.clear();
    for (const auto& [name, srcEmitter] : valueWriteEvents)
    {
        BaseObjectPtr cloned;
        srcEmitter.template asPtr<ICloneable>(true)->clone(&cloned);
        this->valueWriteEvents.emplace(name, cloned);
    }
        
    this->valueReadEvents.clear();
    for (const auto& [name, srcEmitter] : valueReadEvents)
    {
        BaseObjectPtr cloned;
        srcEmitter.template asPtr<ICloneable>(true)->clone(&cloned);
        this->valueReadEvents.emplace(name, cloned);
    }

    BaseObjectPtr cloned;
    endUpdateEvent.template asPtr<ICloneable>(true)->clone(&cloned);

    this->endUpdateEvent = cloned;
    this->triggerCoreEvent = triggerCoreEvent;
    this->localProperties = localProperties;
    this->customOrder = customOrder;
    this->corePropertyNames = corePropertyNames;

    BaseObjectPtr permissionManagerClone;
    permissionManager.template asPtr<ICloneable>()->clone(&permissionManagerClone);
    this->permissionManager = permissionManagerClone;

    for (const auto& val : propValues)
    {
        const auto& propName = val.first;
        const auto& prop = val.second;
        const auto ct = prop.getCoreType();
        if (ct == ctList || ct == ctDict)
        {
            if (const auto cloneable = prop.asPtrOrNull<ICloneable>(); cloneable.assigned())
            {
                BaseObjectPtr obj;
                const ErrCode err = cloneable->clone(&obj);
                if (OPENDAQ_FAILED(err))
                    daqClearErrorInfo();
                if (!obj.assigned())
                    continue;

                this->propValues.insert(std::make_pair(propName, obj));
            }
        }
        else if (ct == ctObject)
        {
            if (const auto cloneable = prop.asPtrOrNull<IPropertyObjectInternal>(); cloneable.assigned())
            {
                PropertyObjectPtr obj;
                const ErrCode err = cloneable->clone(&obj);
                if (OPENDAQ_FAILED(err))
                    daqClearErrorInfo();
                if (!obj.assigned())
                    continue;

                auto it = this->propValues.find(propName);
                if (it != this->propValues.end())
                    it->second = obj;
                else
                    this->propValues.insert(std::make_pair(propName, obj));
            }
        }
        else
        {
            this->propValues.insert(val);
        }
    }
}

template <typename PropObjInterface, typename... Interfaces>
std::unique_ptr<RecursiveConfigLockGuard> GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::getRecursiveConfigLock()
{
    LockGuardPtr lockGuard;
    checkErrorInfo(getRecursiveLockGuard(&lockGuard));
    return std::make_unique<RecursiveConfigLockGuard>(lockGuard);
}

template <typename PropObjInterface, typename... Interfaces>
std::lock_guard<std::mutex> GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::getAcquisitionLock()
{
    std::mutex* mutexPtr = getLocalMutex();
    return std::lock_guard(*mutexPtr);
}

template <typename PropObjInterface, typename ... Interfaces>
std::unique_lock<std::mutex> GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::getUniqueLock()
{
    std::mutex* mutexPtr = getLocalMutex();
    return std::unique_lock(*mutexPtr);
}

template <typename PropObjInterface, typename ... Interfaces>
LockGuardPtr GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::getRecursiveConfigLock2()
{
    LockGuardPtr lg;
    checkErrorInfo(getRecursiveLockGuard(&lg));
    return lg;
}

template <typename PropObjInterface, typename ... Interfaces>
std::lock_guard<MutexPtr> GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::getAcquisitionLock2()
{
    return std::lock_guard(sync);
}

template <typename PropObjInterface, typename ... Interfaces>
std::unique_lock<MutexPtr> GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::getUniqueLock2()
{
    return std::unique_lock(sync);
}

template <class PropObjInterface, class... Interfaces>
ErrCode GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::clearPropertyValue(IString* propertyName)
{
    auto lock = getRecursiveConfigLock2();
    return clearPropertyValueNoLock(propertyName);
}

template <typename PropObjInterface, typename... Interfaces>
ErrCode GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::clearPropertyValueNoLock(IString* propertyName)
{
    return clearPropertyValueInternal(propertyName, false, updateCount > 0);
}

template <class PropObjInterface, class... Interfaces>
ErrCode GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::clearPropertyValues()
{
    auto lock = getRecursiveConfigLock2();
    const ErrCode errCode = clearPropertyValuesInternal(false);
    OPENDAQ_RETURN_IF_FAILED(errCode);
    return errCode;
}

template <class PropObjInterface, class... Interfaces>
ErrCode GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::clearProtectedPropertyValues()
{
    auto lock = getRecursiveConfigLock2();
    const ErrCode errCode = clearPropertyValuesInternal(true);
    OPENDAQ_RETURN_IF_FAILED(errCode);
    return errCode;
}

template <class PropObjInterface, class... Interfaces>
ErrCode GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::clearPropertyValuesInternal(bool protectedAccess)
{
    if (frozen)
        return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_FROZEN);

    ListPtr<IProperty> properties;
    OPENDAQ_RETURN_IF_FAILED(getAllProperties(&properties), "Failed to get all properties");

    for (const auto& prop : properties)
    {
        if (!protectedAccess && prop.asPtrOrNull<IPropertyInternal>(true).getReadOnlyNoLock())
            continue;

        if (prop.getPropertyType() == PropertyType::Reference)
            continue;

        if (prop.getValueType() == ctObject)
        {
            PropertyPtr propPtr;
            BaseObjectPtr valuePtr;
            ErrCode err = getPropertyAndValueInternal(prop.getName(), valuePtr, propPtr, false);
            OPENDAQ_RETURN_IF_FAILED(err);

            if (const auto freezable = valuePtr.asPtrOrNull<IFreezable>(true); freezable.assigned() && freezable.isFrozen())
                continue;

            if (protectedAccess)
            {
                auto nested = valuePtr.asPtr<IPropertyObjectProtected>(true);
                OPENDAQ_RETURN_IF_FAILED(nested->clearProtectedPropertyValues());
            }
            else
            {
                auto nested = valuePtr.asPtr<IPropertyObject>(true);
                OPENDAQ_RETURN_IF_FAILED(nested->clearPropertyValues());
            }
        }
        else
        {
            if (localProperties.find(prop.getName()) == localProperties.end())
                continue;

            // For non-object properties, use the internal clear function and let begin/endUpdate apply the changes.
            const ErrCode errCode = clearPropertyValueInternal(prop.getName(), protectedAccess, updateCount > 0);
            OPENDAQ_RETURN_IF_FAILED(errCode);
        }
    }

    return OPENDAQ_SUCCESS;
}

template <class PropObjInterface, class... Interfaces>
ErrCode GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::clearPropertyValueInternal(IString* name,
                                                                                               bool protectedAccess,
                                                                                               bool batch,
                                                                                               bool isUpdating)
{
    OPENDAQ_PARAM_NOT_NULL(name);

    if (frozen)
        return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_FROZEN);

    const ErrCode errCode = daqTry([&]()
    {
        auto propName = StringPtr::Borrow(name);

        if (batch)
        {
            updatingPropsAndValues.emplace_back(std::make_pair(propName, UpdatingAction{false, protectedAccess, nullptr}));
            return OPENDAQ_SUCCESS;
        }

        StringPtr subName;
        const auto isChildProp = isChildProperty(propName);
        if (isChildProp)
        {
            splitOnFirstDot(propName, propName, subName);
        }

        PropertyPtr prop = getUnboundPropertyOrNull(propName);
        prop = checkForRefPropAndGetBoundProp(prop, objPtr);

        if (!prop.assigned())
        {
            return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_NOTFOUND, fmt::format(R"(Property "{}" does not exist)", propName));
        }

        propName = prop.getName();
        const auto propInternal = prop.asPtr<IPropertyInternal>();

        if (!protectedAccess)
        {
            if (propInternal.getReadOnlyNoLock() && !isChildProp)
            {
                return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_ACCESSDENIED, fmt::format(R"(Property "{}" is read only)", propName));
            }
        }

        if (isChildProp)
        {
            BaseObjectPtr childProp;
            const ErrCode err = getPropertyValueInternal(propName, &childProp);
            OPENDAQ_RETURN_IF_FAILED(err);

            // Our lock is held here; it covers a child that shares our mutex. Protected clears come only through
            // clearProtectedPropertyValue's recursive lock, so the child's locking call re-enters it
            if (protectedAccess)
            {
                const auto childPropAsPropertyObject = childProp.template asPtr<IPropertyObjectProtected>(true);
                childPropAsPropertyObject.clearProtectedPropertyValue(subName);
            }
            else if (sharesLock(childProp))
            {
                childProp.template asPtr<IPropertyObjectInternal>(true).clearPropertyValueNoLock(subName);
            }
            else
            {
                const auto childPropAsPropertyObject = childProp.template asPtr<IPropertyObject, PropertyObjectPtr>(true);
                childPropAsPropertyObject.clearPropertyValue(subName);
            }
        }
        else
        {
            if (propValues.find(prop.getName()) == propValues.end())
                return OPENDAQ_IGNORED;

            if (prop.getValueType() == ctObject)
            {
                if (auto it = propValues.find(prop.getName()); it->second.assigned())
                {
                    // Match clearPropertyValuesInternal: leave frozen nested objects intact.
                    if (const auto freezable = it->second.template asPtrOrNull<IFreezable>(true);
                        freezable.assigned() && freezable.isFrozen())
                        return OPENDAQ_IGNORED;

                    if (protectedAccess)
                    {
                        auto objProtected = it->second.template asPtr<IPropertyObjectProtected>(true);
                        auto obj = it->second.template asPtr<IPropertyObject>(true);
                        for (const auto& childProp: obj.getAllProperties())
                        {
                            objProtected.clearProtectedPropertyValue(childProp.getName());
                        }
                    }
                    else if (sharesLock(it->second))
                    {
                        auto objInternal = it->second.template asPtr<IPropertyObjectInternal>(true);
                        for (const auto& childProp: objInternal.getAllPropertiesNoLock())
                            objInternal.clearPropertyValueNoLock(childProp.getName());
                    }
                    else
                    {
                        auto obj = it->second.template asPtr<IPropertyObject>(true);
                        for (const auto& childProp: obj.getAllProperties())
                        {
                            obj.clearPropertyValue(childProp.getName());
                        }
                    }
                    
                }
            }
            else
            {
                BaseObjectPtr newVal;
                const ErrCode err = callPropertyValueWrite(prop, newVal, PropertyEventType::Clear, isUpdating);

                OPENDAQ_RETURN_IF_FAILED(err);
                
                if (err == OPENDAQ_IGNORED)
                    return OPENDAQ_SUCCESS;
                
                if (!newVal.assigned())
                {
                    auto it = propValues.find(prop.getName());
                    propValues.erase(it);
                }

                if (!isUpdating)
                    triggerCoreEventInternal(CoreEventArgsPropertyValueChanged(objPtr, propName, newVal, path));
            }
        }
        return OPENDAQ_SUCCESS;
    });
    OPENDAQ_RETURN_IF_FAILED(errCode, "Failed to clear property value");
    return errCode;
}

template <typename PropObjInterface, typename... Interfaces>
ErrCode GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::getPropertyValueInternal(IString* propertyName, IBaseObject** value, Bool retrieveUpdatingValue)
{
    OPENDAQ_PARAM_NOT_NULL(propertyName);
    OPENDAQ_PARAM_NOT_NULL(value);

    const ErrCode errCode = daqTry([&]()
    {
        auto propName = StringPtr::Borrow(propertyName);
        BaseObjectPtr valuePtr;
        ErrCode err;

        if (isChildProperty(propName))
        {
            StringPtr subName;
            splitOnFirstDot(propName, propName, subName);
            err = getChildPropertyValue(propName, subName, valuePtr);
        }
        else
        {
            PropertyPtr prop;
            err = getPropertyAndValueInternal(propName, valuePtr, prop, true, retrieveUpdatingValue);
        }
        OPENDAQ_RETURN_IF_FAILED(err);

        *value = valuePtr.detach();
        return err;
    });
    OPENDAQ_RETURN_IF_FAILED(errCode, "Failed to get property value");
    return errCode;
}

template <typename PropObjInterface, typename... Interfaces>
ErrCode GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::getPropertySelectionValueInternal(IString* propertyName,
                                                                                                      IBaseObject** value,
                                                                                                      bool lock)
{
    OPENDAQ_PARAM_NOT_NULL(propertyName);
    OPENDAQ_PARAM_NOT_NULL(value);

    const auto propName = StringPtr::Borrow(propertyName);

    const ErrCode errCode = daqTry([&]()
    {
        BaseObjectPtr valuePtr;
        PropertyPtr prop;
        LockGuardPtr lockGuard;
        if (lock)
            lockGuard = getRecursiveConfigLock2();

        if (isChildProperty(propName))
        {
            const ErrCode errCode = getProperty(propName, &prop);
            OPENDAQ_RETURN_IF_FAILED(errCode, OPENDAQ_ERR_NOTFOUND, fmt::format(R"(Selection property "{}" not found)", propName));
            valuePtr = prop.getValue();
        }
        else
        {
            const ErrCode errCode = getPropertyAndValueInternal(propName, valuePtr, prop, true, true);
            OPENDAQ_RETURN_IF_FAILED(errCode, OPENDAQ_ERR_NOTFOUND, fmt::format(R"(Selection property "{}" not found)", propName));
        }

        // Values a listener computes are read without this object's lock, and before the type, which a client deduces from them
        const auto propInternal = prop.asPtr<IPropertyInternal>(true);
        if (propInternal.getHasOnGetSelectionValuesListeners())
            lockGuard.release();
        const BaseObjectPtr values = lock ? prop.getSelectionValues() : propInternal.getSelectionValuesNoLock();
        if (!values.assigned())
            return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_INVALIDPROPERTY, fmt::format(R"(Selection property "{}" has no selection values assigned)", propName));

        const PropertyType propType = prop.getPropertyType();
        if (propType == PropertyType::IndexSelection)
        {
            const auto valuesList = values.asPtrOrNull<IList>(true);
            if (!valuesList.assigned())
                return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_INVALIDPROPERTY, 
                                           fmt::format(R"(Index selection property "{}" values is not a list)", propName));
            valuePtr = valuesList.getItemAt(valuePtr);
        }
        else if (propType == PropertyType::SparseSelection)
        {
            const auto valuesDict = values.asPtrOrNull<IDict>(true);
            if (!valuesDict.assigned())
                return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_INVALIDPROPERTY, 
                                           fmt::format(R"(Sparse selection property "{}" values is not a dictionary)", propName));
            valuePtr = valuesDict.get(valuePtr);
        }
        else if (propType == PropertyType::Selection)
        {
            const CoreType valueType = lock ? prop.getValueType() : propInternal.getValueTypeNoLock();
            if (valueType != valuePtr.getCoreType())
                return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_INVALIDTYPE, fmt::format(R"(Selection item type mismatch for property "{}")", propName));

            *value = valuePtr.detach();
            return OPENDAQ_SUCCESS;
        }
        else 
        {
            return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_INVALIDPROPERTY, 
                                       fmt::format(R"(Property "{}" is not an index selection or sparse selection property)", propName));
        }

        if (object_utils::getItemCoreType(values) != valuePtr.getCoreType())
            return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_INVALIDTYPE, fmt::format(R"(List item type mismatch for property "{}")", propName));

        *value = valuePtr.detach();
        return OPENDAQ_SUCCESS;
    });
    OPENDAQ_RETURN_IF_FAILED(errCode, fmt::format(R"(Failed to get property selection value for property "{}")", propName));
    return errCode;
}

template <class PropObjInterface, class... Interfaces>
ErrCode GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::getProperty(IString* propertyName, IProperty** property)
{
    return getPropertyInternal(propertyName, property, true);
}

template <class PropObjInterface, class... Interfaces>
ErrCode GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::getPropertyNoLock(IString* propertyName, IProperty** property)
{
    return getPropertyInternal(propertyName, property, false);
}

template <class PropObjInterface, class... Interfaces>
ErrCode GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::getPropertyInternal(IString* propertyName, IProperty** property, bool lock)
{
    OPENDAQ_PARAM_NOT_NULL(propertyName);
    OPENDAQ_PARAM_NOT_NULL(property);

    const ErrCode errCode = daqTry([&]() -> auto
    {
        LockGuardPtr lockGuard;
        if (lock)
            lockGuard = getRecursiveConfigLock2();

        StringPtr propName = propertyName;
        PropertyPtr prop;

        if (isChildProperty(propName))
        {
            StringPtr subName;
            BaseObjectPtr childProp;

            splitOnFirstDot(propName, propName, subName);
            const ErrCode err = getPropertyValueInternal(propName, &childProp);
            OPENDAQ_RETURN_IF_FAILED(err);

            // Our lock is held here; it covers a child that shares our mutex, any other child is read through its locking getter
            if (sharesLock(childProp))
                prop = childProp.template asPtr<IPropertyObjectInternal>(true).getPropertyNoLock(subName);
            else
                prop = childProp.template asPtr<IPropertyObject, PropertyObjectPtr>(true).getProperty(subName);
        }
        else
        {
            prop = getUnboundProperty(propName);
            prop = prop.asPtr<IPropertyInternal>().cloneWithOwner(objPtr);
        }

        if (const auto freezable = prop.template asPtrOrNull<IFreezable>(true); freezable.assigned())
        {
            OPENDAQ_RETURN_IF_FAILED(freezable->freeze());
        }

        *property = prop.detach();
        return OPENDAQ_SUCCESS;
    });
    OPENDAQ_RETURN_IF_FAILED(errCode);
    return errCode;
}

template <typename PropObjInterface, typename... Interfaces>
ErrCode GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::addPropertyInternal(IProperty* property, bool isCoreProperty)
{
    OPENDAQ_PARAM_NOT_NULL(property);

    if (frozen)
        return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_FROZEN);

    auto lock = getRecursiveConfigLock2();

    const ErrCode errCode = daqTry([&]() -> ErrCode 
    {
        const PropertyPtr propPtr = property;
        const PropertyInternalPtr propInternalPtr = propPtr.asPtr<IPropertyInternal>(true);
        const StringPtr propName = propPtr.getName();

        if (!propName.assigned())
            return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_INVALIDVALUE, fmt::format(R"(Property "{}" does not have an assigned name.)", propName));

        if (hasDuplicateReferences(propPtr, objPtr))
            return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_INVALIDVALUE,
                                       fmt::format(R"(Reference property "{}" references a property that is already referenced by another.)", propName));

        propPtr.asPtr<IOwnable>(true).setOwner(objPtr);

        const auto res = localProperties.insert(std::make_pair(propName, propPtr));
        if (!res.second)
            return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_ALREADYEXISTS, fmt::format(R"(Property "{}" already exists.)", propName));

        auto readEvent = propInternalPtr.getClassOnPropertyValueRead();
        if (readEvent.getListenerCount())
        {
            PropertyValueEventEmitter emitter;
            valueReadEvents.emplace(propName, emitter);
            for (const auto& listener : readEvent.getListeners())
                emitter.addHandler(listener);
        }

        auto writeEvent = propInternalPtr.getClassOnPropertyValueWrite();
        if (writeEvent.getListenerCount())
        {
            PropertyValueEventEmitter emitter;
            valueWriteEvents.emplace(propName, emitter);
            for (const auto& listener : writeEvent.getListeners())
                emitter.addHandler(listener);
        }

        if (checkIsChildObjectProperty(propPtr))
        {
            auto defaultValue = propPtr.getDefaultValue();
            setChildPropertyObject(propName, defaultValue);

            if (!isCoreProperty)
            {
                const auto cloneable = defaultValue.asPtrOrNull<IPropertyObjectInternal>();
                PropertyObjectPtr clone;
                ErrCode errorCode = cloneable->clone(&clone);
                OPENDAQ_RETURN_IF_FAILED_EXCEPT(errorCode, OPENDAQ_ERR_NOT_CLONEABLE);
                if (errorCode != OPENDAQ_ERR_NOT_CLONEABLE)
                    propInternalPtr.overrideDefaultValue(clone);
            }
        }

        if (isCoreProperty)
            corePropertyNames.insert(propName);
        
        triggerCoreEventInternal(CoreEventArgsPropertyAdded(objPtr, propPtr, path));

        return OPENDAQ_SUCCESS;
    });
    OPENDAQ_RETURN_IF_FAILED(errCode);
    return errCode;
}

template <class PropObjInterface, class... Interfaces>
ErrCode GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::addProperty(IProperty* property)
{
    const ErrCode errCode = addPropertyInternal(property);
    OPENDAQ_RETURN_IF_FAILED(errCode);
    return errCode;
}

template <typename PropObjInterface, typename... Interfaces>
ErrCode GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::addCoreProperty(IProperty* property)
{
    const ErrCode errCode = addPropertyInternal(property, true);
    OPENDAQ_RETURN_IF_FAILED(errCode);
    return errCode;
}

template <typename PropObjInterface, typename... Interfaces>
ErrCode GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::removeProperty(IString* propertyName)
{
    OPENDAQ_PARAM_NOT_NULL(propertyName);

    if (frozen)
    {
        return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_FROZEN);
    }

    auto lock = getRecursiveConfigLock2();

    auto namePtr = StringPtr::Borrow(propertyName);
    if (localProperties.find(propertyName) == localProperties.cend())
    {
        return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_NOTFOUND, fmt::format(R"(Property "{}" does not exist)", namePtr));
    }

    localProperties.erase(propertyName);
    if (propValues.find(propertyName) != propValues.cend())
    {
        propValues.erase(propertyName);
    }

    if (auto it = corePropertyNames.find(namePtr); it != corePropertyNames.end())
        corePropertyNames.erase(it);

    triggerCoreEventInternal(CoreEventArgsPropertyRemoved(objPtr, propertyName, path));

    return OPENDAQ_SUCCESS;
}

template <class PropObjInterface, class... Interfaces>
ErrCode GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::getVisibleProperties(IList** properties)
{
    return getPropertiesInternal(false, true, properties, false);
}

template <class PropObjInterface, class... Interfaces>
ErrCode GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::getAllProperties(IList** properties)
{
    return getPropertiesInternal(true, true, properties, false);
}

template <class PropObjInterface, class... Interfaces>
ErrCode GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::getAllPropertiesNoLock(IList** properties)
{
    return getPropertiesInternal(true, true, properties, false, false);
}

template <class PropObjInterface, class... Interfaces>
ErrCode GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::getVisiblePropertiesNoLock(IList** properties)
{
    return getPropertiesInternal(false, true, properties, false, false);
}

template <class PropObjInterface, typename... Interfaces>
ErrCode GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::setPropertyOrderInternal(IList* orderedPropertyNames, bool isUpdating)
{
    auto lock = getRecursiveConfigLock2();
    if (frozen)
        return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_FROZEN);

    if (orderedPropertyNames != nullptr)
        customOrder = ListPtr<IString>::Borrow(orderedPropertyNames).toVector();
    else
        customOrder.clear();

    if (!isUpdating)
        triggerCoreEventInternal(CoreEventArgsPropertyOrderChanged(objPtr, orderedPropertyNames, path));

    return OPENDAQ_SUCCESS;
}

template <class PropObjInterface, typename... Interfaces>
ErrCode GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::setPropertyOrder(IList* orderedPropertyNames)
{
    return setPropertyOrderInternal(orderedPropertyNames);
}

template <class PropObjInterface, class... Interfaces>
ErrCode GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::getPropertiesInternal(Bool includeInvisible,
                                                                                          Bool bind,
                                                                                          IList** list,
                                                                                          Bool includeCoreProperties,
                                                                                          bool lock)
{
    OPENDAQ_PARAM_NOT_NULL(list);

    if (!includeInvisible && !bind)
        return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_INVALIDPARAMETER);

    LockGuardPtr lockGuard;
    if (lock)
        OPENDAQ_RETURN_IF_FAILED(getRecursiveLockGuard(&lockGuard));

    std::vector<PropertyPtr> allProperties;
    if (objectClass.assigned())
    {
        auto propList = objectClass.getProperties(True);
        allProperties.reserve(propList.getCount() + localProperties.size());
        for (const auto& prop : propList)
            allProperties.push_back(prop);
    }
    else
    {
        allProperties.reserve(localProperties.size());
    }

    for (const auto& [propName, prop] : localProperties)
    {
        if (includeCoreProperties || corePropertyNames.count(propName) == 0)
            allProperties.push_back(prop);
    }

    PropertyOrderedMap lookup;
    for (auto& prop : allProperties)
    {
        if (!bind)
        {
            lookup.insert({prop.getName(), prop});
            continue;
        }

        auto boundProp = prop.asPtr<IPropertyInternal>(true).cloneWithOwner(objPtr);
        const auto boundInternal = boundProp.template asPtr<IPropertyInternal>(true);
        if (!includeInvisible && (lock ? boundProp.getIsReferenced() : boundInternal.getIsReferencedNoLock()))
        {
            continue;
        }

        try
        {
            if (!includeInvisible && !(lock ? boundProp.getVisible() : boundInternal.getVisibleNoLock()))
            {
                continue;
            }

            auto freezable = boundProp.template asPtrOrNull<IFreezable>(true);
            if (freezable.assigned())
            {
                freezable.freeze();
            }

            lookup.insert_or_assign(boundProp.getName(), boundProp);
        }
        catch (const NotFoundException& e)
        {
            return errorFromException(e);
        }
        catch (const CalcFailedException&)
        {
        }
        catch (const NoInterfaceException&)
        {
        }
    }

    auto properties = List<IProperty>();
    if (!customOrder.empty())
    {
        // Add properties with explicit order
        for (auto& propName : customOrder)
        {
            const auto iter = lookup.find(propName);
            if (iter != lookup.cend())
            {
                properties.unsafePushBack(iter->second);
                lookup.erase(iter);
            }
        }

        // Add the rest of without set order
        for (auto& prop : lookup)
        {
            properties.unsafePushBack(prop.second);
        }
    }
    else
    {
        for (auto& prop : lookup)
        {
            properties.unsafePushBack(prop.second);
        }
    }

    *list = properties.detach();
    return OPENDAQ_SUCCESS;
}

template <class PropObjInterface, class... Interfaces>
ErrCode GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::getOnPropertyValueWrite(IString* propertyName, IEvent** event)
{
    OPENDAQ_PARAM_NOT_NULL(propertyName);
    OPENDAQ_PARAM_NOT_NULL(event);

    StringPtr name = StringPtr::Borrow( propertyName);

    if (isChildProperty(name))
    {
        StringPtr subName;
        splitOnFirstDot(name, name, subName);

        BaseObjectPtr childProp;
        ErrCode errCode = getPropertyValueInternal(name, &childProp);
        OPENDAQ_RETURN_IF_FAILED(errCode);

        const auto childPropAsPropertyObject = childProp.template asPtr<IPropertyObject>(true);
        errCode = childPropAsPropertyObject->getOnPropertyValueWrite(subName, event);
        OPENDAQ_RETURN_IF_FAILED(errCode);
        return errCode;
    }

    Bool hasProp;
    ErrCode err = this->hasProperty(name, &hasProp);
    OPENDAQ_RETURN_IF_FAILED(err);

    if (!hasProp)
        return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_NOTFOUND, fmt::format(R"(Property "{}" does not exist)", name));

    PropertyInternalPtr prop = getUnboundProperty(name);
    if (prop.getReferencedPropertyUnresolved().assigned())
        return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_INVALID_OPERATION, fmt::format(R"(getOnPropertyValueWrite is not allowed for the reference properties "{}")", name));

    auto [it, _] = valueWriteEvents.try_emplace(name);
    *event = it->second.addRefAndReturn();
    return OPENDAQ_SUCCESS;
}

template <typename PropObjInterface, typename... Interfaces>
ErrCode GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::getOnPropertyValueRead(IString* propertyName, IEvent** event)
{
    OPENDAQ_PARAM_NOT_NULL(propertyName);
    OPENDAQ_PARAM_NOT_NULL(event);

    StringPtr name = StringPtr::Borrow(propertyName);

    if (isChildProperty(name))
    {
        StringPtr subName;
        splitOnFirstDot(name, name, subName);

        BaseObjectPtr childProp;
        ErrCode errCode = getPropertyValueInternal(name, &childProp);
        OPENDAQ_RETURN_IF_FAILED(errCode);

        const auto childPropAsPropertyObject = childProp.template asPtr<IPropertyObject>(true);
        errCode = childPropAsPropertyObject->getOnPropertyValueRead(subName, event);
        OPENDAQ_RETURN_IF_FAILED(errCode);
        return errCode;
    }

    Bool hasProp;
    ErrCode err = this->hasProperty(name, &hasProp);
    OPENDAQ_RETURN_IF_FAILED(err);

    if (!hasProp)
    {
        return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_NOTFOUND, fmt::format(R"(Property "{}" does not exist)", name));
    }

    PropertyInternalPtr prop = getUnboundProperty(name);
    if (prop.getReferencedPropertyUnresolved().assigned())
        return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_INVALID_OPERATION, fmt::format(R"(getOnPropertyValueRead is not allowed for the reference properties "{}")", name));

    auto [it, _] = valueReadEvents.try_emplace(name);
    *event = it->second.addRefAndReturn();
    return OPENDAQ_SUCCESS;
}

template <typename PropObjInterface, typename ... Interfaces>
ErrCode GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::getOnAnyPropertyValueWrite(IEvent** event)
{
    OPENDAQ_PARAM_NOT_NULL(event);
    
    *event = valueWriteEvents[AnyWriteEventName].addRefAndReturn();
    return OPENDAQ_SUCCESS;
}

template <typename PropObjInterface, typename ... Interfaces>
ErrCode GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::getOnAnyPropertyValueRead(IEvent** event)
{
    OPENDAQ_PARAM_NOT_NULL(event);
    
    *event = valueReadEvents[AnyReadEventName].addRefAndReturn();
    return OPENDAQ_SUCCESS;
}

template <typename PropObjInterface, typename... Interfaces>
ErrCode GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::beginUpdate()
{
    auto lock = getRecursiveConfigLock2();
    return beginUpdateInternal(true);
}

template <typename PropObjInterface, typename... Interfaces>
void GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::callBeginUpdateOnChildren()
{
    for (const auto& [_, propValue] : propValues)
    {
        const auto propObj = propValue.template asPtrOrNull<IPropertyObject>(true);
        if (!propObj.assigned())
            continue;

        auto freezable = propObj.template asPtrOrNull<IFreezable>(true);
        if (freezable.assigned() && freezable.isFrozen())
            continue;

        propObj.beginUpdate();
    }
}

template <typename PropObjInterface, typename... Interfaces>
void GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::callEndUpdateOnChildren()
{
    for (const auto& [_, propValue] : propValues)
    {
        const auto propObj = propValue.template asPtrOrNull<IPropertyObject>(true);
        if (!propObj.assigned())
            continue;

        auto freezable = propObj.template asPtrOrNull<IFreezable>(true);
        if (freezable.assigned() && freezable.isFrozen())
            continue;

        propObj.endUpdate();
    }
}

template <typename PropObjInterface, typename... Interfaces>
PropertyObjectPtr GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::getPropertyObjectParent()
{
    if (owner.assigned())
        return owner.getRef();

    return nullptr;
}

template <typename PropObjInterface, typename... Interfaces>
ErrCode GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::beginUpdateInternal(bool deep)
{
    if (frozen)
        return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_FROZEN);

    updateCount++;

    if (!deep)
        return OPENDAQ_SUCCESS;

    const ErrCode errCode = daqTry([this] { callBeginUpdateOnChildren(); });
    OPENDAQ_RETURN_IF_FAILED(errCode);
    return errCode;
}

template <typename PropObjInterface, typename... Interfaces>
ErrCode GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::endUpdateInternal(bool deep)
{
    if (updateCount == 0)
        return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_INVALIDSTATE, "The object is not in updating state");

    const auto newUpdateCount = --updateCount;

    if (newUpdateCount == 0)
    {
        const auto errCode = daqTry([this]
        {
            beginApplyUpdate();
            return OPENDAQ_SUCCESS;
        });

        OPENDAQ_RETURN_IF_FAILED(errCode);
    }

    if (deep)
    {
        const auto errCode = daqTry([this]
        {
            callEndUpdateOnChildren();
        });

        OPENDAQ_RETURN_IF_FAILED(errCode);
    }

    if (newUpdateCount == 0)
    {
        const ErrCode errCode = daqTry([this] 
        {
            endApplyUpdate();
            return OPENDAQ_SUCCESS;
        });
        OPENDAQ_RETURN_IF_FAILED(errCode);
        return errCode;
    }

    return OPENDAQ_SUCCESS;
}

template <typename PropObjInterface, typename... Interfaces>
ErrCode GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::getUpdatingInternal(Bool* updating)
{
    OPENDAQ_PARAM_NOT_NULL(updating);

    *updating = updateCount > 0 ? True : False;
    return OPENDAQ_SUCCESS;
}

template <typename PropObjInterface, typename ... Interfaces>
std::mutex* GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::getLocalMutex()
{
    // MutexImpl is the only IMutex; dynamic_cast fails across shared libraries where typeinfo is compared by address (Android)
    MutexImpl* mutexImpl = static_cast<MutexImpl*>(this->sync.getObject());
    return &mutexImpl->mutex;
}

template <typename PropObjInterface, typename... Interfaces>
void GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::beginApplyUpdate()
{
    beginApplyProperties(updatingPropsAndValues, isParentUpdating());
}

template <typename PropObjInterface, typename... Interfaces>
void GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::endApplyUpdate()
{
    UpdatingActions localUpdates = std::move(updatingPropsAndValues);
    UpdatingActions appliedUpdates;
    appliedUpdates.reserve(localUpdates.size());

    for (auto& [propName, action] : localUpdates)
    {
        StringPtr name = propName;
        ErrCode err;
        if (action.setValue)
        {
            err = setPropertyValueInternal(name, action.value, true, action.protectedAccess, false, true);
            checkErrorInfo(err);
        }
        else
        {
            err = clearPropertyValueInternal(name, action.protectedAccess, false, true);
            checkErrorInfo(err);
        }

        if (err != OPENDAQ_IGNORED)
        {
            PropertyPtr prop;
            getPropertyAndValueInternal(name, action.value, prop);
            appliedUpdates.emplace_back(name, action);
        }
    }

    endApplyProperties(appliedUpdates, isParentUpdating());
}

template <typename PropObjInterface, typename... Interfaces>
bool GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::isParentUpdating()
{
    bool parentUpdating;
    const auto parent = getPropertyObjectParent();
    if (!parent.assigned())
        return false;
    return parentUpdating = parent.template asPtr<IPropertyObjectInternal>(true).isUpdating();
}

template <typename PropObjInterface, typename... Interfaces>
void GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::onUpdatableUpdateEnd(const BaseObjectPtr& /* context */)
{
}

template <typename PropObjInterface, typename... Interfaces>
ErrCode GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::endUpdate()
{
    auto lock = getRecursiveConfigLock2();
    return endUpdateInternal(true);
}

template <typename PropObjInterface, typename... Interfaces>
ErrCode GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::getUpdating(Bool* updating)
{
    auto lock = getRecursiveConfigLock2();
    return getUpdatingInternal(updating);
}

template <typename PropObjInterface, typename... Interfaces>
ErrCode GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::getOnEndUpdate(IEvent** event)
{
    OPENDAQ_PARAM_NOT_NULL(event);

    *event = endUpdateEvent.addRefAndReturn();
    return OPENDAQ_SUCCESS;
}

template <typename PropObjInterface, typename... Interfaces>
ErrCode GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::getPermissionManager(IPermissionManager** permissionManager)
{
    OPENDAQ_PARAM_NOT_NULL(permissionManager);

    *permissionManager = this->permissionManager.addRefAndReturn();
    return OPENDAQ_SUCCESS;
}

template <typename PropObjInterface, typename... Interfaces>
ErrCode GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::findProperties(IList** properties, ISearchFilter* propertyFilter, ISearchFilter* /*componentFilter*/)
{
    OPENDAQ_PARAM_NOT_NULL(properties);

    // If no filter is provided, only visible properties directly belonging to the current object are returned.
    if (!propertyFilter)
        return getPropertiesInternal(false, true, properties, true);

    const ErrCode errCode = daqTry([&]
    {
        auto filterPtr = SearchFilterPtr::Borrow(propertyFilter);
        ListPtr<IProperty> allProperties;
        auto foundProperties = List<IProperty>();

        ErrCode errCode = getPropertiesInternal(true, true, &allProperties, true);
        OPENDAQ_RETURN_IF_FAILED(errCode);

        for (const auto& property : allProperties)
        {
            if (filterPtr.acceptsObject(property))
                foundProperties.pushBack(property);

            if (checkIsChildObjectProperty(property))
            {
                if (auto childPropertyObject = property.getValue().asPtrOrNull<IPropertyObject>();
                            childPropertyObject.assigned() && filterPtr.supportsInterface<IRecursiveSearch>())
                {
                    for (const auto& foundChildProperty : childPropertyObject.findProperties(filterPtr))
                        foundProperties.pushBack(foundChildProperty);
                }
            }
        }

        *properties = foundProperties.detach();
        return OPENDAQ_SUCCESS;
    });
    OPENDAQ_RETURN_IF_FAILED(errCode);
    return errCode;
}

template <typename PropObjInterface, typename... Interfaces>
Bool GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::checkIsReferenced(const StringPtr& referencedPropName,
                                                                                   const PropertyInternalPtr& prop)
{
    const auto refProp = prop.getReferencedPropertyUnresolved();
    if (!refProp.assigned())
        return false;
    
    for (auto propName : refProp.getPropertyReferences())
    {
        if (propName == referencedPropName)
        {
            return true;
        }
    }

    return false;
}

template <typename PropObjInterface, typename... Interfaces>
ErrCode GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::checkForReferencesInternal(IProperty* property, Bool* isReferenced)
{
    OPENDAQ_PARAM_NOT_NULL(isReferenced);
    *isReferenced = false;

    const ErrCode errCode = daqTry([&]()
    {
        const auto propPtr = PropertyPtr::Borrow(property);
        const auto name = propPtr.getName();

        if (objectClass.assigned())
        {
            for (const auto& prop : objectClass.getProperties(True))
            {
                if (*isReferenced = checkIsReferenced(name, prop); *isReferenced)
                    return OPENDAQ_SUCCESS;
            }
        }

        for (const auto& prop : localProperties)
        {
            if (*isReferenced = checkIsReferenced(name, prop.second); *isReferenced)
                return OPENDAQ_SUCCESS;
        }
        return OPENDAQ_SUCCESS;
    });
    OPENDAQ_RETURN_IF_FAILED(errCode, "Failed to check for references");
    return errCode;
}

template <typename PropObjInterface, typename... Interfaces>
ErrCode GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::checkForReferencesNoLock(IProperty* property, Bool* isReferenced)
{
    return checkForReferencesInternal(property, isReferenced);
}

template <typename PropObjInterface, typename... Interfaces>
ErrCode GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::checkForReferences(IProperty* property, Bool* isReferenced)
{
    auto lock = getRecursiveConfigLock2();
    return checkForReferencesNoLock(property, isReferenced);
}

template <typename PropObjInterface, typename... Interfaces>
ErrCode GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::enableCoreEventTrigger()
{
    auto lock = getRecursiveConfigLock2();

    coreEventMuted = false;

    for (auto& [propName, propValue] : propValues)
    {
        if (const auto & propObj = propValue.template asPtrOrNull<IPropertyObject>(true); propObj.assigned())
            configureClonedObj(propName, propObj);
    }

    return OPENDAQ_SUCCESS;
}

template <typename PropObjInterface, typename... Interfaces>
ErrCode GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::disableCoreEventTrigger()
{
    auto lock = getRecursiveConfigLock2();

    coreEventMuted = true;

    for (auto& item : propValues)
    {
        if (item.second.assigned())
        {
            const auto objInternal = item.second.template asPtrOrNull<IPropertyObjectInternal>();
            if (objInternal.assigned())
                objInternal.disableCoreEventTrigger();
        }
    }

    for (const auto& item : localProperties)
    {
        if (item.second.assigned())
        {
            const auto propInternal = item.second.template asPtr<IPropertyInternal>();
            if (propInternal.getValueTypeUnresolved() == ctObject)
            {
                const auto defaultVal = item.second.getDefaultValue();
                if (defaultVal.assigned())
                {
                    const auto objInternal = defaultVal.template asPtrOrNull<IPropertyObjectInternal>();
                    if (objInternal.assigned())
                        objInternal.disableCoreEventTrigger();
                }
            }
        }
    }

    return OPENDAQ_SUCCESS;
}

template <typename PropObjInterface, typename... Interfaces>
ErrCode GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::getCoreEventTrigger(IProcedure** trigger)
{
    OPENDAQ_PARAM_NOT_NULL(trigger);
    
    auto lock = getRecursiveConfigLock2();
    *trigger = this->triggerCoreEvent.addRefAndReturn();
    return OPENDAQ_SUCCESS;
}

template <typename PropObjInterface, typename... Interfaces>
ErrCode GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::setCoreEventTrigger(IProcedure* trigger)
{
    auto lock = getRecursiveConfigLock2();
    this->triggerCoreEvent = trigger;
    return OPENDAQ_SUCCESS;
}

template <typename PropObjInterface, typename... Interfaces>
ErrCode GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::clone(IPropertyObject** cloned)
{
    OPENDAQ_PARAM_NOT_NULL(cloned);

    const auto managerRef = manager.assigned() ? manager.getRef() : nullptr;
    PropertyObjectPtr obj = createWithImplementation<IPropertyObject, PropertyObjectImpl>(managerRef, this->className);

    const ErrCode errCode = daqTry([this, &obj, &cloned]()
    {
        auto lock = getRecursiveConfigLock2();
        auto implPtr = static_cast<PropertyObjectImpl*>(obj.getObject());
        implPtr->configureClonedMembers(valueWriteEvents,
                                        valueReadEvents,
                                        endUpdateEvent,
                                        triggerCoreEvent,
                                        localProperties,
                                        propValues,
                                        customOrder,
                                        permissionManager,
                                        corePropertyNames);
        // A clone keeps the strategy chosen for its source, so class default objects keep it on every instance
        obj.template asPtr<IPropertyObjectInternal>(true).setLockingStrategy(lockingStrategy);

        *cloned = obj.detach();
        return OPENDAQ_SUCCESS;
    });
    OPENDAQ_RETURN_IF_FAILED(errCode);
    return errCode;
}

template <typename PropObjInterface, typename... Interfaces>
ErrCode GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::setPath(IString* path)
{
    OPENDAQ_PARAM_NOT_NULL(path);

    auto lock = getRecursiveConfigLock2();
    if (this->path.getLength())
        return OPENDAQ_IGNORED;

    this->path = path;
    return OPENDAQ_SUCCESS;
}

template <typename PropObjInterface, typename ... Interfaces>
ErrCode GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::getPath(IString** path)
{
    OPENDAQ_PARAM_NOT_NULL(path);

    auto lock = getRecursiveConfigLock2();

    *path = this->path.addRefAndReturn();
    return OPENDAQ_SUCCESS;
}

template <typename PropObjInterface, typename... Interfaces>
ErrCode GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::isUpdating(Bool* updating)
{
    OPENDAQ_PARAM_NOT_NULL(updating);

    *updating = updateCount > 0 ? True : False;
    return OPENDAQ_SUCCESS;
}

template <typename PropObjInterface, typename... Interfaces>
ErrCode GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::hasUserReadAccess(IBaseObject* userContext, Bool* hasAccessOut)
{
    OPENDAQ_PARAM_NOT_NULL(hasAccessOut);
    *hasAccessOut = hasUserReadAccess(userContext, this->objPtr);
    return OPENDAQ_SUCCESS;
}

template <typename PropObjInterface, typename... Interfaces>
ErrCode GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::getLockGuard(ILockGuard** lockGuard)
{
    OPENDAQ_PARAM_NOT_NULL(lockGuard);

    return createObject<ILockGuard, LockGuardImpl, MutexPtr>(lockGuard, sync);
}

template <typename PropObjInterface, typename... Interfaces>
ErrCode GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::getRecursiveLockGuard(ILockGuard** lockGuard)
{
    OPENDAQ_PARAM_NOT_NULL(lockGuard);

    return createObject<ILockGuard, RecursiveLockGuardImpl, MutexPtr>(lockGuard, sync);
}

template <typename PropObjInterface, typename ... Interfaces>
ErrCode GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::setLockingStrategy(LockingStrategy strategy)
{
    // An owned object keeps its strategy; setting the one it has updates its mutex, which the update of its owner relies on
    if (strategy != lockingStrategy && this->owner.assigned() && this->owner.getRef().assigned())
        return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_INVALID_OPERATION, "Locking strategy can not be changed after owner is already assigned!");

    // An object that keeps its own lock is the mutex owner of everything below it, so nothing there changes
    if (strategy == LockingStrategy::OwnLock && lockingStrategy == LockingStrategy::OwnLock)
        return OPENDAQ_SUCCESS;

    this->lockingStrategy = strategy;
    IntegerPtr strategyIntPtr = static_cast<Int>(lockingStrategy);

    // A component has its parent from construction, so it locks its mutex owner's mutex before an instance enables its core events
    const ErrCode errCode = updateMutex();
    OPENDAQ_RETURN_IF_FAILED(errCode, "Failed to set the mutex of the object or of its children, the object is probably corrupt");
    return OPENDAQ_SUCCESS;
}

template <typename PropObjInterface, typename ... Interfaces>
ErrCode GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::getLockingStrategy(LockingStrategy* strategy)
{
    OPENDAQ_PARAM_NOT_NULL(strategy);

    *strategy = this->lockingStrategy;
    return OPENDAQ_SUCCESS;
}

template <typename PropObjInterface, typename ... Interfaces>
ErrCode GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::getMutex(IMutex** mutex)
{
    OPENDAQ_PARAM_NOT_NULL(mutex);

    *mutex = sync.addRefAndReturn();
    return OPENDAQ_SUCCESS;
}

template <typename PropObjInterface, typename ... Interfaces>
ErrCode GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::getMutexOwner(IPropertyObjectInternal** owner)
{
    OPENDAQ_PARAM_NOT_NULL(owner);
    
    PropertyObjectInternalPtr ownerPtr = getPropertyObjectParent();
    if (lockingStrategy == LockingStrategy::OwnLock || !ownerPtr.assigned())
    {
        *owner = objPtr.asPtr<IPropertyObjectInternal>().addRefAndReturn();
        return OPENDAQ_SUCCESS;
    }

    return ownerPtr->getMutexOwner(owner);
}

template <class PropObjInterface, class... Interfaces>
ErrCode GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::serializeCustomValues(ISerializer* /*serializer*/, bool /*forUpdate*/)
{
    return OPENDAQ_SUCCESS;
}

template <class PropObjInterface, class... Interfaces>
ErrCode GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::serializePropertyValue(const StringPtr& name,
                                                                                           const ObjectPtr<IBaseObject>& value,
                                                                                           ISerializer* serializer,
                                                                                           bool forUpdate)
{
    if (value.assigned())
    {
        if (forUpdate)
        {
            if (const auto updatable = value.asPtrOrNull<IUpdatable>(true); updatable.assigned())
            {
                OPENDAQ_RETURN_IF_FAILED(serializer->keyStr(name));
                OPENDAQ_RETURN_IF_FAILED(updatable->serializeForUpdate(serializer));
                return OPENDAQ_SUCCESS;
            }
        }

        if (const auto serializable = value.asPtrOrNull<ISerializable>(true); serializable.assigned())
        {
            OPENDAQ_RETURN_IF_FAILED(serializer->keyStr(name));
            OPENDAQ_RETURN_IF_FAILED(serializable->serialize(serializer));
        }
    }
    else
    {
        OPENDAQ_RETURN_IF_FAILED(serializer->keyStr(name));
        OPENDAQ_RETURN_IF_FAILED(serializer->writeNull());
    }

    return OPENDAQ_SUCCESS;
}

template <class PropObjInterface, class... Interfaces>
Int GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::getMinSerializerVersion(const StringPtr& /*propertyName*/)
{
    return 0;
}

template <class PropObjInterface, class... Interfaces>
ErrCode GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::serializeProperty(const PropertyPtr& property, ISerializer* serializer)
{
    const ErrCode errCode = daqTry([&property, &serializer]
    {
        ISerializable* serializable = property.as<ISerializable>(true);
        return serializable->serialize(serializer);
    });
    OPENDAQ_RETURN_IF_FAILED(errCode);
    return errCode;
}

template <class PropObjInterface, class... Interfaces>
ErrCode GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::serializePropertyValues(ISerializer* serializer, bool forUpdate)
{
    auto lock = getRecursiveConfigLock2();
    auto serializerPtr = SerializerPtr::Borrow(serializer);

    const auto numOfSerializablePropertyValues =
        std::count_if(propValues.begin(), propValues.end(), [](const std::pair<StringPtr, BaseObjectPtr>& keyValue) {
            return keyValue.second.supportsInterface<ISerializable>();
        });

    if (numOfSerializablePropertyValues == 0)
        return OPENDAQ_SUCCESS;

    const auto version = serializerPtr.getVersion();

    serializer->key("propValues");
    serializer->startObject();
    {
        std::map<StringPtr, BaseObjectPtr> sorted(propValues.begin(), propValues.end());

        // Serialize properties with explicit order
        for (auto&& propName : customOrder)
        {
            auto propValue = sorted.find(propName);
            if (propValue != sorted.cend())
            {
                if (!hasUserReadAccess(serializerPtr.getUser(), propValue->second) || version < getMinSerializerVersion(propName))
                    continue;

                ErrCode err = serializePropertyValue(propValue->first, propValue->second, serializer, forUpdate);
                OPENDAQ_RETURN_IF_FAILED(err);
                sorted.erase(propValue);
            }
        }

        // Serialize the rest of without set order
        for (auto&& propValue : sorted)
        {
            if (!hasUserReadAccess(serializerPtr.getUser(), propValue.second) || version < getMinSerializerVersion(propValue.first))
                continue;

            ErrCode err = serializePropertyValue(propValue.first, propValue.second, serializer, forUpdate);
            OPENDAQ_RETURN_IF_FAILED(err);
        }
    }

    serializer->endObject();

    return OPENDAQ_SUCCESS;
}

template <typename PropObjInterface, typename... Interfaces>
ErrCode GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::serializeLocalProperties(ISerializer* serializer)
{
    const ErrCode errCode = daqTry([&serializer, this]
    {
        auto lock = getRecursiveConfigLock2();
        if (localProperties.size() == 0)
            return OPENDAQ_NOTFOUND;

        auto serializerPtr = SerializerPtr::Borrow(serializer);
        const auto version = serializerPtr.getVersion();

        if (!customOrder.empty())
        {
            serializerPtr.key("propertyOrder");
            serializerPtr.startList();
            for (const auto& group : customOrder)
                if (version >= getMinSerializerVersion(group))
                    group.serialize(serializer);
            serializerPtr.endList();
        }

        serializerPtr.key("properties");
        serializerPtr.startList();
        for (const auto& prop : localProperties)
        {
            if (version < getMinSerializerVersion(prop.first))
                continue;

            bool isObjectProp = prop.second.template asPtr<IPropertyInternal>().getValueTypeUnresolved() == ctObject;
            if (isObjectProp && !hasUserReadAccess(serializerPtr.getUser(), prop.second.getDefaultValue()))
                continue;

            const ErrCode errCode = serializeProperty(prop.second, serializer);
            OPENDAQ_RETURN_IF_FAILED(errCode);
        }
        serializerPtr.endList();

        return OPENDAQ_SUCCESS;
    });
    OPENDAQ_RETURN_IF_FAILED(errCode);
    return errCode;
}

template <class PropObjInterface, class... Interfaces>
ErrCode GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::serialize(ISerializer* serializer)
{
    auto serializerPtr = SerializerPtr::Borrow(serializer);
    Bool hasAccess = false;
    ErrCode serializeErrCode = hasUserReadAccess(serializerPtr.getUser(), &hasAccess);

    OPENDAQ_RETURN_IF_FAILED(serializeErrCode);
    if (!hasAccess)
        return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_ACCESSDENIED);

    serializer->startTaggedObject(this);

    SERIALIZE_PROP_PTR(className)

    if (frozen)
    {
        serializer->key("frozen");
        serializer->writeBool(frozen);
    }

    serializeErrCode = serializeCustomValues(serializer, false);
    OPENDAQ_RETURN_IF_FAILED(serializeErrCode);

    serializeErrCode = serializePropertyValues(serializer, false);
    OPENDAQ_RETURN_IF_FAILED(serializeErrCode);

    serializeErrCode = serializeLocalProperties(serializer);
    OPENDAQ_RETURN_IF_FAILED(serializeErrCode);

    serializer->endObject();
    return OPENDAQ_SUCCESS;
}

template <typename PropObjInterface, typename... Interfaces>
template <class F>
PropertyObjectPtr GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::DeserializePropertyObject(
    const SerializedObjectPtr& serialized, const BaseObjectPtr& context, const FunctionPtr& factoryCallback, F&& f)
{
    StringPtr className;
    if (serialized.hasKey("className"))
        className = serialized.readString("className");

    Bool isFrozen{};
    if (serialized.hasKey("frozen"))
        isFrozen = serialized.readBool("frozen");

    PropertyObjectPtr propObjPtr = f(serialized, context, className);

    DeserializePropertyOrder(serialized, context, factoryCallback, propObjPtr);

    DeserializeLocalProperties(serialized, context, factoryCallback, propObjPtr);

    DeserializePropertyValues(serialized, context, factoryCallback, propObjPtr);

    if (isFrozen)
    {
        const auto freezable = propObjPtr.asPtrOrNull<IFreezable>(true);
        if (freezable.assigned())
            freezable.freeze();
    }

    return propObjPtr;
}

// static
template <class PropObjInterface, class... Interfaces>
ErrCode GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::Deserialize(ISerializedObject* serialized,
                                                                                IBaseObject* context,
                                                                                IFunction* factoryCallback,
                                                                                IBaseObject** obj)
{
    OPENDAQ_PARAM_NOT_NULL(serialized);
    OPENDAQ_PARAM_NOT_NULL(obj);

    const ErrCode errCode = daqTry([&serialized, &context, &factoryCallback, &obj]
    {
        *obj = DeserializePropertyObject(serialized,
                                         context,
                                         factoryCallback,
                                         [](const SerializedObjectPtr&, const BaseObjectPtr& context, const StringPtr& className) 
                                            {
                                                const TypeManagerPtr objManager = context.asOrNull<ITypeManager>();
                                                if (objManager.assigned())
                                                    return PropertyObject(objManager, className);
                                                return PropertyObject();
                                            }).detach();
    });
    OPENDAQ_RETURN_IF_FAILED(errCode);
    return errCode;
}

template <class PropObjInterface, class... Interfaces>
void GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::DeserializePropertyValues(const SerializedObjectPtr& serialized,
                                                                                           const BaseObjectPtr& context,
                                                                                           const FunctionPtr& factoryCallback,
                                                                                           PropertyObjectPtr& propObjPtr)
{
    const auto hasKeyStr = String("propValues");

    if (!serialized.hasKey(hasKeyStr))
        return;

    const auto propValues = serialized.readSerializedObject("propValues");

    const auto keys = propValues.getKeys();

    if (keys.getCount() == 0)
        return;

    const auto protectedPropObjPtr = propObjPtr.asPtr<IPropertyObjectProtected>(true);

    for (const auto& key : keys)
    {
        const auto propValue = propValues.readObject(key, context, factoryCallback);
        protectedPropObjPtr.setProtectedPropertyValue(key, propValue);
    }
}

template <class PropObjInterface, class... Interfaces>
void GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::DeserializePropertyOrder(const SerializedObjectPtr& serialized,
                                                                                          const BaseObjectPtr& context,
                                                                                          const FunctionPtr& /*factoryCallback*/,
                                                                                          PropertyObjectPtr& propObjPtr)
{
    const auto keyStr = String("propertyOrder");
    const auto hasKey = serialized.hasKey(keyStr);

    if (!IsTrue(hasKey))
        return;

    const auto propertyOrder = serialized.readList<IString>(keyStr, context);
    if (!propertyOrder.assigned())
        return;

    propObjPtr.setPropertyOrder(propertyOrder.toVector());
}

template <class PropObjInterface, class... Interfaces>
void GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::DeserializeLocalProperties(const SerializedObjectPtr& serialized,
                                                                                            const BaseObjectPtr& context,
                                                                                            const FunctionPtr& factoryCallback,
                                                                                            PropertyObjectPtr& propObjPtr)
{
    const auto keyStr = String("properties");

    const auto hasKey = serialized.hasKey(keyStr);

    if (!IsTrue(hasKey))
        return;

    const auto propertyList = serialized.readSerializedList(keyStr);

    for (SizeT i = 0; i < propertyList.getCount(); i++)
    {
        const PropertyPtr prop = propertyList.readObject(context, factoryCallback);
        const auto propName = prop.getName();

        if (!propObjPtr.hasProperty(propName))
        {
            propObjPtr.addProperty(prop);
        }
    }
}

template <class PropObjInterface, class... Interfaces>
ErrCode GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::getSerializeId(ConstCharPtr* id) const
{
    *id = SerializeId();
    return OPENDAQ_SUCCESS;
}

template <class PropObjInterface, class... Interfaces>
ErrCode GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::toString(CharPtr* str)
{
    if (str == nullptr)
    {
        return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_ARGUMENT_NULL, "Parameter must not be null");
    }

    std::ostringstream stream;
    stream << "PropertyObject";

    if (className.assigned())
        stream << " {" << className << "}";

    return daqDuplicateCharPtr(stream.str().c_str(), str);
}

template <class PropObjInterface, class... Interfaces>
ConstCharPtr GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::SerializeId()
{
    return "PropertyObject";
}

template <class PropObjInterface, class... Interfaces>
WeakRefPtr<IPropertyObject> GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::getOwner() const
{
    return owner;
}

template <class PropObjInterface, class... Interfaces>
ErrCode GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::setOwner(IPropertyObject* newOwner)
{
    if (getPropertyObjectParent() == newOwner)
        return OPENDAQ_IGNORED;

    const auto oldParent = getPropertyObjectParent();
    this->owner = newOwner;

    // A detached object keeps its mutex, as other threads may still lock it; a component's mutex follows its parent, not its owner
    const bool parentChanged = getPropertyObjectParent().getObject() != oldParent.getObject();
    if (newOwner != nullptr && parentChanged && lockingStrategy != LockingStrategy::OwnLock)
        OPENDAQ_RETURN_IF_FAILED(updateMutex());

    PermissionManagerPtr parentManager;
    if (newOwner != nullptr)
    {
        auto newOwnerPtr = PropertyObjectPtr::Borrow(newOwner);
        parentManager = newOwnerPtr.getPermissionManager();
    }

    this->permissionManager.template asPtr<IPermissionManagerInternal>(true).setParent(parentManager);
    return OPENDAQ_SUCCESS;
}

template <class PropObjInterface, typename... Interfaces>
ErrCode GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::freeze()
{
    if (frozen)
        return OPENDAQ_IGNORED;

    frozen = true;
    return OPENDAQ_SUCCESS;
}

template <class PropObjInterface, typename... Interfaces>
ErrCode GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::isFrozen(Bool* isFrozen) const
{
    OPENDAQ_PARAM_NOT_NULL(isFrozen);

    *isFrozen = frozen;
    return OPENDAQ_SUCCESS;
}

template <class PropObjInterface, class... Interfaces>
ErrCode GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::hasProperty(IString* propertyName, Bool* hasProperty)
{
    return hasPropertyInternal(propertyName, hasProperty, true);
}

template <class PropObjInterface, class... Interfaces>
ErrCode GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::hasPropertyNoLock(IString* propertyName, Bool* hasProperty)
{
    return hasPropertyInternal(propertyName, hasProperty, false);
}

template <class PropObjInterface, class... Interfaces>
ErrCode GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::hasPropertyInternal(IString* propertyName, Bool* hasProperty, bool lock)
{
    OPENDAQ_PARAM_NOT_NULL(propertyName);
    OPENDAQ_PARAM_NOT_NULL(hasProperty);

    LockGuardPtr lockGuard;
    if (lock)
        OPENDAQ_RETURN_IF_FAILED(getRecursiveLockGuard(&lockGuard));

    auto propName = StringPtr::Borrow(propertyName);

    if (isChildProperty(propName))
    {
        BaseObjectPtr val;
        StringPtr childStr;
        splitOnLastDot(propName, propName, childStr);

        ErrCode err = getPropertyValueInternal(propName, &val);
        OPENDAQ_RETURN_IF_FAILED_EXCEPT(err, OPENDAQ_ERR_NOTFOUND, fmt::format(R"(Failed to retrieve child object with name {})", propName));
        if (err == OPENDAQ_ERR_NOTFOUND)
        {
            *hasProperty = False;
            return OPENDAQ_SUCCESS;
        }

        PropertyObjectPtr obj = val.asPtrOrNull<IPropertyObject>(true);
        if (!obj.assigned())
        {
            *hasProperty = False;
            return OPENDAQ_SUCCESS;
        }

        // Our lock is held here; it covers a child that shares our mutex, any other child is read through its locking method
        if (sharesLock(val))
            return obj.template asPtr<IPropertyObjectInternal>(true)->hasPropertyNoLock(childStr, hasProperty);
        return obj->hasProperty(childStr, hasProperty);
    }
    
    if (localProperties.find(propertyName) != localProperties.cend())
    {
        *hasProperty = true;
        return OPENDAQ_SUCCESS;
    }

    if (objectClass.assigned())
    {
        try
        {
            *hasProperty = objectClass.hasProperty(propertyName);
            if (*hasProperty)
                return OPENDAQ_SUCCESS;
        }
        catch (...)
        {
        }
    }

    *hasProperty = False;
    return OPENDAQ_SUCCESS;
}

template <class PropObjInterface, class... Interfaces>
ErrCode GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::setPropertyFromSerialized(const StringPtr& propName,
                                                                                              const PropertyObjectPtr& propObj,
                                                                                              const SerializedObjectPtr& serialized,
                                                                                              const TypeManagerPtr& typeManager)
{
    if (!serialized.assigned())
    {
        return propObj->clearPropertyValue(propName);
    }

    BaseObjectPtr propValue;

    switch (serialized.getType(propName))
    {
        case ctBool:
            propValue = serialized.readBool(propName);
            break;
        case ctInt:
            propValue = serialized.readInt(propName);
            break;
        case ctFloat:
            propValue = serialized.readFloat(propName);
            break;
        case ctString:
            propValue = serialized.readString(propName);
            break;
        case ctList:
            propValue = serialized.readList<IBaseObject>(propName, typeManager);
            break;
        case ctDict:
        case ctRatio:
        case ctStruct:
        case ctObject:
        {
            const auto obj = propObj.getPropertyValue(propName);
            if (const auto updatable = obj.asPtrOrNull<IUpdatable>(true); updatable.assigned())
            {
                const auto serializedNestedObj = serialized.readSerializedObject(propName);
                return updatable->updateInternal(serializedNestedObj, typeManager);
            }

            propValue = serialized.readObject(propName, typeManager);
            break;
        }
        case ctProc:
        case ctBinaryData:
        case ctFunc:
        case ctComplexNumber:
        case ctEnumeration:
        case ctUndefined:
            return OPENDAQ_SUCCESS;
    }

    return propObj.as<IPropertyObjectProtected>(true)->setProtectedPropertyValue(propName, propValue);
}

template <typename PropObjInterface, typename... Interfaces>
void GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::endApplyProperties(const UpdatingActions& propsAndValues,
                                                                                    bool parentUpdating)
{
    auto list = List<IString>();
    auto dict = Dict<IString, IBaseObject>();
    for (const auto& [propName, action] : propsAndValues)
    {
        list.pushBack(propName);
        dict.set(propName, action.value);
    }

    if (endUpdateEvent.hasListeners())
    {
        auto args = EndUpdateEventArgs(list, parentUpdating);
        endUpdateEvent(objPtr, args);
    }

    if (dict.getCount() > 0)
        triggerCoreEventInternal(CoreEventArgsPropertyObjectUpdateEnd(objPtr, dict, path));
}

template <typename PropObjInterface, typename... Interfaces>
void GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::beginApplyProperties(const UpdatingActions& /* propsAndValues */,
                                                                                      bool /* parentUpdating */)
{
}

template <class PropObjInterface, class... Interfaces>
ErrCode GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::updateObjectProperties(const PropertyObjectPtr& propObj,
                                                                                           const SerializedObjectPtr& serialized,
                                                                                           const ListPtr<IProperty>& props)
{
    SerializedObjectPtr serializedProps;

    if (serialized.hasKey("propValues"))
        serializedProps = serialized.readSerializedObject("propValues");

    for (const auto& prop : props)
    {
        const auto propName = prop.getName();

        const auto propInternal = prop.asPtrOrNull<IPropertyInternal>(true);
        if (propInternal.assigned())
        {
            if (propInternal.getReferencedPropertyUnresolved().assigned())
                continue;
            const auto valueTypeUnresolved = propInternal.getValueTypeUnresolved();
            if (valueTypeUnresolved == CoreType::ctFunc || valueTypeUnresolved == CoreType::ctProc)
                continue;
        }

        if (!serializedProps.assigned() || !serializedProps.hasKey(propName))
        {
            // The object sets its object-typed core properties itself, so a payload without one was written before it existed
            if (prop.getValueType() == ctObject)
            {
                bool isCoreProperty;
                {
                    auto lock = getRecursiveConfigLock2();
                    isCoreProperty = corePropertyNames.count(propName) > 0;
                }
                if (isCoreProperty)
                    continue;
            }

            const auto err = propObj.as<IPropertyObjectProtected>(true)->clearProtectedPropertyValue(propName);
            OPENDAQ_RETURN_IF_FAILED_EXCEPT(err, OPENDAQ_ERR_INVALID_OPERATION);
            continue;
        }

        auto typeManager = manager.assigned() ? manager.getRef() : nullptr;
        const auto err = setPropertyFromSerialized(propName, propObj, serializedProps, typeManager);
        OPENDAQ_RETURN_IF_FAILED(err);
    }

    return OPENDAQ_SUCCESS;
}

template <typename PropObjInterface, typename... Interfaces>
bool GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::hasUserReadAccess(const BaseObjectPtr& userContext,
                                                                                   const BaseObjectPtr& obj)
{
    if (!obj.assigned())
        return true;

    auto objPtr = obj.asPtrOrNull<IPropertyObject>(true);
    if (!objPtr.assigned())
        return true;

    auto userPtr = userContext.asPtrOrNull<IUser>(true);
    if (!userPtr.assigned())
        return true;

    return objPtr.getPermissionManager().isAuthorized(userPtr, Permission::Read);
}

template <class PropObjInterface, class... Interfaces>
ErrCode GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::updateInternal(ISerializedObject* obj, IBaseObject* /* context */)
{
    OPENDAQ_PARAM_NOT_NULL(obj);

    // Don't fail the upgrade if frozen just skip it
    // TODO: Check if upgrade should be allowed
    if (frozen)
        return OPENDAQ_IGNORED;

    const auto serialized = SerializedObjectPtr::Borrow(obj);

    ListPtr<IProperty> allProps;
    ErrCode errCode = getPropertiesInternal(True, False, &allProps, true);
    OPENDAQ_RETURN_IF_FAILED(errCode, "Failed to get properties");

    errCode = updateObjectProperties(this->thisInterface(), serialized, allProps);
    OPENDAQ_RETURN_IF_FAILED(errCode, "Failed to update object properties");
    return errCode;
}

template <class PropObjInterface, typename... Interfaces>
ErrCode GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::update(ISerializedObject* obj, IBaseObject* /* config */)
{
    if (frozen)
        return OPENDAQ_IGNORED;

    OPENDAQ_RETURN_IF_FAILED(beginUpdate());

    const ErrCode errCode = updateInternal(obj, nullptr);

    const ErrCode endUpdateErrCode = endUpdate();
    if (OPENDAQ_FAILED(endUpdateErrCode))
    {
        if (OPENDAQ_FAILED(errCode))
            daqClearErrorInfo();
        else
            OPENDAQ_RETURN_IF_FAILED(endUpdateErrCode);
    }
    return errCode;
}

template <typename PropObjInterface, typename... Interfaces>
ErrCode GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::serializeForUpdate(ISerializer* serializer)
{
    serializer->startTaggedObject(this);

    SERIALIZE_PROP_PTR(className)

    if (frozen)
    {
        serializer->key("frozen");
        serializer->writeBool(frozen);
    }

    ErrCode errCode = serializeCustomValues(serializer, true);
    OPENDAQ_RETURN_IF_FAILED(errCode);

    errCode = serializePropertyValues(serializer, true);
    OPENDAQ_RETURN_IF_FAILED(errCode);

    serializer->endObject();
    return OPENDAQ_SUCCESS;
}

template <typename PropObjInterface, typename... Interfaces>
ErrCode GenericPropertyObjectImpl<PropObjInterface, Interfaces...>::updateEnded(IBaseObject* context)
{
    auto contextPtr = BaseObjectPtr::Borrow(context);
    const ErrCode errCode = daqTry([this, &contextPtr] { onUpdatableUpdateEnd(contextPtr); });
    OPENDAQ_RETURN_IF_FAILED(errCode);
    return errCode;
}

OPENDAQ_REGISTER_DESERIALIZE_FACTORY(PropertyObjectImpl)

END_NAMESPACE_OPENDAQ
