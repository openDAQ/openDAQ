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
    EXPECT_FALSE(toAddressType(utils::AddressKind::Unknown).has_value());
}

END_NAMESPACE_OPENDAQ
