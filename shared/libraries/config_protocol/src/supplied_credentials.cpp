#include <config_protocol/supplied_credentials.h>
#include <opendaq/add_device_config_ptr.h>
#include <opendaq/add_streaming_config_ptr.h>
#include <opendaq/add_streaming_options_ptr.h>
#include <opendaq/authentication_config_ptr.h>
#include <coretypes/exceptions.h>

namespace daq::config_protocol
{

namespace supplied_credentials
{
static constexpr const char* Device = "Device";
static constexpr const char* Streaming = "Streaming";

static DictPtr<IString, IString> getNonEmptyCredential(const AuthenticationConfigPtr& authenticationConfig)
{
    if (!authenticationConfig.assigned())
        return nullptr;

    const DictPtr<IString, IString> credential = authenticationConfig.getSuppliedCredential();
    return credential.getCount() > 0 ? credential : nullptr;
}
}

DictPtr<IString, IBaseObject> getSuppliedCredentials(const PropertyObjectPtr& config)
{
    const auto addDeviceConfig = config.asPtrOrNull<IAddDeviceConfig>(true);
    if (!addDeviceConfig.assigned())
        return nullptr;

    auto credentials = Dict<IString, IBaseObject>();
    if (const auto credential = supplied_credentials::getNonEmptyCredential(addDeviceConfig.getAuthenticationConfig()); credential.assigned())
        credentials.set(supplied_credentials::Device, credential);

    if (const auto options = addDeviceConfig.getStreamingOptions(); options.assigned() && options.getStreamingConfig().assigned())
    {
        if (const auto credential = supplied_credentials::getNonEmptyCredential(options.getStreamingConfig().getAuthenticationConfig()); credential.assigned())
            credentials.set(supplied_credentials::Streaming, credential);
    }

    return credentials.getCount() > 0 ? credentials : nullptr;
}

void setSuppliedCredentials(const PropertyObjectPtr& config, const DictPtr<IString, IBaseObject>& credentials)
{
    if (!credentials.assigned())
        return;

    const auto addDeviceConfig = config.asPtrOrNull<IAddDeviceConfig>(true);
    if (!addDeviceConfig.assigned())
    {
        DAQ_THROW_EXCEPTION(InvalidParameterException, "Credentials are supplied only to an add device config");
    }

    if (credentials.hasKey(supplied_credentials::Device))
    {
        const auto deviceAuthenticationConfig = addDeviceConfig.getAuthenticationConfig();
        if (!deviceAuthenticationConfig.assigned())
        {
            DAQ_THROW_EXCEPTION(InvalidParameterException, "The add device config takes no device credentials");
        }
        deviceAuthenticationConfig.setSuppliedCredential(credentials.get(supplied_credentials::Device));
    }

    if (credentials.hasKey(supplied_credentials::Streaming))
    {
        const auto options = addDeviceConfig.getStreamingOptions();
        const auto streamingConfig = options.assigned() ? options.getStreamingConfig() : nullptr;
        if (!streamingConfig.assigned() || !streamingConfig.getAuthenticationConfig().assigned())
        {
            DAQ_THROW_EXCEPTION(InvalidParameterException, "The add device config takes no streaming credentials");
        }
        streamingConfig.getAuthenticationConfig().setSuppliedCredential(credentials.get(supplied_credentials::Streaming));
    }
}

}
