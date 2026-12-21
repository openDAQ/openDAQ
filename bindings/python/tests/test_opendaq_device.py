#!/usr/bin/env python

import opendaq_test
import opendaq
import unittest

class TestDeviceInfo(opendaq_test.TestCase):

    def test_create(self):
        # TODO
        return

        device_info = opendaq.DeviceInfoConfig('name', 'daq.opcua://127.0.0.1')

class TestDeviceType(opendaq_test.TestCase):

    def test_create(self):
        default_config = opendaq.PropertyObject()
        default_config.add_property(opendaq.StringProperty(opendaq.String(
            'property'), opendaq.String('value'), opendaq.Boolean(True)))
        device_type = opendaq.DeviceType('id', 'name', 'description', default_config, 'prefix')

        self.assertEqual(device_type.id, 'id')
        self.assertEqual(device_type.name, 'name')
        self.assertEqual(device_type.description, 'description')
        self.assertEqual(device_type.connection_string_prefix, 'prefix')
        self.assertEqual(device_type.create_default_config().get_property_value('property'), 'value')
        self.assertIsNone(device_type.create_authentication_config())

    def test_module_types(self):
        instance = opendaq.Instance()
        device_types = instance.available_device_types
        ref_type = opendaq.IDeviceType.cast_from(device_types['daqref'])
        root_type = opendaq.IDeviceType.cast_from(device_types['daqref_root'])

        self.assertEqual(ref_type.device_kind, opendaq.DeviceKind.Adapter)
        self.assertEqual(root_type.device_kind, opendaq.DeviceKind.Root)
        self.assertIsNotNone(ref_type.module_info)

class TestAddDeviceConfig(opendaq_test.TestCase):

    def test_properties(self):
        instance = opendaq.Instance()
        config = instance.create_add_device_config(opendaq.DeviceInfoConfig('dev', 'daqref://device0'))

        self.assertEqual(config.device_type.id, 'daqref')
        self.assertEqual(config.connection_string, 'daqref://device0')
        self.assertIsNotNone(config.type_config)
        self.assertIsNone(config.streaming_options)
        self.assertIsNone(config.transport_config)
        config.primary_address_type = opendaq.AddressType.IPv6
        self.assertEqual(config.primary_address_type, opendaq.AddressType.IPv6)
        config.scan_on_add = False
        self.assertFalse(config.scan_on_add)

    def test_streaming_options(self):
        instance = opendaq.Instance()
        options = instance.create_add_device_config(opendaq.DeviceInfoConfig('dev', 'daq.nd://127.0.0.1')).streaming_options

        self.assertIn('OpenDAQNativeStreaming', options.available_streaming_configs.keys())
        options.streaming_type = None
        self.assertIsNone(options.streaming_type)
        self.assertIsNone(options.streaming_config)
        options.streaming_type = 'OpenDAQNativeStreaming'
        self.assertEqual(options.streaming_type, 'OpenDAQNativeStreaming')
        self.assertEqual(options.streaming_config.streaming_type.id, 'OpenDAQNativeStreaming')
        self.assertIsNotNone(options.streaming_config.type_config)
        self.assertEqual(options.streaming_config.connection_string, '')
        self.assertIsNotNone(options.streaming_config.transport_config)
        options.streaming_topology = opendaq.StreamingTopology.MinHops
        self.assertEqual(options.streaming_topology, opendaq.StreamingTopology.MinHops)
        options.nested_streaming_reuse = opendaq.NestedStreamingReuse.SettingsAndAuthentication
        self.assertEqual(options.nested_streaming_reuse, opendaq.NestedStreamingReuse.SettingsAndAuthentication)
        options.nested_streaming_fallback = False
        self.assertFalse(options.nested_streaming_fallback)

    def test_transport_config(self):
        instance = opendaq.Instance()
        transport_config = instance.create_add_device_config(opendaq.DeviceInfoConfig('dev', 'daq.nd://127.0.0.1')).transport_config

        self.assertIn('ws', transport_config.available_transport_options.keys())
        transport_config.transport_option = 'ws'
        self.assertEqual(transport_config.transport_option.id, 'ws')
        transport_config.port = 7500
        self.assertEqual(transport_config.port, 7500)

    def test_streaming_port_with_transport_options(self):
        instance = opendaq.Instance()
        config = instance.create_add_device_config(opendaq.DeviceInfoConfig('dev', 'daq.opcua://127.0.0.1'))

        # Native rather than LT: the legacy LT modules have no transport options.
        # "wss" exists only in a build with TLS.
        transport_config = config.streaming_options.available_streaming_configs['OpenDAQNativeStreaming'].transport_config
        self.assertIn('ws', transport_config.available_transport_options.keys())
        self.assertEqual(transport_config.transport_option.id, 'ws')
        self.assertEqual(transport_config.port, 7420)
        transport_config.port = 7600
        self.assertEqual(transport_config.port, 7600)

