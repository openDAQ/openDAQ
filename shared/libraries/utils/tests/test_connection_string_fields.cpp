#include <gtest/gtest.h>
#include <opendaq/utils/connection_string_fields.h>
#include <functional>
#include <stdexcept>
#include <tuple>

using namespace daq::utils;

class ConnectionStringFieldsTest : public testing::Test
{
protected:
    static ConnectionStringFields hostFields()
    {
        return {"daq.nd", AddressKind::Hostname, "device.local", 7420, "/path", {{"a", "1"}, {"b", "2"}}};
    }

    static ConnectionStringFields unknownFields(const std::string& address)
    {
        return {"daq.nd", AddressKind::Unknown, address, std::nullopt, "", {}};
    }
};

TEST_F(ConnectionStringFieldsTest, RoundTrip)
{
    const std::vector<std::pair<std::string, ConnectionStringFields>> cases = {
        {"daq.nd://device.local", {"daq.nd", AddressKind::Hostname, "device.local", std::nullopt, "", {}}},
        {"daq.nd://device.local:7420/path?a=1&b=2", hostFields()},
        {"daq.nd://device.local:0", {"daq.nd", AddressKind::Hostname, "device.local", 0, "", {}}},
        {"daq.nd://device.local?a=", {"daq.nd", AddressKind::Hostname, "device.local", std::nullopt, "", {{"a", ""}}}},
        {"daq.nd://device.local?=1", {"daq.nd", AddressKind::Hostname, "device.local", std::nullopt, "", {{"", "1"}}}},
        {"daq.nd://device.local?%26=%3D%G0%4#,/",
         {"daq.nd", AddressKind::Hostname, "device.local", std::nullopt, "", {{"%26", "%3D%G0%4#,/"}}}},
        {"daq.nd://device.local?a='1&b='&c=''1''",
         {"daq.nd", AddressKind::Hostname, "device.local", std::nullopt, "", {{"a", "'1"}, {"b", "'"}, {"c", "'1'"}}}},
        {"daqref://device0", {"daqref", AddressKind::Hostname, "device0", std::nullopt, "", {}}},
        {"daq.lt://192.168.1.10:65535/path?a=1", {"daq.lt", AddressKind::IPv4, "192.168.1.10", 65535, "/path", {{"a", "1"}}}},
        {"daq.opcua://[fe80::1%eth0]", {"daq.opcua", AddressKind::IPv6, "fe80::1%eth0", std::nullopt, "", {}}},
        {"daq.opcua://[fe80::1%eth0]:4840/path?a=1", {"daq.opcua", AddressKind::IPv6, "fe80::1%eth0", 4840, "/path", {{"a", "1"}}}},
        {"daq.opcua://[::1]/path", {"daq.opcua", AddressKind::IPv6, "::1", std::nullopt, "/path", {}}},
        {"daq://192.168.1.10:7420/path?a=1", {"daq", AddressKind::Smart, "192.168.1.10:7420/path", std::nullopt, "", {{"a", "1"}}}},
        {"daq://Vendor_00:11:22:33:44:55", {"daq", AddressKind::Smart, "Vendor_00:11:22:33:44:55", std::nullopt, "", {}}},
        {"daq://[Vendor]_serial", {"daq", AddressKind::Smart, "[Vendor]_serial", std::nullopt, "", {}}},
        {"daq.nd://fe80::1", unknownFields("fe80::1")},
        {"daq.nd://[fe80::1", unknownFields("[fe80::1")},
        {"daq.nd://[device.local]", unknownFields("[device.local]")},
        {"daq.nd://[fe80::[1]", unknownFields("[fe80::[1]")},
        {"daq.nd://[fe80::1]7420", unknownFields("[fe80::1]7420")},
        {"daq.nd://:7420", unknownFields(":7420")},
        {"daq.nd://device.local:", unknownFields("device.local:")},
        {"daq.nd://device.local:74a0", unknownFields("device.local:74a0")},
        {"daq.nd://device.local:65536", unknownFields("device.local:65536")},
        {"daq.nd://device.local/path#fragment?a=1",
         {"daq.nd", AddressKind::Unknown, "device.local/path#fragment", std::nullopt, "", {{"a", "1"}}}},
    };

    for (const auto& [connectionString, expected] : cases)
    {
        SCOPED_TRACE(connectionString);
        const auto fields = ConnectionStringFields::parse(connectionString);
        EXPECT_EQ(fields, expected);
        EXPECT_EQ(fields.toString(), connectionString);
    }
}

