#include <opendaq/add_streaming_options_impl.h>
#include <opendaq/add_streaming_config_impl.h>
#include <coreobjects/property_factory.h>
#include <coreobjects/eval_value_factory.h>
#include <opendaq/streaming_type_utils.h>
#include <algorithm>

BEGIN_NAMESPACE_OPENDAQ

namespace add_streaming_options
{
static const char* StreamingType = "StreamingType";
static const char* StreamingTopology = "StreamingTopology";
static const char* NestedStreamingReuse = "NestedStreamingReuse";
static const char* NestedStreamingFallback = "NestedStreamingFallback";

static const char* PropValuesKey = "propValues";

StringPtr toString(daq::StreamingTopology topology)
{
    switch (topology)
    {
        case daq::StreamingTopology::MinHops:
            return "MinHops";
        case daq::StreamingTopology::MinConnections:
            return "MinConnections";
    }

    DAQ_THROW_EXCEPTION(InvalidParameterException, "Unknown streaming topology {}", static_cast<Int>(topology));
}

DictPtr<Int, IString> streamingTopologyNames()
{
    auto names = Dict<Int, IString>();
    for (const auto topology : {daq::StreamingTopology::MinHops, daq::StreamingTopology::MinConnections})
        names.set(static_cast<Int>(topology), toString(topology));
    return names;
}

DictPtr<Int, IString> nestedStreamingReuseNames()
{
    auto names = Dict<Int, IString>();
    names.set(static_cast<Int>(daq::NestedStreamingReuse::Defaults), "Defaults");
    names.set(static_cast<Int>(daq::NestedStreamingReuse::Settings), "Settings");
    names.set(static_cast<Int>(daq::NestedStreamingReuse::SettingsAndAuthentication), "SettingsAndAuthentication");
    return names;
}
}

AddStreamingOptionsImpl::AddStreamingOptionsImpl(const DictPtr<IString, IStreamingType>& streamingTypes,
                                                 const ListPtr<IServerCapability>& capabilities,
                                                 const DeviceTypePtr& deviceType)
    : Super()
{
    const auto listedTypes = streamingTypes.assigned() ? streamingTypes : Dict<IString, IStreamingType>();
    const bool inheritOffered = findLinkedStreamingType(listedTypes, deviceType).assigned();
    auto selectionValues = List<IString>(streaming_selection::None, streaming_selection::Auto);
    if (inheritOffered)
        selectionValues.pushBack(streaming_selection::Inherit);
    for (const auto& [typeId, streamingType] : listedTypes)
    {
        if (isStreamingTypeIdReserved(typeId))
            DAQ_THROW_EXCEPTION(InvalidParameterException, R"(Streaming type ID "{}" is reserved)", typeId);

        selectionValues.pushBack(typeId);
    }

    const auto addOptionsProperty = [this](const PropertyBuilderPtr& builder)
    {
        builder.setVisible(EvalValue(fmt::format("${} != '{}'", add_streaming_options::StreamingType, streaming_selection::None)));
        checkErrorInfo(Super::addProperty(builder.build()));
    };

    Super::addProperty(StringPropertyBuilder(add_streaming_options::StreamingType, DefaultStreamingType)
                           .setSelectionValues(selectionValues)
                           .build());
    addOptionsProperty(SparseSelectionPropertyBuilder(add_streaming_options::StreamingTopology,
                                                      add_streaming_options::streamingTopologyNames(),
                                                      static_cast<Int>(DefaultStreamingTopology)));
    const auto typeSelected = fmt::format("(${0} != '{1}') && (${0} != '{2}')",
                                          add_streaming_options::StreamingType,
                                          streaming_selection::None,
                                          streaming_selection::Auto);
    Super::addProperty(SparseSelectionPropertyBuilder(add_streaming_options::NestedStreamingReuse,
                                                      add_streaming_options::nestedStreamingReuseNames(),
                                                      static_cast<Int>(NestedStreamingReuse::Settings))
                           .setVisible(EvalValue(typeSelected))
                           .build());
    Super::addProperty(
        BoolPropertyBuilder(add_streaming_options::NestedStreamingFallback, true).setVisible(EvalValue(typeSelected)).build());

    for (const auto& [typeId, streamingType] : listedTypes)
    {
        const auto config = createWithImplementation<IAddStreamingConfig, AddStreamingConfigImpl>(streamingType, capabilities);
        const auto visible = EvalValue(fmt::format("${} == '{}'", add_streaming_options::StreamingType, typeId));
        Super::addProperty(ObjectPropertyBuilder(typeId, config).setVisible(visible).build());
    }

    // Auto stays the property default, so a saved config without a selection loads as Auto
    if (inheritOffered)
        checkErrorInfo(setStreamingType(String(streaming_selection::Inherit)));
}

AddStreamingOptionsImpl::AddStreamingOptionsImpl(Partial)
    : Super()
{
}

