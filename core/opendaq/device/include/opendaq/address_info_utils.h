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
#include <opendaq/address_info_ptr.h>
#include <opendaq/address_info_factory.h>
#include <opendaq/server_capability_ptr.h>
#include <opendaq/streaming_type_utils.h>
#include <opendaq/utils/connection_string_fields.h>
#include <coretypes/exceptions.h>
#include <algorithm>
#include <optional>
#include <string>
#include <utility>
#include <vector>

BEGIN_NAMESPACE_OPENDAQ

/*!
 * @brief The name of an address type, as address infos report it in `getType`.
 * @param type The address type
 * @throws InvalidParameterException when the type is not a known address type.
 */
inline StringPtr getAddressTypeName(AddressType type)
{
    switch (type)
    {
        case AddressType::IPv4:
            return "IPv4";
        case AddressType::IPv6:
            return "IPv6";
    }

    DAQ_THROW_EXCEPTION(InvalidParameterException, "Unknown address type {}", static_cast<Int>(type));
}

/*!
 * @brief The address type of a connection string's address kind.
 * @param kind The address kind
 * @returns The address type, or none for a Hostname or a Smart address.
 */
inline std::optional<AddressType> toAddressType(utils::AddressKind kind)
{
    switch (kind)
    {
        case utils::AddressKind::IPv4:
            return AddressType::IPv4;
        case utils::AddressKind::IPv6:
            return AddressType::IPv6;
        case utils::AddressKind::Hostname:
        case utils::AddressKind::Smart:
            return std::nullopt;
    }

    return std::nullopt;
}

/*!
 * @brief The address kind of an address type.
 * @param type The address type
 * @throws InvalidParameterException when the type is not a known address type.
 */
inline utils::AddressKind toAddressKind(AddressType type)
{
    switch (type)
    {
        case AddressType::IPv4:
            return utils::AddressKind::IPv4;
        case AddressType::IPv6:
            return utils::AddressKind::IPv6;
    }

    DAQ_THROW_EXCEPTION(InvalidParameterException, "Unknown address type {}", static_cast<Int>(type));
}

/*!
 * @brief Sorts address infos in the order they should be tried when connecting.
 * @param addressInfos The address infos
 * @param primaryAddressType The preferred address type
 * @returns The sorted address infos
 *
 * Reachable addresses come first, then those of unknown reachability, then unreachable ones.
 * Among addresses of equal reachability, those of the primary address type come first.
 * The sort is stable.
 */
inline std::vector<AddressInfoPtr> sortAddressInfos(const ListPtr<IAddressInfo>& addressInfos, AddressType primaryAddressType)
{
    const auto primaryTypeName = getAddressTypeName(primaryAddressType);
    const auto reachabilityRank = [](AddressReachabilityStatus status)
    {
        switch (status)
        {
            case AddressReachabilityStatus::Reachable:
                return 0;
            case AddressReachabilityStatus::Unknown:
                return 1;
            case AddressReachabilityStatus::Unreachable:
                return 2;
        }
        return 2;
    };
    const auto rank = [&reachabilityRank, &primaryTypeName](const AddressInfoPtr& addressInfo)
    {
        return std::make_pair(reachabilityRank(addressInfo.getReachabilityStatus()), addressInfo.getType() != primaryTypeName);
    };

    std::vector<AddressInfoPtr> sorted(addressInfos.begin(), addressInfos.end());
    std::stable_sort(sorted.begin(), sorted.end(), [&rank](const AddressInfoPtr& a, const AddressInfoPtr& b) { return rank(a) < rank(b); });
    return sorted;
}

/*!
 * @brief Resolves a `daq://` connection string to a connection string of the capability with the given prefix.
 * @param connectionString The `daq://` connection string
 * @param capabilities The server capabilities of the device
 * @param typePrefix The connection string prefix of the device type
 * @param primaryAddressType The preferred address type
 * @returns The address info whose connection string to connect to.
 * @throws NotFoundException when the device has no capability with the prefix.
 *
 * The capability's address infos are sorted by `sortAddressInfos`, and the first is returned.
 * Without address infos, an address info with the capability's connection string is returned.
 */
