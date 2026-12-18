#include <opendaq/utils/connection_string_fields.h>
#include <algorithm>
#include <stdexcept>
#include <utility>

BEGIN_NAMESPACE_UTILS

namespace
{
const std::string smartPrefix = "daq";

bool isDigits(const std::string& text)
{
    return std::all_of(text.begin(), text.end(), [](char c) { return c >= '0' && c <= '9'; });
}

bool needsBrackets(const std::string& address)
{
    return address.find(':') != std::string::npos;
}

bool isHeldAsWritten(AddressKind kind)
{
    return kind == AddressKind::Smart || kind == AddressKind::Unknown;
}

bool isQuoted(const std::string& value)
{
    return value.size() >= 2 && (value.front() == '\'' || value.front() == '"') && value.front() == value.back();
}
}

ConnectionStringFields ConnectionStringFields::parse(const std::string& connectionString)
{
    const auto malformed = [&connectionString](const std::string& reason)
    {
        const auto message = "Malformed connection string \"" + connectionString + "\": " + reason;
        return std::invalid_argument(message);
    };
    const auto parsePort = [](const std::string& text) -> std::optional<uint16_t>
    {
        if (text.empty())
            return std::nullopt;

        uint32_t port = 0;
        for (const char c : text)
        {
            if (c < '0' || c > '9')
                return std::nullopt;
            port = port * 10 + static_cast<uint32_t>(c - '0');
            if (port > 65535)
                return std::nullopt;
        }
        return static_cast<uint16_t>(port);
    };
    // Sets the address, port and path, and returns false when the text isn't an address with an optional port and path
    const auto parseAddress = [&parsePort](const std::string& text, ConnectionStringFields& fields)
    {
        if (text.find('#') != std::string::npos)
            return false;

        std::string portPart;
        if (text[0] == '[')
        {
            const auto closing = text.find(']');
            if (closing == std::string::npos)
                return false;
            fields.address = text.substr(1, closing - 1);
            if (!needsBrackets(fields.address) || fields.address.find('[') != std::string::npos)
                return false;

            const std::string afterBracket = text.substr(closing + 1);
            const auto pathStart = afterBracket.find('/');
            portPart = afterBracket.substr(0, pathStart);
            if (pathStart != std::string::npos)
                fields.path = afterBracket.substr(pathStart);
            if (!portPart.empty() && portPart[0] != ':')
                return false;
        }
        else
        {
            const auto pathStart = text.find('/');
            const std::string authority = text.substr(0, pathStart);
            if (pathStart != std::string::npos)
                fields.path = text.substr(pathStart);

            const auto colon = authority.find(':');
            if (colon != std::string::npos && authority.find(':', colon + 1) != std::string::npos)
                return false;
            fields.address = authority.substr(0, colon);
            if (fields.address.empty())
                return false;
            if (colon != std::string::npos)
                portPart = authority.substr(colon);
        }

        if (!portPart.empty())
        {
            fields.port = parsePort(portPart.substr(1));
            if (!fields.port)
                return false;
        }
        fields.addressKind = classifyAddress(fields.address);
        return true;
    };

    ConnectionStringFields fields;

    const auto separator = connectionString.find("://");
    if (separator == std::string::npos)
        throw malformed("missing \"://\"");
    fields.prefix = connectionString.substr(0, separator);
    if (fields.prefix.empty())
        throw malformed("empty prefix");

    std::string rest = connectionString.substr(separator + 3);

    const auto queryStart = rest.find('?');
    if (queryStart != std::string::npos)
    {
        const std::string query = rest.substr(queryStart + 1);
        rest.erase(queryStart);
        if (query.find('?') != std::string::npos)
            throw malformed("more than one '?'");

        size_t optionStart = 0;
        while (true)
        {
            const auto optionEnd = query.find('&', optionStart);
            const std::string option = query.substr(optionStart, optionEnd - optionStart);

            const auto equals = option.find('=');
            if (equals == std::string::npos)
                throw malformed("option without '='");
            if (option.find('=', equals + 1) != std::string::npos)
                throw malformed("option with more than one '='");

            std::string key = option.substr(0, equals);
            std::string value = option.substr(equals + 1);
            if (isQuoted(value))
                value = value.substr(1, value.size() - 2);
            if (!fields.findOption(key))
                fields.options.emplace_back(std::move(key), std::move(value));

            if (optionEnd == std::string::npos)
                break;
            optionStart = optionEnd + 1;
        }
    }

    if (rest.empty())
        throw malformed("empty address");

    if (fields.prefix == smartPrefix)
    {
        fields.addressKind = AddressKind::Smart;
        fields.address = rest;
    }
    else if (!parseAddress(rest, fields))
    {
        fields.addressKind = AddressKind::Unknown;
        fields.address = rest;
        fields.port.reset();
        fields.path.clear();
    }

    return fields;
}

std::optional<ConnectionStringFields> ConnectionStringFields::tryParse(const std::string& connectionString)
{
    try
    {
        return parse(connectionString);
    }
    catch (const std::invalid_argument&)
    {
        return std::nullopt;
    }
}