ErrCode AddStreamingOptionsImpl::getAvailableStreamingConfigs(IDict** configs)
{
    OPENDAQ_PARAM_NOT_NULL(configs);

    return daqTry([&]
    {
        auto dict = Dict<IString, IAddStreamingConfig>();
        for (const auto& typeId : offeredTypeIds())
            dict.set(typeId, getConfig(typeId));

        *configs = dict.detach();
    });
}

ErrCode AddStreamingOptionsImpl::getStreamingType(IString** typeId)
{
    OPENDAQ_PARAM_NOT_NULL(typeId);

    return daqTry([&]
    {
        StringPtr id = objPtr.getPropertyValue(add_streaming_options::StreamingType);
        *typeId = (id == streaming_selection::None) ? nullptr : id.detach();
    });
}

ErrCode AddStreamingOptionsImpl::setStreamingType(IString* typeId)
{
    const StringPtr id = typeId;
    const StringPtr value = (id.assigned() && id.getLength() > 0) ? id : StringPtr(streaming_selection::None);
    return Super::setPropertyValue(String(add_streaming_options::StreamingType), value);
}

ErrCode AddStreamingOptionsImpl::getStreamingConfig(IAddStreamingConfig** config)
{
    OPENDAQ_PARAM_NOT_NULL(config);

    return daqTry([&]
    {
        StringPtr id;
        checkErrorInfo(getStreamingType(&id));
        *config = (id.assigned() && !streaming_selection::isPseudoTypeId(id)) ? getConfig(id).detach() : nullptr;
    });
}

ErrCode AddStreamingOptionsImpl::getStreamingTopology(StreamingTopology* topology)
{
    OPENDAQ_PARAM_NOT_NULL(topology);

    return daqTry([&]
    {
        const Int value = objPtr.getPropertyValue(add_streaming_options::StreamingTopology);
        *topology = static_cast<StreamingTopology>(value);
    });
}

ErrCode AddStreamingOptionsImpl::setStreamingTopology(StreamingTopology topology)
{
    return Super::setPropertyValue(String(add_streaming_options::StreamingTopology), Integer(static_cast<Int>(topology)));
}

ErrCode AddStreamingOptionsImpl::getNestedStreamingReuse(NestedStreamingReuse* reuse)
{
    OPENDAQ_PARAM_NOT_NULL(reuse);

    return daqTry([&]
    {
        const Int value = objPtr.getPropertyValue(add_streaming_options::NestedStreamingReuse);
        *reuse = static_cast<NestedStreamingReuse>(value);
    });
}

ErrCode AddStreamingOptionsImpl::setNestedStreamingReuse(NestedStreamingReuse reuse)
{
    return Super::setPropertyValue(String(add_streaming_options::NestedStreamingReuse), Integer(static_cast<Int>(reuse)));
}

ErrCode AddStreamingOptionsImpl::getNestedStreamingFallback(Bool* fallback)
{
    OPENDAQ_PARAM_NOT_NULL(fallback);

    return daqTry([&]
    {
        *fallback = objPtr.getPropertyValue(add_streaming_options::NestedStreamingFallback);
    });
}

ErrCode AddStreamingOptionsImpl::setNestedStreamingFallback(Bool fallback)
{
    return Super::setPropertyValue(String(add_streaming_options::NestedStreamingFallback), Boolean(fallback));
}

ErrCode AddStreamingOptionsImpl::clone(IPropertyObject** cloned)
{
    OPENDAQ_PARAM_NOT_NULL(cloned);

    return daqTry([&]
    {
        auto lock = getRecursiveConfigLock2();
        auto obj = createWithImplementation<IPropertyObject, AddStreamingOptionsImpl>(Partial());
        dynamic_cast<AddStreamingOptionsImpl*>(obj.getObject())->configureClonedMembers(getCloneParameters());
        *cloned = obj.detach();
    });
}