inline AddressInfoPtr resolveSmartConnectionString(const StringPtr& connectionString,
                                                   const ListPtr<IServerCapability>& capabilities,
                                                   const StringPtr& typePrefix,
                                                   AddressType primaryAddressType)
{
    const auto hasTypePrefix = [&typePrefix](const ServerCapabilityPtr& capability)
    {
        return getServerCapabilityPrefix(capability) == typePrefix;
    };
    const auto it = std::find_if(capabilities.begin(), capabilities.end(), hasTypePrefix);
    if (it == capabilities.end())
    {
        DAQ_THROW_EXCEPTION(NotFoundException,
                            R"(Device with connection string "{}" has no server capability with the prefix "{}")",
                            connectionString,
                            typePrefix);
    }

    const ServerCapabilityPtr capability = *it;
    const auto addressInfos = sortAddressInfos(capability.getAddressInfo(), primaryAddressType);
    if (addressInfos.empty())
        return AddressInfoBuilder().setAddress("").setType("").setConnectionString(capability.getConnectionString()).build();

    return addressInfos.front();
}

// Sets the port of a "prefix://host[:port][/path]" connection string; an IPv6 host has to be in brackets
inline StringPtr replaceConnectionStringPort(const StringPtr& connectionString, Int port)
{
    if (!connectionString.assigned())
        return connectionString;

    const std::string url = connectionString.toStdString();
    const auto separator = url.find("://");
    if (separator == std::string::npos)
        return connectionString;

    const auto hostStart = separator + 3;
    const auto hostEnd = std::min(url.find_first_of("/?#", hostStart), url.size());
    const auto authority = url.substr(hostStart, hostEnd - hostStart);

    std::string host;
    if (!authority.empty() && authority.front() == '[')
    {
        const auto bracketEnd = authority.find(']');
        if (bracketEnd == std::string::npos)
            return connectionString;
        host = authority.substr(0, bracketEnd + 1);
    }
    else
    {
        // an IPv6 address without brackets cannot carry a port
        if (std::count(authority.begin(), authority.end(), ':') > 1)
            return connectionString;
        host = authority.substr(0, authority.find(':'));
    }

    return String(url.substr(0, hostStart) + host + ":" + std::to_string(port) + url.substr(hostEnd));
}

// Gets the port of a "prefix://host[:port][/path]" connection string; none if it names no port
inline std::optional<Int> getConnectionStringPort(const StringPtr& connectionString)
{
    if (!connectionString.assigned())
        return std::nullopt;

    const std::string url = connectionString.toStdString();
    const auto separator = url.find("://");
    if (separator == std::string::npos)
        return std::nullopt;

    const auto hostStart = separator + 3;
    const auto hostEnd = std::min(url.find_first_of("/?#", hostStart), url.size());
    const auto authority = url.substr(hostStart, hostEnd - hostStart);

    std::size_t portStart;
    if (!authority.empty() && authority.front() == '[')
    {
        const auto bracketEnd = authority.find(']');
        if (bracketEnd == std::string::npos || bracketEnd + 1 >= authority.size() || authority[bracketEnd + 1] != ':')
            return std::nullopt;
        portStart = bracketEnd + 2;
    }
    else
    {
        // an IPv6 address without brackets carries no port
        if (std::count(authority.begin(), authority.end(), ':') != 1)
            return std::nullopt;
        portStart = authority.find(':') + 1;
    }

    const auto port = authority.substr(portStart);
    if (port.empty() || port.size() > 5 || !std::all_of(port.begin(), port.end(), [](char c) { return c >= '0' && c <= '9'; }))
        return std::nullopt;

    const auto value = std::stoll(port);
    if (value > 65535)
        return std::nullopt;

    return value;
}

END_NAMESPACE_OPENDAQ