std::string ConnectionStringFields::toString() const
{
    const auto invalidFields = [](const std::string& reason)
    {
        const auto message = "Invalid connection string fields: " + reason;
        return std::invalid_argument(message);
    };

    if (prefix.empty())
        throw invalidFields("empty prefix");
    if (prefix.find("://") != std::string::npos)
        throw invalidFields("prefix contains \"://\"");

    if (address.empty())
        throw invalidFields("empty address");
    if (address.find('?') != std::string::npos)
        throw invalidFields("address contains '?'");

    if (prefix == smartPrefix)
    {
        if (addressKind != AddressKind::Smart)
            throw invalidFields("prefix \"daq\" without a Smart address");
    }
    else if (addressKind == AddressKind::Smart)
    {
        throw invalidFields("Smart address without prefix \"daq\"");
    }

    if (isHeldAsWritten(addressKind))
    {
        if (port || !path.empty())
            throw invalidFields("Smart or Unknown address with a port or path");
    }
    else
    {
        if (address.find('#') != std::string::npos)
            throw invalidFields("address contains '#'");
        if (needsBrackets(address))
        {
            if (address.find_first_of("[]") != std::string::npos)
                throw invalidFields("IPv6 address with brackets");
        }
        else if (address.find('/') != std::string::npos || address[0] == '[')
        {
            throw invalidFields("address contains '/' or starts with '['");
        }
        if (addressKind != classifyAddress(address))
            throw invalidFields("address kind doesn't match the address");

        if (!path.empty() && path[0] != '/')
            throw invalidFields("path doesn't start with '/'");
        if (path.find_first_of("?#") != std::string::npos)
            throw invalidFields("path contains '?' or '#'");
    }

    std::string result = prefix + "://" + formatAddress();
    if (port)
        result += ":" + std::to_string(*port);
    result += path;

    for (size_t i = 0; i < options.size(); ++i)
    {
        const auto& key = options[i].first;
        const auto& value = options[i].second;
        if (key.find_first_of("&=?") != std::string::npos || value.find_first_of("&=?") != std::string::npos)
            throw invalidFields("option \"" + key + "\" contains '&', '=' or '?'");
        if (std::any_of(options.begin(), options.begin() + i, [&key](const auto& option) { return option.first == key; }))
            throw invalidFields("repeated option \"" + key + "\"");

        result += (i == 0) ? "?" : "&";
        result += key + "=" + (isQuoted(value) ? "'" + value + "'" : value);
    }

    return result;
}

bool ConnectionStringFields::isSmart() const
{
    return addressKind == AddressKind::Smart;
}

std::string ConnectionStringFields::formatAddress() const
{
    return (!isHeldAsWritten(addressKind) && needsBrackets(address)) ? "[" + address + "]" : address;
}

std::string* ConnectionStringFields::findOption(const std::string& key)
{
    return const_cast<std::string*>(std::as_const(*this).findOption(key));
}

const std::string* ConnectionStringFields::findOption(const std::string& key) const
{
    const auto it = std::find_if(options.begin(), options.end(), [&key](const auto& option) { return option.first == key; });
    return (it == options.end()) ? nullptr : &it->second;
}

bool operator==(const ConnectionStringFields& lhs, const ConnectionStringFields& rhs)
{
    const auto sorted = [](auto options)
    {
        std::sort(options.begin(), options.end());
        return options;
    };

    return lhs.prefix == rhs.prefix && lhs.addressKind == rhs.addressKind && lhs.address == rhs.address && lhs.port == rhs.port &&
           lhs.path == rhs.path && sorted(lhs.options) == sorted(rhs.options);
}

bool operator!=(const ConnectionStringFields& lhs, const ConnectionStringFields& rhs)
{
    return !(lhs == rhs);
}

std::ostream& operator<<(std::ostream& stream, const ConnectionStringFields& fields)
{
    const auto addressKindName = [](AddressKind kind)
    {
        switch (kind)
        {
            case AddressKind::Hostname:
                return "Hostname";
            case AddressKind::IPv4:
                return "IPv4";
            case AddressKind::IPv6:
                return "IPv6";
            case AddressKind::Smart:
                return "Smart";
            case AddressKind::Unknown:
                return "Unknown";
        }
        return "Unknown";
    };

    stream << "{prefix: \"" << fields.prefix << "\", addressKind: " << addressKindName(fields.addressKind) << ", address: \""
           << fields.address << "\", port: ";
    if (fields.port)
        stream << *fields.port;
    else
        stream << "none";
    stream << ", path: \"" << fields.path << "\", options: {";
    for (size_t i = 0; i < fields.options.size(); ++i)
        stream << ((i == 0) ? "" : ", ") << "\"" << fields.options[i].first << "\": \"" << fields.options[i].second << "\"";
    return stream << "}}";
}

bool isPrefix(const std::string& connectionString)
{
    const auto separator = connectionString.find("://");
    return (separator != std::string::npos) && (separator > 0) && (separator + 3 == connectionString.size());
}

std::string normalizeConnectionString(const std::string& connectionString)
{
    auto fields = ConnectionStringFields::tryParse(connectionString);
    if (!fields)
        return connectionString;

    if (fields->path == "/")
        fields->path.clear();
    return fields->toString();
}

AddressKind classifyAddress(const std::string& address)
{
    if (address.find(':') != std::string::npos)
        return AddressKind::IPv6;

    size_t numbers = 0;
    size_t start = 0;
    while (true)
    {
        const auto end = address.find('.', start);
        const std::string number = address.substr(start, end - start);
        if (number.empty() || number.size() > 3 || !isDigits(number) || std::stoi(number) > 255)
            return AddressKind::Hostname;
        ++numbers;
        if (end == std::string::npos)
            break;
        start = end + 1;
    }

    return (numbers == 4) ? AddressKind::IPv4 : AddressKind::Hostname;
}

END_NAMESPACE_UTILS
