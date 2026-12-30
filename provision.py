"""Generate one private build identity per local user. Never print it."""
import os
from pathlib import Path
import re
import secrets
import sys

PRIVATE = Path.home() / '.pulse-link-local'


def need(ok, reason):
    if not ok:
        raise SystemExit(reason)


def credentials(create=False):
    os.umask(0o077)
    need(not PRIVATE.resolve().is_relative_to(Path(__file__).resolve().parent),
         'Private directory must be outside the checkout.')
    if create:
        need(not os.path.lexists(PRIVATE), 'Existing directory; refusing to overwrite.')
        PRIVATE.mkdir(mode=0o700)
        for name, size in [('pair', 32), ('hotspot', 16)]:
            with (PRIVATE / name).open('x') as f:
                f.write(secrets.token_hex(size) + '\n')
    values = []
    for path, size in [(PRIVATE, 0), (PRIVATE / 'pair', 64), (PRIVATE / 'hotspot', 32)]:
        need(not path.is_symlink() and path.exists() and path.stat().st_uid == os.getuid()
             and not (path.stat().st_mode & 0o077), 'Missing or unsafe credentials. See README.md.')
        if size:
            need(path.is_file(), 'Invalid credential file.')
            value = path.read_bytes().strip()
            need(re.fullmatch(rb'[a-f0-9]+', value) and len(value) == size, 'Malformed credential.')
            values.append(value.decode('ascii'))
    return values


if __name__ == '__main__':
    need(sys.argv[1:] in ([], ['--create']), 'Usage: python3 provision.py [--create]')
    credentials(bool(sys.argv[1:]))
    print('Private credentials checked. No upload.')
