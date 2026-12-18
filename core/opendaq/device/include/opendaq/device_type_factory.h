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
#include <opendaq/device_type_ptr.h>
#include <coretypes/function_ptr.h>
#include <coretypes/struct_type_factory.h>
#include <coretypes/simple_type_factory.h>
#include <coreobjects/property_object_factory.h>
#include <opendaq/component_type_builder_factory.h>
#include <opendaq/authentication_method_factory.h>
#include <coretypes/dictobject_factory.h>

BEGIN_NAMESPACE_OPENDAQ

/*!
 * @ingroup opendaq_device_type
 * @addtogroup opendaq_device_type_factories Factories
 * @{
 */

/*!
 * @brief Creates a DeviceTypePtr pointer, with the id, name, description and optional defaultConfig.
 * @param id The unique type ID of the device.
 * @param name The name of the device type.
 * @param description A short description of the device type.
 * @param prefix The prefix of the connection string used when adding the device (the part before  the "://" delimiter in the connection string)
 * @param defaultConfig The property object, to be cloned and returned, each time user creates default
 * configuration object. This way each instance of the device has its own configuration object.
 *
 * The created device type supports no authentication methods.
 */
inline DeviceTypePtr DeviceType(const StringPtr& id,
                                const StringPtr& name,
                                const StringPtr& description,
                                const StringPtr& prefix,
                                const PropertyObjectPtr& defaultConfig = PropertyObject())
{
    DeviceTypePtr obj(DeviceType_Create(id, name, description, defaultConfig, prefix));
    return obj;
}

/*!
 * @brief Creates a DeviceTypePtr pointer, with the id, name, description, prefix, defaultConfig and
 * the supported authentication methods.
 * @param id The unique type ID of the device.
 * @param name The name of the device type.
 * @param description A short description of the device type.
 * @param prefix The prefix of the connection string used when adding the device (the part before  the "://" delimiter in the connection string)
 * @param supportedAuthenticationMethods The authentication methods this device type supports authenticating
 * with, keyed by their own id. The first entry, in dict iteration order, is the one a built `IAuthenticationConfig` starts out selected on.
 * An empty dict means the device type supports none at all - the openDAQ core treats it as not supporting authentication.
 * @param defaultConfig The property object, to be cloned and returned, each time user creates default
 * configuration object. This way each instance of the device has its own configuration object.
 */
inline DeviceTypePtr DeviceTypeWithAuthenticationMethods(const StringPtr& id,
                                                         const StringPtr& name,
                                                         const StringPtr& description,
                                                         const StringPtr& prefix,
                                                         const DictPtr<IString, IAuthenticationMethod>& supportedAuthenticationMethods,
                                                         const PropertyObjectPtr& defaultConfig = PropertyObject())
{
    auto builder = DeviceTypeBuilder()
                       .setId(id)
                       .setName(name)
                       .setDescription(description)
                       .setConnectionStringPrefix(prefix)
                       .setDefaultConfig(defaultConfig);
    for (const auto& [_, method] : supportedAuthenticationMethods)
        builder.addAuthenticationMethod(method);

    return builder.build();
}

/*!
 * @brief Creates the Struct type object that defines the Device type struct.
 */
inline StructTypePtr DeviceTypeStructType()
{
    return StructType("DeviceType",
                      List<IString>("Id", "Name", "Description", "Prefix"),
                      List<IBaseObject>("", "", "", ""),
                      List<IType>(SimpleType(ctString),
                                 SimpleType(ctString),
                                 SimpleType(ctString),
                                 SimpleType(ctString)));
}

/*!@}*/

END_NAMESPACE_OPENDAQ
