#include <opendaq/address_info_utils.h>
#include <gtest/gtest.h>

using AddressInfoUtilsTest = testing::Test;

BEGIN_NAMESPACE_OPENDAQ

TEST_F(AddressInfoUtilsTest, GetPort)
{
    EXPECT_EQ(getConnectionStringPort("daq.nd://127.0.0.1:7420/").value_or(-1), 7420);
    EXPECT_EQ(getConnectionStringPort("daq.nd://127.0.0.1:7420").value_or(-1), 7420);
    EXPECT_EQ(getConnectionStringPort("daq.nd://host.local:7422/path?x=1").value_or(-1), 7422);
    EXPECT_EQ(getConnectionStringPort("daq.nd://[::1]:7420/").value_or(-1), 7420);

    EXPECT_FALSE(getConnectionStringPort("daq.nd://127.0.0.1").has_value());
    EXPECT_FALSE(getConnectionStringPort("daq.nd://127.0.0.1/path").has_value());
    EXPECT_FALSE(getConnectionStringPort("daq.nd://[::1]/").has_value());
    EXPECT_FALSE(getConnectionStringPort("daq.nd://fe80::1/").has_value());
    EXPECT_FALSE(getConnectionStringPort("daq.nd://127.0.0.1:/").has_value());
    EXPECT_FALSE(getConnectionStringPort("daq.nd://127.0.0.1:port/").has_value());
    EXPECT_FALSE(getConnectionStringPort("daq://openDAQ_123").has_value());
    EXPECT_FALSE(getConnectionStringPort("no-prefix").has_value());
    EXPECT_FALSE(getConnectionStringPort(nullptr).has_value());
}

TEST_F(AddressInfoUtilsTest, ReplacePort)
{
    EXPECT_EQ(replaceConnectionStringPort("daq.nd://127.0.0.1:7420/", 7422), "daq.nd://127.0.0.1:7422/");
    EXPECT_EQ(replaceConnectionStringPort("daq.nd://127.0.0.1", 7422), "daq.nd://127.0.0.1:7422");
    EXPECT_EQ(replaceConnectionStringPort("daq.nd://[::1]:7420/path", 7422), "daq.nd://[::1]:7422/path");
    EXPECT_EQ(replaceConnectionStringPort("daq.nd://fe80::1/", 7422), "daq.nd://fe80::1/");
}

END_NAMESPACE_OPENDAQ
