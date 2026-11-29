#!/usr/bin/env python3
"""Put a local file into a page open in Safari as window.__t3file, with no file dialog and no network.

For when the dialog cannot be answered (the screen is locked) and the site's CSP blocks fetching from localhost
(Telegram Web does). The file goes in base64 chunks through `do JavaScript` (about 0.25 s per 8 MiB) into
window.__t3parts, then is joined into a File. The page can then take it through a DataTransfer, for example a
synthetic paste on Telegram Web's message box, which opens its Send File popup. Check the size the script prints
(and a crypto.subtle SHA-256 in the page) before sending.

    scripts/safari_inject_file.py build/itch-v0.6.zip --tab 6 --name tekken3-saturn-v0.6.zip
"""
import argparse
import base64
import json
import subprocess
import tempfile
from pathlib import Path

APPLE = '''on run argv
set js to read POSIX file (item 1 of argv) as «class utf8»
tell application "Safari" to do JavaScript js in tab (item 2 of argv as integer) of window (item 3 of argv as integer)
end run'''


def run(js, tab, window):
    with tempfile.NamedTemporaryFile('w', suffix='.js', delete=False) as f:
        f.write(js)
    try:
        out = subprocess.run(['osascript', '-e', APPLE, f.name, str(tab), str(window)], capture_output=True, text=True)
    finally:
        Path(f.name).unlink()
    if out.returncode:
        raise SystemExit(out.stderr.strip())
    return out.stdout.strip()


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument('file', type=Path)
    p.add_argument('--tab', type=int, required=True)
    p.add_argument('--window', type=int, default=1)
    p.add_argument('--name', help='file name in the page (default: the file\'s)')
    p.add_argument('--type', default='application/octet-stream')
    p.add_argument('--chunk-mib', type=int, default=8)
    a = p.parse_args()
    run('window.__t3parts=[];1', a.tab, a.window)
    with a.file.open('rb') as f:
        i = 0
        while data := f.read(a.chunk_mib << 20):
            run('(()=>{const s=atob("%s");const u=new Uint8Array(s.length);for(let k=0;k<s.length;k++)u[k]=s.charCodeAt(k);'
                'window.__t3parts[%d]=u;return 1})()' % (base64.b64encode(data).decode(), i), a.tab, a.window)
            i += 1
    size = run('(()=>{window.__t3file=new File(window.__t3parts,%s,{type:%s});window.__t3parts=null;'
               'return String(window.__t3file.size)})()' % (json.dumps(a.name or a.file.name), json.dumps(a.type)),
               a.tab, a.window)
    expected = a.file.stat().st_size
    print(f'{i} chunks; page size {size}, file size {expected}')
    if int(float(size)) != expected:
        raise SystemExit('size mismatch')


if __name__ == '__main__':
    main()
