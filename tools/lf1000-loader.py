#!/usr/bin/env python3
# SPDX-FileCopyrightText: Copyright (C) 2026 Jeff Kent <jeff@jkent.net>
# SPDX-License-Identifier: MIT

from io import BytesIO
from itertools import batched
from os import path, SEEK_END
from pathlib import Path
from serial import Serial
from serial.tools.miniterm import Miniterm
from sys import exit, stderr
from time import sleep, time
from zlib import crc32


ROOT_DIR = Path(path.dirname(__file__), '..').resolve()
UBOOT_BIN = Path(ROOT_DIR, 'u-boot-with-spl.bin').resolve()

class Progress:
    def __init__(self, total):
        self._max = total or 1
        self._value = 0
        self._start = time()

    def __enter__(self):
        return self

    def __exit__(self, exc_type, exc_val, exc_tb):
        if exc_type is None:
            self._value = self._max
            self._update()
        if self._value > 0:
            self._draw('')
        return False

    @staticmethod
    def _draw(bar):
        if bar == '':
            print(file=stderr)
        else:
            print(f'\r{bar}', end='', file=stderr, flush=True)

    def _format(self, percent, total, remaining):
        bar = '▒' * int(percent * 50) + '░' * (50 - int(percent * 50))
        total_str = f'{total // 60:02d}:{total % 60:02d}'
        remaining_str = f'{remaining // 60:02d}:{remaining % 60:02d}'
        return f'[{bar}] {int(percent * 100):3d}% {remaining_str}/{total_str}'

    def _update(self):
        percent = self._value / self._max
        elapsed = time() - self._start
        total = int((elapsed / self._value) * self._max) if self._value else 0
        remaining = int((elapsed / self._value) * (self._max - self._value)) if self._value else 0
        self._draw(self._format(percent, total, remaining))

    def add(self, increment):
        self._value += increment
        self._update()

class Loader:
    class CommunicationError(RuntimeError):
        pass

    class PowerLossError(RuntimeError):
        pass

    def __init__(self, serial, fast=True):
        self.serial = serial
        self.serial.timeout = 1
        self._fast = fast

    def load(self, file):
        while True:
            if self.serial.cts:
                print('Waiting for device to power on... ', file=stderr, end='', flush=True)
                while self.serial.cts:
                    sleep(0.01)
                print('OK', file=stderr)
                sleep(0.25)

            try:
                self.serial.baudrate = 19200
                self.reset()
                bootstrap_remaining = 16 << 10
                self.raw_write(file.read(1))
                response = self.raw_read()
                if response == b'U': # We're already booted and running at 19200 baud
                    self.serial.baudrate = 115200
                    print('You may now release the power switch', file=stderr)
                    file.fseek(16 << 10)
                    bootstrap_remaining -= 16 << 10
                elif response == b'': # No response, carry on with 512 boot
                    print('Trying tiny bootstrap... ', file=stderr, end='', flush=True)
                    self.raw_write(file.read(511))
                    bootstrap_remaining -= 512
                    response = self.raw_read()
                    if response == b'U': # 512 boot was sucessful
                        self.serial.baudrate = 115200
                        print('OK', file=stderr)
                        print('You may now release the power switch', file=stderr)
                        if self._fast:
                            self.set_baudrate(1500000)
                        print('Loading rest of SPL...', file=stderr)
                        self.write(file, bootstrap_remaining)
                    elif response == b'': # No response from 512 boot, carry on with 16 KiB boot
                        print('Timeout', file=stderr)
                        print('Trying standard bootstrap...', file=stderr)
                        with Progress(bootstrap_remaining) as bar:
                            while bootstrap_remaining > 0:
                                chunk = file.read(512).ljust(512, b'\0')
                                self.raw_write(chunk)
                                bootstrap_remaining -= len(chunk)
                                bar.add(len(chunk))
                        response = self.raw_read()
                        if response == b'U': # 16 KiB boot was sucessful
                            self.serial.baudrate = 115200
                            print('Success!', file=stderr)
                            print('You may now release the power switch', file=stderr)
                            if self._fast:
                                self.set_baudrate(1500000)
                        elif response == b'':
                            print('Loading SPL failed')
                            return False
                        else:
                            raise Loader.CommunicationError
                    else:
                        raise Loader.CommunicationError
                else:
                    raise Loader.CommunicationError
                self.address(0x108000)
                print('Loading rest of U-Boot...', file=stderr)
                self.write(file)
                self.exec()
                return True
            except Loader.CommunicationError:
                raise
            except Loader.PowerLossError:
                print('Power lost')

    def reset(self):
        self.serial.rts = True
        sleep(0.25)
        self.serial.flushInput()
        self.serial.rts = False
        sleep(0.25)

    def raw_read(self, nbytes=1):
        data = self.serial.read(nbytes)
        return data

    def raw_write(self, data):
        self.serial.write(data)
        self.serial.flush()
        if self.serial.cts:
            raise Loader.PowerLossError

    def write(self, file_or_data, length=None):
        if isinstance(file_or_data, (bytes, bytearray)):
            file = BytesIO(file_or_data)
        else:
            file = file_or_data

        if length is None:
            pos = file.tell()
            length = file.seek(0, SEEK_END) - pos
            file.seek(pos)

        if length > 0:
            remaining = length
            with Progress(length) as bar:
                while remaining:
                    chunk = file.read(min(remaining, 64 << 10))
                    self.raw_write(b'Uw' + (len(chunk) - 1).to_bytes(2, 'little'))
                    for sector in batched(chunk, 512):
                        self.raw_write(sector)
                        bar.add(len(sector))
                        remaining -= len(sector)
                    remote_crc32 = int.from_bytes(self.raw_read(4), 'little')
                    if remote_crc32 != crc32(chunk):
                        raise Loader.CommunicationError

    def sync(self):
        self.serial.baudrate = 19200
        self.serial.send_break(0.1)
        if self.raw_read() == b'U':
            self.serial.flushInput()
            self.serial.baudrate = 115200
            return True
        return False

    def exec(self):
        self.sync()
        self.raw_write(b'Ue')

    def set_baudrate(self, baudrate):
        if baudrate == 115200:
            self.sync()
        elif baudrate == 1500000:
            self.raw_write(b'Uf')
            self.serial.baudrate = baudrate
        else:
            print('unsupported baudrate', file=stderr)

    def address(self, addr):
        self.raw_write(b'Ua' + addr.to_bytes(4, 'little'))

def terminal(serial):
    print('Press ^] to exit terminal session')
    term = Miniterm(serial, eol='lf', filters=['default'])
    term.set_rx_encoding('utf-8')
    term.set_tx_encoding('utf-8')
    term.start()
    try:
        term.join()
    finally:
        term.close()
        print('')

if __name__ == '__main__':
    serial = Serial('/dev/ttyUSB0', 115200)
    loader = Loader(serial)
    with open(UBOOT_BIN, 'rb') as file:
        if not loader.load(file):
            exit(1)
    terminal(serial)
