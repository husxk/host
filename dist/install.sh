#!/bin/sh
set -eu

enable=0
config_update=none

for arg in "$@"; do
    case "$arg" in
        --enable) enable=1 ;;
        --overwrite) config_update=all ;;
        *) echo "usage: $0 [--enable] [--overwrite]" >&2; exit 2 ;;
    esac
done

if [ "$(id -u)" -ne 0 ]; then
    echo "install.sh: must be run as root" >&2
    exit 1
fi

cd "$(dirname "$0")"

cp -R --remove-destination usr/. /usr/
cp -R --update="$config_update" etc/. /etc/

systemd-sysusers
systemctl daemon-reload
systemctl try-restart hostfsd.service

if [ "$enable" -eq 1 ]; then
    systemctl enable --now hostfsd.service
else
    echo "install.sh: installed, start with: systemctl enable --now hostfsd.service"
fi
