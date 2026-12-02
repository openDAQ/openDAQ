#include <opendaq/device_type_factory.h>
#include <opendaq/component_type_builder_factory.h>
#include <testutils/testutils.h>
#include <testutils/transport_options.h>
#include <opendaq/transport_option_impl.h>
#include <coreobjects/property_object_factory.h>
#include <coreobjects/property_factory.h>
#include <coreobjects/property_object_internal_ptr.h>

using DeviceTypeTest = testing::Test;

BEGIN_NAMESPACE_OPENDAQ

TEST_F(DeviceTypeTest, TransportOptions)
{
    ASSERT_EQ(DeviceTypeBuilder().setId("id").build().getAvailableTransportOptions().getCount(), 0u);
    ASSERT_THROW(DeviceTypeBuilder().getAvailableTransportOptions().set("tls", TestTransportOption("tls", 7421)), FrozenException);

    auto options = TransportOptionsById({TestTransportOption("tls", 7421, SecurityMode::Encrypted), TestTransportOption("plain", 7420)});
    const auto builder = DeviceTypeBuilder()
                             .setId("id")
                             .setAvailableTransportOptions(TransportOptionsById({TestTransportOption("https", 443)}))
                             .setAvailableTransportOptions(options);

    ASSERT_THROW(builder.setAvailableTransportOptions(nullptr), ArgumentNullException);
    // The key must be the id of its option
    ASSERT_THROW(builder.setAvailableTransportOptions(Dict<IString, ITransportOption>({{"tls", TestTransportOption("plain", 7420)}})),
                 InvalidParameterException);

    // The builder keeps a copy: changing the dictionary afterwards changes nothing
    options.set("wss", TestTransportOption("wss", 7443));
    ASSERT_EQ(builder.getAvailableTransportOptions().getKeyList(), List<IString>("tls", "plain"));
    ASSERT_THROW(builder.getAvailableTransportOptions().set("wss", TestTransportOption("wss", 7443)), FrozenException);

    const DeviceTypePtr type = builder.build();
    ASSERT_EQ(type.getAvailableTransportOptions().getKeyList(), List<IString>("tls", "plain"));
    ASSERT_EQ(type.getAvailableTransportOptions().get("tls").getSecurityMode(), SecurityMode::Encrypted);
    ASSERT_THROW(type.getAvailableTransportOptions().set("wss", TestTransportOption("wss", 7443)), FrozenException);
}

END_NAMESPACE_OPENDAQ
