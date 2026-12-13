"""Minimal 7z extractor (LZMA/LZMA2/copy/BCJ, single-coder-chain folders) using only the stdlib.

usage: python3 -I un7z.py archive.7z outdir
"""
import io
import lzma
import os
import struct
import sys


class Reader:
    def __init__(self, data):
        self.d = data
        self.p = 0

    def byte(self):
        b = self.d[self.p]
        self.p += 1
        return b

    def bytes(self, n):
        b = self.d[self.p:self.p + n]
        self.p += n
        return b

    def num(self):
        first = self.byte()
        mask = 0x80
        value = 0
        for i in range(8):
            if first & mask == 0:
                return value | ((first & (mask - 1)) << (8 * i))
            value |= self.byte() << (8 * i)
            mask >>= 1
        return value

    def bits(self, n):
        out = []
        mask = 0
        b = 0
        for _ in range(n):
            if mask == 0:
                b = self.byte()
                mask = 0x80
            out.append(bool(b & mask))
            mask >>= 1
        return out

    def defined_bits(self, n):
        all_defined = self.byte()
        return [True] * n if all_defined else self.bits(n)


def read_pack_info(r):
    pack_pos = r.num()
    n = r.num()
    sizes = []
    while True:
        t = r.num()
        if t == 0:
            break
        if t == 0x09:
            sizes = [r.num() for _ in range(n)]
        elif t == 0x0A:
            defined = r.defined_bits(n)
            r.bytes(4 * sum(defined))
    return pack_pos, sizes


def read_folder(r):
    coders = []
    total_in = total_out = 0
    for _ in range(r.num()):
        flag = r.byte()
        cid = r.bytes(flag & 0x0F)
        n_in, n_out = (r.num(), r.num()) if flag & 0x10 else (1, 1)
        props = r.bytes(r.num()) if flag & 0x20 else b''
        coders.append((cid, props, n_in, n_out))
        total_in += n_in
        total_out += n_out
    binds = [(r.num(), r.num()) for _ in range(total_out - 1)]
    n_packed = total_in - len(binds)
    packed = [r.num() for _ in range(n_packed)] if n_packed > 1 else [0]
    return {'coders': coders, 'binds': binds, 'packed': packed, 'outs': total_out}


def read_unpack_info(r):
    assert r.num() == 0x0B
    n = r.num()
    assert r.byte() == 0, 'external folders unsupported'
    folders = [read_folder(r) for _ in range(n)]
    assert r.num() == 0x0C
    for f in folders:
        f['sizes'] = [r.num() for _ in range(f['outs'])]
    while True:
        t = r.num()
        if t == 0:
            break
        if t == 0x0A:
            defined = r.defined_bits(n)
            r.bytes(4 * sum(defined))
    return folders


def read_substreams(r, folders):
    counts = [1] * len(folders)
    sizes = []
    t = r.num()
    if t == 0x0D:
        counts = [r.num() for _ in folders]
        t = r.num()
    if t == 0x09:
        for f, c in zip(folders, counts):
            if c == 0:
                continue
            total = 0
            for _ in range(c - 1):
                s = r.num()
                sizes.append(s)
                total += s
            sizes.append(folder_size(f) - total)
        t = r.num()
    else:
        for f, c in zip(folders, counts):
            if c == 1:
                sizes.append(folder_size(f))
    while t != 0:
        if t == 0x0A:
            n_unknown = sum(c for f, c in zip(folders, counts) if not (c == 1 and f.get('crc')))
            defined = r.defined_bits(n_unknown)
            r.bytes(4 * sum(defined))
        t = r.num()
    return counts, sizes


def folder_size(f):
    # The final output: the out stream not bound to any coder's input.
    bound = {o for _, o in f['binds']}
    for i in range(f['outs']):
        if i not in bound:
            return f['sizes'][i]
    return f['sizes'][-1]


def read_streams_info(r):
    info = {'pack_pos': 0, 'pack_sizes': [], 'folders': [], 'counts': None, 'sizes': None}
    while True:
        t = r.num()
        if t == 0:
            break
        if t == 0x06:
            info['pack_pos'], info['pack_sizes'] = read_pack_info(r)
        elif t == 0x07:
            info['folders'] = read_unpack_info(r)
        elif t == 0x08:
            info['counts'], info['sizes'] = read_substreams(r, info['folders'])
        else:
            raise ValueError('unexpected streams property %#x' % t)
    if info['counts'] is None:
        info['counts'] = [1] * len(info['folders'])
        info['sizes'] = [folder_size(f) for f in info['folders']]
    return info


