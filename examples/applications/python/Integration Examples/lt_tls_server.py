##
# Starts an openDAQ(TM) LT streaming server that publishes the Signals of a reference Device over
# the "wss" (TLS) transport option only. The plaintext "ws" option is left disabled.
#
# The server needs its own certificate and private key. The "generate_certificates.sh" script next
# to this example creates a self-signed pair:
#
#     ./generate_certificates.sh
#     python lt_tls_server.py --cert secrets/server.crt --key secrets/server.key
#
# The channel is encrypted, but neither side is authenticated: the client does not verify the
# server certificate, and the server asks for no client certificate.
#
# Connect to the running server with "lt_tls_client.py" from another terminal.
#
# IMPORTANT: The reference Device identity is overridden to a fixed serial number and local ID, so
# only 1 instance of this example should be active at any given time to avoid discovery clashes.
##

import argparse
import os
import sys
import time

import opendaq as daq

SERVER_TYPE_ID = 'OpenDAQLTStreaming'
DEFAULT_TLS_PORT = 7415

DEVICE_NAME = 'LT TLS streaming server'
DEVICE_LOCAL_ID = 'LtTlsServer'
DEVICE_SERIAL_NUMBER = 'lt-tls-01'


def parse_arguments():
    parser = argparse.ArgumentParser(
        description='openDAQ LT streaming server serving the wss (TLS) transport option only.')
    parser.add_argument('--cert', required=True, metavar='PATH',
                        help='server certificate in PEM format')
    parser.add_argument('--key', required=True, metavar='PATH',
                        help='server private key in PEM format')
    return parser.parse_args()


def existing_file(path, description):
    # The TLS secrets are opened by the streaming module itself, deep inside add_server(). Checking
    # them here turns a mangled OpenSSL error into a readable one, and absolute paths keep the
    # module independent of the working directory.
    if not os.path.isfile(path):
        raise FileNotFoundError(f'{description} not found: {path}')
    return os.path.abspath(path)


def set_module_path(builder):
    # "import opendaq" resolves to the Python package when it is installed, and to the bare
    # extension module when this example is run from a build's bin directory. Only the package
    # defines OPENDAQ_MODULES_DIR; next to the extension the modules sit in the current directory.
    try:
        builder.module_path = daq.OPENDAQ_MODULES_DIR
    except AttributeError:
        builder.module_path = '.'


def create_instance():
    root_device_config = daq.PropertyObject()
    root_device_config.add_property(daq.StringProperty(
        daq.String('Name'), daq.String(DEVICE_NAME), daq.Boolean(True)))
    root_device_config.add_property(daq.StringProperty(
        daq.String('LocalId'), daq.String(DEVICE_LOCAL_ID), daq.Boolean(True)))
    root_device_config.add_property(daq.StringProperty(
        daq.String('SerialNumber'), daq.String(DEVICE_SERIAL_NUMBER), daq.Boolean(True)))

    instance_builder = daq.InstanceBuilder()
    set_module_path(instance_builder)
    # mDNS discovery lets lt_tls_client.py find this server without being told its address
    instance_builder.add_discovery_server('mdns')
    instance_builder.set_root_device('daqref.root://device0', root_device_config)
    return instance_builder.build()


def create_server_config(instance, args):
    if SERVER_TYPE_ID not in instance.available_server_types:
        raise RuntimeError(f'The "{SERVER_TYPE_ID}" server type is not available. '
                           'The LT streaming server module is missing.')

    server_type = daq.IServerType.cast_from(instance.available_server_types[SERVER_TYPE_ID])
    config = server_type.create_default_config()
    if not config.has_property('EnableTlsTransport'):
        raise RuntimeError('The LT streaming server module was built without the TLS transport.')

    # Serve the TLS transport only. The control port must close with the plaintext one: the module
    # rejects a configuration that enables the control port without the plaintext transport.
    config.set_property_value('EnableTlsTransport', True)
    config.set_property_value('EnablePlainTransport', False)
    config.set_property_value('EnableControlPort', False)
    config.set_property_value('TlsWebsocketStreamingPort', DEFAULT_TLS_PORT)

    config.set_property_value('TlsCertificatePath', existing_file(args.cert, 'Server certificate'))
    config.set_property_value('TlsPrivateKeyPath', existing_file(args.key, 'Server private key'))

    return config


def print_summary(instance, config):
    print('LT streaming server started')
    print(f'  device:            {instance.root_device.name}')
    port = config.get_property_value('TlsWebsocketStreamingPort')
    print(f'  wss option:        daq.lt:// on port {port}')
    print('  ws option:         disabled')
    print(f'  certificate:       {config.get_property_value("TlsCertificatePath")}')
    print(f'  private key:       {config.get_property_value("TlsPrivateKeyPath")}')
    print(f'  signals served:    {len(instance.root_device.signals_recursive)}')
    print('\nPress Ctrl+C to stop the server.')


def main():
    args = parse_arguments()

    instance = create_instance()
    server_config = create_server_config(instance, args)
    # enable_discovery() announces the wss option as the "_opendaq-lt-wss._tcp" mDNS service
    instance.add_server(SERVER_TYPE_ID, server_config).enable_discovery()

    print_summary(instance, server_config)

    try:
        while True:
            time.sleep(0.5)
    except KeyboardInterrupt:
        print('\nStopping the server')

    return 0


if __name__ == '__main__':
    sys.exit(main())
