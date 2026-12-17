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
#include <opendaq/component_type.h>

BEGIN_NAMESPACE_OPENDAQ

struct IDeviceType;

/*#
 * [interfaceSmartPtr(IComponentType, GenericComponentTypePtr, "<opendaq/component_type_ptr.h>")]
 * [interfaceLibrary(IComponentType, "opendaq")]
 * [interfaceLibrary(IDeviceType, "opendaq")]
 * [interfaceSmartPtr(IDeviceType, DeviceTypePtr, "<opendaq/device_type_ptr.h>")]
 */

/*!
 * @ingroup opendaq_streamings
 * @addtogroup opendaq_streaming_type Streaming type
 * @{
 */

/*!
 * @brief Provides information on what streaming type can be created by a given module. Can be used
 * to obtain the default configuration used when either adding/creating a new device, or establishing
 * a new streaming connection.
 */
DECLARE_OPENDAQ_INTERFACE(IStreamingType, IComponentType)
{
    /*
     * @brief Gets the prefix found in connection strings used to establish a streaming connection of
     * this type.
     * @param[out] prefix The connection string prefix.
     *
     * The prefix is always found at the start of the connection string, before the "://" delimiter.
     */
    virtual ErrCode INTERFACE_FUNC getConnectionStringPrefix(IString** prefix) = 0;

    /*!
     * @brief Gets the device type whose default config and authentication methods this streaming type uses.
     * @param[out] deviceType The linked device type, or null when there is none.
     *
     * A streaming type is linked when it connects to the same endpoint, with the same parameters, as devices of that type.
     */
    virtual ErrCode INTERFACE_FUNC getLinkedDeviceType(IDeviceType** deviceType) = 0;
};
/*!@}*/

/*!
 * @ingroup opendaq_streaming_type
 * @addtogroup opendaq_streaming_type_factories Factories
 * @{
 */

/*!
 * @brief Creates a Streaming type object, with the id, name, description and optional defaultConfig.
 * @param id The unique type ID of the Streaming.
 * @param name The name of the Streaming. Eg. OpenDAQNativeStreaming.
 * @param description A short description of the Streaming and its behaviour.
 * @param prefix The prefix of the connection string used to add this streaming connection to a device.
 * @param defaultConfig The default config. `createDefaultConfig` returns a clone of it.
 *
 * The created streaming type supports no authentication methods and is not linked to any device type.
 */
OPENDAQ_DECLARE_CLASS_FACTORY(
    LIBRARY_FACTORY, StreamingType,
    IString*, id,
    IString*, name,
    IString*, description,
    IString*, prefix,
    IPropertyObject*, defaultConfig
)

/*!
 * @brief Creates a Streaming type object, with the id, name, description, prefix, defaultConfig and
 * the supported authentication methods.
 * @param id The unique type ID of the Streaming.
 * @param name The name of the Streaming. Eg. OpenDAQNativeStreaming.
 * @param description A short description of the Streaming and its behaviour.
 * @param prefix The prefix of the connection string used to add this streaming connection to a device.
 * @param defaultConfig The default config. `createDefaultConfig` returns a clone of it.
 * @param supportedAuthenticationMethods The authentication methods of the streaming type, keyed by ID. The first one is selected
 * by default.
 *
 * A linked device type can be set only through the streaming type builder (`setLinkedDeviceType`).
 */
OPENDAQ_DECLARE_CLASS_FACTORY_WITH_INTERFACE(
    LIBRARY_FACTORY, StreamingTypeWithAuthenticationMethods, IStreamingType,
    IString*, id,
    IString*, name,
    IString*, description,
    IString*, prefix,
    IPropertyObject*, defaultConfig,
    IDict*, supportedAuthenticationMethods
)

/*!@}*/

END_NAMESPACE_OPENDAQ
