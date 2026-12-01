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

#include <functional>
#include <stdexcept>
#include <string>
#include <coretypes/string_ptr.h>
#include <coretypes/dictobject_factory.h>
#include <coretypes/baseobject_factory.h>
#include <coretypes/json_serializer_factory.h>
#include <coreobjects/user_ptr.h>
#include <opendaq/client_type.h>
#include <set>

namespace daq::config_protocol
{

using SignalNumericIdType = uint32_t;
using ParamsDictPtr = DictPtr<IString, IBaseObject>;

inline auto ParamsDict() -> decltype(Dict<IString, IBaseObject>())
{
    return Dict<IString, IBaseObject>();
}

inline auto ParamsDict(std::initializer_list<std::pair<const StringPtr, ObjectPtr<IBaseObject>>> init) -> decltype(Dict<IString, IBaseObject>(init))
{
    return Dict<IString, IBaseObject>(init);
}

enum PacketType: uint8_t
{
    GetProtocolInfo = 0x80,
    UpgradeProtocol = 0x81,
    Rpc = 0x82,
    ServerNotification = 0x83,
    InvalidRequest = 0x84,
    NoReplyRpc = 0x85,
    ConnectionRejected = 0x86
};

#pragma pack(push, 1)
struct PacketHeader
{
    uint8_t headerSize;
    PacketType type;
    char unused[2];
    uint32_t payloadSize;
    uint64_t id;
};
#pragma pack(pop)
static_assert(sizeof(PacketHeader) == 16);

using DeleterCallback = std::function<void(void*)>;

class PacketBuffer
{
    static constexpr size_t MAX_PACKET_BUFFER_SIZE = 0x0FFFFFFF; // limitation of transport layer
public:
    PacketBuffer();
    PacketBuffer(const PacketBuffer&) = delete;
    PacketBuffer(PacketBuffer&& packetBuffer) noexcept;

    // create a packet that copies payload
    PacketBuffer(PacketType packetType, uint64_t id, const void* payload, size_t payloadSize);
    // create a packet that either copies packet or just takes a pointer
    PacketBuffer(void* mem, bool copy);
    // create a packet that takes ownership of memory, no copy
    PacketBuffer(void* mem, DeleterCallback deleterCallback);

    void operator=(PacketBuffer&& other);
    void operator=(const PacketBuffer& other) = delete;

    ~PacketBuffer();

    void reset();

    static PacketHeader* allocateHeaderAndPayload(size_t payloadSize);
    static void deallocateMem(void* mem);

    void* getBuffer() const;
    size_t getLength() const;

    void* detach();

    void setPacketType(PacketType packetType);
    PacketType getPacketType() const;

    void setId(uint64_t id);
    uint64_t getId() const;

    void setPayloadSize(size_t payloadSize);
    size_t getPayloadSize() const;

    void* getPayload() const;

    static PacketBuffer createGetProtocolInfoRequest(uint64_t id);
    void parseProtocolInfoRequest() const;

    static PacketBuffer createGetProtocolInfoReply(uint64_t id, uint16_t currentVersion, const std::set<uint16_t>& supportedVersions);
    void parseProtocolInfoReply(uint16_t& currentVersion, std::set<uint16_t>& supportedVersions) const;

    static PacketBuffer createUpgradeProtocolRequest(uint64_t id, uint16_t version);
    void parseProtocolUpgradeRequest(uint16_t& version) const;

    static PacketBuffer createUpgradeProtocolReply(uint64_t id, bool success);
    void parseProtocolUpgradeReply(bool& success) const;

    static PacketBuffer createRpcRequestOrReply(uint64_t id, const char* json, size_t jsonSize);
    StringPtr parseRpcRequestOrReply() const;

    static PacketBuffer createServerNotification(const char* json, size_t jsonSize);
    StringPtr parseServerNotification() const;

    static PacketBuffer createInvalidRequestReply(uint64_t id);
    void parseInvalidRequestReply() const;

    static PacketBuffer createNoReplyRpcRequest(const char* json, size_t jsonSize);
    StringPtr parseNoReplyRpcRequest() const;

    static PacketBuffer createConnectionRejectedReply(uint64_t id, const char* json, size_t jsonSize);
    StringPtr parseConnectionRejectedReply() const;

private:
    PacketHeader* buffer;
    bool captured;
    DeleterCallback deleterCallback;
};

class ConfigProtocolException : public std::runtime_error
{
public:
    ConfigProtocolException(const std::string& msg);
};

inline auto format_as(PacketType type)
{
    switch (type)
    {
        case GetProtocolInfo:
            return "GetProtocolInfo";
        case UpgradeProtocol:
            return "UpgradeProtocol";
        case Rpc:
            return "Rpc";
        case ServerNotification:
            return "ServerNotification";
        case InvalidRequest:
            return "InvalidRequest";
        case NoReplyRpc:
            return "NoReplyRpc";
        case ConnectionRejected:
            return "ConnectionRejected";
    }
    return "Unknown type";
}

class RpcContext
{
public:
    uint16_t protocolVersion = 0;
    UserPtr user;
    ClientType connectionType = ClientType::Control;
};

inline constexpr uint16_t GetLatestConfigProtocolVersion()
{
    return 27;
}

inline std::set<uint16_t> GetSupportedConfigProtocolVersions()
{
    const std::set<uint16_t> supportedVersions = []() -> std::set<uint16_t>
    {
        std::set<uint16_t> versions;
        for (uint16_t i = 0; i <= GetLatestConfigProtocolVersion(); ++i)
            versions.insert(i);
        return versions;
    }();
    return supportedVersions;
}

inline Int GetConfigProtocolSerializerVersion(uint16_t protocolVersion)
{
    if (protocolVersion < 10)
        return 1;
    if (protocolVersion < 11)
        return 2;
    // AEC_mix: version 4 also carries the add device config form of #1407, which clients below protocol 27 cannot read
    if (protocolVersion < 27)
        return 3;
    return 4;
}

inline SerializerPtr CreateConfigProtocolSerializer(uint16_t protocolVersion)
{
    return JsonSerializerWithVersion(GetConfigProtocolSerializerVersion(protocolVersion));
}

}
