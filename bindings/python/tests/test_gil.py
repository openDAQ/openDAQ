#!/usr/bin/env python

import opendaq_test
import os
import re
import subprocess
import sys
import tempfile
import textwrap
import unittest


# Python objects without an openDAQ equivalent are wrapped into a C++ PyObjectImpl.
# Releasing the last reference to such a wrapper from C++ while the GIL is released
# must not touch the Python reference count without re-acquiring the GIL.
# Without the GIL, debug builds of pybind11 abort the process (std::terminate), so each
# scenario runs in a separate interpreter and the test checks its exit code.
PREAMBLE = textwrap.dedent('''
    import opendaq

    class Foo:
        pass

    property_object = opendaq.PropertyObject()
    property_object.add_property(opendaq.ListProperty(
        opendaq.String('list'), opendaq.List(), opendaq.Boolean(True)))
''')


class TestGil(opendaq_test.TestCase):

    def run_scenario(self, code):
        env = dict(os.environ)
        env['PYTHONPATH'] = os.pathsep.join(filter(None, [os.getcwd()] + sys.path))
        result = subprocess.run([sys.executable, '-c', PREAMBLE + textwrap.dedent(code)],
                                capture_output=True, text=True, cwd=os.getcwd(), env=env, timeout=60)
        self.assertEqual(result.returncode, 0,
                         f'Scenario exited with {result.returncode}\nstdout:\n{result.stdout}\nstderr:\n{result.stderr}')
        return result.stdout

    def test_wrapped_py_object_released_during_unwind(self):
        out = self.run_scenario('''
            try:
                property_object.set_property_value('missing', Foo())
            except RuntimeError:
                print('raised')
        ''')
        self.assertIn('raised', out)

    def test_wrapped_py_object_released_on_overwrite(self):
        self.run_scenario('''
            property_object.set_property_value('list', [Foo()])
            property_object.set_property_value('list', [])
        ''')

    def test_wrapped_py_function_released_on_worker_thread(self):
        out = self.run_scenario('''
            import threading

            scheduler = opendaq.Scheduler(opendaq.Logger(opendaq.List(), opendaq.LogLevel.Info), 1)
            references_dropped = threading.Event()
            freed = threading.Event()
            freed_on_main = None

            class Callback:
                def __call__(self):
                    # Return only after Python dropped its references, so the worker holds the last one
                    references_dropped.wait()

                def __del__(self):
                    global freed_on_main
                    freed_on_main = threading.current_thread() is threading.main_thread()
                    freed.set()

            awaitable = scheduler.schedule_function(opendaq.Function(Callback()))
            references_dropped.set()
            # The worker can drop the task after wait_all returns, so wait for the release itself
            scheduler.wait_all()
            if freed.wait(10):
                print('freed on main thread' if freed_on_main else 'freed on worker thread')
        ''')
        self.assertIn('freed on worker thread', out)

    def test_scheduler_released_while_worker_releases_py_function(self):
        out = self.run_scenario('''
            import threading

            for _ in range(100):
                scheduler = opendaq.Scheduler(opendaq.Logger(opendaq.List(), opendaq.LogLevel.Info), 1)
                references_dropped = threading.Event()

                class Callback:
                    def __call__(self):
                        references_dropped.wait()

                awaitable = scheduler.schedule_function(opendaq.Function(Callback()))
                references_dropped.set()
                scheduler.wait_all()
                del awaitable
                # Joins the worker, which may still be releasing the last reference to the function
                del scheduler
            print('completed')
        ''')
        self.assertIn('completed', out)

    def test_scheduler_released_while_py_function_runs(self):
        out = self.run_scenario('''
            import time

            for _ in range(20):
                scheduler = opendaq.Scheduler(opendaq.Logger(opendaq.List(), opendaq.LogLevel.Info), 1)

                class Callback:
                    def __call__(self):
                        # Drops the GIL and needs it back to finish
                        time.sleep(0.01)

                awaitable = scheduler.schedule_function(opendaq.Function(Callback()))
                del awaitable
                # Joins the worker while the callback is still running
                del scheduler
            print('completed')
        ''')
        self.assertIn('completed', out)

    def test_worker_releases_py_object_at_exit(self):
        count = 200_000
        out = self.run_scenario(f'''
            import atexit
            import threading
            import time

            scheduler = opendaq.Scheduler(opendaq.Logger(opendaq.List(), opendaq.LogLevel.Info), 1)
            big = (1 << 6_000_000) - 1
            main_thread = threading.get_ident()
            released_on_worker = 0

            class Item:
                def __del__(self):
                    global released_on_worker
                    if threading.get_ident() != main_thread:
                        released_on_worker += 1

            class Callback:
                def __call__(self):
                    # The worker releases the wrapped items one by one
                    return [Item() for _ in range({count})]

            def hold_gil():
                deadline = time.monotonic() + 10
                while released_on_worker == 0 and time.monotonic() < deadline:
                    time.sleep(0.001)
                # Holds the GIL until Python starts finalizing
                big * big
                print('released on worker before exit:', released_on_worker, flush=True)

            awaitable = scheduler.schedule_function(opendaq.Function(Callback()))
            del awaitable
            atexit.register(hold_gil)
        ''')
        match = re.search(r'released on worker before exit: (\d+)', out)
        self.assertIsNotNone(match, out)
        # Otherwise the worker wasn't releasing objects when Python started finalizing
        self.assertTrue(0 < int(match.group(1)) < count, out)

    def test_worker_calls_py_function_at_exit(self):
        out = self.run_scenario('''
            import threading
            import time

            scheduler = opendaq.Scheduler(opendaq.Logger(opendaq.List(), opendaq.LogLevel.Info), 1)
            started = threading.Event()

            class Running:
                def __call__(self):
                    started.set()
                    # The main thread exits meanwhile and waits for this callback
                    time.sleep(1)
                    print('running completed', flush=True)

            class Pending:
                def __call__(self):
                    print('pending called', flush=True)

            running = scheduler.schedule_function(opendaq.Function(Running()))
            pending = scheduler.schedule_function(opendaq.Function(Pending()))
            started.wait()
        ''')
        self.assertIn('running completed', out)
        self.assertNotIn('pending called', out)

    def test_py_function_releases_py_object_at_exit(self):
        out = self.run_scenario('''
            import threading
            import time

            scheduler = opendaq.Scheduler(opendaq.Logger(opendaq.List(), opendaq.LogLevel.Info), 1)
            started = threading.Event()

            class Item:
                def __del__(self):
                    print('item released', flush=True)

            class Running:
                def __call__(self):
                    started.set()
                    # The main thread exits meanwhile and waits for this callback
                    time.sleep(1)
                    property_object.set_property_value('list', [Item()])
                    # Releases the wrapped item while Python waits for this callback
                    property_object.set_property_value('list', [])

            running = scheduler.schedule_function(opendaq.Function(Running()))
            started.wait()
        ''')
        self.assertIn('item released', out)

    def test_wrapped_py_object_released_in_module_teardown(self):
        with tempfile.TemporaryDirectory() as directory:
            path = os.path.join(directory, 'out.txt')
            # The file object must not reference the main module, or module teardown can't release it
            self.run_scenario(f'''
                f = open({path!r}, 'w')
                # Flushed only when the file object is released
                f.write('released')
                property_object.set_property_value('list', [f])
                del f
            ''')
            with open(path) as f:
                self.assertEqual(f.read(), 'released')

    def test_worker_releases_event_handler_at_exit(self):
        out = self.run_scenario('''
            import atexit
            import threading

            scheduler = opendaq.Scheduler(opendaq.Logger(opendaq.List(), opendaq.LogLevel.Info), 1)
            big = (1 << 6_000_000) - 1
            started = threading.Event()
            returned = False

            class Callback:
                def __call__(self):
                    global returned
                    started.set()
                    handlers = [opendaq.EventHandler(lambda sender, args: None) for _ in range(200_000)]
                    returned = True
                    # The worker releases the handlers one by one
                    return handlers

            def hold_gil():
                started.wait()
                # Holds the GIL until Python starts finalizing
                big * big
                print('callback returned before exit:', returned, flush=True)

            awaitable = scheduler.schedule_function(opendaq.Function(Callback()))
            del awaitable
            atexit.register(hold_gil)
        ''')
        # Otherwise the worker released the handlers before Python started finalizing
        self.assertIn('callback returned before exit: False', out)

    def test_remote_callable_calls_py_callable_in_same_process(self):
        out = self.run_scenario('''
            server_instance = opendaq.Instance()
            root_device = server_instance.root_device
            argument = opendaq.ArgumentInfo('value', opendaq.CoreType.ctInt)
            received = []

            root_device.add_property(opendaq.FunctionProperty(
                opendaq.String('sum'),
                opendaq.CallableInfo([argument, argument], opendaq.CoreType.ctInt, False),
                opendaq.Boolean(True)))
            root_device.set_property_value('sum', opendaq.Function(lambda a, b: a + b))
            root_device.add_property(opendaq.FunctionProperty(
                opendaq.String('receive'),
                opendaq.CallableInfo([argument], opendaq.CoreType.ctUndefined, False),
                opendaq.Boolean(True)))
            root_device.set_property_value('receive', opendaq.Procedure(received.append))

            server_type = opendaq.IServerType.cast_from(server_instance.available_server_types['OpenDAQNativeStreaming'])
            config = server_type.create_default_config()
            config.set_property_value('NativeStreamingPort', 7449)
            server_instance.add_server('OpenDAQNativeStreaming', config)

            client_instance = opendaq.Instance()
            device = client_instance.add_device('daq.nd://127.0.0.1:7449')

            # The server runs the Python callables on its own thread, which needs the GIL
            print('sum:', opendaq.IFunction.cast_from(device.get_property_value('sum'))(2, 3))
            opendaq.IProcedure.cast_from(device.get_property_value('receive'))(7)
            print('received:', received)
        ''')
        self.assertIn('sum: 5', out)
        self.assertIn('received: [7]', out)

    def test_py_thread_adds_data_while_time_reader_waits(self):
        out = self.run_scenario('''
            import threading

            mock = opendaq.MockSignal()
            stream_reader = opendaq.StreamReader(mock.signal)
            stream_reader.read(0)
            reader = opendaq.TimeStreamReader(stream_reader)

            timer = threading.Timer(0.2, mock.add_data, [[1.0, 2.0, 3.0]])
            timer.start()
            values, _ = reader.read_with_timestamps(3, timeout_ms=5000)
            timer.join()
            print('values:', values.tolist())
        ''')
        self.assertIn('values: [1.0, 2.0, 3.0]', out)

    def test_reader_created_or_destroyed_while_py_callback_holds_signal_lock(self):
        out = self.run_scenario('''
            import faulthandler
            import threading
            import time

            faulthandler.dump_traceback_later(20, exit=True)

            logger = opendaq.Logger([], opendaq.LogLevel.Warn)
            context = opendaq.Context(opendaq.Scheduler(logger, 1), logger, opendaq.TypeManager(), None, None, {}, {})
            signal = opendaq.Signal(context, None, 'signal', None)
            signal.add_property(opendaq.IntProperty(opendaq.String('value'), opendaq.Integer(0), opendaq.Boolean(True)))
            started = threading.Event()

            def on_write(sender, args):
                started.set()
                # Drops the GIL and needs it back to finish
                time.sleep(0.1)

            signal.get_on_property_value_write('value') + opendaq.EventHandler(on_write)

            readers = [opendaq.MultiReader2(opendaq.MultiReader2Params([signal]))]
            actions = [
                lambda: opendaq.StreamReader(signal),
                lambda: opendaq.TailReader(signal, 10),
                lambda: opendaq.BlockReader(signal, 10),
                lambda: opendaq.MultiReader([signal]),
                lambda: opendaq.PacketReader(signal),
                readers.clear,
            ]
            for value, action in enumerate(actions, 1):
                started.clear()
                writer = threading.Thread(target=signal.set_property_value, args=('value', value))
                writer.start()
                started.wait()
                action()
                writer.join()
            print('completed')
        ''')
        self.assertIn('completed', out)

    def test_container_releases_scheduler_while_py_function_runs(self):
        out = self.run_scenario('''
            import faulthandler
            import threading
            import time

            faulthandler.dump_traceback_later(20, exit=True)

            def add_to_list(scheduler):
                container = opendaq.List()
                container.append(scheduler)
                return container

            def add_to_dict(scheduler):
                container = opendaq.Dict()
                container['key'] = scheduler
                return container

            def add_to_dict_as_key(scheduler):
                container = opendaq.Dict()
                container[scheduler] = 0
                return container

            def add_to_event_queue(scheduler):
                handler = opendaq.QueuedEventHandler(lambda sender, args: None)
                opendaq.event_queue.enqueue_event(handler, scheduler, opendaq.EventArgs(0, opendaq.String('')))
                return opendaq.event_queue

            def set_item(key):
                return lambda container: container.__setitem__(key, 0)

            def delete_item(key):
                return lambda container: container.__delitem__(key)

            cases = [
                (add_to_list, set_item(0)),
                (add_to_list, delete_item(0)),
                (add_to_list, lambda container: container.clear()),
                (add_to_dict, set_item('key')),
                (add_to_dict, delete_item('key')),
                (add_to_dict, lambda container: container.clear()),
                (add_to_dict_as_key, lambda container: container.clear()),
                (add_to_event_queue, lambda container: container.process_events()),
                (add_to_event_queue, lambda container: container.clear()),
                (lambda scheduler: [scheduler.get_raw_interface()], lambda container: container.clear()),
            ]
            for add, release in cases:
                scheduler = opendaq.Scheduler(opendaq.Logger(opendaq.List(), opendaq.LogLevel.Info), 1)
                started = threading.Event()
                finished = threading.Event()

                def callback():
                    started.set()
                    # Drops the GIL and needs it back to finish
                    time.sleep(0.1)
                    finished.set()

                awaitable = scheduler.schedule_function(opendaq.Function(callback))
                del awaitable
                started.wait()
                container = add(scheduler)
                del scheduler
                # Joins the worker while the callback is still running
                release(container)
                print('joined:', finished.is_set())
        ''')
        self.assertEqual(out.count('joined: True'), 10, out)


if __name__ == '__main__':
    unittest.main()
