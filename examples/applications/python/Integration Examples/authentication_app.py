##
# Shows the authentication API from Python.
#
# For each available device, the script creates an add-device config, selects the "UserNamePassword"
# authentication method, supplies a user name and a password, and adds the device. A GUI would do
# the same when the user clicks "Add authenticated device".
#
# The instance has a credential provider (CmdLineCredentialProvider), which prompts for the
# credentials that the config doesn't supply.
#
# The "authentication_config" of the add-device config lists the methods the device type supports
# and selects one of them.
#
# Build the credential demo module (DAQMODULES_CREDENTIAL_DEMO_MODULE) to get a device that supports
# authentication. Its methods are Anonymous (the default), UserNamePassword (user/pass), Pin (1234)
# and, when enabled in the build, PrivateKeyFile.
##

import opendaq as daq


# Copied from "../daq_utils.py", so that the script also runs on its own next to the built "opendaq" module
def print_indented(msg, depth):
    print('  ' * depth, msg)


# Builds the instance with a credential provider. The provider is never saved, so an instance that
# loads a setup has to set its own.
def build_instance():
    builder = daq.InstanceBuilder()

    try:
        daq.OPENDAQ_MODULES_DIR
    except:
        builder.module_path = '.'
    else:
        builder.module_path = daq.OPENDAQ_MODULES_DIR

    builder.credential_provider = daq.CmdLineCredentialProvider()

    return builder.build()


# Creates the add-device config for a discovered device. Returns None if no loaded device type can add it.
def create_add_device_config(instance, device_info):
    try:
        return instance.create_add_device_config(device_info)
    except RuntimeError:
        return None


# Returns the authentication config, or None if the device type does not support authentication
def get_authentication_config(add_device_config):
    if add_device_config is None:
        return None

    try:
        return add_device_config.authentication_config
    except RuntimeError:
        return None


# Selects an authentication method by id. Returns False if the config does not support it.
def select_authentication_method(authentication_config, authentication_method_id):
    try:
        authentication_config.authentication_method = authentication_method_id
        return True
    except RuntimeError:
        return False


# Prints the authentication methods that a GUI would offer to the user
def print_authentication_support(authentication_config):
    if authentication_config is None:
        print_indented('- Authentication: not supported by this device type', 1)
        return

    methods = authentication_config.available_authentication_methods
    print_indented('- Authentication methods: ' + ', '.join(methods.keys()), 1)

    selected = authentication_config.authentication_method
    print_indented('- Selected method: ' + selected.id + ' - ' + selected.description, 1)


def process_authentication(instance, device_info, add_device_config):
    # Without a supplied credential, the credential provider would prompt for it.
    # The setter takes a `daq.Dict`, not a Python dict.
    credential = daq.Dict()
    credential["UserName"] = "user"
    credential["Password"] = "pass"
    add_device_config.authentication_config.supplied_credential = credential

    device = None
    try:
        device = instance.add_device("", add_device_config)
    except RuntimeError:
        pass

    print("Authentication result:", "success" if device is not None else "failure")


if __name__ == "__main__":
    instance = build_instance()

    available_devices = instance.available_devices

    print('Discovered ' + str(len(available_devices)) + ' device(s):\n')
    for device_info in available_devices:
        add_device_config = create_add_device_config(instance, device_info)
        device_type = add_device_config.device_type if add_device_config is not None else None
        authentication_config = get_authentication_config(add_device_config)

        # Select the method before printing, so that "Selected method" shows the one used below
        user_pass_available = False
        if authentication_config is not None:
            user_pass_available = select_authentication_method(authentication_config, "UserNamePassword")

        print(device_info.name + ':')
        print_indented('- Connection string: ' + device_info.connection_string, 1)
        print_indented('- Device type: ' + (device_type.id if device_type else '<unknown>'), 1)
        print_indented('- Remote: ' + str(bool(len(device_info.server_capabilities))), 1)
        print_authentication_support(authentication_config)

        if user_pass_available:
            process_authentication(instance, device_info, add_device_config)
        elif authentication_config is not None:
            print("Username and password authentication is not available for this device")
        print()
