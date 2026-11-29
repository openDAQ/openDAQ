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

/*!
 * @brief Checks whether a type config has the String property TransportOptionConfigProperty.
 */
inline bool HasTransportOptionProperty(const PropertyObjectPtr& typeConfig)
{
    return typeConfig.assigned() && typeConfig.hasProperty(TransportOptionConfigProperty) &&
           typeConfig.getProperty(TransportOptionConfigProperty).getValueType() == ctString;
}

/*!
 * @brief Checks whether a type config has the Int property PortConfigProperty.
 */
inline bool HasPortProperty(const PropertyObjectPtr& typeConfig)
{
    return typeConfig.assigned() && typeConfig.hasProperty(PortConfigProperty) &&
           typeConfig.getProperty(PortConfigProperty).getValueType() == ctInt;
}

/*!
 * @brief Checks whether a server capability announces a transport option.
 * @returns True as well when the capability announces no options, as a server of an older version does.
 */
inline bool AnnouncesTransportOption(const ServerCapabilityPtr& capability, const StringPtr& id)
{
    const auto announced = capability.getAvailableTransportOptions();
    return !announced.assigned() || announced.getCount() == 0 || announced.hasKey(id);
}

/*!
 * @brief Gets the port to connect at over the selected transport option.
 * @param typeConfig The type config. Its `Port` follows the selected option unless the user changed it.
 * @param options The options to select from. The first one is the default option.
 * @param selected The selected option.
 * @param connectionString The connection string to connect with.
 * @param capability The server capability the connection goes through, if any.
 * @returns
 * - the `Port` of the type config, if it differs from the port of the selected option;
 * - otherwise the port of the connection string, if the default option is selected and the string names another port;
 * - otherwise the port the capability announces for the selected option;
 * - otherwise the port of the selected option.
 */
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

END_NAMESPACE_OPENDAQ
