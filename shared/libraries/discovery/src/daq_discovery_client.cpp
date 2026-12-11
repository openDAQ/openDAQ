#include <daq_discovery/daq_discovery_client.h>
#include <coreobjects/property_factory.h>
#include <coreobjects/property_object_protected_ptr.h>
#include <coreobjects/property_object_factory.h>
#include <map>
#include <set>
#include <tuple>

BEGIN_NAMESPACE_DISCOVERY

namespace
{

void intersectAddresses(std::unordered_set<std::string>& common, const std::unordered_set<std::string>& addresses)
{
    for (auto it = common.begin(); it != common.end();)
        it = addresses.count(*it) ? std::next(it) : common.erase(it);
}

void collectDroppedAddresses(const std::unordered_set<std::string>& addresses,
                             const std::unordered_set<std::string>& common,
                             std::set<std::string>& dropped)
{
    for (const auto& address : addresses)
    {
        if (!common.count(address))
            dropped.insert(address);
    }
}

std::string droppedAddressesMessage(const MdnsDiscoveredServiceGroup& group, const std::set<std::string>& dropped)
{
    std::string addresses;
    for (const auto& address : dropped)
        addresses += (addresses.empty() ? "" : ", ") + address;

    return "Dropping addresses " + addresses + " of " + group.canonicalName + ": not all of its mDNS services are announced at them";
}

}

DiscoveryClient::DiscoveryClient(std::unordered_set<std::string> requiredCaps, WarningCallback onWarning)
    : requiredCaps(std::move(requiredCaps))
    , onWarning(std::move(onWarning))
{
}

void DiscoveryClient::initMdnsClient(const ListPtr<IString>& serviceNames, std::chrono::milliseconds discoveryDuration)
{
    mdnsClient = std::make_shared<MDNSDiscoveryClient>(serviceNames);
    mdnsClient->setDiscoveryDuration(discoveryDuration);
}

std::vector<MdnsDiscoveredDevice> DiscoveryClient::discoverMdnsDevices() const
{
    std::vector<MdnsDiscoveredDevice> discovered;
    if (mdnsClient == nullptr)
        return discovered;

    auto mdnsDevices = mdnsClient->getAvailableDevices();

    for (auto& device : mdnsDevices)
    {
        if (verifyDiscoveredDevice(device))
        {
            device.properties.erase("caps");
            if (device.getPropertyOrDefault("sdkVersion").empty())
                device.properties["sdkVersion"] = "<3.10.3";
            discovered.push_back(device);
        }
    }

    return discovered;
}

std::vector<MdnsDiscoveredServiceGroup> DiscoveryClient::discoverMdnsServiceGroups() const
{
    return groupMdnsServices(discoverMdnsDevices(), onWarning);
}

std::vector<MdnsDiscoveredServiceGroup> DiscoveryClient::groupMdnsServices(std::vector<MdnsDiscoveredDevice> services, const WarningCallback& onWarning)
{
    std::vector<MdnsDiscoveredServiceGroup> groups;
    std::map<std::tuple<std::string, std::string, std::string, std::set<std::string>>, size_t> groupIndexByKey;

    for (auto& service : services)
    {
        const auto manufacturer = service.getPropertyOrDefault("manufacturer");
        const auto serialNumber = service.getPropertyOrDefault("serialNumber");
        // Without an identity, mDNS lists a service once per address, which may belong to different devices
        std::set<std::string> addresses;
        if (manufacturer.empty() || serialNumber.empty())
        {
            addresses.insert(service.ipv4Addresses.begin(), service.ipv4Addresses.end());
            addresses.insert(service.ipv6Addresses.begin(), service.ipv6Addresses.end());
        }

        const auto [it, inserted] = groupIndexByKey.emplace(
            std::make_tuple(service.canonicalName, manufacturer, serialNumber, std::move(addresses)), groups.size());
        if (inserted)
        {
            auto& group = groups.emplace_back();
            group.canonicalName = service.canonicalName;
            group.manufacturer = manufacturer;
            group.serialNumber = serialNumber;
            group.ipv4Addresses = service.ipv4Addresses;
            group.ipv6Addresses = service.ipv6Addresses;
        }
        groups[it->second].services.push_back(std::move(service));
    }

    for (auto& group : groups)
    {
        for (const auto& service : group.services)
        {
            intersectAddresses(group.ipv4Addresses, service.ipv4Addresses);
            intersectAddresses(group.ipv6Addresses, service.ipv6Addresses);
        }

        if (!onWarning)
            continue;

        std::set<std::string> dropped;
        for (const auto& service : group.services)
        {
            collectDroppedAddresses(service.ipv4Addresses, group.ipv4Addresses, dropped);
            collectDroppedAddresses(service.ipv6Addresses, group.ipv6Addresses, dropped);
        }

        if (!dropped.empty())
            onWarning(droppedAddressesMessage(group, dropped));
    }

    return groups;
}

