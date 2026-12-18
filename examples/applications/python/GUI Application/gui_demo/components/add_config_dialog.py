import tkinter as tk
from tkinter import ttk, filedialog
import tkinter.font as tkfont

import opendaq as daq

from .. import add_config_helpers as helpers
from ..add_config_helpers import AUTO_STREAMING, INHERIT_STREAMING
from ..app_context import AppContext
from .dialog import Dialog
from .generic_properties_treeview import PropertiesTreeview
from ..utils import Color

NONE_SELECTED = 'None'
# The widest fixed labels; every card's label column is this wide, so the fields of all cards line up
ALIGNED_LABELS = ('User name (optional)', 'Allow other streaming')
CONNECT_ROWS_SHOWN = 3

# Plain texts for the core StreamingTopology and NestedStreamingReuse values
STREAMS_VIA = {'This device': daq.StreamingTopology.MinConnections,
               'Each device directly': daq.StreamingTopology.MinHops}
NESTED_REUSE = {'Nothing': daq.NestedStreamingReuse.Defaults,
                'Settings': daq.NestedStreamingReuse.Settings,
                'Settings and login': daq.NestedStreamingReuse.SettingsAndAuthentication}

SECURITY_TEXT = {
    'None': ('Not encrypted', Color.WARNING),
    'Signed': ('Signed, not encrypted', Color.WARNING),
    'Encrypted': ('Encrypted', Color.OK),
}


