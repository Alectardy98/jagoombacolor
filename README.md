# Alectardy98's Goomba Color fork

Hello all!

WHAT IS THIS...

This is my fork of Jaga's Goomba Color for **GB and GBC games on the EZ FLASH OMEGA DEFINITIVE EDITION**. No support is planned for other EZ Flash products.

I started working on this because I wanted saving to work properly on my crystal oscillator overclocked GBA. Removing save compression helped with the earlier build, but it left very little space for states, and you still had to open the Goomba menu to flush your game save.

I have since started again from a fresh upstream checkout and worked through those problems with Codex. The current emulator is **2026 raw-dev14**, with raw battery saves, automatic copying to FRAM, bank switching, persistent save states, rumble, custom borders, and per-game settings. The matching modified kernel handles the SD card side of those features.

BACK UP YOUR OLD SAVES FIRST...

**Before trying this, copy your old saves somewhere safe on your computer. I would back up your entire SD card first. Use this at your own risk.**

Keep your original battery saves, save states, and settings, even if a conversion appears to work. A backup on the same SD card is not the only copy you should have. Things have been working well on my hardware, but that is not a guarantee for every game, cartridge revision, or overclock speed.

GETTING THE BUILD...

The [Releases page for this Goomba fork](https://github.com/Alectardy98/jagoombacolor/releases) is for the matching **`gb.gba` and `gbc.gba` plugins**. Those are emulator files; your actual games still end in `.gb` or `.gbc`.

The **kernel update and SD folder template are on the [kernel fork's Releases page](https://github.com/Alectardy98/omega-de-kernel/releases)**, together with its matching plugins. Use the matching kernel for the saving, state, config, and border integration described here. It also has this Goomba build embedded, so replacing plugins alone is not how you update its embedded emulator.

Back up first, merge the release template with your card without overwriting saves you want to keep, and flash the kernel update. Copy the plugins into `/SYSTEM/PLUG/` if you use them. Simply copying `ezkernelnew.bin` onto the card does not flash it.

NORMAL GAME SAVES...

Battery saves are now **raw `.sav` files**, sized to the actual cartridge RAM. No compression, settings, save-state header, or RTC data is mixed into the battery bytes. A raw RAM dump from a matching real cartridge can be used directly, with the right filename. Dumps with an extra header or RTC footer are not the exact raw format described here.

For example, `Pokemon Crystal.gbc` uses `Pokemon Crystal.sav` in the selected user's save folder. You still use the game's normal Save option. Goomba copies the changes into the cart's FRAM while playing, so you do not have to open the L+R menu just to get the save into FRAM.

FRAM and the SD card are two separate steps. When you turn the GBA back on, the matching kernel moves pending data to the SD card through the normal backup prompt, or automatically if automatic backup is enabled. Let that finish before removing the card. Automatic copying to FRAM does not mean the game is writing to the SD card while you play.

Bank switching is implemented, with battery storage up to 128 KiB and separate banks for states and settings. Larger saves no longer have to share one 64 KiB bank with a compressed state.

OLD COMPRESSED GOOMBA SAVES...

The matching kernel can attempt to convert a legacy Goomba battery save when it finds a same-named `.esv` and no `.sav` in the selected user's save folder. **A converts it; B starts fresh.** If a `.sav` already exists, that is what gets loaded.

The converter checks the container, ROM checksum, and battery size. It extracts the battery data, including the legacy live-save area where appropriate, writes and verifies the raw file, then loads it on that same launch. The original `.esv` stays untouched.

This is not a universal `.esv` importer. Damaged files, unsupported layouts, different ROM versions, and data that the old emulator never preserved can fail conversion. Legacy emulator save states are not converted. Back up your original before trying this and check your in-game progress before trusting the new file. The running Goomba emulator still only uses raw saves; legacy conversion happens in the kernel before launch.

SAVE STATES THAT STAY AFTER POWER OFF...

Save State writes an uncompressed state into its own FRAM banks. The kernel exports it to a separate `.jst` file during the next backup. There is one current state per game and user, with the previous file kept as `.jst.bak` when available.

For User 1, `Pokemon Crystal.gbc` uses:

`/SYSTEM/GOOMBA COLOR EXTRAS/Goomba Color Save States/Pokemon Crystal.gbc.jst`

The state keeps the full ROM filename, including `.gb` or `.gbc`. This handling applies to GB/GBC files, including hacks and homebrew, rather than a list of game IDs. These are **Goomba states, not mGBA states**, and they are not interchangeable.

On launch, the kernel loads the battery save and state into separate banks. Normally you choose Load State from the Goomba menu. If you enable Autoload state in Other Settings, Goomba attempts to restore it automatically. Loading a state can also restore older in-game save data, so keep a separate battery-save backup if you are experimenting.

THREE SAVE USERS...

The matching kernel lets you choose User 1, 2, or 3 before launching a game. It defaults to User 1 and remembers the last selection until changed. Each user gets separate battery saves and states. Goomba settings and custom borders are shared between users.

| User | Battery saves | Goomba states |
| --- | --- | --- |
| 1 | `/SYSTEM/SAVER/` | `/SYSTEM/GOOMBA COLOR EXTRAS/Goomba Color Save States/` |
| 2 | `/SYSTEM/SAVER2/` | `/SYSTEM/SAVER2/Goomba Color Save States/` |
| 3 | `/SYSTEM/SAVER3/` | `/SYSTEM/SAVER3/Goomba Color Save States/` |

CUSTOM SUPER GAME BOY BORDER OVERRIDES...

Put custom borders in:

`/SYSTEM/GOOMBA COLOR EXTRAS/SGB Borders/`

Give the border the game's name, replacing `.gb` or `.gbc` with `.sgb`:

```text
Pokemon Gold.gbc                     → Pokemon Gold.sgb
Pokemon Blue (Music Patch).gb        → Pokemon Blue (Music Patch).sgb
The Legend of Zelda - Link's Awakening.gb
                                    → The Legend of Zelda - Link's Awakening.sgb
```

A valid matching file **overrides the game's own SGB border**. It also adds a border to games that did not have one. If no valid file is present, Goomba uses its normal behavior. A generic border works too, but it needs to be named for each game; there is no special default-border filename.

The supported format is the **10,112-byte raw `.sgb` format** used by the SGB conversion tools:

| Part | Size |
| --- | --- |
| SNES 4bpp tile graphics | 8,192 bytes |
| 32×28 tilemap | 1,792 bytes |
| Palette data | 128 bytes |

Those parts are stored in that order, with no extra header. **Renaming a PNG or JPEG to `.sgb` does not convert it.** Use a tool such as [Marc Robledo's Super Game Boy Border Converter](https://www.marcrobledo.com/super-game-boy-border-converter/) to turn a 256×224 PNG into the actual border file. The artwork must fit the tile and palette limits. Goomba shows a centered 240×160 crop on the GBA, so keep important decoration close to the game window.

The kernel reads the border from the SD card before launching Goomba. A matching override stays in place through menu use, restart, and state loading. **Other Settings → Custom borders** turns it on or off for that game. The setting is remembered. Games with the same basename share a border, even if one is `.gb` and the other is `.gbc`.

More format and artwork details are in [CUSTOM-BORDERS.md](CUSTOM-BORDERS.md). Horizontal widescreen stretching has not been added.

SETTINGS, RTC, RUMBLE, AND THE MENU...

Per-game settings live in `/SYSTEM/GOOMBA COLOR EXTRAS/Goomba Color Config/`. For example, `Pokemon Crystal.gbc.jcfg`. The kernel loads them into FRAM before the game starts and saves pending changes back through the backup process. Previous configs can have a `.jcfg.bak` copy.

This includes display palette/gamma, Game Boy type, button swapping, VSync, FPS display, sleep, autoload-state behavior, and the custom-border toggle. Settings stay separate from your raw battery save.

RTC games read the Omega DE hardware clock, using the time set in the kernel. Native MBC5 rumble is enabled for games such as Pokemon Pinball; this does not add rumble to games that never supported it.

L+R opens the Goomba menu. The old full save flush on menu entry was removed, and the menu crashes seen during development were fixed. Saving in-game does not depend on opening this menu anymore.

GOOMBA'S PART OF THE SD CARD...

This example shows the Goomba-related folders from the current setup. The full template is included with the kernel release. Missing state/config files and user state folders are created as needed; you do not need to make empty files yourself.

```text
SD CARD/
├── 3. GBC/
│   └── Pokemon Crystal.gbc
└── SYSTEM/
    ├── PLUG/
    │   ├── gb.gba
    │   └── gbc.gba
    ├── GOOMBA COLOR EXTRAS/
    │   ├── Goomba Color Save States/
    │   │   ├── Pokemon Crystal.gbc.jst
    │   │   └── Pokemon Crystal.gbc.jst.bak
    │   ├── SGB Borders/
    │   │   └── Pokemon Crystal.sgb
    │   └── Goomba Color Config/
    │       └── Pokemon Crystal.gbc.jcfg
    ├── SAVER/
    │   └── Pokemon Crystal.sav
    ├── SAVER2/
    │   ├── Pokemon Crystal.sav
    │   └── Goomba Color Save States/
    │       └── Pokemon Crystal.gbc.jst
    └── SAVER3/
        └── Goomba Color Save States/
```

Same-named ROMs in different folders share the matching save within one user. Renaming a game changes the files it looks for, so rename the related save, state, config, and border if you want to keep using them. Use the matching kernel's paths; moving folders alone does not update an older kernel.

HOW IS IT WORKING...

Saving, menus, persistent states, rumble, and switching the overclock while playing have worked in my testing. We have also checked different battery sizes, larger games, menus, borders, state backup/loading, and legacy conversion on PC. That does not mean every game or every overclock is tested. This software does not perform the oscillator mod for you, and unstable hardware can still cause problems.

Please keep backups of anything you care about and use this at your own risk.

BUILDING THIS...

Install the devkitPro GBA tools, configure `DEVKITPRO` and `DEVKITARM`, and run `make`. That builds `jagoombacolor.gba`; the same emulator image is packaged as `gb.gba` and `gbc.gba`. The old manual font-object renaming step is no longer needed.

To update the embedded emulator in your matching kernel checkout, run `python3 tools/embed_kernel.py --kernel /path/to/omega-de-kernel` after building Goomba, then rebuild the kernel there. Development notes are in [JAGOOMBA-2026.md](JAGOOMBA-2026.md).

Hope everyone likes it!

THE FOLLOWING GAME FIXES AND CREDITS ARE FROM JAGOOMBA COLOR:

Some notable hacks and games that have had issues fixed:
- Donkey Kong Land: New Colors Mode, https://www.romhacking.net/hacks/6076/ (file select menu accessible)
- Faceball 2000 (menu accessible)
- Kirby's Dream Land DX Service Repair, https://www.romhacking.net/hacks/6224/ (level 2 palette issues fixed)
- Konami GB Collections 2 and 4 (boots)
- Metal Gear Solid: Ghost Babel (elevator crash fixed)
- Pokemon Crystal (graphical corruption fixed)
- Wario Land DX, https://www.romhacking.net/hacks/6683/ (boots)

Thanks to:
- Dwedit for the Goomba Color emulator, which you can find at https://www.dwedit.org/gba/goombacolor.php.  If you'd like to incorporate my changes into Goomba Color, you're more than welcome to.
- FluBBa for the Goomba emulator before that: http://goomba.webpersona.com/
- Minucce for help with ASM and pointing me in the right direction.
- Sterophonick for code tweaks and featuring Jagoomba in the excellent Simple kernel for the EZ-Flash Omega carts: https://gbatemp.net/threads/new-theme-for-ez-flash-omega.520665/
- EZ-Flash for releasing the source to their modified Goomba Color builds, which hopefully allows this to support the Omega Definitive Edition's rumble features
- Nuvie for the code that saves the desired Game Boy type per game.
- Radimerry for the MGS:Ghost Babel elevator fix, Faceball menu fix, and SMLDX SRAM fix.
- Therealteamplayer for the default-to-grayscale code for GB games if no SGB palette is found.
