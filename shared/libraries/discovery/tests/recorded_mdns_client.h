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
#include <daq_discovery/mdnsdiscovery_client.h>
#include <coretypes/listobject_factory.h>
#include <algorithm>
#include <set>
#include <tuple>

class RecordedMdnsClient : public daq::discovery::MDNSDiscoveryClient
{
public:
    static constexpr auto ServiceA = "_a._tcp.local.";
    static constexpr auto ServiceB = "_b._tcp.local.";

    RecordedMdnsClient()
        : MDNSDiscoveryClient(daq::List<daq::IString>(ServiceA, ServiceB))
    {
    }

    void addService(const std::string& serviceName,
                    const std::string& host,
                    uint16_t port,
                    const daq::discovery_common::TxtProperties& txt)
    {
        const auto instance = host.substr(0, host.find('.')) + "." + serviceName;
        ptrRecords[instance] = {instance, serviceName};
        srvRecords[instance] = {instance, host, 0, 0, port};
        txtRecords[instance] = {instance, {txt.begin(), txt.end()}};
    }

    void addIpv4(const std::string& host, const std::string& address)
    {
        auto& record = aRecords[host];
        record.serviceQualified = host;
        record.addresses.push_back(address);
    }

    void addIpv6(const std::string& host, const std::string& address)
    {
        auto& record = aaaaRecords[host];
        record.serviceQualified = host;
        record.addresses.push_back(address);
    }

    void addSenderIpv4(const std::string& serviceName, const std::string& host, const std::string& address)
    {
        senderIPv4Addresses[host.substr(0, host.find('.')) + "." + serviceName].push_back(address);
    }

    // The records of one discovery round: an identified device with two services, a responder without
    // the identity keys, an openDAQ server without identity (empty keys), a device known only by the
    // sender address, a service nobody asked for and a service without any address
    void addRound()
    {
        const daq::discovery_common::TxtProperties acme1 = {{"manufacturer", "Acme"}, {"serialNumber", "SN1"}, {"caps", "OPENDAQ"}};
        addService(ServiceA, "acme_sn1.local.", 7420, acme1);
        addService(ServiceB, "acme_sn1.local.", 7421, acme1);
        addIpv4("acme_sn1.local.", "192.168.1.10");
        addIpv4("acme_sn1.local.", "10.0.0.10");
        addIpv6("acme_sn1.local.", "[fe80::10%3]");

        addService(ServiceA, "printer.local.", 631, {{"path", "/"}});
        addIpv4("printer.local.", "192.168.1.20");
        addIpv4("printer.local.", "10.0.0.20");

        addService(ServiceB, "lab-pc.local.", 7421, {{"manufacturer", ""}, {"serialNumber", ""}});
        addIpv4("lab-pc.local.", "192.168.1.30");
        addIpv4("lab-pc.local.", "10.0.0.30");

        addService(ServiceB, "acme_sn9.local.", 7421, {{"manufacturer", "Acme"}, {"serialNumber", "SN9"}});
        addSenderIpv4(ServiceB, "acme_sn9.local.", "192.168.1.40");
        addSenderIpv4(ServiceB, "acme_sn9.local.", "192.168.1.40");
        addSenderIpv4(ServiceB, "acme_sn9.local.", "192.168.1.40");

        addService("_other._tcp.local.", "other.local.", 1, {});
        addIpv4("other.local.", "192.168.1.50");

        addService(ServiceA, "ghost.local.", 1, {{"manufacturer", "Acme"}, {"serialNumber", "SN0"}});
    }
};

using EntryKey = std::tuple<std::string, std::set<std::string>, std::set<std::string>, uint32_t, std::string>;

inline EntryKey entryKey(const daq::discovery::MdnsDiscoveredDevice& entry)
{
    return {entry.serviceInstance,
            {entry.ipv4Addresses.begin(), entry.ipv4Addresses.end()},
            {entry.ipv6Addresses.begin(), entry.ipv6Addresses.end()},
            entry.servicePort,
            entry.canonicalName};
}

inline std::multiset<EntryKey> entryKeys(const std::vector<daq::discovery::MdnsDiscoveredDevice>& entries)
{
    std::multiset<EntryKey> keys;
    for (const auto& entry : entries)
        keys.insert(entryKey(entry));
    return keys;
}
