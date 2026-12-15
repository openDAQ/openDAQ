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

#include <native_streaming_protocol/native_streaming_protocol.h>

#include <cstdint>

BEGIN_NAMESPACE_OPENDAQ_NATIVE_STREAMING_PROTOCOL

static constexpr const char* CONST_NATIVE_STREAMING_PREFIX = "daq.ns";
static constexpr const char* CONST_NATIVE_CONFIG_PREFIX = "daq.nd";

static constexpr const char* CONST_NATIVE_STREAMING_ID = "OpenDAQNativeStreaming";
static constexpr const char* CONST_NATIVE_CONFIG_ID = "OpenDAQNativeConfiguration";

static constexpr const char* CONST_NATIVE_SERVER_TYPE_ID = "OpenDAQNativeStreaming";

// Transport option ids
static constexpr const char* CONST_NATIVE_TRANSPORT_WS = "ws";
static constexpr const char* CONST_NATIVE_TRANSPORT_WSS = "wss";

// Deprecated: announced for older clients at the ws port while the plain channel is on; read only from servers without ns-ws
static constexpr const char* CONST_NATIVE_SERVICE_NAME = "_opendaq-streaming-native._tcp.local.";
static constexpr const char* CONST_NATIVE_WS_SERVICE_NAME = "_opendaq-ns-ws._tcp.local.";
static constexpr const char* CONST_NATIVE_WSS_SERVICE_NAME = "_opendaq-ns-wss._tcp.local.";
static constexpr const char* CONST_NATIVE_SERVICE_CAPABILITY = "OPENDAQ_NS";

static constexpr const char* PROPERTY_ENABLE_PLAIN_TRANSPORT_SERVER = "EnablePlainTransport";
static constexpr const char* PROPERTY_PORT_SERVER = "NativeStreamingPort";
static constexpr const char* PROPERTY_ENABLE_TLS_TRANSPORT_SERVER = "EnableTlsTransport";
static constexpr const char* PROPERTY_TLS_PORT_SERVER = "NativeStreamingTlsPort";
static constexpr const char* PROPERTY_TLS_CERTIFICATE_PATH_SERVER = "TlsCertificatePath";
static constexpr const char* PROPERTY_TLS_PRIVATE_KEY_PATH_SERVER = "TlsPrivateKeyPath";
static constexpr const char* PROPERTY_PATH_SERVER = "Path";

static constexpr bool DEFAULT_ENABLE_PLAIN_TRANSPORT = true;
static constexpr bool DEFAULT_ENABLE_TLS_TRANSPORT = false;
static constexpr uint16_t DEFAULT_PORT = 7420;
static constexpr uint16_t DEFAULT_TLS_PORT = 7422;
static constexpr const char* DEFAULT_TLS_CERTIFICATE_PATH = "";
static constexpr const char* DEFAULT_TLS_PRIVATE_KEY_PATH = "";

END_NAMESPACE_OPENDAQ_NATIVE_STREAMING_PROTOCOL
