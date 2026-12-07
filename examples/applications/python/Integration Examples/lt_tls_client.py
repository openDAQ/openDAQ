##
# Connects to an LT streaming server over the TLS channel and reads a Signal from it.
#
# The example first looks the server up through mDNS discovery and prints the LT Server Capability it
# advertises. The client selects the TLS channel with the "wss" transport option of its config,
# connects at the port of the capability and reads the Signal for a few seconds.
#
# The client does not verify the server certificate and presents none of its own: the connection is
# encrypted, but the server is not authenticated.
#
# Start "lt_tls_server.py" in another terminal first:
#
#     python lt_tls_client.py
#
# Pass --host to skip discovery and connect to a known address instead.
##

import argparse
import sys
import time

import opendaq as daq

PROTOCOL_ID = 'OpenDAQLTStreaming'
PREFIX = 'daq.lt'
TLS_OPTION = 'wss'
DEFAULT_TLS_PORT = 7415

# The server publishes its Signals asynchronously right after the connection is established, so they
# are not necessarily there the moment add_device() returns.
SIGNAL_WAIT_TIMEOUT = 5.0


def parse_arguments():
    parser = argparse.ArgumentParser(
        description='Connects to an openDAQ LT streaming server over the TLS channel.')
    parser.add_argument('--host', metavar='HOST[:PORT]',
                        help='connect to this address directly instead of discovering the server '
                             f'(default port: {DEFAULT_TLS_PORT})')
    parser.add_argument('--duration', type=float, default=10.0, metavar='SECONDS',
                        help='how long to read the signal (default: %(default)s)')
    return parser.parse_args()


def set_module_path(builder):
    # "import opendaq" resolves to the Python package when it is installed, and to the bare
    # extension module when this example is run from a build's bin directory. Only the package
    # defines OPENDAQ_MODULES_DIR; next to the extension the modules sit in the current directory.
    try:
        builder.module_path = daq.OPENDAQ_MODULES_DIR
    except AttributeError:
        builder.module_path = '.'


def create_instance():
    builder = daq.InstanceBuilder()
    set_module_path(builder)
    return builder.build()


def create_client_config(instance, port):
    if PROTOCOL_ID not in instance.available_device_types:
        raise RuntimeError(f'The "{PROTOCOL_ID}" device type is not available. '
                           'The LT streaming client module is missing.')

    device_type = daq.IDeviceType.cast_from(instance.available_device_types[PROTOCOL_ID])
    if TLS_OPTION not in list(device_type.available_transport_options.keys()):
        raise RuntimeError(f'The "{PROTOCOL_ID}" device type has no "{TLS_OPTION}" transport option. '
                           'The LT streaming client module is either too old or built without TLS.')

    # The client connects at the Port of its config, not at the port of the connection string
    config = device_type.create_default_config()
    config.set_property_value('TransportOption', TLS_OPTION)
    config.set_property_value('Port', port)
    return config


def to_int(value, default=-1):
    if value is None:
        return default
    return value.value if hasattr(value, 'value') else int(value)


def print_capability(capability, indent='    '):
    print(f'{indent}{capability.protocol_id}')
    print(f'{indent}  prefix:            {capability.prefix}')
    print(f'{indent}  port:              {to_int(capability.port)}')
    print(f'{indent}  connection string: {capability.connection_string}')


def lt_capabilities(device_info):
    return [capability for capability in device_info.server_capabilities
            if capability.protocol_id == PROTOCOL_ID]


def discover_capability(instance):
    """Finds an LT streaming server through mDNS and returns its connection string and port.

    The server announces the port of its first channel. "lt_tls_server.py" serves the TLS channel
    only, so that is the TLS port.
    """
    print('Discovering LT streaming servers...')

    selected = None
    for device_info in instance.available_devices:
        capabilities = lt_capabilities(device_info)
        if not capabilities:
            continue

        print(f'\n  {device_info.name} (serial number: {device_info.serial_number})')
        for capability in capabilities:
            print_capability(capability)

        if selected is None:
            selected = capabilities[0]

    if selected is None:
        raise RuntimeError('No LT streaming server was discovered. Start "lt_tls_server.py" first, '
                           'or pass --host to connect to a known address.')

    return selected.connection_string, to_int(selected.port)


def connection_from_host(host):
    remainder = host[host.rindex(']') + 1:] if ']' in host else host
    port = DEFAULT_TLS_PORT
    if ':' in remainder:
        port = int(remainder[remainder.rindex(':') + 1:])
        host = host[:len(host) - len(remainder)] + remainder[:remainder.rindex(':')]
    return f'{PREFIX}://{host}/', port


def wait_for_signals(device, timeout=SIGNAL_WAIT_TIMEOUT):
    deadline = time.monotonic() + timeout
    while True:
        signals = [signal for signal in device.signals_recursive
                   if signal.domain_signal is not None]
        if signals or time.monotonic() >= deadline:
            return signals
        time.sleep(0.1)


def active_streaming_source(signal, timeout=SIGNAL_WAIT_TIMEOUT):
    mirrored_signal = daq.IMirroredSignalConfig.cast_from(signal)
    deadline = time.monotonic() + timeout
    while True:
        source = mirrored_signal.active_streaming_source
        if source is not None or time.monotonic() >= deadline:
            return source
        time.sleep(0.1)


def read_signal(signal, duration):
    print(f'\nReading "{signal.name}" for {duration:g} seconds\n')

    reader = daq.StreamReader(signal)
    total = 0
    end_time = time.monotonic() + duration
    while time.monotonic() < end_time:
        time.sleep(0.25)
        samples = reader.read(1000)
        if len(samples) > 0:
            total += len(samples)
            print(f'  {len(samples):5d} samples, last value: {samples[-1]}')

    return total


def connect_and_read(instance, connection_string, config, args):
    print(f'\nConnecting to {connection_string} over "{TLS_OPTION}" at port {to_int(config.get_property_value("Port"))}')
    device = instance.add_device(connection_string, config)

    connection_info = device.info.configuration_connection_info
    options = list(connection_info.available_transport_options.keys())
    print(f'Connected over "{connection_info.protocol_id}", option {options} '
          f'(port {to_int(connection_info.port)})')
    if TLS_OPTION not in options:
        raise RuntimeError(f'The device is not connected over the TLS channel: {options}')

    signals = wait_for_signals(device)
    if not signals:
        raise RuntimeError('The device published no signals within '
                           f'{SIGNAL_WAIT_TIMEOUT:g} seconds.')

    print(f'Signals available: {", ".join(signal.name for signal in signals)}')

    signal = signals[0]
    source = active_streaming_source(signal)
    if source is None:
        raise RuntimeError(f'Signal "{signal.name}" has no active streaming source.')

    print(f'Active streaming source: {source}')

    total = read_signal(signal, args.duration)

    print(f'\nRead {total} samples over the TLS channel.')
    instance.remove_device(device)


def main():
    args = parse_arguments()

    try:
        instance = create_instance()

        if args.host is not None:
            connection_string, port = connection_from_host(args.host)
        else:
            connection_string, port = discover_capability(instance)

        config = create_client_config(instance, port)
        connect_and_read(instance, connection_string, config, args)
    except KeyboardInterrupt:
        print('\nInterrupted')

    return 0


if __name__ == '__main__':
    sys.exit(main())
