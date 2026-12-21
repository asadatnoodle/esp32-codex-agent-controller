"""Exercise the running dial over USB. Resets only the volatile sample scenario."""
import argparse
import time
from pathlib import Path
import serial


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('port')
    parser.add_argument('--frames', action='store_true')
    args = parser.parse_args()
    s = serial.Serial(port=None, baudrate=115200, timeout=2, exclusive=True)
    s.dtr = s.rts = False
    s.port = args.port
    s.open()
    time.sleep(1.3)
    s.reset_input_buffer()

    def check(command, expected):
        s.write((command+'\n').encode())
        line = s.readline().decode('ascii', 'replace').strip()
        print(line, flush=True)
        if not line.startswith('DIAL 1 ') or expected not in line or 'slot=app1' not in line:
            raise RuntimeError('Expected '+expected)
        return line

    def frame(name):
        if not args.frames:
            return
        s.write(b'FRAME\n')
        if s.readline().strip() != b'RGB565 240 240':
            raise RuntimeError('Missing frame header')
        s.timeout = 18
        pixels = s.read(240*240*2)
        s.timeout = 2
        if len(pixels) != 115200 or s.readline().strip():
            raise RuntimeError('Incomplete frame')
        Path('.tools').mkdir(exist_ok=True)
        Path('.tools', name+'.rgb565').write_bytes(pixels)

    check('STATUS', 'touch=b5')
    check('RESET', 'screen=home')
    frame('home')
    check('GESTURE 165 175 0 0','screen=agents')
    frame('agents')
    check('GESTURE 120 120 0 -60','screen=agents selected=2')
    check('GESTURE 120 120 0 60','screen=agents selected=1')
    check('GESTURE 120 120 0 0','screen=request selected=1')
    frame('request')
    check('NEW','screen=request selected=1 pending=4')
    check('GESTURE 70 164 0 0','screen=more')
    check('GESTURE 120 30 0 0','screen=request')
    check('GESTURE 165 164 0 0','screen=receipt selected=1 pending=3')
    check('GESTURE 165 164 0 0','screen=request selected=2')
    check('GESTURE 70 164 0 0','screen=more')
    check('GESTURE 120 90 0 0','screen=receipt selected=2 pending=3 deferred=1')
    check('GESTURE 165 164 0 0','screen=request selected=5')
    check('RESET','screen=home selected=1 pending=3')
    s.close()


if __name__ == '__main__':
    main()
