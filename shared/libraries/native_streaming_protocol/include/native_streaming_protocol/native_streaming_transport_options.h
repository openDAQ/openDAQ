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

#include <native_streaming_protocol/native_streaming_constants.h>
#include <opendaq/transport_option_factory.h>
#include <coretypes/dictobject_factory.h>

BEGIN_NAMESPACE_OPENDAQ_NATIVE_STREAMING_PROTOCOL

inline TransportOptionPtr NativeTransportOption(const StringPtr& id, Int port)
{
    if (id == CONST_NATIVE_TRANSPORT_WSS)
        return TransportOptionBuilder(id).setPort(port).setSecurityMode(SecurityMode::Encrypted).build();

    return TransportOptionBuilder(id).setPort(port).build();
}

// The order is the priority: the first option is the default one
inline DictPtr<IString, ITransportOption> DefaultNativeTransportOptions()
{
    auto options = Dict<IString, ITransportOption>();
    options.set(CONST_NATIVE_TRANSPORT_WS, NativeTransportOption(CONST_NATIVE_TRANSPORT_WS, DEFAULT_PORT));
    // MOCK: no TLS channel yet, so wss is at the ws port; use DEFAULT_TLS_PORT once there is one
    options.set(CONST_NATIVE_TRANSPORT_WSS, NativeTransportOption(CONST_NATIVE_TRANSPORT_WSS, DEFAULT_PORT));
    return options;
}

END_NAMESPACE_OPENDAQ_NATIVE_STREAMING_PROTOCOL
