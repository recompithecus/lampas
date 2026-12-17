#!/usr/bin/env nix-shell
#!nix-shell -i python3 -p python3
"""Read complete v1 frames until EOF (or --count); print JSONL without sending anything."""
import argparse
import json
import socket
import sys
import time


def connect(endpoint, wait):
    tcp = ':' in endpoint and '/' not in endpoint
    if tcp:
        host, port = endpoint.rsplit(':', 1)
        address = (host.strip('[]'), int(port))
    deadline = time.monotonic() + wait
    while True:
        try:
            if tcp:
                return socket.create_connection(address, timeout=2)
            with_timeout = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
            try:
                with_timeout.connect(endpoint)
            except OSError:
                with_timeout.close()
                raise
            return with_timeout
        except (ConnectionRefusedError, FileNotFoundError):
            if time.monotonic() >= deadline:
                raise
            time.sleep(.005)


def read(endpoint, count, wait):
    previous = None
    with connect(endpoint, wait) as sock, sock.makefile('rb') as stream:
        sock.settimeout(20)
        n = 0
        while not count or n < count:
            line = stream.readline(2048)
            if not line or not line.endswith(b'\n'):
                if count or len(line) >= 2048:
                    raise ValueError('missing or oversized frame')
                break  # disconnect discards an incomplete final frame
            frame = json.loads(line)
            if frame['version'] != 1:
                raise ValueError('unknown companion protocol version')
            u, dropped = frame['update'], frame['dropped']
            if previous and u - previous[0] != 1 + dropped - previous[1]:
                raise ValueError(f'unaccounted update gap at {u}')
            previous = u, dropped
            sys.stdout.buffer.write(line)
            n += 1
        if not n:
            raise ValueError('no snapshots received')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('endpoint')
    parser.add_argument('--wait', type=float, default=0, help='seconds to wait for startup')
    parser.add_argument('--count', type=int, default=0)
    args = parser.parse_args()
    read(args.endpoint, args.count, args.wait)