TEST_F(ConnectionStringFieldsTest, ParseErrors)
{
    const std::vector<std::string> malformed = {
        "device.local",
        "://device.local",
        "daq.nd://",
        "daq.nd://?a=1",
        "daq.nd://device.local?a=1?b=2",
        "daq.nd://device.local?",
        "daq.nd://device.local?a",
        "daq.nd://device.local?a=1&",
        "daq.nd://device.local?a=1=2",
    };

    for (const auto& connectionString : malformed)
    {
        SCOPED_TRACE(connectionString);
        EXPECT_THROW(ConnectionStringFields::parse(connectionString), std::invalid_argument);
        EXPECT_FALSE(ConnectionStringFields::tryParse(connectionString).has_value());
    }
}

TEST_F(ConnectionStringFieldsTest, TryParse)
{
    ASSERT_EQ(ConnectionStringFields::tryParse("daq.nd://device.local:7420/path?a=1&b=2"), hostFields());
}

TEST_F(ConnectionStringFieldsTest, ParseNormalises)
{
    const std::vector<std::tuple<std::string, ConnectionStringFields, std::string>> cases = {
        {"daq.nd://device.local:07420", {"daq.nd", AddressKind::Hostname, "device.local", 7420, "", {}}, "daq.nd://device.local:7420"},
        {"daq.nd://device.local?a=1&a=2",
         {"daq.nd", AddressKind::Hostname, "device.local", std::nullopt, "", {{"a", "1"}}},
         "daq.nd://device.local?a=1"},
        {"daq.nd://device.local?a='1'&b=\"it's\"",
         {"daq.nd", AddressKind::Hostname, "device.local", std::nullopt, "", {{"a", "1"}, {"b", "it's"}}},
         "daq.nd://device.local?a=1&b=it's"},
    };

    for (const auto& [connectionString, expected, normalised] : cases)
    {
        SCOPED_TRACE(connectionString);
        const auto fields = ConnectionStringFields::parse(connectionString);
        EXPECT_EQ(fields, expected);
        EXPECT_EQ(fields.toString(), normalised);
    }
}

TEST_F(ConnectionStringFieldsTest, ToStringErrors)
{
    using Change = std::function<void(ConnectionStringFields&)>;
    const std::vector<std::pair<std::string, Change>> changes = {
        {"empty prefix", [](ConnectionStringFields& fields) { fields.prefix = ""; }},
        {"prefix with \"://\"", [](ConnectionStringFields& fields) { fields.prefix = "daq.nd://x"; }},
        {"empty address", [](ConnectionStringFields& fields) { fields.address = ""; }},
        {"address with '/'", [](ConnectionStringFields& fields) { fields.address = "device/local"; }},
        {"address with '?'", [](ConnectionStringFields& fields) { fields.address = "device?local"; }},
        {"address with '#'", [](ConnectionStringFields& fields) { fields.address = "device#local"; }},
        {"address starting with '['", [](ConnectionStringFields& fields) { fields.address = "[device.local"; }},
        {"IPv6 address with brackets",
         [](ConnectionStringFields& fields)
         {
             fields.addressKind = AddressKind::IPv6;
             fields.address = "[fe80::1]";
         }},
        {"Smart address without prefix \"daq\"", [](ConnectionStringFields& fields) { fields.addressKind = AddressKind::Smart; }},
        {"prefix \"daq\" without a Smart address", [](ConnectionStringFields& fields) { fields.prefix = "daq"; }},
        {"Unknown address with a port and path", [](ConnectionStringFields& fields) { fields.addressKind = AddressKind::Unknown; }},
        {"address kind mismatch", [](ConnectionStringFields& fields) { fields.addressKind = AddressKind::IPv4; }},
        {"path without leading '/'", [](ConnectionStringFields& fields) { fields.path = "path"; }},
        {"path with '?'", [](ConnectionStringFields& fields) { fields.path = "/pa?th"; }},
        {"path with '#'", [](ConnectionStringFields& fields) { fields.path = "/pa#th"; }},
        {"option key with '&'", [](ConnectionStringFields& fields) { fields.options[0].first = "a&b"; }},
        {"option value with '='", [](ConnectionStringFields& fields) { fields.options[0].second = "1=2"; }},
        {"repeated option", [](ConnectionStringFields& fields) { fields.options[1].first = "a"; }},
    };

    for (const auto& [name, change] : changes)
    {
        SCOPED_TRACE(name);
        auto fields = hostFields();
        change(fields);
        EXPECT_THROW(fields.toString(), std::invalid_argument);
    }
}

