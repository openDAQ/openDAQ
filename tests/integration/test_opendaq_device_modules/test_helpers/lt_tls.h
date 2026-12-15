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

// Helpers for connecting the LT streaming modules over the wss transport option (TLS)
// The channel is absent from a build with OPENDAQ_ENABLE_WEBSOCKET_STREAMING_WITH_TLS off, and from
// the legacy LT streaming modules, which have no TLS support at all
#ifdef OPENDAQ_ENABLE_WEBSOCKET_STREAMING_WITH_TLS

#include <opendaq/opendaq.h>

BEGIN_NAMESPACE_OPENDAQ

namespace test_helpers::lt_tls
{
    inline constexpr const char* ProtocolId = "OpenDAQLTStreaming";
    inline constexpr const char* WssOption = "wss";
    inline constexpr uint16_t TlsPort = 7415;

    inline constexpr const char* ServerCert = "secrets/server.crt";
    inline constexpr const char* ServerKey = "secrets/server.key";

    [[maybe_unused]]
    inline PropertyObjectPtr secureServerConfig(const InstancePtr& serverInstance)
    {
        auto config = serverInstance.getAvailableServerTypes().get(ProtocolId).createDefaultConfig();
        config.setPropertyValue("EnableTlsTransport", true);
        config.setPropertyValue("TlsCertificatePath", ServerCert);
        config.setPropertyValue("TlsPrivateKeyPath", ServerKey);
        return config;
    }

    [[maybe_unused]]
    inline PropertyObjectPtr secureDeviceConfig(const InstancePtr& clientInstance, uint16_t port = TlsPort)
    {
        auto config = clientInstance.getAvailableDeviceTypes().get(ProtocolId).createDefaultConfig();
        config.setPropertyValue("TransportOption", WssOption);
        config.setPropertyValue("Port", port);
        return config;
    }

    // The streaming section keeps its default port, so it connects at the port of the announced wss option
    [[maybe_unused]]
    inline void applySecureClientConfig(const PropertyObjectPtr& addDeviceConfig, uint16_t port = TlsPort)
    {
        const std::string devicePrefix = std::string("Device.") + ProtocolId + ".";
        addDeviceConfig.setPropertyValue(devicePrefix + "TransportOption", WssOption);
        addDeviceConfig.setPropertyValue(devicePrefix + "Port", port);
        addDeviceConfig.setPropertyValue(std::string("Streaming.") + ProtocolId + ".TransportOption", WssOption);
    }
}

END_NAMESPACE_OPENDAQ

#endif
