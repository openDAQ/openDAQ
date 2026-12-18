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

// Helpers for connecting the LT streaming modules over the TLS channel, the "wss" transport option of the LT protocol
// The channel is absent from a build with OPENDAQ_ENABLE_WEBSOCKET_STREAMING_WITH_TLS off, and from
// the legacy LT streaming modules, which have no TLS support at all
#ifdef OPENDAQ_ENABLE_WEBSOCKET_STREAMING_WITH_TLS

#include <opendaq/opendaq.h>

BEGIN_NAMESPACE_OPENDAQ

namespace test_helpers::lt_tls
{
    // the server, device and streaming types share the protocol ID
    inline constexpr const char* ProtocolId = "OpenDAQLTStreaming";

    inline constexpr const char* WssOption = "wss";

    inline constexpr Int PlainPort = 7414;
    inline constexpr Int TlsPort = 7415;

    inline constexpr const char* ServerCert = "secrets/server.crt";
    inline constexpr const char* ServerKey = "secrets/server.key";

    /// @brief server configuration with the TLS listener on, next to the plaintext one
    [[maybe_unused]]
    inline PropertyObjectPtr secureServerConfig(const InstancePtr& serverInstance)
    {
        auto config = serverInstance.getAvailableServerTypes().get(ProtocolId).createDefaultConfig();
        config.setPropertyValue("EnableTlsTransport", true);
        config.setPropertyValue("TlsCertificatePath", ServerCert);
        config.setPropertyValue("TlsPrivateKeyPath", ServerKey);
        return config;
    }

    /// @brief add-device config of the LT device at a daq.lt:// connection string, over the TLS option at the given port
    /// The LT client takes the transport option from the transport config: its type config has no TransportOption.
    /// The port is set as well, as a selected option connects at its own default port otherwise.
    [[maybe_unused]]
    inline AddDeviceConfigPtr secureDeviceConfig(const InstancePtr& clientInstance, const StringPtr& connectionString, Int port = TlsPort)
    {
        auto config = clientInstance.createAddDeviceConfig(DeviceInfo(connectionString));
        config.getTransportConfig().setTransportOption(WssOption);
        config.getTransportConfig().setPort(port);
        return config;
    }

    // Selects the TLS option in an add-device config:
    // - of a direct daq.lt:// connection, at the given port;
    // - of the LT streaming of a device behind a config channel (daq.nd:// / daq.opcua://). Its port follows the
    //   option the server capability announces.
    [[maybe_unused]]
    inline void applySecureClientConfig(const AddDeviceConfigPtr& config, Int devicePort = TlsPort)
    {
        if (config.getDeviceType().getId() == ProtocolId)
        {
            config.getTransportConfig().setTransportOption(WssOption);
            config.getTransportConfig().setPort(devicePort);
            return;
        }

        const AddStreamingConfigPtr streamingConfig = config.getStreamingOptions().getAvailableStreamingConfigs().get(ProtocolId);
        streamingConfig.getTransportConfig().setTransportOption(WssOption);
    }
}

END_NAMESPACE_OPENDAQ

#endif
