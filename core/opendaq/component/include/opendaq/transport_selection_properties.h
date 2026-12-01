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

BEGIN_NAMESPACE_OPENDAQ

/*!
 * @ingroup opendaq_transport_option
 * @brief The device or streaming type config property that holds the id of the transport option to connect over.
 *
 * A String property. A module whose type lists transport options declares it in the type's default config, with the id
 * of the default option as its default value. The add fails with OPENDAQ_ERR_NOTFOUND when it holds the id of an option
 * that is not available.
 */
inline constexpr const char* TransportOptionConfigProperty = "TransportOption";

/*!
 * @ingroup opendaq_transport_option
 * @brief The device or streaming type config property with the port to connect to.
 *
 * An Int property. A module whose type lists transport options declares it next to TransportOptionConfigProperty, with
 * the port of the default option as its default value. Its minimum and maximum value limit the port.
 *
 * The module gets the property set to the port to connect at, chosen as IAddDeviceConfig and IAddStreamingConfig
 * describe. The connection string the module gets can name another port: the module connects at the port of this
 * property.
 */
inline constexpr const char* PortConfigProperty = "Port";

END_NAMESPACE_OPENDAQ
