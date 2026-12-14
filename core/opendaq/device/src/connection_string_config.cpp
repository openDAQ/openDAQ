#include <opendaq/connection_string_config.h>
#include <coreobjects/property_object_protected_ptr.h>

BEGIN_NAMESPACE_OPENDAQ

namespace connection_string_config
{
static const char* ConnectionString = "ConnectionString";
static const char* TypeConfig = "TypeConfig";

static utils::ConnectionStringFields apply(const PropertyObjectPtr& config, const StringPtr& prefix, const StringPtr& connectionString)
{
    utils::ConnectionStringFields fields;
    try
    {
        fields = utils::ConnectionStringFields::parse(connectionString.toStdString());
    }
    catch (const std::invalid_argument& e)
    {
        DAQ_THROW_EXCEPTION(InvalidParameterException, "{}", e.what());
    }

    const PropertyObjectPtr typeConfig = config.getPropertyValue(connection_string_config::TypeConfig);
    for (const auto& [key, value] : fields.options)
        if (typeConfig.hasProperty(key))
            typeConfig.setPropertyValue(key, String(value));

    if (fields.isSmart())
        fields.port.reset();
    else
        fields.prefix = prefix.toStdString();
    fields.options.clear();
    config.asPtr<IPropertyObjectProtected>().setProtectedPropertyValue(connection_string_config::ConnectionString,
                                                                       String(fields.toString()));
    return fields;
}
}

utils::ConnectionStringFields initConnectionString(const PropertyObjectPtr& config,
                                                   const StringPtr& prefix,
                                                   const StringPtr& connectionString)
{
    if (!connectionString.assigned() || connectionString.getLength() == 0 || utils::isPrefix(connectionString))
        return utils::ConnectionStringFields();

    return connection_string_config::apply(config, prefix, connectionString);
}

utils::ConnectionStringFields applyConnectionString(const PropertyObjectPtr& config,
                                                    const StringPtr& prefix,
                                                    const StringPtr& connectionString)
{
    return connection_string_config::apply(config, prefix, connectionString);
}

END_NAMESPACE_OPENDAQ
