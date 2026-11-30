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
#include <coreobjects/property_object_ptr.h>
#include <opendaq/connection_string_utils.h>
#include <opendaq/container_utils.h>
#include <opendaq/server_capability_ptr.h>
#include <opendaq/transport_option_factory.h>
#include <opendaq/transport_option_ptr.h>

BEGIN_NAMESPACE_OPENDAQ

// The transport selection that the module manager and the mirrored devices share. Not part of the API: the header is
// public only because streaming_source_manager.h uses it, and modules compile that one.
namespace detail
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

}

END_NAMESPACE_OPENDAQ
