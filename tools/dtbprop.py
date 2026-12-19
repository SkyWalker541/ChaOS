#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# One 32-bit property of one node in a flattened device tree, as a number:
#
#   tools/dtbprop.py brick.dtb /soc@03000000/codec@0x05096000 dacdrc_cfg
#
# Printed in hex ("0x0"); exits 1, with why, when the node or the property
# isn't there or isn't one cell. For checks that must not need dtc's fdtget
# (tools/pro-detect-check.sh). Reads the structure block as the devicetree
# specification lays it out: FDT_BEGIN_NODE, FDT_PROP, FDT_END_NODE, FDT_NOP,
# FDT_END, each token 4-byte aligned.
import struct
import sys


def main(path, node, prop):
    d = open(path, 'rb').read()
    if len(d) < 40 or struct.unpack('>I', d[0:4])[0] != 0xd00dfeed:
        sys.exit('%s: not a device tree' % path)
    off_struct, off_strings = struct.unpack('>II', d[8:16])
    want = [p for p in node.split('/') if p]
    stack, i = [], off_struct
    while True:
        tok = struct.unpack('>I', d[i:i + 4])[0]
        i += 4
        if tok == 1:                                    # FDT_BEGIN_NODE
            end = d.index(b'\0', i)
            name = d[i:end].decode()
            i = (end + 4) & ~3
            if name or stack:
                stack.append(name)
            else:
                stack.append('')                        # the root
        elif tok == 2:                                  # FDT_END_NODE
            stack.pop()
        elif tok == 3:                                  # FDT_PROP
            ln, nameoff = struct.unpack('>II', d[i:i + 8])
            val = d[i + 8:i + 8 + ln]
            i = (i + 8 + ln + 3) & ~3
            pname = d[off_strings + nameoff:d.index(b'\0', off_strings + nameoff)].decode()
            if [s for s in stack if s] == want and pname == prop:
                if ln != 4:
                    sys.exit('%s: %s %s is %d bytes, not one cell' % (path, node, prop, ln))
                print(hex(struct.unpack('>I', val)[0]))
                return
        elif tok == 4:                                  # FDT_NOP
            pass
        elif tok == 9:                                  # FDT_END
            sys.exit('%s: no %s in %s' % (path, prop, node))
        else:
            sys.exit('%s: a token %d it does not know at %d' % (path, tok, i - 4))


if __name__ == '__main__':
    if len(sys.argv) != 4:
        sys.exit('usage: dtbprop.py DTB NODE PROPERTY')
    main(*sys.argv[1:])
