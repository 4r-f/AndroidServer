# Web file manager

The web UI is [Filebrowser](https://github.com/filebrowser/filebrowser), a single static Go binary with a browser UI for browsing, uploading, downloading and editing files.

## Download (ARMv7)

```sh
cd /tmp
curl -L -o fb.tar.gz \
  https://github.com/filebrowser/filebrowser/releases/download/v2.63.23/linux-armv7-filebrowser.tar.gz
tar -xzf fb.tar.gz
install -Dm755 filebrowser /usr/local/bin/filebrowser
```

Check:

```sh
/usr/local/bin/filebrowser version
```

## Configure

```sh
mkdir -p /etc/filebrowser
filebrowser config init -d /etc/filebrowser/filebrowser.db
filebrowser config set -d /etc/filebrowser/filebrowser.db \
  --root / --address 0.0.0.0 --port 8080 \
  --branding.name "AndroidServer" --locale en

filebrowser users add admin 'CHANGE_ME_STRONG_PASSWORD' --perm.admin \
  -d /etc/filebrowser/filebrowser.db
```

Use a long, unique password (minimum 12 characters). Do not commit it.

## Run

```sh
install -Dm755 src/scripts/filebrowser-run /usr/local/bin/filebrowser-run
/usr/local/bin/filebrowser-run
```

`filebrowser-run` is:

```sh
#!/bin/sh
exec /usr/local/bin/filebrowser -d /etc/filebrowser/filebrowser.db
```

`/etc/rc.minimal` supervises it automatically and restarts it if it exits.

## Access

```text
http://DEVICE_IP:8080
```

The root scope is `/`, so the internal eMMC, `/mnt/sd`, `/system`, `/proc` and everything else is visible. Treat the admin account as root-equivalent for files.

## Dashboard service row

The Services page includes **File Web UI**:

- Start: removes `/run/no_filebrowser` and starts the process.
- Stop: creates `/run/no_filebrowser` and kills the process.
- Restart: stop + start.

## Security

- LAN-only by default. Do **not** port-forward it directly to the internet.
- Change the default password immediately.
- For remote access, put it behind WireGuard/Tailscale or a TLS reverse proxy.
- Filebrowser upstream is archived; it still works, but it no longer receives security fixes. If this matters, replace it with a maintained file server (for example Dufs or a WebDAV server) behind the same supervisor.

## Troubleshooting

- `curl http://127.0.0.1:8080/` only works if the loopback interface is up (`ip link set lo up`).
- Check `/var/log/filebrowser.log`.
- If the port is busy, choose another with `filebrowser config set --port 8081`.
