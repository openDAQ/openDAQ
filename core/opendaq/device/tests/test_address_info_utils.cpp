#include <opendaq/address_info_utils.h>
#include <gtest/gtest.h>

using AddressInfoUtilsTest = testing::Test;

BEGIN_NAMESPACE_OPENDAQ

TEST_F(AddressInfoUtilsTest, AddressKindMapping)
{
    EXPECT_EQ(toAddressType(utils::AddressKind::IPv4), AddressType::IPv4);
    EXPECT_EQ(toAddressType(utils::AddressKind::IPv6), AddressType::IPv6);
    EXPECT_FALSE(toAddressType(utils::AddressKind::Hostname).has_value());
    EXPECT_FALSE(toAddressType(utils::AddressKind::Smart).has_value());

    EXPECT_EQ(toAddressKind(AddressType::IPv4), utils::AddressKind::IPv4);
    EXPECT_EQ(toAddressKind(AddressType::IPv6), utils::AddressKind::IPv6);
}

TEST_F(AddressInfoUtilsTest, GetPort)
{
    EXPECT_EQ(getConnectionStringPort("daq.nd://127.0.0.1:7420/").value_or(-1), 7420);
    EXPECT_EQ(getConnectionStringPort("daq.nd://[::1]:7420/").value_or(-1), 7420);

    EXPECT_FALSE(getConnectionStringPort("daq.nd://127.0.0.1").has_value());
    EXPECT_FALSE(getConnectionStringPort("daq.nd://[::1]/").has_value());
    EXPECT_FALSE(getConnectionStringPort("daq.nd://[::1/").has_value());
    EXPECT_FALSE(getConnectionStringPort("daq.nd://fe80::1/").has_value());
    EXPECT_FALSE(getConnectionStringPort("daq.nd://127.0.0.1:/").has_value());
    EXPECT_FALSE(getConnectionStringPort("daq.nd://127.0.0.1:port/").has_value());
    EXPECT_FALSE(getConnectionStringPort("daq.nd://127.0.0.1:123456/").has_value());
    EXPECT_FALSE(getConnectionStringPort("daq.nd://127.0.0.1:65536/").has_value());
    EXPECT_FALSE(getConnectionStringPort("no-prefix").has_value());
    EXPECT_FALSE(getConnectionStringPort(nullptr).has_value());
}

TEST_F(AddressInfoUtilsTest, ReplacePort)
{
    EXPECT_EQ(replaceConnectionStringPort("daq.nd://127.0.0.1:7420/", 7422), "daq.nd://127.0.0.1:7422/");
    EXPECT_EQ(replaceConnectionStringPort("daq.nd://127.0.0.1", 7422), "daq.nd://127.0.0.1:7422");
    EXPECT_EQ(replaceConnectionStringPort("daq.nd://[::1]:7420/path", 7422), "daq.nd://[::1]:7422/path");
    EXPECT_EQ(replaceConnectionStringPort("daq.nd://fe80::1/", 7422), "daq.nd://fe80::1/");
    EXPECT_EQ(replaceConnectionStringPort("daq.nd://[::1/", 7422), "daq.nd://[::1/");
}

END_NAMESPACE_OPENDAQ
