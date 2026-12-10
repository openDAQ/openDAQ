#include <gtest/gtest.h>
#include <daq_discovery/daq_discovery_client.h>
#include <discovery_server/mdnsdiscovery_server.h>
#include <coreobjects/property_factory.h>
#include <coreobjects/property_object_factory.h>
#include <coretypes/dictobject_factory.h>
#include <boost/uuid/uuid_generators.hpp>
#include <boost/uuid/uuid_io.hpp>
#include <algorithm>
#include <functional>
#include <set>

using namespace daq;
using namespace daq::discovery;

namespace
{

constexpr auto ServiceA = "_daq-group-test-a._tcp.local.";
constexpr auto ServiceB = "_daq-group-test-b._tcp.local.";
constexpr auto ServiceC = "_daq-group-test-c._tcp.local.";
constexpr auto Manufacturer = "GroupTestManufacturer";
constexpr auto Caps = "GROUP_TEST";
constexpr int MaxDiscoveryRounds = 10;

std::string toLower(std::string text)
{
    std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return text;
}

}

class DiscoverServiceGroupsTest : public testing::Test
{
protected:
    void SetUp() override
    {
        serialNumber = boost::uuids::to_string(boost::uuids::random_generator()());
        server = std::make_unique<discovery_server::MDNSDiscoveryServer>(Dict<IString, IBaseObject>());
    }

    void TearDown() override
    {
        for (const auto& id : registeredIds)
            server->unregisterService(id);
        server.reset();
    }

    static PropertyObjectPtr createDeviceInfo(const std::string& manufacturer, const std::string& serialNumber)
    {
        auto info = PropertyObject();
        if (!manufacturer.empty())
            info.addProperty(StringPropertyBuilder("manufacturer", manufacturer).setReadOnly(true).build());
        if (!serialNumber.empty())
            info.addProperty(StringPropertyBuilder("serialNumber", serialNumber).setReadOnly(true).build());
        info.addProperty(ObjectProperty("activeClientConnections", PropertyObject()));
        return info;
    }

    void registerService(const std::string& serviceName, uint16_t port, const std::string& caps, const PropertyObjectPtr& deviceInfo)
    {
        const auto id = serviceName + "/" + std::to_string(registeredIds.size());
        discovery_server::MdnsDiscoveredService service(serviceName, port, {{"caps", caps}}, deviceInfo);
        ASSERT_TRUE(server->registerService(id, service));
        registeredIds.push_back(id);
    }

    static DiscoveryClient createClient(const std::vector<std::string>& serviceNames, std::unordered_set<std::string> caps = {Caps})
    {
        DiscoveryClient client(std::move(caps));
        auto names = List<IString>();
        for (const auto& name : serviceNames)
            names.pushBack(name);
        client.initMdnsClient(names);
        return client;
    }

    static std::vector<MdnsDiscoveredServiceGroup> discoverGroupsUntil(const DiscoveryClient& client,
                                                                       const std::function<bool(const std::vector<MdnsDiscoveredServiceGroup>&)>& done)
    {
        std::vector<MdnsDiscoveredServiceGroup> groups;
        for (int round = 0; round < MaxDiscoveryRounds; ++round)
        {
            groups = client.discoverMdnsServiceGroups();
            if (done(groups))
                break;
        }
        return groups;
    }

    static std::vector<MdnsDiscoveredServiceGroup> groupsWithId(const std::vector<MdnsDiscoveredServiceGroup>& groups, const std::string& id)
    {
        std::vector<MdnsDiscoveredServiceGroup> matching;
        std::copy_if(groups.begin(), groups.end(), std::back_inserter(matching), [&id](const auto& group) { return group.id == id; });
        return matching;
    }

    static std::set<std::string> serviceNamesOf(const MdnsDiscoveredServiceGroup& group)
    {
        std::set<std::string> names;
        for (const auto& service : group.services)
            names.insert(service.serviceName);
        return names;
    }

    std::string deviceId() const
    {
        return std::string(Manufacturer) + "_" + serialNumber;
    }

    std::string serialNumber;
    std::unique_ptr<discovery_server::MDNSDiscoveryServer> server;
    std::vector<std::string> registeredIds;
};

TEST_F(DiscoverServiceGroupsTest, ServicesOfOneDeviceShareAGroup)
{
    const auto info = createDeviceInfo(Manufacturer, serialNumber);
    registerService(ServiceA, 7420, Caps, info);
    registerService(ServiceB, 7421, Caps, info);

    const auto client = createClient({ServiceA, ServiceB});
    const auto groups = discoverGroupsUntil(client,
                                            [this](const auto& groups)
                                            {
                                                const auto mine = groupsWithId(groups, deviceId());
                                                return mine.size() == 1 && mine[0].services.size() == 2;
                                            });

    const auto mine = groupsWithId(groups, deviceId());
    ASSERT_EQ(mine.size(), 1u);
    ASSERT_EQ(mine[0].canonicalName, toLower(deviceId()) + ".local.");
    ASSERT_EQ(serviceNamesOf(mine[0]), (std::set<std::string>{ServiceA, ServiceB}));

    for (const auto& service : mine[0].services)
    {
        ASSERT_EQ(service.servicePort, service.serviceName == ServiceA ? 7420u : 7421u);
        ASSERT_EQ(service.canonicalName, mine[0].canonicalName);
        ASSERT_EQ(service.getPropertyOrDefault("caps", "none"), "none");
        ASSERT_EQ(service.getPropertyOrDefault("serialNumber"), serialNumber);
        ASSERT_FALSE(service.ipv4Addresses.empty() && service.ipv6Addresses.empty());
    }
}

