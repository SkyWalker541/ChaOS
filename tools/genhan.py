#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""ChaOS: src/han.h, which Han characters Japanese and mainland China write
with: a bit each from U+4E00 to U+9FFF, from JIS X 0208 and GB 2312 as Python
knows them. Noto Sans CJK draws one character differently for Japan and for
China; a name with no kana and no Hangul in it is told by its characters
(src/names.c).

  tools/genhan.py > src/han.h"""


def bits(codec):
    b = bytearray((0x9FFF - 0x4E00 + 8) // 8)
    for c in range(0x4E00, 0xA000):
        try:
            if len(chr(c).encode(codec)) == 2:
                b[(c - 0x4E00) >> 3] |= 1 << (c & 7)
        except UnicodeEncodeError:
            pass
    return b


print('/* SPDX-License-Identifier: GPL-3.0-or-later */')
print('/* Made by tools/genhan.py: a bit a character, U+4E00 to U+9FFF */')
for name, codec in (('HAN_JP', 'euc_jp'), ('HAN_CN', 'gb2312')):
    b = bits(codec)
    print('static const unsigned char %s[%d] = {' % (name, len(b)))
    for i in range(0, len(b), 24):
        print('\t' + ','.join(str(x) for x in b[i:i + 24]) + ',')
    print('};')