ErrCode AddStreamingOptionsImpl::updateInternal(ISerializedObject* obj, IBaseObject* context)
{
    OPENDAQ_PARAM_NOT_NULL(obj);

    Bool isFrozenObj;
    OPENDAQ_RETURN_IF_FAILED(isFrozen(&isFrozenObj));
    if (isFrozenObj)
        return OPENDAQ_IGNORED;

    return daqTry([&]
    {
        const auto saved = SerializedObjectPtr::Borrow(obj);
        if (!saved.hasKey(add_streaming_options::PropValuesKey))
        {
            checkErrorInfo(Super::clearPropertyValue(String(add_streaming_options::StreamingType)));
            checkErrorInfo(Super::clearPropertyValue(String(add_streaming_options::StreamingTopology)));
            checkErrorInfo(Super::clearPropertyValue(String(add_streaming_options::NestedStreamingReuse)));
            checkErrorInfo(Super::clearPropertyValue(String(add_streaming_options::NestedStreamingFallback)));
            return;
        }

        const auto values = saved.readSerializedObject(add_streaming_options::PropValuesKey);

        // A saved Inherit that isn't offered here loads as Auto
        auto selected = SavedStreamingType(saved);
        if (selected == streaming_selection::Inherit && !isSelectable(selected))
            selected = streaming_selection::Auto;
        checkErrorInfo(setStreamingType(isSelectable(selected) ? selected : nullptr));

        if (values.hasKey(add_streaming_options::StreamingTopology))
            checkErrorInfo(setStreamingTopology(static_cast<StreamingTopology>(values.readInt(add_streaming_options::StreamingTopology))));
        else
            checkErrorInfo(Super::clearPropertyValue(String(add_streaming_options::StreamingTopology)));

        if (values.hasKey(add_streaming_options::NestedStreamingReuse))
            checkErrorInfo(Super::setPropertyValue(String(add_streaming_options::NestedStreamingReuse),
                                                   Integer(values.readInt(add_streaming_options::NestedStreamingReuse))));
        else
            checkErrorInfo(Super::clearPropertyValue(String(add_streaming_options::NestedStreamingReuse)));

        if (values.hasKey(add_streaming_options::NestedStreamingFallback))
            checkErrorInfo(Super::setPropertyValue(String(add_streaming_options::NestedStreamingFallback),
                                                   Boolean(values.readBool(add_streaming_options::NestedStreamingFallback))));
        else
            checkErrorInfo(Super::clearPropertyValue(String(add_streaming_options::NestedStreamingFallback)));

        for (const auto& typeId : offeredTypeIds(true))
        {
            if (!values.hasKey(typeId))
                continue;

            const auto streamingConfig = objPtr.getPropertyValue(typeId).asPtr<IUpdatable>();
            checkErrorInfo(streamingConfig->updateInternal(values.readSerializedObject(typeId), context));
        }
    });
}

ErrCode AddStreamingOptionsImpl::serializePropertyValue(const StringPtr& name,
                                                        const ObjectPtr<IBaseObject>& value,
                                                        ISerializer* serializer,
                                                        bool forUpdate)
{
    if (!forUpdate || !value.supportsInterface<IAddStreamingConfig>())
        return Super::serializePropertyValue(name, value, serializer, forUpdate);

    StringPtr selected;
    OPENDAQ_RETURN_IF_FAILED(getStreamingType(&selected));
    if (name != selected)
        return OPENDAQ_SUCCESS;

    return Super::serializePropertyValue(name, value, serializer, forUpdate);
}

ErrCode AddStreamingOptionsImpl::getSerializeId(ConstCharPtr* id) const
{
    OPENDAQ_PARAM_NOT_NULL(id);

    *id = SerializeId();
    return OPENDAQ_SUCCESS;
}

ConstCharPtr AddStreamingOptionsImpl::SerializeId()
{
    return "AddStreamingOptions";
}

ErrCode AddStreamingOptionsImpl::Deserialize(ISerializedObject* serialized,
                                             IBaseObject* context,
                                             IFunction* factoryCallback,
                                             IBaseObject** obj)
{
    OPENDAQ_PARAM_NOT_NULL(serialized);
    OPENDAQ_PARAM_NOT_NULL(obj);

    return daqTry([&]
    {
        const auto createOptions = [](const SerializedObjectPtr&, const BaseObjectPtr&, const StringPtr&)
        {
            return createWithImplementation<IAddStreamingOptions, AddStreamingOptionsImpl>(Partial());
        };

        *obj = Super::DeserializePropertyObject(serialized, context, factoryCallback, createOptions).detach();
    });
}

StringPtr AddStreamingOptionsImpl::SavedStreamingType(const SerializedObjectPtr& saved)
{
    if (!saved.hasKey(add_streaming_options::PropValuesKey))
        return DefaultStreamingType;

    const auto values = saved.readSerializedObject(add_streaming_options::PropValuesKey);
    if (!values.hasKey(add_streaming_options::StreamingType))
        return DefaultStreamingType;

    return values.readString(add_streaming_options::StreamingType);
}

ListPtr<IString> AddStreamingOptionsImpl::offeredTypeIds(bool withConfig)
{
    const ListPtr<IString> selectionValues = objPtr.getProperty(add_streaming_options::StreamingType).getSelectionValues();
    auto typeIds = List<IString>();
    for (const auto& typeId : selectionValues)
    {
        if (!streaming_selection::isPseudoTypeId(typeId) && (!withConfig || getConfig(typeId).assigned()))
            typeIds.pushBack(typeId);
    }

    return typeIds;
}

AddStreamingConfigPtr AddStreamingOptionsImpl::getConfig(const StringPtr& typeId)
{
    if (!objPtr.hasProperty(typeId))
        return nullptr;

    return objPtr.getPropertyValue(typeId).asPtrOrNull<IAddStreamingConfig>();
}

bool AddStreamingOptionsImpl::isSelectable(const StringPtr& typeId)
{
    const ListPtr<IString> selectionValues = objPtr.getProperty(add_streaming_options::StreamingType).getSelectionValues();
    return std::find(selectionValues.begin(), selectionValues.end(), typeId) != selectionValues.end();
}

OPENDAQ_REGISTER_DESERIALIZE_FACTORY(AddStreamingOptionsImpl)

END_NAMESPACE_OPENDAQ
