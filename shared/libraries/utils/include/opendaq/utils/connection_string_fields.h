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

#include <opendaq/utils/utils.h>
#include <cstdint>
#include <optional>
#include <ostream>
#include <string>
#include <utility>
#include <vector>

BEGIN_NAMESPACE_UTILS

// Smart addresses identify a discovered device and come only with the "daq" prefix.
// IPv6 addresses are held without brackets.
enum class AddressKind
{
    Hostname,
    IPv4,
    IPv6,
    Smart
};

// prefix://address[:port][/path][?key=value&...]
// Option keys and values are percent-encoded in the connection string and held decoded.
// toString encodes only '%', '&', '=', '?', '#', spaces, control and non-ASCII characters.
struct ConnectionStringFields
{
    std::string prefix;
    AddressKind addressKind = AddressKind::Hostname;
    std::string address;
    std::optional<uint16_t> port;
    std::string path;
    std::vector<std::pair<std::string, std::string>> options;

    // Throws std::invalid_argument when the connection string is malformed
    static ConnectionStringFields parse(const std::string& connectionString);
    static std::optional<ConnectionStringFields> tryParse(const std::string& connectionString);

    // Throws std::invalid_argument when the fields don't parse back to themselves
    std::string toString() const;

    bool isSmart() const;
    std::string formatAddress() const;

    std::string* findOption(const std::string& key);
    const std::string* findOption(const std::string& key) const;
};

// The order of the options is ignored
bool operator==(const ConnectionStringFields& lhs, const ConnectionStringFields& rhs);
bool operator!=(const ConnectionStringFields& lhs, const ConnectionStringFields& rhs);
std::ostream& operator<<(std::ostream& stream, const ConnectionStringFields& fields);

// A prefix alone is a non-empty prefix followed by "://" and nothing else
bool isPrefix(const std::string& connectionString);

// An address with a colon is IPv6, four dot-separated numbers from 0 to 255 are IPv4, anything else is a Hostname
AddressKind classifyAddress(const std::string& address);

END_NAMESPACE_UTILS
