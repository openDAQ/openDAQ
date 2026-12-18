# Changes from 3.40 to 3.50

## Features

- [#1045](https://github.com/openDAQ/openDAQ/pull/1045) Implement ISynchronization and ISyncInterface
- [#1242](https://github.com/openDAQ/openDAQ/pull/1242) Implement IContext::getRootDevice
- [#1244](https://github.com/openDAQ/openDAQ/pull/1244) Static objects and object pool
- [#1258](https://github.com/openDAQ/openDAQ/pull/1258) Make device info the nested device property
- [#1262](https://github.com/openDAQ/openDAQ/pull/1262) A single server can advertise multiple discovery services.
- [#1251](https://github.com/openDAQ/openDAQ/pull/1251) TLS encrypted channel for the LT streaming module. With `EnableTlsStreamingPort` the server serves the secure channel alongside the plaintext one, registering both the `OpenDAQLTStreaming` and `OpenDAQLTStreamingSecure` capabilities and advertising the `_streaming-lt._tcp` and `_streaming-lts._tcp` mDNS services. Mutual TLS is enabled by default. The channel is opt-in: without `EnableTlsStreamingPort` the server behaves as before. It is opt-in at build time as well: see [#1278](https://github.com/openDAQ/openDAQ/pull/1278).
- [#1278](https://github.com/openDAQ/openDAQ/pull/1278) Building the TLS channel of the LT streaming modules is controlled by the new CMake option `OPENDAQ_ENABLE_WEBSOCKET_STREAMING_WITH_TLS`, off by default and on in the `full`, `package` and `simulator_package` presets. With it off the LT streaming modules are built without their OpenSSL dependency and the `daq.lts://` channel is absent. The option has no meaning for the legacy LT streaming modules (`DAQMODULES_LT_LEGACY_MODULES`) and is ignored there.
- [#1311](https://github.com/openDAQ/openDAQ/pull/1311) Add the `ScanOnAdd` option to skip the network scan on `addDevice`; tests wait for state instead of sleeping; declare `RESOURCE_LOCK` for parallel ctest; write a minidump on access violations.
- [#1361](https://github.com/openDAQ/openDAQ/pull/1361) Device types declare a kind with `setDeviceKind` on the device type builder. Root types can only be the root device, and Adapter and Mirrored types only sub-devices. Module load logs a message for each device type without a kind, and later releases raise its level.
- [#1360](https://github.com/openDAQ/openDAQ/pull/1360) Add `FunctionModuleAuthenticator`, a module authenticator that forwards `authenticateModuleBinary` to a function, so a custom authenticator can be written in any binding. The function returns a dictionary with the mandatory `BinaryValid` and `VendorKey` keys. Available in C, Python and .NET.
- [#1372](https://github.com/openDAQ/openDAQ/pull/1372) Ping discovered IPv6 addresses as well as IPv4 ones, without root or administrator rights where the operating system allows it.
- [#1389](https://github.com/openDAQ/openDAQ/pull/1389) Device, Function Block and Servers send their `ComponentType` objects over native. Server types have a new field `ServerKind`
- [#1389](https://github.com/openDAQ/openDAQ/pull/1389) Servers can own function blocks - they can be added/removed by applications.
- [#1401](https://github.com/openDAQ/openDAQ/pull/1401) Devices start in the Operation mode by default.
- [#1322](https://github.com/openDAQ/openDAQ/pull/1322) Add the `InputPolicy`, `Singleton` and `CommonSettingsTypeId` options to function block types: how their blocks create input ports, at most one instance per parent (enforced by the core), and common settings for nested blocks of another type.
- [#1397](https://github.com/openDAQ/openDAQ/pull/1397) Add the experimental `MultiReader2`, a reader that keeps equal-rate signals aligned on the main input's tick grid. It is set up through `configure` with an `IMultiReader2Params` object and returns one status per read, with each input's error. Under the `Exclude` error policy an erroring input is set aside until it is healthy again. The sync and memory limits can be overridden through `IMultiReader2Params::setAdditionalOptions`. Available in C, Python and .NET, where `MultiReader2<TValue>` reads into `TValue[][]` buffers. The existing `MultiReader` is unchanged.
- [#1397](https://github.com/openDAQ/openDAQ/pull/1397) The reference FB module's sum and power readers and the multi CSV recorder read through `MultiReader2`, on the header-only `ReaderFbBase` example base.
- [#1398](https://github.com/openDAQ/openDAQ/pull/1398) `createAddDeviceConfig` picks the default device type from the device's capabilities: native configuration first, else the first Mirrored type. The default streaming type is `Auto`: each device that streams on its own, nested devices under `MinHops` included, tries the types it advertises until one connects: the type linked to its device type, then native streaming, then the rest. The device also streams through a type that it advertises only after connecting. The device's add config keeps `Auto`. `addDevice` without a config uses the same defaults.
- [#1391](https://github.com/openDAQ/openDAQ/pull/1391) Device, streaming and server types, and server capabilities, list the transport options they support. A transport option is one way to connect: an id, a port, a security mode, whether a certificate is required, and a description. A capability gives its port either with `setPort` or through its options.
- [#1407](https://github.com/openDAQ/openDAQ/pull/1407) `createAddDeviceConfig` works on a remote device. A server at protocol 27 or later builds the config. For a server at protocol 19 to 26, the client builds it from the server's device types and the streaming types of its default add device config. Older servers fail with `OPENDAQ_ERR_SERVER_VERSION_TOO_LOW`.
- [#1422](https://github.com/openDAQ/openDAQ/pull/1422) Native devices are discovered with their transport options. The native server announces an mDNS service per transport option, `_opendaq-ns-ws._tcp` and `_opendaq-ns-wss._tcp`. The legacy `_opendaq-streaming-native._tcp` is deprecated: it is still announced for older clients, at the `ws` port and only while the plain channel is on. The native client joins the services of a device into one configuration and one streaming capability, with the options in the order of its types, so `ws` is the default when a device announces both. The connection info of a connected native device names the port of the connection. An mDNS service without a manufacturer or serial number is listed once with all its addresses instead of once per address.
- [#1439](https://github.com/openDAQ/openDAQ/pull/1439) The add device and add streaming configs hold the connection string of the device they were created for. The connection string given to `addDevice` and `addStreaming` can then be empty. A config without one is a template that can be used for several devices.
- [#1451](https://github.com/openDAQ/openDAQ/pull/1451) The native client connects over the transport option and the port of the transport config. The `Port` property of the native type configs is deprecated: a changed value is still the port to connect at, and the add fails when the transport config sets a different port. `IConnectionParams::getPortExplicit` tells a module whether the port of its transport option was set in the transport config.
- [#1455](https://github.com/openDAQ/openDAQ/pull/1455) Add the C++ helpers `DeviceTypeWithAuthenticationMethods` and `StreamingTypeWithAuthenticationMethods`, which build the type through the component type builder. There is no exported factory, so C code uses the builder.
- [#1457](https://github.com/openDAQ/openDAQ/pull/1457) Add the `Inherit` streaming selection. A device type with a linked streaming type, such as native, offers it and selects it by default, also for `addDevice` without a config: the streaming of the added device connects with the device's type config values, transport option, authentication method and login credentials. The other advertised streaming types are tried after it with their default configs.
- [#1459](https://github.com/openDAQ/openDAQ/pull/1459) Add the `NestedStreamingReuse` and `NestedStreamingFallback` settings to the add streaming options. The selected or inherited streaming config is used for the added device only. Nested devices that connect their own streaming connect the selected streaming type with the parts `NestedStreamingReuse` names: nothing (`Defaults`), the type config values and the transport option if they offer it (`Settings`, the default), or the type config values, the transport option, the authentication method and the credentials (`SettingsAndAuthentication`). With `NestedStreamingFallback` (on by default) they then try their other advertised streaming types with default configs. A legacy config selects `SettingsAndAuthentication`, and the fallback if it allows more than one prioritized protocol.
- [#1461](https://github.com/openDAQ/openDAQ/pull/1461) A remote add config on a server below protocol 27 offers only the settings the legacy form carries: no `NestedStreamingReuse` or `NestedStreamingFallback`, whose getters return the values the server enforces and whose setters fail with `OPENDAQ_ERR_NOT_SUPPORTED` for other values, and only the `UserNamePassword` method, whose credentials reach the server as the legacy `Username` and `Password`. `IAddDeviceConfig::getSettingsVersion` gives the version of the core settings a config supports: 1 for the legacy form, 2 for the current one.

## Python

- [#1346](https://github.com/openDAQ/openDAQ/pull/1346) Add a Synchronization tab to the Python GUI demo app: devices grouped by the reference domain at the start of their clock chain, an editable source, and the selected device's interfaces as cards with their mode, settings and statuses. The component tree shows a device's synchronization as a `Synchronization` row when it has an interface besides `InternalClock`, and its deprecated sync component as a `SyncComponent` row when that has any interface.
- [#1322](https://github.com/openDAQ/openDAQ/pull/1322) Expose the function block type options: the `FunctionBlockInputPolicy` enum and the read-only `IFunctionBlockType` properties `input_policy`, `singleton` and `common_settings_type_id`. `common_settings_type_id` is `None` when the type does not declare a common settings relationship. The options can only be read from Python, as the component type builder has no Python binding.
- [#1417](https://github.com/openDAQ/openDAQ/pull/1417) Build the Python wheels for 3.15, for Python 3.9 to 3.15. pybind11 is bumped to 3.1.0.

- [#1397](https://github.com/openDAQ/openDAQ/pull/1397) Add the experimental `daq.MultiReader2Params(inputs, **params)` and `daq.MultiReader2(params)`. `read(count)` returns numpy arrays with the ticks, times and status.

## Bug fixes

- [#1322](https://github.com/openDAQ/openDAQ/pull/1322) `IList::equals` no longer dereferences a null element when only one of the two lists holds `nullptr` at a position. The comparison crashed or returned the right answer depending on operand order; it is now symmetric and reports the lists as not equal. Structs compare their field values as lists, so this also fixes crashes when comparing structs with unassigned fields, such as a device type without a connection string prefix.
- [#1399](https://github.com/openDAQ/openDAQ/pull/1399) Harden the native server's connection accept path against slow, silent or malformed clients
- [#1349](https://github.com/openDAQ/openDAQ/pull/1349) Property getters take the object's lock, and nested property objects share their owner's lock, fixing crashes when properties are read while another thread adds, removes or reorders them
- [#1326](https://github.com/openDAQ/openDAQ/pull/1326) Fix an exception in a native streaming handler aborting the process; it is logged instead
- [#1326](https://github.com/openDAQ/openDAQ/pull/1326) Fix adding a sub-device failing when a property object class, enumeration or struct type of the same name is already registered on the client
- [#1326](https://github.com/openDAQ/openDAQ/pull/1326) Native client logs a warning when a type received from the server differs from the local definition
- [#1340](https://github.com/openDAQ/openDAQ/pull/1340) Saving and loading a setup no longer stores or restores the device user lock
- [#1327](https://github.com/openDAQ/openDAQ/pull/1327) Fix events not being synchronized: `removeHandler` and `clear` now wait for a handler running on another thread, and handlers are called without the event lock held
- [#1336](https://github.com/openDAQ/openDAQ/pull/1336) Config protocol client logs a child component that fails to apply the server's update
- [#1429](https://github.com/openDAQ/openDAQ/pull/1429) The configuration client removes the statuses that a server update no longer contains, such as those a restarted server no longer has. `IComponentStatusContainerPrivate::removeStatus` removes a status, in C++, C and Python. Adding and removing a status trigger the new `StatusAdded` and `StatusRemoved` core events, which clients from config protocol version 27 on receive and apply.
- [#1308](https://github.com/openDAQ/openDAQ/pull/1308) Fixes a deadlock between mDNS query answering and server removal
- [#1352](https://github.com/openDAQ/openDAQ/pull/1352) Fix process termination on mirrored signal teardown after a failed subscribe: a mirrored signal is marked as listened only once its subscribe succeeded, a failed teardown unsubscribe is logged instead of thrown, `ComponentImpl::remove` returns an error code instead of letting exceptions escape, and reader destructors no longer throw
- [#1352](https://github.com/openDAQ/openDAQ/pull/1352) A streaming unsubscribes the value signal even when its domain signal is no longer in the streaming, so the value signal does not stay subscribed after its reader is gone
- [#1305](https://github.com/openDAQ/openDAQ/pull/1305) Fix async races in native streaming shutdown process.
- [#1381](https://github.com/openDAQ/openDAQ/pull/1381) The native streaming client replaces its streaming and config callbacks as one set and runs every call on a copy, so replacing or resetting them no longer destroys a callback while it runs.
- [#1430](https://github.com/openDAQ/openDAQ/pull/1430) A streaming-only native device (`daq.ns`) reports in its device info's connection info the alternative address it reconnected over.
- [#1380](https://github.com/openDAQ/openDAQ/pull/1380) Raise the default native inactivity timeout from 1.5 s to 3 s, so a connection with the default 1 s heartbeat survives 2-3 missed heartbeats instead of 1.
- [#1304](https://github.com/openDAQ/openDAQ/pull/1304) Fix flaky test NativeDeviceModulesTest.GetConnectedClientsInfo by periodically polling instead of racing asynchronous events.
- [#1303](https://github.com/openDAQ/openDAQ/pull/1303) Stop the mDNS discovery server's service thread before an instance releases its root device. A request the thread was answering through the device could keep the device tree alive past the instance's destruction and then destroy the context from the service thread itself, which joined its own thread and terminated the process.
- [#1299](https://github.com/openDAQ/openDAQ/pull/1299) Fix a deadlock when a scheduler worker releases the last reference to the context: the scheduler no longer waits on its own thread while destroying the executor. Such a shutdown could also crash at process exit, with Taskflow's node pool destroyed under live workers, which is what made `test_audio_device_module` fail intermittently on the gcc-7 32-bit CI lane.
- [#1296](https://github.com/openDAQ/openDAQ/pull/1296) Module libraries are loaded with MSVC debug heap tracking off, so debug test runs no longer report their statics as memory leaks.
- [#1295](https://github.com/openDAQ/openDAQ/pull/1295) Fix an intermittent deadlock between `setOperationModeRecursive` and a sub-device's acquisition thread. The device tree lock taken while the operation mode changes no longer locks signals and input ports.
- [#1309](https://github.com/openDAQ/openDAQ/pull/1309) No longer throws `NotFound` on transport status change before connection statuses are published.
- [#1321](https://github.com/openDAQ/openDAQ/pull/1321) Take the property object's lock while serializing its values and local properties, so serialization no longer reads containers that a concurrent property write is modifying.
- [#1324](https://github.com/openDAQ/openDAQ/pull/1324) `setVisible` returns `OPENDAQ_IGNORED` and fires no `AttributeChanged` when the value is unchanged, as `setActive`, `setName` and `setDescription` already do.
- [#1350](https://github.com/openDAQ/openDAQ/pull/1350) The client no longer sends requests while applying a server update.
- [#1366](https://github.com/openDAQ/openDAQ/pull/1366) Components send their locked attributes to native configuration clients, so a client shows the same locked attributes as the device.
- [#1374](https://github.com/openDAQ/openDAQ/pull/1374) Error messages list the error-info chain from the newest error down to the root cause in every build, capped at 4 KiB, so release builds no longer hide the root cause behind added context.
- [#1374](https://github.com/openDAQ/openDAQ/pull/1374) An exception message containing `{` or `}` no longer turns into an `fmt::format_error`.
- [#1367](https://github.com/openDAQ/openDAQ/pull/1367) Fix a crash when a device's info or domain, or a component's name, description or visibility, is read while the config client applies a server update or a domain change.
- [#1387](https://github.com/openDAQ/openDAQ/pull/1387) Fix a process abort when a formatted error message is longer than 1024 bytes or its format string is malformed.
- [#1426](https://github.com/openDAQ/openDAQ/pull/1426) `daqBulkCreateDataPackets` aligns each packet's data to the requested `dataAlign`; it was aligned to 16 bytes only.
- [#1385](https://github.com/openDAQ/openDAQ/pull/1385) `JsonSerializedList::readInt` reads 64-bit integers instead of failing on values above the 32-bit range, and `readSerializedObject`, `readList` and `readString` move past a `null` item instead of returning it again on every call. Code that stepped over such a `null` with an extra `readObject` call has to drop that call.
- [#1402](https://github.com/openDAQ/openDAQ/pull/1402) Fix a deadlock in the native configuration server between sending core events and threads that change the device, and client calls that stalled until the request timeout when a server event arrived.
- [#1402](https://github.com/openDAQ/openDAQ/pull/1402) Fix a crash of the native streaming pseudo device when it is removed while its signals change.
- [#1402](https://github.com/openDAQ/openDAQ/pull/1402) Fix the property type that a client reports for properties with `onSelectionValuesRead` listeners.
- [#1386](https://github.com/openDAQ/openDAQ/pull/1386) Fix a hang when a native streaming client is destroyed: its transport thread is drained instead of stopped, and a connection attempt still in flight is closed (libNativeStreaming v1.0.23), so removing a device that is connecting or reconnecting to a host that does not answer no longer blocks.
- [#1386](https://github.com/openDAQ/openDAQ/pull/1386) The native inactivity timeout runs from the moment connection activity monitoring starts, so a peer that never sends anything after connecting is timed out like any other silent peer. Before, the timeout started with the first received frame.
- [#1428](https://github.com/openDAQ/openDAQ/pull/1428) The native client applies the configuration changes that the server sends while the client connects or reconnects, instead of dropping them with "Notification packet from server ignored".
- [#1428](https://github.com/openDAQ/openDAQ/pull/1428) After a native device reconnects over an alternative address, its device info's `configurationConnectionInfo` reports that address. The connection string stays the one the device was added with, so a saved configuration does not change.
- [#1428](https://github.com/openDAQ/openDAQ/pull/1428) The native configuration capability of a discovered device reports its port instead of -1.
- [#1428](https://github.com/openDAQ/openDAQ/pull/1428) A native client on Linux reconnects over the IPv6 alternative addresses of a device. It passed them to the resolver with brackets, which glibc does not resolve, and fell through to the next address.
- [#1411](https://github.com/openDAQ/openDAQ/pull/1411) Fix a streaming being destroyed on its own thread, and the process aborting, when it is released while it delivers packets
- [#1416](https://github.com/openDAQ/openDAQ/pull/1416) Fix a deadlock of the native server when a client disconnects while server threads send core events: the thread sending through the session no longer destroys the client's configuration server.
- [#1410](https://github.com/openDAQ/openDAQ/pull/1410) A component that inherits its lock shares its owner's mutex from construction, and every object that inherits a lock, nested property objects included, switches mutex when a strategy or owner above it changes. All lock getters of an object lock the same mutex, and recursive locking moves into the mutex (`IMutex::lockRecursive`, `IMutex::unlockRecursive`).
- [#1425](https://github.com/openDAQ/openDAQ/pull/1425) Fix a crash on Android when a module component locks its property object: the object's mutex is cast statically, as a `dynamic_cast` across shared libraries returned null there.
- [#1425](https://github.com/openDAQ/openDAQ/pull/1425) A device that several client modules discover is visible when any of them reports it visible; the first module's `hidden` flag no longer decides.
- [#1425](https://github.com/openDAQ/openDAQ/pull/1425) `update()` and `loadConfiguration` call `activeChanged()` and `visibleChanged()` when they change Active or Visible, so a module that overrides these methods is notified. No attribute core events are sent during an update, which ends with `ComponentUpdateEnd`.
- [#1397](https://github.com/openDAQ/openDAQ/pull/1397) Fix a race between `IInputPort::setListener` and a packet notification running on another thread: the listener is swapped atomically and the previous one is released only once no thread is still reading it.
- [#1434](https://github.com/openDAQ/openDAQ/pull/1434) Fix server memory growth on component update in native streaming

## Misc

- [#1376](https://github.com/openDAQ/openDAQ/pull/1376) Fix the package build on macOS runners with OpenSSL 4, and when Apache's mirrors fail to serve Thrift
- [#1339](https://github.com/openDAQ/openDAQ/pull/1339) Publish the core stagings tagged by the run that published them, with the revision on every package.
- [#1343](https://github.com/openDAQ/openDAQ/pull/1343) Test the oldest and newest supported compilers on the newest GitHub runners (Visual Studio 2026, Ubuntu 26.04, macOS 27).
- [#1323](https://github.com/openDAQ/openDAQ/pull/1323) Fix classifier FB flaky tests
- [#1313](https://github.com/openDAQ/openDAQ/pull/1313) Bump libNativeStreaming to v1.0.21 (precompiled headers and unity builds).
- [#1251](https://github.com/openDAQ/openDAQ/pull/1251), [#1269](https://github.com/openDAQ/openDAQ/pull/1269), [#1278](https://github.com/openDAQ/openDAQ/pull/1278) OpenSSL (>= 1.1.1) is a build dependency of the SDK when `OPENDAQ_ENABLE_WEBSOCKET_STREAMING_WITH_TLS` is on. Unlike most other dependencies it is not fetched automatically and has to be installed on the host system: `libssl-dev` on Debian/Ubuntu (`libssl-dev:i386` for 32-bit builds), `openssl-devel` on RHEL-based distributions. The build documentation and all CI, packaging and docs jobs were updated accordingly.
- [#1307](https://github.com/openDAQ/openDAQ/pull/1307) Precompiled headers and unity builds through opendaq-cmake-utils v1.1.0, on by default.
- [#1310](https://github.com/openDAQ/openDAQ/pull/1310) Provide `OPENDAQ_PACKAGE_VERSION` through a generated header. Use `/MP` for VS CI jobs.
- [#1265](https://github.com/openDAQ/openDAQ/pull/1265) Publish the SDK staging weekly. Add ARM Linux and manylinux CI runners and pin the compilers.
- [#1318](https://github.com/openDAQ/openDAQ/pull/1318) Runs the discovery-free device module tests as four gtest shards on separate ports so ctest can run them in parallel.
- [#1342](https://github.com/openDAQ/openDAQ/pull/1342) Skip the macOS CI tests only on macOS instead of on every clang build.
- [#1368](https://github.com/openDAQ/openDAQ/pull/1368) The native streaming server's read loop no longer looks up every subscribed signal by global ID on each polling cycle, lowering its CPU load with many subscribed signals.
- [#1386](https://github.com/openDAQ/openDAQ/pull/1386) Reduce the native streaming client's cost per received packet: a packet buffer is received into one allocation, received packets reach the processing thread in bursts, and session inactivity is checked from a timestamp instead of re-arming a timer on every read.
- [#1386](https://github.com/openDAQ/openDAQ/pull/1386) Bump libNativeStreaming to v1.0.23.
- [#1397](https://github.com/openDAQ/openDAQ/pull/1397) RTGen: add the `bufferArray(param, count)` attribute for `void**` buffer arrays.

## Required application changes

### [#1361](https://github.com/openDAQ/openDAQ/pull/1361) Device types limit where a device can be added

`setRootDevice` and `createDevice` without a parent reject Adapter and Mirrored device types, and `addDevice` rejects Root types, with `OPENDAQ_ERR_INVALIDPARAMETER`.
Setting the reference device as the root with `daqref://` now fails, so existing code and config files that do this break.
Use `daqref.root://` instead, also in `RootDevice.ConnectionString` of config files.

### [#1398](https://github.com/openDAQ/openDAQ/pull/1398) `General.PrimaryAddressType` is a preference

A set `General.PrimaryAddressType` orders the addresses, the preferred type first, instead of dropping those of the other type.
A reachable address comes before an unreachable one of the preferred type.

### [#1398](https://github.com/openDAQ/openDAQ/pull/1398) `daq://` prefers IPv4 addresses

A blank `General.PrimaryAddressType`, the default, now prefers IPv4 on `daq://`, also for an add without a config.
Before, `daq://` connected to the first address the device lists, which could be IPv6.

### [#1398](https://github.com/openDAQ/openDAQ/pull/1398) A legacy config connects another allowed streaming protocol

`General.PrioritizedStreamingProtocols` defaults to `OpenDAQNativeStreaming` alone.
When no prioritized protocol is loaded and allowed, `addDevice` picks a protocol with the new streaming protocol selection logic. This can lead to an existing `addDevice` call producing a device with attached streaming, where it had none before.
Set `General.AutomaticallyConnectStreaming` to false to add a device without streaming.

### [#1327](https://github.com/openDAQ/openDAQ/pull/1327) Event handler removal waits for running handlers

`IEvent::removeHandler` and `IEvent::clear` now return only once the removed handlers are no longer running on another thread. Don't call them while holding a lock that such a handler needs, or the call waits forever.

`daq::RecursiveMutex` was removed from `coretypes/utility_sync.h`. Use `std::recursive_mutex` or `daq::mutex` instead.

### [#1349](https://github.com/openDAQ/openDAQ/pull/1349) Property getters take the object's lock

`getProperty`, `hasProperty`, `getAllProperties`, `getVisibleProperties` and `clone` now take the object's recursive lock, so they wait while another thread holds it (an `addDevice` on the parent, a slow write handler).

Nested property objects share their owner's lock, so a handler on a nested object runs under the owning component's lock. To keep a separate lock, set `LockingStrategy::OwnLock` before the object is assigned; clones keep the strategy.

### [#1360](https://github.com/openDAQ/openDAQ/pull/1360) Module authenticator errors fail module loading

The module manager no longer ignores the error code returned by `IModuleAuthenticator::authenticateModuleBinary`. A failure code aborts loading of the module and is returned to the caller with the authenticator's error message.

### [#1045](https://github.com/openDAQ/openDAQ/pull/1045) ISynchronization replaces ISyncComponent

- `UsesOffset`, `IReferenceDomainInfo::getUsesOffset` and `IReferenceDomainInfoBuilder::setUsesOffset`/`getUsesOffset` are removed in C++, C, Python and .NET; `getReferenceDomainIds` lists the reference domains instead.
- The reference device reports the reference domain ID `internal:openDAQ_<serial>` instead of `openDAQ_<serial>`, the simulator device `internal:<localId>` instead of `<localId>`, and both report the time protocol `Utc`.
- The reference device's deprecated `SyncComponent` holds no interfaces; `IDevice::getSynchronization` replaces it.
- Calls to `getSyncComponent` and the `SyncComponentPtr` methods produce deprecation warnings, which fail builds that treat warnings as errors.
- Python: the `opendaq.SyncComponent` argument `parse_failed_exception` is renamed to `parent`.
- Clients built before this change cannot add a device that exposes `ISynchronization`, which includes the reference and simulator devices.

### [#1389](https://github.com/openDAQ/openDAQ/pull/1389) Loading a setup restores existing servers

`loadConfiguration` now restores the saved attributes, properties and function blocks of servers that already exist; it does not add or remove servers. Setups saved by earlier versions already contain the server settings, so loading them now applies those settings too.

### [#1397](https://github.com/openDAQ/openDAQ/pull/1397) Reference reader blocks read through MultiReader2

- `RefFBModulePowerReader` no longer has the `TickOffsetToleranceUs` property, and `RefFBModuleSumReader` and the multi CSV recorder no longer have the `ReaderNotificationMode` creation config property.
- `RefFBModulePowerReader` uses the voltage input as the main input and is in error when the voltage signal has a unit other than volts. Its output starts at the first sample the inputs have in common.
- `RefFBModuleSumReader` sets aside an input it can't use and keeps summing the rest. A port whose signal disconnects is removed.

### [#1407](https://github.com/openDAQ/openDAQ/pull/1407) A remote device's add config is an `IAddDeviceConfig`

On a client connected with protocol 27 or later, `IComponentPrivate::getComponentConfig` of a remote device that its server added through the module manager returns an `IAddDeviceConfig`, not the old three-section config.
Read its values through the `IAddDeviceConfig` getters instead of property names.

### [#1439](https://github.com/openDAQ/openDAQ/pull/1439) Connection strings are parsed more strictly

The value of a connection string option is plain text, converted to the type of the property that it sets.
It is no longer evaluated as an expression, so lists, references, units and arithmetic don't work.
Text needs no quotes, but a pair of single or double quotes around a value is still removed.

`addDevice` fails with `OPENDAQ_ERR_INVALIDPARAMETER` when the connection string has no `://` or no address after it.
Before, such a string was passed to the module with that prefix.

## Required module changes

### [#1352](https://github.com/openDAQ/openDAQ/pull/1352) A public value signal cannot have a private domain signal

`setDomainSignal` returns `OPENDAQ_ERR_INVALIDPARAMETER` when the signal is public and the domain signal is private, and `setPublic` returns it for either change that would create that pair. Make the domain signal public, or the value signal private. Such value signals could not subscribe over native streaming before this change; a client connected to an older server that still serves the pair subscribes the value signal alone and logs a warning.

### [#1327](https://github.com/openDAQ/openDAQ/pull/1327) Event handler removal waits for running handlers

`IEvent::removeHandler` and `IEvent::clear` now return only once the removed handlers are no longer running on another thread. Don't call them while holding a lock that such a handler needs, or the call waits forever.

`daq::RecursiveMutex` was removed from `coretypes/utility_sync.h`. Use `std::recursive_mutex` or `daq::mutex` instead.

### [#1349](https://github.com/openDAQ/openDAQ/pull/1349) Property getters take the object's lock

`getProperty`, `hasProperty`, `getAllProperties`, `getVisibleProperties` and `clone` now take the object's recursive lock. Under the non-recursive `getLockGuard` use the `NoLock` variants. Under another mutex, such as the acquisition lock, they take the property lock second, which inverts the order of a write handler that takes that mutex under the property lock; read property metadata before taking the acquisition lock.

Nested property objects share their owner's lock, so a handler on a nested object runs under the owning component's lock. To keep a separate lock, set `LockingStrategy::OwnLock` before the object is assigned; clones keep the strategy.

### [#1366](https://github.com/openDAQ/openDAQ/pull/1366) Lock component attributes during construction

Lock attributes when the component is constructed. After that, unlock an attribute only briefly to apply an internal change, and lock it again right after. Locking or unlocking does not trigger a core event, so locks changed later do not reach connected clients.

### [#1367](https://github.com/openDAQ/openDAQ/pull/1367) Component and device getters take the component's lock

`getName`, `getDescription`, `getVisible`, `IDevice::getInfo` and `IDevice::getDomain` now take the component's recursive lock. Don't call them on the same component while holding `getAcquisitionLock` or `getUniqueLock`: those lock the same mutex without the re-entry check, and the call blocks forever.

### [#1045](https://github.com/openDAQ/openDAQ/pull/1045) ISynchronization replaces ISyncComponent

- `IDevice` implementations not derived from `GenericDevice` implement `getSynchronization`.
- Modules that set `UsesOffset` remove it and set `ReferenceDomainIds`.
- `IReferenceDomainInfo::getReferenceDomainIds` takes the interface slot of the removed `getUsesOffset`; modules built against older headers must be rebuilt.

### [#1401](https://github.com/openDAQ/openDAQ/pull/1401) Devices start in the Operation mode by default

A device that does not override `onGetAvailableOperationModes` lists `Operation` as its only mode instead of `SafeOperation`. A device that lists `Operation` and does not override `onGetDefaultOperationMode` starts in `Operation` instead of `SafeOperation`; override `onGetDefaultOperationMode` to keep starting in `SafeOperation`. A device that does not list `Operation` still starts in `SafeOperation`.

### [#1322](https://github.com/openDAQ/openDAQ/pull/1322) Function block type options

`IFunctionBlockType` and `IComponentTypeBuilder` each gained new methods. Interface IDs in openDAQ are derived
from the interface name alone, so a module built against an older SDK still passes `queryInterface` while its
vtable is missing the new slots. Modules must be rebuilt against this SDK version.

Modules that construct function block types through the `FunctionBlockType()` factory or `FunctionBlockTypeBuilder()`
need no source changes; the defaults (`Unspecified`, `False`, unassigned) preserve the previous behaviour. Any module that
implements `IFunctionBlockType` itself must add `getInputPolicy`, `getSingleton` and `getCommonSettingsTypeId`.

The serialized form stays compatible in both directions: a newer SDK reading an older payload falls back to the
defaults, and an older SDK reading a newer payload ignores the three new keys. Note that an older peer therefore
drops the values silently - it will not enforce a `Singleton` constraint declared by a newer server. The input policy is
serialized as an integer; a value this SDK version does not know is read as `Unspecified`.

Building a type with an input policy outside of `FunctionBlockInputPolicy` fails with `OPENDAQ_ERR_INVALIDPARAMETER`, and an
empty `CommonSettingsTypeId` is stored as unassigned. The options are also fields of the `FunctionBlockType` struct (the input
policy as an `Int`), so they are visible through `IStruct` and take part in equality: two types that differ only in their
options do not compare equal.

The `Singleton` flag is enforced by the function blocks folder of devices, servers and function blocks: adding a function block
of a singleton type to a folder that already holds an instance of that type fails with `OPENDAQ_ERR_ALREADYEXISTS`. The
check runs under the folder's lock together with the addition, so it covers concurrent additions, and function blocks
that modules add themselves with `addNestedFunctionBlock` or `createAndAddNestedFunctionBlock`. `addFunctionBlock` also
checks the flag before calling `onAddFunctionBlock`, so module code does not create an instance that would be refused.
Modules must create function block instances with the same type, including its flags, that they advertise through
`onGetAvailableFunctionBlockTypes`: the check reads the types of the instances, so an instance created with a separately
built type that lacks the flag is not counted. Loading a configuration that holds a second instance of a singleton type
skips that instance with a warning, also on devices reached through the config protocol.

### [#1398](https://github.com/openDAQ/openDAQ/pull/1398) A device stores its add config as an `IAddDeviceConfig`

`IComponentPrivate::getComponentConfig` of a device added through the module manager now returns an `IAddDeviceConfig`, not the old three-section config.
Read its values through the `IAddDeviceConfig` getters instead of property names.

### The module manager creates devices and streamings through `createDevice2` and `createStreaming2`

- The module manager no longer calls `IModule::createDevice` or `IModule::createStreaming`.
- `IModule` implementations not derived from `Module` implement `createDevice2` and `createStreaming2`.
- Modules that override `createDevice` or `createStreaming` of `Module` override `onCreateDevice2` or `onCreateStreaming2` instead.
- Code that calls `createDevice2` or `createStreaming2` directly sets the component type with `IConnectionParamsBuilder::setComponentType`.
  `Module` rejects parameters whose type, prefix, transport option or authentication method the module's type doesn't have.
- `Module::createDevice` fails with `OPENDAQ_ERR_INVALIDPARAMETER` when no device type of the module matches the prefix of the connection string, as `createStreaming` already did.

### [#1439](https://github.com/openDAQ/openDAQ/pull/1439) Streaming modules get the connection string without its options

The options of a connection string given to `addStreaming` set the properties of the same name in the Streaming type's config, as they do for `addDevice`.
Other options are ignored, and the module gets the connection string without any options.
A module that read options from the connection string adds them to the default config of its Streaming type and reads them from the config.

### Devices that support streaming implement `createAddStreamingConfig`

A device that implements `addStreaming` but isn't derived from `MirroredDeviceBase` also overrides `onCreateAddStreamingConfig`.
Forward it to `IModuleManagerUtils::createAddStreamingConfig` with the device as the owner, as `MirroredDeviceBase` does.
Otherwise `IDevice::createAddStreamingConfig` fails with `OPENDAQ_ERR_NOT_SUPPORTED`, and so does `IModuleManagerUtils::createStreaming` with the device as the owner and no config.

## Interface API changes

### New interfaces

```diff
+ [interface] ISynchronization
+ [interface] ISynchronizationPrivate
+ [interface] ISyncInterface
+ [interface] ISyncInterfaceInternal
+ [enum] SyncMode, SyncSourceStatus, SyncRoleStatus
+ [enum] ServerKind
+ [interface] IMultiReader2
+ [interface] IMultiReader2Params
+ [interface] IMultiReader2Status
+ [interface] IMultiReader2InputStatus
+ [enum] MultiReader2ErrorPolicy, MultiReader2InputError
+ [interface] ITransportOption
+ [interface] ITransportOptionBuilder
+ [interface] IAddTransportConfig
+ [enum] SecurityMode
+ [interface] IConnectionParams
+ [interface] IConnectionParamsBuilder
```

### Removed interfaces

### Modified interfaces

#### `IDevice`
```diff
+ IDevice::getSynchronization(ISynchronization** sync);
+ IDevice::createAddDeviceConfig(IAddDeviceConfig** config, IDeviceInfo* info, IString* prefix = nullptr);
+ IDevice::createAddStreamingConfig(IAddStreamingConfig** config, IString* connectionString = nullptr);
```

#### `IReferenceDomainInfo`
```diff
- IReferenceDomainInfo::getUsesOffset(UsesOffset* usesOffset);
+ IReferenceDomainInfo::getReferenceDomainIds(IList** referenceDomainIds);
```

#### `IReferenceDomainInfoBuilder`
```diff
- IReferenceDomainInfoBuilder::setUsesOffset(UsesOffset usesOffset);
- IReferenceDomainInfoBuilder::getUsesOffset(UsesOffset* usesOffset);
+ IReferenceDomainInfoBuilder::setReferenceDomainIds(IList* referenceDomainIds);
+ IReferenceDomainInfoBuilder::getReferenceDomainIds(IList** referenceDomainIds);
```

#### `Context`
```diff
+ IContext::getRootDevice(IBaseObject** device);
```

#### `IContextInternal`
```diff
+ IContextInternal::setRootDevice(IBaseObject* device);
```

#### `IPropertyObjectInternal`
```diff
+ IPropertyObjectInternal::getPropertyNoLock(IString* propertyName, IProperty** property);
+ IPropertyObjectInternal::getAllPropertiesNoLock(IList** properties);
+ IPropertyObjectInternal::hasPropertyNoLock(IString* propertyName, Bool* hasProperty);
+ IPropertyObjectInternal::getVisiblePropertiesNoLock(IList** properties);
```

#### `IServerCapability`
```diff
+ IServerCapability::getAvailableTransportOptions(IDict** transportOptions);
```

#### `IServerCapabilityConfig`
```diff
+ IServerCapabilityConfig::setAvailableTransportOptions(IDict* transportOptions);
```

#### `IModule`
```diff
+ IModule::createDevice2(IDevice** device, IComponent* parent, IConnectionParams* params);
+ IModule::createStreaming2(IStreaming** streaming, IConnectionParams* params);
```

#### `IServer`
```diff
+ IServer::getServerType(IServerType** type);
+ IServer::getFunctionBlocks(IList** functionBlocks, ISearchFilter* searchFilter = nullptr);
+ IServer::getAvailableFunctionBlockTypes(IDict** functionBlockTypes);
+ IServer::addFunctionBlock(IFunctionBlock** functionBlock, IString* typeId, IPropertyObject* config = nullptr);
+ IServer::removeFunctionBlock(IFunctionBlock* functionBlock);
```

#### `IServerType`
```diff
+ IServerType::getServerKind(ServerKind* kind);
```

#### `IComponentType`
```diff
+ IComponentType::getAvailableTransportOptions(IDict** transportOptions);
```

#### `IComponentTypeBuilder`
```diff
+ IComponentTypeBuilder::setAvailableTransportOptions(IDict* transportOptions);
+ IComponentTypeBuilder::getAvailableTransportOptions(IDict** transportOptions);
+ IComponentTypeBuilder::setServerKind(ServerKind kind);
+ IComponentTypeBuilder::getServerKind(ServerKind* kind);
+ IComponentTypeBuilder::setInputPolicy(FunctionBlockInputPolicy policy);
+ IComponentTypeBuilder::getInputPolicy(FunctionBlockInputPolicy* policy);
+ IComponentTypeBuilder::setSingleton(Bool singleton);
+ IComponentTypeBuilder::getSingleton(Bool* singleton);
+ IComponentTypeBuilder::setCommonSettingsTypeId(IString* typeId);
+ IComponentTypeBuilder::getCommonSettingsTypeId(IString** typeId);
```

#### `IComponentTypePrivate`
```diff
+ IComponentTypePrivate::serializeWithoutDefaultConfig(ISerializer* serializer);
```

#### `IFunctionBlockType`
```diff
+ IFunctionBlockType::getInputPolicy(FunctionBlockInputPolicy* policy);
+ IFunctionBlockType::getSingleton(Bool* singleton);
+ IFunctionBlockType::getCommonSettingsTypeId(IString** typeId);
```

#### `IComponentStatusContainerPrivate`
```diff
+ IComponentStatusContainerPrivate::removeStatus(IString* name);
```

#### `CoreEventId`
```diff
+ CoreEventId::StatusRemoved = 200
+ CoreEventId::StatusAdded = 210
```
