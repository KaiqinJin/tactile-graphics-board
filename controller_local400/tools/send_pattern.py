"""Upload a LOCAL400 image in the 75-byte frame. --write requests movement."""
import argparse
import json
import sys
import time
from pathlib import Path
from tactile_link import Client, pack_grid, pack_local_grid, validate_local_frame


def pack_local_or_full(grid):
    return pack_local_grid(grid) if len(grid) == 20 else pack_grid(grid)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--port', required=True)
    source = parser.add_mutually_exclusive_group()
    source.add_argument('--pattern', choices=['checker','border','cross','all','blank'], default='checker')
    source.add_argument('--frame', type=Path, help='75-byte .bin, 20x20 local .json or 30x20 with last 10 rows zero')
    parser.add_argument('--write', action='store_true', help='Requires prior CONFIRM LOCAL400/ARM/H; enters READ on success')
    args = parser.parse_args()
    try:
        import serial
    except ImportError:
        raise SystemExit('Install pyserial: python -m pip install pyserial')
    if args.frame:
        data = (pack_local_or_full(json.loads(args.frame.read_text(encoding='utf8')))
                if args.frame.suffix.lower() == '.json' else args.frame.read_bytes())
    else:
        def dot(r, c):
            return {'checker':(r+c)%2, 'border':r in (0,19) or c in (0,19),
                    'cross':r==10 or c==10,'all':True,'blank':False}[args.pattern]
        data = pack_grid([[int(r < 20 and dot(r,c)) for c in range(20)] for r in range(30)])
    if len(data) != 75:
        raise SystemExit('Frame must contain exactly 75 bytes')
    validate_local_frame(data)
    with serial.Serial(args.port,115200,timeout=0.05,write_timeout=1) as port:
        time.sleep(1)
        port.reset_input_buffer()
        client = Client(port, log=print)
        try:
            if args.write:
                client.write(data)
                client.command('READ', expect='READ READY')
            else:
                client.upload(data)
        except (Exception, KeyboardInterrupt) as error:
            if args.write:
                sent = client.stop_best_effort()
                print('STOP transmitted; physical stop not confirmed' if sent else
                      'STOP could not be transmitted; use the physical emergency stop', file=sys.stderr)
            print('Stopped/failed:', error, file=sys.stderr)
            return 1
    return 0


if __name__ == '__main__':
    sys.exit(main())
