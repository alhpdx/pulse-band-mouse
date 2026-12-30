"""Build on a trusted local machine. No upload, installation or serial access."""
from hashlib import sha256
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile
from provision import PRIVATE, credentials, need

SOURCE = Path(__file__).resolve().parent


def prepare_ble(root):
    data = Path(os.environ.get('ARDUINO_DIRECTORIES_DATA', Path.home() / 'Library/Arduino15'))
    lib = root / 'BLE'
    shutil.copytree(data / 'packages/esp32/hardware/esp32/4.0.0/libraries/BLE', lib)

    def patch(name, sha, repl):
        p = lib / 'src' / name
        need(sha256(p.read_bytes()).hexdigest() == sha, 'Stock BLE revision mismatch: ' + name)
        t = p.read_text()
        for a, b in repl:
            need(t.count(a) == 1, 'BLE context mismatch: ' + name)
            t = t.replace(a, b)
        p.write_text(t)

    # Only stock Arduino core files are fingerprinted. Modify a disposable copy.
    patch('BLE.nimble.cpp','382218949284833ab43653cd60dfdfe2244ed842ad5f6acb3b1bb3d9e952bbd1',[
        ('return ble_store_util_status_rr(event, arg);','return BLE_HS_ENOMEM; // fail closed: never evict another host')])
    patch('server/BLEServer.nimble.cpp','e827358c47c4a1df2dc9b91af8a91aba41058258e9a2a166bc6b8b7e95010d1f',[
        ('ble_store_util_delete_peer(&desc.peer_id_addr);','log_w("Peer missing key; preserving bond");')])
    patch('security/BLESecurity.nimble.cpp','4ac375758d3eafad5cbd8e9fed475130c62a421623769609fa0ba44d22003646',[
        ('#include <host/ble_sm.h>','#include <host/ble_sm.h>\nextern "C" void pulsePinRequest(uint16_t);'),
        ('pkey.passkey = sec->resolvePasskeyForInput(connInfo);','pulsePinRequest(connHandle); return 0;'),
        ('ble_store_util_delete_peer(&desc.peer_id_addr);\n      return BLE_GAP_REPEAT_PAIRING_RETRY;', 'return BLE_GAP_REPEAT_PAIRING_IGNORE;'),
        ('int rc = ble_store_util_delete_peer(&peerIdAddr);','int rc = BLE_HS_ENOTSUP;')])
    server = lib / 'src/server/BLEServer.nimble.cpp'
    sec = lib / 'src/security/BLESecurity.nimble.cpp'

    def edit(path, old, new):
        t = path.read_text()
        need(t.count(old) == 1, 'Unexpected callback layout')
        path.write_text(t.replace(old, new))

    edit(server,'switch (event->type) {','''switch(event->type){
        case BLE_GAP_EVENT_CONNECT: if(!event->connect.status)pulseTrace(9,int(millis()&0x7fffffff));break;
        case BLE_GAP_EVENT_DISCONNECT: pulseTrace(10,int(millis()&0x7fffffff));pulseTrace(0,event->disconnect.reason);break;
        case BLE_GAP_EVENT_ENC_CHANGE: pulseTrace(1,event->enc_change.status);break;
        case BLE_GAP_EVENT_PARING_COMPLETE: pulseTrace(2,event->pairing_complete.status);break;
        case BLE_GAP_EVENT_PASSKEY_ACTION: pulseTrace(3,event->passkey.params.action);break;
        case BLE_GAP_EVENT_REPEAT_PAIRING: pulseTrace(4,1);break;
        default:break;
      }
      switch (event->type) {''')
    edit(sec,'int rc = ble_gap_security_initiate(connHandle);','int rc = ble_gap_security_initiate(connHandle);\n  pulseTrace(6,rc);')
    for p in [server, sec]:
        p.write_text('#include <Arduino.h>\nextern "C" void pulseTrace(int,int);\n' + p.read_text())


def run(root, *args):
    with (root / 'private.log').open('ab') as log:
        result = subprocess.run(args, cwd=root, stdout=log, stderr=subprocess.STDOUT)
    need(result.returncode == 0, 'Build failed. Inspect private.log locally only.')


def firmware(root, key, password):
    cli = 'arduino-cli'
    need('1.6.1' in subprocess.check_output([cli, 'version'], text=True)
         and re.search(r'^esp32:esp32\s+4\.0\.0\s', subprocess.check_output([cli, 'core', 'list'], text=True), re.M),
         'Use Arduino CLI 1.6.1 and esp32:esp32 4.0.0.')
    prepare_ble(root)
    sketch = root / 'MouseBridge'
    sketch.mkdir()
    for src in (SOURCE / 'MouseBridge').iterdir():
        if src.suffix in ('.ino', '.h') and src.name not in ('key.h', 'LocalPass.h'):
            shutil.copyfile(src, sketch / src.name)
    (sketch / 'key.h').write_text(f'constexpr char secret[] = "{key}";\n')
    (sketch / 'LocalPass.h').write_text(f'constexpr char linkPass[] = "{password}";\n')
    work = root / 'work'
    run(root, cli, 'compile', '--library', root / 'BLE', '-j', '4', '--fqbn',
        'esp32:esp32:XIAO_ESP32S3:USBMode=default', '--build-path', work,
        '--output-dir', root / 'out', sketch)
    for unit in ('BLEServer', 'BLESecurity', 'BLE'):
        need(any(str(root / 'BLE/src') in p.read_text().replace('\\ ', ' ')
                 for p in work.rglob(unit + '.nimble.cpp.d')), 'Wrong BLE library selected.')
    image = (root / 'out/MouseBridge.ino.bin').read_bytes()
    need(image.startswith(b'\xe9') and key.encode() in image and password.encode() in image,
         'Unexpected image or credential mismatch.')
    print('Firmware checked: out/MouseBridge.ino.bin')


if __name__ == "__main__":
    need(len(sys.argv) == 1, 'Usage: python3 local_build.py')
    key, password = credentials()
    root = Path(tempfile.mkdtemp(prefix='build-', dir=PRIVATE))
    print('Private output: ~/.pulse-link-local/' + root.name, flush=True)
    firmware(root, key, password)
    print('Nothing uploaded. Do not share this folder or its contents.')
