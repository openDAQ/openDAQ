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
// Unknown addresses don't parse as a Hostname, IPv4 or IPv6 address with an optional port and path.
// Smart and Unknown addresses are held as written and have no port and no path.
// IPv6 addresses are held without brackets.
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
// Option keys are held as written.
// Option values are held without the matching pair of single or double quotes around them, if any. Only one pair is removed.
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
    // An Unknown address is written without being classified and can parse back as another kind.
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

// The connection string without a path of "/", for comparing the addresses of connection strings.
// A string that doesn't parse is returned unchanged.
std::string normalizeConnectionString(const std::string& connectionString);

// An address with a colon is IPv6, four dot-separated numbers from 0 to 255 are IPv4, anything else is a Hostname.
// It never returns Smart or Unknown.
AddressKind classifyAddress(const std::string& address);

END_NAMESPACE_UTILS
