# LT streaming over TLS — `lt_tls_server.py` / `lt_tls_client.py`

A pair of examples demonstrating the TLS channel of the LT streaming module: the `wss` transport
option of `daq.lt://`.

* **`lt_tls_server.py`** — publishes the signals of a reference device over the TLS channel only. The
  plaintext channel and the control port stay closed.
* **`lt_tls_client.py`** — discovers the server over mDNS, prints its LT server capability (prefix,
  port, connection string), connects to it over the `wss` option and reads a signal.
* **`generate_certificates.sh`** — creates the throwaway certificate and key the server needs.

The TLS channel authenticates neither side: the client does not verify the server certificate, and
the server does not ask the client for one. The connection is encrypted, but not protected against
an active man-in-the-middle.

## 1. Certificates

```bash
./generate_certificates.sh
```

Writes `secrets/` next to the script: `server` and the `ca` that signs it. Existing files are kept;
use `--force` to regenerate and `--out DIR` to write elsewhere. These are development certificates —
never use them anywhere else.

## 2. Server (terminal 1)

```bash
python3 lt_tls_server.py --cert secrets/server.crt --key secrets/server.key
```

| Option | Meaning |
| --- | --- |
| `--cert`, `--key` | server certificate and private key (required) |

The channel always listens on the default TLS port, 7415. The server announces it over mDNS as the
`_streaming-lt._tcp` service at that port.

Stop it with `Ctrl+C`. The device is always published as `LT TLS streaming server` with local ID
`LtTlsServer` and serial number `lt-tls-01`, so only one instance may run at a time — a second one
clashes during discovery.

## 3. Client (terminal 2)

```bash
python3 lt_tls_client.py
```

Reads the first signal the device publishes for 10 seconds and exits. On the reference device that
is the analog input of channel `RefCh0` — a 10 Hz sine sampled at 1 kHz.

| Option | Meaning |
| --- | --- |
| `--host HOST[:PORT]` | connect directly, skipping discovery (default port 7415) |
| `--duration SECONDS` | how long to read (default 10) |

## Running against a build tree

Both scripts follow the same convention as the GUI example: if `import opendaq` resolves to the
installed Python package they use its module directory, and otherwise they load modules from the
current directory. So either use an installed `opendaq` package, or copy the two scripts (plus
`generate_certificates.sh` and `secrets/`) into the `bin` directory of a build and run them from
there.