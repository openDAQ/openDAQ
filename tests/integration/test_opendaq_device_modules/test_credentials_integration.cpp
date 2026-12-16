#include "test_helpers/test_helpers.h"
#include <credential_demo_module/module_dll.h>
#include <opendaq/authentication_method_factory.h>
#include <opendaq/security_exceptions.h>
#include <opendaq/module_manager_utils_ptr.h>

using namespace daq;

// Exercises the credential demo module through the full stack it was built to showcase:
// - the app layer (`InstanceBuilder`/`Instance::addDevice`/`addStreaming`),
// - the module manager to module layer,
// - the credential provider layer (`ICredentialProvider`) -
// rather than calling the demo-module's own `createAuthenticatedDevice`/`createAuthenticatedStreaming` directly,
// which `examples/modules/credential_demo_module/tests/test_credential_demo_module.cpp` already covers.

// The simplest `ICredentialProvider` - returns the one dictionary it was given at construction time,
// regardless of what's being requested, unless `errorCode` is set to something other than `OPENDAQ_SUCCESS`,
// in which case it fails with that error code instead (e.g. `OPENDAQ_ERR_PROVIDER_CANCELLED` for a cancelled
// prompt, or some other, unrelated, generic provider failure).
class TestCredentialProviderImpl final : public ImplementationOf<ICredentialProvider>
{
public:
    explicit TestCredentialProviderImpl(DictPtr<IString, IString> credentials, ErrCode errorCode = OPENDAQ_SUCCESS)
        : credentials(std::move(credentials))
        , errorCode(errorCode)
    {
    }

    ErrCode INTERFACE_FUNC getDescription(IString** description) override
    {
        OPENDAQ_PARAM_NOT_NULL(description);
        *description = String("Test credential provider").detach();
        return OPENDAQ_SUCCESS;
    }

    ErrCode INTERFACE_FUNC getRemoteAddSupported(Bool* supported) override
    {
        OPENDAQ_PARAM_NOT_NULL(supported);
        *supported = True;
        return OPENDAQ_SUCCESS;
    }

    ErrCode INTERFACE_FUNC requestCredentials(ICredentialRequest* /*request*/, IDict** credentialsOut) override
    {
        if (OPENDAQ_FAILED(errorCode))
            return DAQ_MAKE_ERROR_INFO(errorCode, "Simulated credential provider failure");

        OPENDAQ_PARAM_NOT_NULL(credentialsOut);
        *credentialsOut = credentials.addRefAndReturn();
        return OPENDAQ_SUCCESS;
    }

private:
    DictPtr<IString, IString> credentials;
    ErrCode errorCode;
};

static CredentialProviderPtr TestCredentialProvider(const DictPtr<IString, IString>& credentials, ErrCode errorCode = OPENDAQ_SUCCESS)
{
    return createWithImplementation<ICredentialProvider, TestCredentialProviderImpl>(credentials, errorCode);
}

class CredentialDemoModuleIntegrationTest : public testing::Test
{
public:
    static constexpr const char* DeviceConnectionString = "daq.credential_demo://credential_demo_device";
    static constexpr const char* StreamingConnectionString = "daq.credential_demo_streaming://credential_demo_device";
    static constexpr const char* StreamingTypeId = "CredentialDemoStreaming";
    static constexpr const char* SavedDeviceName = "Saved device";

    InstancePtr createClientInstance(const CredentialProviderPtr& credentialProvider = nullptr)
    {
        auto builder = test_helpers::instanceBuilder().setModulePath("[[none]]");
        if (credentialProvider.assigned())
            builder.setCredentialProvider(credentialProvider);
        auto instance = InstanceFromBuilder(builder);

        ModulePtr credentialDemoModule;
        createCredentialDemoModule(&credentialDemoModule, instance.getContext());
        instance.getModuleManager().addModule(credentialDemoModule);

        return instance;
    }

