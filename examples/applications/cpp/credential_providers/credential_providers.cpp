#include <iostream>
#include <fstream>
#include <opendaq/opendaq.h>

using namespace daq;

static const std::string JSON_CONFIG_FILE_NAME = "credential-demo-opendaq-config.json";

void createJsonConfigFile()
{
    std::string filename = JSON_CONFIG_FILE_NAME;
    std::string options = R"(
    {
    "Modules": {
        "CredentialDemoModule": {
            "Manufacturer": "openDAQ",
            "SerialNumber": "1234",
            "PublicKeyPath": ")" + std::string(CREDENTIAL_DEMO_KEYS_DIR) + R"(/public_key.pem"
            }
        }
    }
    )";

    std::ofstream file;
    file.open(filename);
    if (!file.is_open())
        throw std::runtime_error("can not open file for writing");

    file << options;
    file.close();
}

static const char* DeviceConnectionString = "daq://openDAQ_1234";

// Creates an add-device config for the discovered demo device. It also holds the authentication configs of the device and its streaming.
AddDeviceConfigPtr CreateAddDeviceConfig(const InstancePtr& instance)
{
    for (const auto& info : instance.getAvailableDevices())
    {
        if (info.getConnectionString() == DeviceConnectionString)
            return instance.createAddDeviceConfig(info);
    }
    throw std::runtime_error("The credential demo device was not discovered");
}

// Selects the authentication method by ID. The demo device supports Anonymous (the default), UserNamePassword, Pin and, when
// enabled in the build, PrivateKeyFile. `authConfig.setAuthenticationMethod(id)` does the same.
void SelectAuthenticationMethod(const AuthenticationConfigPtr& authConfig, const StringPtr& authenticationMethodId)
{
    authConfig.setPropertySelectionValue("AuthenticationMethod", authenticationMethodId);
}

// Checks whether the method can be selected. PrivateKeyFile is available only when the demo module is built with
// DAQMODULES_CREDENTIAL_DEMO_MODULE_ENABLE_PRIVATE_KEY_AUTH, which is off by default.
bool SupportsAuthenticationMethod(const AuthenticationConfigPtr& authConfig, const StringPtr& authenticationMethodId)
{
    ListPtr<IString> candidates = authConfig.getProperty("AuthenticationMethod").getSelectionValues();
    for (const auto& candidate : candidates)
        if (candidate == authenticationMethodId)
            return true;
    return false;
}

// Authenticates with a private key file. The module signs a random challenge with the key and verifies the signature with the
// public key set in the "PublicKeyPath" module option.
void demoPrivateKeyFileAuthentication(const InstancePtr& instance)
{
    auto config = CreateAddDeviceConfig(instance);
    auto privateKeyFileConfig = config.getAuthenticationConfig();
    if (!SupportsAuthenticationMethod(privateKeyFileConfig, "PrivateKeyFile"))
    {
        std::cout << "PrivateKeyFile authentication is disabled in this build of the credential demo module - skipping." << std::endl;
        return;
    }

    std::cout << "When prompted for the private-key path, enter: " << CREDENTIAL_DEMO_KEYS_DIR << "/private_key.pem" << std::endl;
    SelectAuthenticationMethod(privateKeyFileConfig, "PrivateKeyFile");
    auto device = instance.addDevice("", config);
    std::cout << "Connected to \"" << device.getInfo().getName() << "\" with private-key challenge authentication. Press \"enter\" to continue..." << std::endl;
    std::cin.get();
    instance.removeDevice(device);
}

// Connects anonymously
void demoNoAuthentication(const InstancePtr& instance)
{
    auto device = instance.addDevice(DeviceConnectionString);
    std::cout << "Connected to \"" << device.getInfo().getName() << "\" without authentication. Press \"enter\" to continue..." << std::endl;
    std::cin.get();
    instance.removeDevice(device);
}

// Authenticates with a user name and password
void demoUserNamePasswordAuthentication(const InstancePtr& instance)
{
    auto config = CreateAddDeviceConfig(instance);
    SelectAuthenticationMethod(config.getAuthenticationConfig(), "UserNamePassword");
    auto device = instance.addDevice("", config);
    std::cout << "Connected to \"" << device.getInfo().getName() << "\" with UserName/Password authentication. Press \"enter\" to continue..." << std::endl;
    std::cin.get();
    instance.removeDevice(device);
}

// An authentication config is also a property object, so its settings can be read and written as properties
void demoAuthenticationConfigAsPropertyObject(const InstancePtr& instance)
{
    auto config = CreateAddDeviceConfig(instance);
    auto authConfig = config.getAuthenticationConfig();
    SelectAuthenticationMethod(authConfig, "Pin");

    StringPtr authenticationMethodId = authConfig.getPropertySelectionValue("AuthenticationMethod");
    std::cout << "Authentication method id, read as a plain property object selection value: " << authenticationMethodId << std::endl;

    std::cout << "When prompted for the PIN, enter: 1234" << std::endl;
    auto device = instance.addDevice("", config);
    std::cout << "Connected to \"" << device.getInfo().getName()
              << "\" with PIN authentication, configured entirely via plain property object calls on the authentication config itself. "
                 "Press \"enter\" to continue..."
              << std::endl;
    std::cin.get();
    instance.removeDevice(device);
}

