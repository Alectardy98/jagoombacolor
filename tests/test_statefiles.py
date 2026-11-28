#!/usr/bin/env python3
"""Test raw state files on disposable FAT16/FAT32/exFAT images under sanitizers."""
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
with tempfile.TemporaryDirectory(prefix='jagoomba-statefiles-') as directory:
    tmp = Path(directory)
    executable = tmp / 'test'
    subprocess.run(['cc', '-std=c99', '-Wall', '-Wextra', '-fsanitize=address,undefined',
                    '-I' + str(ROOT / 'src'), '-I' + str(ROOT / 'vendor/fatfs'),
                    *[str(ROOT / p) for p in ('tests/statefile_test.c', 'src/statefile.c',
                        'src/bankstore.c', 'vendor/fatfs/ff.c', 'vendor/fatfs/ffunicode.c')],
                    '-o', str(executable)], check=True)
    bridge_test = tmp / 'bridge-test'
    subprocess.run(['cc', '-std=c99', '-Wall', '-Wextra', '-fsanitize=address,undefined',
                    '-I' + str(ROOT / 'src'), '-I' + str(ROOT / 'vendor/fatfs'),
                    *[str(ROOT / p) for p in ('tests/statebridge_test.c', 'src/statefile.c',
                        'src/statebridge.c','src/game_config.c','src/configfile.c', 'src/bankstore.c', 'vendor/fatfs/ff.c', 'vendor/fatfs/ffunicode.c')],
                    '-o', str(bridge_test)], check=True)
    for name, formatter in [('FAT16', ['mkfs.fat', '-F', '16']),
                            ('FAT32', ['mkfs.fat', '-F', '32']), ('exFAT', ['mkfs.exfat'])]:
        disk = tmp / (name + '.img')
        with disk.open('wb') as f:
            f.truncate(64 * 1024 * 1024)
        subprocess.run(formatter + [str(disk)], check=True, stdout=subprocess.DEVNULL)
        print(name, flush=True)
        subprocess.run([str(executable), str(disk)], check=True)
        subprocess.run([str(bridge_test), str(disk)], check=True)
