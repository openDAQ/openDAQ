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
#include <opendaq/transport_option_ptr.h>
#include <opendaq/transport_option_builder_ptr.h>
#include <coretypes/integer_factory.h>

BEGIN_NAMESPACE_OPENDAQ

/*!
 * @ingroup opendaq_transport_option
 * @addtogroup opendaq_transport_option_factories Factories
 * @{
 */

/*!
 * @brief Creates a transport option builder with the default values of the fields other than the id.
 * @param id The id of the option, unique within a component type (e.g. "plain", "tls"). Must not be empty.
 */
inline TransportOptionBuilderPtr TransportOptionBuilder(const StringPtr& id)
{
    TransportOptionBuilderPtr obj(TransportOptionBuilder_Create(id));
    return obj;
}

/*!
 * @brief Creates a transport option builder with the values of an existing option, e.g. to build the same option
 * with another port.
 * @param transportOption The option whose values the builder takes.
 */
inline TransportOptionBuilderPtr TransportOptionBuilderCopy(const TransportOptionPtr& transportOption)
{
    TransportOptionBuilderPtr obj(TransportOptionBuilderFromExisting_Create(transportOption));
    return obj;
}

/*!@}*/

END_NAMESPACE_OPENDAQ
