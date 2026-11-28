#!/usr/bin/env python3
"""Inspect a GB/GBC game's RAM size or create a new, blank raw kernel save."""
import argparse
from pathlib import Path


def sizes(rom):
    if len(rom) < 0x150:
        raise ValueError('ROM is too short to contain a cartridge header')
    cart, code = rom[0x147], rom[0x149]
    if cart in (5, 6):
        ram = 512
    else:
        table = (0, 2048, 8192, 32768, 131072, 65536)
        if code >= len(table):
            raise ValueError(f'Unknown RAM size code {code:#x}')
        ram = table[code]
    return ram, max(65536, ram)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('rom', type=Path)
    parser.add_argument('--create', type=Path,
                        help='Create this .esv file; refuses to overwrite existing files')
    args = parser.parse_args()
    try:
        ram, kernel = sizes(args.rom.read_bytes())
        print(f'Cartridge RAM: {ram} bytes; kernel .esv size: {kernel} bytes')
        if args.create:
            with args.create.open('xb') as f:
                f.write(bytes(kernel))
            print(f'Created blank raw save: {args.create}')
    except (OSError, ValueError) as error:
        parser.exit(1, f'{error}\n')


if __name__ == '__main__':
    main()
