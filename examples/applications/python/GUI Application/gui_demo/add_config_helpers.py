from dataclasses import dataclass, field

import opendaq as daq

AUTO_STREAMING = 'Auto'
INHERIT_STREAMING = 'Inherit'


def info_value(info, name, default=''):
    if info is None:
        return default
    try:
        value = getattr(info, name)
    except Exception:
        return default
    return default if value is None else value


def capabilities_of(info):
    try:
        return [daq.IServerCapability.cast_from(c) for c in info.server_capabilities] if info is not None else []
    except Exception:
        return []


def reachable(capability):
    if capability is None:
        return None
    statuses = [a.reachability_status for a in capability.address_info]
    if any(s == daq.AddressReachabilityStatus.Reachable for s in statuses):
        return True
    if statuses and all(s == daq.AddressReachabilityStatus.Unreachable for s in statuses):
        return False
    return None


def address_of(capability, address_type):
    infos = list(capability.address_info)
    for wanted in (address_type, *[t for t in daq.AddressType.__members__ if t != address_type]):
        match = next((a for a in infos if a.type == wanted and a.connection_string), None)
        if match is not None:
            return match.connection_string
    return capability.connection_string


def kind_of(device_type):
    try:
        kind = device_type.device_kind
    except Exception:
        return None
    return None if kind == daq.DeviceKind.Unspecified else kind


@dataclass
class ConnectRow:
    device_type: object
    capability: object = None

    @property
    def type_id(self):
        return self.device_type.id

    @property
    def prefix(self):
        return self.device_type.connection_string_prefix

    @property
    def kind(self):
        kind = kind_of(self.device_type)
        return kind.name if kind is not None else ''

    @property
    def adapter(self):
        return kind_of(self.device_type) == daq.DeviceKind.Adapter

    @property
    def default_config(self):
        try:
            return self.device_type.create_default_config()
        except Exception:
            return None

    @property
    def transports(self):
        source = self.capability if self.capability is not None else self.device_type
        return option_ports(transport_options(source))


def device_types_of(parent):
    return {type_id: daq.IDeviceType.cast_from(t) for type_id, t in parent.available_device_types.items()}


def connect_rows(parent, info, typed=None):
    types = [t for t in device_types_of(parent).values() if kind_of(t) != daq.DeviceKind.Root]

    def by_prefix(prefix):
        return next((t for t in types if t.connection_string_prefix == prefix), None)

    if info is None:
        device_type = by_prefix((typed or '').split('://')[0])
        return [ConnectRow(device_type)] if device_type is not None else []

    rows = []
    for capability in capabilities_of(info):
        device_type = by_prefix(capability.prefix)
        if device_type is None or any(r.type_id == device_type.id for r in rows):
            continue
        row = ConnectRow(device_type, capability)
        if capability.protocol_type == daq.ProtocolType.Streaming and not row.adapter:
            continue
        rows.append(row)
    rows.sort(key=lambda r: (r.type_id != 'OpenDAQNativeConfiguration', r.adapter))

    if not rows and info.connection_string:
        device_type = by_prefix(info.connection_string.split('://')[0])
        if device_type is not None:
            rows.append(ConnectRow(device_type))
    return rows


def transport_options(source):
    try:
        return list(source.available_transport_options.values()) if source is not None else []
    except Exception:
        return []


def option_ports(options):
    return {o.id: int(o.port) for o in options}


def transport_of(config):
    try:
        return config.transport_config if config is not None else None
    except Exception:
        return None


def selected_option(config):
    transport = transport_of(config)
    return transport.transport_option if transport is not None else None


def encrypted(option):
    return option.security_mode.name == 'Encrypted'


def encrypted_option(config):
    return next((o for o in transport_options(transport_of(config)) if encrypted(o)), None)


def port_of(config):
    transport = transport_of(config)
    if transport is None:
        return None
    port = int(transport.port)
    return port if port >= 0 else None


def port_override(type_config):
    if type_config is None or not type_config.has_property('Port'):
        return None
    return type_config.get_property_value('Port')


def streaming_configs(cfg):
    options = cfg.streaming_options
    if options is None:
        return {}
    return {type_id: daq.IAddStreamingConfig.cast_from(c) for type_id, c in options.available_streaming_configs.items()}


def streaming_choices(cfg):
    options = cfg.streaming_options
    if options is None:
        return []
    return list(daq.IPropertyObject.cast_from(options).get_property('StreamingType').selection_values)


def has_nested_options(options):
    # A gateway that can't enforce the nested settings leaves them out of its config
    return options is not None and daq.IPropertyObject.cast_from(options).has_property('NestedStreamingReuse')


def nested_options_visible(cfg):
    options = cfg.streaming_options
    if not has_nested_options(options):
        return False
    return daq.IPropertyObject.cast_from(options).get_property('NestedStreamingReuse').visible


def linked_streaming(cfg):
    return next((type_id for type_id, c in streaming_configs(cfg).items() if linked(cfg, c)), None)