TEST_F(DiscoverServiceGroupsTest, FlatDiscoveryKeepsOneEntryPerService)
{
    const auto info = createDeviceInfo(Manufacturer, serialNumber);
    registerService(ServiceA, 7420, Caps, info);
    registerService(ServiceB, 7421, Caps, info);

    const auto client = createClient({ServiceA, ServiceB});
    std::vector<MdnsDiscoveredDevice> mine;
    for (int round = 0; round < MaxDiscoveryRounds && mine.size() != 2; ++round)
    {
        mine.clear();
        for (const auto& device : client.discoverMdnsDevices())
        {
            if (device.getPropertyOrDefault("serialNumber") == serialNumber)
                mine.push_back(device);
        }
    }

    ASSERT_EQ(mine.size(), 2u);
    ASSERT_NE(mine[0].serviceName, mine[1].serviceName);
}

TEST_F(DiscoverServiceGroupsTest, ServicesWithoutRequiredCapsAreLeftOut)
{
    const auto info = createDeviceInfo(Manufacturer, serialNumber);
    registerService(ServiceA, 7420, Caps, info);
    registerService(ServiceC, 7422, "OTHER", info);

    const auto anyCapsClient = createClient({ServiceA, ServiceC}, {});
    const auto all = discoverGroupsUntil(anyCapsClient,
                                         [this](const auto& groups)
                                         {
                                             const auto mine = groupsWithId(groups, deviceId());
                                             return mine.size() == 1 && mine[0].services.size() == 2;
                                         });
    ASSERT_EQ(serviceNamesOf(groupsWithId(all, deviceId()).at(0)), (std::set<std::string>{ServiceA, ServiceC}));

    const auto client = createClient({ServiceA, ServiceC});
    const auto groups = discoverGroupsUntil(client, [this](const auto& groups) { return groupsWithId(groups, deviceId()).size() == 1; });

    const auto mine = groupsWithId(groups, deviceId());
    ASSERT_EQ(mine.size(), 1u);
    ASSERT_EQ(serviceNamesOf(mine[0]), std::set<std::string>{ServiceA});
}

TEST_F(DiscoverServiceGroupsTest, DevicesWithDifferentSerialNumbersAreSeparate)
{
    const auto otherSerialNumber = serialNumber + "-other";
    registerService(ServiceA, 7420, Caps, createDeviceInfo(Manufacturer, serialNumber));
    registerService(ServiceA, 7430, Caps, createDeviceInfo(Manufacturer, otherSerialNumber));

    const auto otherId = std::string(Manufacturer) + "_" + otherSerialNumber;
    const auto client = createClient({ServiceA});
    const auto groups = discoverGroupsUntil(client,
                                            [&](const auto& groups)
                                            { return groupsWithId(groups, deviceId()).size() == 1 && groupsWithId(groups, otherId).size() == 1; });

    const auto mine = groupsWithId(groups, deviceId());
    const auto other = groupsWithId(groups, otherId);
    ASSERT_EQ(mine.size(), 1u);
    ASSERT_EQ(other.size(), 1u);
    ASSERT_EQ(mine[0].services.size(), 1u);
    ASSERT_EQ(mine[0].services[0].servicePort, 7420u);
    ASSERT_EQ(other[0].services.size(), 1u);
    ASSERT_EQ(other[0].services[0].servicePort, 7430u);
    ASSERT_NE(mine[0].canonicalName, other[0].canonicalName);
}

TEST_F(DiscoverServiceGroupsTest, ServicesWithoutIdentityAreNotGrouped)
{
    const auto info = createDeviceInfo("", "");
    registerService(ServiceA, 7420, Caps, info);
    registerService(ServiceB, 7421, Caps, info);

    const auto isOurs = [](const MdnsDiscoveredServiceGroup& group)
    { return group.services.at(0).serviceName == ServiceA || group.services.at(0).serviceName == ServiceB; };

    const auto client = createClient({ServiceA, ServiceB});
    const auto groups = discoverGroupsUntil(client,
                                            [&](const auto& groups)
                                            {
                                                std::set<std::string> seen;
                                                for (const auto& group : groups)
                                                {
                                                    if (isOurs(group))
                                                        seen.insert(group.services.at(0).serviceName);
                                                }
                                                return seen.size() == 2;
                                            });

    std::set<std::string> seen;
    for (const auto& group : groups)
    {
        if (!isOurs(group))
            continue;

        ASSERT_EQ(group.id, "");
        ASSERT_EQ(group.services.size(), 1u);
        const auto& service = group.services[0];
        ASSERT_FALSE(service.ipv4Addresses.empty() && service.ipv6Addresses.empty());
        seen.insert(service.serviceName);
    }

    ASSERT_EQ(seen, (std::set<std::string>{ServiceA, ServiceB}));
}
