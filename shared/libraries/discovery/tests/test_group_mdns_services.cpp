#include <gtest/gtest.h>
#include <daq_discovery/daq_discovery_client.h>
#include <string>
#include <unordered_set>
#include <utility>
#include <vector>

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

using Identity = std::pair<std::string, std::string>;

Identity identityOf(const MdnsDiscoveredServiceGroup& group)
{
    return {group.manufacturer, group.serialNumber};
}

}

TEST(GroupMdnsServicesTest, ServicesOfOneDeviceShareAGroup)
{
    const auto groups = DiscoveryClient::groupMdnsServices({service("_ws._tcp.local.", "acme_sn1.local.", "Acme", "SN1"),
                                                            service("_wss._tcp.local.", "acme_sn1.local.", "Acme", "SN1")});

    ASSERT_EQ(groups.size(), 1u);
    ASSERT_EQ(identityOf(groups[0]), Identity("Acme", "SN1"));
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
    ASSERT_EQ(identityOf(groups[0]), Identity("Acme", "SN1"));
    ASSERT_EQ(groups[0].services.size(), 2u);
    ASSERT_EQ(identityOf(groups[1]), Identity("Acme", "SN2"));
    ASSERT_EQ(groups[1].services.size(), 1u);
}

TEST(GroupMdnsServicesTest, IdentityIsNotAJoinedString)
{
    const auto groups = DiscoveryClient::groupMdnsServices({service("_ws._tcp.local.", "a_b_c.local.", "A_B", "C"),
                                                            service("_ws._tcp.local.", "a_b_c.local.", "A", "B_C")});

    ASSERT_EQ(groups.size(), 2u);
}

TEST(GroupMdnsServicesTest, ServicesWithoutIdentityAreGroupedByHost)
{
    const auto groups = DiscoveryClient::groupMdnsServices({service("_ws._tcp.local.", "host.local.", "", ""),
                                                            service("_wss._tcp.local.", "host.local.", "", ""),
                                                            service("_ws._tcp.local.", "host.local.", "Acme", ""),
                                                            service("_wss._tcp.local.", "host.local.", "Acme", ""),
                                                            service("_ws._tcp.local.", "host.local.", "", "SN1"),
                                                            service("_wss._tcp.local.", "host.local.", "", "SN1"),
                                                            service("_ws._tcp.local.", "other.local.", "", "")});

    ASSERT_EQ(groups.size(), 4u);
    ASSERT_EQ(identityOf(groups[0]), Identity("", ""));
    ASSERT_EQ(identityOf(groups[1]), Identity("Acme", ""));
    ASSERT_EQ(identityOf(groups[2]), Identity("", "SN1"));
    for (size_t i = 0; i < 3; ++i)
    {
        ASSERT_EQ(groups[i].canonicalName, "host.local.");
        ASSERT_EQ(groups[i].services.size(), 2u);
        ASSERT_EQ(groups[i].services[0].serviceName, "_ws._tcp.local.");
        ASSERT_EQ(groups[i].services[1].serviceName, "_wss._tcp.local.");
    }
    ASSERT_EQ(identityOf(groups[3]), Identity("", ""));
    ASSERT_EQ(groups[3].canonicalName, "other.local.");
    ASSERT_EQ(groups[3].services.size(), 1u);
}

TEST(GroupMdnsServicesTest, ServicesWithoutIdentityAreGroupedByAddress)
{
    const auto at = [](const std::string& serviceName, const std::string& address)
    {
        auto device = service(serviceName, "host.local.", "", "");
        device.ipv4Addresses = {address};
        return device;
    };

    std::vector<std::string> warnings;
    const auto groups = DiscoveryClient::groupMdnsServices({at("_ws._tcp.local.", "192.168.1.50"),
                                                            at("_ws._tcp.local.", "10.0.0.5"),
                                                            at("_wss._tcp.local.", "192.168.1.50"),
                                                            at("_wss._tcp.local.", "10.0.0.5")},
                                                           [&warnings](const std::string& message) { warnings.push_back(message); });

    ASSERT_TRUE(warnings.empty());
    ASSERT_EQ(groups.size(), 2u);
    ASSERT_EQ(groups[0].ipv4Addresses, (std::unordered_set<std::string>{"192.168.1.50"}));
    ASSERT_EQ(groups[0].services.size(), 2u);
    ASSERT_EQ(groups[1].ipv4Addresses, (std::unordered_set<std::string>{"10.0.0.5"}));
    ASSERT_EQ(groups[1].services.size(), 2u);
}

TEST(GroupMdnsServicesTest, OneIdentityOnDifferentHostsIsSeparate)
{
    const auto groups = DiscoveryClient::groupMdnsServices({service("_ws._tcp.local.", "acme_sn1.local.", "Acme", "SN1"),
                                                            service("_wss._tcp.local.", "other.local.", "Acme", "SN1")});

    ASSERT_EQ(groups.size(), 2u);
    ASSERT_EQ(identityOf(groups[0]), Identity("Acme", "SN1"));
    ASSERT_EQ(groups[0].canonicalName, "acme_sn1.local.");
    ASSERT_EQ(identityOf(groups[1]), Identity("Acme", "SN1"));
    ASSERT_EQ(groups[1].canonicalName, "other.local.");
}

