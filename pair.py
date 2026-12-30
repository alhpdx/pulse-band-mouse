#!/usr/bin/env python3
"""Use only the verified Pulse USB port; PIN entered locally without echo or shell history."""
import os, sys, time, termios, tty, select, re, getpass, fcntl
port = os.environ.get("BAND_PORT", "")
if not port.startswith("/dev/cu.usbmodem"): sys.exit("Set BAND_PORT to the verified XIAO port")
if len(sys.argv)!=2 or sys.argv[1] not in ('mac','tv') or not sys.stdin.isatty():
    sys.exit('Run from a private Terminal: python3 pair.py mac   OR   python3 pair.py tv')
role=sys.argv[1]
fd=os.open(port,os.O_RDWR | os.O_NOCTTY)
old=termios.tcgetattr(fd)
def command(line): os.write(fd,(line+'\n').encode('ascii'))
def read(seconds):
    end=time.monotonic()+seconds
    data=b''
    while time.monotonic()<end:
        if select.select([fd],[],[],0.08)[0]:
            part=os.read(fd,4096)
            if not part: raise SystemExit('USB closed; check board status before retrying.')
            data+=part
    return data
try:
    fcntl.ioctl(fd, termios.TIOCEXCL)
    tty.setraw(fd);time.sleep(.4);termios.tcflush(fd,termios.TCIFLUSH)
    command('status');initial=read(.75)
    if b'BM radio=1' not in initial or b'enrolled=1 saved=1' not in initial or b'boot=1' not in initial:
        sys.exit('Stop: wrong or unavailable Pulse, missing phone identity or paddle down.')
    if (role+'=1').encode() in initial: sys.exit('This slot is already bound. Do not forget or re-pair it.')
    if input('Release all controls. This will switch to Glasses and open pairing for '+role+'. Type YES: ')!='YES':sys.exit('Cancelled.')
    command('pair '+role);data=read(.4)
    if b'BM pairing=open' not in data:sys.exit('Pairing not opened. Check board status; do not erase bonds.')
    print('Choose Band Mouse on the intended host now. Only continue if it shows a six-digit code.')
    deadline=time.monotonic()+85
    entered=False
    while time.monotonic()<deadline:
        command('status');data+=read(.55)
        if ('BM paired='+role).encode() in data or (role+'=1').encode() in data:
            print('Bound '+role+'. Pulse is in Glasses mode. Select the target using the paddle.')
            break
        if any(x in data for x in (b'pairing=failed',b'pairing=closed',b'pairing=storage_error')):sys.exit('Pairing stopped. Check status; do not erase or forget devices.')
        if not entered and b'pin=1' in data:
            pin=getpass.getpass('Enter code displayed on '+role+' then Return (hidden): ')
            if not re.fullmatch('[0-9]{6}',pin):sys.exit('Invalid code format. No PIN sent.')
            command('pin '+pin);del pin;entered=True
        data=data[-2000:]
    else: sys.exit('Timed out. Check status before retrying.')
finally:
    try:
        if 'initial' in locals() and b'BM radio=1' in initial: command('cancel')
        termios.tcsetattr(fd,termios.TCSANOW,old)
    finally:os.close(fd)