    static DevicePtr addDeviceWithoutStreaming(const InstancePtr& instance)
    {
        const auto config = instance.createAddDeviceConfig(DeviceInfo(DeviceConnectionString));
        config.getStreamingOptions().setStreamingType(nullptr);
        return instance.addDevice(DeviceConnectionString, config);
    }

    static DevicePtr addDeviceWithMethod(const InstancePtr& instance,
                                         const StringPtr& methodId,
                                         const DictPtr<IString, IString>& credential)
    {
        const auto config = instance.createAddDeviceConfig(DeviceInfo(DeviceConnectionString));
        const auto authenticationConfig = config.getAuthenticationConfig();
        authenticationConfig.setAuthenticationMethod(methodId);
        authenticationConfig.setSuppliedCredential(credential);
        return instance.addDevice(DeviceConnectionString, config);
    }

    std::string saveDevice()
    {
        const auto instance = createClientInstance();
        const auto credential = Dict<IString, IString>({{"UserName", "user"}, {"Password", "pass"}});
        addDeviceWithMethod(instance, "UserNamePassword", credential).setName(SavedDeviceName);
        return instance.saveConfiguration();
    }
};

TEST_F(CredentialDemoModuleIntegrationTest, AddDeviceSucceedsWithProviderSuppliedCredentials)
{
    const auto provider = TestCredentialProvider(Dict<IString, IString>({{"UserName", "user"}, {"Password", "pass"}}));
    auto instance = createClientInstance(provider);

    const auto config = instance.createAddDeviceConfig(DeviceInfo(DeviceConnectionString));
    auto authConfig = config.getAuthenticationConfig();
    authConfig.asPtr<IPropertyObject>().setPropertySelectionValue("AuthenticationMethod", "UserNamePassword");

    DevicePtr device;
    ASSERT_NO_THROW(device = instance.addDevice(DeviceConnectionString, config));
    ASSERT_TRUE(device.assigned());
}

TEST_F(CredentialDemoModuleIntegrationTest, AddDeviceThrowsWhenProviderSuppliesWrongCredentials)
{
    const auto provider = TestCredentialProvider(Dict<IString, IString>({{"UserName", "user"}, {"Password", "wrong"}}));
    auto instance = createClientInstance(provider);

    const auto config = instance.createAddDeviceConfig(DeviceInfo(DeviceConnectionString));
    auto authConfig = config.getAuthenticationConfig();
    authConfig.asPtr<IPropertyObject>().setPropertySelectionValue("AuthenticationMethod", "UserNamePassword");

    ASSERT_THROW(instance.addDevice(DeviceConnectionString, config), AuthenticationFailedException);
}

TEST_F(CredentialDemoModuleIntegrationTest, AddDeviceThrowsWhenNoProviderRegisteredAndCredentialsRequired)
{
    auto instance = createClientInstance(); // No credential provider registered.

    const auto config = instance.createAddDeviceConfig(DeviceInfo(DeviceConnectionString));
    auto authConfig = config.getAuthenticationConfig();
    authConfig.asPtr<IPropertyObject>().setPropertySelectionValue("AuthenticationMethod", "UserNamePassword");

    ASSERT_THROW(instance.addDevice(DeviceConnectionString, config), CredentialsRequiredException);
}

TEST_F(CredentialDemoModuleIntegrationTest, AddDeviceWithSuppliedCredentialBypassesProvider)
{
    auto instance = createClientInstance(); // No credential provider registered - must not be needed.

    const auto config = instance.createAddDeviceConfig(DeviceInfo(DeviceConnectionString));
    auto authConfig = config.getAuthenticationConfig();
    authConfig.asPtr<IPropertyObject>().setPropertySelectionValue("AuthenticationMethod", "UserNamePassword");
    authConfig.setSuppliedCredential(Dict<IString, IString>({{"UserName", "user"}, {"Password", "pass"}}));

    DevicePtr device;
    ASSERT_NO_THROW(device = instance.addDevice(DeviceConnectionString, config));
    ASSERT_TRUE(device.assigned());
}