def selected_streaming(cfg):
    options = cfg.streaming_options
    if options is None:
        return None
    config = options.streaming_config
    return daq.IAddStreamingConfig.cast_from(config) if config is not None else None


def streaming_auth(cfg):
    streaming = selected_streaming(cfg)
    return streaming.authentication_config if streaming is not None else None


def linked(cfg, streaming_config):
    try:
        link = streaming_config.streaming_type.linked_device_type
    except Exception:
        return False
    return link is not None and link.id == cfg.device_type.id


def offered_methods(auth, capability):
    if auth is None:
        return []
    methods = list(auth.available_authentication_methods.values())
    listed = [m.lower() for m in capability.authentication_methods] if capability is not None else []
    if not listed:
        return methods
    return [m for m in methods if m.id.lower() in listed]


def file_types(field):
    try:
        extensions = str(field.metadata['Extensions'])
    except Exception:
        extensions = ''
    patterns = ' '.join(f'*.{e.strip()}' for e in extensions.split(',') if e.strip())
    return ([(field.name, patterns)] if patterns else []) + [('All files', '*.*')]


@dataclass
class PendingAdd:
    parent: object
    info: object = None
    typed: str = None
    row: ConnectRow = None
    cfg: object = None
    auth: object = None
    credentials: dict = field(default_factory=dict)
    streaming_credentials: dict = field(default_factory=dict)
    streaming_same: bool = True
    baseline: list = None

    @property
    def name(self):
        return info_value(self.info, 'name') or self.typed


def pending(parent, info=None, typed=None, type_id=None):
    rows = connect_rows(parent, info, typed)
    p = PendingAdd(parent, info, typed)
    row = next((r for r in rows if r.type_id == type_id), rows[0] if rows else None)
    if row is not None:
        select_row(p, row)
    return p


def select_row(p, row):
    info = p.info if p.info is not None else daq.DeviceInfoConfig(p.typed, p.typed)
    p.row = row
    p.cfg = p.parent.create_add_device_config(info, row.prefix)
    p.auth = p.cfg.authentication_config
    p.credentials = {}
    methods = offered_methods(p.auth, row.capability)
    if p.auth is not None and methods and all(m.id != p.auth.authentication_method.id for m in methods):
        p.auth.authentication_method = methods[0].id
    p.streaming_credentials = {}
    p.streaming_same = True
    p.baseline = snapshot(p)


def config_values(obj):
    values = []
    for prop in obj.all_properties:
        value = obj.get_property_value(prop.name)
        if isinstance(value, daq.IBaseObject):
            if daq.IPropertyObject.can_cast_from(value):
                values.append((prop.name, config_values(daq.IPropertyObject.cast_from(value))))
            continue
        values.append((prop.name, value))
    return values


def snapshot(p):
    return config_values(daq.IPropertyObject.cast_from(p.cfg)) if p.cfg is not None else []


def edited(p):
    return (snapshot(p) != p.baseline or any(p.credentials.values()) or any(p.streaming_credentials.values())
            or not p.streaming_same)


def login_method(p):
    return p.auth.authentication_method if p.auth is not None else None


def can_share_login(p):
    streaming, method = selected_streaming(p.cfg), login_method(p)
    if streaming is None or method is None:
        return False
    stream = streaming.authentication_config
    return stream is not None and method.id in list(stream.available_authentication_methods.keys())


def login_shared(p):
    return p.streaming_same and can_share_login(p)


def missing_fields(method, credentials):
    if method is None:
        return []
    return [f.name for f in method.fields.values() if f.required and not credentials.get(f.id)]


def missing_credentials(p):
    missing = missing_fields(login_method(p), p.credentials)
    stream = streaming_auth(p.cfg)
    if stream is not None and not login_shared(p):
        missing += [f'streaming {name}' for name in missing_fields(stream.authentication_method, p.streaming_credentials)]
    return missing


def connection_string(p):
    return p.info.connection_string if p.info is not None else p.typed


def target_address(p):
    if p.row is None or p.row.capability is None:
        return connection_string(p)
    return address_of(p.row.capability, p.cfg.primary_address_type.name)


def connects_to(p):
    if p.cfg is None:
        return ''
    address = target_address(p)
    port = port_of(p.cfg)
    if port is not None:
        return address if address.startswith('daq://') else with_port(address, port)
    if p.row is None or p.row.capability is None:
        return address
    typed_port, default_port = port_override(p.cfg.type_config), port_override(p.row.default_config)
    return with_port(address, typed_port) if typed_port is not None and typed_port != default_port else address


def has_user_part(connection_string):
    head, sep, rest = (connection_string or '').partition('://')
    return bool(sep) and '@' in rest.split('/')[0]


def string_port(connection_string):
    host = (connection_string or '').partition('://')[2].partition('/')[0]
    if host.startswith('['):
        host = host[host.index(']') + 1:]
    tail = host.rpartition(':')[2] if ':' in host else ''
    return int(tail) if tail.isdigit() else None


