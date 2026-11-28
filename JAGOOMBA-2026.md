# Jagoomba 2026 raw-dev9 — filename-based kernel state backup

## Confirmed hardware save point — 2026-11-28

After testing raw-dev9, Alec reported that everything was working well,
including the save-state/bank-switching workflow. This is the accepted baseline
before further changes. The earlier investigation and PC-test limits below are
retained as history; no separate overclock-speed matrix was recorded for dev9.

USB recovery snapshot: `xxxDONT_TOUCHxxx/7. Codex save state and bank switching/`
contains ezkernelnew.bin, ezkernelnew.c, gb.gba and gbc.gba.
Git save-point tag: `savepoint-2026-11-28-raw-dev9` in both forks.

## Dev9 physical-read fix candidate

The card's dev8 log confirms the new kernel ran. It read metadata marker
06424448 instead of 3642474a, and state marker 22534448 instead of 3253474a.
Both reads reported success, so the exporter treated the damaged markers as
no pending Jagoomba state. This does not establish whether stored bytes were
damaged or the reads themselves were wrong.

Dev8's new transfer loop was linked at 08006044 in cartridge ROM. Existing
kernel ReadSram/WriteSram routines execute from IWRAM. Dev9 moves the entire
FRAM transfer loop into IWRAM (verified at 03002178) and adds a build assertion
for this placement. It also verifies the complete filename context after
writing it, before launching a ROM. Header/checksum validation remains intact;
we do not repair or accept corrupt state bytes.

Host tests include deliberately damaged metadata read-back, filename routing,
and FAT16/FAT32/exFAT file round trips. The source-backed IWRAM change is a
hardware fix candidate, not yet physically verified. The configured hardware
document library is unavailable. Save a NEW state after flashing dev9, then
power cycle and accept backup. The debug log appends dev9 entries.

Jagoomba is embedded in Alec's modified Omega DE kernel. Flash the new
`ezkernelnew.bin`; matching GB/GBC plugins are supplied too.

Every .gb and .gbc ROM qualifies for state handling, case-insensitively. The
kernel no longer calculates or compares a ROM/game ID for state export or
preloading. It records the full ROM filename in FRAM and uses that filename:
`/SYSTEM/jagoomba save states/<ROM filename>.jst`
For example: `The Legend of Zelda - Link's Awakening.gb.jst`.
GB and GBC files with the same stem remain distinct. Identically named ROMs in
different directories share a state filename; renaming a ROM changes its state
filename. Names longer than 247 bytes are rejected rather than truncated, to
leave room for .jst.tmp within FAT's filename limit.

While playing, Save State writes raw uncompressed data to FRAM pages 40..70.
Battery RAM uses pages 00/10; bridge filename metadata uses page 30. At the
normal kernel battery-backup prompt, accepting backup exports the state before
the separate battery .esv file. Automatic backup does the same. If there is no
battery-backup flag, the kernel checks states at startup. Before launching a
GB/GBC ROM it also exports any pending state, then preloads the selected ROM's
state file into state FRAM. Only Jagoomba's Load State applies that snapshot.

State structure, size and checksum checks remain. Files are written to .tmp,
verified, and published with the preceding version retained as .bak. Missing
states are normal; failed exports block overwriting pending state. No compressed
saves or mGBA-compatible containers are used. Jagoomba itself still checks ROM
compatibility when actually applying a state; that is separate from kernel
extension routing and exporting. Native GBA RTS shares these state banks.

This revision uses metadata format 2. Launch the game under dev9 and create a
new state for testing. It does not import dev6/dev7 ID-named state files or their
old metadata. The old files are left untouched.

PC validation: FAT16/FAT32/exFAT save/load and failure recovery; extension
routing, export with arbitrary ROM IDs, long filenames and distinct filenames;
MBC5 large-state cold reloads; exact embedded emulator identity and RAM bounds.
Physical power-cycle persistence is still unconfirmed. Dev7/development logs
remain at `/SYSTEM/jagoomba-state-debug.txt`; dev9 entries identify this build.
Expected metadata magic is 3642474a with version 2; state magic is 3253474a.
Export=1 can also mean there was no recognized pending state.

The .gb battery filename fix and 496-file directory memory limit remain.
Rebuild: in jagoombacolor-2026 run make and python3 tools/embed_kernel.py;
in omega-de-kernel run make and python3 tests/check_build.py with devkitARM
configured. Package omega-de-kernel.gba as ezkernelnew.bin.

### Earlier menu-fix investigation

Hardware feedback: Red gameplay and in-game saving appeared stable in raw-dev2
at stock clock and when booting overclocked. Live clock switching caused a white
screen. The menu still crashed physically with raw-dev3 at both speeds despite
the PC-verified title-overflow fix. The user subsequently confirmed raw-dev4 fixed the menu crash and live clock switching.

