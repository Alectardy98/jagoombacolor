# Custom Super Game Boy borders — raw-dev11 candidate

Put a standard 10,112-byte `.sgb` border in:
`/SYSTEM/GOOMBA COLOR EXTRAS/SGB Borders/`
Replace the game's .gb/.gbc extension with .sgb, keeping the rest of its name:

- `Pokemon Gold.gbc` → `Pokemon Gold.sgb`
- `The Legend of Zelda - Link's Awakening.gb` → `The Legend of Zelda - Link's Awakening.sgb`

A valid matching file overrides the native border. Missing or invalid files
leave normal Jagoomba behavior intact. Games with the same basename share a
border, even if one is .gb and the other .gbc. There is no automatic generic
fallback file; the installed generic samples are named for individual games.

Flash the matching dev11 kernel from `dist/ezkernelnew.bin` in the kernel repo.
It embeds this emulator; matching `dist/SYSTEM/PLUG/gb.gba` and `gbc.gba` are
provided too. Copying plugins alone cannot enable SD border loading in an old
kernel. The kernel reads the border before launch and places it in a reserved
slot in the emulator's PSRAM image. It does not use the battery/state FRAM banks.

Custom borders survive menu use, restart and state loading. Remove or rename the
.sgb file and relaunch the game to restore normal/native border behavior. Native
SGB tile/map transfers are ignored while a valid custom border is active.

## Format and artwork

The supported format is used by MiSTer and Marc Robledo's SGB tools:
8192 bytes of SNES 4bpp tiles, 1792 bytes of tilemap (32×28), then 128 bytes of
palettes. It has no header. Other files renamed .sgb are not automatically valid.
PNG/JPEG files are not decoded on the GBA.

Use [Super Game Boy Border Converter](https://www.marcrobledo.com/super-game-boy-border-converter/)
to convert a 256×224 PNG and download a .sgb file. Its
[source](https://github.com/marcrobledo/super-game-boy-border-converter/blob/main/app/sgb-converter.js)
defines this layout in exportSGB(). Artwork must fit 256 SNES tiles and the
SGB palettes. The GBA shows a centered 240×160 crop, as native Jagoomba SGB
borders do: 8 pixels are cropped from each side and 32 from top and bottom.
Keep important decorations near the game window.

PC checks passed for filename lookup, absent/malformed files on FAT16/FAT32/exFAT,
planar tile conversion and flips, and exact custom tile/map/palette contents in
mGBA after gameplay, full menu use, save/load state and restart. Crystal, Gold,
Silver, Oracle of Ages and Mario Deluxe were tested with custom borders; Gold
and Pinball were also tested without one. No-border MBC5 large-save/state tests
passed. Physical cartridge and overclock testing of dev11 remains pending.
The accepted dev9 backup in USB folder 7 is unchanged.

Reproduce tests with `python3 tests/test_border_files.py` and
`python3 tests/test_menus.py --rtc --dirty-menu --filesystem exfat --border /path/to/border.sgb /path/to/game.gbc`.

## Sample borders on the SD card

The samples come from the [SGB Border Injector community gallery](https://github.com/marcrobledo/super-game-boy-border-injector/tree/main/web-injector/assets/border-gallery).
Its author list is in [border-gallery.js](https://github.com/marcrobledo/super-game-boy-border-injector/blob/main/web-injector/app/border-gallery.js).
The SD folder's SOURCES.txt records each file, author and original download.
No game ROMs are included or changed.
