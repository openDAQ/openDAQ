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
#include <opendaq/add_transport_config_ptr.h>
#include <opendaq/add_transport_config_private.h>
#include <coreobjects/property_object_impl.h>

BEGIN_NAMESPACE_OPENDAQ

class PUBLIC_EXPORT AddTransportConfigImpl : public GenericPropertyObjectImpl<IPropertyObject, IAddTransportConfig, IAddTransportConfigPrivate>
{
    class Partial
    {
        Partial()
        {
        }
        friend class AddTransportConfigImpl;
    };

public:
    using Super = GenericPropertyObjectImpl<IPropertyObject, IAddTransportConfig, IAddTransportConfigPrivate>;

    explicit AddTransportConfigImpl(const DictPtr<IString, ITransportOption>& transportOptions);
    explicit AddTransportConfigImpl(Partial);

    ErrCode INTERFACE_FUNC getAvailableTransportOptions(IDict** transportOptions) override;
    ErrCode INTERFACE_FUNC setTransportOption(IString* id) override;
    ErrCode INTERFACE_FUNC getTransportOption(ITransportOption** transportOption) override;
    ErrCode INTERFACE_FUNC setPort(Int port) override;
    ErrCode INTERFACE_FUNC getPort(Int* port) override;

    ErrCode INTERFACE_FUNC isPortSet(Bool* isSet) override;
    ErrCode INTERFACE_FUNC isTransportOptionSet(Bool* isSet) override;

    ErrCode INTERFACE_FUNC clone(IPropertyObject** cloned) override;

    ErrCode INTERFACE_FUNC getSerializeId(ConstCharPtr* id) const override;

    static ConstCharPtr SerializeId();
    static ErrCode Deserialize(ISerializedObject* serialized, IBaseObject* context, IFunction* factoryCallback, IBaseObject** obj);

private:
    bool portSet();
    bool transportOptionSet();
    void freezeTransportOptions();
    void readUnsetOptionAsFirstListedOption();
    void readUnsetPortAsSelectedOptionPort();
};

END_NAMESPACE_OPENDAQ
