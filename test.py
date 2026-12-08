import json
import random
import subprocess
import sys

exe = sys.argv[1]


def run(data, scalar=False):
    return subprocess.run([exe] + (["--scalar"] if scalar else []),
                          input=data, capture_output=True)


def valid(data):
    expected = json.loads(data)
    for scalar in (False, True):
        result = run(data, scalar)
        assert result.returncode == 0, (data, result.stderr)
        assert json.loads(result.stdout) == expected, (data, result.stdout)


def invalid(data):
    for scalar in (False, True):
        r = run(data, scalar)
        assert r.returncode == 1 and b"byte " in r.stderr, (data, r)


rng = random.Random(42)
strings = []
for pad in range(32):
    for backslashes in range(36):
        strings.append("x" * pad + "\\" * backslashes + '"{},:[]' + "\x00汉😀")
for ascii_only in (False, True):
    valid(json.dumps(strings, ensure_ascii=ascii_only).encode())
for pad in range(32):
    valid(b" " * pad + br'{"a":[0,-1.25e+3,true,false,null,"\uD83D\uDE00",{}]}')
    invalid(b" " * pad + br'["bad\uD800"]')
for _ in range(50):
    obj = [{"x": rng.choice(strings), "v": rng.randrange(-999999, 999999),
            "ok": rng.choice([None, True, False])} for _ in range(rng.randrange(12))]
    valid(json.dumps(obj, ensure_ascii=False).encode())
for data in [b"", b" ", b"nul", b"true false", b"01", b"1e", b"0.", b"+2",
             b"[0,]", b'{"a":}', b'{"x":1,}', b'{"x" 1}', b'["a" "b"]',
             b'"\n"', b'"\xff"', b'"\xc0\x80"', b'"\xed\xa0\x80"', b'"\xf4\x90\x80\x80"',
             br'"\uDC00"', br'"\uDEAD\uD800"', br'"\x41"', b'"unterminated',
             b"\x00", b"[]\x00", b"[" * 257 + b"]" * 257]:
    invalid(data)
valid(b"[" * 256 + b"]" * 256)
raw = b'{"a":-0,"a":123456789012345678901234567890,"b":1.00e+909}'
assert run(raw).stdout.rstrip() == raw
print("passed scalar/SIMD, Python differential, Unicode, grammar and boundary checks")
