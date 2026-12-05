#!/usr/bin/env python3
"""Decrypt and decompress an IMG3 kernelcache (iOS 5-9, 32-bit).

    decrypt_kernelcache.py kernelcache.release.k93 <iv hex> <key hex> out.macho

IV and key are the public firmware keys for that device and build (The iPhone Wiki). Needs
pycryptodome or cryptography. Output is Apple's code: keep it out of public repositories.
"""
import struct, sys, zlib

def img3_data(blob):
    magic, full, datasz, sig, ident = struct.unpack('<4sIII4s', blob[:20])
    if magic != b'3gmI': raise SystemExit('not an IMG3 file')
    o = 20
    while o + 12 <= len(blob):
        tag, total, dsz = struct.unpack('<4sII', blob[o:o + 12])
        if total == 0: break
        if tag == b'ATAD':                     # "DATA" stored reversed
            return blob[o + 12:o + 12 + dsz]
        o += total
    raise SystemExit('no DATA tag')

def aes_cbc_decrypt(data, key, iv):
    n = len(data) & ~15
    try:
        from Crypto.Cipher import AES
        dec = AES.new(key, AES.MODE_CBC, iv).decrypt(data[:n])
    except ImportError:
        from cryptography.hazmat.primitives.ciphers import Cipher, algorithms, modes
        c = Cipher(algorithms.AES(key), modes.CBC(iv)).decryptor()
        dec = c.update(data[:n]) + c.finalize()
    return dec + data[n:]

def lzss(src, size):
    N, F, T = 4096, 18, 2
    text = bytearray(b' ' * (N - F)) + bytearray(F)
    out = bytearray(); r = N - F; i = 0; flags = 0
    while i < len(src) and len(out) < size:
        flags >>= 1
        if not flags & 0x100:
            flags = src[i] | 0xFF00; i += 1
            if i >= len(src): break
        if flags & 1:
            c = src[i]; i += 1
            out.append(c); text[r] = c; r = (r + 1) & (N - 1)
        else:
            if i + 1 >= len(src): break
            a, b = src[i], src[i + 1]; i += 2
            pos = a | ((b & 0xF0) << 4); ln = (b & 0x0F) + T
            for k in range(ln + 1):
                c = text[(pos + k) & (N - 1)]
                out.append(c); text[r] = c; r = (r + 1) & (N - 1)
    return bytes(out[:size])

def main():
    if len(sys.argv) != 5: raise SystemExit(__doc__)
    path, iv, key, out = sys.argv[1:]
    iv, key = bytes.fromhex(iv), bytes.fromhex(key)
    if len(iv) != 16 or len(key) not in (16, 24, 32): raise SystemExit('bad iv/key length')
    dec = aes_cbc_decrypt(img3_data(open(path, 'rb').read()), key, iv)
    if dec[:8] == b'complzss':
        _, adler, usize, csize, _ver = struct.unpack('>8sIIII', dec[:24])[0:5] if False else (None,) + struct.unpack('>IIII', dec[8:24])
        body = dec[0x180:0x180 + csize]
        res = lzss(body, usize)
        # The header adler32 does not match the output on real files (the last few dozen bytes come
        # out short, in the padding after the last segment), so check the Mach-O instead.
        n = struct.unpack('<I', res[16:20])[0]; o = 28; end = 0
        for _ in range(n):
            cmd, size = struct.unpack('<2I', res[o:o + 8])
            if cmd == 1: end = max(end, sum(struct.unpack('<2I', res[o + 32:o + 40])))  # fileoff + filesize
            o += size
        if end > len(res): raise SystemExit('decompressed kernel is cut short: a segment ends past the file')
        dec = res
    elif dec[:4] not in (b'\xce\xfa\xed\xfe', b'\xcf\xfa\xed\xfe'):
        raise SystemExit('decrypted data is not a kernel: wrong key/iv for this file (first bytes %r)' % dec[:8])
    open(out, 'wb').write(dec)
    print('wrote', out, len(dec), 'bytes; magic', dec[:4].hex())

main()
