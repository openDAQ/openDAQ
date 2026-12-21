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
#include <opendaq/connection_params_builder_ptr.h>
#include <opendaq/connection_params_ptr.h>

BEGIN_NAMESPACE_OPENDAQ

/*!
 * @ingroup opendaq_modules
 * @addtogroup opendaq_connection_params Connection parameters
 * @{
 */

/*!
 * @brief Creates a connection parameters builder with no values set.
 */
inline ConnectionParamsBuilderPtr ConnectionParamsBuilder()
{
    ConnectionParamsBuilderPtr obj(ConnectionParamsBuilder_Create());
    return obj;
}

/*!
 * @brief Creates connection parameters from the values of a builder.
 * @param builder The connection parameters builder
 */
inline ConnectionParamsPtr ConnectionParamsFromBuilder(const ConnectionParamsBuilderPtr& builder)
{
    ConnectionParamsPtr obj(ConnectionParamsFromBuilder_Create(builder));
    return obj;
}

/*!@}*/

END_NAMESPACE_OPENDAQ