TEST_F(CredentialDemoModuleIntegrationTest, SetSuppliedCredentialThrowsWhenIncomplete)
{
    auto instance = createClientInstance(); // No credential provider registered.

    const auto config = instance.createAddDeviceConfig(DeviceInfo(DeviceConnectionString));
    auto authConfig = config.getAuthenticationConfig();
    authConfig.asPtr<IPropertyObject>().setPropertySelectionValue("AuthenticationMethod", "UserNamePassword");

    // Missing the "Password" field `UserNamePassword` requires - `AuthenticationConfigImpl::setPropertyValue`
    // validates a supplied credential against the selected method's `acceptsCredentials` immediately, right
    // here, rather than deferring that check to `addDevice`/`resolveCredentials`.
    ASSERT_THROW(authConfig.setSuppliedCredential(Dict<IString, IString>({{"UserName", "user"}})), InvalidParameterException);
}

TEST_F(CredentialDemoModuleIntegrationTest, AddDeviceThrowsWhenProviderCancels)
{
    const auto provider = TestCredentialProvider(Dict<IString, IString>(), OPENDAQ_ERR_PROVIDER_CANCELLED);
    auto instance = createClientInstance(provider);

    const auto config = instance.createAddDeviceConfig(DeviceInfo(DeviceConnectionString));
    auto authConfig = config.getAuthenticationConfig();
    authConfig.asPtr<IPropertyObject>().setPropertySelectionValue("AuthenticationMethod", "UserNamePassword");

    ASSERT_THROW(instance.addDevice(DeviceConnectionString, config), ProviderCancelledException);
}

TEST_F(CredentialDemoModuleIntegrationTest, AddDeviceThrowsWhenProviderFailsWithGenericError)
{
    const auto provider = TestCredentialProvider(Dict<IString, IString>(), OPENDAQ_ERR_GENERALERROR);
    auto instance = createClientInstance(provider);

    const auto config = instance.createAddDeviceConfig(DeviceInfo(DeviceConnectionString));
    auto authConfig = config.getAuthenticationConfig();
    authConfig.asPtr<IPropertyObject>().setPropertySelectionValue("AuthenticationMethod", "UserNamePassword");

    ASSERT_THROW(instance.addDevice(DeviceConnectionString, config), GeneralErrorException);
}

TEST_F(CredentialDemoModuleIntegrationTest, AddDeviceThrowsWhenProviderSuppliesIncompleteCredentials)
{
    // Missing the "Password" field `UserNamePassword` requires - `acceptsCredentials` rejects it.
    const auto provider = TestCredentialProvider(Dict<IString, IString>({{"UserName", "user"}}));
    auto instance = createClientInstance(provider);

    const auto config = instance.createAddDeviceConfig(DeviceInfo(DeviceConnectionString));
    auto authConfig = config.getAuthenticationConfig();
    authConfig.asPtr<IPropertyObject>().setPropertySelectionValue("AuthenticationMethod", "UserNamePassword");

    ASSERT_THROW(instance.addDevice(DeviceConnectionString, config), CredentialsRequiredException);
}

TEST_F(CredentialDemoModuleIntegrationTest, AddDeviceWithoutConfigConnectsLinkedStreaming)
{
    auto instance = createClientInstance();

    auto device = instance.addDevice(DeviceConnectionString);

    const auto sources = device.asPtr<IMirroredDevice>().getStreamingSources();
    ASSERT_EQ(sources.getCount(), 1u);
    ASSERT_EQ(sources[0].getConnectionString(), StreamingConnectionString);
}

TEST_F(CredentialDemoModuleIntegrationTest, AddDeviceConnectsStreamingWithSeparatelySuppliedCredential)
{
    auto instance = createClientInstance(); // No credential provider registered - must not be needed.

    const auto config = instance.createAddDeviceConfig(DeviceInfo(DeviceConnectionString));
    config.getStreamingOptions().setStreamingType(StreamingTypeId);
    auto streamingAuthConfig = config.getStreamingOptions().getStreamingConfig().getAuthenticationConfig();
    streamingAuthConfig.asPtr<IPropertyObject>().setPropertySelectionValue("AuthenticationMethod", "UserNamePassword");
    streamingAuthConfig.setSuppliedCredential(Dict<IString, IString>({{"UserName", "user"}, {"Password", "pass"}}));

    auto device = instance.addDevice(DeviceConnectionString, config);

    const auto sources = device.asPtr<IMirroredDevice>().getStreamingSources();
    ASSERT_EQ(sources.getCount(), 1u);
    ASSERT_EQ(sources[0].getConnectionString(), StreamingConnectionString);
}

