# ChaOS guide

> Adapted from [TortOS](https://github.com/ericreinsmidt/TortOS)'s guide by Eric Reinsmidt (GPL-3.0-or-later), with ChaOS's changes. Parts about the GKD Pixel 2 are TortOS's: ChaOS runs on the TrimUI Brick, Brick Hammer and Brick Pro. The [website](https://skywalker541.github.io/ChaOS/) has the short version.

The [README](../README.md) keeps each topic short. This is the long version:
every control, menu row and setting, and the reasons behind them.

## Installing

The [ChaOS Installer](https://github.com/SkyWalker541/ChaOS-Installer/releases/latest)
does all of this for either device. By hand, each device's card is a disk
image written over the whole card, as the [README](../README.md#install) says.

The image is [plastron](https://github.com/ericreinsmidt/plastron), the small
Linux both devices run ChaOS on: a boot partition and the system itself,
read-only, and on the Brick a small partition for what the system keeps, like
the Bluetooth pairings. The first boot turns the rest of the card into TORTOS,
an exFAT partition, and puts ChaOS on it. That is where games, music, saves
and settings go, and the part a computer opens.

Nothing is written to the device itself. The Brick starts from the card ahead
of its own system, so **taking the card out is enough to get the stock system
back**; [Undoing it](#undoing-it) has the rest.

Copying from macOS leaves `._name` metadata files beside everything. They are
harmless - the launcher skips every name beginning with a dot, so they never
show up as games - and `dot_clean /Volumes/TORTOS` removes them if they
bother you.

Building it yourself instead is in [building.md](building.md).

BIOS files go **loose in `Bios/`**, not in a folder per system - that directory
is handed to the core as its system directory, and a core asks for a filename
inside it:

```
Bios/syscard3.pce             TurboGrafx-16 CD games (.chd, .cue, .m3u ...)
```

That one is required: a PC Engine CD will not start without it, and ChaOS says
so by name rather than letting the core refuse the disc. HuCards on the same
shelf need nothing and are unaffected.

Nothing else on the shelf needs a BIOS. mGBA has a built-in one, so Game Boy
Advance runs without the real thing; if you want the original it is
`Bios/gba_bios.bin`, and the difference is the boot animation.

The consoles on the shelf come from `systems.cfg`, so the list in the README is
the shipped one rather than a fixed one: a line removed from the config takes
its shelf with it, and a system whose folder is empty is hidden until there is
something in it.

### Undoing it

On the Brick, take the card out: ChaOS writes nothing to the device, so its
own system starts as it always did. On the Pixel 2 the card is the system, and
another card with another system replaces it.

Everything ChaOS keeps is on the card: battery saves in `Saves/`; settings,
states and achievements in `.userdata/`; the Wi-Fi networks and their
passwords in `.userdata/brick/wifi/` (`pixel2` on the Pixel 2); and the
Brick's Bluetooth pairings on its small system partition (on a card without
one, in `.userdata/brick/bluetooth.img`). Reformatting the
card takes all of it with it, and nothing is left behind anywhere else, so a
card is the thing to wipe before it goes to anyone else.

## Controls and menus

### The slider mutes

**The slider switch is mute: down, the sound is off; up, it is back**, on the
shelves and in every game, port and player. Where it is always says which, at
start too, so a Brick that is silent from the moment it turns on has its slider
down. A volume button pressed meanwhile changes nothing and says that the mute
switch is on. A Brick without the slider has the volume buttons, which go down
to silent.

### The mini player: Muse and Lore over a game (ChaOS)

**While you play, press MENU and F1 together and Muse or Lore slides down over
the game; press them again and the game goes on.** The game pauses behind it,
blurred.

It is for choosing what to play and playing it: Now Playing, Cover
Flow, artists, albums, songs, genres, composers, playlists, books, authors and
chapters, Shuffle Songs and the Sleep Timer, with the same buttons as in Muse
and Lore. **SELECT** and **START** change between the two, **B** goes back,
**F1** or **F2** goes straight to their menu (the paused game isn't sent them), and
**F1+F2** lock the screen while something plays. Settings, artwork, changing
playlists and a read-along book's words are in the full-screen Muse and Lore,
which SELECT and START open from the shelves and from the in-game menu.

It is there in every console's games, Dreamcast's too. Ports and PICO-8 stop
the music, so it isn't in them. F1 alone still rewinds.

### The Brick Pro (ChaOS)

ChaOS runs on the Brick Pro as on the Brick, from 2.8.11 in Public Release.
It tells the two apart each time it starts, so one card works in either,
with the same games, saves and settings. Everything below applies to both;
the Pro's F1 and F2 are the Brick's F1 and F2. What the Pro adds:

- **The left stick** moves through every menu and shelf as the d-pad does.
- **Left Stick as D-Pad** (the game menu, for each console): pushing the
  left stick presses the d-pad in the game too. Off to start, as each
  console had it.
- **ANALOG Button** (a PlayStation game's menu): the DualShock's ANALOG
  button, below.
- **Stick Settings** (MENU > System Settings > Sticks & Home Button, on the Pro only). **Calibrate Sticks**
  learns each stick's middle, its ends, and which way is up; every step waits
  for A, L1 or R1. The sticks work the right way round without it;
  calibrating fine-tunes them. **Left Stick** and **Right Stick** each have a
  page of their own, which shows the stick as you push it, how far that is and
  what a game gets for it, in percent:
  - **Dead Zone**, 0 to 50% (8% to begin with): that much of a push is
    nothing. Make it larger if a game moves by itself, smaller to have it
    answer sooner.
  - **Full Push At**, 60 to 100% (97%): from there on, a game sees the stick pushed
    all the way.
  - **Response**: Linear, Precise 1 to 10 (finer near the middle) or Quick 1 to
    10 (more of the way, sooner). Precise 2 to begin with.
  - **Same for the other stick**, and **Back to Normal**.

  They are for every console's games and Dreamcast (which has one stick), and
  for ports but for Response; a port with a dead zone of its own adds it.
- **Button Test** (System Settings > Hardware Test, on every Brick):
  a picture of your device, each button on it lit while it's down and green once
  it has been seen, the last one's name on its screen, with the mute slider, and
  on the Pro Home, both sticks and L3 and R3, all of it written to the log.
- **Screen Test** (System Settings > Hardware Test), for the Brick's 3.2 inch screen and the Brick Pro's 3.95:
  Dead Pixels, Light Leaks, Even Light, Shades, Smooth Color, Sharpness, Edges,
  Motion, Game Pixels (each console's, at its Integer size) and Wake a Stuck
  Pixel. Each says what to look for. Left and Right go through its pictures, Up
  and Down change the brightness for the test alone, X hides the words, and B
  goes back. Motion counts the pictures that came late, in the log too.

| | |
|---|---|
| **Left/Right** | move along the row, when the shelf runs horizontally. In `Cubic`, always the games |
| **Up/Down** | move along the shelf when it runs vertically - **up advances**. In `Cubic`, always the systems |
| **the other axis** | on a game shelf, the shelf before or after, panned across (Muse and Lore are passed over); in card view its name comes up for a moment (Appearance > Shelves > Show Shelf Name turns it off). Not in `Cubic`, where both axes are taken; L2 and R2 jump by letter |
| **L1/R1** | jump a screenful (games) |
| **A** | open a system, or start a game. In `Cubic`, start it |
| **B** | back to the systems row. In `Cubic`, this system's menu |
| **X** | game info for the card under the cursor |
| **Y** | favorite it - Favorites is a shelf of its own. Nothing on Muse's or Lore's shelf |
| **Volume rocker** | volume, everywhere, including in game |
| **F1 or F2** (alone) | one press to the first page of the menu you are in, from however deep: the main menu, a console's, or a game's. On a shelf of games, back to the systems row; in Muse and Lore, the mini player too, to their own menu. In a game they rewind and fast forward, and in Muse and Lore both held lock the screen |
| **Home** (Brick Pro) | what you set in System Settings > Sticks & Home Button > **Home Button**: **Go Home** (to begin with: to the shelves; in a game it saves and ends it, as MENU+SELECT; in a port or PICO-8 it asks first, as power does), **Mini Player** (Muse or Lore, over a game too), **Fast Forward** (as F2, in a game; not Dreamcast, ports or PICO-8) or **Nothing** |
| **MENU+volume up/down** | brighter / dimmer, everywhere, including in game |
| **MENU+X** | a screenshot, everywhere, including in games and ports (below) |
| **MENU** (on the systems row) | the main menu - settings that are about the firmware |
| **MENU** (inside a system) | that system's menu, below |
| **MENU** (in `Cubic`) | always the main menu; B is the system's |
| **MENU** (in game) | the in-game menu: Continue, Save, Load, Screenshots, Display (Display Mode, Shader, Overlay, Crop Overscan), Controls, Cheats, RetroAchievements, Reset, Quit. It opens when you let go, so MENU can be held for the chords below |
| **MENU+R1** / **MENU+L1** (in game) | save a state to the current slot / load it (below) |
| **MENU+Left/Right** (in game) | change the current slot |
| **F2** / **F1** (in game) | fast forward: 2x, 3x, 4x, then back to normal / rewind, held, when it's on |
| **MENU+SELECT** (in game) | save and quit, back to the shelf |
| **MENU** (inside any menu) | closes the whole menu, however deep in it you are. B goes back one screen |
| **SELECT** | Muse, the music player, from anywhere but a running game, the in-game menu included. Again to close it. In a game, **MENU + F1** opens the mini player |
| **START** | Lore, the audiobook player, the same way. Inside either, the other button switches to the other |
| **POWER** | powers off. In a game, the game is saved first |

**Screenshots** are PNGs in `Screenshots` on the card, in ChaOS Transfer too:

| Taken in | Folder |
|---|---|
| a game, or its in-game menu | `<console>/<game>` |
| a port | `Ports/<port>` |
| PICO-8 | `PICO-8/<cart>` (`name.p8`), or `PICO-8/Splore` |
| the shelves | `ChaOS/Home` |
| a menu or a setting | `ChaOS/Menus` |
| Muse or Lore | `ChaOS/Muse`, `ChaOS/Lore` |
| Get Homebrew | `ChaOS/Get Homebrew` |

Over a port, PICO-8 or a Dreamcast game the same popup says so, and mute's does
too; were it not to come up there, the screen blinks once instead. The port
sees the X too.

**On the Pixel 2:**

| | |
|---|---|
| **FUNCTION** | MENU: opens the menu when pressed, and works as a modifier when held |
| **FUNCTION+volume up/down** | brighter / dimmer, everywhere, including in game: the Pixel 2 has no brightness keys of its own |
| **FUNCTION+both volume keys**, held a second | the lock in Muse and Lore, while something plays |
| **L2+R2** (outside a game) | flash the battery level on the side lights, below |

**The Pixel 2's four side lights show the battery:**

| | |
|---|---|
| **charging** | a bar fills up from the bottom, starting from a light for each full quarter it already has: at 50% the bottom two stay lit and the other two fill in. A full battery holds all four, still |
| **below 10%**, on the battery | the bottom light flashes red every five seconds |
| **L2+R2** (outside a game) | the level, flashed four times: all four lights at 75% and up, three at 50, two at 25, one at 10, the bottom light red below that |
| **the rest of the time** | dark |

MENU means three different menus depending on where you are, and each one is
about the thing you are looking at: the firmware on the systems row, one
console inside it, the running game in a game. Inside any of them MENU closes
the whole menu at once - from Play Time or Wi-Fi straight back to where you
were, or back into the game - and B goes back one screen at a time.

**The device carries this table itself**, under **MENU > Help > Controls**: a picture
of your Brick or Brick Pro with every button named, and beside it what they do.
Left and right go through the pages: what is on the front, the top and the sides,
then what works anywhere, moving around, the shelves, menus, a game, save states, a
game's menu, ports and PICO-8, Now Playing, Muse and Lore, and an ebook. Up and down
go through a page, and the buttons of the line you are on light up on the picture. A
game's own buttons are on its console's Controls (GB Controls, Genesis Controls), from
the in-game menu and the console's menu, with Button Mapping under it. It is the copy
that is always to hand, and it follows your UI Direction, so the page shows the axes as they are on your
device rather than all three at once. This guide is the long version of the
same thing.

The main menu opens from the systems row and is about the device rather
than any one console:

| | |
|---|---|
| **Play Time** | per game or per system, by day, week, month, year or all time |
| **ChaOS Transfer** | the file server; needs Wi-Fi and says so when there is none. While a computer is on the USB cable it is **ChaOS Wire** instead, always at `10.55.0.2` on the Brick and `10.42.0.1` on the Pixel 2. Everything on the card stays yours to change, but before you delete or rename something ChaOS relies on (a console's folder or PortMaster) it says what it's for and asks first. Over Wi-Fi its first page also says when a ChaOS update is out, on your Update Channel, and can download and install it: **Install and Restart** asks on the device before it restarts. |
| **Wi-Fi & Bluetooth** | a page with both, each showing its own state there |
| **Wi-Fi** (Wi-Fi & Bluetooth) | the network's name when connected, or why it is not. WPA2 and WPA3 networks both join, whatever is in the name |
| **Bluetooth** (Wi-Fi & Bluetooth) | the connected headset, or `not connected` - pair, connect and forget |
| **System Settings** | a page of the device's own settings: **Sound**, **Clock & Battery**, **Notifications**, **Auto Power Off**, **Hardware Test** and, on a Brick Pro, **Sticks & Home Button** |
| **Audio Output** (System Settings > Sound) | `Auto` or `Speaker`, and where Auto landed - see **Audio** below |
| **Audio Channels** (System Settings > Sound) | `stereo`, `mono`, `mono left` or `mono right` - see **Audio** below |
| **Date & Time** (System Settings > Clock & Battery) | the clock, the time zone and 12- or 24-hour, set with left and right - see below |
| **Show Clock** (System Settings > Clock & Battery) | `On` or `Off` - the time at the top of every menu |
| **Show Battery** (System Settings > Clock & Battery) | `Icon`, `Percent`, `Icon and percent` or `Off` - the battery at the top of every menu |
| **Notifications** (System Settings) | the small messages at the top of the shelf, each `On` or `Off`: **Syncthing Syncing**, **Games from RomM**, **Update Available**, **Update Downloading** and **Favorites**. Off hides the message only: the sync or the download goes on. **B** on the main row hides the one that is up until it is done (not with a card layout that shows consoles and games at once, where **B** is the games' menu). If a game from RomM doesn't come, that is always said |
| **Battery Warnings** (System Settings > Notifications) | when the low battery dot shows (5% to 30%, 10% to start) and when it starts to blink (Auto, which goes by the battery itself, or a percentage under the first), and whether each shows over your games too. At 2% ChaOS saves your game and turns off, whatever these say |
| **Update Available Dot** (System Settings > Notifications) | `On` or `Off` - a dot beside **Updates** while a newer ChaOS is waiting |
| **Update Channels** (Help > About ChaOS) | `Public Release` or `Pre-Release` (asked first) - on Pre-Release, **Updates** also offers test builds (`2.6.0-test1`), which come before a release and can have bugs. On Public Release, only releases. Switching back takes nothing back: the Brick keeps its test build until the next release |
| **Logging** (Help > About ChaOS) | what goes into the log. `Online`, `Games`, `Muse` and `System` (on) each keep their own lines; off, a group's lines are left out, except any that say something went wrong. `Performance` (off) writes each emulator's RAM and CPU, idle and in game (and the GPU where the kernel reports it), read only as a game starts and ends, never during it. `Emulator Details` (off) keeps each emulator's own messages during a game, and slows some games. `Button Presses` (off) writes every press. `Kernel Log at Off` (on) keeps the card and power errors at each power off, a moment longer to turn off. Errors and updates are always logged. In Download logs, each session's log is named by the date and time it began |
| **Auto Power Off** (System Settings) | how long without a button before the device powers itself down; not while it is plugged in, charging or not |
| **Appearance** | how ChaOS looks, on its own page: **UI Theme & Direction** (UI Theme, UI Direction, Transition Speed), **Menu Color & Glass**, **Shelf Background** (Shelf Wallpaper, Shelf Glow), **UI CRT Filter** (a television's screen over all of ChaOS: see [UI CRT Filter](#ui-crt-filter)), **Shelves** and **LED Lights** |
| **Menu Color** (Menu Color & Glass) | the color of ChaOS's menus, and of every menu over a game: the in-game menu and its pages, save slots, Cheats and Achievements. A console's own menu, opened from its shelf, is in that console's color |
| **Menu Glass** (Menu Color & Glass) | see-through menus, in one of five plastics, over what is behind them, soft; Off for the usual look. Muse and Lore wear it too unless their own Settings say otherwise, and Pixel Burst has a pixel cut of its own |
| **Shelf Wallpaper** (Shelf Background) | a picture behind the home shelf, in any theme: see [Shelf Wallpaper](#shelf-wallpaper). With Pixel Burst, which has no glow, it is on Appearance itself |
| **Shelf Glow** (Shelf Background) | how strong the light behind the systems is, 100% down to Off |
| **Shelves** (Appearance) | the shelf settings on their own page: Game List View, Show Shelf Name, **Show Game Count** (how many games, under each console), **Show or Hide Shelves** (Favorites, Recently Played, Muse and Lore), Shelf Order and Arrange Shelves |
| **UI Theme** | `Plain Jane`, `Fancy Pants`, `Physical Media`, `ChaOS Pixel Cards`, `ChaOS Pixel Names` or `ChaOS Pixel Burst` - which art the shelves wear, and with Pixel Burst the look of every screen. In Appearance > UI Theme & Direction |
| **UI Direction** | `Horizontal`, `Vertical` or `Cubic` - see below |
| **Show Favorites** (Show or Hide Shelves) | `On` or `Off` - whether the Favorites shelf appears on the systems row. Off, Y still marks favorites, and they come back when it's on |
| **Show Recently Played** (Show or Hide Shelves) | `On` or `Off` - whether the Recently Played shelf appears on the systems row. It lists the last twelve games played, across every system, and is hidden until something has been played |
| **Show Muse** (Show or Hide Shelves) | `On` or `Off` - whether Muse's shelf appears on the systems row. SELECT opens Muse either way |
| **Show Lore** (Show or Hide Shelves) | `On` or `Off` - whether Lore's shelf appears on the systems row. START opens Lore either way |
| **Shelf Order** (Shelves) | `Release Date` (as `systems.cfg` lists them), `A to Z`, or `By Maker` (NEC, Nintendo, Sega, SNK, Sony; each maker's home consoles, then its handhelds, so the Game Boys sit together), or `Custom`. Favorites, Recently Played, Lore and Muse keep their places, and Ports is last unless Custom puts it elsewhere |
| **Game List View** (Shelves) | `Normal` (the cards), `List`, `List + Art Left` or `List + Art Right`: the list beside the selected game's cover, as big as the list's height allows and at most 42% of the screen wide, keeping its shape; the names take the rest, with a gap before the art. A name too long for its room is cut with an ellipsis, and the selected one slides |
| **Show Shelf Name** (Shelves, under Game List View; dim with a list, which names its own shelf) | On: in card view, the console's name comes up for a moment after the other axis turns to its shelf. Off: just the pan |
| **Arrange Shelves** (Shelves) | Your own order: A picks a console up, up and down move it, A puts it down. Leaving sets Shelf Order to `Custom`. A console that gets its first games later goes at the end |
| **Games** | a page for your games: **Get Box Art**, **RetroAchievements**, **Get PortMaster** (until it is installed), and RomM, Get Homebrew, Syncthing and Organize Games: see [Games](#games-chaos) |
| **Get Box Art** (Games) | fetch what the whole library is missing |
| **RetroAchievements** (Games) | the account, or `sign in` |
| **Updates** | a newer ChaOS, and installing it; a dot beside it while one is waiting (unless **Update Available Dot** is off) |
| **Controls** (Help) | every button and what it does, a page per place |
| **About ChaOS** (Help) | version, address, battery, uptime |

On the Pixel 2, which has no radio of its own, the rows that need Wi-Fi are
there only while a USB Wi-Fi adapter is plugged in: Wi-Fi, Box Art, RetroAchievements
and ChaOS Transfer here (ChaOS Wire stays, with a computer
on the cable), Box Art in a console's menu, and Album Art in Muse's. Bluetooth
is never there.

Date & Time has a row for each part of the clock and one for the time zone,
each changed with left and right and set the moment it changes, so the time
holds through a power-off. The time zone row shows the offset and a city,
**UTC-8 · Los Angeles**. Press **A** on it for the list: pick the offset, then
the city, from the few on it. Left and right on the row still step city by
city. Every offset anyone lives in is there, half and quarter hours included,
listed by standard time; daylight saving changes by itself.
Wi-Fi sets the clock again whenever it connects, so with it the screen is
mostly for the zone; a Pixel 2 without an adapter has no network to take the
time from, so set it there once.

Under the clock rows, three more set the **status bar**: **Clock** (on or off,
top left), **12h/24h Clock** (12h or 24h) and **Battery** (Off, Icon,
Percent, or Icon and percent, top right). The status bar sits over every menu
and shelf, so you can see the time and the charge without opening anything.
They show on the main menus and the in-game menu, not on popups. When the
charge runs low, the shelf shows a low-battery warning of its own.

ChaOS Transfer and Box Art need a network, and go quiet without one rather than
disappearing - a row that vanishes teaches nobody why. RetroAchievements stays reachable
either way, because signing in is the thing you go there to do, and Bluetooth
and Play Time need no network at all.

On the Play Time screen, **left and right** change the window - all time, this
year, this month, this week, today - and **Y** switches between one row per
game and one per system. The row under the cursor gets its own line at the
bottom: how many times it has been launched, its longest single session, when
it was last played, and how many of those sessions ended in a flat battery or
a crash rather than a quit. That last number only appears when it is not zero.

On the Wi-Fi screen, **Y** rescans and **X** forgets the network under the
cursor, behind a confirm. Forgetting the one you are connected through is
allowed - refusing would leave a row that is visibly saved and visibly
un-forgettable, which is worse to explain than the consequence.

The system menu opens on a shelf of games and applies to that system alone:

| | |
|---|---|
| **Games** | how many the shelf found |
| **Core** | which libretro core runs them |
| **Sort By** | left/right; `Name`, `Play Time`, `Last Played` or `Recently Added` |
| **Display** | a page for how the games look: Display Mode, Aspect Shape, Shader, Overlay and Crop Overscan |
| **Display Mode** | left/right cycles `Integer`, `Aspect` and `Stretch`; saved the moment it changes |
| **Aspect Shape** (ChaOS) | NES and SNES at `Aspect` only - `TV`, the shape a television gave them (the default), or `Square Pixels`, the game's own pixels at the screen's full height: 8:7 on most games. In the in-game menu too |
| **Crop Overscan** (ChaOS) | NES, TurboGrafx-16 and Master System only - trims the edges an old TV hid; see below |
| **Get Box Art** | fetch what this system is missing, and nothing else |
| **Rescan Folder** | read the card again, for ROMs that arrived since boot |

On Favorites the menu is only Games and Sort By. The rest is about one
console, and a game there takes its console's Display Mode wherever it was
started from.

### Game Boy and Game Boy Color (ChaOS)

The two folders take each other's files: `Roms/Game Boy` lists `.gbc` and
`.cgb` as well as `.gb` and `.dmg`, and `Roms/Game Boy Color` the same the
other way round, so a GB Studio color game shipped as `.gb` shows wherever
you put it. The folder decides the shelf's shader, overlay, buttons and
settings. The game itself decides the machine, as a real cartridge does: one
made for the Color (its header says so) plays on a Game Boy Color in its own
colors, in either folder, and one that isn't plays on a Game Boy, as it was
meant to, never colorized. A `.zip` or `.7z` is looked into for this.

**Sorting them.** ChaOS also looks, now and then, for games in the other
folder for their cartridge: once after the update that brings this, after
ChaOS Transfer sends anything, and once a week, in the background and
never while a game plays (it remembers what it has read, so a look reads
only new files). When it finds some, the shelf asks *"N Game Boy games are
in the wrong folder for their cartridge. Move them, saves and all?"*, with
**Move Them** and **Not Now**. Not Now is remembered, and those games aren't
asked about again. **MENU > Games > Organize Games > Sort Mono & Color Games** lists every
one, whether asked about or not: A on a game moves it, **Move All** moves them
all. A game moves with its box art, save states, cheats, favorite, play time,
Recently Played place, scraped info and RomM record; its saves are already in
the one Saves folder. A game whose name the other folder already has is shown
as **Name taken** and left for you to move by hand.

### Shader styles (ChaOS)

**Style**, on a console's Shader page, chooses which shader draws it, of those
made for its kind of screen; each has its own settings under it, and Reset to
Recommended goes back to the console's own:

| Consoles | Styles |
|---|---|
| NES, SNES, Genesis, Master System, TurboGrafx-16, PlayStation | crt-lottes-fast, Scanlines, Soft CRT, Bright CRT, Smooth, Sharp Pixels |
| Game Boy, Color, Advance | PT SkyWalker541, lcd3x, LCD Grid, Dot, Sharp Pixels, Reflective LCD |
| Game Gear, Neo Geo Pocket and Color | lcd3x, LCD Grid, Dot, Sharp Pixels, Reflective LCD |

Soft CRT, Bright CRT, LCD Grid and Reflective LCD are ChaOS's own. Reflective LCD is an unlit screen, with ink, gaps and a soft shadow behind each dark pixel, inspired by the work of Electrical_Ride7461, Prashant Vaibhav and Harlequin, in six looks: **Galaxy**, **Pocket**, **Light** and **Frost** in one color, **Lime** and **Rainbow** in the game's. Choosing one of Electrical_Ride7461's overlays turns on the look it was drawn for, and choosing another overlay puts your shader back. You can also mix them as you like on the Shader page. Smooth rounds off the jagged edges of 2D games. Sharp Pixels is no effect: it
keeps every pixel the same size at Aspect and Stretch. Dreamcast's is in a
game's MENU, under **Options > Shader**: Scanlines, or Scanlines + Grille.

### PT SkyWalker541 and the emulator (ChaOS)

PT SkyWalker541 is tuned with the emulator set a certain way, and ChaOS sets
it whenever PT is the shader a Game Boy, Color or Advance game plays with,
by the shader's Game System:

| Game System | Color correction | Interframe blending | |
|---|---|---|---|
| Game Boy | off | off | grayscale palette, no colorization |
| Game Boy Color | GBC | off | |
| GBA SP | GBA | Smart | |
| GBA | GBA | LCD ghosting | |
| Manual | left as they are | | |

With PT off, or another Style chosen, they're back at the emulator's own (off, and
the shelf's palette). A change in the in-game menu shows at once; nothing
needs restarting.

Game System **Game Boy** covers both the original Game Boy (DMG) and the
Game Boy Pocket. The backing that goes with each:

| Console | Game System | Backing Color | (PT's name for it) |
|---|---|---|---|
| Game Boy (DMG) or Pocket | Game Boy | DMG / Pocket | Pocket |
| Game Boy Color | Game Boy Color | GBC / GBA | Grey |
| Game Boy Advance | GBA | GBC / GBA | Grey |
| Game Boy Advance SP (front-lit) | GBA SP | GBA SP | White |

Every shader setting says what it does in the line under the menu when it's
picked, and Game System and Backing Color say which console they suit.

Display Mode is per-system, because a Game Boy and a Genesis do not want the
same answer. Set here it applies from the next launch; the same row in the
in-game menu changes the running game as you press it, which is the one to use
when you want to see the difference rather than guess at it. Either way it is
written the moment it changes - there is no confirm step to hang the save off.

### Crop Overscan (ChaOS)

A television hid the outer edge of the picture behind its bezel, and some
games left junk there: flickering tiles at the top and bottom of NES games,
seams down the side where a game scrolls, a blank column at the left of many
Master System games. **Crop Overscan** trims it, per console, from the
console's menu (MENU on its shelf) or the in-game menu. In a game it shows the
moment the game goes on again.

| Console | Choices |
|---|---|
| NES | `Off`, `Top & Bottom` (the default, as the NES has always looked here), `All Sides` |
| TurboGrafx-16 | `Off` (the default), `On` - 8 lines off the top and bottom |
| Master System | `Off` (the default), `Left`, `Both Sides` - `Both Sides` keeps the picture centered |

With **Aspect Shape** at `Square Pixels`, the picture's shape is that of the
lines and columns left.

The row is only there for those three. Genesis already hides its borders, and
the handhelds and SNES show only what they should. The choice is kept with the
console's core options, so it stays through updates.

Sort By is per-system for the same reason. Alphabetical is the only sane way
to find a title you can name, and no help at all when you are coming back to
the two or three you are actually playing, which on a large shelf are
scattered through the alphabet. Play Time and Last Played read the same
session rows the Play Time screen does; Recently Added is the ROM's timestamp
on the card. Whichever order you pick, games it knows nothing about sort to
the bottom rather than into the middle, and two games it cannot tell apart
fall back to name - a shelf that reshuffles itself when nothing has changed
reads as broken even when the top of it is right.

Rescan Folder is what makes a ROM that arrived after boot appear without a
restart. ChaOS Transfer already does it for you on the way out of the transfer
screen; this is the same thing by hand, for a card written some other way.

**In a game, X and Y are turbo A and turbo B** - hold one down and it presses
the button repeatedly for you instead of you mashing it. It applies to a whole
system rather than to one game.

Nine of the twelve have it: **NES, Master System, TurboGrafx-16, Game Boy, Game
Boy Color, Game Boy Advance, Game Gear, Neo Geo Pocket and Neo Geo Pocket
Color**. Those consoles had two face buttons,
so X and Y are spare and turbo can have them. Genesis, SNES and PlayStation
are left out because their pads use X and Y for real buttons.

Diatom does the pulsing, not the emulator core, which is why it works the same
on all nine rather than only on the one core that happens to implement turbo.

**On Game Boy Advance, L2 and R2 are turbo L and turbo R.** That one is the
emulator's own turbo rather than ChaOS's, so it is only there on Game Boy
Advance; on Game Boy and Game Boy Color, which have no L and R, they do nothing.

**Save states** are six slots per game, from Save and Load in the in-game
menu, or without opening it: **MENU+R1** saves to the current slot and
**MENU+L1** loads it, and **MENU+Left/Right** changes slot. The current slot
is the one Save and Load show in the menu, so the two always agree, and each
game keeps its own. A note at the bottom of the screen says what happened:
"Saved to slot 3", "Slot 4 · empty", or a slot's age and picture as you
change. Loading a state puts the game, its own save included, back to the
moment the state was made, so two rows appear in the in-game menu once there
is something to take back: **Undo Load** goes back to just before the last
load (and again, forward to it), and **Undo Save** puts back the save the
last save replaced. Both last until the game ends. Not in PICO-8 or ports,
which are their own programs.

**Fast forward** is F2 in a game. Each press steps the speed to 2x, 3x,
4x and back to normal, and says so at the bottom of the screen. The game is
silent while it's fast, and the picture moves in steps rather than smoothly,
because the Brick draws every other frame to give the game more time. Each
game starts at normal speed, and the speed stays where you left it through the
in-game menu.

The speed is as fast as the game can go, up to the step. NES games reach it,
and Genesis comes close. A heavy SNES or Game Boy Advance game tops out at
about 2.5x, so there 3x and 4x both mean as fast as that game can go.

Volume and brightness draw the same thin line across the top of the screen in
the launcher, in a game, in the in-game menu, and over a port, PICO-8 or a
Dreamcast game. One firmware, one piece of
feedback - tinted by which of the two it is, warm for brightness and cyan for
volume, so the line says what it is without a glyph or a number on it.

## UI CRT Filter

**Appearance > UI CRT Filter** puts a television's screen over all of ChaOS: the shelves,
the menus, Muse and Lore. A game, a port or PICO-8 never has it as you play. Off to
begin with; the menu itself shows each change.

- **Filter**: On or Off. What is under it stays as you set it.
- **Style**: Scanlines, Scanlines + Grille, CRT Phosphor or Arcade.
- **Customize**: the style's own settings, kept for each: **Scanlines** (Light, Medium or
  Strong), **Scanline Size** (Fine, Medium or Large), **Grille**, **Dots** or **Slots** (how
  strong the red, green and blue are), **Brightness** (Normal is as light as with no filter;
  Soft and Bright are a step to each side) and **Reset to Recommended**.
- **Dark Corners**: Off, Light, Medium or Strong, as on a tube, with any wallpaper or none. The Tube
  wallpaper, made to go with a filter, has its own already.
- **In Games**: the filter over the whole screen while a game's menu is open, or the
  power menu over a port or PICO-8, and while the mini player is: each on or off, each
  with Dark Corners of its own (**Same** is as everywhere else). Popups over a game (State
  Saved, Mute) have it with In-Game Menus on; the game itself never does.
- **In Ebooks**: the filter over a book's pages as you read, an ebook's and a read-along
  book's. Off to begin with. Lore's other screens have it either way.

A screenshot (MENU + X) is what is on the screen, the filter included. **Take Screenshot** in a game's
menu is the game alone, without it.

## Shelf Wallpaper

**Appearance > Shelf Background > Shelf Wallpaper** puts a picture behind the home shelf, in any theme. Your
games' own shelves stay as they are.

- **Wallpaper**: on or off.
- **Picture**: look through them full screen. Left and right go through them, A
  chooses, B goes back. ChaOS's own come first, then yours.
- **Brightness**: the wallpaper's own, 10% to 100%. **Shelf Glow**, in Appearance, is the
  light behind the cards, 100% down to Off.

Yours go in `Wallpapers` on the card, as PNG or JPG files, from a computer or ChaOS
Transfer. The screen is 1024x768; another size fills it from its middle, and a phone's
photo is turned the right way up. Yours is darkened a little at the top and bottom,
where the shelf's words are.

## Lights (ChaOS)

**Appearance > LED Lights**, on the Brick and the Brick Pro. They are off until
you turn them on. The picture beside the settings shows what each light is
doing.

- **Style**: twelve to choose from, or **My Own**, which is what you set under
  Customize.
- **Brightness**: of all of them together.
- **Colors**: the style's, your Menu Color, or **Each Console's**, which follows
  the shelf you are on and the game you play.
- **Customize**: each light by itself, or all at once: the top bar, F1, F2, and
  the shoulders; on the Brick Pro also a ring round each stick. Each has an
  effect, one or two colors, a speed and a brightness. Changing one makes the
  style your own, with the rest of it as it was.
- **In Games**: the same, dimmer, or off. Off, only a battery about to run out
  still shows.
- **Alerts**: the top bar breathes red when the battery is low, fills up while
  it charges, and there is a moment of gold for an achievement. Each can be
  turned off; charging can take all the lights.

| Effect | |
|---|---|
| Solid, Gradient | Still: one color, or the first to the second |
| Breathe, Heartbeat | One color, in and out |
| Blend | From one color to the other and back |
| Rainbow, Wave | Every color in turn, together or moving across |
| Comet, Sparkle, Ember | The first color over the second: running along, in glints, as a fire |
| On Press | Lights up with every button you press but Power |
| Stick | On the Brick Pro: brightens as the stick is pushed |
| Direction | On the Brick Pro, for a stick's own ring: the ring in one color, and the side you push to in another |
| Battery | As much of it lit as there is charge |

In a color, **X** is for fine tuning: its hue, how strong it is and how light.
**A** keeps it and **B** puts back the one before. Picking one sets **Colors** to
The Style's, so that it is the one you see.

## Audio

Sound can come out of four places, and ChaOS picks in a fixed order:

**a USB-C headphone adapter, then wired headphones, then Bluetooth, then the
speaker.**

The adapter works on both: the USB-C port takes one the moment it is plugged
in. That is the Brick's bottom one; **Top USB-C Port** (System Settings > Sound, ChaOS)
turns on the top one for it too. Bluetooth is the Brick's; the Pixel 2 has none.

A Bluetooth headset that takes no volume from the Brick is turned down by ChaOS
instead. If one still ignores the volume, **R1** on it in Bluetooth is **Volume
Fix**, which does the same, and R1 again turns it off.

A cable wins outright, in every setting. Someone who physically plugged
something in has said what they want more plainly than any menu can, and a
headset that merely happens to be connected has not said anything at all.

The **Audio Output** row has two positions rather than three. `Auto` follows
the rule above; `Speaker` refuses Bluetooth and nothing else - a cable still
works through it. There is no third "Headset" position because it would do
nothing `Auto` does not already do: `Auto` takes a headset whenever one is
connected, and neither setting can route to one that is not there. The row
shows where the sound actually went - `auto (wired)` - because `Auto` on its
own names a rule, not a place you can hear.

The **Audio Channels** row is for anyone who hears with one ear. `mono` plays
the two channels as one in both ears, so nothing a game or a song puts on one
side alone is lost. `mono left` and `mono right` put that sound in one ear
only, with the other silent, on headphones, a Bluetooth headset or a USB-C
adapter. On the speaker they play as `mono`, since a speaker is not on one
ear. It covers games and Muse alike, and takes effect as you change it.

The volume scale has 28 steps, the lowest eight of them for listening late.
On headphones the floor is the hardware's own limit, so the lowest steps there
are finer rather than quieter.

The wired jack has its own volume range, not the speaker's. The two are about
9 dB apart, and the level is re-mapped the moment a cable goes in or out, so
plugging in mid-game does not arrive at nine decibels louder than you left it.

### Bluetooth

A paired headset reconnects by itself at boot and mid-session, and game audio
follows it without relaunching anything. The bond survives a reboot.

**Pairing is on the Bluetooth screen.** Put the headset in pairing mode, press
**Y** to search, **A** to pair and connect, **X** to forget. The toggle at the
top turns the radio on and off. Connecting a headset there disconnects any
other, because choosing one is the point; a headset that reconnects by itself
never pushes another off.

Only devices that advertise a name are listed. A scan in an ordinary room finds
a dozen BLE beacons and somebody's television, and BlueZ names everything it
cannot identify after its own address - so the list would otherwise be
unusable. A device you have already paired is always shown, named or not.

**Forget means forget.** The bond, the ALSA PCM and BlueZ's cached copy of the
device all go. Scanning leaves a cache entry for everything in range, so
leaving the screen sweeps the ones you never paired with.

The one thing that matters underneath is the agent: headsets pair "Just Works"
and need `NoInputNoOutput`. With the default agent every attempt fails with an
authentication error that looks like a broken key, a broken chip, or broken
headphones, and is none of them.

**A headset paired now carries sound straight away**, a running game's
included.

**The volume keys set the headset's own volume**, through its absolute volume
control, so there is still one volume and not two in series. The headset's
volume buttons move the Brick's level the other way. On a few headsets, the
Brick's buttons set only the starting volume; after that, change it on the
headset itself. In a game, a press on the headset changes the level without
showing the bar.

**The headset's play, pause and skip buttons control Muse**, wherever you are,
a game included.

One thing behaves differently on a Bluetooth sink and is not a bug:

- **there is roughly 100-150 ms of latency**, from SBC, the radio and the
  headset's own buffer. That is what Bluetooth audio costs on any device and
  nothing here can tune it away.

If a headset is switched off or walks out of range mid-game, sound falls back
to the speaker within a second or two and the game keeps running. It never ends
a game to report an audio problem. That fallback is the emulator's own - it
does not wait for the launcher to notice the headset is gone.

## Muse and Lore

Muse plays the music on the card and Lore the audiobooks, each with a card of
its own at the end of the shelf, Lore's before Muse's. A card is there when the
card has music, or books, and its Show switch (Appearance > Shelves > Show or Hide Shelves) is on.
Muse's card opens Muse the same as SELECT does, and Lore's opens Lore the same
as START does: Now Playing when something of its kind is playing or paused,
and otherwise its menus.

**Muse** is menus, as a music player's were, with the cover of whatever is
highlighted beside them, and along the top the time, what is playing, and the
battery: **Now Playing** (while something is loaded), **Cover Flow**,
**Artists** and their albums, **Albums**, **Songs**, every song on the card,
**Genres** and **Composers** (once Muse has read the songs' tags, a few seconds
the first time and then kept), **Playlists**, **Shuffle Songs**, **Sleep
Timer** and **Settings**. A opens a list or plays; B goes back a list, and out
of Muse from the top. An album plays in its tags' disc and track order when
every song has a number, and by file name otherwise. A song chosen in Songs
plays on through the whole card, album after album, each with its own cover,
in the play order Muse is in, and Shuffle Songs shuffles all of it; after a
power-off it comes back as the whole card, paused on that song. A song in
Singles shows its own artist, album and picture, from its tags and its file,
or the picture Album Art found for it.

**Cover Flow** is the albums' covers side by side, as on the iPod: Left and
Right move along them, Up and Down jump by initial, and the album's name and
artist are under the middle one. A turns the cover over to its songs: Up and
Down choose, A plays, and B turns it back. A playlist's cover turns over the
same way; a book in Lore plays from where it was left.

**In every list and in Cover Flow**, L1 and R1 jump a screenful and L2 and R2 a
letter, as in a game list (a screenful where a list has its own order, like an
album's songs). They, and Left and Right, change what is playing only on Now
Playing.

**Change Artwork** is on X, for an album, a song or a book: **Find Artwork
Online** looks it up by its name and artist, **Search by Name** lets you type
the words (both need Wi-Fi: music from MusicBrainz and the Cover Art Archive,
books from Open Library), and **Pictures on the Card** offers the JPEGs and
PNGs in the album's own folder and the ones above it (up to 16 megapixels). Look through what is
found with Left and Right; A uses the one in the middle. **Original Artwork**
goes back to the picture in the music's own files. Album Art leaves a cover
you chose alone.

**Now Playing**: the cover, where in the queue (or the chapter, in a book),
the song, its artist and album (a book's title and the part playing), and the
time gone and left. Y steps the play order (a book's speed), Left/Right seek,
L1/R1 go to the previous and next track (or chapter) when you let go, and X
adds the song to a playlist or changes its artwork (in a book with its text, X shows the words).

**Settings** (MENU opens it too, anywhere in Muse or Lore): **Play Order** (In
Order, Repeat All, Repeat One, Shuffle), the count, **Sort By**, **Lock
Screen**, **Glass**, **Colors**, **Album Art** and
**Rescan Folder**; Lore's has **Reading Size** in place of Album Art. A, Left
and Right change a row. **Glass** is whether Muse and Lore wear Appearance's Menu Glass; with it off they have their own **Colors**, one choice for both: Light, Charcoal, Night, Dusk, Amber or Sepia. **Album Art** looks up covers on MusicBrainz and the Cover Art Archive
for the albums with none (or a small one), and for Singles by each song's
artist and album tags, showing what it is looking up, how far it has got and
what it found; it needs Wi-Fi, and B stops it.

**Playlists.** X on a song (in Songs, an album's tracks, a genre, a composer
or Now Playing), on an album, an artist, a genre or a composer asks what to
add: the song, or its album or artist. Then choose a playlist, or **New
Playlist...** and name it on the keyboard (START when done). A song already in
a playlist isn't added twice, and adding an artist or a genre adds the songs
it has now. Playlists are listed under **Playlists** and as covers after the
albums in Cover Flow; A plays one from the song chosen, and it comes back as
that playlist after a power-off. X on a song in a playlist offers **Remove
from Playlist**; X on a playlist offers **Rename** and **Delete**, which asks
first and leaves the songs on the card. They are M3U files in
**Music/Playlists**, so other players and a computer can read them, and Muse
reads ones you copy there too (a song not on the card is passed over). An
edit keeps the rest of a file as it was.

**Sleep Timer** pauses the music or the book after 15, 30, 45, 60 or 90
minutes: A on it steps through them and back to Off, and the row counts the
minutes left. When it runs out the music or book pauses and, a few seconds
later, the Brick turns off with its place kept, as an iPod went to sleep,
whatever Auto Power Off is set to; a button pressed in those seconds keeps it on,
paused. The timer is off again after a power-off. Run out while a port or a
game held the music, the music stays paused when it ends and the Brick
stays on.

**Lore** is the same: **Now Playing** while a book is loaded, **Chapters**
(the chapters of the file playing when it has them, else the book's files,
when there is more than one), **Cover Flow**, **Books** (**Audiobooks** and
**Ebooks** once there is an ebook on the card), **Authors** and their books, the Sleep Timer and Settings. A on a book plays it from where it was
left; A on a chapter goes to its start. A read-along book's page is drawn in
the same style, light or dark, and **Reading Size** makes its words Small, Medium or
Large.

**Sort By** puts Albums and Cover Flow in order by artist, the way the folders are, or by
album title, two of the same title going in their artists' order. The jump
goes by the initial of whichever it is: an artist's, or an album's.

**SELECT** opens Muse and **START** opens Lore from anywhere that is not a
running game: the shelf, every menu, and the in-game menu, where the game
waits paused underneath. The same button again closes it from any screen
inside, and the music or the book keeps playing; the other button switches to
the other. B goes back one screen: Now Playing to the list it is playing from (the genre, composer, playlist, songs or album), the tracks
to the shelf, and the shelf out of Muse or Lore. The exceptions are ChaOS Transfer and a
Box Art fetch, which only keep working while they are on screen.

Albums go in `Music/`, a folder per artist and one inside it per album:
`Music/Radiohead/The Bends/01 Planet Telex.mp3`. A folder of
tracks straight under `Music/` is filed under its artist when its tags say
clearly who that is
(the album artist, or the artist every track agrees on), moving to
`Music/<artist>/<album>/` with its cover; one with no clear answer - a
podcast, a mix - stays an album of its own. Songs straight in `Music/`, in no
folder at all, are moved into `Music/Singles/` the next time the shelf is
read, a name already there getting " (2)", and Singles has a cover of its own
at `Music/.media/Singles.png` until you replace it. ChaOS Transfer
reaches `Music/` too, and albums sent that way are on the shelf when you leave
its screen. MP3, M4A, M4B, MP4, AAC, FLAC, Ogg, Opus and WAV play. Tracks play in
file-name order, and the number at the front of a file name is left off the
name shown.

**Audiobooks** go in `Audiobooks/`, in the same two shapes: an author's folder
with a folder per book, or a book's folder on its own. A book is one M4B or a
folder of files, which play in name order. A on a book goes straight to Now
Playing and carries on where you left it: its place is kept every thirty
seconds while it plays, whenever it pauses or moves to the next file, and when
the Brick turns off. B from there is the book's files, and A on one starts it
from its beginning. A book played to its end says Finished under its cover,
and A on it starts it over. Books always play in order, so on their Now
Playing Y changes the speed instead of the play mode, and Lore's Sort By is
by author or by title. A book's cover is the one its files carry, or the
picture in its folder: one named cover or folder, or the only one there. It
shows whole, on the shelf and on Now Playing, however tall it is.

A book's name is its author and its title, from its files' tags when they have
them: the author over the title on its card, "author - title" under it, and the
title alone at the top of Now Playing. An author's folder wins over the tags,
and a book with no tags is named by its folder, `Author - Title` or just the
title. An author tagged "Banks, Iain M" shows as Iain M. Banks and sorts under
B. In a book's files and on its Now Playing, the title comes off the front of a
file's name, so "The Hobbit 01-03" is "01-03".

**A read-along book** is an EPUB 3 with its narration inside and a media
overlay, the timing that ties each sentence or word to its place in the audio.
Its one `.epub` file goes in a folder in `Audiobooks/` and is a book like any
other: its name, author and cover come from the EPUB, it plays where it sits
without being unpacked, and it keeps its place. On its Now Playing, **X** opens
the text of the chapter being read, with the words being spoken bright and the
rest dim, turning the page as the reading goes on, at any speed. There, L1 and
R1 move by sentence, and past a chapter's first or last one into the chapter or
file before or after; Left and Right seek; A pauses; Up and Down turn the page by hand while the
book reads on, and Y, or five seconds without a turn, goes back to where the
voice is; B, or X again, goes back to Now Playing. A part of the book with no text, such as a spoken introduction,
says "No text for this part". An EPUB with no narration is left off the shelf,
and so is one whose audio is compressed inside it. It is tested with a book
made by [Storyteller](https://storyteller-platform.dev/) at its default
setting, which marks the text sentence by sentence and stores the audio as it
is.

**Ebooks** go in `Books/`: every `.epub` in it is a book to read. A folder at
the top of `Books/` is the author's, with the EPUBs in it or in folders inside
it, two deep; an EPUB straight in `Books/` is fine too. Each book's title,
author and cover are read from inside it the first time Lore opens. They are in
Lore's **Ebooks**, and with the audiobooks in **Authors** and **Cover Flow**,
where an audiobook then has a gold corner with headphones in it, so the two are
told apart. A on one opens its page, where you left it:

| | |
|---|---|
| **Up/Down**, **Left/Right** | a line, a page; past a chapter's end goes on into the next |
| **L1/R1** | the chapter before or after |
| **A** | **autoread**: the page scrolls by itself, the line being read held halfway down. A again pauses it; moving the page by hand stops it |
| **X** | how far through the book you are and the minutes left in the chapter |
| **Y** | the options, for every book: **Font** (Literata, Crimson Pro, Atkinson Hyperlegible, Inter), **Size**, **Colors** (Match Muse & Lore, which follows their Colors, or Night, Dusk, Amber, Sepia), **Glass** (the options and bars as frosted paper, in the book's colors; off to begin with, and nothing to do with Appearance's), **Autoread Speed** (200 to 600 words a minute) and **Chapters** |
| **B** | back to Lore |

The place is kept as you read, and when you leave or the Brick turns off. A book
left at its last words is finished, and opens at its start. Auto Power Off waits
while autoread runs, and music plays on under a book. Pictures and tables aren't
shown, and a book with copy protection can't be opened. Ebooks aren't in the
drawer over a game, which is too small for a page.

**Tidy names** names an album's or a book's files from their tags and clears out
what isn't music. It is a button on ChaOS Transfer's and ChaOS Wire's page, in
any folder inside `Music/` or `Audiobooks/` but Muse's playlists. Everything it
would do is listed first, and nothing changes until you press the button under
the list.

- **An album**: each track by its number and title, `01 - Planet Telex.mp3`,
  with the disc in front on an album of more than one, `2-01 - Title.mp3`, and
  tracks in a `Disc 1` or `CD2` folder brought up into the album's. The folder
  takes the album's name, and a picture of the cover becomes `cover.jpg`.
- **What isn't music is deleted for good**: playlists and release or download
  notes inside the album's folder, photos of the disc or its rip log, and empty
  folders. Booklets, scans and anything else stay.
- **An artist's folder** takes the artist's name when every album in it agrees.
- **A book**: the folder as Lore names it, `Author - Title`, and its files after
  it in the order they play, `The Hydrogen Sonata - 001.mp3`.
- **Singles**: each song as `Artist - Title.mp3`. The folder and its pictures
  are left as they are.

A track with no title in its tags goes by the rules the shelf has: dots and
underscores become spaces, and a start every file shares comes off. Names that
would change the order a folder plays in aren't given, a name already there is
never overwritten, and a folder of more than 2000 tracks is left alone. Covers,
a book's place and the songs in Muse's playlists follow the new names.

**Lock Screen**, for the Brick in a pocket: hold **F1+F2** together for a
second anywhere in Muse or Lore while something is playing - the two front
function keys, which some other firmwares call L3 and R3 - or pick Lock Screen
in its menu. The screen goes dark, which on a book playing measured about 6 hours of
listening becoming 10, and every button is ignored except the volume keys
and a Bluetooth headset's play, pause and skip; power is locked too, so a
press in a pocket can't turn the Brick off. Held for three seconds, power
still turns it off, with the place saved. Hold F1+F2 again to
unlock. On the Pixel 2, which has no F1 or F2, it is FUNCTION with both volume
keys, held for a second, to lock and to unlock. If the music stays paused
past Auto Power Off, the Brick turns itself off, with the music's place or a
book's saved.

With something playing or paused, SELECT - or START, for a book - goes
straight to **Now Playing**: the cover, the track, where in it you are, and
what comes next.

Music and books pick up where they were left, even after the device is turned
off: SELECT opens Now Playing on the last song and START on the last book, each
paused where it stopped, and A plays it from there. Switching from a paused
song to a book, or back, keeps both places, so the other button brings each
back the same way; while something is playing, the other button opens the
other's shelf and it plays on. An album played to its end, or a finished book,
opens the shelf instead.

| | |
|---|---|
| **A** | pause, or play |
| **L1/R1** | previous / next track, or chapter in a book that has them, when you let go. More than three seconds in, L1 starts the track or chapter over. Holding them does nothing more: Left/Right seek |
| **Left/Right** | back or ahead ten seconds; held, a minute a step after a second and five minutes after three |
| **Y** | the play mode for music; the speed for a book, 1x to 2x and 0.75x, kept for each book |
| **B** | the album's tracks |
| **MENU** | Muse's menu, or Lore's |
| **SELECT/START** | its own button closes it - SELECT in Muse, START in Lore - and the other switches to the other |

**Y changes the play mode on Now Playing**, and only there: in order, then
repeat all, then repeat one, then shuffle, and round again. Its mark sits
beside the track count on that screen, which is the one place a mode is shown -
so the mode is set where it can be read. Shuffle starts from the track you
chose and plays the rest in a random order, and when
it runs out it shuffles again and carries on - never starting the new round
with the song that ended the last. The mode is kept across restarts.

**While music plays, a running game is silent.** Only the game's own sound:
the music, the volume keys and mute all carry on as before. Pause
the music, or let the album end, and the game is heard again within a tenth of
a second. **MENU + F1** is the quick way to Muse and Lore mid-game, and SELECT or START in the in-game menu opens them in full.

An album's tracks are a list over its shelf, the one playing or paused marked
so. A on a track plays the album from there and opens Now Playing; on
the track already playing it just opens Now Playing. The shoulders and the
d-pad's sides do what they do on Now Playing. Auto Power Off waits while music plays,
the way it does on the charger.

Covers come from the music. The first time an album is shown, Muse takes the
picture its files carry and keeps it beside the album, in
`Music/<artist>/.media/`, the way box art sits in `Roms/<system>/.media`. An
album whose files carry none gets a generated card.

**Album Art**, in MENU on Muse's shelf, fetches covers over Wi-Fi for every
album with none, or with one smaller than the shelf draws it - 461px. It asks
MusicBrainz which record the album is, from the artist and album folder names
and the number of tracks - the track count is what tells a same-named single,
or another band, from the album - and takes that record's front cover from
the Cover Art Archive at 500px. An album it has supplied is remembered and not
asked about again; one it could not find is asked about on every run, since a
cover may be added later. MusicBrainz takes a request a second, so a large
library takes a while: seven albums took a minute on the Brick.

## The shelf

A single row of cards in perspective, with reflections - Cover Flow, carried
over from an earlier project by the same author and retuned. The focused card
sits in a soft glow tinted with its system's color, and the whole background
carries a wash of that color that eases as you move between systems.

Two things about that are yours to choose, and they are independent.

**UI Theme** picks the art. `Plain Jane` is a drawn card per system, with the
name on it. `Fancy Pants` is a photograph of the console itself, background
removed, and because a photograph does not name itself the shelf writes the
name underneath. `Physical Media` (ChaOS) is Fancy Pants with each system's
cartridge or disc in place of its console, SkyWalker541's own recreations of
the original media; Favorites, Recently Played, Muse and Lore keep Fancy
Pants' cards. `ChaOS Pixel Cards` (ChaOS) is each system's name in the
logo's pixel letters, its last word in the system's colour; the name under
the cursor flies together pixel by pixel, and the one you leave scatters. `ChaOS Pixel Names` (ChaOS) is the same name with no card at all, large
in the middle of the screen with a glow and drop shadow in the system's
colour. `ChaOS Pixel Burst` (ChaOS) takes the logo's look to the whole of
ChaOS: the consoles are their names on framed cards, and every menu, list and
notice is drawn in pixel fonts (Galmuri11, and Tiny5 for headings, which
between them have every accented, Greek and Cyrillic letter, and Japanese,
Chinese and Korean; other languages' names are in Noto Sans, as in every
theme) with cut
corners, a cream bar on what you've picked that sheds a few orange and cyan
pixels, block switches (orange off, cyan on), a block battery and dashed
lines. It is drawn like Pixel Cards, so it has no Cubic.

**UI Direction** picks how you move. `Horizontal` is the row above.

`Vertical` is that row stood on its end. The cards slide up and down instead
of left and right, flat and unrotated and all one size, with the one under the
cursor filling most of the screen and its neighbors pushed off the top and
bottom edges. It is laid out the way `Horizontal` is and moves at the row's
pace; only `Cubic` turns a solid.

`Cubic` turns that cube both ways and merges the two shelves into one surface.
It is not offered with the ChaOS pixel themes, and ChaOS Pixel Names is
`Horizontal` only; a theme that cannot show the direction in use goes back to
`Horizontal` when chosen.

`Cubic` turns that cube both ways and merges the two shelves into one surface.
**Up and down change system, left and right move through that system's
games.** There is no entering and no going back, because what you are looking
at is already the thing you can act on - so B, which has nothing to return to,
opens the system's menu instead, and MENU is always the firmware's.

Every face is a game. Turning to another system shows the game you were last
on in it: each system keeps its own place, so glancing at one costs you
nothing. Two rails, because there are two positions to be in - systems down
the left, games along the bottom - with `n / total` and the system's name on
the bottom line.

Vertically the shelf runs **A at the bottom to Z at the top**, and up
advances. The origin is the bottom left and the index grows with x and with
y, which is the same rule the horizontal row has always followed; a list that
numbers downward is the screen's convention, not this one's. The position
rail moves to the left edge and runs bottom-up with it, and on the games
shelf the `n / total` sits in the bottom left beside it, stationary, rather
than turning away with the face.

Card art comes from, in order:

1. box art in `Roms/<system>/.media/<name>.png`, whether you put it there or
   the Box Art row fetched it. The fetch asks libretro's thumbnail
   collection: by file name, and where no name matches, by checksum: a zip or 7z
   records its ROM's CRC, which names the game in No-Intro's list - the catalog
   libretro files its covers under - so a file still carrying an older name
   finds its box anyway. On the main card that found 29 more, every one the
   right game. Fetched art is shrunk to the size it is drawn at - libretro
   ships covers at its own resolution, which on some systems is two to three
   times the pixels this screen can show, and every one of those pixels is
   decode time on every scroll past. Art you put there yourself is never
   touched, whatever size it is - only what the fetch brings in;
2. **the autosave preview** - the frame you were looking at when you stopped,
   which for a game in progress is a better card than any box;
3. a generated slab: the system's color, the title, and the title's first
   letter enormous and barely there behind it.

(ChaOS) The game's name over the shelf is shown only for a card with a
picture on it. A generated slab already says the name, so it isn't said twice.

### Cheats (ChaOS)

**Cheats** in the in-game menu is offered for a game with a cheat file on the
card, or one libretro's cheat database
([libretro-database](https://github.com/libretro/libretro-database), `cht/`,
CC BY-SA 4.0) has. Which games those are is known with no network: each
console's list of cheat files is kept in `.userdata/brick/cheats/`, fetched in
the background on the shelf, never during a game, at most once a week, from
the website (`cheats/<collection>.txt`, made by `pages.yml` with
`tools/cheat-index.py`). Before any list has been fetched, the row is offered
for every game, so Get Cheats can go and look.

**Get Cheats** matches the game's name to the list as box art is matched,
region and revision set aside, and lists the files that fit, the best first,
then **Show All** for the console's whole list, L2 and R2 jumping by letter.
The file chosen is fetched from libretro's repository at the commit the list
was made from, and kept as `Cheats/<console>/<game>.cht`. Fetching another
keeps on whichever cheats of the same name were on.

Each cheat is a switch, applied to the paused game at once. Which are on is
kept in the `.cht` itself (`cheatN_enable`), as RetroArch keeps it, so the
file means the same in RetroArch. A game's cheats that are on go to the
emulator with the game when it starts. Codes (Game Genie, Pro Action Replay,
GameShark, Code Breaker) are decoded by the core, through `retro_cheat_set`;
RetroArch's memory cheats (`handler = 1`) are written by ChaOS-diatom after
every frame. Beetle NeoPop decodes no codes, so the Neo Geo Pockets take
memory cheats only. A cheat that asks for a number of the player's (`??`) is
shown as Can't use, and files that only drive a controller's rumble are left
out of the lists.

While any cheat has been on, achievements are paused for the rest of that
game, as RetroAchievements requires, and the menu says **Paused**: the set is
unloaded, and one arriving later is not loaded. Starting the game again with
the cheats off brings them back. Your own `.cht` files go in
`Cheats/<console>/`, named as the game is; ChaOS Transfer reaches the folder.

### PlayStation (ChaOS)

PlayStation games run on PCSX-ReARMed, built for the Brick's Cortex-A53
(`tools/build-pcsx.sh`), with the CRT shaders, overlays, cheats, achievements,
save states and button mapping every console has. Games go in
`Roms/PlayStation`: `.chd` (the best choice, about half the size), `.cue` with
its `.bin` beside it, `.pbp`, `.iso`, `.img` or `.ccd`. A `.bin` never shows on
the shelf on its own.

- **No BIOS needed.** PCSX-ReARMed has its own; a real one in `Bios/`
  (`scph5501.bin`, `scph1001.bin`, `scph7001.bin`) runs a few more games, and
  is used when it's there.
- **Memory cards** are `Saves/<game>.srm`, as every console's saves are.
- **Achievements** for `.chd`, `.cue`/`.bin`, `.iso`, `.img`, `.ccd` and
  `.m3u`: ChaOS reads the disc's boot program the way RetroAchievements
  hashes it. A `.pbp` plays, but has none.
- **The buttons** are the pad's: Cross, Circle, Square, Triangle, L1, R1, L2,
  R2. The Brick has no analog sticks, so the few games that need them (Ape
  Escape) don't play well there. On a **Brick Pro** both sticks are the
  DualShock's, and the game menu's **ANALOG Button** presses the pad's
  ANALOG button, turning the game's sticks on or off as on the pad (some
  games ask for it).
- **Settings** made for the Brick: frameskip only while fast-forwarding,
  drawing on a second core, no second memory card in `Bios/`, and none of the
  core's own messages over the game.

#### Changing discs

A game on more than one disc is a folder of its discs and an `.m3u`, a text
file naming them one per line, and is one game on the shelf:

```
Roms/PlayStation/Final Fantasy VII/
  Final Fantasy VII.m3u
  Final Fantasy VII (Disc 1).chd
  Final Fantasy VII (Disc 2).chd
  Final Fantasy VII (Disc 3).chd
```

In the game, **MENU > Disc** says which is loaded ("Disc 1 loaded"). **A**
lists the discs, the loaded one marked; pick another, then:

| | When | Examples |
|---|---|---|
| **Swap Disc** | the game asks for the next disc - the tray opens and closes, and the game carries on | Final Fantasy VII, VIII and IX, Metal Gear Solid, Chrono Cross: each says "Please insert Disc 2" partway through |
| **Restart With This Disc** | a disc you want to start from - like turning the console on with it in | Resident Evil 2's disc 2, Claire's story, starts on its own. Most other games show their title and ask for a save; a few ask for disc 1, and Swap Disc puts it back |

Either goes back to the game; **B** leaves everything as it was. Nothing on
a disc says which kind of game it is, so ChaOS doesn't guess: Restart With
This Disc always does exactly what the console would.

### Convert Discs to CHD (ChaOS)

A `.chd` is a whole disc in one file, often half the size, and it loads faster
from a card. **MENU > Games > Organize Games > Convert Discs to CHD** lists the
PlayStation and Dreamcast games that aren't one yet: a `.cue` with its `.bin`
files, a `.gdi` with its tracks, a PlayStation `.iso`, and any of those in a
`.zip`. **Convert All** does every one, or press **A** on a game. ChaOS also asks
about new ones on the shelf, once each.

- It takes minutes for a big disc; **B** stops it. It needs a quarter of a
  charge, or the cable, and room on the card for the new file (and for the
  unpacked one, from a `.zip`).
- The original goes only once its `.chd` has been read back and checked. If
  anything goes wrong, or it is stopped, the original is as it was.
- The game keeps its saves, save states, box art, favorite, play time and
  button mapping, and playlists (`.m3u`) that name it are changed to match.
- A `.cdi` can't be converted, and plays as it is. A `.7z`, or a `.zip` with a
  password, has to be unpacked on a computer.

### Dreamcast (ChaOS)

Dreamcast games run on [Deadcast](https://github.com/tyrannotorus/emulator-dreamcast-deadcast)
by tyrannotorus, built on Flycast and made for the Brick's own chip. Games go in
`Roms/Dreamcast`: `.chd` (the best choice, one file and much smaller), `.cdi`,
or a `.gdi` or `.cue` with its tracks beside it, best in a folder of its own. The
shelf shows once there is one. A game in a `.zip` doesn't show until ROM
Management > **Convert Discs to CHD** has unpacked it; unpack a `.7z` on a
computer.

- **It needs a BIOS**, yours: `dc_boot.bin` in `Bios/` (or `Bios/DC/`).
- **MENU** is the same in-game menu as every console's, with the same save
  slots, Undo, screenshots and shortcuts, and Quit keeps your place. A row of
  its own, **Options**, has Deadcast's settings for this game (region,
  language, texture filter, sound). What changes the picture shows behind the
  menu at once.
- **Left Stick as D-Pad** swaps the two on a **Brick Pro**: the left stick acts
  as the d-pad, and the d-pad as the stick. Off, each is itself, as on the
  Dreamcast's pad; many games move with either, so there both seem to do the
  same. A **Brick** has no stick, and its row is **D-Pad as Stick**, for the
  games that need one.
- **The buttons** are by place, as on the Dreamcast's pad: the bottom one is
  its A. L1 and L2 are its L trigger, R1 and R2 its R. Select does nothing, as
  the Dreamcast's pad has none. All of it can be changed in **Controls > Button
  Mapping**, for the console or one game, turbo too.
- **Saves**: each game has a memory card (VMU) of its own in
  `Saves/Dreamcast`, and its save states are in `Saves/States/Dreamcast`, so
  Syncthing carries them. RomM's sync doesn't.
- **More than one disc**: a folder of the discs and an `.m3u`, as for the
  PlayStation, and **Disc** in the in-game menu.
- **Music plays on** into the game, which is quiet while it does, and **MENU +
  F1** opens the mini player, as in every console's games. SELECT
  and START open them in full from the in-game menu.
- **Performance** (MENU on the shelf, or X on a game) sets the CPU's speed.
  Overlays, ChaOS's shaders, Display Mode, cheats, rewind and achievements
  aren't for it.

The screen goes black for a moment before and after a game, as ChaOS makes way
for it. Deadcast draws with Vulkan, which the graphics driver TortOS uses hasn't
got, so ChaOS has a newer version of it, for the whole system since 2.9.6-test.
Deadcast's Recomp Store and Local
Multiplayer are left out: nothing goes online while a game runs, and the second
is made for another firmware.

### PICO-8 (ChaOS)

PICO-8 is Lexaloffle's fantasy console, and ChaOS runs the player's own copy:
nothing of it is in ChaOS. From a Lexaloffle account, download the Raspberry
Pi version, `pico-8_<version>_raspi.zip`, and put it in the card's `PICO-8`
folder (ChaOS Transfer has a **PICO-8** place, or use a card reader). At the
next start, or as soon as ChaOS Transfer's screen is left, ChaOS takes out the
two files it needs - `pico8_64`, the program for 64-bit ARM, and `pico8.dat`
- and the zip can go. Copying just those two works too. The folder has a
`README.txt` saying the same. A `pico8_64` that isn't the 64-bit ARM one (the
Windows, Mac or Linux download's) is refused, with that said in the log.

With both there, a **PICO-8** shelf appears after the other consoles. Its first
card is **Splore**, PICO-8's browser of shared carts, which needs Wi-Fi; the
carts it downloads and your favourites are kept by PICO-8 itself. Your own
carts, `.p8` and `.p8.png`, go in `Roms/PICO-8` (a plain `.png` there is not a
cart and is left off), and a `.p8.png` is its own cover. Play time and Recently
Played count carts as games; Splore isn't one.

It runs as a port does (`res/pico8/run.sh`): the whole device handed over,
Select + Start held to quit, Power to Resume, Close or Power Off. B and A are
PICO-8's O and X, Y and X are the same two again and so are L1 and R1; Start
and Select open its pause menu. MENU is ChaOS's, so MENU+X takes a screenshot
of the game, not of that menu. Its settings (`config.txt`), cart saves and
Splore's files are in `.userdata/brick/pico-8/`, where updates leave them, and
what it printed last is `.userdata/brick/pico-8/last.log`. Its screenshots
(F6 in its own terms) go to `Screenshots/PICO-8`.

Splore fetches carts with `wget`, and the Brick's is BusyBox's, which can't
speak https. `run.sh` puts a `wget` of ChaOS's first on PICO-8's path that
hands the call to curl with the certificates ChaOS keeps (spruceUI's approach),
and sets `use_wget 1` in PICO-8's `config.txt` before every start.

The shelf's menu has Games, Core, Sort By, Overlay and Rescan Folder: the
other picture rows, buttons, rewind and box art are the emulator's, and PICO-8
isn't run by it. An overlay of your own (a PNG in `Overlays/PICO-8`, the
screen's size, with a 768x768 window in the middle, where PICO-8 draws) is
drawn over PICO-8's own picture by a small helper `run.sh` loads into it
(`res/pico8/overlay.c`). PICO-8 can't save states: it's Lexaloffle's own
program, which has no way to hand its moment over.

### Ports (ChaOS)

The Ports shelf lists the scripts in `Roms/Ports/` - each port is one, with
its game's files in a folder beside it - and starting one hands it the whole
device: the launcher lets go of the screen, Muse pauses, and the idle emulator
is stopped, all of it put back when the port ends. A port is ended by Select
+ Start, as the whole of what it started (`plat_run_port`); the volume buttons
work throughout. Power doesn't end a port: a press freezes it (SIGSTOP to its
process group) and the launcher asks Resume, Close Port or Power Off in its
own panel,
drawn by SDL's software renderer into the framebuffer page on show
(`port_power_prompt`), with the pad grabbed so the answer never reaches the
port. Where that can't be drawn, the screen goes off instead, the next press
resumes, and power held three seconds powers off. A port that stops on a
library the Brick hasn't got says which.

The battery is watched while a port or PICO-8 runs, as it is in a game. Where
the dot would blink over a game, the port is frozen once and the same panel,
**Battery Almost Empty**, asks (with **Blinking Dot in Games** off it doesn't);
where a game would be saved and the Brick turned off, the port is asked to end
(SIGTERM, three seconds) and the Brick turns off. A port keeps its own saves:
what it hasn't saved by then is lost.

PortMaster's own files say what device a port is on and how to run it.
**MENU > Games > Get PortMaster** downloads them into `Roms/Ports/PortMaster/`, and
nothing about ports is on the card before that; the PortMaster card on the
Ports shelf then browses its catalog, installs ports with their runtimes and
libraries, and removes them, keeping their saves if asked. A copy already there with no `control.txt` is kept,
renamed `PortMaster.old-<time>`, not deleted. ChaOS's part is small:
`/bin/bash` and `/roms` in the system (PortMaster's standard places, so its
ports run unmodified), and `mod_ChaOS.txt`, put back into PortMaster's folder
before every port, which gives the Brick's screen (1024x768) and its pad, laid
out by position as an Xbox pad is. What a port prints is in
`.userdata/brick/ports/last.log`.

**Button Mapping for ports (ChaOS)**, in a port's X menu, is for ports set up
for PortMaster's button mapper, which play as if on a keyboard. It lists the
Brick's buttons with the key each one sends. A on a button opens a picture of
a keyboard to choose another, with a line under each key another button sends
already; Default is the port's own. The d-pad, and a Brick Pro's sticks, can be
the arrows, WASD, the keypad or the mouse at once, or a key for each direction.
It takes effect when the port is next started, and Reset to Default undoes all
of it. If a game has a controls screen of its own that can't tell two buttons
apart, give each its own key here first, then set them up in the game. Nothing
in PortMaster's folder or the port's is changed, so updating either keeps your
buttons. A port that doesn't use the mapper doesn't show it, and a few that
change their keys as they run can't have them set here.

**Fix Double Buttons**, in Button Mapping, is for a port where one press does
two things, or where the volume buttons press buttons in the game. Some ports
are set up for PortMaster's button mapper but read the pad themselves as well;
turned on, that port gets each button once, from its next start. If a stick or
a button then stops working, turn it off again. Need For Speed II SE has it on
already.


**Choosing a cover (ChaOS).** X on a game, then **Get Box Art** or **Replace
Box Art**, offers **Find Automatically** (the fetch above, for that game; for a port, the picture
in its own folder, and for a PICO-8 cart, the cart's own),
**Search LaunchBox** (the LaunchBox Games Database: type a name, choose the
game, then its box front, 3D box, cartridge or title screen; it has romhacks
and homebrew, and ChaOS Transfer has the same search under **Cover**; B stops a
search at any time),
**Search itch.io** (most new homebrew is published there, and libretro's
No-Intro-based collection has little of it: the console's itch.io list is read
onto the card the first time, from its tag feeds, and caught up once a day) and
**Use a Screenshot** (your own, MENU + X while playing; no network). The
candidates are shown one at a time - left and right to look, A to use one - and
the one chosen is written beside the old cover and renamed over it once whole.

**A cover from the phone (ChaOS).** In ChaOS Transfer, a game in a console's
folder has **Cover**: **Choose a picture** sends one from the phone (shrunk in
the browser to 640 pixels on the long side first), and **Use a link** has the
Brick fetch one over Wi-Fi - a picture's address, an itch.io game's page (the
cover its developer chose, from the page's data.json) or a Google Images result
(the picture it shows, from its imgurl). The Brick checks it is a picture,
writes it as the game's cover and shrinks it like any other.

**Adding a cover by hand.** Some games have no cover anywhere the fetch looks -
fan translations, homebrew, a dump no catalog lists. Put one in yourself over
ChaOS Transfer: open `Roms/<system>/.media/` in its file browser and upload a
PNG named exactly like the ROM file, with `.png` in place of its extension -
`Black Castle.gb` wants `Black Castle.png`. Box Art never overwrites a cover
that is already there, and Replace only swaps yours out when
libretro has a cover to put in its place. Keep it near 512 pixels on the long
side: a cover you add is drawn as it is and never resized, so a 2000-pixel scan
is decoded at full size whenever its card comes into view.

Pressing A on a game with an autosave does not start it, it continues it.

## Games (ChaOS)

**MENU > Games** is a page of its own, for the ways games and saves
reach the Brick, their box art and achievements, and **Organize Games** for
tidying them: Sort Mono & Color Games (Game Boy and Neo Geo Pocket), Multi-Disc
Games and Convert Discs to CHD. All but Organize Games need Wi-Fi.

**RomM** is a game library you run on your own computer or NAS
(https://romm.app): sign in, browse its games by console and download them onto
their shelves with RomM's covers, sync saves and save states for the games you
got from it (a state either side changed goes to the other; when both did, the
newer wins and the other is kept in `Saves/.romm-backup/States`), and
fetch BIOS files. A second sync with nothing new sends nothing.

**Remote Install** (on unless you turn it off; RomM 5.4 or later): **Install on
device** on RomM's page sends a game to the Brick. While the shelves are up and
Wi-Fi is on, the Brick looks for one about once a minute (every five minutes
once nobody has touched it for five), downloads it onto its shelf and tells RomM
how it went. The download runs beside whatever you are doing, with how far it is
at the top of the shelf (**B** there hides that, not the download), stops while a
game or a port plays and goes on after it. Turning Remote Install off, or
signing out, ends it.

With saves of a game in more than one of RomM's slots, the newest comes down.
A save deleted from the card stays deleted: RomM knows it was here, and sends it
again only once it changes there. To get one back, download it from RomM's own
page into `Saves/`, or look in `Saves/.romm-backup`.

**A newer save starts the game.** A game goes on where you left it, unless its
save came from another device since, through RomM, Syncthing or a copy onto the
card, or you saved in the game and the power went before you left it: then it
starts from that save, and says so. Where you had left it isn't
lost: until you leave the game it is in the in-game menu under **Load**, as
**Auto**, and a copy is kept in `Saves/.romm-backup/States`.

### Get Homebrew

New games for old consoles, from itch.io: NES, Master System, Game Boy,
Genesis, TurboGrafx-16, Game Gear, SNES, Game Boy Color, Game Boy Advance and
PICO-8. Its catalogue, game pages, content warnings and much of how it sorts
games into consoles follow [NextUI-Itchio-Pak](https://github.com/carroarmato0/NextUI-Itchio-Pak)
by Christophe Vanlancker.

| Row | |
|---|---|
| **Browse Games** | every console's games in one list (the number is how many) |
| **Manage Downloads** | what you've downloaded: check for updates, open, delete |
| **Content Warnings** | ask before showing a game with some tags |
| **itch.io Key** | for games you bought |
| **Refresh Game Lists** | read every console's list from itch.io again |
| **Clear Image Cache** | delete the covers and screenshots kept (they come back as they're shown) |

The first look reads each console's whole list from itch.io (a minute or two
for Game Boy, which has about 2,000), then only what's new, once a day. **B**
stops it and keeps what's read. It is the same list **Search itch.io** box art
uses. A game tagged for two consoles is shown once, under the more specific one,
in the pak's order: Game Boy Color, Game Boy, Game Boy Advance, NES, Genesis,
PICO-8, then the rest.

| In the list | |
|---|---|
| A | the game's page |
| X | Filter & Search: console, what's shown, the sort, the search |
| Y | search by title or author (empty clears it) |
| L1, R1 | the previous or next console (or all) |
| L2, R2 | the previous or next letter (A-Z, Z-A), else a page |
| Left, Right | a page |
| B | back |

- **Show**: All Games, Free, Paid, Owned (with a key: the games your account
  owns) or On This Brick. **Sort**: Popular (itch.io's own order), Newest (by
  the date each was published), A-Z, Z-A, or Downloaded First (updates and
  removed games first). Kept between visits.
- Each row has the console (when every console is shown) and a tag: **On
  Brick**, **Update**, **Removed**, **Owned**, or its price. Beside the list:
  the cover, the author, the price, the console and the game's itch.io tags.
- A list from before 2.6.0 has no dates: Newest puts those games after the
  dated ones until **Refresh Game Lists** reads them again.

| On a game's page | |
|---|---|
| A | download it (or again) |
| X | delete it from this Brick (its saves stay) |
| Y | a QR code of its itch.io page, to open on a phone |
| L1, R1 (Left, Right) | its cover and screenshots |
| Up, Down; L2, R2 | scroll the description; a page |
| B | back |

- The page shows the cover and screenshots, the author, what it costs (free,
  name your own price and what's suggested, a sale), whether it's on this
  Brick, its tags, and the description as itch.io has it.
- **Content Warnings**: a game tagged with one of a category's tags asks before
  its page shows. Adult Content, Heavy Themes and Drugs and Alcohol, each on
  or off; **Choose Tags** turns single tags off.
- A download picks the game's file for the Brick: a file with that console's
  extension first (a Game Boy game's Color version before its plain one, and a
  PICO-8 cart as a `.p8.png` before a `.p8`, as the pak chooses), then a zip,
  then a file named only by its label (itch.io often shows "My Game (GB Rom)",
  not a file name), which ChaOS identifies by its first bytes. A file for the
  web, another handheld, a manual, a map or a soundtrack comes last or not at
  all. When two files look equally right, it asks which.
- A zip is unpacked and its game taken out. The game is named for its title on
  itch.io, goes onto the shelf its bytes say (a Game Boy Color game found under
  Game Boy goes to Game Boy Color; a PICO-8 cart by its first line, or a
  picture 128 pixels wide), and gets its itch.io cover as box art.
- The same game on the card already, under any name (the same size and MD5),
  isn't kept twice: ChaOS says where you have it.
- **Manage Downloads**: **Check for Updates** asks itch.io about each game
  downloaded: a newer file shows **Update**, a game itch.io no longer has
  shows **Removed** (the game stays). A game downloaded before 2.6.0 has its
  file noted at its first check. A opens a game's page, X deletes it, and
  **Delete All** deletes them all; saves always stay.
- **itch.io Key**: for games you bought. Make a key on itch.io (Settings, API
  keys), then type it here or paste it on ChaOS Transfer's first page. It's
  checked with itch.io, kept in ChaOS's userdata (only ChaOS can read it) and
  never shown or logged. With a key, free games come through itch.io's API too.
- Without a key, free games download the way itch.io's Download button works.
  It's itch.io's web page, not an API, so a change there can stop it until
  ChaOS is updated.

### Multi-Disc Games

A game on more than one disc is one game on the shelf when it's a folder with
an `.m3u` (see Changing discs). Discs copied in loose aren't, so ChaOS looks
for them on the PlayStation and TurboGrafx-16 shelves: after ChaOS Transfer
sends anything, once a week, and the first time after the update that brings
this. If it finds any, it asks **Combine** or **Not Now** (remembered).

- Loose discs of one game (`Final Fantasy VII (USA) (Disc 1).chd`, `(Disc 2)`,
  `(Disc 3)`) go into a folder named for it (`Final Fantasy VII (USA)`), each
  `.cue` with the `.bin` files it names, and the folder gets
  `Final Fantasy VII (USA).m3u` listing them in disc order.
- A game's folder with its discs but no `.m3u` gets one, named for the folder.
- The save is copied to the name the game plays as now, and the first disc's
  save states, box art, favorite, play time and game info go with it.
- A disc is told by its name: *Disc 2*, *Disk 2 of 3*, *CD2*, *Disc B*. One disc
  alone, or two copies of the same disc (a USA and a Europe disc 1), are left
  alone, and so is a game whose folder name is already taken.
- **MENU > Games > Organize Games > Multi-Disc Games** lists them any time: A combines
  one, **Combine All** the lot.

### Syncthing

Syncthing (https://syncthing.net) keeps folders the same on your devices, over
your own network, with no server between them. It isn't in the image: **Get
Syncthing** downloads its own release for 64-bit ARM (about 13 MB) from GitHub,
checks it against the SHA-256 ChaOS has for that version, and turns it on. It
lives in `.userdata/brick/syncthing/` with its keys, settings and database, so
updates leave your pairings and folders as they were.

**Nothing runs while you play.** Starting a game, a port or a PICO-8 cart stops
Syncthing outright (SIGSTOP: no CPU at all) and it carries on when you're back
on the shelf, picking up what changed. Syncthing writes into temporary files
and renames them, so a stop never leaves half a file under a save's name. On
the shelf it runs at low priority on two cores at most.

**A save is sent as you leave the game**, a second or two after. Turn the Brick
off straight from a game and it first finishes sending to the devices that are
on, 15 seconds at most; **B** turns it off at once. With no other device on, it
doesn't wait.

The screen:

| Row | |
|---|---|
| **Syncthing** | on or off. On, it starts with ChaOS |
| **Web Page** | the address of Syncthing's own page, on port 8384; A shows it with the user (`chaos`) and the password ChaOS made. Everything the Brick's screen doesn't do is there: ignore patterns, file versioning, folders of your own |
| **This Brick** | its device ID, short; A shows all of it |
| *name* **wants to pair** | a device asking: A pairs and shares your folders with it, X ignores it |
| **Saves**, **Games**, **BIOS** | ChaOS's three folders - `Saves/` (saves and states), `Roms/` and `Bios/` - each on or off, then **Up to date**, **Syncing nn%**, or a count of problems. Saves is on from the start |
| *each paired device* | Connected or Not here; A forgets it |

A folder that's on is shared with every paired device. Their IDs are fixed
(`chaos-saves`, `chaos-roms`, `chaos-bios`), so two Bricks share each other's
with nothing to set up. Turning one off removes it from Syncthing only; the
files stay.

**Pairing with a computer.** Run Syncthing on the computer, on the same
network. There, **Add Remote Device** lists the Brick among the nearby devices:
pick it and save. The Brick shows *"<computer> wants to pair"* - A, then Pair.
The computer is then offered the Brick's folders and asks where to keep each.
ChaOS's saves are `Saves/<game>.srm`, one folder for every console, which is
how RetroArch keeps them when it isn't sorting saves into a folder per core;
to share them with RetroArch, point the Saves folder there. Save states are in
`Saves/States/<console>/` with their pictures, so they go with the saves, to
another ChaOS device ready to load (a state loads only in the emulator that
made it, so RetroArch can't use them, and leaves them be). Until 2.7.3 they
were in `.userdata/shared/.tortos/`; the first start of 2.7.3 moved them,
never over a file already there.

Turning on **Games** shares all of `Roms/`, which can be many gigabytes, and
ChaOS asks first. Games that arrive are on their shelves after **Rescan
Folder** or the next start. Syncthing's log is `.userdata/brick/syncthing/syncthing.log`.
