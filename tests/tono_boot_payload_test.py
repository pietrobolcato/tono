#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Exercise the actual boot decoder against the packager, including clipped payloads."""
import ctypes
import os
from pathlib import Path
import random
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools'))
from boot_payload import pack_payload


def check(decode, code, data):
    packed = pack_payload(code, data)
    scratch_size = len(code) + len(data) + (len(code) + len(data)) // 255 + 16
    make_buffer = ctypes.create_string_buffer
    src = make_buffer(packed)
    scratch = make_buffer(scratch_size)
    out = make_buffer(len(code))
    init = make_buffer(len(data))

    def attempt(n):
        return decode(src, n, scratch, len(scratch), out, len(out), init, len(init))
    assert attempt(len(packed)) == 1
    assert out.raw == code and init.raw == data
    for n in (0, 6, len(packed) // 2, len(packed) - 1):
        assert attempt(n) == 0


def main():
    rng = random.Random(0)
    with tempfile.TemporaryDirectory() as folder:
        src = Path(folder) / 'wrap.c'
        lib = Path(folder) / 'decoder.so'
        src.write_text('''
#include <stdint.h>
#include "tono_boot_payload.h"
int check(uint8_t *src, int n, uint8_t *work, int cap, uint8_t *code, int c, uint8_t *data, int d) {
    return boot_expand_ram(src,src+n,work,cap,code,code+c,data,data+d);
}
''')
        subprocess.run([os.environ.get('CC', 'cc'), '-std=c99', '-O2', '-shared', '-fPIC',
                        '-I', str(ROOT / 'firmware/src'), str(src), '-o', str(lib)], check=True)
        decode = ctypes.CDLL(str(lib)).check
        for code, data in [(b'', b''), (b'aaaaaaaaa', b'z'), (b'x' * 27000, b'0' * 1000),
                           (bytes(range(256)) * 24, rng.randbytes(321)),
                           (rng.randbytes(21000), rng.randbytes(800))]:
            check(decode, code, data)
        if len(sys.argv) > 1:
            build = Path(sys.argv[1])
            code = b''.join((build / f).read_bytes() for f in ('ramtext.bin', 'c1text.bin', 'hottext.bin'))
            check(decode, code, (build / 'data.bin').read_bytes())
    print('Boot payload round trips and truncation checks passed.')


if __name__ == '__main__':
    main()
