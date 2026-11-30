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
#include <coreobjects/property_factory.h>
#include <coreobjects/property_object_factory.h>
#include <coreobjects/property_object_ptr.h>
#include <coreobjects/property_object_protected_ptr.h>
#include <coretypes/exceptions.h>
#include <opendaq/container_utils.h>
#include <opendaq/transport_selection_properties.h>
#include <opendaq/transport_option_ptr.h>
#include <opendaq/transport_selection_utils.h>
#include <algorithm>
#include <string>

BEGIN_NAMESPACE_OPENDAQ

// The transport selection that AddDeviceConfigImpl and AddStreamingConfigImpl share.
// The selection is the `TransportOption` and `Port` properties that the module declares in the type config.
namespace add_config
{

inline constexpr const char* AvailableTransportOptionsProperty = "AvailableTransportOptions";
inline constexpr const char* TypeConfigProperty = "TypeConfig";

inline PropertyObjectPtr TypeConfigOf(const PropertyObjectPtr& config)
{
    return config.getPropertyValue(TypeConfigProperty);
}

inline void FreezeAvailableTransportOptions(const PropertyObjectPtr& config)
{
    config.getPropertyValue(AvailableTransportOptionsProperty).freeze();
}

inline PropertyObjectPtr AvailableTransportOptionsObject(const DictPtr<IString, ITransportOption>& options)
{
    auto container = PropertyObject();
    for (const auto& [id, option] : options)
    {
        std::string name = id;
        name.erase(std::remove_if(name.begin(), name.end(), [](char c) { return c == '/' || c == '.' || c == '[' || c == ']'; }),
                   name.end());
        if (name.empty() || container.hasProperty(name))
            DAQ_THROW_EXCEPTION(InvalidValueException, R"(Transport option "{}" cannot be told apart from another one)", option.getId());

        container.addProperty(ObjectProperty(name, option));
    }

    return container;
}

// The option of the config with the given id, or unassigned
inline TransportOptionPtr FindTransportOption(const PropertyObjectPtr& config, const StringPtr& id)
{
    const PropertyObjectPtr container = config.getPropertyValue(AvailableTransportOptionsProperty);
    for (const auto& prop : container.getAllProperties())
    {
        const auto option = container.getPropertyValue(prop.getName()).asPtrOrNull<ITransportOption, TransportOptionPtr>();
        if (option.assigned() && option.getId() == id)
            return option;
    }

    return nullptr;
}

inline bool HasTransportOptions(const PropertyObjectPtr& config)
{
    const PropertyObjectPtr container = config.getPropertyValue(AvailableTransportOptionsProperty);
    return container.getAllProperties().getCount() > 0;
}

// Adds the options and selects the one the config starts with: the module's default, unless the options do not list it
inline void AddTransportSelection(const PropertyObjectPtr& config, const DictPtr<IString, ITransportOption>& options)
{
    config.addProperty(ObjectProperty(AvailableTransportOptionsProperty, PropertyObject()));
    config.asPtr<IPropertyObjectProtected>().setProtectedPropertyValue(AvailableTransportOptionsProperty, AvailableTransportOptionsObject(options));
    FreezeAvailableTransportOptions(config);

    const PropertyObjectPtr typeConfig = TypeConfigOf(config);
    const TransportOptionPtr firstOption = FirstValue(options);
    if (!firstOption.assigned() || !detail::HasTransportOptionProperty(typeConfig))
        return;

    const StringPtr moduleDefault = typeConfig.getPropertyValue(TransportOptionConfigProperty);
    const TransportOptionPtr selected = options.hasKey(moduleDefault) ? options.get(moduleDefault) : firstOption;
    typeConfig.setPropertyValue(TransportOptionConfigProperty, selected.getId());
    if (detail::HasPortProperty(typeConfig))
        typeConfig.setPropertyValue(PortConfigProperty, selected.getPort());
}

// The selected option, or unassigned when there is nothing to select
inline TransportOptionPtr ReadSelectedTransportOption(const PropertyObjectPtr& config)
{
    const PropertyObjectPtr typeConfig = TypeConfigOf(config);
    if (!detail::HasTransportOptionProperty(typeConfig) || !HasTransportOptions(config))
        return nullptr;

    const StringPtr id = typeConfig.getPropertyValue(TransportOptionConfigProperty);
    const auto option = FindTransportOption(config, id);
    if (!option.assigned())
        DAQ_THROW_EXCEPTION(NotFoundException, R"(The selected transport option "{}" is not available)", id);

    return option;
}

inline ErrCode GetAvailableTransportOptions(const PropertyObjectPtr& config, IDict** transportOptions)
{
    OPENDAQ_PARAM_NOT_NULL(transportOptions);

    // A new dictionary on each call, frozen so that a change to it fails instead of being lost
    return daqTry([&]
    {
        const PropertyObjectPtr container = config.getPropertyValue(AvailableTransportOptionsProperty);
        auto options = Dict<IString, ITransportOption>();
        for (const auto& prop : container.getAllProperties())
        {
            const auto option = container.getPropertyValue(prop.getName()).asPtrOrNull<ITransportOption, TransportOptionPtr>();
            if (option.assigned())
                options.set(option.getId(), option);
        }

        options.freeze();
        *transportOptions = options.detach();
    });
}

inline ErrCode SetTransportOption(const PropertyObjectPtr& config, IString* id)
{
    OPENDAQ_PARAM_NOT_NULL(id);

    return daqTry([&]
    {
        const PropertyObjectPtr typeConfig = TypeConfigOf(config);
        if (!detail::HasTransportOptionProperty(typeConfig))
            return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_INVALIDSTATE, "The type config has no TransportOption property");

        const StringPtr idStr = id;
        const auto option = FindTransportOption(config, idStr);
        if (!option.assigned())
            return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_NOTFOUND, fmt::format(R"(There is no transport option "{}" to select)", idStr));

        // A port the user changed stays; otherwise it follows the selected option
        const auto previous = FindTransportOption(config, typeConfig.getPropertyValue(TransportOptionConfigProperty));
        if (detail::HasPortProperty(typeConfig) &&
            (!previous.assigned() || static_cast<Int>(typeConfig.getPropertyValue(PortConfigProperty)) == previous.getPort()))
            typeConfig.setPropertyValue(PortConfigProperty, option.getPort());

        typeConfig.setPropertyValue(TransportOptionConfigProperty, idStr);
        return OPENDAQ_SUCCESS;
    });
}

