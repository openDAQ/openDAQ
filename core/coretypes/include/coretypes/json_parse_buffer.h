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

#include <coretypes/common.h>

#include <cstring>
#include <memory>
#include <new>

BEGIN_NAMESPACE_OPENDAQ

// A copy of the JSON text for ParseInsitu, null when out of memory. RapidJSON reads 16 bytes at a time and so past the end
// of the text (https://github.com/Tencent/rapidjson/issues/1723)
inline std::unique_ptr<char[]> createJsonParseBuffer(ConstCharPtr json, SizeT length)
{
    constexpr SizeT padding = 16;
    std::unique_ptr<char[]> buffer(new (std::nothrow) char[length + padding]);
    if (buffer)
    {
        std::memcpy(buffer.get(), json, length);
        std::memset(buffer.get() + length, 0, padding);
    }
    return buffer;
}

END_NAMESPACE_OPENDAQ