class TestTransportOption(opendaq_test.TestCase):

    def test_builder(self):
        builder = opendaq.TransportOptionBuilder('tls')
        builder.port = 7422
        builder.security_mode = opendaq.SecurityMode.Encrypted
        builder.certificate_required = True
        builder.description = 'TLS'
        self.assertEqual(builder.description, 'TLS')

        option = builder.build()
        self.assertEqual(option.id, 'tls')
        self.assertEqual(option.port, 7422)
        self.assertEqual(option.security_mode, opendaq.SecurityMode.Encrypted)
        self.assertTrue(option.certificate_required)
        self.assertEqual(option.description, 'TLS')

        copy = opendaq.TransportOptionBuilderFromExisting(option)
        copy.port = 7500
        copied = copy.build()
        self.assertEqual(copied.port, 7500)
        self.assertEqual(copied.description, 'TLS')
        self.assertEqual(option.port, 7422)

    def test_builder_defaults(self):
        option = opendaq.TransportOptionBuilder('serial').build()
        self.assertEqual(option.port, -1)
        # SecurityMode.None cannot be written in Python: None is a keyword
        self.assertEqual(option.security_mode, getattr(opendaq.SecurityMode, 'None'))
        self.assertFalse(option.certificate_required)
        self.assertEqual(option.description, '')

        with self.assertRaises(RuntimeError):
            opendaq.TransportOptionBuilder('').build()

    def test_is_property_object(self):
        builder = opendaq.TransportOptionBuilder('tls')
        builder.port = 7422
        option = builder.build()

        self.assertEqual(option.get_property_value('Id'), 'tls')
        self.assertEqual(option.get_property_value('Port'), 7422)
        with self.assertRaises(RuntimeError):
            option.set_property_value('Port', 9000)
        self.assertEqual(option.port, 7422)

class TestDeviceAddConfig(opendaq_test.TestCase):

    def test_create_add_device_config(self):
        instance = opendaq.Instance()
        info = opendaq.DeviceInfoConfig('ref', 'daqref://device0')

        config = instance.create_add_device_config(info, 'daqref')
        self.assertEqual(config.device_type.id, 'daqref')
        self.assertEqual(config.settings_version, 2)

    def test_create_default_add_device_config_is_deprecated(self):
        instance = opendaq.Instance()
        with self.assertWarns(DeprecationWarning) as context:
            instance.create_default_add_device_config()

        self.assertEqual(str(context.warning), 'create_default_add_device_config is deprecated: Use create_add_device_config instead.')
        self.assertEqual(context.filename, __file__)

    def test_create_add_streaming_config_of_root_device(self):
        instance = opendaq.Instance()
        with self.assertRaises(RuntimeError):
            instance.create_add_streaming_config()

    def test_root_device(self):
        instance = opendaq.Instance()
        device = instance.root_device

        self.assertIsNone(device.add_device_config)
        self.assertEqual(len(device.available_streaming_types), 0)

if __name__ == '__main__':
    unittest.main()
