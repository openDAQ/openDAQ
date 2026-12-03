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

#if NATIVE_STREAMING_ENABLE_TLS

#include <native_streaming_protocol/native_streaming_constants.h>
#include <opendaq/opendaq.h>

#include <string>

BEGIN_NAMESPACE_OPENDAQ

namespace test_helpers::native_tls
{
    using namespace daq::opendaq_native_streaming_protocol;

    inline constexpr const char* ServerTypeId = CONST_NATIVE_SERVER_TYPE_ID;

    // the pseudo-device and the streaming share their protocol id
    inline constexpr const char* PlainStreamingId = CONST_NATIVE_STREAMING_ID;
    inline constexpr const char* PlainConfigId = CONST_NATIVE_CONFIG_ID;

    inline constexpr const char* WsOption = CONST_NATIVE_TRANSPORT_WS;
    inline constexpr const char* WssOption = CONST_NATIVE_TRANSPORT_WSS;

    inline constexpr uint16_t PlainPort = DEFAULT_PORT;
    inline constexpr uint16_t TlsPort = DEFAULT_TLS_PORT;

    // kept apart from the LT fixtures: the file names coincide, the authorities do not
    inline constexpr const char* CaCert = "native_secrets/ca.crt";
    inline constexpr const char* OtherCaCert = "native_secrets/other-ca.crt";
    inline constexpr const char* OtherCaKey = "native_secrets/other-ca.key";
    inline constexpr const char* ServerCert = "native_secrets/server.crt";
    inline constexpr const char* ServerKey = "native_secrets/server.key";

    /// @brief server configuration with the TLS listener on
    /// @param plainPortEnabled keeps the plaintext listener alongside; false serves TLS only
    [[maybe_unused]]
    inline PropertyObjectPtr secureServerConfig(const InstancePtr& serverInstance, bool plainPortEnabled = true)
    {
        auto config = serverInstance.getAvailableServerTypes().get(ServerTypeId).createDefaultConfig();
        config.setPropertyValue("EnablePort", plainPortEnabled);
        config.setPropertyValue("EnableTlsPort", True);
        config.setPropertyValue("CertificateFilePath", ServerCert);
        config.setPropertyValue("KeyFilePath", ServerKey);
#ifndef NATIVE_STREAMING_TLS_WITHOUT_SIGN
        config.setPropertyValue("EnableMutualTls", False);
#endif
        return config;
    }

    /// @brief selects the TLS option at the given port in the config of a native client type
    [[maybe_unused]]
    inline PropertyObjectPtr selectTls(const PropertyObjectPtr& config, uint16_t port = TlsPort)
    {
        config.setPropertyValue("TransportOption", WssOption);
        config.setPropertyValue("Port", port);
#ifndef NATIVE_STREAMING_TLS_WITHOUT_SIGN
        config.setPropertyValue("CaCertificateFilePath", CaCert);
#endif
        return config;
    }

    [[maybe_unused]]
    inline std::string connectionString(const char* prefix, uint16_t port)
    {
        return std::string(prefix) + "://127.0.0.1:" + std::to_string(port) + "/";
    }
}

END_NAMESPACE_OPENDAQ

#endif
