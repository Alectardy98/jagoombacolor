#!/usr/bin/env python3
"""Exercise every enabled menu entry on supplied local GB/GBC ROMs in mGBA.
Uses temporary zero-filled saves. Exit is checked to the cartridge-reset handoff;
the real DE kernel and oscillator switching are not emulated.
"""
import argparse
import os
from pathlib import Path
import subprocess
import tempfile
from border_fixture import patch_border, expected_vram

ROOT = Path(__file__).resolve().parents[1]
KERNEL_FAT = Path(os.environ.get("KERNEL_FATFS", ROOT.parent / "omega-de-kernel/source/ff15"))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--filesystem', choices=['fat16', 'fat32', 'exfat'], default='fat16')
    parser.add_argument('--rtc', action='store_true', help='Enable mGBA cartridge RTC hardware')
    parser.add_argument('--dirty-menu', action='store_true', help='Dirty the entire battery cache and check menu autosave timing/data')
    parser.add_argument('games', nargs='+', type=Path)
    parser.add_argument('--frames', type=int, default=3600,
                        help='Scripted Start/A frames before menu checks')
    parser.add_argument('--border', type=Path)
    args = parser.parse_args()
    emulator = (ROOT / 'jagoombacolor.gba').read_bytes()
    devkit = Path(os.environ.get('DEVKITARM', '/opt/devkitpro/devkitARM'))
    output = subprocess.check_output([str(devkit / 'bin/arm-none-eabi-readelf'),
                                     '-sW', str(ROOT / 'jagoombacolor.elf')], text=True)
    symbols = {}
    for line in output.splitlines():
        fields = line.split()
        if len(fields) == 8 and fields[0].rstrip(':').isdigit():
            symbols[fields[7]] = int(fields[1], 16)
    with tempfile.TemporaryDirectory(prefix='jagoomba-menu-') as directory:
        tmp = Path(directory)
        sd_image = tmp / 'sd.img'
        with sd_image.open('wb') as image:
            image.truncate(64 * 1024 * 1024)
        formatter = ['mkfs.exfat'] if args.filesystem == 'exfat' else ['mkfs.fat', '-F', '32' if args.filesystem == 'fat32' else '16']
        subprocess.run(formatter + [str(sd_image)], check=True, stdout=subprocess.DEVNULL)
        os.environ['TEST_SD_IMAGE'] = str(sd_image)
        runner = tmp / 'runner'
        subprocess.run(['cc', '-Wall', '-Wextra', str(ROOT / 'tests/launch_runner.c'),
                        '-DSTATEFILE_EXTERNAL_FS', '-I'+str(ROOT/'src'), '-I'+str(KERNEL_FAT),
                        *[str(KERNEL_FAT/Path(p).name) if p.startswith('vendor/fatfs/') else str(ROOT/p) for p in ('tests/kernel_bridge_model.c','src/bankstore.c','src/statefile.c','src/statebridge.c','src/game_config.c','src/configfile.c','vendor/fatfs/ff.c','vendor/fatfs/ffunicode.c')],
                        '-o', str(runner), '-lmgba'], check=True)
        if args.border:
            border=args.border.read_bytes()
            emulator=patch_border(emulator,symbols['custom_border_slot']-0x08000000,border)
            expected=tmp/'border-vram.bin';expected.write_bytes(expected_vram(border))
            os.environ['TEST_BORDER_EXPECT']=str(expected)
            os.environ.setdefault('TEST_BORDER_SCREEN','/tmp/jagoomba-custom-border.rgba')
        symbol_file = tmp / 'symbols'
        symbol_file.write_text(''.join(f'{name} {address:x}\n' for name, address in symbols.items()))
        for game in args.games:
            rom = game.read_bytes()
            combined = tmp / 'combined.gba'
            combined.write_bytes(emulator + rom)
            save = tmp / 'save.esv'
            save.write_bytes(bytes(131072))
            print(f'FULL MENU: {game.name}; ROM={len(rom)}; mapper={rom[0x147]:02x}; RAM code={rom[0x149]}', flush=True)
            env = dict(os.environ, TEST_ROM_TITLE=game.name, TEST_MENU_SYMBOLS=str(symbol_file),
                       TEST_LONG_FRAMES=str(args.frames), TEST_COLOR=str(rom[0x143]))
            if 0x1c <= rom[0x147] <= 0x1e:
                env["TEST_ALLOW_RUMBLE"] = "1"
            if args.rtc:
                env['TEST_RTC'] = '1'
            if args.dirty_menu:
                env.update(TEST_MENU_FLUSH='1', TEST_MENU_PAUSE_LIMIT='4096')
            subprocess.run([str(runner), str(combined), str(save), str(len(emulator)),
                            hex(symbols['frametotal']), '-'], env=env, check=True, timeout=60)
    print('All menu checks passed; physical sleep/reset and overclock behavior still need hardware tests.')


if __name__ == '__main__':
    main()
