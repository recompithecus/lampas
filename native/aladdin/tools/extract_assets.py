#!/usr/bin/env python3
"""extract_assets.py ROM OUTDIR: the game's data from the player's own copy of
the cartridge. Checks the ROM, then writes OUTDIR/game.dat: the game's tables
decoded and its streams, as the converter in convert/ (compiled here with cc)
makes them from the ROM's data alone, the original's code left out. The list of
what is data is assets.csv beside this (made by make_assets_csv.py from the
decompilation's code map). The builder runs the same converter."""
import csv, glob, hashlib, os, subprocess, sys, tempfile

SHA1 = 'bd5fea18ce7456cc0231a39473927d8ea9c6589b'


def main():
    rom = open(sys.argv[1], 'rb').read()
    if len(rom) & 0x200:
        rom = rom[0x200:]
    if hashlib.sha1(rom).hexdigest() != SHA1:
        sys.exit('extract_assets: this is not the expected Aladdin (USA) cartridge')
    image = bytearray(len(rom))
    kept = {}
    here = os.path.dirname(os.path.abspath(__file__))
    with open(os.path.join(here, 'assets.csv')) as f:
        for row in csv.DictReader(f):
            start, end = int(row['start'], 16), int(row['end'], 16)
            image[start:end] = rom[start:end]
            kept[row['reader']] = kept.get(row['reader'], 0) + end - start
    os.makedirs(sys.argv[2], exist_ok=True)
    src = os.path.join(here, '..', 'src')
    out = os.path.join(sys.argv[2], 'game.dat')
    with tempfile.TemporaryDirectory() as tmp:
        tool, img = os.path.join(tmp, 'convert'), os.path.join(tmp, 'image')
        subprocess.check_call([os.environ.get('CC', 'cc'), '-O1', '-I', src, '-I', os.path.join(here, 'convert'), '-o', tool]
                              + sorted(glob.glob(os.path.join(here, 'convert', '*.c')))
                              + [os.path.join(src, 'data', 'store.c'), os.path.join(src, 'data', 'pool.c')])
        with open(img, 'wb') as f:
            f.write(image)
        subprocess.check_call([tool, img, out])
    old = os.path.join(sys.argv[2], 'cart.dat')     # the image an earlier extraction left: not to be packaged
    if os.path.exists(old):
        os.remove(old)
    print('from %s; %d B left out as code' % (
        ', '.join('%s %d B' % kv for kv in sorted(kept.items())), len(image) - sum(kept.values())))

main()
