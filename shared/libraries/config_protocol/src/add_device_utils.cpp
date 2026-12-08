#include <config_protocol/add_device_utils.h>
#include <opendaq/add_device_config_ptr.h>
#include <opendaq/add_device_config_private_ptr.h>
#include <opendaq/add_streaming_config_ptr.h>
#include <opendaq/add_streaming_options_ptr.h>
#include <opendaq/authentication_config_ptr.h>
#include <opendaq/authentication_method_ptr.h>
#include <opendaq/credential_field_ptr.h>
#include <coretypes/exceptions.h>

namespace daq::config_protocol::add_device_utils
{

namespace details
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

// A remote client can't supply a file path: it would name a file of the server, not of the client
static void resupplyRemoteCredential(const AuthenticationConfigPtr& authenticationConfig, const DictPtr<IString, IString>& credential)
{
    for (const auto& [fieldId, field] : authenticationConfig.getAuthenticationMethod().getFields())
    {
        if (field.getKind() == CredentialFieldKind::FilePath && credential.hasKey(fieldId) && StringPtr(credential.get(fieldId)).getLength() > 0)
        {
            DAQ_THROW_EXCEPTION(NotSupportedException, R"(A credential with a file path ("{}") isn't accepted from a remote client)", fieldId);
        }
    }
    authenticationConfig.setSuppliedCredential(credential);
}
}

DictPtr<IString, IBaseObject> getSuppliedCredentials(const PropertyObjectPtr& config)
{
    const auto addDeviceConfig = config.asPtrOrNull<IAddDeviceConfig>(true);
    if (!addDeviceConfig.assigned())
        return nullptr;

    auto credentials = Dict<IString, IBaseObject>();
    if (const auto credential = details::getNonEmptyCredential(addDeviceConfig.getAuthenticationConfig()); credential.assigned())
        credentials.set(details::Device, credential);

    if (const auto options = addDeviceConfig.getStreamingOptions(); options.assigned() && options.getStreamingConfig().assigned())
    {
        if (const auto credential = details::getNonEmptyCredential(options.getStreamingConfig().getAuthenticationConfig()); credential.assigned())
            credentials.set(details::Streaming, credential);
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

    if (credentials.hasKey(details::Device))
    {
        const auto deviceAuthenticationConfig = addDeviceConfig.getAuthenticationConfig();
        if (!deviceAuthenticationConfig.assigned())
        {
            DAQ_THROW_EXCEPTION(InvalidParameterException, "The add device config takes no device credentials");
        }
        details::resupplyRemoteCredential(deviceAuthenticationConfig, credentials.get(details::Device));
    }

    if (credentials.hasKey(details::Streaming))
    {
        const auto options = addDeviceConfig.getStreamingOptions();
        const auto streamingConfig = options.assigned() ? options.getStreamingConfig() : nullptr;
        if (!streamingConfig.assigned() || !streamingConfig.getAuthenticationConfig().assigned())
        {
            DAQ_THROW_EXCEPTION(InvalidParameterException, "The add device config takes no streaming credentials");
        }
        details::resupplyRemoteCredential(streamingConfig.getAuthenticationConfig(), credentials.get(details::Streaming));
    }
}

void markRemoteAdd(const PropertyObjectPtr& config)
{
    if (const auto addDeviceConfig = config.asPtrOrNull<IAddDeviceConfigPrivate>(true); addDeviceConfig.assigned())
        addDeviceConfig.setRemote(true);
}

}
