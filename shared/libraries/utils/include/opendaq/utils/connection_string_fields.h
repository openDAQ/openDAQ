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

// Smart addresses have the "daq" prefix and identify a discovered device.
// Unknown addresses aren't a Hostname, IPv4 or IPv6 address with an optional port and path.
// Smart and Unknown addresses are kept as written and have no port and no path.
// IPv6 addresses are stored without brackets.
enum class AddressKind
{
    Hostname,
    IPv4,
    IPv6,
    Smart,
    Unknown
};

// prefix://address[:port][/path][?key=value&...]
// The address of a Smart or Unknown connection string is everything between "://" and '?'.
// Option values are stored without one surrounding pair of matching quotes, if any.
// A repeated option keeps its first value.
struct ConnectionStringFields
{
    std::string prefix;
    AddressKind addressKind = AddressKind::Hostname;
    std::string address;
    std::optional<uint16_t> port;
    std::string path;
    std::vector<std::pair<std::string, std::string>> options;

    // Throws std::invalid_argument when the prefix or the address is empty or missing, or an option is malformed
    static ConnectionStringFields parse(const std::string& connectionString);
    static std::optional<ConnectionStringFields> tryParse(const std::string& connectionString);

    // Throws std::invalid_argument when the fields don't parse back to themselves.
    // The kind of an Unknown address is not checked, so it can parse back as another kind.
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

// True for a non-empty prefix followed by "://" and nothing else
bool isPrefix(const std::string& connectionString);

// Drops a path of "/", so that connection strings can be compared by address. Returns a string that doesn't parse unchanged.
std::string normalizeConnectionString(const std::string& connectionString);

// IPv6 when the address has a colon, IPv4 for four dot-separated numbers from 0 to 255, otherwise Hostname.
// Never returns Smart or Unknown.
AddressKind classifyAddress(const std::string& address);

END_NAMESPACE_UTILS
