/*
 * Copyright 2022-2026 openDAQ d.o.o.
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#pragma once
#include <coreobjects/property_object_ptr.h>
#include <daq_discovery/mdnsdiscovery_client.h>
#include <functional>

BEGIN_NAMESPACE_DISCOVERY

struct MdnsDiscoveredServiceGroup
{
    std::string canonicalName;
    std::string manufacturer;
    std::string serialNumber;
    // Addresses every service is reachable at
    std::unordered_set<std::string> ipv4Addresses;
    std::unordered_set<std::string> ipv6Addresses;
    std::vector<MdnsDiscoveredDevice> services;
};

using WarningCallback = std::function<void(const std::string& message)>;

class DiscoveryClient final
{
public:
    explicit DiscoveryClient(std::unordered_set<std::string> requiredCaps = {}, WarningCallback onWarning = nullptr);
    
    void initMdnsClient(const ListPtr<IString>& serviceNames, std::chrono::milliseconds discoveryDuration = 500ms);
    std::vector<MdnsDiscoveredDevice> discoverMdnsDevices() const;
    std::vector<MdnsDiscoveredServiceGroup> discoverMdnsServiceGroups() const;

    static std::vector<MdnsDiscoveredServiceGroup> groupMdnsServices(std::vector<MdnsDiscoveredDevice> services,
                                                                     const WarningCallback& onWarning = nullptr);

    static void populateDiscoveredInfoProperties(PropertyObjectPtr& info,
                                                 const MdnsDiscoveredDevice& device,
                                                 const PropertyObjectPtr& defaultConnectedClientInfo);

    ErrCode applyIpConfiguration(const StringPtr& manufacturer,
                                 const StringPtr& serialNumber,
                                 const StringPtr& ifaceName,
                                 const PropertyObjectPtr& config);

    ErrCode requestIpConfiguration(const StringPtr& manufacturer,
                                   const StringPtr& serialNumber,
                                   const StringPtr& ifaceName,
                                   PropertyObjectPtr& config);

protected:
    bool verifyDiscoveredDevice(const MdnsDiscoveredDevice& discoveredDevice) const;
    static void populateConnectedClientsInfo(PropertyObjectPtr& info, const MdnsDiscoveredDevice& device);

    std::shared_ptr<MDNSDiscoveryClient> mdnsClient;
    std::unordered_set<std::string> requiredCaps;
    WarningCallback onWarning;
};

END_NAMESPACE_DISCOVERY
