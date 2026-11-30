#!/usr/bin/env python3
"""Read-only LWCLONEU2_WEB Linux hidraw diagnostic; no configuration or output writes."""
import argparse
import errno
import fcntl
import os
from pathlib import Path
import time

# Linux generic ioctl encoding (including x86-64 CachyOS).
REPORT_LEN = 13  # leading report number 0 + 12 payload bytes
SET_FEATURE = (3 << 30) | (REPORT_LEN << 16) | (ord('H') << 8) | 6
GET_FEATURE = (3 << 30) | (REPORT_LEN << 16) | (ord('H') << 8) | 7
CONFIG_DESCRIPTOR = bytes.fromhex('06 00 ff 09 01 a1 01 15 00 26 ff 00 75 08 95 0c 09 01 b1 02 c0')

def attr(path, name):
    try:
        return (path / name).read_text().strip()
    except OSError:
        return None

def discover():
    matches = []
    for node in sorted(Path('/sys/class/hidraw').glob('hidraw*')):
        hid = (node / 'device').resolve()
        ancestors = (hid, *hid.parents)
        usb = next((p for p in ancestors if attr(p, 'idVendor') is not None), None)
        if usb is None or attr(usb, 'idVendor').lower() != 'fafa':
            continue
        pid = attr(usb, 'idProduct') or '?'
        iface = next((attr(p, 'bInterfaceNumber') for p in ancestors if attr(p, 'bInterfaceNumber') is not None), '?')
        dev = '/dev/' + node.name
        try:
            desc = (hid / 'report_descriptor').read_bytes()
        except OSError as e:
            desc = b''
            print(f'{dev}: descriptor unavailable: {e}')
        expected = '00' if pid == '0147' else '02' if pid in {f'{i:04x}' for i in range(0xf0,0x100)} else '?'
        is_config = desc == CONFIG_DESCRIPTOR and iface == expected and expected != '?'
        print(f'{dev}: fafa:{pid} interface={iface} descriptor_bytes={len(desc)} read={os.access(dev,os.R_OK)} write={os.access(dev,os.W_OK)} configurator={is_config}')
        if is_config:
            matches.append(dev)
    return matches

def probe(fd, seq, cmd, offset, label):
    q = bytearray(REPORT_LEN)
    q[1:6] = bytes((0xc9, seq, cmd, offset & 255, offset >> 8))
    start = time.monotonic()
    try:
        n = fcntl.ioctl(fd, SET_FEATURE, q, True)
    except OSError as e:
        print(f'{label}: SET_FEATURE failed: errno={e.errno} {e.strerror}')
        return None
    last = ''
    while time.monotonic() - start < 1.0:
        b = bytearray(REPORT_LEN)
        try:
            got = fcntl.ioctl(fd, GET_FEATURE, b, True)
        except OSError as e:
            print(f'{label}: SET_FEATURE returned {n}; GET_FEATURE failed: errno={e.errno} {e.strerror}')
            return None
        raw = bytes(b[:got])
        last = raw.hex(' ')
        if len(raw) == 13 and raw[0] == 0:
            raw = raw[1:]
        if len(raw) == 12 and raw[:3] == bytes((0xc9, seq, cmd)) and raw[3] != 255:
            print(f'{label}: SET={n} GET={got} status={raw[3]} data={raw[4:].hex(" ")} time={round((time.monotonic()-start)*1000)}ms')
            return raw[4:] if raw[3] == 0 else None
        time.sleep(.01)
    print(f'{label}: SET_FEATURE returned {n}; response timeout; last={last}')
    return None

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--full', action='store_true', help='Read every configuration byte and check generation before and after')
    parser.add_argument('--device', help='Select a listed configurator hidraw node if several are attached')
    args = parser.parse_args()
    matches = discover()
    if args.device:
        if args.device not in matches:
            raise SystemExit('Refusing to send reports: selected node does not match the known configurator descriptor and interface.')
        dev = args.device
    elif len(matches) == 1:
        dev = matches[0]
    else:
        raise SystemExit('No unique verified configurator interface; send the listing above. If multiple matches, use --device /dev/hidrawN.')
    print(f'Using {dev}; only read-only firmware commands will be sent.')
    try:
        fd = os.open(dev, os.O_RDWR | os.O_CLOEXEC)
    except OSError as e:
        raise SystemExit(f'OPEN failed: errno={e.errno} {e.strerror}')
    try:
        state = probe(fd, 1, 13, 0, 'USB state (local)')
        if state is None:
            return
        print(f'Protocol={state[2]} enumerated_mask={state[0]} saved_mask={state[1]} peer_ready={bool(state[5]&1)} matched={bool(state[5]&2)} generation={int.from_bytes(state[6:8],"little")}')
        probe(fd, 2, 20, 1, 'USB MCU diagnostics (local)')
        if state[2] not in (8, 9, 10):
            print('Unexpected protocol; stopping here.')
            return
        probe(fd, 3, 20, 0, 'Mega diagnostics (UART)')
        info = probe(fd, 4, 1, 0, 'Configuration info (UART)')
        if info is not None and info[0] == state[2]:
            size = int.from_bytes(info[1:3], 'little')
            if size != (1393 if state[2] == 8 else 1425):
                raise SystemExit(f'Unexpected configuration size {size}')
            offsets = range(0, size, 8) if args.full else (0,8,16,8,24,8)
            failures = 0
            for seq, offset in enumerate(offsets, 5):
                if probe(fd, seq & 255, 2, offset, f'Configuration byte {offset}') is None:
                    failures += 1
                    if args.full: break
                if not args.full: time.sleep(.1)
            after = probe(fd, 249, 1, 0, 'Configuration info after reads')
            probe(fd, 250, 20, 0, 'Mega diagnostics after reads')
            probe(fd, 251, 20, 1, 'USB diagnostics after reads')
            if failures or after is None or after[5:7] != info[5:7]:
                raise SystemExit('Read test FAILED or configuration changed during test')
            print(f'Read test passed ({len(offsets)} requests); generation unchanged.')
    finally:
        os.close(fd)

if __name__ == '__main__':
    main()