TEST_F(CredentialDemoModuleIntegrationTest, AddStreamingSucceedsAnonymously)
{
    auto instance = createClientInstance(); // No credential provider registered - must not be needed.

    auto device = addDeviceWithoutStreaming(instance);  // Plain, anonymous device connection.

    StreamingPtr streaming;
    ASSERT_NO_THROW(streaming = device.addStreaming(StreamingConnectionString)); // Plain, anonymous streaming connection.
    ASSERT_TRUE(streaming.assigned());
}

TEST_F(CredentialDemoModuleIntegrationTest, AddStreamingSucceedsWithProviderSuppliedCredentials)
{
    const auto provider = TestCredentialProvider(Dict<IString, IString>({{"UserName", "user"}, {"Password", "pass"}}));
    auto instance = createClientInstance(provider);

    auto device = addDeviceWithoutStreaming(instance);  // Plain, anonymous device connection.

    const auto streamingConfig = device.createAddStreamingConfig(StreamingConnectionString);
    auto streamingAuthConfig = streamingConfig.getAuthenticationConfig();
    streamingAuthConfig.asPtr<IPropertyObject>().setPropertySelectionValue("AuthenticationMethod", "UserNamePassword");

    StreamingPtr streaming;
    ASSERT_NO_THROW(streaming = device.addStreaming(StreamingConnectionString, streamingConfig));
    ASSERT_TRUE(streaming.assigned());
}

TEST_F(CredentialDemoModuleIntegrationTest, AddStreamingThrowsWhenProviderSuppliesWrongCredentials)
{
    const auto provider = TestCredentialProvider(Dict<IString, IString>({{"UserName", "user"}, {"Password", "wrong"}}));
    auto instance = createClientInstance(provider);

    auto device = addDeviceWithoutStreaming(instance);  // Plain, anonymous device connection.

    const auto streamingConfig = device.createAddStreamingConfig(StreamingConnectionString);
    auto streamingAuthConfig = streamingConfig.getAuthenticationConfig();
    streamingAuthConfig.asPtr<IPropertyObject>().setPropertySelectionValue("AuthenticationMethod", "UserNamePassword");

    ASSERT_THROW(device.addStreaming(StreamingConnectionString, streamingConfig), AuthenticationFailedException);
}

TEST_F(CredentialDemoModuleIntegrationTest, LoadAsksProviderForCredentials)
{
    const auto saved = saveDevice();

    const auto isLoaded = [&](const CredentialProviderPtr& provider)
    {
        const auto instance = createClientInstance(provider);
        instance.loadConfiguration(saved);
        return instance.getDevices().getCount() == 1;
    };

    ASSERT_TRUE(isLoaded(TestCredentialProvider(Dict<IString, IString>({{"UserName", "user"}, {"Password", "pass"}}))));
    ASSERT_FALSE(isLoaded(TestCredentialProvider(Dict<IString, IString>({{"UserName", "user"}, {"Password", "wrong"}}))));
    ASSERT_FALSE(isLoaded(nullptr));
}

TEST_F(CredentialDemoModuleIntegrationTest, LoadSkipsDeviceWithoutSavedMethodId)
{
    auto saved = saveDevice();
    const std::string savedMethod = R"("AuthenticationMethod":"UserNamePassword")";
    const auto position = saved.find(savedMethod);
    ASSERT_NE(position, std::string::npos);
    saved.erase(position, savedMethod.size());

    const auto instance = createClientInstance();
    instance.loadConfiguration(saved);
    ASSERT_EQ(instance.getDevices().getCount(), 0u);
}