template <typename T>
void addInfoProperty(PropertyObjectPtr& info, std::string propName, T propValue)
{
    if (info.hasProperty(propName))
    {
        if (auto protectedObj = info.asPtrOrNull<IPropertyObjectProtected>(); protectedObj.assigned())
        {
            protectedObj.setProtectedPropertyValue(propName, propValue);
        }
        else
        {
            // Ignore errors
            info->setPropertyValue(String(propName), static_cast<daq::BaseObjectPtr>(propValue));
        }
    }
    else
    {
        PropertyBuilderPtr builder;

        if constexpr (std::is_same_v<T, std::string>)
        {
            builder = StringPropertyBuilder(propName, propValue);
        }
        else if constexpr (std::is_integral_v<T>)
        {
            builder = IntPropertyBuilder(propName, propValue);
        }
        else if constexpr (std::is_floating_point_v<T>)
        {
            builder = DoublePropertyBuilder(propName, propValue);
        }
        else if constexpr (std::is_same_v<T, bool>)
        {
            builder = BoolProperty(propName, propValue);
        }

        if (builder.assigned())
        {
            builder.setReadOnly(true);
            info.addProperty(builder.build());
        }
    }
}

void DiscoveryClient::populateDiscoveredInfoProperties(PropertyObjectPtr& info,
                                                       const MdnsDiscoveredDevice& device,
                                                       const PropertyObjectPtr& defaultConnectedClientInfo = nullptr)
{
    for (const auto& prop : device.properties)
    {
        if (prop.first.find(discovery_common::DiscoveryUtils::CONNECTED_CLIENT_INFO_KEY_PREFIX) == std::string::npos)
            addInfoProperty(info, prop.first, prop.second);
    }
    discovery_common::DiscoveryUtils::populateConnectedClientsInfo(info, defaultConnectedClientInfo, device.properties);
}

ErrCode DiscoveryClient::applyIpConfiguration(const StringPtr& manufacturer,
                                              const StringPtr& serialNumber,
                                              const StringPtr& ifaceName,
                                              const PropertyObjectPtr& config)
{
    using namespace discovery_common;

    TxtProperties requestProperties;
    requestProperties["manufacturer"] = manufacturer.toStdString();
    requestProperties["serialNumber"] = serialNumber.toStdString();
    requestProperties["ifaceName"] = ifaceName.toStdString();
    IpModificationUtils::encodeIpConfiguration(config, requestProperties);

    return mdnsClient->requestIpConfigModification(IpModificationUtils::DAQ_IP_MODIFICATION_SERVICE_NAME, requestProperties);
}

ErrCode DiscoveryClient::requestIpConfiguration(const StringPtr& manufacturer,
                                                const StringPtr& serialNumber,
                                                const StringPtr& ifaceName,
                                                PropertyObjectPtr& config)
{
    using namespace discovery_common;

    TxtProperties requestProperties;
    requestProperties["manufacturer"] = manufacturer.toStdString();
    requestProperties["serialNumber"] = serialNumber.toStdString();
    requestProperties["ifaceName"] = ifaceName.toStdString();

    TxtProperties responseProperties;
    ErrCode errCode =
        mdnsClient->requestCurrentIpConfiguration(IpModificationUtils::DAQ_IP_MODIFICATION_SERVICE_NAME, requestProperties, responseProperties);
    OPENDAQ_RETURN_IF_FAILED(errCode);

    errCode = daqTry([&]()
    {
        if (responseProperties["manufacturer"] != manufacturer.toStdString() ||
            responseProperties["serialNumber"] != serialNumber.toStdString() ||
            responseProperties["ifaceName"] != ifaceName.toStdString())
        {
            return DAQ_MAKE_ERROR_INFO(OPENDAQ_ERR_GENERALERROR, "Incorrect device or interface requisites in server response");
        }
        config = IpModificationUtils::populateIpConfigProperties(responseProperties);
        return OPENDAQ_SUCCESS;
    });
    OPENDAQ_RETURN_IF_FAILED(errCode);
    return errCode;
}

bool DiscoveryClient::verifyDiscoveredDevice(const MdnsDiscoveredDevice& discoveredDevice) const
{
    if (discoveredDevice.ipv4Addresses.empty() && discoveredDevice.ipv6Addresses.empty())
        return false;

    std::unordered_set<std::string> requiredCapsCopy = requiredCaps;
    auto caps = discoveredDevice.getPropertyOrDefault("caps");
    std::stringstream ss(caps);
    std::string segment;

    while (std::getline(ss, segment, ','))
    {
        // Replace legacy caps tag "TMS" with "OPENDAQ"
        // Replace legacy caps tag "WS" with "LT"
        if (segment == "TMS")
            segment = "OPENDAQ";
        else if (segment == "WS")
            segment = "LT";

        if (requiredCapsCopy.count(segment))
            requiredCapsCopy.erase(segment);
    }

    return requiredCapsCopy.empty();
}

END_NAMESPACE_DISCOVERY
