#!/usr/bin/env python3
from pathlib import Path
import subprocess,tempfile
r=Path(__file__).resolve().parents[1];k=r.parent/'omega-de-kernel'
with tempfile.TemporaryDirectory(prefix='jagoomba-border-') as directory:
 t=Path(directory);exe=t/'test'
 subprocess.run(['cc','-std=c99','-Wall','-Wextra','-fsanitize=address,undefined','-DJAGOOMBA_BORDER_HOST',
  '-I'+str(r/'src'),'-I'+str(k/'source/ff15'),'-I'+str(k/'source'),
  *map(str,[r/'tests/border_file_test.c',r/'src/custom_border_format.c',k/'source/jagoomba_border.c',
  r/'src/statefile.c',r/'src/bankstore.c',k/'source/ff15/ff.c',k/'source/ff15/ffunicode.c']),'-o',str(exe)],check=True)
 for name,formatter in [('FAT16',['mkfs.fat','-F','16']),('FAT32',['mkfs.fat','-F','32']),('exFAT',['mkfs.exfat'])]:
  image=t/'sd.img'
  with image.open('wb') as f:f.truncate(64*1024*1024)
  subprocess.run(formatter+[str(image)],stdout=subprocess.DEVNULL,check=True)
  print(name,flush=True);subprocess.run([str(exe),str(image)],check=True)