Raw-dev4 removes the old full battery-save call on menu entry. Menu input polling
now runs the same incremental autosave used by gameplay, so pending writes keep
progressing while the GB CPU is paused. Adjacent dirty bytes are written in small
batches to keep menu input responsive. Remaining full flushes (for example on
menu exit/configuration updates) no longer mask interrupts across their scan;
the individual storage transactions remain protected. Explicit state operations
and larger bank-cache swaps still have their own outer interrupt masks.

A new test dirties all 32 KiB of active battery RAM immediately before opening
the menu, waits for autosave, and checks every byte against cartridge storage.
With RTC enabled, Red/Gold/Crystal/Prism passed with a maximum measured pause of
3,204 cycles. The old raw-dev3 binary failed the same 4,096-cycle regression
threshold, measuring 32,342,335 cycles. This exposes a missed test scenario; the user subsequently confirmed the menu worked on hardware.

The expanded version title overflowed `str[32]`, overwriting `mainmenuitems`
with the bytes of "GBA" (4,276,807). Raw-dev3 bounds menu text concatenation and
uses a shorter title. The old binary fails the new menu regression; the new
binary opens, responds to navigation, closes, and resumes gameplay repeatedly.
This is a PC-verified fix; the new build still needs physical testing.

Full menu tests pass with Red (Music Patch), Gold, Crystal, and Prism Beta
0.95-0254. Input-driven checks exercise autofire, palette selection, every
setting's value cycle, menu Save State / Load State with deliberate memory
corruption and byte-for-byte restoration, Manage SRAM, Sleep / Start+Select
wake, Restart, and Exit through the copied cartridge reset-code handoff.
Returning from Exit to the real Omega DE kernel is **not** emulated or verified.
These checks verify option handling, not every setting's long-term gameplay,
rendering, or timing effect. The scripts use temporary saves only.

The 51 synthetic mapper/save cases also pass repeated menu entry/exit, battery
round trips, and state checks. Nine 64/128 KiB cases additionally exercise the
full menu suite. Crystal and Prism are 2 MiB ROMs with 32 KiB save RAM; the
synthetic fixtures cover larger battery saves separately.

```sh
python3 tests/test_launch.py --full-menus
python3 tests/test_menus.py --rtc --dirty-menu /path/to/Red.gb /path/to/Gold.gbc /path/to/Crystal.gbc /path/to/Prism.gbc
```

Raw-dev2's autosave timing fix remains: the per-frame RAM scan allows interrupts,
and storage transfers mask them in chunks of at most 32 bytes. The earlier Red
PC timing check dropped from 82,061 cycles to 289 cycles. Large-bank cache swaps
and explicit menu/state operations still mask interrupts for their entire
operation and need separate timing work. Live clock switching remains unresolved.

Reproduce the longer PC check (uses temporary save copies; snapshots require
visual inspection, and scripted Start/A input does not cover normal gameplay):

```sh
python3 tests/test_launch.py --game /path/to/game.gb --save /path/to/game.esv --gameplay --screens /tmp/jagoomba-screens
```

The timing probe changes one emulated battery-RAM byte in the temporary run;
it is not a test of the game's own Save command. The 4096-cycle limit is a
regression threshold for this scenario, not a hardware timing guarantee.

- Battery data is stored as flat, uncompressed bytes starting at save offset 0.
  No compression/decompression library is linked into the GBA executable.
- Older header-wrapped **raw** Goomba records can be imported. Compressed records
  are ignored, starting with empty game RAM; no decompression is attempted.
  Ignored records remain untouched until the game changes RAM or a raw state is
  explicitly saved. A full scan of the active cache group then persists changes.
- Gameplay automatically scans 1 KiB per emulated frame and writes changed bytes
  with bounded readback/retry. A 32 KiB group takes at most 32 frames to scan
  under normal execution. This is not immediate write-through or a transactional
  game save. Allow at least a second after the game's save completes before
  powering off while testing. Overclock speed does not replace hardware checks.
- Larger games use a 32 KiB working cache. Changing RAM-bank groups flushes the
  outgoing group and loads the requested group. Raw storage supports 512 B,
  2 KiB, 8 KiB, 32 KiB, 64 KiB and 128 KiB battery RAM.
- R+Select saves a raw emulator state to SD; R+Start restores it from SD. The menu entries
  invoke the same operations. The state includes the entire battery image,
  including the banks outside the working cache. Size, game identity and
  integrity fields are validated before restoring it.
- The FRAM staging slot is committed header-last. Persistent per-game files
  use the checked temporary/backup workflow described above.

