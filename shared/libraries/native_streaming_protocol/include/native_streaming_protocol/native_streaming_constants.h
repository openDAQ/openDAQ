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

BEGIN_NAMESPACE_OPENDAQ_NATIVE_STREAMING_PROTOCOL

static constexpr const char* CONST_NATIVE_TRANSPORT_WS = "ws";
static constexpr const char* CONST_NATIVE_TRANSPORT_WSS = "wss";

static constexpr const char* CONST_NATIVE_SERVICE_NAME = "_opendaq-streaming-native._tcp.local.";
static constexpr const char* CONST_NATIVE_WS_SERVICE_NAME = "_opendaq-ns-ws._tcp.local.";
static constexpr const char* CONST_NATIVE_WSS_SERVICE_NAME = "_opendaq-ns-wss._tcp.local.";
static constexpr const char* CONST_NATIVE_SERVICE_CAPABILITY = "OPENDAQ_NS";

static constexpr uint16_t DEFAULT_PORT = 7420;

END_NAMESPACE_OPENDAQ_NATIVE_STREAMING_PROTOCOL