def toggle_icon(parent, opened, size):
    toggle = tk.Canvas(parent, width=size, height=size, background=Color.WHITE, highlightthickness=0, cursor='hand2')
    toggle.create_line(0, size // 2, size, size // 2, fill=Color.DIM, width=2)
    if not opened:
        toggle.create_line(size // 2, 0, size // 2, size, fill=Color.DIM, width=2)
    return toggle


def text_of(texts, value):
    return next(t for t, v in texts.items() if v == value)


def transports_text(transports, ports=False):
    return ', '.join(f'{name} {port}' if ports and port else name for name, port in transports.items())


def parse_port(text):
    port = int((text or '').strip())
    if not 0 < port < 65536:
        raise ValueError(text)
    return port


def wrap_to_width(label):
    label.bind('<Configure>', lambda e: label.configure(wraplength=max(1, e.width - 4)), add='+')


def elided(text, font, width):
    if font.measure(text) <= width:
        return text
    while text and font.measure(text + '…') > width:
        text = text[:-1]
    return text + '…'


MARKED, UNMARKED = '◉', '○'

CONNECT_COLUMNS = {
    'mark': ('', 28, False),
    'type': ('Type', 220, False),
    'kind': ('Kind', 80, False),
    'accepts': ('Transports', 140, False),
    'address': ('Address', 220, True),
    'reachable': ('Reachable', 80, False),
}


class ConnectList(ttk.Frame):

    def __init__(self, parent, rows, current, on_select, columns, dpi_factor=1.0):
        super().__init__(parent)
        self.on_select = on_select
        self.current = current
        self.tree = ttk.Treeview(self, columns=columns, show='headings', selectmode=tk.BROWSE,
                                 height=max(1, min(len(rows), CONNECT_ROWS_SHOWN)))
        for column in columns:
            heading, width, stretch = CONNECT_COLUMNS[column]
            self.tree.heading(column, text=heading, anchor=tk.W)
            self.tree.column(column, width=int(width * dpi_factor), minwidth=int(min(width, 60) * dpi_factor),
                             stretch=stretch, anchor=tk.CENTER if column == 'mark' else tk.W)
        self.tree.tag_configure('unreachable', foreground=Color.ERROR)
        for value, title, kind, accepts, address, reachable in rows:
            cells = {'mark': UNMARKED, 'type': title, 'kind': kind, 'accepts': accepts, 'address': address,
                     'reachable': '' if reachable is None else 'yes' if reachable else 'no'}
            self.tree.insert('', tk.END, iid=value, values=[cells[c] for c in columns],
                             tags=('unreachable',) if reachable is False else ())
        self.columns = list(columns)
        if len(rows) > CONNECT_ROWS_SHOWN:
            scrollbar = ttk.Scrollbar(self, orient=tk.VERTICAL, command=self.tree.yview)
            self.tree.configure(yscrollcommand=scrollbar.set)
            scrollbar.pack(side=tk.RIGHT, fill=tk.Y)
        self.tree.pack(side=tk.LEFT, fill=tk.X, expand=True)
        self.select(current)
        self.tree.bind('<<TreeviewSelect>>', self.handle_selected)

    def select(self, value):
        self.current = value
        self.mark(value)
        if value is not None and self.tree.exists(value):
            self.tree.selection_set(value)
            self.tree.focus(value)
            self.tree.see(value)
        else:
            self.tree.selection_set(())

    def handle_selected(self, event):
        selection = self.tree.selection()
        if not selection or selection[0] == self.current:
            return
        previous = self.current
        self.current = selection[0]
        self.mark(selection[0])
        self.on_select(selection[0], lambda: self.select(previous))

    def mark(self, value):
        if 'mark' not in self.columns:
            return
        for iid in self.tree.get_children():
            self.tree.set(iid, 'mark', MARKED if iid == value else UNMARKED)


def connect_row_data(p):
    rows = []
    for row in helpers.connect_rows(p.parent, p.info, p.typed):
        if row.type_id == (p.row.type_id if p.row else None):
            address = helpers.connects_to(p)
        elif row.capability is not None:
            address = helpers.address_of(row.capability, p.cfg.primary_address_type.name if p.cfg else 'IPv4')
        else:
            address = helpers.connection_string(p)
        rows.append((row.type_id, row.type_id, row.kind, transports_text(row.transports), address,
                     helpers.reachable(row.capability)))
    return rows


class Card(tk.Frame):

    def __init__(self, parent, dialog, title, summary=''):
        super().__init__(parent, background=Color.WHITE, highlightthickness=1, highlightbackground=Color.CARD_BORDER)
        self.dialog = dialog
        self.title = title
        opened = dialog.opened.get(title, True)

        top = tk.Frame(self, background=Color.WHITE)
        top.pack(fill=tk.X, padx=(4, 8), pady=6)
        toggle = toggle_icon(top, opened, int(10 * dialog.context.dpi_factor))
        toggle.pack(side=tk.LEFT, padx=(4, 8))
        name = tk.Label(top, text=title, background=Color.WHITE, font=('TkDefaultFont', 10, 'bold'), cursor='hand2')
        name.pack(side=tk.LEFT)
        if not opened and summary:
            label = tk.Label(top, text=summary, background=Color.WHITE, foreground=Color.MUTED, anchor=tk.W)
            label.pack(side=tk.LEFT, fill=tk.X, expand=True, padx=(10, 0))
            font = tkfont.Font(font=label.cget('font'))
            label.bind('<Configure>', lambda e: label.configure(text=elided(summary, font, e.width)))
        for widget in (top, toggle, name):
            widget.bind('<Button-1>', lambda e: dialog.card_toggle(title))

        self.body = None
        if opened:
            tk.Frame(self, height=1, background=Color.CARD_BORDER).pack(fill=tk.X)
            self.body = ttk.Frame(self, style='AddConfigCard.TFrame', padding=(12, 8, 12, 10))
            self.body.pack(fill=tk.BOTH, expand=True)
            label_width = max(map(tkfont.nametofont('TkDefaultFont').measure, ALIGNED_LABELS)) + 12
            self.body.columnconfigure(0, minsize=label_width)
            self.body.columnconfigure(1, weight=1)
            self.row = 0

    def pack_in_column(self):
        self.pack(fill=tk.BOTH, expand=True)

    def label(self, text):
        ttk.Label(self.body, text=text, style='AddConfigMuted.TLabel').grid(
            row=self.row, column=0, sticky=tk.W, padx=(0, 12), pady=2)

    def section(self, title, default):
        opened = self.dialog.opened.get(title, default)
        top = tk.Frame(self.body, background=Color.WHITE, cursor='hand2')
        top.grid(row=self.row, column=0, columnspan=2, sticky=tk.W, pady=(8, 2))
        toggle = toggle_icon(top, opened, int(8 * self.dialog.context.dpi_factor))
        toggle.pack(side=tk.LEFT, padx=(0, 6))
        name = tk.Label(top, text=title, background=Color.WHITE, font=('TkDefaultFont', 9, 'bold'), cursor='hand2')
        name.pack(side=tk.LEFT)
        for widget in (top, toggle, name):
            widget.bind('<Button-1>', lambda e: self.dialog.card_toggle(title, default))
        self.row += 1
        return opened

    def combo(self, text, values, current, on_select, state='readonly'):
        self.label(text)
        var = tk.StringVar(value=current)
        combo = ttk.Combobox(self.body, textvariable=var, values=values, state=state, width=30)
        combo.bind('<<ComboboxSelected>>', lambda e: on_select(var.get()))
        combo.grid(row=self.row, column=1, sticky=tk.W, pady=2)
        self.row += 1
        return combo

    def entry(self, text, value, on_change, state='normal', show='', width=34):
        self.label(text)
        var = tk.StringVar(value=value)
        var.trace_add('write', lambda *_: on_change(var.get()))
        entry = ttk.Entry(self.body, textvariable=var, width=width, state=state, show=show)
        entry.grid(row=self.row, column=1, sticky=tk.W, pady=2)
        self.row += 1
        return entry

    def corner_button(self, text, command, row=None):
        button = ttk.Button(self.body, text=text, command=command)
        if row is not None:
            button.grid(row=row, column=1, sticky=tk.E, pady=2)
            return button
        button.grid(row=self.row, column=0, columnspan=2, sticky=tk.E, pady=(8, 0))
        self.row += 1
        return button

    def value(self, text, value, color, extra=''):
        self.label(text)
        row = ttk.Frame(self.body, style='AddConfigCard.TFrame')
        row.grid(row=self.row, column=1, sticky=tk.EW, pady=2)
        ttk.Label(row, text=value, style='AddConfigCard.TLabel', foreground=color).pack(side=tk.LEFT, anchor=tk.N)
        if extra:
            label = ttk.Label(row, text=extra, style='AddConfigMuted.TLabel', anchor=tk.W, justify=tk.LEFT)
            label.pack(side=tk.LEFT, fill=tk.X, expand=True, padx=(8, 0))
            wrap_to_width(label)
        self.row += 1

    def note(self, text, color=Color.MUTED, mono=False, span=False):
        label = ttk.Label(self.body, text=text, style='AddConfigCard.TLabel', foreground=color,
                          font=('Consolas', 8) if mono else ('TkDefaultFont', 8), anchor=tk.W, justify=tk.LEFT,
                          wraplength=int(260 * self.dialog.context.dpi_factor))
        label.grid(row=self.row, column=0 if span else 1, columnspan=2 if span else 1, sticky=tk.EW, pady=(0, 4))
        wrap_to_width(label)
        self.row += 1
        return label

    def check(self, text, value, on_change, state='normal', label=None):
        var = tk.BooleanVar(value=value)
        button = ttk.Checkbutton(self.body, text=text, variable=var, style='AddConfigCard.TCheckbutton',
                                 command=lambda: on_change(var.get()))
        if label:
            self.label(label)
            button.grid(row=self.row, column=1, sticky=tk.W, pady=2)
        else:
            button.grid(row=self.row, column=0, columnspan=2, sticky=tk.W, pady=(6, 0))
        button.state([state] if state == 'disabled' else ['!disabled'])
        self.row += 1


ASK_ON_CONNECT_CHANGE = True


class ConnectChangeDialog(Dialog):

    def __init__(self, parent, context: AppContext, type_id):
        super().__init__(parent, 'Change Connect with', context)
        self.result = False
        body = ttk.Frame(self, padding=(4, 10, 4, 0))
        body.pack(fill=tk.X)
        ttk.Label(body, image='::tk::icons::warning').grid(row=0, column=0, rowspan=2, sticky=tk.N, padx=(0, 12))
        ttk.Label(body, text=f'Connecting with {type_id} will result in the loss of your changes, are you sure?',
                  wraplength=int(360 * context.dpi_factor)).grid(row=0, column=1, sticky=tk.W)
        self.dont_ask = tk.BooleanVar(value=False)
        ttk.Checkbutton(body, text="Don't ask again", variable=self.dont_ask).grid(row=1, column=1, sticky=tk.W,
                                                                                   pady=(10, 0))
        buttons = ttk.Frame(self, padding=(0, 12, 0, 4))
        buttons.pack(fill=tk.X)
        ttk.Button(buttons, text='Cancel', command=self.close).pack(side=tk.RIGHT)
        change = ttk.Button(buttons, text='Change', command=self.ok)
        change.pack(side=tk.RIGHT, padx=(0, 8))
        self.bind('<Return>', lambda e: self.ok())
        self.after_idle(change.focus_set)

    def ok(self):
        global ASK_ON_CONNECT_CHANGE
        if self.dont_ask.get():
            ASK_ON_CONNECT_CHANGE = False
        self.result = True
        self.destroy()

    def close(self):
        self.result = False
        self.destroy()


def ask_connect_change(parent, context, type_id):
    if not ASK_ON_CONNECT_CHANGE:
        return True
    dialog = ConnectChangeDialog(parent, context, type_id)
    dialog.show()
    return dialog.result


class AddConfigDialog(Dialog):

    def __init__(self, parent, context: AppContext, pendings, confirm_text=None):
        self.p = pendings[0]
        self.count = len(pendings)
        if self.count > 1:
            title = f'Add {self.count} devices with config'
        else:
            title = f'Add {self.p.name} with config'
        super().__init__(parent, title, context)
        self.confirmed = False
        self.opened = {}
        self.show_secrets = tk.BooleanVar(value=False)
        self.port_errors = {}
        self.port_notes = {}
        self.port_rows = {}
        self.default_buttons = {}
        self.device_warning = self.streaming_warning = None

        scale = self.context.ui_scaling_factor * self.context.dpi_factor
        self.geometry('{}x{}'.format(int(1300 * scale), int(760 * scale)))
        self.protocol('WM_DELETE_WINDOW', self.close)

        style = ttk.Style(self)
        style.configure('AddConfigCard.TFrame', background=Color.WHITE)
        style.configure('AddConfigCard.TLabel', background=Color.WHITE)
        style.configure('AddConfigMuted.TLabel', background=Color.WHITE, foreground=Color.MUTED)
        style.configure('AddConfigCard.TCheckbutton', background=Color.WHITE)
        style.configure('AddConfigSettings.Treeview', background=Color.WHITE, fieldbackground=Color.WHITE, borderwidth=0)
        style.layout('AddConfigSettings.Treeview', [('Treeview.treearea', {'sticky': 'nswe'})])

        footer = ttk.Frame(self, padding=(0, 8, 0, 4))
        footer.pack(side=tk.BOTTOM, fill=tk.X)
        if confirm_text is None:
            confirm_text = 'Add device' if self.count == 1 else f'Add {self.count} devices'
        self.add_button = ttk.Button(footer, text=confirm_text, command=self.handle_add_clicked)
        self.add_button.pack(side=tk.RIGHT)
        ttk.Button(footer, text='Cancel', command=self.close).pack(side=tk.RIGHT, padx=(0, 8))
        self.status_label = ttk.Label(footer, text='', wraplength=int(600 * scale))
        self.status_label.pack(side=tk.LEFT, fill=tk.X, expand=True)

        self.header = tk.Frame(self, background=Color.WHITE, highlightthickness=1, highlightbackground=Color.CARD_BORDER)
        self.header.pack(fill=tk.X, pady=(5, 10))

        self.body = ttk.Frame(self)
        self.body.pack(fill=tk.BOTH, expand=True)
        self.body.rowconfigure(0, weight=1)
        self.columns = []
        for column, padx in enumerate(((0, 5), 5, (5, 0))):
            self.body.columnconfigure(column, weight=1, uniform='third')
            frame = ttk.Frame(self.body)
            frame.grid(row=0, column=column, sticky=tk.NSEW, padx=padx)
            frame.columnconfigure(0, weight=1)
            self.columns.append(frame)
        self.left = self.middle = self.right = None
        self.header_key = None
        self.device_settings = self.streaming_settings = None
        self.device_settings_key = self.streaming_settings_key = None

        self.refresh()

    @property
    def cfg(self):
        return self.p.cfg

    def refresh(self):
        rows = connect_row_data(self.p)
        if (rows, self.p.row.type_id) != self.header_key:
            self.header_key = (rows, self.p.row.type_id)
            self.header_draw(rows)
        old = [self.left, self.middle, self.right]
        self.left, self.middle, self.right = (ttk.Frame(column) for column in self.columns)
        self.device_warning = self.streaming_warning = None
        self.port_notes = {}
        self.port_rows = {}
        self.default_buttons = {}
        streaming = helpers.selected_streaming(self.cfg)
        self.device_card_draw()
        self.streaming_card_draw(streaming)
        self.login_cards_draw(streaming)
        self.settings_update(streaming)
        for column, frame in zip(self.columns, (self.left, self.middle, self.right)):
            fills = frame is self.middle or (frame is self.right and self.streaming_settings is None)
            column.rowconfigure(0, weight=1 if fills else 0)
            column.rowconfigure(1, weight=0 if fills else 1)
            frame.grid(row=0, column=0, sticky=tk.NSEW if fills else tk.EW)
        for frame in old:
            if frame is not None:
                frame.destroy()
        self.warnings_update()
        self.status_update()

    def header_draw(self, rows):
        old = self.header.winfo_children()
        inner = tk.Frame(self.header, background=Color.WHITE)
        tk.Label(inner, text='Connect with', background=Color.WHITE, font=('TkDefaultFont', 10, 'bold')).pack(
            anchor=tk.W, pady=(0, 6))
        ConnectList(inner, rows, self.p.row.type_id, self.connect_selected,
                    ('mark', 'type', 'kind', 'accepts', 'address', 'reachable'), self.context.dpi_factor).pack(fill=tk.X)
        inner.pack(fill=tk.X, padx=12, pady=8)
        for child in old:
            child.destroy()

    def device_card_draw(self):
        cfg = self.cfg
        option = helpers.selected_option(cfg)
        summary = ', '.join(v for v in (cfg.primary_address_type.name, option.id if option else '') if v)
        card = Card(self.left, self, 'Device connection', summary)
        card.pack(fill=tk.X)
        if card.body is None:
            return

        has_addresses = self.p.row.capability is not None and len(self.p.row.capability.address_info) > 0
        card.combo('Address', list(daq.AddressType.__members__), cfg.primary_address_type.name, self.address_changed,
                   'readonly' if has_addresses else 'disabled')
        self.transport_draw(card, 'device', cfg)
        self.default_draw(card, 'device', cfg)

    def transport_draw(self, card, key, config):
        option = helpers.selected_option(config)
        if option is None:
            type_config = config.type_config
            port = helpers.port_override(type_config)
            set_port = lambda text: type_config.set_property_value('Port', parse_port(text))
        else:
            transport = helpers.transport_of(config)
            card.combo('Transport', [o.id for o in helpers.transport_options(transport)], option.id,
                       lambda v: self.transport_changed(key, config, v))
            text, color = SECURITY_TEXT[option.security_mode.name]
            card.value('Security', text, color, option.description)
            if option.certificate_required:
                card.note('Needs a client certificate, entered under login')
            port = helpers.port_of(config)
            set_port = lambda text: setattr(transport, 'port', parse_port(text) if text.strip() else -1)

        if port is not None:
            text = self.port_errors.get(key, str(port))
            self.port_rows[key] = card.row
            card.entry('Port', text, lambda v: self.port_changed(key, set_port, v), width=8)
            self.port_notes[key] = card.note('')
            self.port_note_update(key, text)

    def port_note_update(self, key, text):
        label = self.port_notes.get(key)
        if label is None:
            return
        if key in self.port_errors:
            label.configure(text='Not a port: a number from 1 to 65535', foreground=Color.ERROR)
        else:
            label.grid_remove()
            return
        label.grid()

    def login_fields_draw(self, card, method, credentials, on_change):
        has_secret = False
        for field in method.fields.values():
            card.label(field.name if field.required else f'{field.name} (optional)')
            row = ttk.Frame(card.body, style='AddConfigCard.TFrame')
            row.grid(row=card.row, column=1, sticky=tk.W, pady=2)
            var = tk.StringVar(value=credentials.get(field.id, ''))
            var.trace_add('write', lambda *_, f=field.id, v=var: on_change(f, v.get()))
            kind = field.kind.name
            entry = ttk.Entry(row, textvariable=var, width=32,
                              show='*' if kind == 'Secret' and not self.show_secrets.get() else '')
            entry.pack(side=tk.LEFT)
            if kind == 'FilePath':
                ttk.Button(row, text='…', width=3, command=lambda v=var, f=field: self.browse_file(v, f)).pack(
                    side=tk.LEFT, padx=(4, 0))
            has_secret = has_secret or kind == 'Secret'
            card.row += 1
        return has_secret

    def show_draw(self, card):
        ttk.Checkbutton(card.body, text='Show', variable=self.show_secrets, style='AddConfigCard.TCheckbutton',
                        command=self.refresh).grid(row=card.row, column=1, sticky=tk.W)
        card.row += 1

    def plain_login(self):
        type_config = self.cfg.type_config
        return self.p.auth is None and type_config is not None and type_config.has_property('Username')

    def login_cards_draw(self, streaming):
        streaming_login = streaming is not None and streaming.authentication_config is not None
        self.device_login_draw(fill=not streaming_login)
        if streaming_login:
            self.streaming_login_draw(streaming)

    def device_login_draw(self, fill):
        p = self.p
        method = helpers.login_method(p)
        type_config = self.cfg.type_config
        plain_login = self.plain_login()
        summary = method.id if method is not None else 'Username and password' if plain_login else 'none'
        card = Card(self.middle, self, 'Device login', summary)
        if fill:
            card.pack_in_column()
        else:
            card.pack(fill=tk.X, pady=(0, 10))
        if card.body is None:
            return

        has_secret = False
        methods = helpers.offered_methods(p.auth, p.row.capability)
        if methods:
            self.method_draw(card, methods, method, self.login_changed)
            has_secret = self.login_fields_draw(card, method, p.credentials, self.credential_changed)
        elif plain_login:
            card.entry('User name (optional)', type_config.get_property_value('Username'),
                       lambda v: self.plain_login_changed('Username', v))
            card.entry('Password (optional)', type_config.get_property_value('Password'),
                       lambda v: self.plain_login_changed('Password', v),
                       show='' if self.show_secrets.get() else '*')
            has_secret = True
        else:
            card.note('No login methods')

        if has_secret:
            self.show_draw(card)
        if plain_login:
            card.note('Left empty, connects anonymously')
        self.device_warning = card.note('')

    def streaming_login_draw(self, streaming):
        p = self.p
        auth = streaming.authentication_config
        shared = helpers.login_shared(p)
        method = auth.authentication_method
        summary = 'same as the device login' if shared else method.id
        card = Card(self.middle, self, 'Streaming login', summary)
        card.pack_in_column()
        if card.body is None:
            return

        if helpers.can_share_login(p):
            card.check('Same as the device login', p.streaming_same, self.streaming_same_changed)
        if shared:
            card.note(f'{streaming.streaming_type.id} logs in with the device login', span=True)
        else:
            methods = list(auth.available_authentication_methods.values())
            self.method_draw(card, methods, method, self.streaming_login_changed)
            if self.login_fields_draw(card, method, p.streaming_credentials, self.streaming_credential_changed):
                self.show_draw(card)
        self.streaming_warning = card.note('')

    def method_draw(self, card, methods, method, on_select):
        card.combo('Method', [m.id for m in methods], method.id, on_select)
        if method.description and method.description != method.id:
            card.note(method.description)

    def device_secret_typed(self):
        if self.plain_login():
            return bool(self.cfg.type_config.get_property_value('Password'))
        return self.secret_typed(helpers.login_method(self.p), self.p.credentials)

    def secret_typed(self, method, credentials):
        if method is None:
            return False
        return any(f.kind.name == 'Secret' and credentials.get(f.id) for f in method.fields.values())

    def secret_warning(self, label, config, typed):
        if label is None:
            return
        option = helpers.selected_option(config)
        if option is None or not typed:
            label.configure(text='', foreground=Color.MUTED)
        elif helpers.encrypted(option):
            label.configure(text=f'Encrypted with {option.id}', foreground=Color.MUTED)
        else:
            better = helpers.encrypted_option(config)
            text = f'Sent unencrypted over {option.id}'
            label.configure(text=text + (f'; {better.id} encrypts it' if better else ''), foreground=Color.WARNING)

    def warnings_update(self):
        device_typed = self.device_secret_typed()
        self.secret_warning(self.device_warning, self.cfg, device_typed)
        streaming = helpers.selected_streaming(self.cfg)
        if streaming is None or streaming.authentication_config is None:
            return
        if helpers.login_shared(self.p):
            typed = device_typed
        else:
            typed = self.secret_typed(streaming.authentication_config.authentication_method, self.p.streaming_credentials)
        self.secret_warning(self.streaming_warning, streaming, typed)

    def streaming_card_draw(self, streaming):
        cfg = self.cfg
        options = cfg.streaming_options
        if options is None:
            card = Card(self.right, self, 'Streaming connection', 'none')
            card.pack_in_column()
            if card.body is not None:
                card.note(f'No streaming for {self.p.row.type_id}', span=True)
            return
        type_id = options.streaming_type
        label = type_id if type_id is not None else NONE_SELECTED
        via = text_of(STREAMS_VIA, options.streaming_topology).lower()
        summary = label if type_id is None else f'{label}, nested via {via}'
        card = Card(self.right, self, 'Streaming connection', summary)
        if streaming is None:
            card.pack_in_column()
        else:
            card.pack(fill=tk.X)
        if card.body is None:
            return

        card.combo('Streaming', helpers.streaming_choices(cfg), label, self.streaming_changed)
        if type_id == AUTO_STREAMING:
            card.note('Transport, login and settings follow the type picked when connecting')
        elif type_id == INHERIT_STREAMING:
            card.note(f'Connects {helpers.linked_streaming(cfg)} with the transport, login and settings of the device')
        elif type_id is None:
            card.note('Added without streaming')
        if streaming is not None:
            self.transport_draw(card, 'streaming', streaming)
            self.default_draw(card, 'streaming', streaming)
        if type_id is None or not card.section('Nested device settings', default=False):
            return
        card.combo('Streams via', list(STREAMS_VIA), text_of(STREAMS_VIA, options.streaming_topology),
                   lambda v: self.streaming_topology_changed(STREAMS_VIA[v]))
        if helpers.nested_options_visible(cfg):
            card.combo('Reused settings', list(NESTED_REUSE), text_of(NESTED_REUSE, options.nested_streaming_reuse),
                       lambda v: self.nested_reuse_changed(NESTED_REUSE[v]))
            card.check('', options.nested_streaming_fallback, self.nested_fallback_changed,
                       label='Allow other streaming')

    def settings_update(self, streaming):
        if self.device_settings_key is not self.cfg:
            if self.device_settings is not None:
                self.device_settings.destroy()
            self.device_settings_key = self.cfg
            self.device_settings = self.settings_draw(self.columns[0], f'{self.p.row.type_id} settings',
                                                      self.cfg.type_config)
        key = (self.cfg, streaming.streaming_type.id) if streaming is not None else None
        if key != self.streaming_settings_key:
            if self.streaming_settings is not None:
                self.streaming_settings.destroy()
            self.streaming_settings_key = key
            self.streaming_settings = None
            if streaming is not None:
                self.streaming_settings = self.settings_draw(self.columns[2], f'{streaming.streaming_type.id} settings',
                                                             streaming.type_config)

    def settings_draw(self, column, title, config):
        card = tk.Frame(column, background=Color.WHITE, highlightthickness=1, highlightbackground=Color.CARD_BORDER)
        card.grid(row=1, column=0, sticky=tk.NSEW, pady=(10, 0))
        tk.Label(card, text=title, background=Color.WHITE, font=('TkDefaultFont', 10, 'bold'), anchor=tk.W).pack(
            fill=tk.X, padx=12, pady=6)
        tk.Frame(card, height=1, background=Color.CARD_BORDER).pack(fill=tk.X)
        frame = ttk.Frame(card, style='AddConfigCard.TFrame', padding=(8, 0, 0, 0))
        frame.pack(fill=tk.BOTH, expand=True)
        hidden = ['TransportOption', 'Port', 'Username', 'Password']
        shown = [] if config is None else [p for p in config.visible_properties if p.name not in hidden]
        if not shown:
            ttk.Label(frame, text='No settings', style='AddConfigMuted.TLabel').pack(anchor=tk.W, pady=6)
        else:
            PropertiesTreeview(frame, config, self.context, hidden=hidden,
                               style='AddConfigSettings.Treeview').pack(fill=tk.BOTH, expand=True)
        return card

    def status_errors(self):
        errors = []
        if self.port_errors:
            errors.append('A Port is not a number from 1 to 65535')
        missing = helpers.missing_credentials(self.p)
        if missing:
            errors.append('Enter ' + ', '.join(missing))
        return errors

    def status_update(self):
        errors = self.status_errors()
        if errors:
            self.status_label.configure(text='[ERROR] ' + '; '.join(errors), foreground=Color.ERROR)
            self.add_button.state(['disabled'])
            return
        self.add_button.state(['!disabled'])
        text = f'Connects to {helpers.connects_to(self.p)}'
        option = helpers.selected_option(self.cfg)
        if option is not None:
            text += f' over {option.id}'
        self.status_label.configure(text='[OK] ' + text, foreground=Color.OK)

    def card_toggle(self, title, default=True):
        self.opened[title] = not self.opened.get(title, default)
        self.refresh()

    def connect_selected(self, type_id, revert):
        if type_id == self.p.row.type_id:
            return
        if helpers.edited(self.p) and not ask_connect_change(self, self.context, type_id):
            revert()
            return
        self.connect_changed(type_id)

    def connect_changed(self, type_id):
        self.port_errors = {}
        row = next(r for r in helpers.connect_rows(self.p.parent, self.p.info, self.p.typed) if r.type_id == type_id)
        helpers.select_row(self.p, row)
        self.refresh()

    def address_changed(self, value):
        self.cfg.primary_address_type = daq.AddressType.__members__[value]
        self.refresh()

    def transport_changed(self, key, config, name):
        helpers.transport_of(config).transport_option = name
        self.port_errors.pop(key, None)
        self.refresh()

    def default_draw(self, card, key, config):
        if helpers.transport_of(config) is None:
            return
        button = card.corner_button('Default', lambda: self.default_clicked(key, config), self.port_rows.get(key))
        self.default_buttons[key] = (button, config)
        self.defaults_update()

    def default_clicked(self, key, config):
        transport = helpers.transport_of(config)
        if transport is not None:
            daq.IPropertyObject.cast_from(transport).clear_property_values()
        self.port_errors.pop(key, None)
        self.refresh()

    def defaults_update(self):
        for key, (button, config) in self.default_buttons.items():
            changed = key in self.port_errors
            option = helpers.selected_option(config)
            if option is not None:
                first = helpers.transport_options(helpers.transport_of(config))[0]
                changed = changed or option.id != first.id or helpers.port_of(config) != int(option.port)
            button.state(['!disabled' if changed else 'disabled'])

    def port_changed(self, key, set_port, text):
        try:
            set_port(text)
            self.port_errors.pop(key, None)
        except (ValueError, RuntimeError):
            self.port_errors[key] = text
        self.defaults_update()
        self.port_note_update(key, text)
        self.status_update()

    def streaming_changed(self, label):
        self.cfg.streaming_options.streaming_type = None if label == NONE_SELECTED else label
        self.port_errors.pop('streaming', None)
        self.refresh()

    def streaming_topology_changed(self, value):
        self.cfg.streaming_options.streaming_topology = value
        self.refresh()

    def nested_reuse_changed(self, value):
        self.cfg.streaming_options.nested_streaming_reuse = value
        self.refresh()

    def nested_fallback_changed(self, value):
        self.cfg.streaming_options.nested_streaming_fallback = value
        self.refresh()

    def login_changed(self, method_id):
        self.p.auth.authentication_method = method_id
        self.p.credentials = {}
        self.refresh()

    def credential_changed(self, field_id, value):
        self.p.credentials[field_id] = value
        self.warnings_update()
        self.status_update()

    def plain_login_changed(self, name, value):
        self.cfg.type_config.set_property_value(name, value)
        self.warnings_update()

    def streaming_same_changed(self, value):
        self.p.streaming_same = value
        self.p.streaming_credentials = {}
        self.refresh()

    def streaming_login_changed(self, method_id):
        helpers.streaming_auth(self.cfg).authentication_method = method_id
        self.p.streaming_credentials = {}
        self.refresh()

    def streaming_credential_changed(self, field_id, value):
        self.p.streaming_credentials[field_id] = value
        self.warnings_update()
        self.status_update()

    def browse_file(self, var, field):
        path = filedialog.askopenfilename(parent=self, title=field.name, filetypes=helpers.file_types(field))
        if path:
            var.set(path)

    def handle_add_clicked(self):
        if self.status_errors():
            return
        self.confirmed = True
        self.destroy()

    def close(self):
        self.confirmed = False
        self.destroy()