The kernel's 64 KiB emulator `.esv` file contains padding for smaller games.
Configuration occupies a small record at offset `0xffe0` in that padding. For
64/128 KiB games, configuration uses native RTS scratch instead and is not part
of the `.esv` SD backup. For exchanging smaller saves with another emulator,
use only the first cartridge-RAM-size bytes after the save has been normalized.

## Bank mapping and kernel integration

The implementation follows the local kernel's `SetRampage` sequence in
`source/Ezcard_OP.c` and its native RTS assembly. This is source-backed behavior,
not hardware timing verification. The configured Calibre manual library is
unavailable; the user directed this work to use the existing kernel source.

| Page selector | Use in this build |
| --- | --- |
| `0x00`, `0x10` | First and second 64 KiB windows of raw game RAM |
| `0x20` | Configuration fallback for large games, in native RTS scratch |
| `0x30` | Not used by Jagoomba |
| `0x40`–`0x70` | One raw save-state image, up to 256 KiB total |

Every operation restores page `0x00` before resuming emulation. The kernel also
uses these extra banks for native GBA RTS: they are **shared**, not permanently
reserved for Jagoomba. Native RTS or other software can overwrite the state.
The kernel backs up the battery `.esv`, not these Jagoomba state banks.
Raw-dev5 writes its own per-game SD files and reloads the FRAM staging slot from
those files; state persistence does not depend on the kernel retaining the banks.

The current kernel creates 64 KiB emulator saves by default. **128 KiB cartridge
RAM requires a pre-existing 128 KiB `.esv`**, otherwise the kernel cannot transfer
all the battery data. Inspect a ROM or create a new blank save without replacing
an existing file:

```sh
python3 tools/prepare_save.py '/path/to/game.gbc'
python3 tools/prepare_save.py '/path/to/game.gbc' --create '/path/to/game.esv'
```

The tool does not convert compressed saves. Kernel transfers of the larger files
still need physical testing with this build; no kernel changes were made.

## Build and test on this PC

```sh
export DEVKITPRO=/opt/devkitpro
export DEVKITARM="$DEVKITPRO/devkitARM"
export LIBGBA="$DEVKITPRO/libgba"
export PATH="$DEVKITPRO/tools/bin:$DEVKITARM/bin:$PATH"
make
python3 tests/test_launch.py
```

Outputs: `jagoombacolor.gba` and debug symbols in `jagoombacolor.elf`.
This PC already has mGBA, its development library, liblzo2 (used only to generate
a rejected compressed fixture on the PC), a C compiler and Python.

The automated suite runs the compiled GBA binary inside mGBA. A bank model
recognizes the kernel's unlock/select/commit writes and maintains eight separate
64 KiB windows. It does not simulate DE electrical behavior or overclock timing.

Coverage includes GB, dual-mode GBC and GBC-only headers; no-save ROMs;
ROM+RAM, MBC1, MBC2, MBC3, MBC3+RTC, MBC5 and MBC5+rumble save paths; all listed
RAM sizes; upper-bank reads/writes; automatic persistence **before** any menu or
state operation; an emulated restart; raw state restoration of battery and work
RAM; and ignoring compressed records. Host tests exercise maximum-size states,
wrong-game/size rejection, corruption, interrupted writes and bounds with ASan
and UBSan. This is save-path coverage, not exhaustive emulation certification:
RTC accuracy, rumble behavior, MBC6/MBC7/EEPROM, HuC and other special controllers
are not certified by this matrix.

Optional real-game launch smoke test, using temporary copies only:

```sh
python3 tests/test_launch.py --game '/path/to/game.gbc' --save '/path/to/game.esv'
```

For visual testing, a separate concatenated image can be opened in mGBA:

```sh
cat jagoombacolor.gba '/path/to/game.gbc' > /tmp/jagoomba-game-test.gba
mgba-qt /tmp/jagoomba-game-test.gba
```

This concatenated path differs from the plugin arguments used in the automated
suite. Keep commercial ROMs and personal saves outside the repository.

## Hardware testing package

`dist/SYSTEM/PLUG/gb.gba` and `gbc.gba` are identical copies of the current build.
Copy them to the corresponding paths on the microSD card when ready for a
hardware test. Existing `gb.bin`/`gbc.bin` plugins take precedence over `.gba`.
Keep backups of the previous plugins and saves. The earlier baseline on the
GBA drive has **not** been replaced by this development build.

Build repairs also cover the upstream Makefile's filename case, binary-object
naming and modern compiler compatibility. Some upstream warnings remain. The
old font-object manual renaming workaround is no longer needed.

## Upstream documentation

