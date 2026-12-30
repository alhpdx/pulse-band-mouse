"""Offline build-side viewer. No clipboard, network, command-line key or image file."""
from pathlib import Path
import os, stat, re, tkinter as tk
import qrcode

def show():
    folder = Path.home()/'.pulse-link-local'
    key = folder/'pair'
    for path, kind in [(folder,stat.S_ISDIR),(key,stat.S_ISREG)]:
        info=path.lstat()
        if not kind(info.st_mode) or info.st_uid!=os.getuid() or info.st_mode & 0o077:
            raise SystemExit('Unsafe credential permissions. Stop and check the local build.')
    value=key.read_bytes().strip()
    if not re.fullmatch(b'[0-9a-f]{64}',value): raise SystemExit('Unexpected build credential format.')
    qr=qrcode.QRCode(border=4)
    qr.add_data(b'pulse-enroll:1:'+value)
    grid=qr.get_matrix()
    app=tk.Tk();app.title('Pulse • private pairing • closes in 60 seconds')
    n=10*len(grid)
    view=tk.Canvas(app,width=n,height=n,bg='white',highlightthickness=0);view.pack()
    for y,row in enumerate(grid):
        for x,dark in enumerate(row):
            if dark:view.create_rectangle(x*10,y*10,x*10+10,y*10+10,fill='black',outline='')
    app.bind('<Escape>',lambda _:app.destroy());app.after(60000,app.destroy);app.mainloop()
if __name__=='__main__':show()
