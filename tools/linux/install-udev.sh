#!/bin/sh
set -eu
cd "$(dirname "$0")"
if [ "$(id -u)" -ne 0 ]; then
    echo 'Run with sudo: sudo sh tools/linux/install-udev.sh' >&2
    exit 1
fi
install -m 0644 70-lwcloneu2-web.rules /etc/udev/rules.d/70-lwcloneu2-web.rules
udevadm control --reload-rules
udevadm trigger --subsystem-match=hidraw
printf '%s\n' 'Rules installed. Unplug and reconnect your Mega, then reauthorise it in the browser.'