Jaga's Goomba Color fork

A fork of Goomba Color with the goal of fixing bugs and incompatibilities in the original.  Based on the 2019-05-04 source.

Some notable hacks and games that have had issues fixed:
- Donkey Kong Land: New Colors Mode, https://www.romhacking.net/hacks/6076/ (file select menu accessible)
- Faceball 2000 (menu accessible)
- Kirby's Dream Land DX Service Repair, https://www.romhacking.net/hacks/6224/ (level 2 palette issues fixed)
- Konami GB Collections 2 and 4 (boots)
- Metal Gear Solid: Ghost Babel (elevator crash fixed)
- Pokemon Crystal (graphical corruption fixed)
- Wario Land DX, https://www.romhacking.net/hacks/6683/ (boots)

To build:
- Install the latest DevkitPro GBA tools
- Navigate Msys2 to this directory
- make
- Rename font.lz77.o to font.o and fontpal.bin.o to fontpal.o
- make

To test, I build a ROM with the resulting jagoombacolor.gba and the game I'm testing using goombafront.exe, then run it in mGBA.  You can find goombafront.exe as part of the Goomba Color releases.  For helpful debug symbols, take jagoombacolor.elf, put it in the same directory as the built ROM, and rename it to (ROM name).elf.  (Thanks to Endrift for the tip.)
Also included is a simple .bat file that will use gdb to dump debug symbols to a text file.

Thanks to:
- Dwedit for the Goomba Color emulator, which you can find at https://www.dwedit.org/gba/goombacolor.php.  If you'd like to incorporate my changes into Goomba Color, you're more than welcome to.
- FluBBa for the Goomba emulator before that: http://goomba.webpersona.com/
- Minucce for help with ASM and pointing me in the right direction.
- Sterophonick for code tweaks and featuring Jagoomba in the excellent Simple kernel for the EZ-Flash Omega carts: https://gbatemp.net/threads/new-theme-for-ez-flash-omega.520665/
- EZ-Flash for releasing the source to their modified Goomba Color builds, which hopefully allows this to support the Omega Definitive Edition's rumble features
- Nuvie for the code that saves the desired Game Boy type per game.
- Radimerry for the MGS:Ghost Babel elevator fix, Faceball menu fix, and SMLDX SRAM fix.
- Therealteamplayer for the default-to-grayscale code for GB games if no SGB palette is found.
## Dev13: separate per-game settings and cartridge RAM

Settings use a checksummed, uncompressed 32-byte record in FRAM page 20 and
`/SYSTEM/jagooomba config/<ROM filename>.jcfg`. The kernel exports settings even
without a save state and preloads the matching file on launch. Missing settings
start with defaults; valid backups recover a damaged primary file. This includes
Custom borders On/Off under Other Settings, palette, gamma, SGB palette, VSync,
FPS, sleep, autofire/button swap, GB/GBC/GBA mode, automatic border, autoload,
double-speed and LCD-hack preferences. Startup now preserves saved palette,
VSync and LCD-hack choices.

Battery `.esv` files contain only cartridge RAM: 512 B, 2/8/32/64/128 KiB as
specified by the cartridge. No header, config record, compression or RTC footer.
Import a raw cartridge RAM dump using the ROM's matching `.esv` filename in
`/SYSTEM/SAVER/`. Extra padding is ignored on import; the next accepted kernel
backup writes the exact RAM length. A short file is zero-filled to that length.
No-RAM games still support separate settings and state files. Old Goomba
containers are unsupported; bytes are not inspected for legacy magic.

GB/GBC launch enables access to the same cartridge hardware RTC used by the
kernel. Jagoomba keeps its existing GPIO clock reader; this does not implement
full physical MBC3 clock write/halt semantics or RTC-footer interchange.

Three minimalist generated Gold/Silver/Prism borders are in assets/sgb-borders
and installed under `/SYSTEM/sgb borders/`. No widescreen changes.

PC validation covers settings export/reload with cleared FRAM, separate games,
all supported RAM lengths, raw import, corrupt-primary recovery, FAT16/FAT32/
exFAT, menu options, states, and embedded-kernel memory bounds. Dev13 requires
physical testing, including RTC progression and overclock behavior; dev9 remains
the confirmed hardware save point. Hardware register semantics have not been
independently checked against vendor docs (the configured Calibre library is
unavailable).

## Dev14: extras directory

Active folders now live inside `/SYSTEM/GOOMBA COLOR EXTRAS/`: `Goomba Color Save States`, `SGB Borders`, and `Goomba Color Config`. Existing card contents were moved without changing their bytes. Flash the matching dev14 kernel before using these paths. Battery saves remain in `/SYSTEM/SAVER/`.
