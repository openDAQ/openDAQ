##
# Connects to an LT streaming server over its "wss" (TLS) transport option and reads a Signal.
#
# The example first looks the server up through mDNS discovery and prints the LT Server Capability
# with the transport options it lists: "ws" (plaintext) and "wss" (TLS). The client selects "wss",
# connects at its port and reads the Signal for a few seconds.
#
# Start "lt_tls_server.py" in another terminal first:
#
#     python lt_tls_client.py
#
# The channel is encrypted, but neither side is authenticated: the client does not verify the
# server certificate and sends none of its own.
#
# Pass --host to skip discovery and connect to a known address instead.
##

import argparse
import sys
import time

import opendaq as daq

PROTOCOL_ID = 'OpenDAQLTStreaming'
PREFIX = 'daq.lt'
WSS_OPTION = 'wss'
DEFAULT_TLS_PORT = 7415

# The server publishes its Signals asynchronously right after the connection is established, so they
# are not necessarily there the moment add_device() returns.
SIGNAL_WAIT_TIMEOUT = 5.0


def parse_arguments():
    parser = argparse.ArgumentParser(
        description='Connects to an openDAQ LT streaming server over its wss (TLS) transport option.')
    parser.add_argument('--host', metavar='HOST[:PORT]',
                        help='connect to this address directly instead of discovering the server')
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


def create_client_config(instance, connection_string, port):
    if PROTOCOL_ID not in instance.available_device_types:
        raise RuntimeError(f'The "{PROTOCOL_ID}" device type is not available. '
                           'The LT streaming client module is missing.')

    device_type = daq.IDeviceType.cast_from(instance.available_device_types[PROTOCOL_ID])
    if WSS_OPTION not in device_type.available_transport_options:
        raise RuntimeError('The LT streaming client module was built without the TLS transport.')

    # The LT client takes the transport option and the port from the transport config of the add-device
    # config. The port is set as well, as a selected option connects at its own default port otherwise.
    config = instance.create_add_device_config(daq.DeviceInfoConfig('LT streaming server', connection_string))
    config.transport_config.transport_option = WSS_OPTION
    config.transport_config.port = port
    return config


def to_int(value, default=-1):
    if value is None:
        return default
    return value.value if hasattr(value, 'value') else int(value)


def print_capability(capability, indent='    '):
    print(f'{indent}{capability.protocol_id}')
    print(f'{indent}  connection string: {capability.connection_string}')
    for option_id, option in capability.available_transport_options.items():
        print(f'{indent}  {option_id:4s} port {to_int(option.port)}')


def discover(instance):
    """Finds an LT streaming server with the wss option through mDNS; returns (connection string, port)."""
    print('Discovering LT streaming servers...')

    selected = None
    for device_info in instance.available_devices:
        if not device_info.has_server_capability(PROTOCOL_ID):
            continue

        capability = device_info.get_server_capability(PROTOCOL_ID)
        print(f'\n  {device_info.name} (serial number: {device_info.serial_number})')
        print_capability(capability)

        options = capability.available_transport_options
        if selected is None and WSS_OPTION in options:
            selected = (capability.connection_string, to_int(options[WSS_OPTION].port))

    if selected is None:
        raise RuntimeError('No LT streaming server with the wss option was discovered. Start '
                           '"lt_tls_server.py" first, or pass --host to connect to a known address.')

    return selected


def from_host(host):
    remainder = host[host.rindex(']') + 1:] if ']' in host else host
    port = DEFAULT_TLS_PORT
    if ':' in remainder:
        host, port = host.rsplit(':', 1)
        port = int(port)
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


def connect_and_read(instance, connection_string, port, duration):
    print(f'\nConnecting to {connection_string} over {WSS_OPTION} at port {port}')
    device = instance.add_device(connection_string, create_client_config(instance, connection_string, port))

    connection_info = device.info.configuration_connection_info
    options = list(connection_info.available_transport_options.keys())
    print(f'Connected over "{connection_info.protocol_id}" ({", ".join(options)}, port {to_int(connection_info.port)})')
    if WSS_OPTION not in options:
        raise RuntimeError(f'The device is not connected over the {WSS_OPTION} option: {options}')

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

    total = read_signal(signal, duration)

    print(f'\nRead {total} samples over TLS.')
    instance.remove_device(device)


def main():
    args = parse_arguments()

    try:
        instance = create_instance()
        if args.host is not None:
            connection_string, port = from_host(args.host)
        else:
            connection_string, port = discover(instance)
        connect_and_read(instance, connection_string, port, args.duration)
    except KeyboardInterrupt:
        print('\nInterrupted')

    return 0


if __name__ == '__main__':
    sys.exit(main())
