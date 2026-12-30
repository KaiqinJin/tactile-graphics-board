"""Host-only tests: scripted UART responses, no physical controller attached."""
from pathlib import Path
import sys
from types import SimpleNamespace
import unittest
from unittest.mock import patch

TOOLS = Path(__file__).resolve().parents[1] / "tools"
sys.path.insert(0, str(TOOLS))
import tactile_link as link
import canmv_link_example as canmv
import send_pattern as cli


class Clock:
    """MicroPython-style wrapping ticks, advanced by each simulated read."""
    period = 1 << 30

    def __init__(self):
        self.now = 0

    def ticks_ms(self):
        return self.now % self.period

    def ticks_diff(self, a, b):
        return ((a - b + self.period // 2) % self.period) - self.period // 2

    def sleep(self, seconds):
        self.now += int(seconds * 1000)


class UART:
    def __init__(self, clock, callback=None, initial=b""):
        self.clock = clock
        self.status_reply = b"S v=17.0 profile=LOCAL400 active=20x20 q_min=-225 q_max=0\n"
        self.callback = callback
        self.pending = bytearray(initial)
        self.writes = []
        self.fail_write = None
        self.fail_read = False
        self.short_write = False
        self.empty_advance = 1000

    def __enter__(self):
        return self

    def __exit__(self, *args):
        return False

    def reset_input_buffer(self):
        self.pending = bytearray()

    def reply(self, data):
        self.pending.extend(data)

    def write(self, data):
        data = bytes(data)
        self.writes.append(data)
        if self.fail_write is not None:
            raise self.fail_write
        if self.short_write:
            return max(0, len(data) - 1)
        if data == b"S\n":
            self.reply(self.status_reply)
        elif self.callback:
            self.callback(self, data)
        elif data.startswith(b"PING "):
            self.reply(b"PONG " + data[5:])
        elif data.startswith(b"\xa5\x5a"):
            self.reply(b"FRAME OK\r\n")
        elif data == b"W\n":
            self.reply(b"ACCEPTED\nWRITE OK\n")
        elif data == b"READ\n":
            self.reply(b"READ READY; POWER DISABLED; ARM AND HOME BEFORE NEXT WRITE\n")
        return len(data)

    def read(self, count):
        if self.fail_read:
            raise OSError("read disconnected")
        if not self.pending:
            self.clock.now += self.empty_advance
            return None
        self.clock.now += 1
        value = self.pending[:count]
        del self.pending[:count]
        return bytes(value)


def ping_only(uart, data):
    if data.startswith(b"PING "):
        uart.reply(b"PONG " + data[5:])


class HostTests(unittest.TestCase):
    def setUp(self):
        self.clock = Clock()
        self.clock_patch = patch.object(link, "time", self.clock)
        self.clock_patch.start()
        self.addCleanup(self.clock_patch.stop)

    def test_crc_known_standard_vector(self):
        self.assertEqual(link.crc(b"123456789"), 0xF4)
        self.assertEqual(link.crc(bytes(75)), 0)

    def test_pack_row_major_lsb_first_corners_and_row_boundary(self):
        grid = [[0] * 20 for _ in range(30)]
        for row, col in [(0, 0), (0, 19), (1, 3), (29, 19)]:
            grid[row][col] = 1
        expected = bytearray(75)
        expected[0] = 1
        expected[2] = 0x88
        expected[74] = 0x80
        self.assertEqual(link.pack_grid(grid), bytes(expected))
        self.assertEqual(link.pack_grid([[1] * 20 for _ in range(30)]), b"\xff" * 75)

    def test_pack_rejects_wrong_dimensions_and_nonbinary_values(self):
        for grid in ([[0] * 20 for _ in range(29)], [[0] * 19 for _ in range(30)],
                     [[2] * 20 for _ in range(30)], [[-1] * 20 for _ in range(30)]):
            with self.assertRaises(ValueError):
                link.pack_grid(grid)

    def test_packet_matches_wire_frame_and_checks_length(self):
        frame = bytes(range(75))
        message = link.packet(frame)
        self.assertEqual(len(message), 79)
        self.assertEqual(message[:3], b"\xa5\x5a\x4b")
        self.assertEqual(message[3:-1], frame)
        self.assertEqual(message[-1], link.crc(frame))
        for size in (0, 74, 76):
            with self.assertRaises(ValueError):
                link.packet(bytes(size))

    def test_write_then_read_success_never_auto_arms_or_homes(self):
        uart = UART(self.clock)
        client = link.Client(uart)
        self.assertEqual(client.write(bytes(75)), "WRITE OK")
        self.assertTrue(client.command("READ", expect="READ READY").startswith("READ READY"))
        non_ping = [x for x in uart.writes if not x.startswith(b"PING ")]
        self.assertEqual(non_ping, [b"S\n", link.packet(bytes(75)), b"W\n", b"READ\n"])
        pings = [x for x in uart.writes if x.startswith(b"PING ")]
        self.assertEqual(len(pings), 4)  # status profile barrier precedes upload/write/read
        self.assertEqual(len(set(pings)), 4)

    def test_stale_acks_cannot_confirm_missing_current_write_completion(self):
        def respond(uart, data):
            ping_only(uart, data)
            if data.startswith(b"\xa5\x5a"):
                uart.reply(b"FRAME OK\n")
            elif data == b"W\n":
                uart.reply(b"ACCEPTED\n")
        uart = UART(self.clock, respond, b"FRAME OK\nACCEPTED\nWRITE OK\n")
        uart.empty_advance = 1500001
        with self.assertRaisesRegex(link.ControllerError, "Timeout waiting for WRITE OK"):
            link.Client(uart).write(bytes(75))
        self.assertEqual(uart.writes.count(b"W\n"), 1)

    def test_stale_pong_with_extra_suffix_does_not_synchronize(self):
        def respond(uart, data):
            if data.startswith(b"PING "):
                uart.reply(b"PONG " + data[5:-1] + b" stale\n")
        uart = UART(self.clock, respond)
        with self.assertRaisesRegex(link.ControllerError, "Timeout waiting for PONG"):
            link.Client(uart).upload(bytes(75))
        self.assertTrue(all(x.startswith(b"PING ") for x in uart.writes))

    def test_stale_fault_during_barrier_is_not_discarded(self):
        uart = UART(self.clock, initial=b"FAULT 11\n")
        with self.assertRaisesRegex(link.ControllerError, "FAULT 11"):
            link.Client(uart).upload(bytes(75))
        self.assertEqual(len(uart.writes), 1)

    def test_frame_rejection_never_sends_write_command(self):
        def respond(uart, data):
            ping_only(uart, data)
            if data.startswith(b"\xa5\x5a"):
                uart.reply(b"ERR FRAME BUSY/OWNER\n")
        uart = UART(self.clock, respond)
        with self.assertRaisesRegex(link.ControllerError, "ERR FRAME"):
            link.Client(uart).write(bytes(75))
        self.assertNotIn(b"W\n", uart.writes)

    def test_fault_stop_error_and_boot_are_terminal(self):
        for response in (b"FAULT 2\n", b"STOPPED\n", b"ERR RX 1\n",
                         b"TACTILE V16.1 / F446RE / BOOT DISARMED\n"):
            uart = UART(self.clock, initial=response)
            with self.assertRaises(link.ControllerError):
                link.Client(uart).wait("WRITE OK", 3)

    def test_timeout_handles_micropython_tick_wrap(self):
        self.clock.now = self.clock.period - 500
        uart = UART(self.clock, ping_only)
        with self.assertRaisesRegex(link.ControllerError, "Timeout waiting for WRITE OK"):
            link.Client(uart).wait("WRITE OK", 3)
        self.assertGreaterEqual(self.clock.now, self.clock.period + 2500)

    def test_short_write_is_not_retried(self):
        uart = UART(self.clock)
        uart.short_write = True
        with self.assertRaisesRegex(link.ControllerError, "short write"):
            link.Client(uart).upload(bytes(75))
        self.assertEqual(len(uart.writes), 1)

    def test_transport_write_and_read_failures_become_controller_errors(self):
        uart = UART(self.clock)
        uart.fail_write = OSError("write disconnected")
        with self.assertRaisesRegex(link.ControllerError, "UART write failed"):
            link.Client(uart).upload(bytes(75))
        uart.fail_write = None
        uart.fail_read = True
        with self.assertRaisesRegex(link.ControllerError, "UART read failed"):
            link.Client(uart).upload(bytes(75))

    def test_stop_does_not_wait_for_ping_and_best_effort_does_not_raise(self):
        uart = UART(self.clock, ping_only)
        client = link.Client(uart)
        self.assertTrue(client.stop_best_effort())
        self.assertEqual(uart.writes, [b"STOP\n"])
        uart.fail_write = OSError("disconnected")
        self.assertFalse(client.stop_best_effort())
        self.assertEqual(uart.writes, [b"STOP\n", b"STOP\n"])

    def test_invalid_response_bytes_and_overlong_lines_rejected(self):
        for response in (b"ARM\x00 OK\n", b"\xff\n", b"A" * 401):
            uart = UART(self.clock, initial=response)
            with self.assertRaises(link.ControllerError):
                link.Client(uart).wait("ARM OK", 3)

    def test_invalid_input_is_rejected_before_any_uart_write(self):
        uart = UART(self.clock)
        client = link.Client(uart)
        for command in ("ARM\nW", "ARM\rW", "ARM\x00", "", "启动"):
            with self.assertRaises(ValueError):
                client.command(command)
        with self.assertRaises(ValueError):
            client.command("S", seconds=0)
        with self.assertRaises(ValueError):
            client.upload(bytes(74))
        self.assertEqual(uart.writes, [])

    def test_canmv_success_writes_frame_and_enters_read(self):
        uart = UART(self.clock)
        with patch("builtins.print"):
            self.assertTrue(canmv.display_confirmed_grid(uart, [[0] * 20 for _ in range(30)]))
        self.assertIn(b"W\n", uart.writes)
        self.assertIn(b"READ\n", uart.writes)
        self.assertNotIn(b"STOP\n", uart.writes)

    def test_canmv_failure_stops_without_retrying_or_masking_original_error(self):
        def respond(uart, data):
            ping_only(uart, data)
            if data.startswith(b"\xa5\x5a"):
                uart.reply(b"ERR FRAME BUSY/OWNER\n")
            if data == b"STOP\n":
                raise OSError("STOP wire disconnected")
        uart = UART(self.clock, respond)
        with patch("builtins.print"):
            with self.assertRaisesRegex(link.ControllerError, "ERR FRAME BUSY/OWNER"):
                canmv.display_confirmed_grid(uart, [[0] * 20 for _ in range(30)])
        self.assertEqual(uart.writes.count(b"STOP\n"), 1)
        self.assertNotIn(b"W\n", uart.writes)


    def test_local_grid_mapping_and_outside_rejected_before_io(self):
        frame = link.pack_local_grid([[1] * 20 for _ in range(20)])
        self.assertEqual(frame, b"\xff" * 50 + bytes(25))
        uart = UART(self.clock)
        with self.assertRaises(ValueError):
            link.Client(uart).write(b"\xff" * 75)
        self.assertEqual(uart.writes, [])

    def test_wrong_firmware_profile_never_uploads_or_moves(self):
        uart = UART(self.clock)
        uart.status_reply = b"S v=16.1 state=0\n"
        with self.assertRaisesRegex(link.ControllerError, "profile mismatch"):
            link.Client(uart).write(bytes(75))
        self.assertNotIn(b"W\n", uart.writes)
        self.assertFalse(any(x.startswith(b"\xa5\x5a") for x in uart.writes))

    def run_cli(self, uart, extra_args):
        serial = SimpleNamespace(Serial=lambda *args, **kwargs: uart)
        with patch.dict(sys.modules, {"serial": serial}), \
             patch.object(sys, "argv", ["send_pattern.py", "--port", "TEST"] + extra_args), \
             patch.object(cli.time, "sleep", lambda seconds: None), \
             patch("builtins.print"):
            return cli.main()

    def test_pc_cli_upload_only_never_moves(self):
        uart = UART(self.clock)
        self.assertEqual(self.run_cli(uart, ["--pattern", "blank"]), 0)
        self.assertIn(link.packet(bytes(75)), uart.writes)
        self.assertNotIn(b"W\n", uart.writes)

    def test_pc_cli_write_success_enters_read(self):
        uart = UART(self.clock)
        self.assertEqual(self.run_cli(uart, ["--pattern", "all", "--write"]), 0)
        self.assertIn(link.packet(b"\xff" * 50 + bytes(25)), uart.writes)
        self.assertEqual(uart.writes.count(b"W\n"), 1)
        self.assertEqual(uart.writes.count(b"READ\n"), 1)
        self.assertNotIn(b"STOP\n", uart.writes)

    def test_pc_cli_interrupt_attempts_stop_without_repeating_write(self):
        def respond(uart, data):
            ping_only(uart, data)
            if data.startswith(b"\xa5\x5a"):
                uart.reply(b"FRAME OK\n")
            elif data == b"W\n":
                raise KeyboardInterrupt()
        uart = UART(self.clock, respond)
        self.assertEqual(self.run_cli(uart, ["--write"]), 1)
        self.assertEqual(uart.writes.count(b"W\n"), 1)
        self.assertEqual(uart.writes.count(b"STOP\n"), 1)

    def test_pc_cli_transport_failure_and_failed_stop_return_failure(self):
        uart = UART(self.clock)
        uart.fail_write = OSError("USB removed")
        self.assertEqual(self.run_cli(uart, ["--write"]), 1)
        self.assertEqual(uart.writes.count(b"STOP\n"), 1)
        self.assertNotIn(b"W\n", uart.writes)


if __name__ == "__main__":
    unittest.main(verbosity=2)
