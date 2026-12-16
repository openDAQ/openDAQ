#include <opendaq/connection_string_config.h>
#include <opendaq/add_device_config_legacy.h>
#include <opendaq/add_transport_config_impl.h>
#include <opendaq/add_transport_config_private_ptr.h>
#include <opendaq/authentication_config_ptr.h>
#include <opendaq/container_utils.h>
#include <opendaq/streaming_type_utils.h>
#include <coreobjects/property_object_protected_ptr.h>

BEGIN_NAMESPACE_OPENDAQ

namespace connection_string_config
{
static const char* ConnectionString = "ConnectionString";
static const char* TypeConfig = "TypeConfig";
static const char* AuthenticationConfig = "AuthenticationConfig";

static utils::ConnectionStringFields apply(const PropertyObjectPtr& config, const StringPtr& prefix, const StringPtr& connectionString)
{
    utils::ConnectionStringFields fields;
    utils::ConnectionStringFields address;
    std::string normalised;
    try
    {
        fields = utils::ConnectionStringFields::parse(connectionString.toStdString());
        if (!fields.isSmart() && fields.prefix != prefix.toStdString())
        {
            DAQ_THROW_EXCEPTION(InvalidParameterException,
                                R"(Prefix "{}" of the connection string differs from the prefix "{}" of the type)",
                                fields.prefix,
                                prefix);
        }
        address = fields;
        address.options.clear();
        normalised = address.toString();
    }
    catch (const std::invalid_argument& e)
    {
        DAQ_THROW_EXCEPTION(InvalidParameterException, "{}", e.what());
    }

    const PropertyObjectPtr typeConfig = config.getPropertyValue(connection_string_config::TypeConfig);
    for (const auto& [key, value] : fields.options)
        if (typeConfig.hasProperty(key))
            typeConfig.setPropertyValue(key, String(value));
    if (fields.findOption("Username") && config.hasProperty(connection_string_config::AuthenticationConfig))
        applyLegacyCredentials(config.getPropertyValue(connection_string_config::AuthenticationConfig), typeConfig);

    config.asPtr<IPropertyObjectProtected>().setProtectedPropertyValue(connection_string_config::ConnectionString, String(normalised));
    return address;
}
}

utils::ConnectionStringFields initConnectionString(const PropertyObjectPtr& config,
                                                   const ComponentTypePtr& type,
                                                   const StringPtr& prefix,
                                                   const StringPtr& connectionString,
                                                   const ListPtr<IServerCapability>& capabilities)
{
    if (!connectionString.assigned() || connectionString.getLength() == 0 || utils::isPrefix(connectionString))
        return utils::ConnectionStringFields();

    const auto fields = connection_string_config::apply(config, prefix, connectionString);

    AddTransportConfigPtr transportConfig;
    checkErrorInfo(nested_transport_config::get(config, &transportConfig));
    if (transportConfig.assigned())
    {
        const TransportOptionPtr resolved = transportConfig.asPtr<IAddTransportConfigPrivate>().resolve(
            findCapabilityWithPrefix(capabilities, prefix), getAddressPort(connectionString));
        if (resolved.getId() != firstValue(type.getAvailableTransportOptions()).getId())
            transportConfig.setTransportOption(resolved.getId());
    }
    return fields;
}

utils::ConnectionStringFields applyConnectionString(const PropertyObjectPtr& config,
                                                    const StringPtr& prefix,
                                                    const StringPtr& connectionString)
{
    return connection_string_config::apply(config, prefix, connectionString);
}

Int getAddressPort(const StringPtr& connectionString)
{
    if (!connectionString.assigned())
        return -1;

    const auto fields = utils::ConnectionStringFields::tryParse(connectionString.toStdString());
    return (fields.has_value() && fields->port.has_value()) ? fields->port.value() : -1;
}

StringPtr selectAddConnectionString(const StringPtr& connectionString, const StringPtr& configConnectionString)
{
    if (configConnectionString.getLength() == 0)
        return connectionString;
    if (connectionString.getLength() == 0)
        return configConnectionString;

    if (connectionString != configConnectionString)
    {
        DAQ_THROW_EXCEPTION(InvalidParameterException,
                            R"(Connection string "{}" differs from the connection string "{}" of the add config)",
                            connectionString,
                            configConnectionString);
    }
    return configConnectionString;
}

END_NAMESPACE_OPENDAQ
