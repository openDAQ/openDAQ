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
#include <coretypes/intfs.h>
#include <opendaq/module.h>
#include <opendaq/context_ptr.h>
#include <opendaq/module_manager_ptr.h>

class MockServerModuleImpl : public daq::ImplementationOf<daq::IModule>
{
public:
    MockServerModuleImpl(daq::ContextPtr ctx, daq::IModuleManager* mng);

    daq::ErrCode INTERFACE_FUNC getModuleInfo(daq::IModuleInfo** info) override;

    daq::ErrCode INTERFACE_FUNC getAvailableDevices(daq::IList** availableDevices) override;
    daq::ErrCode INTERFACE_FUNC getAvailableDeviceTypes(daq::IDict** deviceTypes) override;
    daq::ErrCode INTERFACE_FUNC createDevice(daq::IDevice** device, daq::IString* connectionString, daq::IComponent* parentGlobalId, daq::IPropertyObject* config) override;
    daq::ErrCode INTERFACE_FUNC createAuthenticatedDevice(daq::IDevice** device,
                                                          daq::IString* connectionString,
                                                          daq::IComponent* parentGlobalId,
                                                          daq::IPropertyObject* config,
                                                          daq::ILoginParameters* loginParameters) override;
    daq::ErrCode INTERFACE_FUNC getCanonicalConnectionString(daq::IString* connectionString, daq::IString** canonicalConnectionString) override;

    daq::ErrCode INTERFACE_FUNC getAvailableFunctionBlockTypes(daq::IDict** functionBlockTypes) override;
    daq::ErrCode INTERFACE_FUNC createFunctionBlock(daq::IFunctionBlock** functionBlock, daq::IString* id, daq::IComponent* parent, daq::IString* localId, daq::IPropertyObject* config) override;

    daq::ErrCode INTERFACE_FUNC getAvailableServerTypes(daq::IDict** serverTypes) override;
    daq::ErrCode INTERFACE_FUNC createServer(daq::IServer** server, daq::IString* serverType, daq::IDevice* rootDevice, daq::IPropertyObject* config) override;

    daq::ErrCode INTERFACE_FUNC createStreaming(daq::IStreaming** streaming, daq::IString* connectionString, daq::IPropertyObject* config) override;
    daq::ErrCode INTERFACE_FUNC createAuthenticatedStreaming(daq::IStreaming** streaming,
                                                             daq::IString* connectionString,
                                                             daq::IPropertyObject* config,
                                                             daq::ILoginParameters* loginParameters) override;
    daq::ErrCode INTERFACE_FUNC createDevice2(daq::IDevice** device, daq::IComponent* parent, daq::IConnectionParams* params) override;
    daq::ErrCode INTERFACE_FUNC createStreaming2(daq::IStreaming** streaming, daq::IConnectionParams* params) override;
    daq::ErrCode INTERFACE_FUNC getAvailableStreamingTypes(daq::IDict** streamingTypes) override;

    daq::ErrCode INTERFACE_FUNC completeServerCapability(daq::Bool* succeeded, daq::IServerCapability* source, daq::IServerCapabilityConfig* target) override;

    daq::ErrCode INTERFACE_FUNC loadLicense(daq::Bool* succeeded, daq::IDict* licenseConfig) override;
    daq::ErrCode INTERFACE_FUNC getLicenseConfig(daq::IDict** licenseConfig) override;
    daq::ErrCode INTERFACE_FUNC licenseLoaded(daq::Bool* loaded) override;

private:
    daq::ContextPtr ctx;
    daq::WeakRefPtr<daq::IModuleManager> manager;
};

OPENDAQ_DECLARE_CLASS_FACTORY_WITH_INTERFACE(
    INTERNAL_FACTORY, MockServerModule, daq::IModule,
    daq::IContext*, context,
    daq::IModuleManager*, moduleManager
)