TEST_F(CredentialDemoModuleIntegrationTest, LoadKeepsDeviceAddedWithAnotherMethod)
{
    const auto instance = createClientInstance(); // No credential provider registered - must not be needed.
    const auto device = addDeviceWithMethod(instance, "Pin", Dict<IString, IString>({{"Pin", "1234"}}));

    instance.loadConfiguration(saveDevice());

    ASSERT_EQ(instance.getDevices().getCount(), 1u);
    ASSERT_EQ(instance.getDevices()[0], device);
    ASSERT_EQ(device.getName(), SavedDeviceName);
    ASSERT_EQ(device.getAddDeviceConfig().getAuthenticationConfig().getAuthenticationMethod().getId(), "Pin");
}

TEST_F(CredentialDemoModuleIntegrationTest, LoadKeepsAddedDeviceWhenSavedMethodIsUnsupported)
{
    auto saved = saveDevice();
    const std::string savedMethod = R"("AuthenticationMethod":"UserNamePassword")";
    const auto position = saved.find(savedMethod);
    ASSERT_NE(position, std::string::npos);
    saved.replace(position, savedMethod.size(), R"("AuthenticationMethod":"Removed")");

    const auto instance = createClientInstance();
    instance.loadConfiguration(saved);
    ASSERT_EQ(instance.getDevices().getCount(), 0u);

    const auto device = addDeviceWithMethod(instance, "Pin", Dict<IString, IString>({{"Pin", "1234"}}));
    instance.loadConfiguration(saved);
    ASSERT_EQ(instance.getDevices().getCount(), 1u);
    ASSERT_EQ(instance.getDevices()[0], device);
    ASSERT_EQ(device.getName(), SavedDeviceName);
}

// The supplied credentials stay out of the add-device config attached to the device; its streaming connects with them

static DictPtr<IString, IString> userCredentials()
{
    return Dict<IString, IString>({{"UserName", "user"}, {"Password", "pass"}});
}

TEST_F(CredentialDemoModuleIntegrationTest, AttachedConfigKeepsNoSuppliedDeviceCredentials)
{
    auto instance = createClientInstance();

    const auto config = instance.createAddDeviceConfig(DeviceInfo(DeviceConnectionString));
    const auto authConfig = config.getAuthenticationConfig();
    authConfig.setAuthenticationMethod("UserNamePassword");
    authConfig.setSuppliedCredential(userCredentials());
    const auto device = instance.addDevice(DeviceConnectionString, config);

    const auto attachedAuthConfig = device.getAddDeviceConfig().getAuthenticationConfig();
    ASSERT_EQ(attachedAuthConfig.getAuthenticationMethod().getId(), "UserNamePassword");
    ASSERT_EQ(attachedAuthConfig.getSuppliedCredential().getCount(), 0u);
}

TEST_F(CredentialDemoModuleIntegrationTest, AttachedConfigKeepsNoSuppliedStreamingCredentials)
{
    auto instance = createClientInstance();

    const auto config = instance.createAddDeviceConfig(DeviceInfo(DeviceConnectionString));
    config.getStreamingOptions().setStreamingType(StreamingTypeId);
    const auto streamingAuthConfig = config.getStreamingOptions().getStreamingConfig().getAuthenticationConfig();
    streamingAuthConfig.setAuthenticationMethod("UserNamePassword");
    streamingAuthConfig.setSuppliedCredential(userCredentials());
    const auto device = instance.addDevice(DeviceConnectionString, config);

    ASSERT_EQ(device.asPtr<IMirroredDevice>().getStreamingSources().getCount(), 1u);

    const auto attachedAuthConfig = device.getAddDeviceConfig().getStreamingOptions().getStreamingConfig().getAuthenticationConfig();
    ASSERT_EQ(attachedAuthConfig.getAuthenticationMethod().getId(), "UserNamePassword");
    ASSERT_EQ(attachedAuthConfig.getSuppliedCredential().getCount(), 0u);
}
