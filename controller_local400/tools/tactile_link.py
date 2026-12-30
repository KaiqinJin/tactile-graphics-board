"""LOCAL400 client using the 600-bit transport; never auto-arms.

Use one client at a time per UART, configured with a short read timeout (at
most 50 ms). A fresh PING/PONG barrier precedes each request so buffered ACKs
from a previous operation cannot confirm a new request. Errors never trigger
an automatic motion retry. Call stop_best_effort() on application failure;
its return value reports transmission only, not physical stop confirmation.
"""
import time

try:
    from random import getrandbits
except ImportError:
    getrandbits = None

_token = None


class ControllerError(Exception):
    pass


def _ms():
    return time.ticks_ms() if hasattr(time, "ticks_ms") else int(time.monotonic() * 1000)


def _elapsed(now, start):
    return time.ticks_diff(now, start) if hasattr(time, "ticks_diff") else now - start


def _next_token():
    global _token
    if _token is None:
        # Randomize the first token across process/board restarts. Thereafter
        # increment globally so even separate clients cannot reuse a token.
        _token = getrandbits(32) if getrandbits else (_ms() * 2654435761) & 0xffffffff
    _token = (_token + 1) & 0xffffffff
    return _token


def crc(data):
    value = 0
    for byte in data:
        value ^= byte
        for _ in range(8):
            value = ((value << 1) ^ 7) & 255 if value & 128 else (value << 1) & 255
    return value


def pack_grid(grid):
    if len(grid) != 30 or any(len(row) != 20 for row in grid):
        raise ValueError("Expected exactly 30 rows x 20 columns")
    data = bytearray(75)
    for row in range(30):
        for col in range(20):
            value = grid[row][col]
            if value not in (0, 1):
                raise ValueError("Grid values must be 0/1")
            bit = row * 20 + col
            if value:
                data[bit // 8] |= 1 << (bit % 8)
    return bytes(data)


def packet(data):
    if len(data) != 75:
        raise ValueError("Expected exactly 75 bytes")
    data = bytes(data)
    return b"\xa5\x5a\x4b" + data + bytes([crc(data)])



ACTIVE_ROWS = 20
ACTIVE_COLS = 20


def validate_local_frame(data):
    if len(data) != 75:
        raise ValueError("Expected exactly 75 bytes")
    if any(data[50:]):
        raise ValueError("LOCAL400 only supports rows 0..19; rows 20..29 must be zero")
    return bytes(data)


def pack_local_grid(grid):
    if len(grid) != 20 or any(len(row) != 20 for row in grid):
        raise ValueError("Expected exactly 20 rows x 20 columns for LOCAL400")
    return pack_grid(list(grid) + [[0] * 20 for _ in range(10)])


class Client:
    def __init__(self, uart, log=None):
        self.uart = uart
        self.log = log
        self.partial = bytearray()

    def _send(self, data):
        try:
            count = self.uart.write(data)
        except Exception as error:
            raise ControllerError("UART write failed: " + str(error))
        if count != len(data):
            raise ControllerError("UART short write; do not retry motion automatically")

    def wait(self, prefix, seconds, exact=False):
        if seconds <= 0:
            raise ValueError("Timeout must be positive")
        start = _ms()
        while _elapsed(_ms(), start) < int(seconds * 1000):
            try:
                chunk = self.uart.read(1)
            except Exception as error:
                raise ControllerError("UART read failed: " + str(error))
            if not chunk:
                time.sleep(0.002)
                continue
            byte = chunk[0]
            if byte in (10, 13):
                if not self.partial:
                    continue
                # Firmware responses are ASCII. Plain decode() is compatible
                # with CanMV/MicroPython without the CPython errors parameter.
                line = bytes(self.partial).decode()
                self.partial = bytearray()
                if self.log:
                    self.log(line)
                if line.startswith(("ERR", "FAULT", "STOPPED")):
                    raise ControllerError(line)
                if line.startswith("TACTILE ") and "BOOT" in line:
                    raise ControllerError("Controller rebooted; recommission before motion")
                if line == prefix or (not exact and (line.startswith(prefix + ";") or line.startswith(prefix + " "))):
                    return line
            else:
                if byte < 32 or byte > 126:
                    self.partial = bytearray()
                    raise ControllerError("Invalid response byte; check baud rate/wiring")
                self.partial.append(byte)
                if len(self.partial) > 400:
                    raise ControllerError("Overlong response")
        raise ControllerError("Timeout waiting for " + prefix)

    def synchronize(self):
        token = str(_next_token())
        self._send(("PING " + token + "\n").encode())
        return self.wait("PONG " + token, 3, exact=True)

    def command(self, line, expect="ACCEPTED", seconds=3):
        if "\n" in line or "\r" in line:
            raise ValueError("One command per call")
        if not line or any(ord(ch) < 32 or ord(ch) > 126 for ch in line):
            raise ValueError("Commands must contain printable ASCII")
        if seconds <= 0:
            raise ValueError("Timeout must be positive")
        self.synchronize()
        self._send(line.encode() + b"\n")
        return self.wait(expect, seconds)

    def upload(self, data):
        message = packet(validate_local_frame(data))
        self.synchronize()
        self._send(message)
        return self.wait("FRAME OK", 3)

    def require_local400(self):
        reply = self.command("S", expect="S")
        fields = set(reply.split())
        if not {"v=17.0", "profile=LOCAL400", "active=20x20", "q_min=-225", "q_max=0"}.issubset(fields):
            raise ControllerError("Firmware profile mismatch: LOCAL400 V17 required")
        return reply

    def write(self, data):
        validate_local_frame(data)
        self.require_local400()
        self.upload(data)
        self.command("W")
        return self.wait("WRITE OK", 1500)

    def stop(self):
        # STOP must not wait for a freshness barrier; either source may stop.
        self._send(b"STOP\n")

    def stop_best_effort(self):
        try:
            self.stop()
            return True
        except Exception:
            return False
