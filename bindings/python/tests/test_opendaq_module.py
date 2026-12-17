#!/usr/bin/env python

import opendaq_test
import opendaq
import unittest

class TestConnectionParams(opendaq_test.TestCase):

    def test_builder(self):
        config = opendaq.PropertyObject()
        config.add_property(opendaq.StringProperty(opendaq.String('Name'), opendaq.String('value'), opendaq.Boolean(True)))
        login_builder = opendaq.LoginParametersBuilder()
        login_builder.authentication_method = opendaq.AuthenticationMethod('Anonymous', {}, '')

        device_type = opendaq.DeviceType('OpenDAQNativeConfiguration', 'Native', '', None, 'daq.nd')

        builder = opendaq.ConnectionParamsBuilder()
        builder.component_type = device_type
        builder.connection_string = 'daq.nd://127.0.0.1:7443'
        builder.config = config
        builder.transport_option = opendaq.TransportOptionBuilder('tls').build()
        builder.login_parameters = login_builder.build()
        builder.port_explicit = True
        # A getter leaks a reference to an object Python still holds
        del config, login_builder

        self.assertEqual(builder.component_type.id, 'OpenDAQNativeConfiguration')
        self.assertEqual(builder.connection_string, 'daq.nd://127.0.0.1:7443')
        self.assertTrue(builder.config.has_property('Name'))
        self.assertEqual(builder.transport_option.id, 'tls')
        self.assertEqual(builder.login_parameters.authentication_method.id, 'Anonymous')
        self.assertTrue(builder.port_explicit)

        params = builder.build()
        self.assertEqual(params.component_type.id, 'OpenDAQNativeConfiguration')
        self.assertEqual(params.connection_string, 'daq.nd://127.0.0.1:7443')
        self.assertTrue(params.config.has_property('Name'))
        self.assertEqual(params.transport_option.id, 'tls')
        self.assertEqual(params.login_parameters.authentication_method.id, 'Anonymous')
        self.assertTrue(params.port_explicit)

class TestModule(opendaq_test.TestCase):

    def test_create_device2_and_create_streaming2(self):
        instance = opendaq.Instance()
        module = next(m for m in map(opendaq.IModule.cast_from, instance.module_manager.modules)
                      if m.module_info.id == 'ReferenceDevice')

        builder = opendaq.ConnectionParamsBuilder()
        builder.component_type = opendaq.IDeviceType.cast_from(module.available_device_types['daqref'])
        builder.connection_string = 'daqref://device0'
        params = builder.build()

        self.assertIsNotNone(module.create_device2(None, params))
        with self.assertRaises(RuntimeError):
            module.create_streaming2(params)

if __name__ == '__main__':
    unittest.main()
