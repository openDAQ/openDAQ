#include <gtest/gtest.h>
#include <daq_discovery/daq_discovery_client.h>

using namespace daq::discovery;

namespace
{

MdnsDiscoveredDevice service(const std::string& serviceName,
                             const std::string& canonicalName,
                             const std::string& manufacturer,
                             const std::string& serialNumber)
{
    MdnsDiscoveredDevice device{};
    device.serviceName = serviceName;
    device.serviceInstance = canonicalName + "." + serviceName;
    device.canonicalName = canonicalName;
    device.ipv4Addresses = {"192.168.1.50"};
    if (!manufacturer.empty())
        device.properties["manufacturer"] = manufacturer;
    if (!serialNumber.empty())
        device.properties["serialNumber"] = serialNumber;
    return device;
}

}

TEST(GroupMdnsServicesTest, ServicesOfOneDeviceShareAGroup)
{
    const auto groups = DiscoveryClient::groupMdnsServices({service("_ws._tcp.local.", "acme_sn1.local.", "Acme", "SN1"),
                                                            service("_wss._tcp.local.", "acme_sn1.local.", "Acme", "SN1")});

    ASSERT_EQ(groups.size(), 1u);
    ASSERT_EQ(groups[0].id, "Acme_SN1");
    ASSERT_EQ(groups[0].canonicalName, "acme_sn1.local.");
    ASSERT_EQ(groups[0].services.size(), 2u);
    ASSERT_EQ(groups[0].services[0].serviceName, "_ws._tcp.local.");
    ASSERT_EQ(groups[0].services[1].serviceName, "_wss._tcp.local.");
}

TEST(GroupMdnsServicesTest, DevicesWithDifferentIdentitiesAreSeparate)
{
    const auto groups = DiscoveryClient::groupMdnsServices({service("_ws._tcp.local.", "acme_sn1.local.", "Acme", "SN1"),
                                                            service("_ws._tcp.local.", "acme_sn2.local.", "Acme", "SN2"),
                                                            service("_wss._tcp.local.", "acme_sn1.local.", "Acme", "SN1")});

    ASSERT_EQ(groups.size(), 2u);
    ASSERT_EQ(groups[0].id, "Acme_SN1");
    ASSERT_EQ(groups[0].services.size(), 2u);
    ASSERT_EQ(groups[1].id, "Acme_SN2");
    ASSERT_EQ(groups[1].services.size(), 1u);
}

TEST(GroupMdnsServicesTest, IdentityIsNotAJoinedString)
{
    const auto groups = DiscoveryClient::groupMdnsServices({service("_ws._tcp.local.", "a_b_c.local.", "A_B", "C"),
                                                            service("_ws._tcp.local.", "a_b_c.local.", "A", "B_C")});

    ASSERT_EQ(groups.size(), 2u);
}

TEST(GroupMdnsServicesTest, ServicesWithoutIdentityAreNotGrouped)
{
    const auto groups = DiscoveryClient::groupMdnsServices({service("_ws._tcp.local.", "host.local.", "", ""),
                                                            service("_wss._tcp.local.", "host.local.", "", ""),
                                                            service("_ws._tcp.local.", "host.local.", "Acme", ""),
                                                            service("_wss._tcp.local.", "host.local.", "Acme", ""),
                                                            service("_ws._tcp.local.", "host.local.", "", "SN1"),
                                                            service("_wss._tcp.local.", "host.local.", "", "SN1")});

    ASSERT_EQ(groups.size(), 6u);
    for (const auto& group : groups)
    {
        ASSERT_EQ(group.id, "");
        ASSERT_EQ(group.canonicalName, "host.local.");
        ASSERT_EQ(group.services.size(), 1u);
    }
}

TEST(GroupMdnsServicesTest, GroupsKeepTheOrderOfFirstAppearance)
{
    const auto groups = DiscoveryClient::groupMdnsServices({service("_ws._tcp.local.", "acme_sn2.local.", "Acme", "SN2"),
                                                            service("_ws._tcp.local.", "host.local.", "", ""),
                                                            service("_ws._tcp.local.", "acme_sn1.local.", "Acme", "SN1"),
                                                            service("_wss._tcp.local.", "acme_sn2.local.", "Acme", "SN2")});

    ASSERT_EQ(groups.size(), 3u);
    ASSERT_EQ(groups[0].id, "Acme_SN2");
    ASSERT_EQ(groups[0].services.size(), 2u);
    ASSERT_EQ(groups[1].id, "");
    ASSERT_EQ(groups[2].id, "Acme_SN1");
}

TEST(GroupMdnsServicesTest, NoServicesNoGroups)
{
    ASSERT_TRUE(DiscoveryClient::groupMdnsServices({}).empty());
}