def filters_for(cid, props):
    if cid == b'\x21':
        dict_size = 2 ** (props[0] // 2 + 12) * (3 if props[0] % 2 else 2) // 2 if props[0] < 40 else 0xFFFFFFFF
        return {'id': lzma.FILTER_LZMA2, 'dict_size': dict_size}
    if cid == b'\x03\x01\x01':
        d = props[0]
        lc, lp, pb = d % 9, (d // 9) % 5, d // 45
        return {'id': lzma.FILTER_LZMA1, 'dict_size': struct.unpack('<I', props[1:5])[0], 'lc': lc, 'lp': lp, 'pb': pb}
    if cid == b'\x03\x03\x01\x03':
        return {'id': lzma.FILTER_X86}
    if cid == b'\x00':
        return None
    raise ValueError('unsupported coder %s' % cid.hex())


def decode_folder(data, offset, f, pack_size):
    assert len(f['packed']) == 1, 'multi-stream folders unsupported'
    stream = data[offset:offset + pack_size]
    # 7z lists coders from last-applied (output) to first; the raw filter chain goes the other way:
    # decode with each coder in turn, starting at the one reading the packed stream.
    order = list(range(len(f['coders'])))
    # Follow bind pairs: coder i's input is bound to coder j's output.
    chain = []
    bound_in = {i: o for i, o in f['binds']}
    current = None
    # Find the coder whose input is the packed stream.
    for idx in order:
        if idx not in bound_in:
            current = idx
    while current is not None:
        chain.append(current)
        nxt = None
        for i, o in f['binds']:
            if o == current:
                nxt = i
        current = nxt
    out = stream
    for idx in chain:
        cid, props, _, _ = f['coders'][idx]
        flt = filters_for(cid, props)
        if flt is None:
            continue
        dec = lzma.LZMADecompressor(format=lzma.FORMAT_RAW, filters=[flt])
        out = dec.decompress(out, max_length=f['sizes'][idx])
    return out[:folder_size(f)]


def unpack_streams(data, info):
    offset = 32 + info['pack_pos']
    outputs = []
    for f, size in zip(info['folders'], info['pack_sizes']):
        outputs.append(decode_folder(data, offset, f, size))
        offset += size
    return outputs


def main(path, outdir):
    data = open(path, 'rb').read()
    assert data[:6] == b"7z\xbc\xaf'\x1c", 'not a 7z archive'
    next_offset, next_size = struct.unpack('<QQ', data[12:28])
    header = data[32 + next_offset:32 + next_offset + next_size]
    r = Reader(header)
    t = r.num()
    while t == 0x17:
        info = read_streams_info(r)
        header = unpack_streams(data, info)[0]
        r = Reader(header)
        t = r.num()
    assert t == 0x01
    info = None
    names, empty_stream, empty_file = [], [], []
    while True:
        t = r.num()
        if t == 0:
            break
        if t == 0x02:
            while r.num() != 0:
                r.bytes(r.num())
        elif t == 0x04:
            info = read_streams_info(r)
        elif t == 0x05:
            n = r.num()
            empty_stream = [False] * n
            while True:
                pt = r.num()
                if pt == 0:
                    break
                size = r.num()
                body = Reader(r.bytes(size))
                if pt == 0x0E:
                    empty_stream = body.bits(n)
                elif pt == 0x0F:
                    empty_file = body.bits(sum(empty_stream))
                elif pt == 0x11:
                    assert body.byte() == 0
                    names = body.d[1:].decode('utf-16-le').split('\x00')[:n]
        else:
            raise ValueError('unexpected header property %#x' % t)
    outputs = unpack_streams(data, info) if info else []
    pieces = []
    for out, count in zip(outputs, info['counts'] if info else []):
        pieces.append((out, count))
    sizes = iter(info['sizes'] if info else [])
    streams = []
    for out, count in pieces:
        pos = 0
        for _ in range(count):
            s = next(sizes)
            streams.append(out[pos:pos + s])
            pos += s
    stream_iter = iter(streams)
    empty_index = 0
    for i, name in enumerate(names):
        target = os.path.normpath(os.path.join(outdir, name.replace('\\', '/')))
        assert target.startswith(os.path.normpath(outdir) + os.sep), 'unsafe path ' + name
        if empty_stream and empty_stream[i]:
            is_file = empty_file[empty_index] if empty_index < len(empty_file) else False
            empty_index += 1
            if is_file:
                os.makedirs(os.path.dirname(target), exist_ok=True)
                open(target, 'wb').close()
            else:
                os.makedirs(target, exist_ok=True)
            continue
        os.makedirs(os.path.dirname(target), exist_ok=True)
        with open(target, 'wb') as f:
            f.write(next(stream_iter))
        print(name)


if __name__ == '__main__':
    main(sys.argv[1], sys.argv[2])
