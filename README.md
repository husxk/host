# hostfs

NAS server written in modern C++:

- `hostfsd` – the file server daemon
- `hostfs-cli` – command line client

## Requirements

- **Docker** (recommended), or locally:
  - GCC with **C++20** support
  - **CMake** ≥ 3.20
  - **rapidjson** (headers only)

## Build in Docker

```bash
./scripts/docker/build_image.sh   # build the host-dev-env image
./scripts/docker/build.sh         # run make inside the container
./scripts/docker/run.sh           # interactive shell, repo mounted at /workspace
```

`build.sh` forwards its arguments to `make`, e.g. `./scripts/docker/build.sh clean`.

The container runs as your user, so build output stays owned by you.

## Native build

| Target          | Description                                                      |
|-----------------|------------------------------------------------------------------|
| `make`          | Configure and build                                              |
| `make run`      | Run `build/server/hostfsd`                                       |
| `make test`     | Build and run tests                                              |
| `make coverage` | Build with coverage and write a report to `build-coverage/`      |
| `make stage`    | Install into `stage/` (`PREFIX=/usr` by default)                 |
| `make package`  | Collect `stage/` and scripts into `package/hostfs-<ver>/`        |
| `make clean`    | Remove `build/`, `build-coverage/`, `stage/` and `package/`      |

## Install

Requirements on the target machine (Debian trixie or newer):

- systemd ≥ 257
- glibc ≥ 2.41 (binaries are built on Debian trixie)
- GNU coreutils ≥ 9.3

```bash
./scripts/docker/build.sh package
# copy package/hostfs-<ver>/ to the target, then on the target:
sudo ./install.sh [--enable] [--overwrite]
```

| Flag          | Description                                                  |
|---------------|--------------------------------------------------------------|
| `--enable`    | Enable and start `hostfsd.service`                           |
| `--overwrite` | Replace existing configs in `/etc/hostfs` with the defaults  |

Without `--enable` the service is installed but not started, so the config can be adjusted first.
Reinstalling over a running daemon is safe; it is restarted with the new binary.

### Installed layout

| Path                                       | Content                    | Owner / mode       |
|--------------------------------------------|----------------------------|--------------------|
| `/usr/bin/hostfsd`, `/usr/bin/hostfs-cli`  | binaries                   | root               |
| `/etc/hostfs/`                             | config files               | root               |
| `/usr/lib/systemd/system/hostfsd.service`  | systemd unit               | root               |
| `/usr/lib/sysusers.d/hostfs.conf`          | `_hostfs` system user      | root               |
| `/var/lib/hostfs/`                         | served files (`root_path`) | `_hostfs`, `0700`  |
| `/run/hostfs/hostfsd.sock`                 | local socket               | `_hostfs`, `0660`  |

### Client access

Only members of the `_hostfs` group can connect to the daemon:

```bash
sudo usermod -aG _hostfs <user>   # takes effect after the user logs in again
id <user>                         # check group membership
```

### Configuration

Edit `/etc/hostfs/hostfsd.json` and run `sudo systemctl restart hostfsd`.
Reinstalling keeps the edited config; `--overwrite` resets it.

The service can only write to `/var/lib/hostfs` (`ProtectSystem=strict`).
To serve a different `root_path`, give the directory to `_hostfs` and allow it in a drop-in:

```bash
sudo chown _hostfs:_hostfs /srv/data && sudo chmod 0700 /srv/data
sudo systemctl edit hostfsd       # add: [Service] ReadWritePaths=/srv/data
```

Logs: `journalctl -u hostfsd`.

## Uninstall

Run from the same package directory that was installed:

```bash
sudo ./uninstall.sh [--purge]
```

By default configs, data and the `_hostfs` user are kept.
`--purge` also removes `/etc/hostfs`, `/var/lib/hostfs` (**all served files**) and the `_hostfs` user and group.

