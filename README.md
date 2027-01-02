<p align="center">
  <a href="https://skywalker541.github.io/ChaOS/"><img src="res/readme/banner.png" alt="ChaOS: custom firmware for the TrimUI Brick" width="100%"></a>
</p>

<p align="center">
  <a href="https://github.com/SkyWalker541/ChaOS/releases/latest"><img alt="Latest release" src="https://img.shields.io/github/v/release/SkyWalker541/ChaOS?style=for-the-badge&label=release&color=ff7a2f&labelColor=23202b"></a>
  <a href="LICENSE"><img alt="License: GPL-3.0-or-later" src="https://img.shields.io/badge/license-GPL--3.0--or--later-39c5d6?style=for-the-badge&labelColor=23202b"></a>
  <img alt="For the TrimUI Brick and Brick Pro" src="https://img.shields.io/badge/for-TrimUI%20Brick%20%26%20Brick%20Pro-f4ead5?style=for-the-badge&labelColor=23202b">
</p>

<p align="center">
  <a href="https://skywalker541.github.io/ChaOS/"><img src="res/readme/button-website.png" alt="Visit the website" height="54"></a>
  &nbsp;
  <a href="https://github.com/SkyWalker541/ChaOS-Installer/releases/latest"><img src="res/readme/button-installer.png" alt="Download ChaOS Installer" height="54"></a>
</p>

<br>

