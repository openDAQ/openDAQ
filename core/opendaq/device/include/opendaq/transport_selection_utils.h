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
#include <coreobjects/property_object_ptr.h>
#include <coretypes/dictobject_factory.h>
#include <coretypes/exceptions.h>
#include <opendaq/connection_string_utils.h>
#include <opendaq/container_utils.h>
#include <opendaq/server_capability_ptr.h>
#include <opendaq/transport_selection_properties.h>
#include <opendaq/transport_option_ptr.h>
#include <opendaq/transport_option_factory.h>
#include <algorithm>
#include <optional>
#include <string>

BEGIN_NAMESPACE_OPENDAQ

// Not part of the API
namespace transport_selection
{

// Whether a type config has the String property TransportOptionConfigProperty
inline bool HasTransportOptionProperty(const PropertyObjectPtr& typeConfig)
{
    return typeConfig.assigned() && typeConfig.hasProperty(TransportOptionConfigProperty) &&
           typeConfig.getProperty(TransportOptionConfigProperty).getValueType() == ctString;
}

// Whether a type config has the Int property PortConfigProperty
inline bool HasPortProperty(const PropertyObjectPtr& typeConfig)
{
    return typeConfig.assigned() && typeConfig.hasProperty(PortConfigProperty) &&
           typeConfig.getProperty(PortConfigProperty).getValueType() == ctInt;
}

// Whether a server capability announces a transport option.
// True as well when it announces no options, as a server of an older version does.
inline bool AnnouncesTransportOption(const ServerCapabilityPtr& capability, const StringPtr& id)
{
    const auto announced = capability.getAvailableTransportOptions();
    return !announced.assigned() || announced.getCount() == 0 || announced.hasKey(id);
}

// The options of `options` that the type lists as well, in the order of the type.
// They keep the ports of `options`. The security mode and certificate requirement come from the type's option.
inline DictPtr<IString, ITransportOption> KnownTransportOptions(const DictPtr<IString, ITransportOption>& options,
                                                                const DictPtr<IString, ITransportOption>& typeOptions)
{
    auto known = Dict<IString, ITransportOption>();
    for (const auto& [id, typeOption] : typeOptions)
    {
        if (options.hasKey(id))
            known.set(id, TransportOptionBuilderCopy(typeOption).setPort(TransportOptionPtr(options.get(id)).getPort()).build());
    }

    return known;
}

inline void AddTransportOptionObject(const PropertyObjectPtr& container, const TransportOptionPtr& option)
{
    std::string name = option.getId();
    name.erase(std::remove_if(name.begin(), name.end(), [](char c) { return c == '/' || c == '.' || c == '[' || c == ']'; }),
               name.end());
    if (name.empty() || container.hasProperty(name))
        DAQ_THROW_EXCEPTION(InvalidValueException, R"(Transport option "{}" cannot be told apart from another one)", option.getId());

    container.addProperty(ObjectProperty(name, option.asPtr<IPropertyObject>()));
}

inline DictPtr<IString, ITransportOption> TransportOptionsOf(const PropertyObjectPtr& container)
{
    auto options = Dict<IString, ITransportOption>();
    for (const auto& prop : container.getAllProperties())
    {
        const auto option = container.getPropertyValue(prop.getName()).asPtrOrNull<ITransportOption, TransportOptionPtr>();
        if (option.assigned())
            options.set(option.getId(), option);
    }

    return options;
}

// The port to connect at over the selected option:
// - the Port of the type config, if it differs from the port of the selected option (the user changed it);
// - otherwise the port of the connection string, if the default (first) option is selected and the string names another port;
// - otherwise the port that the capability, if any, announces for the selected option;
// - otherwise the port of the selected option.
inline Int GetConnectionPort(const PropertyObjectPtr& typeConfig,
                             const DictPtr<IString, ITransportOption>& options,
                             const TransportOptionPtr& selected,
                             const StringPtr& connectionString,
                             const ServerCapabilityPtr& capability = nullptr)
{
    const Int port = HasPortProperty(typeConfig) ? static_cast<Int>(typeConfig.getPropertyValue(PortConfigProperty)) : selected.getPort();
    if (port != selected.getPort())
        return port;

    const TransportOptionPtr defaultOption = FirstValue(options);
    const auto stringPort = GetConnectionStringPort(connectionString);
    if (selected.getId() == defaultOption.getId() && stringPort.has_value() && stringPort.value() != defaultOption.getPort())
        return stringPort.value();

    if (capability.assigned())
    {
        const auto announced = capability.getAvailableTransportOptions();
        if (announced.assigned() && announced.hasKey(selected.getId()))
        {
            const TransportOptionPtr announcedOption = announced.get(selected.getId());
            return announcedOption.getPort();
        }
    }

    return selected.getPort();
}

// The connection string with the port of the connection. A string that names no port stays as it is.
inline StringPtr WithConnectionPort(const StringPtr& connectionString, Int port)
{
    return GetConnectionStringPort(connectionString).has_value() ? ReplaceConnectionStringPort(connectionString, port) : connectionString;
}

// The port to connect at with an add device or add streaming config; none when the config selects no option
template <typename ConfigPtr>
std::optional<Int> GetConnectionPort(const ConfigPtr& config, const StringPtr& connectionString, const ServerCapabilityPtr& capability = nullptr)
{
    const TransportOptionPtr selected = config.getTransportOption();
    if (!selected.assigned())
        return std::nullopt;

    return GetConnectionPort(config.getTypeConfig(), config.getAvailableTransportOptions(), selected, connectionString, capability);
}

}

END_NAMESPACE_OPENDAQ
