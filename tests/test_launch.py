#!/usr/bin/env python3
"""Run the built GBA emulator inside mGBA; no proprietary ROM fixtures needed."""
import argparse
import ctypes
import ctypes.util
import os
from pathlib import Path
import struct
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
KERNEL_FAT = Path(os.environ.get("KERNEL_FATFS", ROOT.parent / "omega-de-kernel/source/ff15"))


def record(rom, payload, compress):
    checksum = sum(struct.unpack_from('<I', rom, i)[0]
                   for i in range(0, 16384, 128)) & 0xffffffff
    data = payload
    if compress:
        library = ctypes.CDLL(ctypes.util.find_library('lzo2'))
        out = ctypes.create_string_buffer(40000)
        length = ctypes.c_size_t(len(out))
        workspace = ctypes.create_string_buffer(1048576)
        result = library.lzo1x_1_compress(payload, len(payload), out,
                                        ctypes.byref(length), workspace)
        if result:
            raise RuntimeError(f'LZO compression failed: {result}')
        data = out.raw[:length.value]
        data += bytes(-len(data) % 4)
    header = struct.pack('<IHHIII32s', 0x57a731d8, 48 + len(data),
                         1, len(payload), 0, checksum, b'TESTROM')
    return (header + data).ljust(65536, b'\0')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--mapper', help='Run only this synthetic mapper (plus startup checks)')
    parser.add_argument('--full-menus', action='store_true', help='Exercise every menu entry on 64/128 KiB save fixtures')
    parser.add_argument('--game', type=Path, help='Optional local GB/GBC ROM')
    parser.add_argument('--save', type=Path, help='Its optional existing Goomba .esv')
    parser.add_argument('--gameplay', action='store_true',
                        help='Run local game for 18000 extra frames with Start/A input and a save-byte timing probe')
    parser.add_argument('--screens', type=Path, help='Store gameplay frames as 240x160 RGBA snapshots')
    args = parser.parse_args()
    if args.save and not args.game:
        parser.error('--save requires --game')
    if args.gameplay and not args.game:
        parser.error('--gameplay requires --game')
    emulator = (ROOT / 'jagoombacolor.gba').read_bytes()
    devkit = Path(os.environ.get('DEVKITARM', '/opt/devkitpro/devkitARM'))
    symbols = subprocess.check_output(
        [str(devkit / 'bin/arm-none-eabi-nm'), str(ROOT / 'jagoombacolor.elf')],
        text=True)
    assert 'lzo1x_' not in symbols, 'Compression code must not be linked into the emulator'
    frame_address = next(line.split()[0] for line in symbols.splitlines()
                         if line.endswith(' frametotal'))
    wram_address = next(line.split()[0] for line in symbols.splitlines()
                        if line.endswith(' XGB_RAM'))
    menu_selection = next(line.split()[0] for line in symbols.splitlines()
                          if line.endswith(' main_ui_selection'))
    menu_items = next(line.split()[0] for line in symbols.splitlines()
                      if line.endswith(' mainmenuitems'))
    with tempfile.TemporaryDirectory(prefix='jagoomba-launch-') as directory:
        tmp = Path(directory)
        sd_image = tmp / 'sd.img'
        with sd_image.open('wb') as image:
            image.truncate(32 * 1024 * 1024)
        subprocess.run(['mkfs.fat', str(sd_image)], check=True, stdout=subprocess.DEVNULL)
        os.environ['TEST_SD_IMAGE'] = str(sd_image)
        bank_test = tmp / 'bank-test'
        subprocess.run(['cc', '-std=c99', '-Wall', '-Wextra', '-fsanitize=address,undefined',
                        '-I' + str(ROOT / 'src'), str(ROOT / 'tests/bankstore_test.c'),
                        str(ROOT / 'src/bankstore.c'), '-o', str(bank_test)], check=True)
        subprocess.run([str(bank_test)], check=True)
        menu_symbols = tmp / 'menu-symbols'
        elf_symbols = subprocess.check_output([str(devkit / 'bin/arm-none-eabi-readelf'),
                                               '-sW', str(ROOT / 'jagoombacolor.elf')], text=True)
        menu_symbols.write_text(''.join(f'{f[7]} {f[1]}\n' for line in elf_symbols.splitlines()
                                       if len(f := line.split()) == 8 and f[0].rstrip(':').isdigit()))
        runner = tmp / 'runner'
        subprocess.run(['cc', '-Wall', '-Wextra', str(ROOT / 'tests/launch_runner.c'),
                        '-DSTATEFILE_EXTERNAL_FS', '-I'+str(ROOT/'src'), '-I'+str(KERNEL_FAT),
                        *[str(KERNEL_FAT/Path(p).name) if p.startswith('vendor/fatfs/') else str(ROOT/p) for p in ('tests/kernel_bridge_model.c','src/bankstore.c','src/statefile.c','src/statebridge.c','src/game_config.c','src/configfile.c','vendor/fatfs/ff.c','vendor/fatfs/ffunicode.c')],
                        '-o', str(runner), '-lmgba'], check=True)
        payload = bytes((i * 37 + i // 256) & 255 for i in range(32768))
        expected = tmp / 'expected.bin'
        expected.write_bytes(payload)

        fixture_number=0
        def run(name, game, save, compare, persist=None, state=False):
            nonlocal fixture_number
            fixture_number+=1
            combined = tmp / 'combined.gba'
            combined.write_bytes(emulator + game)
            save_copy = tmp / 'input.sav'
            save_copy.write_bytes(save)
            print(name, flush=True)
            env = dict(os.environ,TEST_ROM_TITLE=f"Fixture {fixture_number}.gbc")
            env['TEST_MENU_SELECTION'] = '0x' + menu_selection
            env['TEST_MENU_ITEMS'] = '0x' + menu_items
            if persist is not None:
                persist_file = tmp / 'persist.bin'
                persist_file.write_bytes(persist)
                env['TEST_PERSIST'] = str(persist_file)
            if args.full_menus and state and game[0x149] in (4, 5):
                env['TEST_MENU_SYMBOLS'] = str(menu_symbols)
            if game[0x147] == 0x1e:
                env['TEST_RUMBLE'] = '1'
            if state:
                env['TEST_STATE'] = '1'
                env['TEST_POWER_STATE'] = '1'
                env['TEST_REBOOT'] = '1'
                env['TEST_WRAM'] = '0x' + wram_address
                env['TEST_COLOR'] = str(game[0x143])
            subprocess.run([str(runner), str(combined), str(save_copy),
                            str(len(emulator)), '0x' + frame_address,
                            str(expected) if compare else '-'],
                           check=True, timeout=60 if args.full_menus else 20, env=env)

        for color, label in [(0, 'GB'), (0x80, 'GBC')]:
            rom = bytearray(32768)
            rom[0x100:0x104] = bytes.fromhex('00 c3 50 01')  # Jump to test loop.
            rom[0x104:0x108] = bytes.fromhex('ce ed 66 66')  # Goomba recognition tag.
            rom[0x134:0x13b] = b'TESTROM'
            rom[0x143] = color
            rom[0x147] = 3
            rom[0x149] = 3
            rom[0x150:0x152] = bytes.fromhex('18 fe')  # Loop without touching RAM.
            run(f'{label}: empty save', rom, bytes(65536), False)
            run(f'{label}: raw cartridge dump', rom, payload + bytes(32768), True)
            for compressed in (False, True):
                literal=record(rom,payload,compressed)
                expected.write_bytes(literal[:32768])
                run(f'{label}: raw bytes with old magic {compressed}', rom, literal, True)
            expected.write_bytes(payload)
        # Mapper-driven writes, cache-group switches, and full raw-state round trips.
        cases = [
            ('ROM only', 0, 0, 0),
            ('ROM+RAM', 9, 1, 2048), ('ROM+RAM', 9, 2, 8192),
            ('MBC1', 3, 1, 2048), ('MBC1', 3, 2, 8192), ('MBC1', 3, 3, 32768),
            ('MBC2', 6, 0, 512),
            ('MBC3', 0x13, 2, 8192), ('MBC3', 0x13, 3, 32768),
            ('MBC3+RTC', 0x10, 3, 32768),
            ('MBC5', 0x1b, 2, 8192), ('MBC5', 0x1b, 3, 32768),
            ('MBC5', 0x1b, 5, 65536), ('MBC5', 0x1b, 4, 131072),
            ('MBC5+rumble', 0x1e, 5, 65536),
        ]
        for color, label in [(0, 'GB'), (0x80, 'GBC'), (0xc0, 'GBC-only')]:
            for mapper, cart_type, size_code, size in cases:
                if args.mapper and mapper != args.mapper:
                    continue
                rom = bytearray(32768)
                rom[0x100:0x104] = bytes.fromhex('00 c3 50 01')
                rom[0x104:0x108] = bytes.fromhex('ce ed 66 66')
                rom[0x134:0x13b] = b'TESTROM'
                rom[0x143], rom[0x147], rom[0x149] = color, cart_type, size_code
                program = bytearray()
                def write(address, value):
                    program.extend((0x3e, value, 0xea, address & 255, address >> 8))
                write(0x0000, 0x0a)
                if cart_type == 0x1e:
                    write(0x4000, 8)
                    write(0x4000, 0)
                if mapper == 'MBC1':
                    write(0x6000, 1)
                # Incompressible-ish patterned payload: verify every persisted byte,
                # not just the two bytes deliberately changed in each RAM bank.
                original = bytes((i * 37 + i // 256) & (15 if mapper == 'MBC2' else 255)
                                 for i in range(size))
                target = bytearray(original)
                for bank in range(max(1, size // 8192) if size else 0):
                    if size > 8192:
                        write(0x4000, bank)
                    span = min(size, 8192)
                    b = (bank + 5) & 15
                    # Read from the newly selected bank, then write that byte back
                    # elsewhere. This catches read-side cache aliasing as well.
                    program.extend((0xfa, 0x01, 0xa0, 0xea, 0x00, 0xa0))
                    a = original[bank * 8192 + 1]
                    write(0xa000 + span - 1, b)
                    target[bank * 8192], target[bank * 8192 + span - 1] = a, b
                # Return to bank 0, exercising an upper-to-lower cache swap too.
                if size > 8192:
                    write(0x4000, 0)
                program.extend((0x18, 0xfe))
                rom[0x150:0x150+len(program)] = program
                expected.write_bytes(target[:min(size, 32768)])
                save = original.ljust(max(65536, size), b'\x00')
                run(f'{label} {mapper} {size} bytes: auto-save + banked state',
                    rom, save, True, bytes(target), True)
        if args.game:
            if args.gameplay:
                os.environ['TEST_LONG_FRAMES'] = '18000'
                os.environ['TEST_DIRTY'] = '1'
                os.environ['TEST_MAX_IRQ_PAUSE'] = '4096'
                if args.screens:
                    args.screens.mkdir(parents=True, exist_ok=True)
                    os.environ['TEST_SCREEN_DIR'] = str(args.screens.resolve())
            run('Local game: launch smoke test (no gameplay assertions)',
                args.game.read_bytes(), args.save.read_bytes() if args.save else bytes(65536),
                False)
    print('All launch checks passed. This does not validate physical flashcart behavior.')


if __name__ == '__main__':
    main()