> [!IMPORTANT]
> **The Brick Pro is now supported**, in Public Release from 2.8.11: both sticks, the PlayStation's ANALOG button, and one card that works in a Brick or a Brick Pro. [See what's on the Pro](https://skywalker541.github.io/ChaOS/#brickpro).

> [!TIP]
> **Pre-Release has the newest updates first**, and installs on the **Brick, Brick Hammer and Brick Pro**, as Public Release does. Once tested, Pre-Release's changes come to Public Release. Feel free to try it out: choose it in About ChaOS > Update Channels, or in ChaOS Installer.

## Overview

ChaOS is custom firmware for the **TrimUI Brick**, **Brick Hammer** and **Brick Pro**. It runs from the SD card and changes nothing on the device itself. It is built on [TortOS](https://github.com/ericreinsmidt/TortOS) by Eric Reinsmidt, and adds:

| Feature | What it does |
|---|---|
| **[Shaders and overlays](https://skywalker541.github.io/ChaOS/#shaders)** | CRT, LCD and PT SkyWalker541 looks you can tune, frames around the picture, every setting explained in the menu, overscan cropping, and a [speed check](https://skywalker541.github.io/ChaOS/#speed) that says whether a game keeps full speed |
| **[Cheats](https://skywalker541.github.io/ChaOS/#cheats)** | Game Genie, Action Replay and GameShark codes from libretro's cheat database, switched on and off in the in-game menu |
| **[Ports](https://skywalker541.github.io/ChaOS/#ports)** | PortMaster's own app on the Brick, whole catalog, in ChaOS's colors, with runtimes, libraries and the GPU set up for you, saves that sync, and Xbox or Nintendo button layouts |
| **[Performance](https://skywalker541.github.io/ChaOS/#performance)** | How fast the CPU runs, per console, per game and for ports: Auto, Powersave, Balanced, Performance or Max |
| **[Music and audiobooks](https://skywalker541.github.io/ChaOS/#muse)** | Muse for music (SELECT) and Lore for audiobooks (START), from anywhere, picking up where you left off even after turning off; read-along books with the words on screen; Bluetooth and USB-C headphones |
| **[PICO-8](https://skywalker541.github.io/ChaOS/#pico8)** | Your own copy of PICO-8, with Splore for the carts people share |
| **[Game Boy or Color, sorted](https://skywalker541.github.io/ChaOS/#gbsort)** | Indie games named `.gb` that are really Game Boy Color play in color, and ChaOS offers to move them to the right folder with their saves, play time and covers; Neo Geo Pocket games too |
| **[RomM and Syncthing](https://skywalker541.github.io/ChaOS/#sync)** | In ROM Management: games, saves, save states and BIOS from your own RomM server, and saves, save states, games and BIOS kept the same on all your devices |
| **[Get Homebrew](https://skywalker541.github.io/ChaOS/#homebrew)** | New games from itch.io for ten consoles in one list you can filter, sort and search, with a page for each game, update checks, and free games and ones you bought onto their shelves with their covers |
| **[Multi-disc games, combined](https://skywalker541.github.io/ChaOS/#multidisc)** | Discs copied in loose are found and made one game, with Disc in its menu |
| **[A look of its own](https://skywalker541.github.io/ChaOS/#shelves)** | Pixel Names, Pixel Cards, Pixel Burst and Physical Media themes, Game List View (cards, a list, or a list beside the game's art), letter scrubbing, menu colors, shelves in your order (release date, A to Z, by maker or your own) and the other d-pad direction to change shelf |
| **[Rewind, mapping, screenshots](https://skywalker541.github.io/ChaOS/#playing)** | Hold F1 to rewind, F2 for fast forward, MENU+R1 and MENU+L1 to save and load a state (with Undo in the in-game menu), MENU+SELECT to save and quit, alongside TortOS's instant start, resume, turbo and RetroAchievements |
| **[PlayStation](https://skywalker541.github.io/ChaOS/#playstation)** | On PCSX-ReARMed, with achievements, and a Disc page for games on more than one disc |
| **[Dreamcast](https://skywalker541.github.io/ChaOS/#dreamcast)** | On Deadcast by tyrannotorus, with your own BIOS and ChaOS's in-game menu; **Convert Discs to CHD** makes PlayStation and Dreamcast games smaller |
| **[Brick Pro](https://skywalker541.github.io/ChaOS/#brickpro)** | Both sticks, the left one through every menu; Left Stick as D-Pad per console; the PlayStation's ANALOG button; each stick's dead zone, full push and response; lights round the sticks; Button Test and Screen Test |
| **[Glass](https://skywalker541.github.io/ChaOS/#glass)** | A second look for the whole system: see-through menus in five plastics, over what is behind them |
| **[Lights](https://skywalker541.github.io/ChaOS/#lights)** | The top bar, F1, F2, the shoulders and the Brick Pro's sticks: twelve styles, or each light your own way, with low battery, charging and achievements shown |
| **[Transfer and Wire](https://skywalker541.github.io/ChaOS/#transfer)** | Add games and covers from any browser, over Wi-Fi or the USB cable |
| **[Updates](https://skywalker541.github.io/ChaOS/#updates)** | Over Wi-Fi, keeping your games, saves and settings. Choose Public Release or Pre-Release in About ChaOS > Update Channels. Pre-Release has the newest updates first; once tested, they come to Public Release |

## New in 2.9.6

- **The slider switch is mute again.** If yours is down after the update, there is no sound until you move it up. Muse and Lore over a paused game are on **MENU + F1**.
- **Glass**, in Appearance: a second look for the whole system, see-through as the clear handhelds were, in five plastics. Off until you choose one. Muse and Lore have a switch of their own for it, and so does an open ebook.
- **Lights**, in Appearance, for every Brick: twelve styles, or each light your own way, with colors that can follow the console you play, and alerts for the battery and achievements. Off until you turn them on.
- **More shaders**: Soft CRT, Bright CRT, Smooth and Sharp Pixels for the TV consoles; LCD Grid, Dot, Sharp Pixels and Reflective LCD for the handhelds; Scanlines for Dreamcast. The shaders you had look the same and run faster.
- **Seven overlays by Electrical_Ride7461** for Game Boy, Color and Advance, each with the look it was made for.
- **Brick Pro**: each stick's dead zone, full push and response, shown live, and lights round the sticks.
- **Button Test** on a picture of your Brick, and **Screen Test** made over, with ten tests for its screen.
- **Muse and Lore**: six Colors, songs from A to Z, and the letter you are at in long lists.
- **The volume goes lower for everyone**, so Whisper Mode's row is gone. Every shelf has a color of its own. **Show Game Count** can be turned off. Take Screenshot keeps the shader and overlay.
- **Headphones**: **Top USB-C Port**, in System Settings, lets the top port take an adapter too. **Volume Fix**, R1 on a headset in Bluetooth, is for one that ignores the volume.
- **Fixed**: a button could stay held after you let go of it; Power in a Dreamcast game didn't turn the Brick off; some ports showed a mostly black screen; a headphone adapter lit the charging light; Calibrate Sticks moved on by itself; START reached the game while MENU was held, which could pause it; a cover in Muse could stay blank. B in Now Playing goes back to the list you were in.

## New in 2.9.4

- **Dreamcast**, on its own shelf, through [Deadcast](https://github.com/tyrannotorus/emulator-dreamcast-deadcast) by tyrannotorus, with your own BIOS. **Convert Discs to CHD**, in ROM Management, makes PlayStation and Dreamcast games smaller.
- **The slider switch opens Muse or Lore over a paused game**: down for the music, up for the game. Mute is now Volume Up and Volume Down pressed together, anywhere.
- **Muse and Lore**: ebooks with autoread, Dark Mode, Tidy names from your music's tags, and lists that jump with L1 and R1, and by letter with L2 and R2.
- **Ports**: Button Mapping in a port's X menu, and Fix Double Buttons where one press does two things.
- **Volume, brightness, mute and screenshots** show over ports, PICO-8 and Dreamcast.
- **Aspect Shape**: NES and SNES in a TV's shape or square pixels. More menu colors, and a gradient border.
- **PICO-8**'s own menu is on START and SELECT, so MENU + X takes a screenshot there too.
- **Fixed**: headphones that wouldn't pair on some cards; a USB-C headset's microphone heard in its own earphones; choosing a cover could freeze ChaOS; and more in the release's notes.

## New in 2.9.3

- **A whole-system update**: 2.9.3 changes the card's boot files too, so **Update** in MENU > Updates downloads the whole system over Wi-Fi and installs it at the restart. Your games, saves and settings stay. A card from before 2.8.5 updates with [ChaOS Installer](https://github.com/SkyWalker541/ChaOS-Installer/releases/latest).
- **Muse and Lore** look and work like an iPod Classic: Cover Flow, playlists, songs grouped by their tags, a Sleep Timer, and **Change Artwork** on X for albums, songs and books.
- **Ports**: about 150 libraries ports count on are in the system now, so many that wouldn't start do. Older ports start and keep their saves, and small windows fill the screen. **32-bit ports are experimental**: they show in PortMaster, but some will be slow or won't run.
- **RomM**: covers show, big collections list every console, **Remote Install** sends a game to the Brick from RomM's page (RomM 5.4 or later), and Sync does only what there is to do.
- **PT** draws at Aspect and Stretch too, and quicker than before.
- **Names in every language**: Japanese, Chinese, Korean, Ukrainian, Greek, Arabic, Hebrew, Thai and more, on shelves, in Muse and Lore and everywhere else.
- **Screenshots anywhere**: MENU + X in menus, Muse, Lore and ports too, sorted into folders.
- **Physical Media** has new cartridges and discs.
- **Fixed**: coins at different loudness and flattened crescendos on the speaker and headphones; the menu could take a long time to open; Box Art gave up on a failed download; after a resume, a PlayStation game could take its memory card for a new one; an old resume could load over a newer save; a multi-disc game made one game in ROM Management lost its save states (they come back); some Game Boy Advance achievements never came; a save the card refused could replace the good one; audiobooks showed the wrong names for some authors and chapters.

## New in 2.9.0

- **Pre-Release users: you can come back to Public Release now.** 2.9.0 has everything Pre-Release had, and is newer than every Pre-Release so far. Set About ChaOS > Update Channels to **Public Release**, then update.
- **A whole-system update**: 2.9.0 changes the card's boot files too, so **Update** in MENU > Updates downloads the whole system over Wi-Fi and installs it at the restart. Your games, saves and settings stay. A card from before 2.8.5 updates with [ChaOS Installer](https://github.com/SkyWalker541/ChaOS-Installer/releases/latest).
- **Brick Pro**: the speaker's hiss and squelch are gone from menus, PortMaster, a port loading and pauses. Its amplifier is on only while there's sound, and never switches between notes, sentences or a game's sounds. Less board noise under quiet sound too, on the speaker and wired headphones, at the same loudness.
- **A safety net**: if the device fails to start twice in a row, it starts with the previous system kernel.
- **Pixel Burst**'s text is in Galmuri11: every letter and number reads right, with Japanese, Chinese and Korean, Greek, Cyrillic and Vietnamese.
- **Fixed**: a system file that didn't load right at start could be started anyway; a Bluetooth headset's address no longer appears in the launcher's log lines.

## New in 2.8.13

- **Physical Media**, a new UI Theme: each console's cartridge or disc, recreated by SkyWalker541, with no names under them.
- **Muse** is a cleaner first-generation iPod in Fancy Pants.
- **RetroAchievements** shows the game you're playing on your profile.
- **Brick Pro**: PortMaster, ports and PICO-8 no longer squelch from the speaker while they're quiet.
- **Fixed**: a multi-disc game's **Disc** row was gone from the second game after turning on, until a restart; a Wi-Fi password with a quote and a # in it could stop Wi-Fi coming back after a restart, and a network joined with a 64-digit key was forgotten; a Wi-Fi password too short or too long now says so, and networks ChaOS can't join (Enterprise, WEP) say so too.

## New in 2.8.12

- **PICO-8 on the Brick Pro**: **Left Stick as D-Pad** in the PICO-8 shelf's MENU lets the left stick move PICO-8's d-pad. Off to start, as each console's is.
- **Recently Played** has a new clock in Fancy Pants.
- **Fixed**: in List view, a shelf's MENU no longer leaves its highlight stuck between Games and Core.

## New in 2.8.11

- **The Brick Pro, in Public Release**: both sticks, with the left one moving through every menu; **Left Stick as D-Pad** for each console, off to start, as each console had it; an **ANALOG Button** row in a PlayStation game's menu; **Calibrate Sticks** and **Button Test** in System Settings. The same card works in a Brick or a Brick Pro.
- **Made for the Pro**: the boot animation shows whole, with no lines before it; the sticks and L1 and L2 are the right way round; no hiss or squelch while nothing plays, and a paused game stays quiet; the clock is kept on the card when the Pro's own loses it. PlayStation games with crt-lottes-fast no longer flash.
- **Bluetooth headphones**: ports and PICO-8 move to the speaker when the headset drops and back when it returns, and a headset already on at start plays without a tap.
- **RomM**: saves pair with your other devices' through the same save slot RomM's own apps use; an address typed without https:// finds the server; large libraries sync.
- **Shaders**: PT draws only at Integer, so at Aspect or Stretch a Game Boy console uses lcd3x, says so on the Style row and in a notice, and goes back to PT at Integer. A grid overlay that blocks the shader says why.
- **Fixed**: the Wi-Fi list emptying after Wi-Fi is switched on; the Wi-Fi and Bluetooth cursors stay on the network or device they were on; a PlayStation game's controller no longer carries into the next console's; Updates says when a charger isn't charging the battery.

## New in 2.8.10

- **Overlays** that sit off centre now fit, and overlays can lay an LCD grid or a colour over the game: STN, PixelPop, LCD Grid and DMG Grid designs, Game Boy Advance "Special E." frames and a PICO-8 overlay are included. A grid overlay and a shader never go together, and the rows say so.
- **RomM Sync Saves** keeps a copy of anything it replaces, never writes an older save over a newer one, and takes the newest of a game's slots.
- **Battery**: plugged in, Auto Off waits and updates go ahead even when the battery isn't charging; ports and PICO-8 get the low battery warning and a clean power off, as games do.

## New in 2.8.5

Everything since 2.7.7, now built on TortOS 2.3.0. Over Wi-Fi, MENU > Updates downloads the whole system and installs it, keeping your games, saves and settings; ChaOS Installer works too.

- **Ebooks** in Lore: EPUBs in a `Books` folder, with four fonts, five color
  schemes, chapters, and autoread, which scrolls the page at your speed.
- **Lore**, an audiobook player of its own: START opens it as SELECT opens Muse, and the other button switches between them. Books are named by author and title, covers show whole, and **read-along books** (an EPUB 3 with its narration) show their words with X.
- **Back where you left off**: SELECT opens the last song and START the last book, paused there, even after turning off.
- **Save states from the game**: MENU+R1 saves to the current slot, MENU+L1 loads it, MENU+Left/Right picks the slot, and **Undo Load** and **Undo Save** take them back.
- **Home**: F1 or F2 on its own goes back to the shelves from any menu.
- **PortMaster's own app** on the Ports shelf, with its whole catalog (ChaOS's own PortMaster screens are retired); ports get the GPU, **Controls Layout**, saves in `Saves/Ports` so they sync, and Bluetooth headphones.
- **Performance** per console, game and port; **Turbo Speed** in Button Mapping; **USB-C headphone adapters**; Neo Geo Pocket games sorted like Game Boy games (ROM Management's row is now **Mono and Color Games**); every time zone; **Logging** in About ChaOS; up to 30 consoles.

The [website's release list](https://skywalker541.github.io/ChaOS/#updates) and the [release notes](https://github.com/SkyWalker541/ChaOS/releases/latest) have the rest, fixes included.

The **[ChaOS website](https://skywalker541.github.io/ChaOS/)** has the full tour: the Brick's own screens, a setup walkthrough, every button shortcut, and an FAQ.

## Getting started

1. Download **[ChaOS Installer](https://github.com/SkyWalker541/ChaOS-Installer/releases/latest)** for macOS, Windows or Linux, and let it set up your microSD card. It also updates a card that already has ChaOS or TortOS, keeping everything on it.
2. Put the card in the Brick and turn it on.
3. Follow the **[setup guide](https://skywalker541.github.io/ChaOS/#start)**.

Prefer to do it by hand? Write `ChaOS-v<version>-brick.img.xz` from [Releases](https://github.com/SkyWalker541/ChaOS/releases/latest) to the card with a disk-image writer. That erases the card.

> [!NOTE]
> ChaOS is for the TrimUI Brick, Brick Hammer and Brick Pro. Found a problem, or have an idea for a feature? Join the [ChaOS Control Discord](https://discord.gg/NkFrnEXt8K): bugs go in #bugs, with the logs from ChaOS Transfer, and ideas in #feature-requests. It's also the place to get help, or to try Pre-Release.

## Documentation

| Where | What's there |
|---|---|
| **[Website](https://skywalker541.github.io/ChaOS/)** | Features, setup, buttons, updates and FAQ |
| **[Guide](docs/guide.md)** | Every menu row and setting, in depth |
| **[Building](docs/building.md)** | Building ChaOS from source |
| **[Release images](dist/README.md)** | How a ChaOS image is put together |
| **[Releases](https://github.com/SkyWalker541/ChaOS/releases)** | What each release changed; the latest few are on the [website](https://skywalker541.github.io/ChaOS/#updates) |
| **[Credits](CREDITS.md)** | Everyone whose work is in ChaOS, with sources and licences |

## Credits and license

ChaOS is a fork of **[TortOS](https://github.com/ericreinsmidt/TortOS) by Eric Reinsmidt**, on his [plastron](https://github.com/ericreinsmidt/plastron), with ChaOS's changes by SkyWalker541. Games run in [ChaOS-diatom](https://github.com/SkyWalker541/ChaOS-diatom), a fork of his [Diatom](https://github.com/ericreinsmidt/diatom). Ports come from [PortMaster](https://portmaster.games). Dreamcast, on Pre-Release, runs in **[Deadcast](https://github.com/tyrannotorus/emulator-dreamcast-deadcast) by tyrannotorus** (ChaOS's build of it, with changes), which is based on **[Flycast](https://github.com/flyinghead/flycast) by flyinghead**. Shaders, cores, overlays, art and libraries are by many others, all named in [CREDITS.md](CREDITS.md) and on the [website](https://skywalker541.github.io/ChaOS/#credits).

ChaOS is made with AI-assisted programming: ChaOS's changes to TortOS, and its website, are written by SkyWalker541 working with Claude, Anthropic's AI. SkyWalker541 decides what ChaOS does, tests every release on a Brick, and approves each change before it ships.

ChaOS is free software under the **GNU General Public License, version 3 or later** ([LICENSE](LICENSE)), as TortOS is. TortOS is Copyright (c) 2026 Eric Reinsmidt; ChaOS's changes are Copyright (c) 2026 SkyWalker541. ChaOS-diatom is under the Mozilla Public License 2.0, and everything else keeps its own licence ([THIRD-PARTY-LICENSES.md](THIRD-PARTY-LICENSES.md)). Two of the emulator cores, Snes9x 2010 and Genesis Plus GX, forbid commercial use, so ChaOS images may not be sold. Every release includes the source of everything in its image.

<br>

<p align="center">
  <a href="https://skywalker541.github.io/ChaOS/"><img src="res/logo/mark-64.png" alt="ChaOS" width="32"></a>
</p>