inline ErrCode GetTransportOption(const PropertyObjectPtr& config, ITransportOption** transportOption)
{
    OPENDAQ_PARAM_NOT_NULL(transportOption);

    return daqTry([&] { *transportOption = ReadSelectedTransportOption(config).detach(); });
}

inline ErrCode SetPort(const PropertyObjectPtr& config, Int port)
{
    return daqTry([&]
    {
        const PropertyObjectPtr typeConfig = TypeConfigOf(config);
        if (!detail::HasPortProperty(typeConfig))
            return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_INVALIDSTATE, "The type config has no Port property");

        Int value = port;
        if (port == -1)
        {
            TransportOptionPtr selected;
            if (detail::HasTransportOptionProperty(typeConfig))
                selected = FindTransportOption(config, typeConfig.getPropertyValue(TransportOptionConfigProperty));
            value = selected.assigned() ? selected.getPort() : static_cast<Int>(typeConfig.getProperty(PortConfigProperty).getDefaultValue());
        }

        typeConfig.setPropertyValue(PortConfigProperty, value);
        return OPENDAQ_SUCCESS;
    });
}

inline ErrCode GetPort(const PropertyObjectPtr& config, Int* port)
{
    OPENDAQ_PARAM_NOT_NULL(port);

    return daqTry([&]
    {
        const PropertyObjectPtr typeConfig = TypeConfigOf(config);
        *port = detail::HasPortProperty(typeConfig) ? static_cast<Int>(typeConfig.getPropertyValue(PortConfigProperty)) : -1;
    });
}

}

END_NAMESPACE_OPENDAQ
