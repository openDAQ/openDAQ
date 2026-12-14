#include <opendaq/transport_option_factory.h>
#include <opendaq/transport_option_impl.h>
#include <coreobjects/property_object_ptr.h>
#include <coreobjects/property_object_factory.h>
#include <coreobjects/property_object_internal_ptr.h>
#include <coreobjects/property_factory.h>
#include <coretypes/json_serializer_factory.h>
#include <coretypes/json_deserializer_factory.h>
#include <gtest/gtest.h>

using namespace daq;

using TransportOptionTest = testing::Test;

TEST_F(TransportOptionTest, Build)
{
    const auto builder = TransportOptionBuilder("tls")
                             .setPort(7422)
                             .setSecurityMode(SecurityMode::Encrypted)
                             .setCertificateRequired(True)
                             .setDescription("TLS with a client certificate");

    ASSERT_EQ(builder.getId(), "tls");
    ASSERT_EQ(builder.getPort(), 7422);
    ASSERT_EQ(builder.getSecurityMode(), SecurityMode::Encrypted);
    ASSERT_TRUE(builder.getCertificateRequired());
    ASSERT_EQ(builder.getDescription(), "TLS with a client certificate");

    const auto option = builder.build();
    ASSERT_EQ(option.getId(), "tls");
    ASSERT_EQ(option.getPort(), 7422);
    ASSERT_EQ(option.getSecurityMode(), SecurityMode::Encrypted);
    ASSERT_TRUE(option.getCertificateRequired());
    ASSERT_EQ(option.getDescription(), "TLS with a client certificate");
    ASSERT_TRUE(option.isFrozen());
}

TEST_F(TransportOptionTest, Defaults)
{
    const auto option = TransportOptionBuilder("serial").build();

    ASSERT_EQ(option.getPort(), 0);
    ASSERT_EQ(option.getSecurityMode(), SecurityMode::None);
    ASSERT_FALSE(option.getCertificateRequired());
    ASSERT_EQ(option.getDescription(), "");

    ASSERT_EQ(TransportOptionBuilder("plain").setDescription("Plain").setDescription(nullptr).build().getDescription(), "");
}

TEST_F(TransportOptionTest, BuilderCopy)
{
    const auto option = TransportOptionBuilder("tls")
                            .setPort(7422)
                            .setSecurityMode(SecurityMode::Encrypted)
                            .setCertificateRequired(True)
                            .setDescription("TLS")
                            .build();

    const auto copy = TransportOptionBuilderCopy(option).setPort(7500).build();

    ASSERT_EQ(copy.getId(), "tls");
    ASSERT_EQ(copy.getPort(), 7500);
    ASSERT_EQ(copy.getSecurityMode(), SecurityMode::Encrypted);
    ASSERT_TRUE(copy.getCertificateRequired());
    ASSERT_EQ(copy.getDescription(), "TLS");
    ASSERT_EQ(option.getPort(), 7422);
}

TEST_F(TransportOptionTest, InvalidRejected)
{
    ASSERT_THROW(TransportOptionBuilder(nullptr).build(), InvalidParameterException);
    ASSERT_THROW(TransportOptionBuilder("").build(), InvalidParameterException);
    ASSERT_THROW(TransportOptionBuilder("ws.tls").build(), InvalidParameterException);
    ASSERT_THROW(TransportOptionBuilder("plain").setSecurityMode(static_cast<SecurityMode>(7)).build(), InvalidParameterException);
}

TEST_F(TransportOptionTest, ReadOnlyPropertyObject)
{
    const auto option = TransportOptionBuilder("tls")
                            .setPort(7422)
                            .setSecurityMode(SecurityMode::Encrypted)
                            .setDescription("TLS")
                            .build()
                            .asPtr<IPropertyObject>();

    ASSERT_EQ(option.getPropertyValue("Id"), "tls");
    ASSERT_EQ(option.getPropertyValue("Port"), 7422);
    ASSERT_EQ(option.getPropertySelectionValue("SecurityMode"), "Encrypted");
    ASSERT_EQ(option.getPropertyValue("CertificateRequired"), false);
    ASSERT_EQ(option.getPropertyValue("Description"), "TLS");

    for (const auto& name : {"Id", "Port", "SecurityMode", "CertificateRequired", "Description"})
        ASSERT_THROW(option.setPropertyValue(name, option.getPropertyValue(name)), FrozenException);
}

TEST_F(TransportOptionTest, SerializeAndClone)
{
    const auto option = TransportOptionBuilder("tls")
                            .setPort(7422)
                            .setSecurityMode(SecurityMode::Signed)
                            .setCertificateRequired(True)
                            .setDescription("TLS")
                            .build();

    const auto serializer = JsonSerializer();
    option.serialize(serializer);
    const TransportOptionPtr deserialized = JsonDeserializer().deserialize(serializer.getOutput(), nullptr, nullptr);
    const TransportOptionPtr cloned = option.asPtr<IPropertyObjectInternal>().clone().asPtr<ITransportOption>();

    for (const auto& copy : {deserialized, cloned})
    {
        ASSERT_NE(copy.getObject(), option.getObject());
        ASSERT_EQ(copy.getId(), "tls");
        ASSERT_EQ(copy.getPort(), 7422);
        ASSERT_EQ(copy.getSecurityMode(), SecurityMode::Signed);
        ASSERT_TRUE(copy.getCertificateRequired());
        ASSERT_EQ(copy.getDescription(), "TLS");
        ASSERT_TRUE(copy.isFrozen());
    }
}
