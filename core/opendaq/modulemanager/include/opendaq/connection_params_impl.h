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
#include <coretypes/impl.h>
#include <opendaq/connection_params.h>
#include <opendaq/connection_params_builder.h>
#include <coreobjects/property_object_ptr.h>
#include <opendaq/transport_option_ptr.h>
#include <opendaq/login_parameters_ptr.h>
#include <opendaq/component_type_ptr.h>

BEGIN_NAMESPACE_OPENDAQ

class ConnectionParamsImpl : public ImplementationOf<IConnectionParams>
{
public:
    explicit ConnectionParamsImpl(IConnectionParamsBuilder* builder);

    ErrCode INTERFACE_FUNC getComponentType(IComponentType** componentType) override;
    ErrCode INTERFACE_FUNC getConnectionString(IString** connectionString) override;
    ErrCode INTERFACE_FUNC getConfig(IPropertyObject** config) override;
    ErrCode INTERFACE_FUNC getTransportOption(ITransportOption** transportOption) override;
    ErrCode INTERFACE_FUNC getLoginParameters(ILoginParameters** loginParameters) override;
    ErrCode INTERFACE_FUNC getPortExplicit(Bool* portExplicit) override;

private:
    ComponentTypePtr componentType;
    StringPtr connectionString;
    PropertyObjectPtr config;
    TransportOptionPtr transportOption;
    LoginParametersPtr loginParameters;
    Bool portExplicit;
};

END_NAMESPACE_OPENDAQ
