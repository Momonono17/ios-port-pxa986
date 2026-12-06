#!/usr/bin/env python3
"""Compile a small .dtsi (the subset used by devicetree/goyawifi.dtsi) into an
Apple-format flattened device tree, the kind XNU's DTInit() reads.

Apple format (pexpert/gen/device_tree.c), little endian:
  node     = u32 nProperties, u32 nChildren, properties..., children...
  property = char name[32], u32 length, data padded to 4 bytes
Every node has a "name" property (the node name without unit address).

The dtsi syntax handled: nested nodes, `label:` prefixes, `prop;`, `prop = "a", "b";`,
`prop = <1 0x2 &label>;` (a label reference becomes the phandle 1), comments, and
`#include` lines (ignored). Anything else is an error, so a typo cannot silently
produce a short tree.

usage: mkdevicetree.py in.dtsi out.bin
"""
import re, struct, sys

def tokenize(text):
    text = re.sub(r'/\*.*?\*/', '', text, flags=re.S)
    text = re.sub(r'//[^\n]*', '', text)
    text = re.sub(r'^\s*#include[^\n]*', '', text, flags=re.M)
    return re.findall(r'"(?:[^"\\]|\\.)*"|<[^>]*>|[A-Za-z0-9_#.+@&:/\-][A-Za-z0-9_#.+@&:,\-]*|[{};=,]', text)

class Node:
    def __init__(self, name):
        self.name, self.props, self.children = name, [], []

def parse(tokens):
    pos = 0
    def node(name):
        nonlocal pos
        n = Node(name)
        while True:
            t = tokens[pos]
            if t == '}':
                pos += 1
                assert tokens[pos] == ';', "expected ; after }"
                pos += 1
                return n
            # label:  -> skip
            if t.endswith(':'):
                pos += 1
                continue
            if tokens[pos + 1] == '{':
                pos += 2
                n.children.append(node(t.split('@')[0]))
                continue
            if tokens[pos + 1] == ';':          # boolean property
                n.props.append((t, b''))
                pos += 2
                continue
            assert tokens[pos + 1] == '=', "cannot parse near %r" % tokens[pos:pos + 4]
            pos += 2
            data = b''
            while True:
                v = tokens[pos]; pos += 1
                if v.startswith('"'):
                    data += v[1:-1].encode() + b'\0'
                elif v.startswith('<'):
                    for w in v[1:-1].split():
                        if w.startswith('&'):
                            data += struct.pack('<I', 1)
                        else:
                            data += struct.pack('<I', int(w, 0))
                else:
                    raise SystemExit("unexpected value %r" % v)
                sep = tokens[pos]; pos += 1
                if sep == ';':
                    break
                assert sep == ',', "expected , or ; near %r" % tokens[pos - 2:pos + 2]
            n.props.append((t, data))
    while tokens[pos] != '/':
        pos += 1
    assert tokens[pos + 1] == '{'
    pos += 2
    return node('device-tree')

def emit(n):
    props = [("name", n.name.encode() + b'\0')] + [(k, v) for k, v in n.props if k != 'name']
    out = struct.pack('<II', len(props), len(n.children))
    for k, v in props:
        assert len(k) < 32, "property name too long: " + k
        out += k.encode().ljust(32, b'\0') + struct.pack('<I', len(v)) + v + b'\0' * (-len(v) % 4)
    for c in n.children:
        out += emit(c)
    return out

def with_chosen(root):
    """XNU expects /chosen and /chosen/memory-map to exist."""
    if not any(c.name == 'chosen' for c in root.children):
        ch = Node('chosen'); mm = Node('memory-map'); ch.children.append(mm)
        root.children.append(ch)
    for c in root.children:
        if c.name == 'chosen':
            for m in c.children:
                if m.name == 'memory-map' and not any(k == 'RAMDisk' for k, _ in m.props):
                    m.props.append(('RAMDisk', b'\0' * 8))   # patched by the loader at boot
    return root

if __name__ == '__main__':
    root = with_chosen(parse(tokenize(open(sys.argv[1]).read())))
    blob = emit(root)
    open(sys.argv[2], 'wb').write(blob)
    print("device tree: %d bytes, %d top-level nodes" % (len(blob), len(root.children)))
