Alectardy98's fork of Jaga's Goomba Color fork

A fork of JaGoomba Color with the goal of allowing proper saving and loading while running a GBA with a crystal oscillator overclock mod. This version is for GB and GBC games on the EZ FLASH OMEGA DEFINITIVE EDITION. No support is planned for the other EZ Flash products.

WHAT IS THIS...

While working on the original fork, the main issue I was trying to fix was saving while overclocked. Removing save compression helped, but it also left very little room for save states. You still had to open the Jagoomba menu to get your game save into SRAM, and bank switching was something I had not implemented yet.

I have now started again from a fresh upstream Jagoomba Color checkout and worked through those problems with Codex. The current build is 2026 raw-dev14. I have saved this version in `xxxDONT_TOUCHxxx/8. Codex Working Perfect/` before making any more changes.

WHAT HAS BEEN ADDED...

Save games and save states are now RAW and uncompressed. Normal in-game saves are automatically copied into the cartridge's FRAM while playing, so you no longer have to open the Jagoomba menu to get your save into the cartridge. The kernel still handles moving that data from FRAM to the SD card through its normal backup process.

Bank switching is now implemented. Battery saves can use up to 128 KiB, and save states have their own separate banks. This gives larger GB and GBC saves room without trying to squeeze the game save and a compressed state into one 64 KiB bank.

Save states now survive a power cycle with the matching modified kernel. Your normal game save is still a separate .esv file. The state goes into FRAM when you select Save State, then the kernel writes it to the SD card when you accept the usual backup prompt after turning the GBA back on. If automatic backup is enabled, it does this automatically.

The state files are stored here:

`/SYSTEM/GOOMBA COLOR EXTRAS/Goomba Color Save States/<ROM filename>.jst`

For example, `Pokemon Crystal.gbc` gets `Pokemon Crystal.gbc.jst`. All .gb and .gbc files get this handling, including hacks and homebrew. The kernel uses the filename, not a game ID, to choose the state file. There is one current state per game, with the previous file kept as a .bak. These are Jagoomba states and are not interchangeable with mGBA states.

When you launch the game again, the kernel loads the normal save and the state into separate FRAM banks. It does not automatically rewind your game. You still choose Load State in the Jagoomba menu when you want to use it. Renaming a ROM changes which state filename it uses, and two ROMs with the same filename in different folders will share that state file.

Rumble is also enabled for games with native MBC5 rumble support, such as Pokemon Pinball. This does not add rumble to games that never had it.

We fixed the menu crashes, removed the old full save flush when opening the menu, and fixed the missing dot in .gb battery-save filenames. The kernel's state transfer code now runs from internal RAM, like its existing save routines. That was the last change before the power-cycle state backup started working in my testing.

CUSTOM BORDERS...

Custom Super Game Boy borders are now supported. Put a .sgb file in `/SYSTEM/GOOMBA COLOR EXTRAS/SGB Borders/` and give it the same name as the game, replacing .gb or .gbc with .sgb. For example, `Pokemon Gold.gbc` uses `Pokemon Gold.sgb`. A matching custom border overrides the game's own border. If there is no valid file, the game behaves normally.

This needs the matching modified kernel because it loads the border from the SD card before starting Jagoomba. The border stays in place when opening the menu, restarting, or loading a state. You can convert a PNG using Marc Robledo's SGB Border Converter; simply renaming a PNG will not work. Details and links are in [CUSTOM-BORDERS.md](CUSTOM-BORDERS.md).

In raw-dev14, I have added a Custom borders on/off setting in Other Settings, and per-game settings are saved separately in `/SYSTEM/GOOMBA COLOR EXTRAS/Goomba Color Config/`. The kernel loads those settings back into FRAM when the game starts. Battery saves now use the actual cartridge RAM size, with no settings or clock data mixed into them. A raw cart RAM dump can be used by giving it the matching `.esv` filename in `/SYSTEM/SAVER/`. The clock comes from the Omega DE hardware RTC, using the time set in the kernel.

HOW IS IT WORKING...

So far things are looking good on my hardware. Saving, the menu, save states, rumble, and switching the overclock while playing have all worked during testing. We have also run PC tests for different save sizes, larger games, menu options, and state backup and loading. This does not mean every game or every overclock speed has been tested.

GOOMBA COLOR EXTRAS FOLDER...

I have put the extra Goomba Color files together inside `SYSTEM/GOOMBA COLOR EXTRAS/`. Here is an example using `Pokemon Crystal.gbc`:

```text
SYSTEM/
├── GOOMBA COLOR EXTRAS/
│   ├── Goomba Color Save States/
│   │   ├── Pokemon Crystal.gbc.jst
│   │   └── Pokemon Crystal.gbc.jst.bak
│   ├── SGB Borders/
│   │   └── Pokemon Crystal.sgb
│   └── Goomba Color Config/
│       └── Pokemon Crystal.gbc.jcfg
└── SAVER/
    └── Pokemon Crystal.esv
```

`Goomba Color Save States` holds the save states. The `.jst` file is the current state, and `.jst.bak` is the previous backup when one exists. `SGB Borders` holds the custom `.sgb` borders. `Goomba Color Config` holds the per-game settings, including whether custom borders are enabled. Settings can also have a `.jcfg.bak` backup.

State and config filenames keep the full game filename, including `.gb` or `.gbc`, before adding `.jst` or `.jcfg`. Border filenames replace the game's extension with `.sgb`. The kernel creates the state and config files as you use those features, so you do not need to make empty files yourself.

The normal battery save stays in `SYSTEM/SAVER/` as a raw `.esv` file. It is separate from the save state and settings. Use the folder names shown above with the matching raw-dev14 kernel; moving the folders alone will not update an older kernel's paths.

INSTALLING THIS...

You need the matching [modified Omega DE kernel](https://github.com/Alectardy98/omega-de-kernel) for persistent state files. Jagoomba is embedded in that kernel, and matching gb.gba and gbc.gba plugins are included here under `dist/SYSTEM/PLUG/`. The kernel update is in that repository at `dist/ezkernelnew.bin`.

Flash the kernel update; just copying ezkernelnew.bin onto the card does not update the running kernel. If you use the plugins, copy them into `/SYSTEM/PLUG/` as well. After saving a state and turning the GBA back on, let the kernel finish its backup before removing the SD card.

Old compressed saves are not supported. The earlier development builds' ID-named state files are not imported either. I would start with fresh saves for this version, and keep a backup of anything you want to preserve. Native GBA real-time saves use some of the same banks, so the kernel backs up a pending Jagoomba state before launching another game. The modified kernel also has a 496-file limit per folder to keep its memory use within bounds.

BUILDING THIS...

With the devkitPro GBA tools installed and DEVKITARM configured, run `make` to build `jagoombacolor.gba`. The old manual font-object renaming step is no longer needed.

To embed that build in the kernel, keep the kernel checkout beside this one as `omega-de-kernel`, run `python3 tools/embed_kernel.py`, then run `make` in the kernel folder. The resulting `omega-de-kernel.gba` is packaged as `ezkernelnew.bin`.

More detailed development notes are in [JAGOOMBA-2026.md](JAGOOMBA-2026.md).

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
