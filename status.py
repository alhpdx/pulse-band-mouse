import errno,sys,os,tty,termios,select,time
cmd=sys.argv[1] if len(sys.argv)>1 else "status"
if cmd not in ("ultra","standard","panorama","wide","reach","normal","easy","light","status","mac","glasses","fast","phone"):sys.exit("Use ultra, standard, panorama, status, mac, glasses, fast, phone, normal, easy, light, reach or wide")
port=os.environ.get("BAND_PORT","")
if not port.startswith("/dev/cu.usbmodem"):sys.exit("Set BAND_PORT to the verified XIAO port")
fd=os.open(port,os.O_RDWR|os.O_NOCTTY)
old=termios.tcgetattr(fd)
try:
    tty.setraw(fd)
    time.sleep(.3)
    os.write(fd,(cmd+"\n").encode())
    end=time.time()+1
    buf=b""
    while time.time()<end:
        if select.select([fd],[],[],.15)[0]:buf+=os.read(fd,4096)
finally:
    try: termios.tcsetattr(fd,termios.TCSANOW,old)
    finally: os.close(fd)
if buf:
    for line in buf.decode(errors="ignore").splitlines():
        if line.startswith("BM "): print(line)