// The device and its streaming have separate authentication configs, so each can use its own method and credentials
void demoDeviceAndStreamingAuthentication(const InstancePtr& instance)
{
    auto config = CreateAddDeviceConfig(instance);
    SelectAuthenticationMethod(config.getAuthenticationConfig(), "UserNamePassword");

    // TODO: update when linked streaming is done; no explicit selection will be needed then
    config.getStreamingOptions().setStreamingType("OpenDAQNativeStreaming");
    auto streamingAuthConfig = config.getStreamingOptions().getStreamingConfig().getAuthenticationConfig();
    if (SupportsAuthenticationMethod(streamingAuthConfig, "PrivateKeyFile"))
    {
        SelectAuthenticationMethod(streamingAuthConfig, "PrivateKeyFile");
        std::cout << "When prompted for the private-key path, enter: " << CREDENTIAL_DEMO_KEYS_DIR << "/private_key.pem" << std::endl;
    }
    else
    {
        std::cout << "PrivateKeyFile authentication is disabled in this build of the credential demo module - "
                     "falling back to Anonymous for the streaming connection."
                  << std::endl;
    }

    std::cout << "Device authentication (UserName/Password):" << std::endl;
    auto device = instance.addDevice("", config);
    std::cout << "Connected to \"" << device.getInfo().getName() << "\" with UserName/Password authentication." << std::endl;
    std::cout << "Attached a streaming connection authenticated independently of the device. Streaming sources: "
              << device.asPtr<IMirroredDevice>().getStreamingSources().getCount() << std::endl;
    std::cout << "Press \"enter\" to continue..." << std::endl;
    std::cin.get();
    instance.removeDevice(device);
}

// Authenticates with a PIN, then loads the saved setup into a new instance, which asks for the PIN again
void demoPinAuthenticationAndReload(const InstancePtr& instance)
{
    auto config = CreateAddDeviceConfig(instance);
    SelectAuthenticationMethod(config.getAuthenticationConfig(), "Pin");
    auto device = instance.addDevice("", config);
    std::cout << "Connected to \"" << device.getInfo().getName() << "\" with PIN authentication." << std::endl;

    std::cout << "Press \"enter\" to save the configuration and reload it into a new instance..." << std::endl;
    std::cin.get();

    // The saved setup holds the ID of the selected authentication method, but never the credentials
    auto savedConfiguration = instance.saveConfiguration();

    // The new instance needs its own credential provider, as loading the setup authenticates the device again
    auto reloadedCredentialProvider = CmdLineCredentialProvider();

    auto reloadedInstanceBuilder = InstanceBuilder();
    reloadedInstanceBuilder.addModulePath(MODULE_PATH);
    reloadedInstanceBuilder.addConfigProvider(JsonConfigProvider(JSON_CONFIG_FILE_NAME));
    reloadedInstanceBuilder.setCredentialProvider(reloadedCredentialProvider);
    auto reloadedInstance = reloadedInstanceBuilder.build();

    reloadedInstance.loadConfiguration(savedConfiguration);

    auto reloadedDevices = reloadedInstance.getDevices();
    if (reloadedDevices.getCount() == 0)
        throw std::runtime_error("Reloaded instance has no devices - the device failed to reconnect on load");

    auto reloadedDevice = reloadedDevices[0];
    std::cout << "Reloaded instance re-authenticated and reconnected to \"" << reloadedDevice.getInfo().getName() << std::endl;
}

int main(int /*argc*/, const char* /*argv*/[])
{
    createJsonConfigFile();

    // The provider that is asked for credentials the config doesn't supply
    auto credentialProvider = CmdLineCredentialProvider();

    auto instanceBuilder = InstanceBuilder();
    instanceBuilder.addModulePath(MODULE_PATH);
    instanceBuilder.addConfigProvider(JsonConfigProvider(JSON_CONFIG_FILE_NAME));
    instanceBuilder.setCredentialProvider(credentialProvider);
    auto instance = instanceBuilder.build();

    // demoPrivateKeyFileAuthentication(instance);
    // demoNoAuthentication(instance);
    demoUserNamePasswordAuthentication(instance);
    demoDeviceAndStreamingAuthentication(instance);
    demoAuthenticationConfigAsPropertyObject(instance);
    demoPinAuthenticationAndReload(instance);

    std::cout << "Press \"enter\" to exit the application..." << std::endl;
    std::cin.get();
    return 0;
}
