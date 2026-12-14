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
}

ConnectionStringFields ConnectionStringFields::parse(const std::string& connectionString)
{
    const auto malformed = [&connectionString](const std::string& reason)
    {
        const auto message = "Malformed connection string \"" + connectionString + "\": " + reason;
        return std::invalid_argument(message);
    };
    const auto parsePort = [&malformed](const std::string& text)
    {
        if (text.empty())
            throw malformed("empty port");
        if (!isDigits(text))
            throw malformed("port is not a number");
        if (text.size() > 1 && text[0] == '0')
            throw malformed("port with a leading zero");
        const auto port = (text.size() > 5) ? 65536ul : std::stoul(text);
        if (port > 65535)
            throw malformed("port is out of range");
        return static_cast<uint16_t>(port);
    };
    const auto decode = [&malformed](const std::string& text)
    {
        const auto hexDigit = [](char c)
        {
            if (c >= '0' && c <= '9')
                return c - '0';
            if (c >= 'A' && c <= 'F')
                return c - 'A' + 10;
            if (c >= 'a' && c <= 'f')
                return c - 'a' + 10;
            return -1;
        };

        std::string result;
        for (size_t i = 0; i < text.size(); ++i)
        {
            if (text[i] != '%')
            {
                result += text[i];
                continue;
            }
            const int high = (i + 1 < text.size()) ? hexDigit(text[i + 1]) : -1;
            const int low = (i + 2 < text.size()) ? hexDigit(text[i + 2]) : -1;
            if (high < 0 || low < 0)
                throw malformed("invalid percent-encoding");
            result += static_cast<char>(high * 16 + low);
            i += 2;
        }
        return result;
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

            std::string key = decode(option.substr(0, equals));
            if (key.empty())
                throw malformed("option with an empty key");
            if (fields.findOption(key))
                throw malformed("repeated option \"" + key + "\"");
            fields.options.emplace_back(std::move(key), decode(option.substr(equals + 1)));

            if (optionEnd == std::string::npos)
                break;
            optionStart = optionEnd + 1;
        }
    }

    if (!rest.empty() && rest[0] == '[')
    {
        const auto closing = rest.find(']');
        if (closing == std::string::npos)
            throw malformed("'[' without ']'");
        fields.address = rest.substr(1, closing - 1);
        if (!needsBrackets(fields.address))
            throw malformed("brackets without an IPv6 address");

        const std::string afterBracket = rest.substr(closing + 1);
        const auto pathStart = afterBracket.find('/');
        const std::string portPart = afterBracket.substr(0, pathStart);
        if (pathStart != std::string::npos)
            fields.path = afterBracket.substr(pathStart);
        if (!portPart.empty())
        {
            if (portPart[0] != ':')
                throw malformed("unexpected characters after ']'");
            fields.port = parsePort(portPart.substr(1));
        }
    }
    else
    {
        const auto pathStart = rest.find('/');
        const std::string authority = rest.substr(0, pathStart);
        if (pathStart != std::string::npos)
            fields.path = rest.substr(pathStart);

        const auto colon = authority.find(':');
        if (colon != std::string::npos)
        {
            if (authority.find(':', colon + 1) != std::string::npos)
                throw malformed("invalid address");
            fields.port = parsePort(authority.substr(colon + 1));
        }
        fields.address = authority.substr(0, colon);
        if (fields.address.empty())
            throw malformed("empty address");
    }

    fields.addressKind = (fields.prefix == smartPrefix) ? AddressKind::Smart : classifyAddress(fields.address);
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
    const auto encode = [](const std::string& text)
    {
        const std::string hex = "0123456789ABCDEF";
        std::string result;
        for (const char c : text)
        {
            const auto byte = static_cast<unsigned char>(c);
            if (byte > ' ' && byte < 0x7F && std::string("%&=?#").find(c) == std::string::npos)
            {
                result += c;
                continue;
            }
            result += '%';
            result += hex[byte >> 4];
            result += hex[byte & 0xF];
        }
        return result;
    };

    if (prefix.empty())
        throw invalidFields("empty prefix");
    if (prefix.find("://") != std::string::npos)
        throw invalidFields("prefix contains \"://\"");

    if (address.empty())
        throw invalidFields("empty address");
    if (address.find('?') != std::string::npos)
        throw invalidFields("address contains '?'");
    if (needsBrackets(address))
    {
        if (address.find_first_of("[]") != std::string::npos)
            throw invalidFields("IPv6 address with brackets");
    }
    else if (address.find('/') != std::string::npos || address[0] == '[')
    {
        throw invalidFields("address contains '/' or starts with '['");
    }

    if (prefix == smartPrefix)
    {
        if (addressKind != AddressKind::Smart)
            throw invalidFields("prefix \"daq\" without a Smart address");
    }
    else if (addressKind == AddressKind::Smart)
    {
        throw invalidFields("Smart address without prefix \"daq\"");
    }
    else if (addressKind != classifyAddress(address))
    {
        throw invalidFields("address kind doesn't match the address");
    }

    if (!path.empty() && path[0] != '/')
        throw invalidFields("path doesn't start with '/'");
    if (path.find('?') != std::string::npos)
        throw invalidFields("path contains '?'");

    std::string result = prefix + "://" + formatAddress();
    if (port)
        result += ":" + std::to_string(*port);
    result += path;

    for (size_t i = 0; i < options.size(); ++i)
    {
        const auto& key = options[i].first;
        const auto& value = options[i].second;
        if (key.empty())
            throw invalidFields("option with an empty key");
        if (std::any_of(options.begin(), options.begin() + i, [&key](const auto& option) { return option.first == key; }))
            throw invalidFields("repeated option \"" + key + "\"");

        result += (i == 0) ? "?" : "&";
        result += encode(key) + "=" + encode(value);
    }

    return result;
}

bool ConnectionStringFields::isSmart() const
{
    return addressKind == AddressKind::Smart;
}

std::string ConnectionStringFields::formatAddress() const
{
    return needsBrackets(address) ? "[" + address + "]" : address;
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
