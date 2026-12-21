"""Verify the live agent browser on USB without dispatching any Mac actions."""
import argparse
import os
from pathlib import Path
import time

import serial

from live import Desktop, Link


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('port')
    parser.add_argument('--frames', action='store_true', help='Save private display frames under .tools')
    args = parser.parse_args()
    desktop = Desktop(Path(os.environ.get("CODEX_HOME") or Path.home()/".codex"))
    with serial.Serial(args.port, 115200, timeout=.15, write_timeout=1, exclusive=True) as usb:
        time.sleep(1.4)
        usb.reset_input_buffer()
        link = Link(usb)
        link.handle = lambda line: None
        link.handshake()

        def check(command, expected):
            result = link.command(command, 'DIAL 1 ')
            if expected not in result or 'slot=app1' not in result or 'touch=b5' not in result:
                raise RuntimeError(f'Expected {expected}, got {result}')
            print(result, flush=True)

        def frame(name):
            if not args.frames:
                return
            usb.timeout=3
            usb.write(b'FRAME\n')
            header=usb.readline().strip()
            if header != b'RGB565 240 240':
                raise RuntimeError('Missing frame header: '+repr(header[:36]))
            # This read takes ten seconds. Queue a heartbeat behind the frame.
            usb.write(b'BEAT\n')
            usb.timeout=18
            pixels=usb.read(115200)
            if len(pixels)!=115200 or usb.readline().strip():
                raise RuntimeError('Incomplete display capture')
            reply=usb.readline().strip()
            usb.timeout=.15
            Path('.tools').mkdir(exist_ok=True)
            Path('.tools', name+'.rgb565').write_bytes(pixels)
            if reply!=b'ALIVE':raise RuntimeError('Missed capture heartbeat: '+repr(reply[:36]))

        check('RESET', 'screen=home')
        state=desktop.sample(time.time())
        link.sync(state,desktop.agents)
        check('GESTURE 120 120 0 0', 'screen=agents')
        frame('live-agents')
        if state[1]:
            check('GESTURE 120 93 0 0', 'screen=detail')
            frame('live-detail')
            check('GESTURE 69 47 0 0', 'screen=agents')
        check('GESTURE 142 47 0 0','screen=filters')
        check('GESTURE 120 143 0 0',f'rows={state[2]} ')
        check('GESTURE 142 47 0 0','screen=filters')
        check('GESTURE 120 193 0 0','screen=agents')
        check('GESTURE 69 47 0 0','screen=home')
        usb.write(b'OFFLINE\n')
        check('STATUS','live=0')


if __name__ == '__main__':
    main()
