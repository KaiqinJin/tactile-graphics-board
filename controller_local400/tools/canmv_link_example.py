"""Use with a 3.3V UART configured for the actual K230 board.

Copy tactile_link.py alongside this file. Select LINK AUX, then complete
CONFIRM/ARM/H first. Image recognition and audio belong to the K230 program.
Configure UART reads with a short timeout (at most 50 ms). This helper blocks
until the whole frame is physically written; call it from the application
control loop rather than a camera/display callback. A successful call enters
READ (power disabled); the next write requires explicit ARM and HOME again.
"""
from tactile_link import Client, pack_grid, pack_local_grid


def display_confirmed_grid(uart, grid):
    client = Client(uart, log=print)
    try:
        client.write(pack_local_grid(grid) if len(grid) == 20 else pack_grid(grid))
        client.command("READ", expect="READ READY")
    except (Exception, KeyboardInterrupt):
        if not client.stop_best_effort():
            print("STOP transmission failed; use the physical emergency stop")
        raise
    return True