def with_port(connection_string, port):
    head, sep, rest = connection_string.partition('://')
    if not sep:
        return connection_string
    host, slash, path = rest.partition('/')
    if host.startswith('['):
        host = host[:host.index(']') + 1]
    elif ':' in host:
        host = host.rsplit(':', 1)[0]
    return f'{head}://{host}:{port}{slash}{path}'


def supply(auth, credentials):
    filled = {k: v for k, v in credentials.items() if v}
    if auth is None or not filled:
        return
    credential = daq.Dict()
    for key, value in filled.items():
        credential[key] = value
    auth.supplied_credential = credential


def supply_credential(p):
    supply(p.auth, p.credentials)
    stream = streaming_auth(p.cfg)
    if stream is None:
        return
    if login_shared(p):
        stream.authentication_method = login_method(p).id
        supply(stream, p.credentials)
    else:
        supply(stream, p.streaming_credentials)


def copy_choices(source, target):
    rows = connect_rows(target.parent, target.info, target.typed)
    row = next((r for r in rows if r.type_id == source.row.type_id), None)
    if row is None:
        return False
    select_row(target, row)
    mine, theirs = target.cfg, source.cfg
    mine.primary_address_type = theirs.primary_address_type
    copy_values(theirs.type_config, mine.type_config)
    copy_transport(theirs, mine)

    if mine.streaming_options is not None and theirs.streaming_options is not None:
        mine.streaming_options.streaming_topology = theirs.streaming_options.streaming_topology
        if has_nested_options(mine.streaming_options) and has_nested_options(theirs.streaming_options):
            mine.streaming_options.nested_streaming_reuse = theirs.streaming_options.nested_streaming_reuse
            mine.streaming_options.nested_streaming_fallback = theirs.streaming_options.nested_streaming_fallback
        chosen_type = theirs.streaming_options.streaming_type
        if chosen_type is None or chosen_type in streaming_choices(mine):
            mine.streaming_options.streaming_type = chosen_type
        chosen, own = selected_streaming(theirs), selected_streaming(mine)
        if chosen is not None and own is not None and chosen.streaming_type.id == own.streaming_type.id:
            copy_values(chosen.type_config, own.type_config)
            copy_transport(chosen, own)
            if chosen.authentication_config is not None and own.authentication_config is not None:
                own.authentication_config.authentication_method = chosen.authentication_config.authentication_method.id
                target.streaming_credentials = dict(source.streaming_credentials)
    target.streaming_same = source.streaming_same
    if source.auth is not None and target.auth is not None:
        try:
            target.auth.authentication_method = source.auth.authentication_method.id
            target.credentials = dict(source.credentials)
        except Exception:
            pass
    return True


def copy_transport(source, target):
    option, transport = selected_option(source), transport_of(target)
    if option is None or transport is None or option.id not in option_ports(transport_options(transport)):
        return
    transport.transport_option = option.id
    port = port_of(source)
    if port is not None and port != int(option.port):
        transport.port = port


def copy_values(source, target):
    if source is None or target is None:
        return
    for prop in source.all_properties:
        name = prop.name
        if name in ('TransportOption', 'TransportConfig') or not target.has_property(name):
            continue
        value = source.get_property_value(name)
        try:
            if daq.IPropertyObject.can_cast_from(value):
                copy_values(daq.IPropertyObject.cast_from(value), daq.IPropertyObject.cast_from(target.get_property_value(name)))
            else:
                target.set_property_value(name, value)
        except Exception:
            pass


ADD_ERRORS = {
    0x80000001: 'Invalid parameter',
    0x80000006: 'Not found',
    0x8000000A: 'Already added',
    0x80000012: 'Access denied',
    0x80000014: 'General error',
    0x80000041: 'Not supported',
    0x80060004: 'Authentication failed',
    0x800F0000: 'Credentials required',
}


def add_error(code):
    code = int(code) & 0xFFFFFFFF
    return ADD_ERRORS.get(code, f'Error 0x{code:08X}')


def add_failure(p, code):
    if int(code) & 0xFFFFFFFF == 0x80000006:
        return f'Nothing answered at {connects_to(p)}'
    return add_error(code)


def add_all(parent, pendings):
    added, errors, args, by_string = {}, {}, {}, {}
    for p in pendings:
        string = p.cfg.connection_string or connection_string(p)
        if string in args:
            errors[p.name] = f'{string} is in the list twice'
            continue
        try:
            supply_credential(p)
        except Exception as e:
            errors[p.name] = str(e)
            continue
        args[string] = daq.IPropertyObject.cast_from(p.cfg)
        by_string[string] = p
    if not args:
        return added, errors

    codes = daq.Dict()
    try:
        devices = parent.add_devices(args, codes)
    except Exception as e:
        devices = {}
        for string, p in by_string.items():
            errors[p.name] = add_failure(p, codes[string]) if string in codes else str(e)
        return added, errors
    for string, p in by_string.items():
        device = devices[string] if string in devices else None
        if device is not None:
            added[p.name] = device
        else:
            errors[p.name] = add_failure(p, codes[string]) if string in codes else 'Not added'
    return added, errors
