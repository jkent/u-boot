#!/usr/bin/env python3
# SPDX-FileCopyrightText: Copyright (C) 2026 Jeff Kent <jeff@jkent.net>
# SPDX-License-Identifier: MIT

from io import BytesIO
from os import path, SEEK_END
from pathlib import Path
from serial import Serial
from serial.tools.miniterm import Miniterm
from sys import exit, stderr
from time import sleep, time
from zlib import crc32


ROOT_DIR = Path(path.dirname(__file__), '..').resolve()
SPL_BIN = Path(ROOT_DIR, 'spl', 'u-boot-spl.bin').resolve()
UBOOT_BIN = Path(ROOT_DIR, 'u-boot.bin').resolve()

def batched(data: bytearray, n: int):
    view = memoryview(data)
    for i in range(0, len(view), n):
        yield view[i : i + n]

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
        self._length = 0

    def reset(self):
        self.serial.rts = True
        sleep(0.25)
        self.serial.flushInput()
        self.serial.rts = False
        sleep(0.25)

    def raw_read(self, nbytes=1, timeout=None):
        old_timeout = self.serial.timeout
        if timeout is not None:
            self.serial.timeout = timeout
        data = self.serial.read(nbytes)
        if timeout is not None:
            self.serial.timeout = old_timeout
        if self.serial.cts:
            raise Loader.PowerLossError
        #print(f'r{len(data)} {data[:16]}')
        return data

    def raw_write(self, data):
        #print(f'w{len(data)} {data[:16]}')
        self.serial.write(data)
        if self.serial.cts:
            raise Loader.PowerLossError
        self.serial.flush()

    def run_spl(self, file):
        power = False

        while True:
            tiny = False
            large = False

            if self.serial.cts:
                power = True
                print('Waiting for device to power on... ', file=stderr, end='', flush=True)
                while self.serial.cts:
                    sleep(0.01)
                print('OK', file=stderr)
                sleep(0.25)

            try:
                self.serial.baudrate = 19200
                self.reset()
                remaining = 16 << 10
                self.raw_write(file.read(1))
                response = self.raw_read(timeout=0.1)
                if response == b'': # no response, carry on with 512 boot
                    print('Trying tiny bootstrap... ', file=stderr, end='', flush=True)
                    tiny = True
                    self.raw_write(file.read(511))
                    remaining -= 512
                    response = self.raw_read()
                    if response == b'': # no response from 512 boot, carry on with 16 KiB boot
                        large = True
                        print('Timeout', file=stderr)
                        print('Trying standard bootstrap...', file=stderr)
                        with Progress(remaining) as bar:
                            while remaining > 0:
                                chunk = file.read(512).ljust(512, b'\0')
                                self.raw_write(chunk)
                                remaining -= len(chunk)
                                bar.add(len(chunk))
                        self.serial.baudrate = 115200
                        response = self.raw_read()
                if response == b'U': # 512 boot was successful and waiting at 115200 baud
                    self.serial.baudrate = 115200
                    if tiny:
                        print('OK', file=stderr)
                    if power:
                        print('You may now release the power switch', file=stderr)
                    if self._fast:
                        self.raw_write(b'Uf')
                        self.serial.baudrate = 1500000
                    print('Loading rest of SPL...', file=stderr)
                    self.raw_write(b'Uw')
                    with Progress(remaining) as bar:
                        while remaining > 0:
                            chunk = file.read(512).ljust(512, b'\0')
                            self.raw_write(chunk)
                            remaining -= len(chunk)
                            bar.add(len(chunk))
                    self.serial.baudrate = 115200
                    response = self.query()
                if response == b'spl': # SPL running and waiting at 115200 baud
                    if self._fast:
                        self.set_baudrate(1500000)
                    if large:
                        print('Success!', file=stderr)
                        if power:
                            print('You may now release the power switch', file=stderr)
                    return True
                raise Loader.CommunicationError
            except Loader.PowerLossError:
                print('Power lost')

    def spl_write(self, buf):
        assert len(buf) <= 255
        data = bytearray(len(buf) + 2)
        data[0] = len(buf)
        data[1:1 + len(buf)] = buf
        data[len(buf) + 1] = (0x55 + len(buf) + sum(buf)) & 0xFF
        self.raw_write(data)

    def spl_read(self):
        try:
            len = self.raw_read()[0]
        except IndexError:
            raise Loader.CommunicationError from None
        data = self.raw_read(len + 1)
        checksum = (0x55 + len + sum(data[:-1])) & 0xFF
        if checksum != data[-1]:
            raise Loader.CommunicationError from None
        return data[:-1]

    def query(self):
        self.raw_write(b'\0')
        if self.raw_read() == b'\xAA':
            self.spl_write(b'query')
            return self.spl_read()
        return None

    def set_baudrate(self, baudrate: int):
        self.spl_write(b'baud')
        self.spl_write(baudrate.to_bytes(4, 'little'))
        self.serial.baudrate = baudrate
        self.serial.reset_input_buffer()
        return self.query()

    def write(self, file, address, length=None):
        cur = file.tell()
        maxlength = file.seek(0, SEEK_END)
        file.seek(cur)
        if length is None or length > maxlength:
            length = maxlength

        with Progress(length) as bar:
            for _ in range(0, length, 64<<10):
                chunk_length = min(length, 64<<10)
                self.spl_write(b'write')
                self.spl_write(address.to_bytes(4, 'little'))
                self.spl_write(chunk_length.to_bytes(4, 'little'))
                local_crc = 0
                while chunk_length > 0:
                    sector = file.read(512)
                    local_crc = crc32(sector, local_crc)
                    self.raw_write(sector)
                    chunk_length -= len(sector)
                    length -= len(sector)
                    address += len(sector)
                    bar.add(len(sector))
                remote_crc = int.from_bytes(self.spl_read(), 'little')
                if remote_crc != local_crc:
                    raise Loader.CommunicationError

    def read(self, file, address, length):
        with Progress(length) as bar:
            for _ in range(0, length, 64<<10):
                chunk_length = min(length, 64<<10)
                self.spl_write(b'read')
                self.spl_write(address.to_bytes(4, 'little'))
                self.spl_write(chunk_length.to_bytes(4, 'little'))
                local_crc = 0
                while chunk_length > 0:
                    sector = self.raw_read(512)
                    local_crc = crc32(sector, local_crc)
                    file.write(sector)
                    chunk_length -= len(sector)
                    length -= len(sector)
                    address += len(sector)
                    bar.add(len(sector))
                remote_crc = int.from_bytes(self.spl_read(), 'little')
                if remote_crc != local_crc:
                    raise Loader.CommunicationError

    def execute(self, address):
        self.spl_write(b'exec')
        self.spl_write(address.to_bytes(4, 'little'))

    def run_image(self, file, address=0x8000):
        self.write(file, address)
        self.set_baudrate(115200)
        self.execute(address)
        return True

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
    serial = Serial('/dev/ttyUSB0')
    loader = Loader(serial)
    with open(SPL_BIN, 'rb') as file:
        if not loader.run_spl(file):
            exit(1)
    print('Loading U-Boot...', file=stderr)
    with open(UBOOT_BIN, 'rb') as file:
        if not loader.run_image(file):
            exit(1)
    terminal(serial)