TEST(GroupMdnsServicesTest, GroupsKeepTheOrderOfFirstAppearance)
{
    const auto groups = DiscoveryClient::groupMdnsServices({service("_ws._tcp.local.", "acme_sn2.local.", "Acme", "SN2"),
                                                            service("_ws._tcp.local.", "host.local.", "", ""),
                                                            service("_ws._tcp.local.", "acme_sn1.local.", "Acme", "SN1"),
                                                            service("_wss._tcp.local.", "host.local.", "", ""),
                                                            service("_wss._tcp.local.", "acme_sn2.local.", "Acme", "SN2")});

    ASSERT_EQ(groups.size(), 3u);
    ASSERT_EQ(identityOf(groups[0]), Identity("Acme", "SN2"));
    ASSERT_EQ(groups[0].services.size(), 2u);
    ASSERT_EQ(identityOf(groups[1]), Identity("", ""));
    ASSERT_EQ(groups[1].services.size(), 2u);
    ASSERT_EQ(identityOf(groups[2]), Identity("Acme", "SN1"));
}

TEST(GroupMdnsServicesTest, GroupKeepsAddressesCommonToAllServices)
{
    auto ws = service("_ws._tcp.local.", "acme_sn1.local.", "Acme", "SN1");
    ws.ipv4Addresses = {"192.168.1.50", "10.0.0.5"};
    ws.ipv6Addresses = {"fe80::1", "fe80::2"};
    auto wss = service("_wss._tcp.local.", "acme_sn1.local.", "Acme", "SN1");
    wss.ipv4Addresses = {"10.0.0.5", "172.16.0.9"};
    wss.ipv6Addresses = {"fe80::2"};

    const auto groups = DiscoveryClient::groupMdnsServices({ws, wss});

    ASSERT_EQ(groups.size(), 1u);
    ASSERT_EQ(groups[0].ipv4Addresses, (std::unordered_set<std::string>{"10.0.0.5"}));
    ASSERT_EQ(groups[0].ipv6Addresses, (std::unordered_set<std::string>{"fe80::2"}));
}

TEST(GroupMdnsServicesTest, DroppedAddressesAreWarnedAboutOncePerGroup)
{
    auto ws1 = service("_ws._tcp.local.", "acme_sn1.local.", "Acme", "SN1");
    ws1.ipv4Addresses = {"192.168.1.50", "10.0.0.5"};
    ws1.ipv6Addresses = {"fe80::1", "fe80::2"};
    auto wss1 = service("_wss._tcp.local.", "acme_sn1.local.", "Acme", "SN1");
    wss1.ipv4Addresses = {"10.0.0.5", "172.16.0.9"};
    wss1.ipv6Addresses = {"fe80::1"};
    auto ws2 = service("_ws._tcp.local.", "acme_sn2.local.", "Acme", "SN2");
    ws2.ipv4Addresses = {"192.168.1.60", "10.0.0.6"};
    auto wss2 = service("_wss._tcp.local.", "acme_sn2.local.", "Acme", "SN2");
    wss2.ipv4Addresses = {"10.0.0.6"};

    std::vector<std::string> warnings;
    DiscoveryClient::groupMdnsServices({ws1, wss1, ws2, wss2}, [&warnings](const std::string& message) { warnings.push_back(message); });

    ASSERT_EQ(warnings.size(), 2u);
    for (const auto& dropped : {"acme_sn1.local.", "192.168.1.50", "172.16.0.9", "fe80::2"})
        ASSERT_NE(warnings[0].find(dropped), std::string::npos) << dropped;
    for (const auto& kept : {"10.0.0.5", "fe80::1", "acme_sn2.local."})
        ASSERT_EQ(warnings[0].find(kept), std::string::npos) << kept;
    ASSERT_NE(warnings[1].find("acme_sn2.local."), std::string::npos);
    ASSERT_NE(warnings[1].find("192.168.1.60"), std::string::npos);
}

TEST(GroupMdnsServicesTest, NoWarningWhenAllAddressesAreShared)
{
    std::vector<std::string> warnings;
    DiscoveryClient::groupMdnsServices({service("_ws._tcp.local.", "acme_sn1.local.", "Acme", "SN1"),
                                        service("_wss._tcp.local.", "acme_sn1.local.", "Acme", "SN1")},
                                       [&warnings](const std::string& message) { warnings.push_back(message); });

    ASSERT_TRUE(warnings.empty());
}

TEST(GroupMdnsServicesTest, NoServicesNoGroups)
{
    ASSERT_TRUE(DiscoveryClient::groupMdnsServices({}).empty());
}