TEST_F(ConnectionStringFieldsTest, IsPrefix)
{
    EXPECT_TRUE(isPrefix("daq.nd://"));
    EXPECT_FALSE(isPrefix("://"));
    EXPECT_FALSE(isPrefix("daq.nd://device.local"));
    EXPECT_FALSE(isPrefix("daq.nd"));
}

TEST_F(ConnectionStringFieldsTest, NormalizeConnectionString)
{
    EXPECT_EQ(normalizeConnectionString("daq.nd://device.local/"), "daq.nd://device.local");
    EXPECT_EQ(normalizeConnectionString("daq.nd://device.local:7420/?a=1"), "daq.nd://device.local:7420?a=1");
    EXPECT_EQ(normalizeConnectionString("daq.nd://device.local/path"), "daq.nd://device.local/path");
    EXPECT_EQ(normalizeConnectionString("daq.nd://"), "daq.nd://");
}

TEST_F(ConnectionStringFieldsTest, ClassifyAddress)
{
    EXPECT_EQ(classifyAddress("192.168.1.10"), AddressKind::IPv4);
    EXPECT_EQ(classifyAddress("256.1.1.1"), AddressKind::Hostname);
    EXPECT_EQ(classifyAddress("1.2.3"), AddressKind::Hostname);
    EXPECT_EQ(classifyAddress("1.2.3.4.5"), AddressKind::Hostname);
    EXPECT_EQ(classifyAddress("1.2.3.x"), AddressKind::Hostname);
    EXPECT_EQ(classifyAddress("fe80::1%eth0"), AddressKind::IPv6);
    EXPECT_EQ(classifyAddress("device0"), AddressKind::Hostname);
}

TEST_F(ConnectionStringFieldsTest, FindOption)
{
    auto fields = hostFields();
    const auto& constFields = fields;

    ASSERT_NE(constFields.findOption("b"), nullptr);
    ASSERT_EQ(*constFields.findOption("b"), "2");
    ASSERT_EQ(constFields.findOption("c"), nullptr);

    *fields.findOption("a") = "3";
    ASSERT_EQ(fields.options[0].second, "3");
}

TEST_F(ConnectionStringFieldsTest, Equality)
{
    auto reordered = hostFields();
    std::swap(reordered.options[0], reordered.options[1]);
    ASSERT_EQ(reordered, hostFields());

    auto changed = hostFields();
    changed.options[1].second = "3";
    ASSERT_NE(changed, hostFields());
}

TEST_F(ConnectionStringFieldsTest, EqualityWithRepeatedOptionIsSymmetric)
{
    auto repeated = hostFields();
    repeated.options[1] = repeated.options[0];
    ASSERT_NE(repeated, hostFields());
    ASSERT_NE(hostFields(), repeated);
}
