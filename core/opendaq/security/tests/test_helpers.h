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
#include <gtest/gtest.h>
#include <coretypes/coretypes.h>
#include <coreobjects/property_object_internal_ptr.h>

namespace test_helpers
{
    using namespace daq;

    // How a tested object is obtained: created by its factory, cloned from a created one, or deserialized from a created one
    enum class ObjectOrigin
    {
        Created,
        Cloned,
        Deserialized
    };

    inline std::string objectOriginName(const testing::TestParamInfo<ObjectOrigin>& info)
    {
        switch (info.param)
        {
            case ObjectOrigin::Created:
                return "Created";
            case ObjectOrigin::Cloned:
                return "Cloned";
            case ObjectOrigin::Deserialized:
                return "Deserialized";
        }
        return "Unknown";
    }

    template <typename TPtr>
    TPtr obtainObject(ObjectOrigin origin, const TPtr& created)
    {
        switch (origin)
        {
            case ObjectOrigin::Created:
                return created;
            case ObjectOrigin::Cloned:
                return created.template asPtr<IPropertyObjectInternal>().clone();
            case ObjectOrigin::Deserialized:
            {
                const SerializerPtr serializer = JsonSerializer();
                created.serialize(serializer);
                return JsonDeserializer().deserialize(serializer.getOutput(), nullptr, nullptr);
            }
        }
        return nullptr;
    }
}
