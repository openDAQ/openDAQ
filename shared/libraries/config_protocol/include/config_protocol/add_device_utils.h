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
#include <coreobjects/property_object_ptr.h>
#include <coretypes/dictobject_factory.h>

namespace daq::config_protocol::add_device_utils
{

/*!
 * @brief Gets the supplied credentials of an add device config - they are never serialized, so they are sent next to it.
 * @param config The add device config. A config of another kind has none.
 * @returns The non-empty credentials, the device's under "Device" and the selected Streaming type's under "Streaming";
 * null if there are none.
 */
DictPtr<IString, IBaseObject> getSuppliedCredentials(const PropertyObjectPtr& config);

/*!
 * @brief Supplies the credentials obtained by `getSuppliedCredentials` to an add device config.
 * @param config The add device config.
 * @param credentials The credentials; null supplies none.
 * @throws NotSupportedException when a credential has a value in a `FilePath` field - from a remote client, it would
 * name a file of the server.
 */
void setSuppliedCredentials(const PropertyObjectPtr& config, const DictPtr<IString, IBaseObject>& credentials);

/*!
 * @brief Marks the add device config of an add a remote client made, so the credential provider is asked for its
 * credentials only when it supports a remote add.
 * @param config The add device config. A config of another kind is left as it is.
 */
void markRemoteAdd(const PropertyObjectPtr& config);

}
