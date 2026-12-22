# Changes from 3.40 to 3.50

Each entry describes what a change brings. The linked pull requests hold the details, the API changes and the usage examples.

## Features

### Device connection rework ([#1446](https://github.com/openDAQ/openDAQ/pull/1446))

Adds one typed config for adding a device or a streaming connection (`IAddDeviceConfig`, `IAddStreamingConfig`), an authentication API with credential providers, and transport options with an optional TLS channel for the native protocols. Modules create devices through `createDevice2`, which receives the resolved transport option and credentials. Legacy add configs and `Username`/`Password` type configs keep working. The pull request description holds the overview and usage examples.

- [#1361](https://github.com/openDAQ/openDAQ/pull/1361) Device types declare whether they create a root device, an adapter to hardware that doesn't run openDAQ, or a mirror of a remote openDAQ device. The kind limits where a device can be added, so that a wrong use fails with a clear error.
- [#1370](https://github.com/openDAQ/openDAQ/pull/1370), [#1398](https://github.com/openDAQ/openDAQ/pull/1398), [#1407](https://github.com/openDAQ/openDAQ/pull/1407), [#1439](https://github.com/openDAQ/openDAQ/pull/1439) Add `IAddDeviceConfig` and `IAddStreamingConfig`, typed configs that hold everything needed to add a device or streaming: the device type, connection string, streaming, authentication and transport. They replace the untyped config with its `General`, `Device` and `Streaming` sections, and the untyped config keeps working. The typed configs can also be used to add devices on a remote device.
- [#1359](https://github.com/openDAQ/openDAQ/pull/1359), [#1418](https://github.com/openDAQ/openDAQ/pull/1418) Automatic streaming connects one streaming source for each device instead of one per protocol. By default, the device picks a streaming type that it advertises and that connects, so streaming also works for devices and gateways where the preferred protocol is not available.
- [#1457](https://github.com/openDAQ/openDAQ/pull/1457) Add the `Inherit` streaming selection, which connects the streaming of a device with the settings, transport option and credentials of the device connection, so that they are set only once. It is the default for device types that have a linked streaming type, such as native.
- [#1459](https://github.com/openDAQ/openDAQ/pull/1459) Add the `NestedStreamingReuse` and `NestedStreamingFallback` streaming options for the devices below a gateway. They set which parts of the selected streaming config these devices use to connect their own streaming, and whether they may connect another streaming type. By default they use the settings but not the credentials, so the credentials are sent only to the added device.
- [#1461](https://github.com/openDAQ/openDAQ/pull/1461) An add config created on a gateway that runs an openDAQ version before 3.50 offers only the settings that the gateway supports, and a user name and password set in it reach the gateway. `IAddDeviceConfig::getSettingsVersion` tells an application which settings a config supports.
- [#1357](https://github.com/openDAQ/openDAQ/pull/1357), [#1394](https://github.com/openDAQ/openDAQ/pull/1394), [#1404](https://github.com/openDAQ/openDAQ/pull/1404) Add an authentication API for devices and streamings. Each device and streaming type declares the authentication methods it supports, such as a user name and password or a key file, and the application supplies the credentials in the add config or through one credential provider for the whole instance.
- [#1396](https://github.com/openDAQ/openDAQ/pull/1396) Add `FunctionCredentialProvider`, so that an application can supply credentials from a plain function, for example to show its own login dialog. It is also available in Python.
- [#1391](https://github.com/openDAQ/openDAQ/pull/1391), [#1422](https://github.com/openDAQ/openDAQ/pull/1422) Devices and servers list the ways to connect to them, such as plain or encrypted, with the port and security of each. Clients see these transport options when they discover a device and can select one before connecting.
- [#1412](https://github.com/openDAQ/openDAQ/pull/1412) Add TLS encryption to the native configuration and streaming protocols. The server can offer an encrypted channel next to the plain one or on its own, and it is turned on in the server config.
- [#1446](https://github.com/openDAQ/openDAQ/pull/1446) After an add with a discovered device, the device's add config keeps the transport option it connected over, so a saved setup connects over the same option on load, even if the device no longer advertises it. The port keeps following the device, and the port used last is the fallback when the device isn't discovered on load.
- [#1435](https://github.com/openDAQ/openDAQ/pull/1435) Add `createDevice2` and `createStreaming2`, a new entry point for modules that create devices and streamings. All connection parameters are in one `IConnectionParams` object, which gives modules access to the selected transport option and the credentials. Modules that use the existing methods keep working.
- [#1455](https://github.com/openDAQ/openDAQ/pull/1455) Add the C++ helpers `DeviceTypeWithAuthenticationMethods` and `StreamingTypeWithAuthenticationMethods`, with which a module declares the authentication methods of its device and streaming types. C modules use the component type builder.

### Connecting to devices

- [#1311](https://github.com/openDAQ/openDAQ/pull/1311) Add the `ScanOnAdd` option. Turning it off makes `addDevice` faster by skipping the network scan, which suits applications that already know the address of the device. It is set in the add config for one device, or with `ModuleManager.ScanOnAdd` for the whole instance.
- [#1372](https://github.com/openDAQ/openDAQ/pull/1372) Added IPv6 ping and removed root privilages for connection wherever possible. Devices that are reachable only over IPv6 get a working connection string.
- [#1251](https://github.com/openDAQ/openDAQ/pull/1251), [#1278](https://github.com/openDAQ/openDAQ/pull/1278) Add TLS encryption to LT streaming as its `wss` transport option, next to the plain `ws`. The server offers it when `EnableTlsTransport` is set, and a client selects it with the `wss` transport option. The channel encrypts but does not authenticate either side.
- [#1464](https://github.com/openDAQ/openDAQ/pull/1464) LT devices are discovered with their transport options, as native devices are since #1422. The LT server announces an mDNS service per transport option, `_opendaq-lt-ws._tcp` and `_opendaq-lt-wss._tcp`, and still announces the legacy `_streaming-lt._tcp` for older clients.
- [#1262](https://github.com/openDAQ/openDAQ/pull/1262) Server capabilities can group protocols that are variants of one another, such as the plain and TLS transports of one protocol, and state a security level for each.

### Signals and readers

- [#1397](https://github.com/openDAQ/openDAQ/pull/1397) Add the experimental `MultiReader2`, a rework of the multi reader that is intended to replace `MultiReader`, with a focus on stability, performance and usability. It is set up with one params object, every read reports the state and error of each input, and a failing input can be set aside while the others are still read. `MultiReader` is unchanged.
- [#1220](https://github.com/openDAQ/openDAQ/pull/1220) Add `ISignal::getLastValueWithTimestamp`, which returns the last value of a signal together with its time in microseconds since the UNIX epoch. Applications can show current values with their time without creating a reader.

### Devices, function blocks and servers

- [#1045](https://github.com/openDAQ/openDAQ/pull/1045) Add `ISynchronization` and `ISyncInterface`, a new API to see and configure how a device synchronizes its clock. It shows the available sources, such as the internal clock or PTP, lets the user select one, and reports the status of each. It replaces `ISyncComponent`, which is deprecated.
- [#1389](https://github.com/openDAQ/openDAQ/pull/1389) Servers can have their own function blocks, which applications add and remove locally or from a remote client, `ServerKind` field was added. Server settings were already saved with a setup and are now also restored when it is loaded.
- [#1389](https://github.com/openDAQ/openDAQ/pull/1389) Clients get the complete types of remote devices, function blocks and servers, with their name and description, instead of a placeholder built from the type ID. Server types also declare whether they mirror the openDAQ tree, adapt it to another protocol or only stream data.
- [#1322](https://github.com/openDAQ/openDAQ/pull/1322) Function block types describe how their blocks are used, so that applications can present them correctly: how input ports are created, whether only one instance is allowed, and whether the block holds common settings for nested blocks. The limit of one instance is enforced by the core.
- [#1401](https://github.com/openDAQ/openDAQ/pull/1401) Devices start in the `Operation` mode by default instead of `SafeOperation`, so a device that supports it is ready to use without changing the mode.
- [#1429](https://github.com/openDAQ/openDAQ/pull/1429) Component statuses can be removed as well as added, and connected clients are notified of both. Clients no longer show statuses that a restarted device doesn't have.

### Module development

- [#1360](https://github.com/openDAQ/openDAQ/pull/1360) Add `FunctionModuleAuthenticator`, so that an application can decide with a plain function which modules may be loaded, in C++, C, Python or .NET. An error returned by a module authenticator now stops the module from loading.
- [#1242](https://github.com/openDAQ/openDAQ/pull/1242) Add `IContext::getRootDevice`, which gives components access to the root device without walking up the tree.

## Performance

- [#1259](https://github.com/openDAQ/openDAQ/pull/1259) Sending and reading packets takes no locks, which lowers the cost per packet and keeps acquisition from waiting for configuration changes. This sets a new rule for modules, see the required module changes.
- [#1386](https://github.com/openDAQ/openDAQ/pull/1386) The native streaming client spends much less CPU time per received packet, so it can keep up with servers that stream many signals.
- [#1368](https://github.com/openDAQ/openDAQ/pull/1368) The native streaming server uses less CPU when clients subscribe to many signals.
- [#1244](https://github.com/openDAQ/openDAQ/pull/1244) Lower the number of memory allocations by sharing common number and boolean objects. The CMake option `OPENDAQ_ENABLE_OBJECT_POOLS` also reuses other numbers, and is off by default.

## Python and .NET

- [#1417](https://github.com/openDAQ/openDAQ/pull/1417) Add Python 3.15 wheels. The bindings need Python 3.9 or newer and can't be built with MSVC 2017.
- [#1356](https://github.com/openDAQ/openDAQ/pull/1356) Fix crashes and deadlocks when Python functions and objects are used from openDAQ threads. Python dictionaries passed to openDAQ are converted to openDAQ dictionaries.
- [#1331](https://github.com/openDAQ/openDAQ/pull/1331) Fix getting enumeration types from the type manager in Python.
- [#1346](https://github.com/openDAQ/openDAQ/pull/1346) The Python GUI demo app has a Synchronization tab, which shows how the devices are synchronized with each other and lets the user change the source.
- [#1337](https://github.com/openDAQ/openDAQ/pull/1337) The .NET `ErrorInfo` reports the file and line where the error was created.

## Bug fixes

### Native protocol

- [#1428](https://github.com/openDAQ/openDAQ/pull/1428) Configuration changes that the server sends while a client connects or reconnects are applied instead of dropped.
- [#1375](https://github.com/openDAQ/openDAQ/pull/1375), [#1428](https://github.com/openDAQ/openDAQ/pull/1428), [#1430](https://github.com/openDAQ/openDAQ/pull/1430) After a reconnect, the device info shows the address that the client is connected to. A saved setup keeps the original connection string.
- [#1428](https://github.com/openDAQ/openDAQ/pull/1428) The configuration capability of a discovered device reports its port instead of -1.
- [#1326](https://github.com/openDAQ/openDAQ/pull/1326), [#1336](https://github.com/openDAQ/openDAQ/pull/1336) Fix adding a sub-device failing when the client already has a type with the same name. The client logs a warning when its type differs from the server's, or when a component can't apply an update from the server.
- [#1326](https://github.com/openDAQ/openDAQ/pull/1326), [#1309](https://github.com/openDAQ/openDAQ/pull/1309), [#1381](https://github.com/openDAQ/openDAQ/pull/1381), [#1402](https://github.com/openDAQ/openDAQ/pull/1402), [#1411](https://github.com/openDAQ/openDAQ/pull/1411) Fix client and server crashes when the connection status changes, an error occurs or a device is removed while data and events are still being processed.
- [#1352](https://github.com/openDAQ/openDAQ/pull/1352) Fix the process terminating when a signal is removed after the client failed to subscribe to it, and signals staying subscribed after their reader was removed.
- [#1305](https://github.com/openDAQ/openDAQ/pull/1305) Fix a server crash when it is shut down while a client disconnects.
- [#1402](https://github.com/openDAQ/openDAQ/pull/1402), [#1416](https://github.com/openDAQ/openDAQ/pull/1416) Fix server deadlocks when a client disconnects or the device changes while events are sent, and client calls that stalled until the timeout.
- [#1402](https://github.com/openDAQ/openDAQ/pull/1402) Fix the wrong property type on the client for properties whose selection values are provided by a callback.
- [#1386](https://github.com/openDAQ/openDAQ/pull/1386) Fix a hang when removing a device that is still connecting or reconnecting to a host that doesn't answer.
- [#1354](https://github.com/openDAQ/openDAQ/pull/1354) Calls made while the connection is lost fail immediately instead of after the request timeout.
- [#1380](https://github.com/openDAQ/openDAQ/pull/1380) Raise the default inactivity timeout from 1.5 s to 3 s, so that a short network delay doesn't drop the connection.
- [#1399](https://github.com/openDAQ/openDAQ/pull/1399) A slow, silent or malformed client can no longer keep other clients from connecting to the server.
- [#1434](https://github.com/openDAQ/openDAQ/pull/1434) Fix the memory use of the server growing with every component update.
- [#1366](https://github.com/openDAQ/openDAQ/pull/1366) Clients show the same locked attributes as the device, so users can see what they can't change.
- [#1317](https://github.com/openDAQ/openDAQ/pull/1317), [#1428](https://github.com/openDAQ/openDAQ/pull/1428) Fix connecting to IPv6 addresses whose interface name contains a hyphen, and reconnecting over IPv6 on Linux.
- [#1442](https://github.com/openDAQ/openDAQ/pull/1442) View-only clients can't change the operation mode or the streaming source of an input port, and no client can while the device is locked. Changing the streaming source also needs write permission on the input port; when it is refused, the client keeps its current source.

### Core

- [#1467](https://github.com/openDAQ/openDAQ/pull/1467) Strings read from JSON keep their NUL bytes. They were cut at the first one, so `IDevice::getLog` on a log containing NUL bytes returned only the text before it.
- [#1321](https://github.com/openDAQ/openDAQ/pull/1321), [#1349](https://github.com/openDAQ/openDAQ/pull/1349), [#1367](https://github.com/openDAQ/openDAQ/pull/1367) Fix crashes when properties, device info or component attributes are read or saved while another thread changes them.
- [#1410](https://github.com/openDAQ/openDAQ/pull/1410) Fix components and nested property objects that share the lock of their owner locking a different mutex than the owner, for example after the owner changed. The owner and its children are now always locked together.
- [#1327](https://github.com/openDAQ/openDAQ/pull/1327) Fix crashes when an event handler is removed while it runs on another thread. Removing a handler now waits until it has finished.
- [#1295](https://github.com/openDAQ/openDAQ/pull/1295) Fix an occasional deadlock when the operation mode is changed during acquisition.
- [#1299](https://github.com/openDAQ/openDAQ/pull/1299), [#1303](https://github.com/openDAQ/openDAQ/pull/1303) Fix a deadlock and crashes when an instance is destroyed while its scheduler or discovery is still working.
- [#1308](https://github.com/openDAQ/openDAQ/pull/1308) Fix a deadlock when a server is removed while it answers a discovery request.
- [#1240](https://github.com/openDAQ/openDAQ/pull/1240) Fix wrong data when reading matrix signals with conversion to another sample type.
- [#1257](https://github.com/openDAQ/openDAQ/pull/1257) Fix packets returning the scaled values of their previous data when they are reused.
- [#1426](https://github.com/openDAQ/openDAQ/pull/1426) Packets created with `daqBulkCreateDataPackets` have the requested memory alignment; it was limited to 16 bytes.
- [#1340](https://github.com/openDAQ/openDAQ/pull/1340) Saving and loading a setup no longer includes the user lock, so loading a setup doesn't lock or unlock devices.
- [#1425](https://github.com/openDAQ/openDAQ/pull/1425) Fix a crash of modules on Android.
- [#1425](https://github.com/openDAQ/openDAQ/pull/1425) A device discovered by several modules is listed when at least one of them shows it, independent of the order in which the modules are loaded.
- [#1425](https://github.com/openDAQ/openDAQ/pull/1425) Modules are notified when loading a setup changes whether a component is active or visible.
- [#1374](https://github.com/openDAQ/openDAQ/pull/1374), [#1387](https://github.com/openDAQ/openDAQ/pull/1387) Error messages show the root cause also in release builds, and long messages no longer terminate the process.
- [#1324](https://github.com/openDAQ/openDAQ/pull/1324) Setting the visibility of a component to its current value no longer triggers an event.
- [#1322](https://github.com/openDAQ/openDAQ/pull/1322) Fix a crash when comparing lists or structs that hold unassigned values.
- [#1385](https://github.com/openDAQ/openDAQ/pull/1385) Fix reading 64-bit integers and `null` items from serialized lists.

## Build

- [#1251](https://github.com/openDAQ/openDAQ/pull/1251), [#1278](https://github.com/openDAQ/openDAQ/pull/1278), [#1412](https://github.com/openDAQ/openDAQ/pull/1412) TLS support is controlled by the CMake options `OPENDAQ_ENABLE_WEBSOCKET_STREAMING_WITH_TLS` for LT streaming and `OPENDAQ_ENABLE_NATIVE_STREAMING_WITH_TLS` for the native protocols. Both need OpenSSL installed on the build machine; they are off by default and on in the `full` and `package` presets.
- [#1307](https://github.com/openDAQ/openDAQ/pull/1307) Builds are faster through precompiled headers and unity builds, which are on by default.

## Required application changes

### [#1361](https://github.com/openDAQ/openDAQ/pull/1361) Use `daqref.root://` to set the reference device as the root

The reference device has separate types for the root device and for sub-devices. `setRootDevice("daqref://...")` fails, so use `daqref.root://` in code and in `RootDevice.ConnectionString` of config files. `addDevice("daqref://...")` is unchanged. `getAvailableDevices` doesn't list devices whose type creates a root device.

### [#1359](https://github.com/openDAQ/openDAQ/pull/1359) A device gets one streaming source automatically

In 3.40, a device that offers both native and LT streaming was connected over both. Now only one is connected, so an application that switches signals between them adds the second one with `IDevice::addStreaming`.

### [#1439](https://github.com/openDAQ/openDAQ/pull/1439) Connection strings need an address

`addDevice` and `setRootDevice` fail when nothing follows `://`, also for devices that ignore the address. Use any address for them, such as `example://device` instead of `example://`.

### [#1327](https://github.com/openDAQ/openDAQ/pull/1327) Don't remove an event handler while holding a lock that it needs

`removeHandler` and `clear` wait until a handler that runs on another thread has finished. If that handler waits for a lock that the caller holds, neither of them continues. `daq::RecursiveMutex` is removed, so use `std::recursive_mutex` or `daq::mutex` instead. This also applies to modules.

### [#1332](https://github.com/openDAQ/openDAQ/pull/1332) Replace `setErrorInfoWithSource` with `makeErrorInfo`

`setErrorInfoWithSource`, deprecated since 3.30, is removed. `makeErrorInfo(errCode, source, message)` sets the same error info and returns the error code. This also applies to modules.

## Required module changes

All modules must be rebuilt, as for every minor release. A module that implements one of the extended interfaces itself, instead of deriving from the core implementation class, must also implement the methods added to it.

### [#1259](https://github.com/openDAQ/openDAQ/pull/1259) Send the packets of a signal from one thread at a time

In 3.40, a signal locked itself while sending. It no longer does, so `sendPacket`, `setDescriptor` and `setLastValue` of one signal must not run at the same time. Guard them with one lock if several threads call them, such as an acquisition thread that sends packets and a property handler that changes the descriptor. `setLastValue` fails with `OPENDAQ_ERR_INVALIDSTATE` while the signal keeps its last value automatically, so call `enableKeepLastValue(false)` on the signal first.

### [#1349](https://github.com/openDAQ/openDAQ/pull/1349), [#1367](https://github.com/openDAQ/openDAQ/pull/1367) Don't read properties or attributes under the acquisition lock

`getProperty`, `hasProperty`, `getAllProperties`, `getName`, `getDescription`, `getVisible`, `getInfo` and `getDomain` now lock the object, as `getPropertyValue` already did. They block forever when the same thread holds the `getAcquisitionLock` or `getUniqueLock` of that object, so read the values before locking.

### [#1352](https://github.com/openDAQ/openDAQ/pull/1352) The domain signal of a public signal must be public

Clients could not subscribe to a public signal with a private domain signal over native streaming. `setDomainSignal` and `setPublic` now refuse this combination, so make the domain signal public or the value signal private.

### [#1401](https://github.com/openDAQ/openDAQ/pull/1401) Override the default operation mode to keep starting in `SafeOperation`

A device that lists `Operation` among its modes now starts in it. If it must start in `SafeOperation`, override `onGetDefaultOperationMode`. A device that doesn't override `onGetAvailableOperationModes` now has `Operation` as its only mode instead of `SafeOperation`.

### [#1333](https://github.com/openDAQ/openDAQ/pull/1333) Pass `IComponent` to `GenericSignalContainerImpl` to keep its base class

The default interface of `GenericSignalContainerImpl` is `IFolder` instead of `IComponent`. A class that derives from `GenericSignalContainerImpl<>` without template arguments now derives from `ComponentImpl<IFolder>`, so write `GenericSignalContainerImpl<IComponent>` to keep the old base class.

## Interface API changes

### New interfaces

| Area | Interfaces | PR |
| --- | --- | --- |
| Add configs | `IAddDeviceConfig`, `IAddStreamingConfig`, `IAddStreamingOptions`, `IAddTransportConfig` | [#1370](https://github.com/openDAQ/openDAQ/pull/1370), [#1439](https://github.com/openDAQ/openDAQ/pull/1439) |
| Authentication | `IAuthenticationConfig`, `IAuthenticationMethod`, `ICredentialField`, `ICredentialProvider`, `ICredentialRequest`, `ICredentialRequestBuilder`, `ILoginParameters`, `ILoginParametersBuilder` | [#1357](https://github.com/openDAQ/openDAQ/pull/1357), [#1394](https://github.com/openDAQ/openDAQ/pull/1394) |
| Transport options | `ITransportOption`, `ITransportOptionBuilder` | [#1391](https://github.com/openDAQ/openDAQ/pull/1391) |
| Module connections | `IConnectionParams`, `IConnectionParamsBuilder` | [#1435](https://github.com/openDAQ/openDAQ/pull/1435) |
| Synchronization | `ISynchronization`, `ISynchronizationPrivate`, `ISyncInterface`, `ISyncInterfaceInternal` | [#1045](https://github.com/openDAQ/openDAQ/pull/1045) |
| Multi reader | `IMultiReader2`, `IMultiReader2Params`, `IMultiReader2Status`, `IMultiReader2InputStatus` | [#1397](https://github.com/openDAQ/openDAQ/pull/1397) |

### Removed members

```diff
- IReferenceDomainInfo::getUsesOffset(UsesOffset* usesOffset);
- IReferenceDomainInfoBuilder::setUsesOffset(UsesOffset usesOffset);
- IReferenceDomainInfoBuilder::getUsesOffset(UsesOffset* usesOffset);
```

`getReferenceDomainIds` lists the reference domains instead ([#1045](https://github.com/openDAQ/openDAQ/pull/1045)).

### Extended interfaces

| Interface | PR |
| --- | --- |
| `IComponentStatusContainerPrivate` | [#1429](https://github.com/openDAQ/openDAQ/pull/1429) |
| `IComponentType`, `IComponentTypeBuilder` | [#1322](https://github.com/openDAQ/openDAQ/pull/1322), [#1357](https://github.com/openDAQ/openDAQ/pull/1357), [#1361](https://github.com/openDAQ/openDAQ/pull/1361), [#1389](https://github.com/openDAQ/openDAQ/pull/1389), [#1391](https://github.com/openDAQ/openDAQ/pull/1391) |
| `IContext` | [#1242](https://github.com/openDAQ/openDAQ/pull/1242) |
| `IDevice` | [#1045](https://github.com/openDAQ/openDAQ/pull/1045), [#1361](https://github.com/openDAQ/openDAQ/pull/1361), [#1370](https://github.com/openDAQ/openDAQ/pull/1370) |
| `IDeviceType` | [#1361](https://github.com/openDAQ/openDAQ/pull/1361) |
| `IFunctionBlockType` | [#1322](https://github.com/openDAQ/openDAQ/pull/1322) |
| `IInstanceBuilder` | [#1357](https://github.com/openDAQ/openDAQ/pull/1357) |
| `IModule` | [#1357](https://github.com/openDAQ/openDAQ/pull/1357), [#1435](https://github.com/openDAQ/openDAQ/pull/1435) |
| `IMutex` | [#1410](https://github.com/openDAQ/openDAQ/pull/1410) |
| `IPropertyObjectInternal` | [#1349](https://github.com/openDAQ/openDAQ/pull/1349) |
| `IReferenceDomainInfo`, `IReferenceDomainInfoBuilder` | [#1045](https://github.com/openDAQ/openDAQ/pull/1045) |
| `IServer`, `IServerType` | [#1389](https://github.com/openDAQ/openDAQ/pull/1389) |
| `IServerCapability`, `IServerCapabilityConfig` | [#1357](https://github.com/openDAQ/openDAQ/pull/1357), [#1391](https://github.com/openDAQ/openDAQ/pull/1391) |
| `ISignal` | [#1220](https://github.com/openDAQ/openDAQ/pull/1220) |
| `IStreamingType` | [#1357](https://github.com/openDAQ/openDAQ/pull/1357) |
