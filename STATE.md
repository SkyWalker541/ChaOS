# Where ChaOS stands

Read this, CLAUDE.md, and the newest entries of the engineering log before
starting. The log is on the maintainer's computer only (CLAUDE.md, "Reports
and the engineering log"): when this session can't reach it - the computer
not linked - ask the maintainer to link it or attach the log before work it
bears on, and don't start that work from this file alone.

Bring this file up to date before ending a session, in place: it says what
is true now, not a history (the log keeps that).

*Updated 2027-01-01.*

## On track

**Where it is (2027-01-01, 19:05): Public 2.9.6 and Pre-Release 2.9.8-test are published, by him.** Public has everything but the Brick Pro's Home
button, which Pre-Release adds and which nobody has tried on a Pro that we know of. Next: **2.9.9-test, on
`wip/wallpaper`** (2027-01-02, asked for): Appearance > Glow and Wallpaper (home shelf alone, its own Brightness, `Wallpapers/` on the card, 15 of
ChaOS's own, for any theme), UI CRT Filter (crtfilter.h: over every launcher frame by `plat_over_hook`, never a game's; all of it set in steps that were each tried), F1 or F2 to the base menu in a game's menus and in Muse, Lore and the mini player, and the SuperGrafx fix.
**The menus are grouped** (05:47, his yes at 06:00): pages in one table (sys_menu.c, PAGES and HOME), 8 rows at most, a page never for one row; a game's menu has
Screenshots, Display and Controls pages. Renamed: Games (was ROM Management), Menu Glass, LED Lights, Stick Settings, Auto Power Off, Sort Mono & Color Games, Get Box Art.
**UI CRT Filter in games** (06:10): over the whole screen with a game's menus, a port's power menu and the mini player, each on or off with its own corners; never the game.
**Test image 12 is with him** (09:45), from his tests of image 11: the glow round a menu is painted round it alone (ui_panel_glow: half of all a tall menu painted, under the menu), no fixed 8 ms after each frame (frame_pace), the
discs asked about only where there can be some (every pause waited over 0.1 s for Diatom's sound), the game's picture from Diatom's file, the overlay kept between pauses. To read on his card: `its menu ready in`, `frames:` with the filter and a
wallpaper (60 wanted; 48 to 58 on image 11), its `ms of CPU each`. Not separately reviewed yet. Test image 11 (09:10), for timings too: **In-game menus are in Menu Color** (08:22), not the console's: menu_tint, which every panel that can open over a game asks (menu-lint holds them to it);
a console's own menu on its shelf keeps the console's color (asked him). **Speed** (08:23), from his card's log: the shelf under a menu is kept (shelf_kept), the filter's picture made ahead and one kept per corners
(crt_ahead, crt_over), whole screens shared over three cores (hands_rows: Dreamcast's menus, the picture read at a pause), the drawer's blur, the clock let down only once the menu is up (gm_rest_tick). **Separately reviewed**, with
Controls, switches and F1/F2: its seven points fixed but one, harmless (a setting changed may wait for a picture being made). To read on his card: `game: its menu ready in`, `game: let go on in`, `drawer: open`, `dreamcast: the menu was up`, `frames:`. Test image 10: UI CRT Filter > In Ebooks (08:09), off to begin with: a book's own pages (ebooks, a read-along book's words) have no filter unless it is on (CRT_READING). Test image 9: **A page keeps its rows** (07:27, 07:28): UI CRT Filter shut to one row at Off and read as a level back. Its switch is a row of its own on its page
now (Filter, Style, Customize, Dark Corners, In Games; Appearance only opens it), and a row with nothing to do as the others are set stays, dim: every console's Shader page, Dreamcast's,
a light's page, Transition Speed, Show Shelf Name, Aspect Shape. `steady_check` (check-menu-keys) and pages_ck (check-menus) hold every settings page to it. Test image 8: a screenshot (MENU + X) is what is on the screen, UI CRT Filter too (07:19), marked in the PNG (shots_filtered) so the viewer doesn't filter it twice;
Take Screenshot in a game's menu stays the game alone, its shader and overlay in it (07:20, 07:22). Test image 7: Image 6 had no filter anywhere in Dreamcast (a launcher of its own, `--dreamcast`, that never read the filter's settings) nor on popups over a running
game, any system's or port's: both fixed, `check-crtpaths`. A setting the in-game menus use must be read before `dc_run` in main() too.
**F1 and F2 in the main menu** (06:53): to its first page, as in a game's, no longer out to the shelves (the website says shelves). TortOS Cyan is gone from Menu Color (the website's swatches have it). **Switches** (06:51): the word, full or hollow.
**Controls** (06:34): the device drawn with every button named, 13 pages, the chosen line's buttons lit (hw_device, which Button Test draws with; controls.c).
At release: every menu path on the website and in README (ROM Management, Lights, Glass, Sticks, Controls, About), webshots.py's rows, the website (Appearance, the buttons table, the Beetle SuperGrafx credit and shelf table) and README's Home line. Then what players report,
bugs first. What he found in 2.9.6's draft
(17:02, 17:09) and what it was:
- **A game that froze and wouldn't close:** the game's own pause. His saved state in the same core: its clock stands until START. Beside SELECT, START went
  to the game with MENU down; letting go of MENU opened the menu, and Continue went back to a paused game. That START came from a slip on MENU + SELECT
  is the likely reading, not shown: presses aren't logged. START is hidden while MENU is down now (Diatom 0.9.41).
- **Found on the way, fixed, not what he saw:** a button could stay down after the pad's queue ran over, and presses were lost while a volume key was held.
- **And:** a time kept as `plat_now_ms() | 1` was a millisecond ahead half the time, and asked about in the same millisecond read as 49 days ago: a
  MENU + F1 could be dropped, a Dreamcast game told to stop could be ended at once, a port frozen with the screen off could power off on a tap. ms_mark now.
- **Music lost its list:** B from Now Playing went to the top menu. It goes to the genre, composer, playlist, songs or album it came from, on the song.
- **A blank cover in the mini player:** an empty square while Muse had no answer. A card now, until the picture comes. Which song it was isn't known.

- **The Home button is a commit of its own** (`The Brick Pro's Home button`, and any fix to it): it is what `main` doesn't have.
  Its four (his, 15:34): Go Home, Mini Player, Fast Forward, Nothing. Diatom 0.9.40 is in both: without SETHOME its Home does nothing.
- **Reflective LCD's makers:** Prashant Vaibhav said yes; the credits say "inspired by the work of", his word. Keep it at that.
- **Its next, proposed:** GameMaker ports that save in `gamedata` inside the port's folder: their saves into Saves/Ports, a change of its own.
- **Only a Brick can say:** Home in a game, a port and Dreamcast; Glass's speed in Dreamcast; the ten screen tests.
- **First on a Brick, in this order:** Light Test (the order, the colors and the 5 V are read from
  TrimUI's kernel, never seen lit); lights in a game, in Dreamcast, charging, off again; a GBA game with
  Reflective LCD (`shade: Reflective LCD ... ms`, about 6 wanted, it was 11.7 to 17.8) and its Shadow
  Direction; the CRT with Curvature; other ports and Dreamcast since image 4; how the sticks' start
  feels; Songs by title.
- **Only a Brick can say** whether plat_port_opaque_keep can undo a page flip the GPU had already
  queued (a port stopped for 4 ms, once a reset): a port that flashes an old picture as it starts.
- **Known, left:** PT SkyWalker541's settings have no range in the file (a number of a billion
  written by hand overflows); Smooth on a 480-line PlayStation picture is about a frame's 10 ms at worst.
- GitHub's check-armhf failed once (ceae0b9): its sound check ran dry on a busy machine, in every
  go; passed on the next two commits.

**GLASS (2027-01-01, his word at 09:20 and 09:22): on `wip/glass`, from `wip/after-2.9.6`; test image 7 of
2.9.7-test. Not in either draft.** Appearance > Glass, Off to begin with, five plastics: see-through menus over what is
behind them, blurred once as a menu opens. An option beside today's look, never instead of it. **His plan, if it runs smooth on a
Brick: Glass is the next Pre-Release's item, and Lights moves to Public.** Neither is done until he says.
- **Painted a frame** (screenfuls, counted here): menus 3.3, were 5.3; in a game 2.1, were 3.8; the systems 2.6, were 2.1; games
  2.3, were 1.8. Off, 72 screens are the same to the pixel as before it.
- **Only a Brick can say it is smooth.** Once Glass has been on, the log has `frames: glass, a menu: 60.0 a second, N of 1200
  late` and the same for no glass, and `glass: what is behind a menu, ready in N ms`.
- **Test image 11 (14:29, his):** Muse's and Lore's own **Glass** switch (on: Appearance's; off: their Colors), the reader's own (off to begin
  with; of the book's paper, whatever Appearance has), headings in the rows' own letters but in Pixel Burst, the circuit traces gone, and Menu
  Color seen on the menu as it is chosen (it kept the color it opened with).
  **And in it (14:40, 14:43):** every shelf a color of its own (check-shelfcolors; twelve changed, cards with them by tools/recolorcards.py; the
  lights' "Each Console's" follows by itself), the lights, the stick pages and Glass credited, and his rule: **a book's words are only ever in the
  reader's own fonts (Eric's four, the player's choice), never the theme's.** The Y menu, bars and Chapters may be.
- **Test image 10 (13:22, his):** image 9 had Muse and Lore in separate panes, the art in none, and Now Playing small: each page is **one
  window** now, its parts marked off by thin lines, and Now Playing's cover is larger and in the middle (with Glass only).
  **An open ebook is an e-reader (13:29):** its page, Y options and Chapters are flat and in the reader's Colors, never Glass; "Match Muse & Lore"
  is their Colors setting. Lists, audiobooks and a read-along book's words keep Glass.
- **Test image 9 (12:02 to 12:37, his):** Glass in Muse and Lore and a pixel cut of it for Pixel Burst; the List's title in the
  List's letters; Show Game Count (Appearance > Shelves); every arrow and word inside its bubble and on its middle (check-bubbles);
  **Lights in Appearance**; the Controls page brought up to date, and kept so with each test and release, as the website is (CLAUDE.md, all three).
- **The lights light on his Brick Pro (image 8):** PD11 wasn't on, and our driver took it to be. Each stick's four are at the corners, in the
  order top left, bottom left, bottom right, top right (his eyes). Said of one stick: the other is taken to be the same. **Both drafts'
  Lights have neither fix: 2.9.7-test has to be made again before it is published.**
- **His log of image 7:** shelves with Glass 60.2 a second, menus 60, its blur 40 to 74 ms once as a menu opens; one page at 40, taken to
  be Lights (1,100 lines a frame; the device is painted once now).
- **Left:** Dreamcast's menu (a process of its own) keeps the usual look; the see-through cartridges of the mockup aren't made.
- **Next after image 9 (his, 2027-01-01, 12:20): Screen Test made over, for the Brick and the Brick Pro's own screens** (each
  one's panel, size and timings; what a player looks for: dead or stuck pixels, backlight bleed, banding, gamma, tearing, edges).
- **Waiting for his word:** Reflective LCD out of the drafts until its authors answer, or not; what the Home button does; whether
  2.9.5's list is right. Licenses put right on the work branches (Diatom's added files MPL-2.0, as it is): neither draft has that.

**THE MAINTAINER'S LIST (2026-12-31, 15:39), for the next chats.** His rules
for it: bugs first, then easiest to hardest; LEDs and the new shaders and
overlays are asked for a lot. His numbers kept in [ ]. What the code says was
read the same day; "not known" means not looked into yet. First of all: his word on
2.9.7-test's image 2, then its draft, and Public 2.9.5's if he says so.

**His word (2026-12-31, 15:53 and 16:01):** image 2 works. Finish all of this
list, then make new drafts of 2.9.7-test and Public 2.9.5; he tests them and
publishes. 2.9.6-test's new shaders go to Public. Only the slider mutes.
[6]'s files are on his computer, Downloads/TrimUI-Brick-LCD-1.2.1 2: a shader and an
overlay that need each other are kept together, any other may be mixed with
what ChaOS ships; his readme isn't shipped. [13] waits until [14] is in.

*Bugs*
- [11b] **DONE here (src/stickcal.h, check-stickcal), not on a Brick.** **Calibrate Sticks moves on while the stick is still held** (sticks_screen,
  main.c): a push held 0.6 s moves to the next step, which sees the same stick
  still pushed. He wants a button press for every step, and the same in
  anything like it. (The code's note: a thumb on a stick has none spare for A;
  the other hand's d-pad side, or let go and then A, are ways.)
- [10] **DONE here, not on a Brick** (usbrole's charge_light: the AXP717's CHGLED,
  register 0x70, by hand while the port feeds; power.c: never "charging" on the Brick's own 5 V).
  If the light still comes on, it isn't on that pin. **The charging light comes on with a USB-C headphone adapter in**: only
  charging should light it. docs/guide.md (Audio) says it as a fact today
  ("lights green while one is in"): change it with the fix. Likely the power
  chip seeing the 5 V the Brick itself gives the adapter: not shown. Look too
  at whether the battery reads as charging then.
- [5] **DONE here, not on a Brick** (btplayer says which headset takes no volume, bluealsa
  then turns the sound down itself: games, Muse, ports, Dreamcast; R1 on a connected one in Bluetooth is Volume Fix, for
  one it can't tell of; check-btvol). His log is still worth having. **A Logitech G Astro A50 Gen 5 over Bluetooth: mute does nothing, volume
  stuck at full** (a player; his Buds 4 Pro are right). Both go only to the
  headset's own absolute volume (bt_volume_follow, btvol_set): one that
  doesn't take it hears no change. Needs a level of our own in the sound for
  such a headset, in games, Muse, ports and Dreamcast, never two in series.
  Ask for the player's log: whether `audio: ... volume` lines are there.
- [8, 9] **BUILT here, never on a Brick**: both trees have the port, its drivers (patch 0062, PLASTRON_REV p9) wait
  to be asked, System Settings > Top USB-C Port asks (usb.top, **off to begin with**: nothing tells a plug is in,
  so on is 5 V for good, its cost not measured). Found in the same code: a port's 5 V was let go of once for two
  holds, so a DAC put in a second time may have had no power; fixed in it. **A USB-C DAC works in the bottom port, not the top** (a player; it did
  in the top one on NextUI Redux, he says). **Cause:** the top port is the second
  host (ehci1, ohci1), its 5 V switched by PL8 (TrimUI's Brick 1.1.1 tree); plastron's
  tree and kernel settings have neither.
- [16] **The website's Buttons section is out of date** (his, 15:48): fix with the
  next releases, Public and Pre-Release. Go through every tab against the code,
  not only the guide. Seen missing: mute, F1 + F2's lock under Anywhere,
  PICO-8 (START and SELECT) and Dreamcast's buttons (L1/L2, R1/R2, the stick). The
  Brick's own MENU > Controls page is to say the same, and the guide. Public
  2.9.5 keeps the slider as the drawer, so its table does too; it changes with [4].

- [19] **Saves, States, Favorites and Recently Played looked gone after 2.9.7-test
  image 2** (his, 16:34): **nothing was lost on the card seen, and nothing found that
  could.** His Brick Pro's card, read 2026-12-31: made new 2026-12-26, no favorite in its
  database nor a trace of a deleted one, its states all from that day, its ports' saves of
  2026-12-26 to 28 still there. He thinks he had the other card in mind (16:41); that one
  not seen. New checks keep it so: check-testimage (the image's copy onto a card) and
  check-keep (the launcher's starts, ended or cut off).
- [20] **DONE here, not on a Brick.** **Muse's Songs list isn't alphabetical** (his, 16:30). Only that list
  changes: playing order, albums and playlists stay as they are.

*Changes, easiest first*
- [12] **Dropped (his, 15:48):** MENU + F2 isn't needed, MENU + SELECT saves and
  closes already.
- [1] **DONE here, not on a Brick.** **Dreamcast's in-game menu the same as the other consoles'**: only what is
  Deadcast's own stays in Options. game_menu hides Display, Shader, Overlay,
  Cheats and Achievements for it; Shader (now in Options) comes out to its own
  row and page. Overlay and Display only if Deadcast can do them.
- [7] **DONE here, not on a Brick.** **"Dark Mode" becomes "Colors" for Muse and Lore**, with the reader's
  (Night, Dusk, Amber, Sepia: RS_COLORS_LIST) beside the light one and ours,
  which gets a name that says what it is (**Charcoal**, his yes, 15:48). The reader
  keeps its own choice, "Match Lore" first. A saved Dark Mode carries over.
  Every screen of Muse and Lore, the drawer and the locked screen in each.
- [21] **DONE here, not on a Brick.** **The letter popup of the game lists in every Muse and Lore list** where
  it makes sense (his, 16:30): lists in alphabetical order, not an album's tracks or a queue.
  On image 3 it was the full screen's size in the mini player and off its middle (his, 19:03): half the size
  there, and in the middle of its own list everywhere. Goes in image 4.
- [4] **DONE here, not on a Brick.** **The slider is mute again, as TortOS had it; the mini player (the drawer)
  opens and closes with MENU + F1.** Told to him: a slider left down is a
  muted Brick after the update, so say it on screen and in the notes; F1
  rewinds in a game, so MENU + F1 must not; F1+F2 still locks in Muse; it
  stays out of ports and PICO-8. The slider's place is truth at start-up, wake
  and after a game. **His answers (15:48):** the volume still goes down to zero as
  it does; with the slider on mute, any volume press shows a popup saying the
  mute switch is on, turn it off first (in games, Muse, ports, PICO-8 and
  Dreamcast too). Read as: only the slider mutes, Volume Up + Down no longer
  does; confirm it with him. Guide, website, README and tutorial text name
  the slider. Undoes part of 2.9.4 and 2.9.6-test.
- [11a] **DONE here, not on a Brick** (System Settings > Sticks: a page a stick, his word 16:52 and 16:56, MCON's app the goal: dead zone, full push and response to the percent, drawn live; round, where it was each way by itself; games, Dreamcast, and but for the response ports. Starts at 8%, full at 97%, Precise 2, his 17:46 to 17:49: the Pro's sticks are Hall effect, low, short; ask how it feels, and for a picture of MCON's own page). **Dead zone for each stick, its own setting beside Calibrate Sticks**
  (Brick Pro only). Today the games' is a fixed eighth (Diatom port/brick.c)
  and the menus' is half; ports and Dreamcast take theirs from sticks.cfg's
  ranges. One setting for all of them.
- [2] **DONE here, not on a Brick.** **Dreamcast: the strength of Scanlines and of the Grille, to set.**
- [3] **DONE here, not on a Brick** (2026-12-31: every one faster, the same picture to the bit where it was ours before, check-shaders-same and check-crts-same; PT's only its settings). **Every shader made for the Bricks: 1024 x 768, the PowerVR GPU, the same
  in all three.** Go through each one there is, and each new one. Each looked
  at at the size it is really drawn at (Dreamcast's Scanlines drew nothing at
  its 480 rows, and pictures made at 768 hid it), at every console's own
  height, with its cost on a Brick. **And (his, 16:47): every setting a shader's author
  meant players to change has a row in the Shader menu; its inner ones don't.** Credit, licence, and whether ChaOS changed
  it, for each (CREDITS.md, the website, the file itself). Diatom loads two
  cores that aren't for commercial use: no GPL shader in it.
- [6] **Overlays by Electrical_Ride7461 (Reddit), with permission to use and
  change them, credited.** His files (1.2.1, NextUI's) looked at 2026-12-31: seven overlays,
  his own art, framing Integer's picture (GB and GBC 800x720, GBA 960x640); six carry
  Nintendo's names, the maintainer's call, told to him. **His shaders can't be used:**
  they are slot's "Authentic" (pvaibhav/slot, GPL-3.0), itself adapted from
  Harlequin's gameboy shader (GPL-3.0-or-later): slot's licenses/shaders.txt says so, and no GPL shader
  goes in Diatom. **DONE here, not on a Brick:** Reflective LCD (Diatom shaders/reflect), our own
  code drawing his six screens, side by side with his within 2 of 255 a pixel on average; choosing his overlay
  brings its screen and leaving it puts the player's shader back. His readme isn't shipped.
  **Before a release, the maintainer's word:** his shaders were read to match them, and the colors
  and response numbers are theirs, rounded; slot (Prashant Vaibhav) and Harlequin are
  GPL-3.0. **Prashant Vaibhav said yes (2027-01-01); Harlequin is written to and not heard from.** hi-ban, Pokefan531 (the colors' response), TWB64,
  PixelShift and BGB are credited now; Pokefan531's license wasn't looked at (the page wouldn't open). **Settled by him (2027-01-01): it ships, noted as heavily inspired by the originals** (CREDITS.md, the guide, the website, Diatom's THIRD-PARTY.md). If either author objects, it comes out.
  His log (19:47): 11.7 to 17.8 ms on GBA, a game at 51.9 of 59.7: made over, 2.2 times less work. Shadow Direction added (his, 19:51).
- [15] **DONE here, not on a Brick** (Button Test again 2027-01-01, on Lights' picture of the device, his idea; image 6). **Button Test and Calibrate Sticks as good-looking as the rest.** With
  [13]'s: only the buttons this device has (already so for L3 and R3, on the
  Pro alone), and the Pro's Home button added. His: this one is what keeps
  Pre-Release ahead of Public. Ask: do 2.9.6-test's new shaders go to Public then?
- [14] **DONE here, not on a Brick.** **Lights** (System Settings > Lights, **off to begin with**): twelve
  styles, each part its own effect, colors, speed and brightness, Colors from the menu or the shelf's console,
  In Games, Alerts, Light Test. src/lights.c has the settings, src/lightfx.h the effects, shared with our own
  kernel module (dist/brick/plastron/source/brick-leds.c, built by tools/build-brick-leds.sh: again whenever
  either of its two sources changes, check-brickleds says so). None of spruce's or TrimUI's code.
  **Direction** (his, 2027-01-01, as CRKD's): a stick's ring in one color, the side it is pushed to in another.
  It needs the ring's four lights to be top, right, bottom, left, as read from TrimUI's kernel: Light Test shows it.
  A still light costs nothing; a moving one some 10 us, 30 times a second, in the kernel, in games too
  unless In Games is Off: **to tell him.** GitHub issue 9 asks for it.
- [13] **The Brick Pro's Home button** (below the volume keys; the other Bricks
  have none): ideas only, to talk about. His first: quick stick LED colours,
  Breathing, lights that follow the stick. Its pin is found (PH18, in TrimUI's trimui_inputd; patch 0063)
  and Button Test shows it; it does nothing else yet. What it is for: after [14].

- [17] **DONE here, not on a Brick.** **Whisper Mode's longer range for everyone, the row gone** (his yes, 16:20):
  the same ladder with 8 rungs under it, 28 for 20. Each card's saved level +8 once, and a
  Bluetooth headset's share kept for the old rungs, the new ones under them.
- [18] **DONE here, not on a Brick.** **Screenshots with the game's shader and overlay** (his, 16:20; not if it
  causes trouble): find which way of taking one strips them.

- [22] **DONE here, not live** (the site is `main`'s): pages instead of one long scroll, a Brick Pro
  page, a Pre-Release page for 2.9.7-test, a page a feature, older releases folded; every old link
  still opens its place, and with no script it is the one page it was. Its text is Public 2.9.5's.
  To do with the draft: 2.9.5's line in Updates, and the Pre-Release page if that changes.

*Known and left (separate reviews, 2026-12-31):* MENU held over 0.4 s as the player opens in
Dreamcast: the next MENU tap may do nothing, the one after does. A stale /tmp/chaos-btvol word;
a hub that also charges reads as battery (power_from); the mixer names "EXT=mode" and
"A2DP Mode" not seen on a Brick.

- [23] **BIOMASS: Growth** (his, 18:33; PortMaster has it, 32-bit, GameMaker on the old gmloader):
  runs here through tools/gl32 with the files off his card (title, intro, walking, jumping), and on his Pro
  drew and had sound 20 s in, closed by him. Image 3 (his, 19:08): the HUD, text and sound, the rest black, though his screenshot had the whole room.
  **A bug of ours, every port's, fixed, and seen right on his Brick Pro with image 4 (19:33; other ports and Dreamcast still to try):** the display blends fb0 by its alpha, the
  screenshot leaves alpha out. The launcher makes the layer opaque before a port (plat_port_opaque), and
  ChaOS's SDL then lights the screen (FBIOBLANK, res/ports/sdl2/0006), which has the kernel put the layer back as it
  was made. So no port had it opaque. plat_port_opaque_keep sets it again as the port runs, Dreamcast too;
  check-drawer. The log says `no longer opaque, and is again`. Public 2.9.4 has the bug. The room is dark by design all the same
  (the developer's own screenshots). 199 calls
  a frame on the title, 444 on average with play, over the 130 to 400 measured before, so speed is
  the thing to read on a Brick; and its first room is nearly black by design. His three GMLoaderNext tries
  can't work: the game has only 32-bit code, and the 32-bit loader he added wants libzip.so.4.
- [24] Proposed: **GameMaker ports' saves in Saves/Ports.** They save into `gamedata` (GMLOADER_SAVEDIR),
  beside the game's own data, which run.sh's list of save folders leaves out, so Syncthing doesn't carry them.

The plain Brick's L1 and R1 are the outer shoulders, as Button Test draws them (his, 18:41).

Suggested as releases: 2.9.8-test the bugs, [1], [7], [4] and [11a];
then the shaders and overlays, [2], [3], [6]; then [15], [14], [13].

Say this at the start of a chat, and come back to it when the talk wanders
(CLAUDE.md, "Keep the work on track"). Bugs and the released versions first,
new features after. Kept short and true: change it as each step is done.

**Now (2026-12-31, 14:10): 2.9.6-test and Public 2.9.4 are out (20:16).** He
found two bugs in 2.9.6-test on his Brick Pro, fixed on `wip/after-2.9.6`,
**2.9.7-test, test image 2 with him** (it takes image 1's place):
- Dreamcast's Shader row went round by itself and couldn't be left on Off: the
  Pro's sticks overflowed the pad's queue while the game was drawn again, and
  the d-pad's letting go was lost. Any slow launcher screen on a Pro could do
  it. **Public 2.9.4 has it too**, on Dreamcast's Show FPS and Texture Filter:
  whether Public gets a 2.9.5 for it is his to say.
- Dreamcast's plain Scanlines drew no lines at 480 rows, only dimmed.
- Found by the review: Muse's settings card could hold a direction on, on any
  Brick. Fixed.
- Power in a Dreamcast game didn't turn the Brick off: it went back into the
  game with its menu up (his, 21:39). Every Brick, 2.9.5-test on and **Public
  2.9.4 too**; Auto Off and an empty battery the same. Fixed, with a check
  (`tools/dcoff-check.sh`). Beside it: a Dreamcast game that can't start was
  tried again at every start. Fixed.
- Left, small: a Dreamcast game killed as it quits on power isn't gone back
  into; power in its first seconds, before Deadcast answers, isn't heard.
- Next: his word on image 2, then 2.9.7-test's draft, and Public 2.9.5's if he
  wants it, on his OK.

**Was (2026-12-26, 20:00): both drafts are on GitHub, on his word (19:04): Pre-Release
2.9.6-test (`testing`, from `wip/shaders`) and Public 2.9.4 (`main`, from
`wip/public-2.9.4`).** He tries them and publishes, Pre-Release first. Test
image 15 was never made: the drafts take its place.
- **Public is 2.9.4, not 2.9.5**: a test build counts as one less, so 2.9.5
  would tie 2.9.6-test.
- **Public 2.9.4 is all of 2.9.6-test but the new shader styles** (Soft CRT,
  Bright CRT, Smooth, Sharp Pixels, LCD Grid, Dot, Dreamcast's), which he asked
  for to keep Pre-Release ahead. Dreamcast and Convert Discs to CHD go Public
  with it, by "Public and Pre-Release get everything unless he says otherwise";
  he hasn't said Dreamcast by name, so he was told. It has Diatom 0.9.37 and
  Deadcast as in image 14; Pre-Release has 0.9.38.
- **Never on a Brick:** mute's and a screenshot's popups over ports, PICO-8 and
  Dreamcast (log: "a popup, on a layer of its own", or "no popups over it:"),
  the new shaders and their speed (Smooth on PlayStation most), PICO-8's START
  and SELECT, the jumps in Muse's and Lore's lists. His answer on image 14
  isn't in yet beyond mute and screenshots looking right.
- Next: his results; then publish on his word; then the old steps below.

**Was (2026-12-25): the next Pre-Release, 2.9.6-test (his word), on branch
`wip/next-2.9.6`** (which is `wip/pre-2.9.5`, 2.9.5-test and the credits).
**Test image 13 tried (2026-12-26, 16:46): "This all looks good for the tests."**
He then asked for all of this in 2.9.6: popups that don't match, ebooks in Lore
with autoread and TortOS's Tidy names "to work with our current Muse/Lore setup",
the three small fixes, and crt-lottes-fast's round corners.
**Test image 14: those.** Mute's and a screenshot's popup, and the shelf's
notice, in the menus' look; Corner Round shown on a flat screen; an album of
repeated numbers by file name, MusicBrainz asked again, no cover into a renamed
album's old folder; ebooks (`Books/`, `lore_text_screen`, src/readstyle.*,
res/fonts/reading); Tidy names from tags (src/hare.c), with playlists following
renames (`pl_follow`). Clashes settled here, told to him: Singles is no album to
Tidy names, Music/Playlists is refused, ebooks aren't in the drawer, his gold
corner only once there is an ebook. To look at on a Brick: reading speed and
smoothness of autoread, a long book's opening time, Tidy names on a copy of an
album, a shader corner in a game. ChaOS Installer's count
of what is on a card leaves out Books (cards.rs): for its next version.
Then, on his word, 2.9.6-test's draft.

**Test image 12 tried (2026-12-26, 14:41): "it works"**, on his Brick Pro:
Button Mapping in Need For Speed II SE (nine buttons, the port's list
unchanged), AM2R, Mina the Hollower and PortMaster as before, the headphones
again after a restart, GBC, power off clean. Not tried on it: PICO-8 (Pico
World Race is still the picture), Find Automatically for a cart, music on the
headset for more than some seconds. Since it, only a log line changed (run.sh). Next: his
word on drafting 2.9.6-test.
**Public and Pre-Release get everything worked on, unless he says otherwise**
(his word, 2026-12-26); Pre-Release still first, and neither without his OK.
2.9.5-test "seems OK right now" on
his Brick Pro, and no player's report on either release yet. In this order:
  1. **A wired USB-C headset's microphone is heard in it: fixed here**, not on
     a Brick (Known bugs, first).
  2. **Whisper Mode** (Night Mode's new name; its setting still volume.night)
     and **Dark Mode for Muse and Lore: built here** (one switch in both's
     Settings and MENU, "muse.dark", off to begin with), not on a Brick.
  3. **Aspect Shape for NES and SNES (Square Pixels): built here**, with Diatom
     0.9.35 (chaos-diatom `wip/square-0.9.35`, 0.9.37 now), not on a Brick. Diatom has a mode
     "square" for it rather than the cores' own options, so it works in a
     paused game at once. Tried with the real cores: SNES 878x768 also in its
     double-width mode, NES by the lines the crop leaves. Found on the way and
     fixed in it: Crop Overscan changed over three seconds into a game left the
     picture stretched until the game ended. Known, as before: a SNES game that
     turns on 239 lines is drawn in 224's shape, at Aspect too.
  4. **The slider: Muse's and Lore's drawer** (his word, 2026-12-25, 18:50 to
     19:28, after trying Control Center in image 2; all of that is gone but
     mute, which is Volume Up and Down together). While a game plays, the
     slider down slides a small Muse or Lore over it, paused and blurred; up,
     the game goes on. For choosing what plays and playing it: no Settings, X
     menus, artwork, keyboard or read-along words. **Where the switch is says
     whether it is there**, at power on and for a game started with it down
     too. Not in the in-game menu, where SELECT and START open Muse and Lore in
     full; leaving that menu with the switch down opens it. Not in Dreamcast,
     ports or PICO-8, which stop the music. src/drawer.*, mini_* in main.c: the
     same screens, on a page of its size (cl_page, cl_show, VW, VH).
  5. **More menu colors** (his, 19:09): twelve more, with White, Black and
     Transparent, which is no border and the menu as solid as ever.
  The **glitch** as the drawer closed was two black frames before the game went
  on: it goes on from its own last picture now, and from its menu too when
  nothing there changed how it looks. **Image 3 still flashed a bit as the
  drawer closed** (his, 2026-12-26). Found in the code: Diatom took its own last
  page for the one on the panel, and wiped page 0 to black while it could be the
  one showing. Diatom 0.9.36 asks the display engine; the launcher's black frames
  are gone from every way back to a game, and it lets its last flip land (50 ms)
  before RESUME. In test images 4 and 5, not seen on a Brick. The card's log says which
  page was showing ("the panel was on page N"; -1 is not known).
  **All of it separately reviewed.** Test image 1 had 1 to 3, image 2 Control
  Center; image 3 had 1 to 5; image 4 the flash fix; image 5 that and
  the box art fix (Known bugs); image 6 those and Find Automatically for ports:
  **"Everything works on it" (his, 2026-12-26, 08:19).** Next: his word to draft
  2.9.6-test. (Test image 7 is the GPU driver trial, on `wip/gpu119-all`.)
  Nothing of 2.9.6 has been on a Brick but image 2's drawer; the log's newest
  entry says what to try first. (45a4bbc and e829dd5 lack the attribution
  trailer: add it as they are picked onto `testing`.)

  Known, never on a Brick (it has three pages): Diatom with fewer than three
  pages, or a refused pan, wipes the page it draws in at every frame.

**Was (2026-12-23): six priority areas, for Public and Pre-Release both**
(the maintainer: "All of this should be considered priority"; a new chat;
he has players' findings and his own for each, asked for before any
diagnosis). Branch `wip/fixes-2.9.3`, from `testing` at 2.9.2-test.
Published: Public 2.9.0 (`main`), Pre-Release 2.9.2-test (2026-12-19).
**One test image at the end, not one per area** (the maintainer, 2026-12-23
16:38: "run through all of these issues before we make a draft for me to
test"): each fix waits on its work branch; dist/brick (Diatom, the launcher),
CHAOS_VERSION and the image are done once, when all six are.
The order (agreed 2026-12-23): PT, cover art, the update notice, RomM (first
if anyone lost a save), PortMaster, languages; new shaders after all six.
**All six are done here and separately reviewed; test image 1 of 2.9.3-test
is made (2026-12-24). Next: he tries it on a Brick. Then his word on testing.**

**Standing (the maintainer, 2026-12-25): all the credits go out in every
release from now on**, Public and Pre-Release (CLAUDE.md, Before a release;
`make check-credits`). The website, README and `CREDITS.md` on `main` have them
(d779917); this branch has them for the next Pre-Release, and Public's next
release has them from `main`. 2.9.5-test's card names Deadcast and Flycast
already; 2.9.3's has no Dreamcast.

**Release notes no longer say Dreamcast games may be slow or not run** (the
maintainer, 2026-12-25): not in any later notes either. 32-bit ports keep
their "experimental" line.

**Both releases are out (2026-12-25): Public 2.9.3 at 08:50, Pre-Release
2.9.5-test at 09:38.**

**Before that (2026-12-25, 09:00): Public 2.9.3 is published** (`main` 03a71a7) and on
the website. **Pre-Release 2.9.5-test** (`testing`, with all of test image 5)
is his to publish once drafted; its build failed three times on check-armhf's
real-time sound, which has more goes now (on `testing`; `main` needs it too). He didn't say how image 5 went on his Brick: ask, and look at a log.
Next after it: what players report on the two.

**Before that (2026-12-25, after 07:00): test image 5 of 2.9.5-test was with him**
(`wip/pre-2.9.5` e5c2054, all of GitHub's checks passed). On image 4 he found,
and image 5 changes, none of it seen on a Brick yet:
  1. **After one Dreamcast game no other started until a restart** ("the
     driver couldn't be changed"). The Vulkan driver turned the GPU's runtime
     power off twice as it left (kernel.log: pm_runtime_get_sync -13). Fixed
     in it (tools/deadcast/gpu-km.patch), with a check in gpu119-check.sh.
  2. **The menu lagged**: 408 MHz, and its panel drawn anew each time. The log
     now says how many pictures the menu showed and the CPU time of each.
  3. **The squelch was still there**: image 4's early release was used up by
     the silence before the start-up sound. It starts from that sound now.
  ZyperOS (looked at 2026-12-25: source, branches, issues) has no fix for the
  Brick Pro's idle noise; ChaOS's amplifier gate goes further. It runs the
  1.19 GPU driver for its whole system, so it never changes drivers: an idea
  for ChaOS (Proposed), as the change costs seconds and was this bug.

**Before that (2026-12-25, 06:10): test image 4 of 2.9.5-test was with him**
(`wip/pre-2.9.5` c536995, all of GitHub's checks passed). He tried the draft
on his Brick Pro: Dreamcast plays, and six things were wrong, all changed here
and none yet seen on a Brick:
  1. The squelch on the Dreamcast's title screen, at a game's first start. The
     game sends exact silence there for about 6 s (measured), so the draft's
     `silence()` filter was the wrong answer and is gone. The likely cause is
     the amplifier's 1.5 s hold after the start-up sound: it is 0.1 s for that
     first load alone. `last.log` ends with the amplifier's `amp_stats`; if
     he still hears it, that is where to look.
  2. One stick row: Left Stick as D-Pad swaps the stick and the d-pad (D-Pad
     as Stick on a Brick). Select does nothing.
  3. The menu opening and Quit: a page is written before it is shown, and the
     launcher keeps the screen from Quit on ("Saving...").
  4. Show FPS and Texture Filter show behind the menu at once (REDRAW).
**The 2.9.5-test draft on GitHub hasn't these: not to be published.** On his
word: a new release commit on `testing` (the notes' line on Select changes),
and he deletes the old draft first. Public 2.9.3 is as below.

**Before that (2026-12-25, 02:15), on his word (01:33: "make drafts for both ... I
will test and release if they are good"):**
  1. **2.9.5-test is drafted** (`testing` 884f380; its files' sums and notes
     looked at). The same as test image 3 but CREDITS.md and this file. He
     gave no results for image 3: Dreamcast's menu, the squelch and Convert
     Discs have not been seen on a Brick by anyone here.
  2. **Public 2.9.3 is on `main` (03a71a7), its checks passed, but it is NOT
     drafted**: release.yml makes none while one of its version exists, and
     the old draft (of 8990ca5, 2026-12-24 22:26 his time, without the Lore,
     Diatom and states fixes) can't be deleted by a Claude session (GitHub
     answers 403 for releases). He deletes it, then the release workflow is
     run again on `main` (Actions > release > Run workflow, or `gh run
     rerun`). **The old draft must not be published.** Publishing a draft is
     likely his to do as well, for the same 403.
  3. Diatom 0.9.34 is on its `main` (8bc8bb6) and `testing` (35d34e4).
  4. check-armhf's sound part at 48000 Hz failed on GitHub a third time (the
     same commit passed in another run at the same minute, and on the rerun):
     To watch. It costs a release run a quarter of an hour each time.
  5. On a test image a newer Deadcast at .userdata/<device>/deadcast/deadcast
     on the card is run instead: **take one off his card when a fix goes into
     an image.**

**His word (the maintainer, 2026-12-24 20:05), after test image 5: "OK,
everything looks good, lets move to a new chat, add the additional items for
pre-release, to keep it ahead, then release both Public and Pre-release".**
So, in the new chat, in this order:
  1. On a branch from this one, for Pre-Release alone: the menus' gradient
     border and Dreamcast through Deadcast (both under Proposed). Reviewed
     separately, and tried by him in a test image: neither has been on a Brick.
  2. Public is this branch as image 5 had it (8932243, and the notes and the
     one check after it), without those two. Pre-Release is the same and those
     two. The branches keep their own histories: cherry-pick, never merge.
     Diatom's `wip/pt-speed-0.9.33` goes to its own branches with them.
  3. Versions: Public 2.9.3 and Pre-Release 2.9.5-test (suggested, his to
     say). 2.9.4-test would tie Public 2.9.3 and be refused.
  4. "Before a release" in CLAUDE.md for each: upstream looked at, README, the
     website's list, notes, full checks. Then the two drafts, which he
     publishes or has published. Ask him whether 32-bit ports may be named in
     the notes: until now he wanted that quiet until he had tested them.
He didn't go through image 5's list point by point: a port's screenshot and
artwork found online are not known to have been tried one by one.

**Where it stands (2026-12-24, 19:00): test image 5 of 2.9.3-test is sent
(8932243); it takes the place of image 4, which he hadn't tried.** Since
image 1: old ports, the quick MENU, Notifications, RomM's games in the
background, PortMaster and 32-bit ports; new in 5: items 2 to 4. Next:
  1. His results with image 5, items 2 to 4 below and: MENU just after a start with Bluetooth on;
     Wi-Fi and Bluetooth off and on; AM2R or Need for Speed II SE reinstalled
     in PortMaster; Syncthing's notice and B; a game sent from RomM's page with
     another played meanwhile; Notifications.
  2. **Done (his "Looks good"), in test image 5:** what ports are told
     (mod_ChaOS.txt, run.sh; check-portenv): ChaOS's own version, not
     Buildroot's; "TrimUI Brick", not sun50iw10; a133plus on both; and
     fboEnable:false for Minecraft Java as it starts.
  3. **Physical Media's icons: his second set is in** (2026-12-24, this
     branch; not on a Brick): all 14 shelves, cut by tools/cutmedia.py
     and framed by tools/genmediacards.py; Muse, Lore, Favorites and Recently
     Played as they were. His Dreamcast disc is cut too and waits for its
     shelf (Proposed: Dreamcast through Deadcast, which he means to do soon;
     after the bugs). In the next test image, with 2.
  4. **Muse, Lore and screenshots** (he asked, 2026-12-24 18:04 and 18:14;
     built on this branch, separately reviewed (one must-fix, a port's
     screenshot read the wrong page, and seven others, all fixed), not on a
     Brick): Cover Flow on Classic's light page
     as an iPod's, a cover turning over to its songs (cl_flow_screen; the
     shelf's dark row gone); **Change Artwork** on X for albums, songs and
     books (src/artfind.c, check-artfind; found online, by name, on the card,
     or the original); the panel never blank, Settings' rows as the lists',
     Lore's Covers called Cover Flow. **MENU + X everywhere**: shelves, menus,
     Muse, Lore, Get Homebrew (Screenshots/ChaOS/...) and ports
     (Screenshots/Ports/<port>; PICO-8 too). Shuffle all is there already
     (Shuffle Songs). To try on a Brick: MusicBrainz and Open Library for
     real, a port's screenshot (the page on show, a click in its sound), the
     turn's smoothness.
  **What goes where (his word, 18:04):** all of this and the icons in both
  Public and Pre-Release; then Deadcast, in a new chat, puts Pre-Release ahead
  of Public. The drafts still wait for his tests and his word.
  - To watch: check-armhf's sound part has now failed twice on GitHub (2174e4e
    at 22050 Hz, 7c0b1d9 at 48000 Hz, and 44100 needed more than one go), both
    commits that changed no sound code; 8932243, the same code, passed. Here:
    six runs of six pass, three with the machine kept busy, but one quiet run
    needed a second go ("waited a second for room"). Unexplained. It runs in an
    emulator, so it may be only that; listen for gaps in a 32-bit port's sound
    on a Brick, and look at chaos-snd32's waiting before calling it the check.
  1. **PT shader: fixed, on chaos-diatom `wip/pt-speed-0.9.33`** (Diatom
     0.9.33, 4822130; separately reviewed, no fault in the shader, its check
     mended; in dist/brick here, not on a Brick). His report: PT was
     quicker than lcd3x before Aspect and Stretch, now slower. Pre-Release
     only: 0.9.32's last step (Integer's picture scaled to the screen) was
     plain C at -O2 and cost more than PT itself. Now by hand for the Brick's
     vector unit, the same bytes. Instructions a frame, counted under qemu:
     GB at Aspect 52.5M to 23.2M (lcd3x 32.8M), GBA at Stretch 61.1M to 25.9M
     (lcd3x 39.3M); Integer (16 to 18M) untouched. check-ptneon. To read on a
     Brick: `shade: PT ... ms average` at Aspect and Stretch, against lcd3x's.
     Possible next, not done: PT's own drawing by hand too, about 20% less
     again at every mode (tried, the same bytes on the sizes tried; 200 lines).
  2. **Cover art: fixed here, both releases had it** (4f04677, c41c0d0; not on a
     Brick, dist/brick/tortos.elf not rebuilt; the separate review to be done
     with the launcher's other fixes). Box Art asks again for a download that
     failed (src/artscrape.c); Search LaunchBox asks with a colon too for a
     file name's " - ", both listed, and its results show short console names, with the chosen
     game's whole title and console in the footer (a tester's two reports).
     To try on a Brick: "RayCrisis - Series Termination" as its file is named
     (LaunchBox's own answer not seen here). Muse's Album Art giving up after
     three failures is Public's only; 2.9.2-test has its fix.
  3. **The odd update notice: fixed here, both releases had it** (8d0c675; not
     on a Brick; the separate review with the launcher's batch, a must for
     update code). A tester's "The download didn't match", then it worked:
     the file came whole and damaged, on the card or in memory. Reproduced
     with a stand-in download. Now fetched again by itself, once, in both
     update paths. It helps updates made from the release that has it, not
     the update to that release. Seen on the way, not reported, not changed:
     "Preparing ChaOS X" goes when the download is ready and nothing on the
     shelf says it waits to be installed; the notice says 0% while Updates
     says "connecting".
  4. **RomM: two bugs found and fixed here, both releases have them**
     (2026-12-24; not on a Brick; the launcher's review still to be done for
     these). His findings were blank, so ChaOS was run against a real RomM
     5.5.2 with 820 games on 108 consoles. (a) **No cover ever came**, nor box
     art for a downloaded game: RomM ends each cover's address with a date with
     a space in it, and curl refuses that. (b) **Over 64 consoles on the
     server, ChaOS's could all be cut off**: no games at all. Right there:
     pairing, 702 games in one list, 33 downloads byte for byte (awkward
     names, two discs, a zip), BIOS, saves and states both ways between two
     cards. The server ran without RomM's own web front and mod_zip. RomM 4 not
     tried this time.
     **Players' reports (2026-12-24): reproduced, then fixed here at his word
     ("yes" to all five). Every one is in Public 2.9.0 and 2.9.2-test both.**
     Tried on real RomM 5.5.2 and 4.9.2 servers. Not on a Brick.
     - *Games shows Famicom 0 and Disk System 0, nothing else:* the 64 cut,
       (b) above. Consoles with no games are left out now.
     - *RomM can't install a game on the Brick:* added, "Remote Install" on
       RomM's page, on by default, RomM 5.4 and later. The shelves ask RomM
       once a minute, every five when left alone; never during a game.
     - *Sync does everything again:* states told apart by their bytes; a
       message only for what moves; a library set up again on RomM matched
       again, and a save never sent by a number that isn't known to be that
       game's (its name or its bytes). On RomM 4.9 states come down (they
       never did) and another device's is kept before it is replaced.
     - *A save from another device, then ChaOS's own resume:* a .srm newer
       than the resume and not the one it was made with starts the game, said
       on screen; the resume is kept in Saves/.romm-backup/States and is
       Load > Auto until the game is left (src/resumepick.c).
     - *PlayStation, a save in the game after a resume (FF IX sticks):*
       ChaOS's core notes the cards in the state, so a state load is no longer
       a new card to the game; players' states still load, and older ChaOS
       loads these (tools/pcsx). Likely FF IX's fault, not proven.
     - *Syncthing:* power off waits for the save to go, 15 s at most, any
       button skips it; it finds a save as the game ends.
     - **Known, left:** RomM dates a save by its arrival, so the Brick played
       last can start from the other's older save (its own resume is kept).
       After a power cut a game that writes its battery RAM all the time (some
       NES cartridges) starts from that save, not the resume. A state kept in
       .romm-backup has no menu to put it back: in Proposed.
  5. **PortMaster: done here, both releases had it** (2026-12-23; not on a
     Brick; the separate review with the launcher's batch). His word: a full
     fix, the library pack may go, spruce's set may be used with credit.
     - *Libraries.* PortMaster brings ports and runtimes and one library; the
       rest it expects of the system. ChaOS guessed each port's and fetched it
       from a pack of nine: gone, code, workflow and files, and cleaned off
       cards (src/cleanup.c). Now 149 libraries, a font, stat and rsync are in
       the root (dist/brick/portset, tools/build-portset.sh, about Ubuntu
       20.04's own; none of spruce's files, whose license is non-commercial).
       Loaded for real under qemu: 193 of the catalog's ports lacked one
       before, 33 after, most of those optional parts or their runtime's.
       check-portset, and again in chaos-image.sh against the real root.
     - *Mina the Hollower* (black): ChaOS's SDL answers SDL_GetWindowWMInfo
       (res/ports/sdl2/0010).
     - *Brick Pro sticks:* mod_ChaOS.txt told ports there were none, and
       PortMaster's probe doesn't believe the pad: 45 ports weren't offered
       (Hyper Light Drifter, Nuclear Throne...). check-portenv.
     - *Console:* /dev/tty0 and tty1 go nowhere for ports not on Weston.
     - **The release's update is the full one**, its root about 100 MB to
       download, from 60. The "portlibs" release on GitHub stays until no one
       is on 2.9.2-test or before: those fetch from it.
     - **The kernel** (PLASTRON_REV p8, patch 0061, settings alone; the
       Brick's too now, where it was TortOS's own, which stays as
       ImageSafe.lz4, the fallback kernel): a runtime is mounted, not unpacked
       (0.25 s; old copies taken off once); compressed swap in memory while a
       port runs, 3/8 of it (src/portsys.c: sizes measured, half of it never
       ended a port too big and stood still); old ARM instructions emulated.
       Tried in a virtual machine: this kernel, ChaOS's root, an exFAT card.
       **Not on a Brick, and it is the kernel: the first start on each device
       is the test that matters.** An update to it is the full, image one.
     - *Smaller:* the screen's layer opaque while a port runs (black with
       sound?); a game asking the room on the read-only system is told the
       card's; GNU find, grep, tar, sha256sum on ports' path; .NET has real
       languages; an older PortMaster is told it is a Brick.
     - **32-bit ports (206 in the catalog, none ran).** tools/build-armhf.sh:
       Ubuntu 20.04's 32-bit libraries, ChaOS's SDL2 and ALSA, and two pairs
       of ChaOS's own: tools/gl32, a 32-bit libEGL and libGLESv2 that pass each
       call to a 64-bit helper on the real driver, and tools/snd32, the sound,
       to the default every port plays to. 7 MB. No script changed and
       no wrapper: a 32-bit program finds it all where it looks. 186 are
       GameMaker games on one loader: nine free ones drew right here (a PC's
       driver, their pictures looked at), four ran on ChaOS's kernel in the
       virtual machine (frames counted, not looked at), two of them by run.sh
       and PortMaster's own scripts. OpenGL ES 2 alone. For the
       14 PC games on box86 (Super Meat Boy, Braid, Shovel Knight):
       SDL2_mixer, SDL2_ttf, Vorbis and Ogg, which box86 opens by name and no
       scan of the ports showed (2026-12-24); a small PC program plays and
       writes through two ports' own box86 here, and stopped without them.
       The games themselves not tried, their data isn't free; nor the two
       Serious Sams, Nox and the two Need for Speeds.
       **Said nowhere public (README, website, release notes) until the
       maintainer has played some on a Brick and says so** (2026-12-24).
       Speed on the Brick isn't known: 130 to 400 calls a frame, 2 to 10
       waited for.
     - **Separate review of the kernel, ports and 32-bit work: done**
       (2026-12-24): two must-fix, seven should-fix, all fixed, each that can
       be with a check that fails without it (not the late sound answer, the
       failed reopening or the swap left by a crash; the last tried in the
       virtual machine). Its fixes were not reviewed again. Licenses, decided
       (the maintainer, 2026-12-24): the four pieces of ChaOS's that load
       inside games (gl32's and snd32's 32-bit halves, chaos-alsafix,
       chaos-follow) stay GPL, with written permission to load in any;
       libjbig stays, with its license and source.
     - Known not to work, said plainly: Wizznic and Yatka's MIDI
       (libreadline.so.7), Wargus (Boost 1.67), YKnytt (Mono's own).
     - To play on a Brick, with sound: Gone Fishing, Celeste Classic,
       Doukutsu-rs, a Godot port, one with a headset (CLAUDE.md), and Ship of
       Harkinian, Half-Life (its menu), Mina; on a Pro, a twin-stick port;
       32-bit ones: Estigma and Overgun (free), then one he owns.
  6. **Languages in names: done on this branch (2026-12-24). Reviewed.**
     A tester, on 2.9.2-test: Japanese missing, and Cyrillic letters outside
     Russian's. A line was drawn in one font, so what it lacked was blank;
     Public has no Cyrillic either. Now src/names.c puts a line together from
     the menu's own letters and Noto Sans's (res/fonts/names, in the root's
     /usr/share/chaos/fonts), joined and ordered by HarfBuzz and FriBidi (the
     ports' set has them), all opened the first time a name needs them.
     Every living script tried, right to left too; a box for what no font
     has. Everywhere: shelves, made-up cards, Muse, Lore's pages, RomM,
     notices, Pixel Burst. Wrapping and cuts at whole characters, Japanese
     and Chinese between any two by their rules. English screens the same
     pixel for pixel (89 compared), but a word too long for a made-up card
     goes on to the next line rather than off its edge. Image 15 MB bigger,
     and an update over Wi-Fi. Not on a Brick yet: to look at there, a
     Japanese and a Ukrainian album in Muse, and how a long list of them
     scrolls. To review with the batch.
     Not in it: colour emoji (a box); names sorted by each language's own
     order; old MP3s whose tags are in a national code page (they say
     Latin-1 and show as "Ìåñòî"): in Proposed if one is reported; menus in
     other languages (GitHub issue 6), a larger job.
**To try with test image 1:** the first start on each device (a new kernel); a
game resumed and left; PT against lcd3x at Aspect and Stretch; RomM's Games,
Remote Install, Sync twice; a save made on another device; FF IX, a save in
the game after a resume; power off from a game with Syncthing on; Japanese and
Ukrainian names; the ports in (5), with sound.
**He tried image 1 (2026-12-24, his logs and card read):** it starts, and
AM2R, Need For Speed II SE (32-bit), both Zeldas and Ship of Harkinian drew;
AM2R's and NFS's sound was playing. None of what follows is new in image 1.
- *Quake 3, GTA Vice City didn't start* ("Argument list too long"): scripts
  that don't read mod_ChaOS.txt get PortMaster's 460 KB pad list in one
  variable. 157 of 328 ports of January 2024, one in today's catalog and
  GTA's own. **Fixed here** (res/ports/run.sh), to go in image 2.
- *Old ports' saves deleted at each start* (found on the way; 65 ports of
  January 2024, none today): the script deletes its home folder and links the
  port's own there, and the card holds no links. **Fixed here**
  (res/ports/bin/ln binds it; what was there is kept in ports/home-kept).
  Both in check-portold. To be separately reviewed: it is saves.
- *Half-Life didn't start*: 2023's library files beside the new port's, which
  loads those first. Moved aside on his card, and it runs (his word); run.sh
  does it by itself now, only for Half-Life and only where the new are there.
- *TMNT in the corner, slanted pictures.* A window smaller than the screen
  fills it now, in its own shape (SDL patch 0011). The GPU's driver lays out
  wrong a compressed texture made empty and filled after, at about half of all
  sizes: measured on his Brick Pro (a test port, "ChaOS GPU Test", still on
  his card); the same patch makes it with its data, which it gets right.
  check-portfit. A 32-bit game with a smaller window still sits in the corner:
  gl32 has no glBlitFramebuffer.
- *Undertale in the corner*: his is the 2023 box86 one, which draws 640x480
  whatever its window; today's is a 64-bit build. To reinstall.
- **Known, older:** PortMaster's bind_directories doesn't carry Saves/Ports'
  bind with it, so today's VVVVVV, OpenTyrian and Block Attack, which link
  their whole folder, don't save into Saves/Ports.
- *From image 2's review, small, not done:* the texture fix should refuse a
  format other than the texture's own, and is off with CHAOS_FIT=0 too;
  textures filled only in parts stay slanted; empty folders in home-kept.
- **Image 2 on his Brick Pro (2026-12-24): "everything seems good now".** GTA
  Vice City starts, draws and plays sound; TMNT fills the screen; AM2R has its
  own saves again; Half-Life runs. Quake 3 not started on it (no log).
  **Open, cause not known:** TMNT's list of game modes took no input once
  (image 2, first run), the title before it did; it works in a later run with
  nothing changed here. Not the A/B layout (his word: the list was on screen).
  Suspected, not shown: a Brick Pro stick read as held, which that menu looks
  at every frame. If it comes back: "ChaOS Pad Test", on his card's Ports, at
  that moment, and the logs before another port runs.
  For him to decide: whether ports' default stays Xbox.
**Left from the reviews, known:** the whole-system update's one retry was
driven by hand, no automatic check; long Japanese chapters in Lore lay out
slowly; gl32 copies whole vertex buffers.
**Decided (the maintainer, 2026-12-24):** the closed graphics driver and Wi-Fi
firmware stay in ChaOS and are credited (CREDITS.md, THIRD-PARTY-LICENSES.md).
**Version numbers, to settle with him before a release:** a test build
counts as its X.Y.Z less one, so Public 2.9.1 would tie 2.9.2-test, and
Public 2.9.2 would tie a 2.9.3-test (Names and branches, CLAUDE.md).
**Paused:** screenshots of Classic he asked for (2026-12-19), not
made; Cover Flow with Classic's top bar and the old looks' dead code.

**Was (2026-12-19): 2.9.2-test pushed to `testing` for its draft** (his
word: "make this the pre-release", with notes of everything since the last
Pre-Release, ppy and Aquilus credited in the notes and CREDITS.md).
release.yml drafts it; he publishes it, on GitHub or by "publish 2.9.2-test".
Gates: the four ports played with sound on image 7 or 8 (his answer);
upstream TortOS v2.3.0 and Diatom tortos-v2.0.0 still the newest; full
`make check` passed but check-wifilock, which failed once under the full
run's load and passed alone three times (a timing check, untouched here:
noted in Known bugs); dist/brick/tortos.elf built from the release's
source. Diatom 0.9.32 to a new chaos-diatom `testing` (his answer). Not
measured on a Brick yet, for Public: PT's frame time at Aspect and Stretch.

**Was (2026-12-18): battery drain and power, on `wip/battery-2.9.2`, for
the next Pre-Release, 2.9.2-test** (the maintainer: bugs first, measure
before changing anything; nothing to main or testing, no draft, without his
word). Public 2.9.0 is published; the 2.8.17-test draft is superseded (his
to delete). 2.9.2-test, not 2.9.1-test, which ranks as 2.9.0 and ties it;
every card on 2.9.0 takes it. Step 1, done: a read-only baseline kit, "ChaOS
Power Baseline" (ChaOS-Private's `Battery/`, with `powerbaseline.py`, which
reads a run), tried here in BusyBox ash and bash against made-up sysfs; not
on a Brick. Step 2, his: the kit on a Brick and a Pro through the protocol
in Known bugs, "Battery drain: suspects". Step 3: fix what the numbers
show, suspects first, by test image (2.9.2-test-image1 on), each with its
checks and the separate review.
**Image 1 (2026-12-18, e09186b; Diatom 0.9.31, chaos-diatom
`wip/battery-0.9.31` 5e2b02a, from `wip/bugs-0.9.30`, which is what 2.9.0
ships): suspects 1 and 3 fixed** (his word, without waiting for the kit's
numbers): the plain Brick lets the codec go between games as the Pro does;
a frozen port's raised floor rests at the device's own until it goes on;
a game at Performance rests the same in its menu. CHAOS_VERSION 2.9.2-test
on the branch only. The kit now reads Wi-Fi's power save too (iw, then
iwconfig; "unknown" when neither is there). To try on a Brick: sound at a
game's start and end and in Muse, no pop (plain Brick); `cpu: floor`
lines in chaos.log at a port's freeze and Resume and at a game's menu
(Performance), and with the heavy CRT look turned on there in Auto; then
the kit's 10-minute runs (the kit as `ChaOS Power Baseline.zip`, unzipped
into Roms/Ports: the script and its folder with `wifips`, a read-only
nl80211 reader of Wi-Fi's power save, as the Brick has neither iw nor
iwconfig; it says what cfg80211 holds, not whether the XR829 dozes). The separate review: one fix taken (that last
case kept 1800 MHz), none left that must be fixed; to time once on a
Brick, a large PlayStation state saved from the menu at Performance (now at
the rested floor), and a game's menu opening (up to 125 ms for the queue,
as on the Pro). Next, after his word: Wi-Fi
power save, if the kit says it is off and the driver takes it.

**Was (2026-12-17): the Brick Pro's kernel for the squelch, on
`wip/pro-kernel`** (from wip/bugs-2.8.16; pushed, not drafted). 36be893, the
fallback kernel (boot.scr counts starts in RTC GP7, the launcher clears it
once it has run 20 s, two starts that never got there boot ImageProSafe.lz4,
the p4 kernel, and a safe start sets the count to 1 so the next tries the new
one; PLASTRON_REV p5); dee8cce, kernel patch 0060 (the speaker amp on only
while sound is queued; the speaker's 6 dB gain trim); ef91273 and b22d557,
the separate review's two passes (blocking, fixed: the updater read only
boot.scr's first 4 KB, so a p5 card's Wi-Fi full updates would have said
"Needs ChaOS Installer"; it reads 16 KB and the script names root-update at
its top). Test image 1
(ChaOS-v2.8.16-test-image1) for the maintainer's Pro and a Brick. Next: his
listening and boot tests (Known bugs 4 has the list); then, if it holds, the
ports' quiet gate taken back (step 3), and the drafts redone with it. The
2.8.13 / 2.8.16-test drafts below wait on this ("the squelch on a Pro before
Public goes out").

**Was (2026-12-16 15:50): drafting Public 2.8.13 and 2.8.16-test** (the
maintainer, 15:39: "fix the items that are still open, and draft the
releases"). The review's should-fix done: the boot mends Wi-Fi first
(--wifi-mend from launch.sh), the Pro's speaker let go after 2 s and only
with a plugin that knows it, Pixel Burst lines take the face missing fewer
letters (Pre-Release). Release commits f2869b7 (wip/public-2.8.13) and
the last on wip/bugs-2.8.16, launchers rebuilt here (0 warnings). main and
testing fast-forwarded to them once GitHub's checks pass, which drafts
both. He tries them (the list under 3 below) and publishes 2.8.13 first;
the squelch on a Pro before Public goes out. chaos-diatom main to
wip/bugs-0.9.30: still at his word.

**Was (2026-12-16 15:25): the 2026-12-16 batch, all five done and checked
here, on wip branches, pushed; not drafted.** chaos `wip/bugs-2.8.16`
(Pre-Release 2.8.16-test), `wip/public-2.8.13` (Public 2.8.13: the same
tree but the pixel font, main's own release files kept; a worktree here),
chaos-diatom `wip/bugs-0.9.30` (0.9.30, in both chaos branches' dist/brick).
Known bugs, "The batch of 2026-12-16", has each. Left before the drafts:
1. **The separate review: done (15:27), blocking found and fixed**
   (b570a1b, 892bc5f; Public f4c5baa): CI red (wificonf-live needs root,
   "wifi:" in no log group, three Pixel Burst hints over at 30, now 28);
   the Wi-Fi mend kept SAE beside a key, so an old file's network was
   dropped at the next save (now WPA2 only there), and wrote the card
   every time (now only when mending). 2.8.12's menu_motion and PICO-8's
   switch: no defect. **Should-fix, still open:** (a) boot's wifi_on
   (sd/brick/launch.sh, and pixel2's) starts the supplicant before any
   mend: an upgraded player with a broken file has no Wi-Fi at boot until
   they switch it off and on; (b) the squelch gate closes and reopens the
   speaker around sound effects more than 1 s apart, in the port's sound
   thread: listen for pops and clipped starts on the Pro; sound.sh says
   "let go" even with an older plugin; (c) Pixel Burst headings (Tiny5)
   still box Japanese, Chinese and Korean, and a body line with one letter
   Galmuri lacks goes wholly to Tiny5 (ui_font_for): the stand-in should be
   taken only when it has the letter, headings falling back to Galmuri.
   Nits: a failed DISC answer keeps the last session's disc (known_game);
   290 transparent pixels in MUSE.png have colour; a password holding " and
   # joins WPA2 only. GitHub's checks on the fixes not yet seen.
2. The release commits: CHAOS_VERSION 2.8.16-test and 2.8.13, each
   branch's dist/brick/tortos.elf rebuilt at it (the recipe: the sysroot
   fixture, mk/cross.mk, as brick-build.yml), last on its branch, notes in
   the body (release.yml takes them).
3. The maintainer on a Brick and a Pro: the Ports rule (Gone Fishing,
   Celeste Classic, Doukutsu-rs with the power menu then Resume, a Godot
   port, one with a headset), PortMaster's menus and a port's load on the
   Pro for the squelch, two PlayStation multi-disc games one after another
   (Disc row in both), a RetroAchievements game then the profile, Wi-Fi
   joining, Physical Media and Pixel Burst on screen.
4. On his word: main to wip/public-2.8.13 and testing to wip/bugs-2.8.16
   (fast-forwards? main's yes; testing's: wip/bugs-2.8.16 is from
   wip/bugs-2.8.14, itself testing plus three commits, so yes), drafting
   both; chaos-diatom main to wip/bugs-0.9.30.

**Was (2026-12-12 06:50): Public 2.8.12 and 2.8.15-test drafted**, on
his word (06:30: "when github is done with its checks, as long as it
succeeds"). main dd1b604 and testing 1cedae4, both fast-forwards from the
work branches after GitHub's checks passed and brick-build.yml found both
launchers their source's, byte for byte. release.yml built both, 7 files
each, the notes their release commits'. He publishes on GitHub: 2.8.12
first, then 2.8.15-test; the website deploys with 2.8.12.
In them: the shelf MENU's highlight over List view (every shelf), PICO-8's
Left Stick as D-Pad on the Brick Pro (a switch on the PICO-8 shelf's MENU,
off to begin with), the maintainer's new Recently Played clock (Fancy
Pants, and Physical Media in 2.8.15-test), and in 2.8.15-test Physical
Media without the systems' names.
- **Not done: the separate review** (CLAUDE.md step 5, menu_draw is
  shared code): the reviewer stopped at the account's weekly usage limit
  (resets 2026-12-16). He chose to draft without it.
- **Not yet seen on a Brick:** PICO-8's Left Stick as D-Pad off and on (a
  cart and Splore), the PICO-8 shelf's MENU in List view, the new clock.

**Was staged for the next Pre-Release** (in 2.8.15-test now) (on `wip/bugs-2.8.14`, after 2.8.14-test
was published at 04:39): the website's download counts (d9a4db5, already on
main and the site) and Physical Media without the name under the systems
(9dcced0, the maintainer's idea, 05:24; sample sent, not yet seen on a
Brick).

**Now (2026-12-12 04:45): both drafted again, both published by him, 04:37 and 04:39.**
The first drafts (main 7a3ba48, testing 0940f19) had a later commit's
message as their notes; he deleted them, and they were drafted again from
main c4a3e1d and testing 9d798ba, each ending in its release commit.
release.yml now refuses a draft from any other commit (ef10f50/bafc8ae).
On his word ("I am ready to release both", 04:01). release.yml built both drafts, 7 files
each, base 2.3.0+p4: v2.8.11 (Public) and v2.8.14-test. The website holds
until 2.8.11 is published (pages.yml's hold job). He publishes on GitHub:
2.8.11 first, then 2.8.14-test, and deletes the old drafts (v2.8.13-test,
v2.8.8-test, v2.8.6-test, v2.8.4-test, v2.8.3-test, v2.8.2-test1,
v2.8.1-test2, v2.8.1-test1). The follow plugin stays the tried build (no
answer to the question; the safe choice). Not yet moved, waiting for his
word: chaos-diatom `main` to `wip/pause-audio` (0.9.29, the build shipped),
chaos-installer's CLAUDE.md wording (`wip/brick-pro-public`).
The assembly, for the record:
- `wip/public-2.8.11` (from main ea99a4e): the whole 2.8.14 tree as
  Public's (2f8e623; main's pages.yml and release-published.yml kept, no
  STATE.md), the Brick Pro rules for Public (15e5241: a Pro takes a Public
  release from CHAOS_PRO_PUBLIC "2.8.11" on, through ChaOS Wire too;
  check-pro-detect requires Pro Detect in Public from 2.8.11; CLAUDE.md),
  the website, README and guide (76325bf: a "now supported" banner, a Brick
  Pro section with Calibrate Sticks and Button Test screens), Update
  Channels no longer offering Pre-Release as the Pro's (1eb3947), and
  "ChaOS 2.8.11" (cada54c, launcher 065520e3... rebuilt here).
- `wip/bugs-2.8.14`: the same rules (f2c4092), **Physical Media** (2fe9e9f:
  the maintainer's 14 system icons, res/cards/media, framed by
  tools/genmediacards.py from his originals, kept outside the repo; Fancy
  Pants' Favorites, Recently Played, Lore and Muse; check-cardsets), the
  website and guide (0988c84, 98c4dc6), "ChaOS 2.8.14-test" (799a7a4), the
  Update Channels text (f0f93e5) and its launcher (2659655). His Dreamcast
  disc isn't used: no Dreamcast shelf.
- chaos-diatom `wip/pause-audio` and chaos-installer `wip/brick-pro-public`:
  CLAUDE.md's Brick Pro wording (e86aa06, 2346ed8).
- GitHub's checks pass on both branches, and brick-build.yml says both
  committed launchers are their source's, byte for byte.
- **The separate review** (2026-12-12): nothing blocking Public 2.8.11.
  Its blocker, check-cardsets needing PIL, which the checks runner lacks,
  is fixed (the PNG header read directly). Its should-fix, **to decide**:
  dist/brick/libasound_module_pcm_chaosfollow.so (in both releases) isn't
  this source's build: rebuilt here and on GitHub it is 3be7070e, the
  committed one c9472470, 21 bytes apart with the same libraries and
  symbols (likely build paths or id). The committed one is the build tried
  on the Pro; committing the reproducible one would ship one not tried.
  Nits left: Updates' "Stay on Pre-Release" note can't show now; Public
  2.8.11 carries the 2.8.14 fixes, never in a published Pre-Release (his
  plan, 03:00). "Merged into Public Release" on the site and README now
  says the changes "come to" it.
- **Left before the drafts:** the Ports rule on a Brick on the final builds (Gone Fishing, Celeste
  Classic, Doukutsu-rs, a Godot port, one with a headset); the batch
  review's Brick-only items; Physical Media seen on a Brick. Then, on his
  word: main fast-forwarded to wip/public-2.8.11 and testing to
  wip/bugs-2.8.14 (both are fast-forwards), which drafts both; he
  publishes Public 2.8.11 first, then 2.8.14-test; chaos-diatom main to
  wip/pause-audio. He deletes the old drafts on GitHub (this session can't).

**The order now (the maintainer, 2026-12-11): every known bug fixed before
Public 2.8.11.** So: 2.8.13-test tried and published; then the bug batch
below, on `wip/bugs-2.8.14` from testing, drafted as **2.8.14-test** and
tried; then Public 2.8.11 from that tree. Features wait until it's done.
The batch, one chat per group (CLAUDE.md), each with its checks and review:
   a. **Headphones**: a port or PICO-8 stays on a Bluetooth headset that
      drops, silent until quit (Known bugs; "Approved next, then:
      headphones" has the plan). Needs a Brick and a headset.
      **Reproduced** (the maintainer, 2026-12-11, 2.8.13-test, Pro, Gone
      Fishing on a headset turned off mid-port): its log has the ALSA
      helper's "snd_pcm_poll_descriptors_revents gave -19; the stream
      started over", then OpenAL's "Invalid state detected: No such
      device", and no sound for the rest of the port. The helper can only
      restart the stream it was given, and a headset's stream can't
      restart once the headset has gone. **Fixed, tried once on the
      Pro** (6dcf438, then the separate review's findings in 4ce4eea; not
      released). Ports' default device is ChaOS's ALSA plugin,
      tools/alsafollow/chaos-follow.c. It plays to the headset, moves to the
      mixer when the headset drops, and back when the reconnect loop names
      it again (where Audio Output is Auto with no cable). A headset is
      opened at its own format and rate (a third line in
      /tmp/tortos_btsink). The volume follows. check-portfollow covers it.
      The maintainer, 2026-12-11, on 6dcf438: Doukutsu-rs had less lag
      after a drop and a reconnect, and "everything else worked". Moving
      on a drop and on a reconnect was "quite slow". The plugin's lines now
      carry times, to see whether the Bluetooth stack or the loop's
      20-second pass is the slow part. Tried again on 4ce4eea: the lag was
      right from the start, the drop took about 3 s (the Bluetooth stack's
      own), and the sound never came back (the link number is 128 every
      time, so the sink file read as before: fixed in d029272 with the
      kernel's link folder). The second review found a blocker in
      4ce4eea's pointer: silent at 44.1 kHz in small periods against the
      real mixer's start threshold. Fixed in 46edb9b, and check-portfollow's
      mixer now starts as a mixer does. On his card: 46edb9b's plugin and
      launch.sh, with 4ce4eea's launcher, run.sh and sound.sh (sound.sh is
      d029272's), to test again. A third separate look wasn't done: the
      reviewer was stopped (the maintainer's to say whether to run one).
      **Confirmed on the Pro, 46edb9b** (the maintainer, 2026-12-11: "looks
      like it's all working as intended"): the headset on at boot plays
      without a tap, ports play with and without it, the sound goes back
      to the headset after a drop. Logs not read for this run.
   **The batch's separate review: done** (2026-12-12). No blocker or
   should-fix in the code; make check, check-asan and Diatom's make check
   pass (check-musedec needs FFmpeg's -dev here only), and the RomM lab
   passes on 4.9.2 and 5.5.2. Its two "before the draft" items are done:
   dist/brick/tortos.elf rebuilt (it was 9c6521c's: no RomM slot, no
   headset follow), and Diatom 0.9.29 in dist/brick. Its first nit is fixed
   (the plugin's retry count starts again when a headset is reached). Nits
   left: a headset stalled rather than gone, closed in the port's sound
   thread, could hang it (Diatom avoids that close; not seen on the Pro); a
   port's last ~43 ms dropped at exit (drain of a never-started stream);
   Diatom's rate control counts nothing queued in the ~7 frames before the
   device opens; the first ~117 ms of a game on a Pro dropped (6dff707, as
   meant); two copies of one RomM game share one slot; "Not charging" on a
   weak charger could say "too slowly"; a cable in mid-port with follow on;
   a refused device PUT retried each sync. Brick-only: the list in its
   report (squelch, menu, headset stalls, SIGSTOP on a headset, the four
   kinds of port with sound since run.sh and sound.sh changed).
   **The plan changed** (the maintainer, 2026-12-12 03:00): "I would like
   this release with all it's fixes and changes, and it's brick pro support
   to be the public release. Then to keep our rule of pre-release always
   being ahead, I would like to add an additional theme on top of the
   public release, again, with all of this work, as the new pre-release."
   And the website updated to show all this work, with the Brick Pro
   fully supported in Public: "a big step for public release, and can get
   a bit of love on the website." To be done in a new chat. So:
   1. **Public**: this batch with everything on testing (Brick Pro, Pro
      Detect, its plastron), on main. Suggested 2.8.11 (main is 2.8.10;
      2.8.13-test is a draft never published, so it is superseded, to be
      discarded at his word). Brick Pro work leaves "testing only": the
      CLAUDE.md wording in all three repos ("Brick Pro work lives on
      testing only", "Pro Detect is in every Pre-Release") changes with
      it, and check-pro-detect's rule for Public. main and testing keep
      separate histories (cherry-picks, never merges): this moves most of
      testing to main, so plan it as a set of cherry-picks, or ask him.
   2. **Pre-Release**: the same plus a new theme. Suggested 2.8.14-test:
      a Pre-Release counts as its X.Y.Z less one, and must be ahead of
      Public and never tie it (2.8.6-test tied 2.8.5 and was refused).
   3. **Website** (web/index.html, the guide, README): this work, and the
      Brick Pro fully supported, with some love.
   4. Before either is drafted: the Ports rule on a Brick, one port of each
      kind with sound on the final build (Dome Romantik, Godot, not yet
      tried on the latest), plus the Brick-only items of the batch review.
   **His answers** (2026-12-12 03:10):
   - Numbers: Public 2.8.11, Pre-Release 2.8.14-test. Fine.
   - The theme: **"Physical Media"** (his name, 03:14: "it will be
     cartridges and discs from the systems"), working "just like Fancy
     Pants, but have different icons for systems": each system's icon its
     cartridge or disc. The icons are the maintainer's own art (03:16:
     "I have recreated the media myself, to match original physical media
     ... they are mine, and will ship with chaos regardless"): use his
     files as he gives them; nothing to draw. Ask him where they are.
   - Drafts: "delete any unpublished drafts to clean github, once a
     release has passed a draft" (a standing rule). This session can't:
     GitHub answers 403 "Creating, editing, or deleting releases is not
     permitted for this session type". So he deletes them on GitHub:
     v2.8.13-test (superseded), v2.8.8-test, v2.8.6-test, v2.8.4-test,
     v2.8.3-test, v2.8.2-test1, v2.8.1-test2, v2.8.1-test1 (all drafts, no
     tags). He publishes on GitHub too ("publish <version>" in chat can't
     run gh release edit here).
   - The GitHub page (README.md) gets the same as the website (his
     question, 03:14: yes).
   - Website: a "now supported" banner for the Brick Pro in the Public
     release (the Pre-Release already had it); the Brick Pro's own
     controls and settings made clear (its sticks, Left Stick as D-Pad,
     the ANALOG button). Not M1 and M2 as F1 and F2: players needn't
     know.
   b. **Diatom keeps the last core's DualShock id: fixed** (chaos-diatom
      `wip/pause-audio` 3a826a0, check-padreset: [517, 517] before,
      [517, 1] now; Diatom make check passes). In 0.9.29.
   c. **RomM**: the plan over 1 MB **fixed** (f2d79ff: a 16 MB buffer for
      the plan; check-rommsync, failing before). The missing slot: **a
      decision for the maintainer.** RomM pairs an API client's saves by
      (rom_id, slot), and only slot-bound saves pair (its docs, 4.9);
      ChaOS sends none, so a save from another device never pairs. The
      fix sends a slot in the plan's request and on upload: a change to
      how every RomM save is matched, to try on a real RomM server.
      **Checked how others do it** (2026-12-11; the maintainer has no RomM):
      spruceOS runs Grout, RomM's own handheld client, which sends slot
      "autosave" in the negotiate request and on upload, plus the emulator.
      RomM's server (endpoints/sync) pairs on (rom_id, slot) only. A
      null-slot save is archival: it always uploads and never pairs. ChaOS
      sends none, so its saves never pair with spruce's, Argosy's or
      decky-romm-sync's. The fix is to send "autosave" like Grout, in both
      sync paths (negotiate, and the per-game upload with its null-slot
      rules). **Done** (3f42e40, 6e3d514): slot "autosave" in both paths,
      uploads held against the slot's newest version. **Tried on real
      RomM servers, 4.9.2, 5.5.2 and master** (tools in the session's lab,
      a second device acting as Grout), 18 cases plus the update cases,
      all passing: the update from Public 2.8.10 and from 2.8.13-test
      migrates by itself (each save goes into the slot at the first sync,
      the old copies with no slot stay on RomM untouched); both ways; an
      old Brick beside an updated one (its play reaches the slot once it
      updates); Grout's save there first; both changed (the newer wins, the
      other kept in Saves/.romm-backup). Note: RomM dates a save by its
      arrival, so the one sent last wins there whatever the device's own
      date, for every client; the other is kept on the card. **Separate
      review done, twice** (2026-12-11): its findings fixed (1d4b3f8,
      d09dca8): a save put back from .romm-backup on RomM 4.9 (sent
      again over the slot), no device id in a refused PUT's log line, a
      redirect or another site isn't RomM, a sign-in never goes from https
      down to http. All 58 lab and review cases pass on clean 4.9.2 and
      5.5.2. Left as nits: a retry in the same second as the slot's newest
      sends once more; the retry's overwrite can go over a save arriving in
      those milliseconds (RomM keeps it as a version); 5.5's slot head is
      its channel's, not always the newest date (only after a rollback by
      another client). The Brick registers as "api", and one registered
      before is set so at its next sync (e610301), approved by the
      maintainer. Not tried on a Brick.
   g. **A RomM address with no https:// (a user, 2026-12-11): fixed**
      (3f42e40, 6e3d514, check-rommurl). A bare address was always taken as
      http://, and the box to edit it showed the address without its
      scheme, so OK turned an https server into http:// and its sign-in
      failed (an http:// request redirected to https:// arrives a GET). Now a
      bare address is tried at https://, then http://; the same server as
      kept is tried as kept first; when nothing answers, the same server
      keeps its sign-in.
   d. **The fallback emulator's battery watch: fixed** (76e9777: plat_run
      asks the port's battery hook; at empty TERM, save, power off;
      check-portbatt fails on the code before).
   e. **Small ones: all fixed** on `wip/bugs-2.8.14`: the weak-charger
      text (323f80f); Wi-Fi's boot start and the screen's take turns
      under two shared locks (126b82d, check-wifilock b62f162); the
      Bluetooth sink withdrawn when Bluetooth goes off mid-pass (7f4f6d4,
      check-btloop); a notice's highlight starts on OK (3423c2d, visual).
   Bugs found in 2.8.13-test join the batch, ahead of these:
   0. **The squelch while a game is paused, Brick Pro: fixed in Diatom
      0.9.29, confirmed on the Pro and the plain Brick** (the maintainer,
      2026-12-11: "that fixed it on both bricks", with 6dff707: the device
      waits until the launcher's lines sent with RUN are read, since PAUSE
      sat behind seven of them, one read a frame; card diatom
      876cc6bc48ef2689, the build before kept as diatom-0.9.29-b) (chaos-diatom `wip/pause-audio` 3d7b90a, and 3588f65: the device opens at the first frame played, so a restart into a paused game no longer pops (the maintainer heard a pop there with 3d7b90a); and 2765d4b: the frame before a waiting pause is quiet on every device (the plain Brick played a little of the game under the menu on a restart), with chaos 9c6521c sending PAUSE first after RUN; check-audioidle; check-audioidle,
      failing on the code before; on the maintainer's card beside 0.9.28
      swapped in as ChaOS/diatom at his word (0.9.28 kept as diatom-0.9.28); in chaos's
      dist/brick since the batch review (6dff707's build, 876cc6bc, the one he tried); was not yet in chaos's
      dist/brick). He confirmed it in the pause menu mid-play too. Was:
      (the maintainer,
      2026-12-11, 2.8.13-test, "all working" otherwise): heard seconds
      after the Brick restarted into a game paused in its menu (after
      power with a notice up). Its log: the game loaded PAUSEd at 1.3 s,
      Diatom opened the default device at 1.6 s, RESUME only at 4.9 s.
      2.8.13-test lets the device go between games (diatom_port_audio_idle),
      not while a game is paused, so the amp stays powered over the boot's
      noisy seconds (6-12 s, earlier). Likely fix, Diatom, Pro only: let
      the device go while paused, open it at RESUME (~0.15 s, the open
      here took 163 ms); check for clicks at pause and resume. To ask:
      does it squelch in the game's menu opened mid-play, long after boot.
   f. **Test images raised the version** (the maintainer, 2026-12-11,
      "an ongoing issue"): numbered 2.8.14-test to 2.8.18-test while
      2.8.13-test was made, they left his Pro's card ahead of the real
      draft, which ChaOS Installer's Update then didn't take (the card
      takes an image's files only when its number is higher). Unblocked
      by hand: the card's ChaOS/VERSION set to 2.8.11 (2026-12-11).
      **Fixed on `wip/bugs-2.8.14`** (tools only, no release change): a
      test image keeps its release's version (CHAOS_TEST_IMAGE=<n>), seeds
      one below it, and its boot takes it over any other build
      (tools/testimage-rule.sh, check-testimage); CLAUDE.md says so. A
      release built by the changed script has the draft's system id
      (eef871ad09301783), so releases are as before. Separate review:
      nothing blocking; fixed the same test image put back after its
      release (not taken) and the check's ash run never failing (fa1eea1).
      A test-image card goes back to releases through ChaOS Installer.
   To confirm, not fix: the Pro's clock fix, and 2.8.12-test's battery and
   RomM fixes, on a device and a real server.

0. **Now: the maintainer tries the 2.8.13-test draft, then publishes it**
   (2026-12-11). `testing` is 14ec20d (pushed on his word, 2026-12-11; a
   fast-forward from c69d911), and release.yml built the draft (7 files;
   the update is 2.3.0+p4's whole system, its notes "ChaOS 2.8.13-test").
   chaos-diatom's `main` is 677c57e (0.9.28), on his word too. In it:
   2.8.12-test's tree, wip/brick-pro-bugs, the ANALOG Button's log group
   (c8973eb), the shader fix and its notices (a33ab22, 7590623). Still
   waiting for his word: CLAUDE.md's Brick Pro wording. The maintainer's plan
   (2026-12-10): one Pre-Release (**2.8.13-test**) and one Public
   (**2.8.11**), each with the Brick Pro work, the battery fixes and the RomM
   fixes. **Brick Pro support moves to Public**: Pro-only parts stay behind
   Pro Detect (the Pro's tree and kernel chosen at boot), so CLAUDE.md's
   "Brick Pro work lives on testing only" and "Pro Detect in every
   Pre-Release" change to say so, in all three repositories, with Public
   2.8.11. The squelch fix is **confirmed on the Pro** with the 2.8.18-test
   test image, whose code is 2.8.13-test's but for the version. Order:
   2.8.13-test draft -> the maintainer's tests -> publish -> Public 2.8.11
   from it. Each push and publish on his word. A card with a test image
   numbered above 2.8.13-test (the maintainer's Pro, 2.8.18-test) won't take
   it as an update. Public 2.8.11 also wants the guide's Brick Pro, ANALOG
   Button and Left Stick as D-Pad lines (docs/guide.md has none yet).
1. **2.8.12-test and Public 2.8.10 are published** (by the maintainer,
   2026-12-09 17:56, about 20 minutes after drafting; found 2026-12-10, this
   file had them as drafts). So nothing is deleted. Neither was tried on a
   Brick or a real RomM before publishing that this file records. The battery
   work goes on as the maintainer has time: his charge and drain tests, then
   the corrected percentage and the charge limit, Pre-Release only.
2. **Now also: the Brick Pro's bugs, on `wip/brick-pro-bugs`** (chaos, from
   testing c69d911) and chaos-diatom `wip/brick-pro-sticks` (Diatom 0.9.28):
   the boot animation (kernel patch 0057, PLASTRON_REV p4), the lines before
   it (0058), the clock kept on the card, the sticks' defaults,
   crt-lottes-fast's flashing (Performance for it, PCSX's threaded rendering
   off, the interlace fold), the Wi-Fi and Bluetooth screens, L1/L2 (0059),
   Left Stick as D-Pad off by default, the ANALOG Button (Diatom proto=13).
   All confirmed on the maintainer's Pro (test images up to 2.8.17-test,
   2026-12-10) but the clock (nothing to see yet) and the audit's rarer
   cases (below). **The Pro is tried before publishing**: a dark screen from too
   short a panel wait can't be updated away (ChaOS Installer with
   2.8.12-test's image undoes it). Every Pre-Release card, Bricks too, takes
   it by the whole-system update (p4). In **2.8.13-test** (item 0). The clicks
   and pops: fixed and confirmed (below). **Then
   the headphones bug**, in a Pre-Release of its own (the maintainer,
   2026-12-09). One chat per task. Brick Pro support is a priority.
3. **The iPod work** on Muse and Lore, on `wip/ipod-2.9.2` (from
   `wip/battery-2.9.2`; the battery fixes untouched), beside the battery
   work: both go into the same next drafts (2.9.2-test on). His brief is in
   ChaOS-Private's `iPod/`, with the audit and phased plan beside it
   (phase 1, done 2026-12-18). Leads read, licences checked, nothing taken.
   **His decisions (2026-12-18):** the slider a setting in Muse, "Mute /
   Lock L1 and R1", Mute by default (Brick; the Pro once its switch is
   confirmed); Muse Style a switch, **Classic first** (new and updated
   cards open on the two-pane list, the shelf one switch away); L1/R1 a
   tap to skip and a hold to seek; tags by an index file. Taken as
   recommended until he says otherwise: X on music's Now Playing for the
   iPod's extra controls, queues across albums with each track's own cover
   (the Discord case), Shuffle Songs in phase 4, extras a sleep timer and
   the clock first. **Phase 0 done (2fa22a7):** the three Muse bugs
   (Known bugs). **With it, the codec's DAC compressor off** (334866e, his
   word 17:15; Known bugs). Both in **test image 2**
   (ChaOS-v2.9.2-test-image2, on top of image 1); its separate review's
   three fixed. **Since, his word (18:24), all in test image 4**
   (ChaOS-v2.9.2-test-image4, 4ed06d6): the Pro's speaker trim cuts the
   digital volume less instead of boosting the DAC (p7, 33f40a0, dad34d9:
   image 2 distorted below step 23 of 28); phase 2, the Slider row
   (d7149db); phases 3 and 4, Muse Classic as the front door (Now Playing,
   Cover Flow, Artists, Albums, Songs, Shuffle Songs; the cover beside;
   Style row to go back to Shelf), Songs across albums with each track's
   own cover and a Singles song's own picture, a queue of every song kept
   through a power-off (245fc35, 4ed06d6); phase 5's first part, the
   read-along page by hand (83ccadd). Each through a separate review, all
   found fixed, a second look clean. **His word (02:16): finish the plan,
   then he tests. All in test image 5** (ChaOS-v2.9.2-test-image5, 0e5425e):
   the tag index (`muse-tags.tsv`: disc and track order, Genres,
   Composers), a light Classic Now Playing for music, **Lore Classic**
   (Now Playing, Chapters, Covers, Books, Authors; one Style for both),
   the read-along page in the Classic look with Reading Size in Lore's
   MENU, a Singles song's own picture beside the list, a **Sleep Timer**
   row (15 to 90 minutes, then a pause), genre and composer queues kept
   through a power-off (4a916f1, 2247178, f99000d, the review fixes).
   Two separate reviews, every finding fixed. Idle 6-7 CPU ticks in 5 s
   on every Classic screen, Songs with 2,400 songs included (host).
   **Left, his to say:** X on music's Now Playing (decision 4: its iPod
   jobs, scrub and shuffle, are already Left/Right and Y); Playlists (no
   M3U read). Phase 8 is his: the brief's list on a Brick and a Pro.
   Next: his tests of image 5.
   **Playlists with X** (his ask, 2026-12-19, a new feature while he
   tests image 5; his answers: M3U files in Music/Playlists, songs as they
   are at the moment, Remove plus Rename and Delete, Classic's Playlists
   and cards on the Shelf): built for test image 6 on this branch. X on a
   song, album, artist, genre or composer, in Classic, on the Shelf and on
   Now Playing; the keyboard light in Classic, dark otherwise
   (src/playlist.c, check-playlist). Bugs from image 5 come first.
   **Test image 6 sent** (f54f6d7, playlists). **Image 7, building**
   (2026-12-19, everything since Public 2.9.0, his word): his image 5
   report fixed (Singles read as artist and album "Singles": the index
   keeps each song's own artist and album; Album Art asks for Singles by
   their tags, never covering one with its own picture; a song named
   "...Baby One More Time" passed over); **his decisions**: Classic is
   Muse's and Lore's only look (Style, Shelf and the old screens gone),
   Cover Flow inside Classic as the iPod's, Settings in Classic (Play
   Order, the MENU's rows, Album Art with a bar), no seek on L1/R1 (Left
   and Right seek); Aquilus's reports (a port's own tee capped, Einhaender's
   box art); **PT at Aspect and Stretch** (his ask: Integer's picture,
   scaled smoothly; LCD Dot kept if it holds full speed): Diatom 0.9.32,
   chaos-diatom `wip/pt-aspect-0.9.32` 982ff40, check-ptpre; frame cost on
   a Brick not yet measured. The image 7 batch's separate review: every
   finding fixed (f38a8fa); the second, on PT and the fixes, found nothing
   blocking a test image, its should-fix done: PT scaled 32 rows at a
   time to stay in the A53's cache (Diatom a360219), check-ptpre made to
   build the shared rows banded (it reports the race with the lock out),
   2.8.11's README line put back. **Before a Public release:** PT's frame
   time at Aspect and Stretch on a Brick (`shade: PT ... ms average`, GB
   and GBA at Stretch, glare and LCD Dot on); it is about 1.6x Integer's
   on a PC. Also in image 7, **his words today**: power locked while Muse
   or Lore is locked (2be675f; held three seconds it powers off cleanly,
   and a press while locked doesn't count against Auto Off), and the
   **Sleep Timer** pauses, then powers off three seconds later with the
   place kept, whatever Auto Off says; a button in those seconds keeps it
   on (his choice of two; src/sleepoff.c, check-sleepoff; the third review
   found it called itself off in the pass that armed it, fixed: not armed
   during a game, called off when one starts; locked, only the volume keys
   and F1, F2 count as someone there). His answer on a setting to keep a paused Muse
   on: not needed (playing already holds Auto Off).
   **Image 7 report (his card, 2026-12-19), for image 8:** the old Muse
   behind Rescan Folder (a Classic page now, 8bd6030); Cyrillic names blank
   (Jost as Josefin's fallback, 5ac4967); Album Art stopping a few albums in
   (retries, Wi-Fi waited for, 75686fd); every song under Singles (Singles'
   songs into albums and artists by their tags, no file moved, bab4f8a);
   covers slow (kept, decoded ahead, taken out ahead, c8a1798). A separate
   review running. **Later, his word:** a "Sort Files by Tags" row that
   moves files into Artist/Album folders (asked, "we'll come back to that
   later"); Cover Flow with Classic's top bar, the old looks' dead code,
   and a Dark mode for Muse and Lore (proposed to him, not yet answered).
   **Image 8 sent** (db17092). Its last review's should-fix, done since
   for image 9: picture extraction no longer stalls on a song Muse refuses;
   a tagged album's cover is its first song with a picture; covers shrunk
   by averaging; the tracks' disc 0 against 1 compared by track (older).
4. **Waiting, not started:** everything under "Proposed".

## The order of work (the maintainer, 2026-12-08)

**Bugs come first, always:** a bug found is added to "Known bugs" below and
goes ahead of new features (CLAUDE.md: here on `wip/battery-2.8.10`; on `main`
in chaos-diatom and chaos-installer, with "Keep the work on track").

- **Popups over ports and PICO-8** (the maintainer, 2026-12-26, 18:46 and
  18:50): BUILT, not seen on a Brick. Mute's and a screenshot's, on a layer of
  the display engine with a picture in ION memory (device_note, brick.c), only
  where the kernel reads fb0's layer back the same in both forms (dl_same).
  To read in his log: `port: a popup, on a layer of its own`, or `port: no
  popups over it: <why>`; then the light blinks for a screenshot, as before.
- **To hear from the maintainer: do L1 and R1 still skip songs with the
  keyboard up?** (2026-12-26, test image 14: "The cursor was moving, but also
  starting and skipping music with the keyboard up, or in a list".) The lists'
  skipping was built in, and is gone. With the keyboard up no skip could be
  made here: the same screens, music playing, each press traced. What was
  found is that nothing looked after Muse while the keyboard was up, so a song
  that ended stopped there and the next began as it closed; fixed. If it still
  happens on image 15, his log: `muse: headset next` would mean the press came
  by the headset's keys.

1. **Battery, and the RomM fix** (under way, `wip/battery-2.8.10`). Both sets
   of bug fixes are written there (a686f2a RomM, 2fee22c battery), `make check`
   passes; the separate review found five defects (2026-12-08), all fixed; its
   second look found them fixed, "ready" (2026-12-09), and one choice, taken
   the safe way: a save from a slot since deleted on RomM goes up again; nothing tried on a Brick or a real
   RomM. Next: the maintainer's charge and drain tests (`ChaOS Battery Test.sh`),
   then the corrected percentage and the charge limit ("Battery" below).
2. **Drafts for both: Public 2.8.10 and 2.8.12-test** (the maintainer,
   2026-12-08), from that work, once the maintainer approves the result.
   Neither published without the maintainer's word; Pre-Release first. A test
   build seeds a card as its X.Y.Z less one and must beat Public's: 2.8.11-test
   would tie. **Public leaves out the charge limit and the corrected
   percentage** until they are tested (the maintainer), and Pro Detect,
   `PLASTRON_REV`, `dist/brick/plastron`, the Hardware Test kit and STATE.md,
   and keeps main's pages.yml and release-published.yml, as 2.8.5 did.
   **Then the headphones bug, in a Pre-Release of its own** (the maintainer,
   2026-12-08), before the iPod work.
3. **Muse and Lore as an iPod Classic** (another new chat): "iPod" under
   "Proposed" below. Its audit and plan first, no code.
4. The rest of "Proposed", in the order the maintainer chooses.

**Known bugs:**

- **SuperGrafx games: fixed on `wip/wallpaper`** (2027-01-02), for 2.9.9-test: Beetle SuperGrafx (`tools/build-supergrafx.sh`) for the five by
  their contents, and for .sgx (`gc_supergrafx`); every other TurboGrafx game keeps PCE Fast and its states. His Daimakaimura plays in our build here;
  not tried on a Brick.

- **A wired USB-C headset's microphone is heard in its own earphones** (a
  player, 2026-12-25): Apple's USB-C EarPods, and 3.5 mm ones through Apple's
  adapter. **FIXED on `wip/next-2.9.6` (2026-12-25), separately reviewed, not
  on a Brick.** `usbrole` itself turned it on: the kernel names the
  microphone's monitor "Headset", as it does the music, so it was turned up to
  full with it. ChaOS now ships its own build (tools/usbrole,
  dist/brick/usbrole), which tells them apart by the headset's wiring. Seen
  with a stand-in headset on a real kernel (6.8, in a virtual machine; the
  Brick's 4.9 names them the same way, by its source): the old one put it on at
  full, the new one off. check-usbrole. It is in the root, so the release's
  update is the full one. Public has the bug too. TortOS as well (still in 2.4.0, 2026-12-26): a note to Eric drafted for him.
- **Combining a multi-disc game lost its save states** (found 2026-12-24,
  reading; since 2.7.3): they were moved a folder deeper than anything looks.
  FIXED in 69737db, for both releases, with those already moved put back at the
  next start. Not tried on a card that has some.
- **The Diatom ones below, from upstream, are FIXED in Diatom 0.9.34**, in both
  releases to come.
- Two PlayStation games whose files have the same name in two folders still
  share their states (Dreamcast's don't): by design since the start, worth
  asking him about.
- **Diatom lacks fixes upstream has (found 2026-12-24; in Public 2.9.0, 2.9.3
  and every Pre-Release).** Read in the code, not seen on a Brick: a save the
  card wouldn't write fully replaces the good one (save.c doesn't look at
  fsync's answer; upstream a0fc21a); GBA achievements that watch memory past
  the first 32 KB never come (fc30f08). To check as well: a state the core
  refuses can change the battery save (a4f88aa), a ninth core has no options
  (55583df), a zipped game stays in memory after it (5be7737). His to say
  which release they go in.
- **PortMaster refused to reinstall ports that run (the maintainer,
  2026-12-24): fixed on this branch.** Its app goes by a note it made of the
  device before an update, and ended "incompatible", "failed to install", with
  no art. mod_ChaOS.txt now says it from the system itself; check-portenv.
  (In that PortMaster message A is Cancel and B goes on.)
- **Minecraft Java 1.12.2 showed only the title screen's bottom left 256x256,
  other screens black (the maintainer, a Brick Pro, 2026-12-24): fixed on this
  branch, in test image 5** (worked around by hand on his card before). `fboEnable:false` in the game's own
  options.txt gives the whole picture: what it draws through its off-screen
  buffer is lost (gl4es over the PowerVR driver, likeliest). Anyone else on a
  Brick would meet it: run.sh sets it as that port starts, making the file
  when there is none and changing that line alone when there is.
  (Separately, the port needs log4j 2.8.1 among the files copied from a PC.)
- **Browsing LaunchBox's covers froze ChaOS, or some never loaded (the
  maintainer, seen on a port, 2026-12-26): fixed on this branch, in test image
  5; not on a Brick.** His card's log (2.9.5-test, two power offs from the
  picker): the launcher still answered power, so it stalled, it didn't crash.
  Reading those games' pictures is a second or so, not the 40 it lasted; both
  have one 3000 to 4096 pixels long, the largest a texture may likely be, so
  the GPU is the suspect, not proven. No texture is over 768 now. Every system,
  itch.io's covers too; ports worst, their art being the largest. The originals
  were read whole in the loop that reads the buttons, and written again whole
  as one was chosen; one too large for the GPU said "Loading..." for good; one
  gone past held up the one looked at, for 20 s; one that failed wasn't asked
  for again. Now src/picload.c reads them on a thread at the drawn size, and
  LaunchBox's small picture stands in for one that can't be had.
  check-picload. Search LaunchBox itself read no button while it asked (20 s
  at most): B, MENU and power stop it at once now, on this branch (his word,
  2026-12-26: never lock a player into a wait like that).
- **Muse's Rescan Folder over a paused game lost which game it was (the
  separate review, 2026-12-26; older than this branch): fixed on this branch,
  seen before and after here, not on a Brick.** SELECT in the in-game menu,
  then MENU > Rescan Folder, put the console's shelf on its first game; the
  pictures and states saved after went under that game's name. muse_rescan
  reads the music alone.
- **No headset could be paired on the maintainer's card (image 9,
  2026-12-26): FIXED on this branch, his headphones connect on image 11.** His card has no
  plastron-state partition by name (kernel.log, every start), where pairings
  are kept; bt_pair undoes a pairing whose key isn't on disk, so each failed.
  Now a card without it, or with one that can't be read, keeps them in
  .userdata/brick/bluetooth.img (tools/chaos-bluetooth.sh), and goes on with
  that file once it has it. The partition is there and rightly
  named (image 12's log), so what is on it can't be mounted: BusyBox's mount
  tells the kernel to say nothing of that, and TortOS's script then said "no
  plastron-state partition". How it was spoiled isn't known. ChaOS Installer's Update never writes it.
  TortOS has the same weakness.
- **itch.io downloads took a PICO-8 cover for its cart, and missed carts
  named .p8 (his card, 2026-12-26): fixed on this branch.** A picture cart is
  a PNG of 160 by 205; the downloader looked for 128 wide, which is a cover
  (Pico World Race). PICO-8 opened it as an empty cart. Now told apart by
  what they are, not refused silently: "This file is a picture, not a game."
  Find Automatically takes a cart's picture whatever it is named.
- **Music on a Bluetooth headset glitched when first played (his word,
  2026-12-26, 13:10): cause not known.** It played 14 s after the headset
  connected, as Wi-Fi came up and Muse read 339 songs' tags (until 12:46:05).
  Nothing in the logs; Muse says there now when its sound runs out. If it
  doesn't say so, the link is the suspect, Wi-Fi and Bluetooth being one chip.
- **Nothing said the battery was charging** but the icon's fill turning green,
  next to none at 20% (his word, 2026-12-26): a bolt beside it now.
- **Need For Speed II SE: every button did two things, volume too (the
  maintainer, 2026-12-26): fixed on this branch, not on a Brick.** The port's
  own fault, on other systems too: it is set up for gptokeyb's keys, but the
  program PortMaster has opens the pad as a joystick as well, which its notes
  say it shouldn't. mod_ChaOS.txt hides the pad from a game with **Fix Double
  Buttons** on, a row in the X menu of every port that starts the mapper (his
  word, 2026-12-26): Off, and On by itself for this one (src/portkeys.h); the
  screen before it goes on says to turn it off again if a stick or button
  stops working. menu-check, check-portenv.
  Not all 32-bit ports: Undertale reads the pad right. Its porter could be told.
- **Find Automatically did nothing for a port (his card's log, 2026-12-26):
  fixed on this branch, in test image 6; not on a Brick.** libretro has nothing
  for ports. It uses the picture in the port's own folder now (his choice),
  with or without Wi-Fi, by its port.json or by its script's GAMEDIR; "none in
  port" when there is none. check-pm-gui-art. PICO-8 had
  the same dead row: the cart's own picture now (a .p8.png is one; a .p8's
  label), on this branch. check-pico8.
- **MENU could take seconds to open (Aquilus, by way of the maintainer,
  2026-12-24): fixed on this branch, in test image 3; not yet tried on a
  Brick.** Public 2.9.0 and 2.9.2-test have it. The menu waited for wpa_cli and
  bluetoothctl before it drew: 5 to 16 s with stand-ins that were slow. Now
  src/radio.c asks them on two threads of its own, and screens draw the last
  answer ("checking" before the first). check-radio.
- **Waits still on the drawing thread** (the separate review, 2026-12-24; all
  older than that fix, none in a menu's drawing): Syncthing's first set-up shows
  "Starting Syncthing" and reads no button for up to 15 s; its folder switches,
  Pair, Ignore and Forget wait for its answer (5 s a request) with no panel;
  its keys are made just after the first frame when they are missing; a
  headset's volume is set from the shelf's own loop (bt_volume_follow, its cost
  is in the log).
- **A card check at start says nothing.** After an unclean power off,
  fsck.exfat (TortOS's datapart) runs before the launcher with only the boot
  animation up; an update's first start copies 61 MB as silently. Time on a
  Brick not measured. Possible: "Checking your card" on screen.
- **check-wifilock failed once in a full `make check`** ("2 start(s), 1
  client(s), or a lock still held" under sh) and passed alone three times
  (2026-12-19): a timing check that can lose under load. Not a change of
  this release's; to look at.
- **Rescan Folder in Muse's or Lore's Settings is reachable over a paused
  game's menu** (SELECT there opens Muse), and rescans every system under
  the game (found by the separate review, 2026-12-19; older than 2.9.2).
  The automatic regroup no longer runs there; the row still does.
- **ChaOS Installer's Windows build is flagged by Defender as
  Trojan:Win32/Bearfoos.B!ml** (Aquilus, 2026-12-19; chaos-installer 1.1.1):
  a machine-learning heuristic on an unsigned tool that downloads images
  and writes whole drives, likely a false positive. **Signing: decided
  against** (the maintainer, 2026-12-19: not worth it). Left: a false
  positive submission to Microsoft per version, his, if he wants.
- **A port's own tee wrote an 800 MB log** (Aquilus, doukutsu-rs): fixed
  for image 7, res/ports/bin/tee, 8 MB a file, check-teecap. PICO-8's
  last.log is not capped yet (noted, not reported).
- **Einhaender (USA).chd found no box art** (Aquilus): the loose match
  reads ae, oe, ue as the umlauted vowel, for image 7; the manual search
  (X, Box Art, Search LaunchBox) was already there.
- **The codec's DAC compressor evens out the sound, on every device's
  speaker and wired headphones: off in test image 2** (334866e: both trees
  dacdrc_cfg 0, ChaOS's brick.dtb shipped, PLASTRON_REV p6; not yet heard) (a player on Discord, 2026-12-18,
  checked against the source, not yet heard here). Super Mario Bros.' coins
  come out at different loudness; a quiet-to-loud passage in Muse is
  squashed. The player found the same on NextUI, and a USB-C DAC has none of
  it. Cause, read in plastron's kernel (linux-4.9.191-a133,
  sound/soc/sunxi/sun50iw10-codec.c): the Brick's device tree sets
  `dacdrc_cfg = <0x02>` (DAP_SPK_EN), so whenever the speaker's path
  (HpSpeaker or LINEOUT) powers up, dacdrc_enable turns on the DAC's
  dynamic range control (DAC_DAP_CTL 0xF0, bits 31 and 29: gain limits,
  noise detect, expander and limiter, from dacdrc_config). ChaOS keeps
  "HpSpeaker Switch" on except when muted or at level 0 (brick.c
  apply_volume), with headphones in too (TortOS's 0032 only turns the amp
  off), so it is on for everything through the codec: games, ports, Muse,
  Lore. Not Bluetooth, not a USB-C DAC. The Brick Pro's tree includes the
  Brick's, so the Pro is the same. The player's own fix, writing 0 to 0xF0
  through audio_reg_debug at boot, is undone at the next mute, level 0 or
  anything else that powers the path down and up (the driver counts and
  sets the bits again). **The fix to propose:** `dacdrc_cfg = <0x00>` in
  the device tree (ChaOS ships the Pro's; the Brick's is TortOS's, so the
  Brick's would ship too, a boot-partition change, PLASTRON_REV p6), or a
  codec patch; worth telling Eric for TortOS. Not a runtime register write.
  To hear first, before any change: a test image with it off, the coins on
  the speaker and on headphones, Muse at full volume on the speaker (no
  limiter left: listen for clipping, and on the Pro with 0060's trim).
  With the squelch work (2026-12-18, from the source): the Pro's amp gate
  reads the samples queued in memory, ahead of the DRC, so when the amp
  switches is unchanged; Diatom's and the ports' letting go of the codec
  only open and close streams, and with the tree's fix the DRC never comes
  on at all (the player's boot-time write would be undone at each new
  stream, the path powering up again). The trim's "never past full scale"
  holds without it. The one unknown: the DRC's noise detector and expander
  push very quiet signal down, and its gain limits may lift quiet passages,
  so the noise left under an audiobook's speech (image 1 on the Pro) may
  change either way: listen to that on the speaker and headphones, with it
  on and off, and the Pro's silence between sounds (the squelch still gone).
  Which release: the maintainer's.
- **The Pro's speaker distorts at lower volumes in test image 2: fixed in
  image 4** (p7, 33f40a0 and dad34d9; not yet heard) (the
  maintainer, 2026-12-18, Muse on the Pro's speaker, Night mode on, so 29
  steps): clear from step 23 up, distorted below. The log shows the volume
  left at 23. Read from patch 0060's trim against the volume ladder
  (SPK 0-55 over 28 steps): the trim moves one 6 dB step from the
  headphone stage to the DAC's own gain (DAC_VOL, a boost) from raw 6
  (steps 23 to 25) and two from raw 11 (step 22 and below), exactly where
  he hears it change. Its rule, "never past full scale", counted the
  digital volume's cut (DPC DVOL), so it holds only if DVOL is applied
  before DAC_VOL in the chip; the distortion says it isn't, or the DRC's
  limiter sat between and held the boosted peaks down, which is why image 2
  of the Pro kernel (DRC on) sounded right at every step. So the change
  exposed a bug in ChaOS's own 0060, not TortOS's. **Fix to propose:** take
  the trim's gain by cutting DVOL less instead of boosting DAC_VOL (DVOL
  only attenuates, so nothing can pass full scale), the same loudness and
  the same noise gain; a Pro kernel rebuild (p7), and kept with the
  compressor off. To confirm first, if wanted: spk_trim at 0
  (/sys/module/sun50iw10_codec/parameters) should make 22 and below clean.
- **Muse: found in the iPod audit (2026-12-18, read from the source, not
  seen on a Brick): all three fixed in test image 2** (2fa22a7; on a
  host build under Xvfb, 5 s idle: Muse's shelf 295 CPU ticks to 7, the
  tracks list 487 to 14; check-shoulder; not on a Brick):
  1. **Muse's shelf and an album's tracks list draw every pass.** Their
     loops (main.c muse_shelf_screen and muse_tracks) draw, present and
     sleep 8 ms each pass, whatever changed: a full frame about sixty times
     a second (if vsync holds) for as long as either is open, music playing
     or not. Now Playing and the read screen draw only on change, and the
     main shelf has the redraw clock. A battery drain beside the suspects
     below; the protocol's Muse half-hour is with the screen locked, so it
     would not show this. To fix as Now Playing does, keeping Cover Flow's moves.
  2. **A held L1 or R1 races through tracks or chapters.** in_repeat
     repeats them after 300 ms every 90 ms on Muse's tracks, Now Playing
     and the read screen: about eleven skips a second, a book's place
     written where it stops. A shoulder pressed in a pocket, or held for a
     seek as on other players, loses the place.
  3. **The read screen shows "-0:00" left when the length is not known**
     (rd_draw writes it unconditionally; Now Playing leaves it out). Small.
- **Battery drain: suspects, read from the source (2026-12-18), not yet
  measured** (`wip/battery-2.9.2`). Each to be shown or ruled out by the
  baseline kit before anything is changed:
  1. **The plain Brick keeps the codec open from the first frame to power
     off.** Diatom opens the default device at PREMAP and lets it go only
     on the Pro (diatom_port_audio_idle, port_audio_idle.h: "the plain
     Brick does the same"), so SDL plays silence all the time on the
     shelves and in Muse, keeping the codec's output stages, the speaker
     amp (PH6) and SDL's audio thread awake. The kit's `pcm` column says
     run or closed.
  2. **A Bluetooth headset stays open between games, on every device**
     (aidle_on_idle keeps a named sink: closing a stalled one can hang).
     Diatom then streams A2DP silence the whole time a headset is
     connected: the radio and the headset never rest. Shown by the
     shelves with Bluetooth on against off.
  3. **A frozen port keeps its clock floor.** A power press freezes a
     port (SIGSTOP, then the screen off), but port_cpu_begin's floor
     (Auto: 1608 MHz; Performance: 1800) stays until the port ends: the
     CPU idles at 1.6-1.8 GHz for as long as it is left. Likewise a game
     at Performance (or PlayStation's crt-lottes-fast, look_heavy) keeps
     1800 MHz while paused in its menu. The kit's `min_khz`.
  4. **The shelves: a pass every 16 ms and a full draw at least once a
     second** (IDLE_POLL_MS, HEARTBEAT_MS, main.c's loop), by design; to
     measure what it costs now (2026-09-13: 26.6% of a core before the
     redraw clock). Not a bug unless the numbers say so.
  5. **Drain while off** (Aquilus's question, again from a tester on
     Reddit, 2026-12-18: ChaOS 9% in 4 days, NXREDUX 11% in 7, an older
     NextUI to empty in some weeks, all on one Brick). ChaOS has no
     suspend: power off is BusyBox `poweroff`, the next start a cold boot.
     About 2-3% a day is 2-3 mA from the 3000 mAh battery, on the
     maintainer's Brick too (2-4% a day). Likely the board: the PMIC and
     the RTC stay powered (RTC GP registers survive a power off), and
     perhaps a rail the PMIC keeps on. Part may be the gauge re-estimating
     at boot. To settle: boot and power off at once, leave 3 days, boot
     again: the two "battery: at boot" lines (mV and %) alike; the same on
     TrimUI's own firmware on the same Brick (if it drains much less, it is
     a setting a CFW makes, so ChaOS can change it); the AXP2202's
     registers read just before power off (read only). Check too that
     "battery: at power off" reaches chaos.log.
  6. **Leads from another TortOS-based system** (read 2026-12-18, nothing
     copied): (a) GPIO 107 (PD11) is the Brick's LED 5 V boost; 23 dark
     LEDs on it draw about 20 mA (its patch 0046 powers it only while one
     is lit). TrimUI's kernel drives it high; plastron's never does, so a
     ChaOS Brick likely has it off. On the Pro the same pin is the sticks'
     power, high from the start: whether the Pro's LEDs share that 5 V, to
     see in the Pro's shelves against the Brick's. (b) The Pro's battery:
     5000 mAh on its box, its tree keeps the Brick's 3000 (a note there,
     unconfirmed): a full discharge on the Pro with the kit would show it.
     (c) Its Pixel 2 notes: a gauge's percent at a start misleads (the
     counter drifts while off; a reading under a charger is high), so the
     off test goes by rested mV. (d) The gauge reset at every boot (Eric's
     0037) is in plastron 2af44bf, so in both of ChaOS's kernels already.
     Nothing on drain while off, no suspend, no Wi-Fi power save there.
  **The protocol** (a Brick and a Pro, each on battery, brightness at the
  same step, Auto Off at Off, the kit started once, about 3 h): 30 min on
  the shelves with Wi-Fi and Bluetooth off; 30 min with Wi-Fi joined; 30
  min with a headset connected (Wi-Fi off); 30 min in a game (a SNES or
  GBA game, radios off); 30 min of an album in Muse, screen locked; on the
  Brick, 15 min of a port frozen by the power button. Then the kit started
  again to stop it, and its folder sent. Its % rates are coarse (1% steps
  over 30 min); CPU, wakeups, clocks and the sound device's state are the
  precise part. No current reading: the chip's current sensor is off
  (0xc0 = 0x03) and the kit writes nothing.
- **The batch of 2026-12-16** (the maintainer's five, on `wip/bugs-2.8.16`
  from wip/bugs-2.8.14, and chaos-diatom `wip/bugs-0.9.30` from
  wip/pause-audio; Public on `wip/public-2.8.13` from main). 2.8.12's
  separate review (menu_motion, PICO-8's Left Stick as D-Pad) is folded
  into this batch's separate review (the maintainer, 14:21).
  1. **Multi-disc: the Disc row gone after the first game** (a player;
     "it disappears when you play another game", a power cycle brings it
     back). **Found and fixed in Diatom** (128aed6, check-discs, failing
     before): PCSX ReARMed hands its disc tray over in retro_init only, a
     resident core runs retro_init once a boot, and diatom_env_bind wiped
     the tray at every game (since 7478fb8, 2026-11-14). From the second
     game after a boot DISC said count=0, SETDISC failed, and a disc-2
     state didn't start on disc 2. The tray is now kept on the core. The
     launcher's per-game cache only hid it for the same game played again.
     The auto state lead: a coincidence of the test (the first game after
     a boot). Not tried on a Brick.
  2. **RetroAchievements: a game never shows as played** (a player,
     Adventure Island, game 2265). **Fixed** (9ab8077, check-rasession,
     failing before): ChaOS never started a session (a comment refused
     startsession as 320 ms on the launch); the profile shows a game from a
     session. The request behind each launch is now startsession, whose
     answer holds the account's unlocks as "unlocks" did: one request, no
     slower, casual. The "unregistered-client notice" is RetroAchievements'
     "Warning: Unknown Emulator": casual needs no approval (its hardcore
     compliance page); it isn't a refusal. **No pings during play** (every
     2 minutes in rcheevos; they keep "playing now" and rich presence
     fresh): work during a game, the maintainer's to decide. Registration
     (hardcore): in Proposed. Not tried against the real site.
  3. **Wi-Fi: a network seen but never joined** (one player, a Brick, no
     logs). The last Wi-Fi fix, 6e0dd11 (WPA3, names with accents, emoji or
     quotes, 64-digit keys), is in 2.3.2 and later: a player on 2.3.1 or
     older has none of it. **Fixed** (f724684, check-wificonf, tried against
     wpa_supplicant 2.11, the Brick's, and 2.10): a name or password with a
     quote and then a "#" was saved as a line wpa_supplicant can't read, so
     at the next start it refused the whole file (Wi-Fi gone for every
     network); a network joined with a 64-digit key was never saved; a
     password under 8 or over 63 bytes failed as a wrong one; Enterprise,
     WEP and OWE networks asked for a password that can't work. Checked and
     fine: spaces, backslashes, $, emoji, Japanese, 8 and 63 bytes, open
     networks, WPA2, WPA3 and mixed. Not bugs, in Proposed: hidden networks
     (no way to join one), the regulatory country (none set: channels 12
     and 13 are listen-only until a beacon is heard, 14 not at all). The
     XR829 is 2.4 GHz only. A Discord reply asking for the version and a
     log pack was drafted for the maintainer.
  4. **Brick Pro: the squelch in PortMaster, at a port's load, in PICO-8.**
     **Fixed, not tried on a Pro** (1f03188, check-portfollow's quiet
     cases): ports' ALSA plugin lets the speaker go after 1 s of silence
     (CHAOS_PORT_QUIET_MS) and opens it at the next sound, on the Pro only.
     The Ports rule applies before either release.
     **On his Pro (2.8.16-test, 2026-12-16 evening): still heard, around
     ports and PortMaster, faintly in consoles.** His logs: the plugin works
     (let go at 2.1 s, codec closed 20 s in). So each launch's open kept the
     amp on through the kernel's ~5 s power-down delay. Then **dba59dd**
     (both wip branches, not released): the speaker opens at a port's
     first sound (seen on his card: Gone Fishing opened at 3.7 s). Still
     heard. Then a card-only test, not in git: `pmdown_time` 0 at boot on
     the Pro (his ChaOS/launch.sh, the original beside it as
     launch.sh.before-pmdown; an update puts launch.sh back): **"still
     there, but better."** Conclusion: the board's noise reaches the amp
     whenever it is powered; user space can only shorten that. **The real
     fix is the Pro's kernel codec driver gating the amp to real playback**
     (on after a settling delay at stream start, off at stop or silence,
     pop-suppressed), what TrimUI's firmware_brickpro#5 asks of TrimUI. The
     maintainer chose it, 2026-12-17: a Pro kernel, **with the fallback
     kernel first** (the kernel plan's step 2; see Proposed). **And the
     amp's gain a little lower** (the maintainer, 2026-12-17), the digital
     volume raised to match, so the noise under game sound is quieter while
     loudness stays the same: on the Pro only, measured on it.
     **Built (2026-12-17, `wip/pro-kernel`, test image 1; not tried on a
     Pro):** 36be893 the fallback kernel, dee8cce kernel patch 0060: while a
     playback stream runs, the queued samples are read every 10 ms; the amp
     goes on when one over amp_level (8 of 32767) is queued (at most 100 ms
     ahead), off after amp_hold_ms (300) of none and at once at stop or
     pause; the plug check and LINEOUT no longer turn it on by themselves.
     Gain: with no headphones and the digital volume at raw 6 or quieter
     (about 7 dB below full), Headphone Volume one step (6 dB, its only step
     size) quieter and the DAC 6 dB louder; above raw 6 both as before, so
     nothing clips and the loudness is the same at every step. It helps only
     noise that enters ahead of that stage: by ear. Tunables:
     /sys/module/sun50iw10_codec/parameters; amp_stats logged at power off
     ("audio: the speaker's amp gate"). The ports' quiet gate and Diatom's
     audio idle stay until it holds; pmdown_time 0 was card-only (an
     update puts launch.sh back). TrimUI's own amp control: not found (its
     firmware isn't here; issue 5 has no answer).
- **Test image 1 on the Pro (2026-12-17, the maintainer):** "sounds way
  better". Left: board noise under an audiobook's speech in Muse, on the
  Pro's speaker and wired headphones (not Bluetooth, corrected the same
  minute). Both are fed by the codec's headphone stage, so the noise is
  there or before it, under the sound, where no gate can help; only moving
  gain from that stage to the DAC can (the trim, now speaker only and one
  step). Image 2 to try: the trim on headphones too, and two steps (12 dB)
  where the volume leaves that headroom; compared with image 1 at the same
  volume. Ruling out the recording: the same chapter on a phone. And the amp
  gate's numbers never reached the log: no session has ever logged the
  launcher's power-off lines (power: turning off), so log_amp_stats at
  power off is lost; image 2 logs them after each game and at the 20 s
  mark. Image 2 also: amp_level up (about -54 dBFS) and amp_hold_ms 200,
  for the hiss in quiet recordings' pauses.
- **Bluetooth delay still too long** (the maintainer, 2026-12-17, on the
  Pro, test image 1): in every game, PICO-8 and ports, where sound
  follows play. The 2.8.3-test fix covered the ports' SDL only (patch 0009,
  CHAOS_ALSA_PERIOD_MS); bluealsa keeps whatever buffer a program asks
  for, on top of A2DP's own delay. Not the current step (the Pro's
  kernel); after it.
- **The maintainer on the amp gate (2026-12-17):** the amp must not switch
  off while a game, music or an audiobook plays, as that could change how
  the sound was meant to be heard. So image 2 keeps amp_level at true
  silence (8, about -72 dBFS; no raise) and holds the amp on for about
  1.5 s of silence rather than 300 ms, so it goes off only in idle,
  loading and paused stretches, never between notes or sentences.
- **Test image 2 on the Pro and a Brick (2026-12-17, the maintainer):**
  all good by ear: no squelch, no pops, headphones in and out clean, the
  Brick as before, a forced power-off and boot fine. Not shown by its logs:
  the amp's numbers and which kernel booted (no line held either; two
  sessions under 20 s before the last could have made it boot the safe
  kernel, which the logs can't confirm or rule out). Since then, the
  launcher logs both at the 20 s mark (boot: kernel main|safe). Next: the
  ports' quiet gate and Diatom's audio idle taken back, and the drafts
  redone with all of it (the maintainer's to approve).
- **2.8.17-test drafted (2026-12-17, f52ce68 on testing):** the Pro kernel
  with the amp gate, the fallback kernel, the ports' quiet gate off, the
  clean power-off fix, the boot.scr load-chain fix. Waiting on: the four-port
  sound check on a Pro (Gone Fishing, Celeste Classic, Doukutsu-rs, a Godot
  port) and the maintainer publishing. Public (2.8.14) after Pre-Release
  feedback. Upstream checked: TortOS v2.3.0 and Diatom tortos-v2.0.0 are
  still the newest.
- **2.8.17-test draft on the Pro (2026-12-17):** the four ports pass (Gone
  Fishing, Celeste Classic, Doukutsu-rs with power menu and Resume,
  DomeRomantik for Godot): each "sound playing", through the mixer, no quiet
  gate. The card's boot files are the release's (hashes match). But neither
  "boot: kernel main|safe" nor the amp gate's numbers reached chaos.log in a
  4-minute session, though the shelves' loop runs plat_boot_reached at
  20 s; and no session has ever shown the launcher's power-off lines or a
  new kernel.log. If plat_boot_reached isn't running, the count is never
  cleared and every third start boots the safe kernel (the squelch back).
  Held from publishing until a three-boot test shows which.
  **Shown (16:53-16:56):** three boots, each powered off with the button after
  20 to 50 s: "boot: kernel main" every time, so the count clears and the
  third start is not the safe kernel; the amp gate's numbers logged (starts
  0: the shelves and PortMaster's menu made no sound, so the amp stayed
  off); kernel.log written at power off again. Ready to publish.
- **Public 2.9.0 drafted (2026-12-17, main 66df300), ahead of every
  Pre-Release** (the maintainer: so Pre-Release users can come back to
  Public): 2.8.17-test's tree plus the launcher's masked headset lines,
  version 2.9.0, notes telling Pre-Release users to switch Update Channels
  to Public Release. Corrected before its draft (ac978e5): p5 is a
  whole-system update over Wi-Fi (the updater writes the boot partition
  too, since 2.8.5), not "ChaOS Installer once" as said earlier that day;
  only a card from before 2.8.5 needs the installer. README and the website's
  release list and Update Channels say so. The 2.8.17-test draft is left
  unpublished: 2.9.0 supersedes it. The next Pre-Release must be 2.9.2-test
  or later (2.9.1-test ranks as 2.9.0 and ties it). ChaOS Installer 1.1.1
  (says when the card dropped off mid-write) pushed to its main.
- **Proposed (the maintainer, 2026-12-17): switching from Pre-Release to
  Public keeping data.** Public to Pre-Release already works (a higher
  version). The other way is a lower version, which a card refuses, and
  settings and saves written by a newer build may not read in an older one.
  To be scoped after the Pro release.
- **Next release (2026-12-17):** 2.8.13 and 2.8.16-test are published
  (2026-12-16 23:44), so the Pro kernel goes out as a new Pre-Release
  (2.8.17-test proposed), Public later. PLASTRON_REV p5 means every card,
  Bricks too, takes it as a whole-system update over Wi-Fi (corrected: not the installer). Waiting on
  the maintainer for both. Test images 1 and 2 were numbered for
  2.8.16-test, already out: harmless (they seed below it, and 2.8.17-test
  takes over), but against the rule; the next is 2.8.17-test-image1.
- **Quick power-offs counted as failed starts** (found 2026-12-17 from the
  maintainer's forced-off test, image 2): the power button turns the device
  off at once, cleanly, and a start powered off before the 20 s mark wasn't
  cleared, so two quick power-offs made the next boot take the fallback
  kernel (likely his 13:46 session). Fixed on wip/pro-kernel: a clean power
  off clears the count. A real forced off isn't possible from the button.
- **ChaOS Installer: a card that drops off mid-write gets only the OS's
  words** (2026-12-17, the maintainer's update to test image 1): "Writing
  the card at byte 113377280: Device not configured (os error 6)", i.e.
  macOS lost the card (reader, port or contact) 40 MB into the root
  partition, after the boot loader and boot partition were written. Saves
  and the state partition are past what it writes. It should say the card
  was disconnected and to run Update again; rerunning it is the fix.
- **boot.scr's load chain tested only its last command** (found
  2026-12-17, plastron's boot.cmd too): U-Boot's shell takes a line ending
  in && as a line of its own, so a kernel or initramfs that didn't load or
  unpack was booted anyway (shown in U-Boot's sandbox, the same commit).
  Fixed in 36be893 (one line). Upstream plastron has the same: for Eric.
  5. **Muse's icon**: done (790ba90), Fancy Pants and Physical Media.
  **Releases (the maintainer, 14:39, 15:06, 15:12):** Public 2.8.13 gets
  all of it, the squelch fix too once it holds on a Pro, and Physical
  Media with no shelf named (27de887, in both). Pre-Release 2.8.16-test
  gets the same plus Pixel Burst's new body font, Galmuri11 (972abe9:
  Pixelify Sans drew 5 as S, 2 as Z, B as G; Galmuri has Vietnamese,
  Greek, Cyrillic, kana, CJK and Hangul), to stay ahead of Public.
  6. **The website: the maintainer's Ko-Fi edit (main 6948834)**: done
     (304ef25, 140316a): Sections was off a phone's screen and the pills ran
     past the edge at 941-1100 px; the links centred from 1360 px.
- **The PICO-8 shelf's menu: the highlight jumps about: fixed**
  (2935977, 2026-12-12; not yet seen on a Brick). In List view (every
  theme), a shelf's MENU drawn over its game List shared menu_draw's motion
  state, keyed on the row count: with as many games as MENU rows (PICO-8: 5
  rows over Splore and 4 carts), each frame pulled the highlight between
  the two cursors and it hung between Games and Core. Every shelf had it
  at a matching count. The List keeps its own now (menu_motion);
  check-list-under covers all 15 shelves, failing on each before.
- **PICO-8 ignores the Brick Pro's stick: fixed** (2935977; not yet tried
  on a Pro). PICO-8 gets the sticks as a port does (plat_port_sticks), and
  res/pico8/run.sh maps the left stick to its d-pad, when the PICO-8
  shelf MENU's Left Stick as D-Pad is on (Pro only, off to begin with, the
  maintainer 06:13; 8658d4c). check-pico8stick: run.sh in sh and ash,
  its mapping on the ports' SDL 2.32 under qemu.
- **A headset on at boot connects without sound** (the maintainer,
  2026-12-11, AeroFit 2): it connected itself 9.9 s in, while Bluetooth was
  still starting, with its link and controls but no A2DP stream, ever.
  The loop dials only a headset that isn't connected, so Settings said
  Connected until a tap there. **Fixed in 46edb9b, not tried on a Brick:**
  a connected one whose stream hasn't come is dialed at the loop's fourth
  and tenth looks (check-btloop). Older than this batch. It may also
  explain the slow connection below. **Confirmed on the Pro** (the
  maintainer, 2026-12-11).
- **A remembered headset is slow to connect after boot: seems fixed** by
  the boot dial above (the maintainer, 2026-12-11 19:09: "slow to connect
  seems fixed now"); its logs not read for it. Was (the maintainer,
  2026-12-11, Soundcore AeroFit 2, Pro: "take forever to connect from a
  normal boot to the home screen"). The launcher heard of it 15.6 s after
  starting on one boot, and 53.6 s or about five minutes on others; one of
  those was before this batch's launch.sh changes, so it is older.
  Bluetooth's stack is up at 1.9 s (kernel log). After it, launch.sh's
  bt_on starts the service and waits 3 s, then the first pass dials each
  bond (about 5 s each for one that is off) and waits for the A2DP stream.
  Not looked into yet: to time each step from the logs.
- **A headset's PCM name, which holds its address, was in the card's logs**
  (found by the headset review, 2026-12-11, older): **fixed on
  `wip/next-2.9.6`** (2026-12-26, the maintainer: "Fix the privacy issue"), in
  the launcher, Muse and Diatom 0.9.37: every line is masked as it is written
  (`src/logaddr.h`), the kernel's kept at power off too. Lines already on a
  card stay until they roll off, about ten starts.
- **Achievements always "none"** (a user, 2026-12-11, signed in, games that
  have them): waiting for their logs and version. Not looked at yet.
- **A shader that reads on but isn't drawn** (the maintainer, 2026-12-10):
  **fixed on wip/2.8.13-test (a33ab22), for 2.8.13-test, not tried on a
  Brick.** At Aspect or Stretch a Game Boy console's Shader read PT while
  PT's grid draws only at Integer, so next to nothing showed. Now lcd3x is
  drawn there and the Style row says lcd3x, PT kept for Integer; a notice
  says so when it happens, and the grid-overlay block says why in a notice
  too. Looked through the rest of the shaders and overlays for the same: an
  overlay that doesn't fit, or a grid with the shader on, already reads
  None (overlay_label); CRT, Scanlines and lcd3x draw at every mode; Diatom's
  shaded path needs the picture wholly on the panel, which it is at all
  three modes for every shipped console (Integer clips only a frame larger
  than 1024x768; the largest, PlayStation's 640x512 and SNES's 512x448, fit
  at 1x). To see on a Brick: a Game Boy game at Aspect (lcd3x's
  grid) and at Integer (PT's).
  Its separate review: nothing blocking; the dead Style row and the
  untested wiring fixed. Its leftovers, fixed too on the maintainer's word
  (7590623): a notice draws over the screen it came from, not the bare
  shelf; power with one up in a game stops the game and the menus leave
  after it. Its "Grayscale stays after PT" was not a bug: those are mGBA's
  own defaults and the Game Boy shelf's DMG Green is sent again;
  check-gamecore now guards that every PT option is put back.
  The second separate review (of 7590623): nothing blocking; its findings
  fixed (the notice draws the screen behind once, so the highlights don't
  chase; the cursor stored per key; Game System 0 in the core check).
- RomM's backups: fixed on `wip/next-2.8.10`, not released. Public 2.8.5 and
  2.8.9-test have the bug.
- RomM, from the separate review of 19d9e36: **fixed, in 2.8.12-test and
  2.8.10** (published, not tried on a real RomM); the release
  review's last finding too (26eb44f: an old save from a deleted slot went
  over a newer slot): the older of two slots
  winning; RomM never told a save arrived; a state with a + in its name sent
  over another device's; only 256 of the plan read; undated saves.
- Plugged in but not charging reads as unplugged; nothing watches the battery
  while a port or PICO-8 runs; a percent never read in the log: **fixed on
  `wip/battery-2.8.10`** (2fee22c), not released, not tried on a Brick.
- A port or PICO-8 stays on a Bluetooth headset that drops, silent until quit
  (found on a Brick, 2026-12-04; approved then, "headphones" below): in a
  Pre-Release of its own right after 2.8.12-test (the maintainer, 2026-12-08).
- The fallback emulator (plat_run, when the resident Diatom can't be used) has
  no battery watch: no dot, no clean power off (found by the review,
  2026-12-08; older, rare). Not fixed.
- **Brick Pro, from the maintainer's first day with one (2026-12-09, 2.8.9-test,
  the Brick's card moved into it). On `wip/brick-pro-bugs`, not released, not
  tried on a Pro:**
  - **The boot animation barely shows: fixed, confirmed on the Pro**
    (2026-12-09, the test image: backlight at 0.62 s, splash at 0.66, the
    launcher at frame 31 of 32 on two boots) (kernel patch 0057). The
    Pro's gh7003 panel wasn't "quick": its ID asked at every boot, a second
    power-up with TrimUI's waits, two 250 ms waits in its table; the
    backlight at 1.39 s, the launcher at 1.6 s, 5 or 6 frames of 32 seen.
    Now quick (kept in the RTC, one power-up, the short waits) and the
    table's waits 120 and 20 ms (the maintainer's choice, the moderate cut).
    Expected: lit at about 0.6 s from the second boot on (the first still
    asks the ID). A dark or white screen at boot: a wait too short.
  - **The clock: fixed.** The Pro's hardware clock had lost its time (2020-01-29)
    and stayed so until Wi-Fi set it. The launcher notes the time on the card
    (.userdata/brick/clock.last) after the first frame, when Date & Time sets
    it, and at power off; at boot a clock reading before 2026 is set to it
    ("clock:" in chaos.log). A believable clock is never touched.
  - **The sticks' directions: fixed, confirmed on the Pro** (2026-12-09). Uncalibrated, a Pro's raw values fall
    toward right and down; the defaults had them rising (launcher 900, Diatom
    1700 each way). Now falling, 650 each way, in both (portsticks.h; Diatom
    0.9.28's port_sticks.h), from the maintainer's calibration.
  - **Clicks and pops on the home screen after boot, nothing playing: fixed,
    confirmed on the Pro** (2.8.18-test image, the maintainer, 2026-12-10:
    "That fixed it"); no clicks or pops at a game's start and end or at Muse
    play and pause (the maintainer, same evening).
    Diatom opened the codec at PREMAP and never let it go; SDL plays silence
    into an empty queue, so the codec's output stages and the speaker amp
    (PH6, which plastron's 0032 already gates on the speaker path's power)
    stayed powered from boot to power-off and carried the board's noise, in
    headphones too. TrimUI's own Pro tree (firmware 1.1.1, unpacked) has the
    same amp pin and codec setup as ChaOS's. Now (Diatom 677c57e, chaos
    1baa3ea, diatom_port_audio_idle): on a Brick Pro (its tree's model), the
    default device is let go between games and opened by each game; a
    headset stays open; the plain Brick is as before. To hear on the Pro: the
    shelves after boot and at a power-button press, speaker and headphones;
    a game's start and end, and Muse play and pause, for clicks (the
    headphone stage has no amp gate); game start perhaps ~0.1 s slower. A
    card whose boot loader predates Pro Detect boots brick.dtb and keeps the
    old behaviour. Before (2026-12-09): faint, like a squelch, **with Wi-Fi and Bluetooth
    off too** (his test, same day), so not the radios. Still there with the
    second image: squelchy static from the speakers, mostly continuous, then
    it stops; straight after boot, and perhaps elsewhere (2026-12-10). It
    starts 3-5 s after boot and lasts 6-8 s, the volume doesn't change it, it
    is in headphones too, and **the plain Brick doesn't do it** with the same
    card: Pro-only, after the volume stage, so noise on the Pro's analog
    supply more likely than a sound played. The launcher does nothing logged
    from 2.3 s to 14 s; on boots with the radios on, Bluetooth's chip comes up
    2.4-6.4 s and Wi-Fi joins at 4 s; usbrole logs nothing then. With both
    radios off (2026-12-10): still there, 6-12 s after boot, and for a moment
    at a power-button press; that boot's kernel log has only two "[i2c6]
    START can't sendout" (9.6 s, 13.2 s), the PMU's bus (the AXP2202, which
    also takes the power button). Leads, not findings: the PMU's activity
    heard through the Pro's audio; and aldo2, which the Brick's tree gives
    twi2 at 3.5 V (twi_vol) and the Pro's tree also gives twi3 (the sticks)
    at 3.3 V, two voltages asked of one rail. **TrimUI's own firmware on the
    Pro doesn't squelch** (the maintainer, 2026-12-10, booted without the
    card): so it is in what ChaOS boots (plastron's kernel, the Pro's device
    tree, or something TortOS starts), not the hardware. Next: compare the
    Pro's tree and regulator settings with TrimUI's own (its boot partition
    on the Pro's eMMC, read-only). **Strong lead** (the maintainer found it,
    2026-12-10): TrimUI's firmware_brickpro issue 5 reports the Pro's speaker
    amp ("HpSpeaker Switch", the codec's numid 15) left on at idle, turning
    board noise (CPU load, SD card, Wi-Fi) into hiss and chirps; TrimUI's own
    menu switches the amp itself, which fits its having none. ChaOS's boot is
    busy with the card at 6-12 s. Switching the amp from user space pops;
    the fix asked for is in the codec driver: the amp on when playback
    starts, after a settling delay, and off when it stops (NextUI did that
    for an H700 handheld). Next: confirm by turning the amp off at idle over
    a boot, then a kernel patch that gates it; then a kernel that logs the PMU bus's
    traffic and aldo2's voltage changes over a boot. Ruled out: the refresh rate (60.18 Hz,
    the Brick's 60.23), Diatom closing or pausing its device (it keeps one
    stream open), the PMU bus's "START can't sendout" (a retry within
    microseconds), the radios (above). To ask: the same card in the Brick
    (does it squelch too), and whether it comes in a rhythm. Diatom's 662 and 1193
    frames dropped were in sessions mostly in its menu, not comparable with
    the Brick's.
  - **PlayStation flashing with crt-lottes-fast: Performance alone not
    enough** (third test image, 2026-12-10: "an occasional single flash";
    21.6 ms a frame of 20 at 1800 MHz, 30-37 ms worst). Now also PCSX's
    threaded rendering off while that look is on (gc_look_options, sent at
    launch and from the game's menu; check-gamecore), so a frame is whole
    when handed over. In the images since; with the interlace fold (below)
    no flash, confirmed 2026-12-10. Was: "fixed by running at
    Performance". The maintainer's screenshots
    (the core's own 640x512 frame) show the flash frame as the menu's
    background alone, PCSX handing over a frame half drawn; at Performance or
    Max it didn't flash (his test, 2026-12-10). A game left on Auto now runs at
    Performance while its console's look is too heavy for Auto (look.c,
    look_heavy: PlayStation's crt-lottes-fast, on), from the start and when
    the shader is turned on in the game's menu; the player's own choice wins
    ("cpu: Performance for crt-lottes-fast" in the log). check-cpumode,
    check-menus. Fourth image (threaded rendering off, 2026-12-10): still a
    flash, **in Colin McRae Rally 2.0's menus only**; its log shows why: that
    menu is 640x512 (interlaced), where crt-lottes-fast took 21.5-22 ms of a
    PAL frame's 20 at 1800 MHz, against 13.3 ms for the same game's 512x256
    racing and 12.3 ms for Toy Story 2. So the interlace fold is back (Diatom
    d109616, reverting f993598): an interlaced frame is drawn two lines a
    scanline, halving the cost of a frame taller than 300 lines. **No flash
    with the 2.8.16-test image** (the maintainer, 2026-12-10).
  - **L1 and L2 swapped on the Brick Pro: fixed, confirmed on the Pro**
    (2.8.16-test image, 2026-12-10): the Pro wires them to each other's pins
    (PB2, PB4). Kernel patch 0059 adds them to brick-pad's Pro codes;
    brick-pad.ko rebuilt (in the root, not the boot files, so no
    PLASTRON_REV change). check-pro-detect.
  - **The DualShock's ANALOG button, from the game menu** (the maintainer
    asked, 2026-12-10): ANALOG Button, PlayStation on a Brick Pro with
    Diatom proto=13; A goes back to the game and Diatom presses it
    (PRESSANALOG; PCSX's combo option set to L3+R3 a frame, L3+R3 held a
    frame, put back). No On or Off on the row: a load, a reset, the game or
    PCSX's own combo also change it, unseen. PCSX's combo was already on,
    L1+R1+Select by default (its review, 2026-12-10), unchanged. Hints tell
    it from Left Stick as D-Pad. check-analog-press, check-stateplane, check-menus (64
    states). **Works on the Pro** (2.8.17-test image, the maintainer,
    2026-12-10: Colin McRae's d-pad steers after the press).
  - **Left Stick as D-Pad on the PlayStation: as it was, by the maintainer's
    rule** (2026-12-10): every console starts with it off, played as the
    console has it (the d-pad; the PlayStation's DualShock, sticks as
    sticks), and a player turns the stick on; on, the stick presses the d-pad
    too. It was on for every console but the PlayStation; a saved choice
    stays. Confirmed on the Pro (2.8.16-test image, 2026-12-10). In Colin
    McRae with it off the d-pad didn't steer: the game in analog mode reading
    the stick, as with a DualShock until ANALOG is pressed (now the ANALOG
    Button row, above). A plain pad for "off" (Diatom 14aad32) was tried and
    taken back (4624e1a); its review found the setting reaches Diatom after
    RUN, so any pad change it makes comes after the game has started.
  - **Diatom keeps the last core's DualShock id** (review, 2026-12-10;
    before this work): diatom_env_bind doesn't clear g_analog_device, so a
    core that declares no controllers, loaded after a PlayStation game on a
    Pro, would be plugged with PCSX's DualShock id. PCSX declares on every
    bind; whether every shipped core declares isn't checked.
  - Not a bug: "the sticks do nothing in PlayStation games" was the game
    menu's stick-as-d-pad turned off (the maintainer, 2026-12-09). PCSX's
    DualShock does start in DIGITAL, with its ANALOG toggle off, so a game
    that doesn't switch it itself never gets real analog sticks; see
    Proposed.
  - **The Wi-Fi list empty after Wi-Fi is switched on: fixed, confirmed**
    (third test image, 2026-12-10; any Brick, not only the Pro). The maintainer (2026-12-10): on,
    it showed the saved networks, then cleared until the screen was left and
    opened again. Switched on, the supplicant scans at once, so the screen's
    "scan" came back FAIL-BUSY unchecked, and scan_results' heading alone was
    counted as a network and "settled" as nothing. Now networks are counted
    without the heading, none heard never settles before the 9 s cap, and a
    refused scan is asked again (wifi.c; check-menus). The switches
    themselves, the maintainer thinks, are fine.
  - **The Wi-Fi and Bluetooth screens, audited** (the maintainer asked,
    2026-12-10; a separate reviewer). Fixed (not yet tried on a device): the
    Bluetooth cursor past 7 devices ran off its list and A acted on another
    device (now a device, not a row: bt_menu_move/follow/row, check-bt);
    presses made while a switch, connect, pair or forget waited were acted
    on after it (now dropped), and Wi-Fi off had no panel; the Wi-Fi cursor
    stayed on a row when a scan landed in another order (now on its
    network, or the switch: menu_cursor_id/menu_cursor_to); over 24 networks
    the first heard were kept, not the strongest; a failed read on a scan's
    last look lost what it had heard; Wi-Fi's commands could hang the
    launcher (now 30 s at most). Left, rare: the boot's wifi_on (up to 25 s)
    and the Wi-Fi screen can each start a udhcpc, or the init.d start twice,
    if the screen is opened then; bt_reconnect mid-pass can write
    /tmp/tortos_btsink again just after Bluetooth is turned off, until its
    next look (1-2 s).
  - **Lines across the screen at boot: fixed, confirmed** (second test image,
    2026-12-10: "brick panel: the first picture is up" 0.668 s, backlight with
    it; the maintainer saw nothing amiss). Was (2026-12-09, seen again with 0057):
    just before the animation a black screen with horizontal lines all the
    way down, like a CRT's, and perhaps a black screen with a white line at
    the top before the animation. They fall in the ~40 ms between the
    backlight (0.616 s) and the splash's first frame (0.655): the kernel's
    open flow lights the panel before the display engine's layer is
    attached and before fb0 can be opened. Not caused by 0057 (seen on
    2.8.9-test too). fb0 is cleared when made (dev_fb.c), so not old memory.
    **Fixed** (kernel patch 0058; confirmed on the Pro): at the first power-up
    the Pro's backlight waits for the first pan that has passed a vertical
    blank on a running screen (the splash's first frame), or 150 ms.
- An update refused plugged in on a weak charger, at 10% or less, still says
  "Plug in or charge above 10%" (the review, 2026-12-09). Text only.
- RomM: a plan over 1 MB (some 2,500 entries) is cut, and said; the same
  downloads are then missed each time. Not fixed.
- RomM: a save from another device may never come down, since ChaOS sends no
  slot (from RomM's source, not tried on a server).

## Released

- **2.8.12-test and Public 2.8.10 published** (2026-12-09, by the maintainer).
  Public is 2.8.10, Pre-Release 2.8.12-test.
- **2.8.9-test published** (2026-12-06, by the maintainer).

- **Published 2026-12-04 (the maintainer): 2.8.7-test and Public 2.8.5.**
  The site's deploy on publishing was refused: the github-pages environment
  allows main only, and a release event runs on its tag (never run before:
  2.7.7 predates drafts). Deployed by hand (pages.yml on main, run
  47476451982). Fixed on main (5896269, the maintainer's choice):
  release-published.yml starts pages.yml on main for a Public release;
  pages.yml has no release trigger. **The next Public release keeps main's
  pages.yml and release-published.yml** (Pre-Release's are older).
- The site's download line (main 78a728d, also here): the release, the one
  before it and the Pre-Release, from every release (the old script read
  the newest 20, all test builds, and had no release before). Saved counts
  renamed (chaos-counts-3) so every browser asked again; hourly as before.

- **Public 2.8.5 is a draft** (`main`, dcff4e5, 2026-12-04, on the
  maintainer's word): 2.8.5-test's tree less Pro Detect, the Hardware Test
  kit and the battery log lines (wip/pub-2.8.5; "Approved next, first"
  below). Card base plain 2.3.0. The website waits for it: pages.yml's
  hold now also holds while main's version has no published release
  (b0b8d10), and on the push it did (publish skipped).
- **2.8.7-test is a draft** (`testing`, b00598e, the maintainer's choice
  2026-12-04): 2.8.5-test plus the battery boot line (12ec797). Base
  2.3.0+p3, a small update from 2.8.5-test. It seeds a card as 2.8.6, ahead
  of Public 2.8.5's 2.8.5: 2.8.6-test (testing d20a379, a draft, **never
  to publish**) seeded as 2.8.5, a tie with Public 2.8.5, so a Public 2.8.5
  Brick switched to Pre-Release would have kept 2.8.5's ChaOS files after
  the whole-system update (init.d/tortos copies only on a higher seed;
  image_update_screen doesn't clear ChaOS/VERSION). release.yml's seed check
  compares test builds with test builds only, not with Public: worth
  extending. **Next Pre-Release version: 2.8.8-test.**
- **2.8.5-test is published** (by the maintainer, 2026-12-04 16:44; was a
  draft, `testing` cfec7f3): 2.8.4-test plus the six items of 2026-12-03 and the
  save and load state hotkeys (both below); wip/next-2.8.5's tree whole
  (cherry-picked, conflicts only in STATE.md and the launcher
  binary). A full update (PLASTRON_REV p3; see "A release on another
  base" below). make check,
  check-asan and check-pro-detect passed; GitHub green. **Publishing waits
  for the maintainer**, after the hardware lists below.
- **2.8.4-test is a draft** (`testing`, c458db2, 2026-12-03): base TortOS
  2.3.0 and Lore, wip/lore's tree whole (below), on the maintainer's word.
  A full update (its ChaOS-ota.txt says base 2.3.0+p2). make check, check-asan and check-pro-detect passed. Needs a
  Brick, and a Brick Pro, before publishing (the list below). It replaces
  2.8.3-test, which stays an unpublished draft.
- **Pre-Release:** 2.8.0-test6 published. **2.8.3-test is a draft**
  (`testing`, 8b170d9, 2026-12-02; a full update), waiting for the
  maintainer's Brick test. On top of 2.8.2-test1 (draft; headphones work
  with PICO-8 and ports, confirmed on a Brick):
  - ports' and PICO-8's sound no longer late on a headset: SDL patch 0009,
    CHAOS_ALSA_PERIOD_MS from sound.sh (b34ce99, 07422d9);
  - Muse as loud as games: a limiter in place of -2 dB (3be7ba9,
    check-musedec);
  - Muse on a headset fades in and out and ends on silence before letting
    go (protocol 4, LETGO); the launcher waits for it before a port,
    PICO-8 or power-off (606b5f9, 834d804, 8081479; check-musesink,
    check-musec).
  Separate reviews done for both batches; findings fixed. Left as nits: a
  SEEK/SPEED/PLAY/STOP during an ending drops at once; a track ending
  during an ending leaves Muse paused there; a SINK back to the same
  headset during an ending still moves.
  **Before publishing:** the four ports on a Brick with sound (CLAUDE.md,
  Ports), Celeste Classic with the headset (sound in step), and the
  maintainer's ears on pause, resume and power-off with music on the
  headset. Watch: crackle from SDL_mixer ports on the headset (shorter
  periods); a game started right after pausing Muse landing on the
  speaker (Muse's ending against the launcher's 2.2 s, logged as "ended
  on silence after N ms"). 2.8.1-test1/-test2 and 2.8.2-test1 are drafts
  never to publish.
- **Headset delay measured on 2.8.3-test (2026-12-02):** the headset
  reports 200 ms itself (bluealsa-cli's Delay); SDL's periods are short as
  meant (512 x 3). PICO-8 and Celeste still sound later than games (about
  300 ms against 240 ms): SDL's buffer and PICO-8's mixing on top of the
  headset's 200. PICO-8's mix_buffer_size 512 made no audible difference.
  Further cuts are about 50 ms at most; not pursued unless the maintainer
  wants them (engineering log, same day).
- **Headphones, the maintainer's aim (2026-12-02):** they work with
  everything and hand over between Muse, games, ports and PICO-8, and the
  sound moves between the Brick and the headphones. Next: ports and
  PICO-8 switching live when headphones connect or drop mid-run (today
  they keep what they started with); fades for games and ports starting
  and stopping on a headset, if the distortion is still heard there.
- **PortMaster (2026-12-02's decision to keep ChaOS's setup as it was) is
  replaced** (2026-12-23): "On track", 5.
- **Public:** 2.7.7 (`main`); 2.8.5 drafted (above). Public 2.8.0 never
  shipped: wip/pub-2.8.0 is superseded by 2.8.5.
- **Diatom:** 0.9.26 in 2.8.5-test, on `chaos-diatom` **wip/state-hotkeys**
  (800ae54); its `main` is still 0.9.25: pushing main waits for the
  maintainer's word. **Installer:** 1.1.0.

## Staged, waiting for the maintainer

- (Superseded by Public 2.8.5, drafted.) **Public 2.8.0**, pushed as `wip/pub-2.8.0` (90a5527, with the drafts
  commit): Pre-Release's tree minus Pro Detect (`PLASTRON_REV`,
  `dist/brick/plastron`) and minus the Hardware Test kit, with main's
  `pages.yml` and the website's 2.8.0 additions (headphones, Turbo Speed,
  Trebuchet's credit; no test kit). Base 2.2.0. It needs the fixes below
  cherry-picked in if they go Public too (at least b37d7ae's pipefail in
  checks.yml and release.yml, and the shortened hints), a launcher rebuilt
  for 2.8.0, and the maintainer's word. Then Pages deploys the site with
  the release.
- **Before Public:** the maintainer tests test6 (ports with sound, with and
  without a headset; Bluetooth turned on from the menu; Turbo Speed) and an
  update from 2.7.6 and 2.7.7 (card fully copied first: `dd`).

## In 2.8.1-test1 (draft), from `wip/next`

The 2026-11-27 list, with the separate review's findings fixed (log
entries 2026-12-02). Cherry-picked onto `testing` whole (the tree the same
as wip/next's) and released as a draft: CHAOS_VERSION 2.8.1-test1, the
launcher rebuilt for it. Try it with ChaOS Installer's Update and
CHAOS_IMAGE set to the draft's ChaOS-v2.8.1-test1-brick.img.xz.

- Muse keeps the Bluetooth headset after a game or a port (0d1c336).
- No compiler warnings, native or Brick (`src/fits.h`: a cut path is given
  up on, cut text is `cut_ok`); CI fails on a new one. CI's `make check`,
  the release's image build and the Brick build now fail when they fail
  (pipefail: from d8c47e0 to b37d7ae a failed check went green).
- RomM: a save state named out of its folder by the server isn't used.
- `make check-menu-hints`: every hint measured in both fonts; four that
  slid shortened (RomM, Sync Saves, itch.io Key, Sort Game Boy Games).
- PICO-8 plays through a connected headset, as ports do.
- Bluetooth: the reconnect loop dials as TortOS's does, games included
  (the maintainer's exception to gaming first, in CLAUDE.md); "starting"
  while boot brings it up (90 s at most); on saved only when it came on; a
  failed power says so.
- From TortOS 2.3.0: refused uploads say why (1f6fa00), a shared
  track-name start left off (50bb486, with ChaOS's rename follower made to
  match), "Open in a web browser" (f31dfe8), the systems limit (db7390c by
  hand: 30 listed, a slot each for Favorites, Recently Played and Muse).

Needs a Brick before it goes out (each commit says what):
- Muse -> game (in-game menu) -> Muse and Muse -> port -> Muse with a
  headset: chaos.log "muse: sink bt_.. after N tries".
- PICO-8 (a cart and Splore) with a headset; the volume keys in it.
- A headset switched on mid-game comes back to the game's sound.
- Bluetooth screen opened just after a boot with it on: "starting", then on.
- Tidy names on an audiobook folder whose files share a start: the place
  kept.
- A refused upload in ChaOS Transfer says why.

For the maintainer to decide: refused uploads are now read in full before
the answer (upstream's way), unauthenticated ones too - a client without
the PIN can hold a connection while it trickles; keep closing at once for
401/403? A set left alone for a name too long says "Name taken" (wrong
reason, rare).

Next on the list: the Game + Muse Screen Lock investigation. Waiting on the Brick Pro: its L3/R3 for ports (probably SDL
b17/b18, `src/portsticks.h`) once the ChaOS Pad Test shows them
(`docs/brick-pro-test-plan.md`).

## Proposed, not yet approved

- **In-Game CRT Filter (his, 2027-01-02 09:26, 09:28): the filter over ports and PICO-8 as they are played**, its settings its own, from a row in their power menu. Looked at, not started. **PICO-8:** all of it,
  through res/pico8/overlay.c, which is in PICO-8 already and draws over each frame (a second picture, multiplied in; the settings read again as the power menu closes). **Ports:** each draws the screen itself (SDL,
  LÖVE, Godot, mono, 32-bit), and hooking them all risks some of them. The display engine can lay a picture over any of them at no cost to the game (device_note does, for popups), but it can only darken: scanlines and
  Dark Corners, no colored grille or dots, and no making up the light lost. To be tried first on a Brick: a whole screen's layer with the popups' and the volume line's, and memory bandwidth in a heavy port. The power menu's
  rows go from three to four: port_power_prompt goes by position (sel 0, 1, 2), to be by id first. After 2.9.9-test, unless he says otherwise.
- **GameCube (Dolphin), asked 2027-01-01: no.** Dolphin asks 2 GB of memory at least and a flagship phone's chip; both Bricks have 1 GB and four
  Cortex-A53 (A133P). **PSP (PPSSPP), then N64, are the ones to look at**, each a program of its own as Deadcast is; a trial first, on a Brick.
  **Static recompilation, asked the same day:** the game's code is turned into C ahead of time, one game at a time. N64Recomp (N64) is the one that
  could suit a Brick, if a lighter renderer than RT64 can be used (not tried); GameCube's (DolRecomp, gcrecomp) fixes the processor, not the graphics.
  After PSP and plain N64. Players would build from their own copy: no game code in ChaOS.
- **More systems that suit the Brick, asked 2027-01-01 (none tried):** Sega CD first (Genesis Plus GX, already on the card, plays it; needs a shelf,
  the player's BIOS, disc swapping and saves looked at), then arcade and Neo Geo (FBNeo), WonderSwan and Color, 32X (PicoDrive), Lynx, Pokemon Mini,
  Atari 2600. Whole-number sizes on 1024x768: Sega CD, 32X and Neo Geo 320x224 x3; WonderSwan 224x144 x4; Lynx 160x102 x6; Pokemon Mini 96x64 x10;
  DS 256x192 x4 (one screen, exactly the panel) or both stacked x2. Each new core: its license and speed on a Brick first.
- **With the cores already on the card, asked 2027-01-01 (read from the cores, none run):** Sega CD (bios_CD_U/E/J.bin) and SG-1000 (.sg) in Genesis
  Plus GX; NAOMI (naomi.zip) and Atomiswave in Deadcast; Famicom Disk System plays from the NES shelf already, a shelf of its own is all it lacks;
  Super Game Boy colors and borders in mGBA; Satellaview and Sufami Turbo in Snes9x 2010, little worth it. 32X needs PicoDrive.
- **A DS emulator of our own, asked 2027-01-01:** not from nothing; melonDS (GPLv3, has an ARM64 JIT) timed on a Brick first, then lightened if it
  is close. SeedlessDS is public and quick on weak handhelds, but its core is rebuilt from DraStic, which is closed: not used unless DraStic's author
  agrees, whatever its own license says.
  **Better than all three: DSperate** (beebono, GPLv3; ZyperOS uses it, through thwonp's libretro wrapper, dsperate-lr). Its page: written clean-room
  from how DraStic works, no DraStic code in it, studied from a build DraStic's author let out; software drawing by default, no BIOS needed, states.
  A MinUI pak for it exists (josegonzalez). Time this one on a Brick first, in place of melonDS. Credit as its authors ask.
  ZyperOS's twelve patches to it (GPLv3; each explained in its `mk/build-dsperate.sh`, read 2027-01-01 at dd636b4, on DSperate v3.4.1; 4.4.2 is out,
  so see which it still needs): speed: thread layout, two 3D bands, rotated backgrounds, no second frame copy, JIT hot and cold code apart; put right:
  clock, JIT memory kept after a game, 3D threads made at load, 2 GB cap on unpacked zips, language; build: PGO; local wireless flag. Measured on a
  Pixel 2 (Cortex-A35), not a Brick. Its thread layout runs real-time on three cores: looked at against Diatom's own threads before it is taken.

- **Dreamcast saves faster** (he asked why they are slow, 2026-12-31). A state is
  about 26 MB of memory, packed with zlib's usual level (Deadcast's
  `archive/rzip.cpp`, `compress()`): level 1 should take much less time for a
  somewhat bigger file, read by the same code. Measure on a Brick first.
- **The volume and brightness line in ports, PICO-8 and Dreamcast: BUILT on
  `wip/next-2.9.6`** (the maintainer, 2026-12-26: "add the volume/brightness bar
  into both"; before it, "without it causing issues"). Three plain-colour
  layers of the display engine's own above fb0's (`src/displayer.h`,
  `device_bar`): no picture in memory, nothing drawn in fb0, the game never
  stopped. The struct is held to the kernel's header; how it looks and that
  nothing blinks only a Brick can show.
- **More shaders, for every console, Dreamcast included** (the maintainer,
  2026-12-26, 17:17: "To keep Pre-release ahead of Public ... more popular
  shaders, that would work well for the Brick, cover shader areas that we
  haven't covered ... optimized like the rest ... appropriate for the console").
  Looked at (libretro's glsl-shaders, rendered on a drawn scene, sent to him):
  every console but Dreamcast has a shader; TV ones crt-lottes-fast and
  Scanlines, handhelds PT and lcd3x. Proposed: TV: zfast-crt (GPL-2+),
  crt-easymode (GPL), Sharp Pixels (sharp-bilinear, public domain), Smooth
  (MMPX at 2x, MIT). Handhelds: lcd1x (GPL-2+), Dot (public domain), Sharp
  Pixels. Dreamcast: TV scanlines and a grille in Deadcast's last pass
  (core/rend/vulkan, DrawFrame's quad), on the GPU, its cost unmeasured. Left
  out: crt-1tap (much like Scanlines), hyllian-fast (its colors came out
  tinted here), crt-geom, crt-royale (too heavy). **All seven approved and built;
  zfast-crt, crt-easymode and lcd1x taken out again** (the separate review:
  they are GPL, and Diatom loads Snes9x 2010 and Genesis Plus GX, which are
  non-commercial, into the same program); they are in `wip/shaders`' history
  (up to chaos 764d957), and in their place are
  Soft CRT and Bright CRT (ChaOS's own, shaders/tv) and LCD Grid (from lcd3x),
  about a third of crt-lottes-fast's cost or less here. The other four stand
  (2026-12-26, 17:57: "yes, build them to add to the pre-release"), on
  `wip/shaders` in chaos and chaos-diatom (0.9.38), in test image 15; the
  Dreamcast one is Options > Shader. Not on a Brick yet: their speed
  (`shade: ... ms average`), Smooth on a 480-line PlayStation game at Auto above all
  (look_heavy raises only crt-lottes-fast), and what Dreamcast's costs.
- **TortOS 2.4.0: taken** (his word, 2026-12-26), as above. Not taken: his
  album order (ours has it), his Lore shelf.
- **Button Mapping for ports: BUILT on `wip/next-2.9.6`** (the maintainer,
  2026-12-26, 12:51: "Yes, build the key screen"; "make sure that none of the
  ports work will mess up portmaster ... and its own updates"). src/portmap.*,
  res/ports/bin/chaos-keys; the changed keys go into a copy of the port's list
  in /tmp. Tried against both mappers' own readers (their source) on 1,067
  lists in PortMaster's catalog that a script names plainly, 95% of the ports
  that have one. Not on a Brick. Ports that read the pad themselves (about a
  third) have no such list: they would want the pad's own mapping swapped. A
  Controls page from a port's notes (1,288 have a table) is left, not asked for.
  Six ports start the mapper with two lists (Isaac's launcher and game): one
  set of keys can't serve both, so only Fix Double Buttons is offered there.
- **The drawer in Dreamcast: BUILT on `wip/next-2.9.6`** (the maintainer,
  2026-12-26, "can we finish adding the drawer on dreamcast?"). In the
  --dreamcast process, drawn by the CPU, so it is the same with either GPU
  driver. Music plays on into a Dreamcast game and back out; the game is quiet
  with it (Deadcast's SETQUIET, no sound device open, so a headset is Muse's).
  Ports and PICO-8 stay without (his word). SELECT and START open Muse and
  Lore in full from Dreamcast's in-game menu too (his word, 2026-12-26). Needs a Brick: how smoothly it
  slides, a Bluetooth headset, a game's speed with music on.
- **1.19 GPU driver for all of ChaOS: his word, in every release from here**
  (2026-12-26, 11:07). On `wip/next-2.9.6`, no longer a trial. It held the
  GPU's power on for good; gpu-km-power.patch lets it go 0.1 s after the last
  picture, as TortOS's 1.11 does. Not on a Brick. The log says how much of the
  time it is off ("gpu: its power off"). If something draws wrong after a
  rest: with debugfs mounted, `idle:0` into sunxi_gpu/write keeps it on.
  Not seen on it yet: Dreamcast twice in a row, PICO-8.
  Now possible, not asked for: Dreamcast's menu and drawer drawn by the GPU
  like every other, with the launcher staying up.
- **Aspect's shape: BUILT on `wip/next-2.9.6` (approved by the maintainer,
  2026-12-25, 14:55).** A row,
  Aspect Shape, under Display Mode, for NES and SNES alone and only while it is
  Aspect: **TV** (as now, the default) or **Square Pixels** (hint: "8:7 on most
  games"; no "8:7" in the name). Crop Overscan stays as it is, NES's default
  Top & Bottom too, and the shape follows the lines it leaves. What was asked
  (a player's request, a choice of 4:3 or 8:7):
  NES and SNES the full height of the screen but with square pixels, as
  RetroArch's "uncorrected" or 8:7; only Integer gives that today. Aspect
  takes the shape the core reports (Diatom's src/scale.c, target_aspect), so
  this is one more choice beside Display Mode, per console and game: Diatom
  and the launcher both, with overlays, shaders, Crop Overscan and
  screenshots looked at.
  What he means, made sure of (14:47): square pixels ("8:7", 256x224 as it is)
  or the TV's 4:3, both the screen's full height. On the Brick, worked out:
  square 878x768 (NES's whole 240 lines: 819), 4:3 all 1024x768; Aspect today
  is between, 8:7 *pixels*: 1003 wide (NES's 240: 936). So the row names the
  look, not "8:7", which means both. Square at full height is 3.43 to 1: rows
  uneven without a shader.
  **Which consoles (14:49), read from the cores:** only the square one is to
  add, and only NES and SNES want it. Genesis is close to 4:3 today and square
  would be wider and shorter (1024x717); its 256-wide games would gain. Master
  System square is Integer's 4x, the whole screen, already. PC Engine changes
  its width in games: left out. Game Boy, Color, Advance and Neo Geo Pocket
  are square already; Game Gear's wide pixels are the real one's; PlayStation
  and Dreamcast were made for 4:3. FCEUmm has it as a core option (fceumm_aspect
  PP), Snes9x 2010 as snes9x_2010_aspect uncorrected, set as Crop Overscan
  sets its own (src/overscan.c), so perhaps no Diatom change; but Snes9x's
  takes a 512-wide picture as twice as wide: to look at first.
  **NES's lines (14:51):** ChaOS crops 8 at the top and bottom unless told not
  to (Crop Overscan), so NES is 224 lines, the same sizes as SNES: 1003 today,
  878 square. With Off it is 240: 936 and 819. The other cores (Nestopia,
  Mesen, QuickNES) keep the crop and the shape as two settings too, and work
  the shape out from the lines left.

- **Crop Overscan for SNES** (the maintainer asked, 2026-12-25, 15:08, if it
  had been missed): not missed. The SNES draws only the 224 lines a TV showed,
  and Snes9x 2010 has no crop option. Trimming a game's blank strip at an edge
  would be ChaOS's own crop, in Diatom or the core. Asked him for a game.

- **The menus' orange border as a gradient: built, in test image 1 of
  2.9.5-test (approved by the maintainer, 2026-12-24 19:12).** He chose
  it from pictures ("half the last one (10)"), over a wider one, a 3D one and
  ones that fade quicker. Exactly: 10 pixels, inside today's outline (nothing
  outside ui_panel's rectangle), the accent colour solid where it meets the
  box and clear at the outer edge, in even steps, round the corners too; the
  box behind it 99% solid. ui_panel (src/ui.c) draws nearly every one;
  UI_PANEL_BORDER is 12 today, and the save/load frame's `bw` matches it, so
  look at both, the keyboard, the light theme and Diatom's own menus. Pixel
  Burst has its own frame. The picture was made pixel by pixel each time: on a
  Brick make it once a size and keep it.

- **Notifications (the maintainer asked, 2026-12-24): built on this branch,
  in test image 4, not yet tried on a Brick; separately reviewed, its
  findings fixed.** The shelf's pill (src/notices.c) says when
  Syncthing syncs and how far a game sent from RomM's page is, beside the
  updates and favorites it already said. B hides it on the main row; System
  Settings > Notifications turns each off, and holds Update Available Dot and
  Battery Warnings. A RomM game now downloads in a process of its own
  (--romm-install) instead of behind a panel over the shelf, stopped during
  games. Syncthing's state is asked over the loopback by sth_watch.
- **Repair Ports** (2026-12-24; the maintainer asked about wiping every port
  and moving saves to fresh ones): not a wipe, since a port's folder holds
  game files the player copied in, saves are kept in a different place by each,
  and some (GTA Vice City) aren't in the catalog. Instead: list the ports whose
  program files are older than PortMaster's, and for those picked move the old
  program files aside, install fresh ones, leave game files and saves.

- **Put back a kept resume from a menu** (from the review, 2026-12-24): states
  in Saves/.romm-backup/States can only be copied back by hand.

- **Left out of the ports work (2026-12-23), on purpose:** overlayfs (a port's
  / with room: what asked for it is answered without), and the GPU driver's
  DDK 1.19 (ours 1.11): its libraries are closed, nothing seen needs it, and it
  would change every game's drawing.

- **RetroAchievements: pings during play, and registering ChaOS** (found
  2026-12-16). rcheevos pings every 2 minutes while a game runs (game id,
  rich presence, the hash): it keeps "playing now" and rich presence on the
  profile; without it the profile shows the game as last played. It is
  network work during a game (CLAUDE.md: nothing runs during games), so
  the maintainer's call; the launcher's 10-a-second game tick could send
  it through the one async slot. Registering (only needed for hardcore):
  a DM to RAdmin on retroachievements.org (not GitHub or Discord); ChaOS
  public at least 6 months (it is); a unique, stable user agent in the form
  `ChaOS/2.8.13 (Linux) pcsx_rearmed/r26` (now `ChaOS/<ver> ( github URL )`,
  and a version with "-test" isn't the numeric version it asks for); and
  hardcore's sections A to G: achievements list on the device, hardcore
  turning off save-state loading, rewind, cheats, slow motion and frame
  advance, no memory tools. A change of user agent reaches every service
  ChaOS talks to (MusicBrainz asks for this one).
- **Wi-Fi: join a hidden network, and the regulatory country** (the audit,
  2026-12-16). No way to type a network's name (scan_ssid=1). No country=
  in wpa_supplicant.conf: the world domain keeps channels 12 and 13
  passive and 14 off; a country from the time zone would open them, but a
  wrong one is unlawful, so asked rather than guessed.

- **Kernel optimization: ON HOLD, at the maintainer's word (2026-12-16), but
  for the Brick Pro's amp gate and the fallback kernel it needs: both built
  2026-12-17 on `wip/pro-kernel` (Known bugs 4); step (2) below is done.**
  Planned in its own chat (2026-12-13), nothing built. The plan there, in
  order: (1) measure first, with a read-only baseline kit like the Battery
  test (kernel arguments, time at each CPU speed, GPU clock, temperatures,
  memory, kmsg errors, plastron's /tmp/boot-times), on a Brick, a Hammer and
  the Pro, over 12 cold boots; (2) a fallback kernel in boot.scr (a boot
  count in a spare RTC register, cleared at the launcher's first frame; the
  last good kernel after two failures) before any kernel change, with the
  full boot-path review; (3) brick-pad's 10 ms poll (about 5 ms per press on
  both devices), module only; (4) Pro-only items the numbers justify (GPU
  lower steps, sdc1 at SDR50); (5) the Brick's findings sent upstream to
  Eric (GPU steps, sdc1, KPTI, the AXP message). Left alone: CPU voltages,
  cpu-supply, EAS, CMA, framebuffer pages (Diatom needs three), ION, zram
  (swap is compiled out), commit=60, thermal trips, Pro panel timing, TWI6
  recovery, loglevel, uart1, Bluetooth LPM. Each change by test image,
  every update path, a separate review, Pre-Release first.

- **One repository for ChaOS, Diatom and the installer** (the maintainer,
  2026-12-10, to discuss in its own chat, before the squelch fix or after):
  whether folding chaos-diatom and chaos-installer into chaos would make
  the work simpler now that ChaOS and the Pro support have a baseline.
  **Discussed 2026-12-10, nothing decided:** the session's view, Diatom in
  (git subtree into diatom/, its MPL-2.0 LICENSE and notice kept, tags
  prefixed, its checks on diatom/ changes; one commit for a protocol change),
  the installer out (installer releases in chaos would become GitHub's
  "latest" and installers in the field read ChaOS's latest with no filter;
  field installers also read ChaOS-Installer's own latest). After Public
  2.8.11, in a chat of its own. To ask: how often upstream Diatom is taken.
  Things to weigh then: Diatom's GPL source tarball and notice, its own
  version and tag, the installer's release on a push to main (build.yml)
  and its auto-update reading releases, the installer's lack of a
  Pre-Release channel, CI time on every push, history kept (git subtree),
  and links and forks pointing at the old repositories.

Ideas the maintainer means to come back to: bring these up when asked
what else could go into ChaOS. Discussed 2026-12-03 unless dated.

- **PICO-8: the Brick Pro's left stick as its d-pad**, beside the d-pad (the
  maintainer, 2026-12-10). PICO-8 is the player's own binary run by the
  launcher (src/pico8.h), reading SDL's controller; the stick would be
  mapped onto the d-pad there.
- (Done, in Known bugs: the ANALOG Button row, 2026-12-10, answers "real
  analog sticks in games that don't switch the pad themselves".)
- **A shell on the Brick over its USB cable, for a session to test with**
  (the maintainer asked, 2026-12-09: "ADB over USB"). The Brick isn't
  Android, and its image has no ADB, SSH or telnet server; its cable already
  speaks NCM (a network to the computer, plastron patch 0040). It would need
  a small shell server on the card, off unless switched on in a menu (never
  during games), and a session's computer shell able to reach that link,
  which isn't yet known. What it gives: logs, timings and commands without
  moving the card; not the screen or the sound.

- **Update from the card:** install a downloaded release (a draft included)
  from the card, without wiping it.
- **Muse: Shuffle All: CLOSED** (the maintainer, 2026-12-26): Classic's
  Shuffle Songs is it.
- **Muse: track order and names from tags:** within an album, disc number
  then track number then file name; the title tag for the name shown;
  optionally year to order an artist's albums, album artist so a
  compilation stays one album. Folders still decide which album a song is
  in (a bad tag can't scatter one). No renaming needed; no tags, file-name
  order as now. Boot stays quick: names are read at boot as now, with
  numbers remembered from before (the settings db, keyed by path, size and
  date); new or changed files are read after boot while on the shelves or
  in menus, never during a game, and Rescan Folder reads them too. An album
  already playing isn't reordered under the player. src/tags.c (Lore's)
  reads ID3 and MP4 tags: add TRCK/TPOS and trkn/disk; FLAC, Ogg and Opus
  need a Vorbis-comment reader; WAV has none. About 1 ms a file on the
  Brick (2026-11-16), so the read-after-boot matters for big libraries.
  From a proposal the maintainer shared, "TortOS Muse: Metadata Track
  Ordering + Shuffle All".
- **Save import: STOPPED (the maintainer, 2026-12-06: too risky).** Don't
  bring it back unasked. Tried rename-only (`.sav`/`.mcr` to `.srm`); never
  pushed. Why: Diatom loads what fits of a wrong-sized save and the game
  writes over it; moving the original out of Saves/ deletes it on every
  device Syncthing shares with; a resume state writes its own save over an
  imported one; moves between folders aren't whole on exFAT in a power cut;
  and progress after an import never goes back to a device that reads
  `.sav`. Found on the way: `.ldci` is RetroArch's note of the disc last in
  an `.m3u` game, not a save: ignored, harmless. Sizes the shipped cores
  keep: mGBA by the Game Boy header, but 256 bytes for MBC2 and MBC7, and
  128 KB for any GBA game; snes9x2010 by the header, 32 KB for Super FX;
  fceumm 8 KB, 32 KB for mapper 5; Beetle PCE 2 KB; Genesis Plus GX up to 64 KB;
  Beetle NGP uses no `.srm`.

- **Battery accuracy, audit first** (the maintainer's "Battery_Plan"):
  measure before changing anything. Its first step, the log lines, is in
  2.8.5-test's work; next, read them from Aquilus's card. Keep the 3310/3270 mV safety
  thresholds. Start with one log line at power-off and one at boot giving
  percent and mV (no names or IDs), so a card's log answers Aquilus's
  question (2026-12-03: 63% to 55% in about 24 h off, 91% to 85% in the
  hour after charging, same as stock): if the mV fell too, the Brick is
  drawing power while off (about 10 mA, high for a real power-off: ChaOS
  does run busybox `poweroff`); if the mV held and the percent moved, it
  is the gauge re-estimating at boot. An optional Battery Info screen
  after that. The load-compensated estimator ("Replace Kernel Battery
  Percentage": OCV table, EMA, monotonic clamp) only if the audit shows
  the kernel's figure is wrong, and kept in the launcher's memory (it is
  resident during games), not a /tmp file; nothing extra runs in a game.
- **Battery: the maintainer's next (2026-12-08): read it as well as ChaOS can,
  and a charge limit with a way to force a full charge.** With the audit
  above, and the maintainer's "ChaOS Battery, Charging, and Performance
  Improvements" (ideas seen elsewhere; no code copied). What is known:
  - **On the charger:** `axp2202-usb/online` beside the battery's `status`,
    one place that says unplugged, charging, full, or plugged in and not
    charging. ChaOS reads `online` only for ChaOS Transfer's cable today.
  - **Readings:** capacity, status and `voltage_now` are read. Current, its
    average and the charge counters aren't: which the AXP2202 driver really
    fills in is to see on a Brick (a name in the kernel isn't a reading).
    Missing is missing, never 0. Nothing extra runs in a game.
  - **Accuracy:** read the battery lines of real cards first (63% to 55% in a
    day off, Aquilus). The 3310/3270 mV safety points stay.
  - **Audit, 2026-12-08 (`wip/battery-2.8.10`; nothing built, the plan is with
    the maintainer).** Read from plastron 2af44bf's patched kernel source and
    TortOS 2.3.0's released image; nothing yet from a Brick:
    - The driver (axp2202_charger.c) gives percent, voltage, status, time to
      empty and to full (the chip's own estimates, unproven), and a `temp`
      that is always 0, by its code. No current, no charge counter. The chip
      has a current register (0xca), whose zero point isn't documented.
    - Neither the Brick's released kernel nor the Pro's has an end threshold.
    - The chip stops charging at a set voltage (0x64: 4.0, 4.1 or 4.2 V; the
      higher settings are unsafe for this battery) and has a charger switch
      (0x19 bit 1). The driver writes 0x64 once, at boot, to 4.2 V. Off with
      the cable in, the boot loader powers off again and the chip charges
      alone. Whether it keeps either setting while off: not known.
    - The fix for "plugged in" must keep two facts apart: power is in
      (`online`: Auto Off, updates) and the battery is charging (the
      3310/3270 mV points). Merged, a weak charger would switch the safety
      points off. `online` with a USB-C headphone adapter in: to see.
    - A Public base with a kernel of ChaOS's must not be marked `+p`:
      upd_not_for_this_device takes `+p` for Pro Detect.
    - **Another system on the Brick** (the same plastron kernel;
      read for what it found, nothing copied): its limit (kernel patch 0047)
      never turns the charger off. At the limit it holds the cable's input to
      100 mA, under what the Brick draws, so the battery falls 2 points and
      charges again; let go at shutdown, so off it charges full. Its pull
      request (#523) says none of it was confirmed on a Brick. Its empty point
      there, 3400 mV, is a guess by its own comment; ChaOS's are measured.
      Nothing found on the gauge's accuracy.
    - **So perhaps no kernel change:** ChaOS's kernels take a write to
      `axp2202-usb/input_current_limit` already (plastron's 0045;
      plat_cable_slow_charge uses it). The launcher could hold it itself, from
      the reading it takes every 5 s. To settle: the limit put back at power
      off, after a launcher crash and after ChaOS Transfer; a cable pulled at
      the limit; a port running. Proposed, not tried.
    - tyrannotorus's Battery Care Pak (NextUI, the Brick) turns the charger off
      (0x19 bit 1) and says the Brick then runs on the cable, and that off it
      charges to 100%.
    - **Measured on the maintainer's Brick, 2026-12-08** (ChaOS-Private's
      `Battery/`, with the test, a read-only port): `online` follows the cable
      exactly, a wall charger and a Mac both 3 A; CPU, GPU and memory
      temperatures read, the battery's always 0; the current register never
      moves, its sensor being off (0xc0 is 0x03, and the driver never sets
      it): left off, as it shares that register with the voltage's. Time to
      full settles in about two minutes. Off, 2 to 4% a day over three gaps of
      20 to 26 h, and 3% in one of 9 h (the logs' own lines). A USB-C adapter
      that plays on no computer either: `online` 0, USB_HOST 0.
    - To come: the charge and the drain test. The drain test is now the
      Power Baseline kit (2026-12-18, Known bugs, "Battery drain: suspects").
    - **Shown only in the menus and on the shelf** (the maintainer): nothing
      refreshes the reading on screen in a game, as now; the safety check every
      5 s and the dot stay.
  - **A charge limit in the kernel, if the above fails.** The Brick Pro's kernel, built here
    from plastron 2.3.0's source, has no `charge_control_end_threshold`
    (looked for in ImagePro, 2026-12-08), nor has the Brick's, TortOS's own
    2.3.0. The one seen elsewhere is GPL: a patch of ChaOS's own, or one
    taken with its licence and credit, the maintainer's choice. Then a new
    base: a whole-system update, a Brick kernel built by ChaOS for the first
    time, and on Public too if it goes there. Boot-path work: the full review.
    Ask Eric whether he would take it upstream.
  - **The row:** off (100%) by default, shown only where the kernel takes it,
    the value read back after it is set. **Charge to Full Once** beside it:
    until full or unplugged, then the limit again. To find out on a Brick:
    whether the limit holds while the Brick is off, after a restart, and
    what `status` says at the limit (the known bug above).
  - Speed: Performance (src/cpumode.h) and fast forward's clock are there
    already; Logging > Performance times frames. A repeatable test first, before any clock is changed.
  - Temperature with it, as in the feature review below.

- **iPod: Muse and Lore as a sixth-generation iPod Classic** (the maintainer's
  "ChaOS Muse & Lore, Complete iPod Classic Experience", 2026-12-08). Menus in
  two panes with the album's art, Cover Flow, Now Playing, the lyrics screen
  as Lore's read-along; one set of UI parts for both; playback, art, read-along
  and places kept as they are. **Phase 1 first: an audit and a plan, no code.**
  To settle in it:
  - The slider, wanted as an L1/R1 lock, is the mute switch (gpio243).
  - L1/R1 are previous and next already; holding to seek, A and the rest
    against the buttons as they are now (docs/guide.md, Muse and Lore).
  - Genres, Composers and artists by tag need tags Muse doesn't read: "track
    order and names from tags" and "Shuffle All" above belong to it.
  - It parts from TortOS's Muse and Lore: what taking Eric's updates costs.
  - ChaOS's own drawing in the iPod's spirit: no Apple artwork, icons, fonts
    or logos, nor a pixel copy of its screens.
  - src/coverflow.c draws tilted cards already: to reuse.
  **Phase 1 done 2026-12-18** (the audit and plan in ChaOS-Private's
  `iPod/`). Settled from the source: the slider is the mute switch, read
  once a frame already (brick.c 824), and it mutes Muse and Lore too, so a
  lock collides with it (his choice; the Pro's switch unconfirmed, none on
  the Pixel 2); ChaOS has no suspend, the "sleep screen" is the F1+F2 pocket
  lock; music and books already come back paused at their place after
  power-on; the read screen has no manual scroll; tracks are ordered by
  file name, no track number, genre or composer read; shuffle is one
  album's. Plan: phase 0 the bugs; 2 tap/hold and the slider; 3 shared
  Classic parts in new files; 4 Muse Classic beside the shelf (a Muse Style
  switch); 5 Lore Classic, scroll and follow; 6 sleep and power; 7 extras.
  **A player's case it must fix** (Discord, 2026-12-18): about 270 tracks,
  nearly each its own artist and album. Filed by artist and album, the
  music stops after every one-track album; flattened into Singles, it plays
  on with Singles' one cover for every track. Not a bug, how it works: a
  queue is one album, a cover belongs to an album. Phase 4 fixes both:
  queues across albums (Songs, an artist, Shuffle Songs, playing on into
  the next album) and the playing track's own cover (a Singles track's own
  embedded picture, extracted per file as an album's is). Its test: 250
  one-track albums, and the same in Singles, played through, every cover
  right.

- **Languages (i18n):** a language row, strings by key with English as the
  fallback, translation files on the card, completeness shown per
  language. Large: every menu string moves to keys, `make check-menus`
  and the fit checks run per language (longer words overflow), and Chinese,
  Japanese and Korean need a font with those glyphs (size on the card and
  in memory). Regional date/number formats after. From
  "ChaOS i18n Foundation". Borrow from Knulli (the maintainer recalls it
  has the widest language coverage): Knulli is a Batocera fork, so its
  menus' translations are Batocera's EmulationStation ones, gettext .po
  files (batocera-emulationstation is MIT), kept up by Batocera's
  translators. Use the same format (.po, the English text as the key) so
  their translators and tools fit ours, and take their wording for shared
  terms; check the licence of each file taken (the Batocera-specific
  strings live in batocera.linux, under its own terms) and credit it. Then
  list for the maintainer every string with no match: for each, the
  maintainer gives a plain name to translate, or keeps it as a ChaOS
  name left untranslated in every language (Muse, Lore).
- **Dreamcast discs converted by ChaOS** (the maintainer, 2026-12-24 22:10: a
  tool in a later update; until then the notes say how they are laid out).
  Redump's `.cue` and `.bin` files, and zips, made a `.chd`. On his Mac,
  chdman 0.242 kept the disc's layout, checked sector by sector: 74 s for
  1.19 GB on four of its cores, so many minutes on a Brick. First to try,
  and much less: `.cue` on the shelf as it is, which Deadcast has a reader
  for (core/imgread/cue.cpp).
- **TortOS 2.4.0** is out (2026-12-21), looked at, nothing taken for 2.9.3:
  ebooks in Lore (EPUBs in Books, autoread), Tidy names for music and
  audiobooks, album order from FLAC, Ogg and Opus tags.
- **Built, in 2.9.5-test's test images: Dreamcast through Deadcast** (a standalone Flycast fork for the
  tg5040, Vulkan to /dev/fb0): run like a port, the launcher handing off
  and waiting, with its saves and VMUs in Saves/ and BIOS in Bios/, not
  NextUI's .pak paths; its wrapper's performance governor restored after.
  Check its Vulkan and libcurl needs against the ChaOS root, that it is
  quiet in the background (no network during a game), its licence, and
  how it plays on the Brick and the Pro before any row for it. From
  "Integrating Deadcast into ChaOS".

- **LED control** (2026-12-03, the maintainer's brief "ChaOS Native LED
  Control Suite"): colours for the light bar, shoulder and F1/F2 LEDs, and
  the Pro's stick rings: theme colour, box-art colour, brightness, and
  sleep, charging and low-battery states, from NextUI's LED settings and
  Eric's LED'oh!. What the code says (checked 2026-12-03): ChaOS writes no
  LED today, only lists the light nodes at boot (`lights:` in the log).
  The brief's `/sys/class/led_anim` (frame_hex, effect_enable) is TrimUI's
  stock kernel's engine and isn't on plastron: TortOS d729ba2 found 69
  plain channels in `/sys/class/leds` (sunxi-leds, all off until set) and
  led_anim's opens failing. So it's built on those channels, and the
  probe walks them, not led_anim's indices; on the Pro too, where the
  stick rings' count and order are only a guess until probed. No
  separate led_daemon: the launcher, resident during games, sets the
  colours when something changes (a game starting, charging, low
  battery) and nothing runs during a game; animation only where a kernel
  trigger runs it without the CPU, else still colours. A "Lights" sub-menu
  (rows by id). Off by default, so nothing changes for anyone who doesn't
  turn it on. Same on the Brick and the Pro.

- **From the feature review** (2026-12-06, the maintainer's "ChaOS Feature
  Review: Independent Feature Development Inspired by Other Custom
  Firmware"; ideas only, ChaOS's own code, nothing copied). To look into,
  none approved. Suggested order: crash notice, rumble, temperature in
  the logs (with the battery audit), battery time left, Deadcast.
  - **Crash notice:** Diatom already sends `EXIT reason=crash signal=`,
    the launcher logs it and clears the resume marker (no boot loop), but
    the player sees a plain return to the shelf. A short notice on return,
    and the same for a port that exits abnormally. Launcher only.
  - **Rumble:** the Brick has a motor; Diatom offers cores no rumble
    interface, so nothing ever rumbles (Drill Dozer, Pokemon Pinball,
    DualShock games on PCSX). Diatom drives the motor (its node on
    plastron's kernel to find on a Brick); On/Off and strength in Controls.
  - **Temperature:** nothing read today. First `thermal_zone*/type,temp`
    on a Brick, added to the existing log lines; any warning from the
    kernel's own trip points, not another firmware's numbers.
  - **Battery time left:** after the battery audit; rate kept in the
    launcher's memory, a rounded figure ("about 3 h") or "Measuring" on a
    Battery Info screen; nothing extra in a game.
  - **Updates:** sha256 before unpacking, `.part` and rename, the
    installer's read-back already there. Gaps: a broken download starts
    over (a resumed download, if logs show it matters); rollback is "Update
    from the card" above, not a second system. Delta updates: no.
  - **ChaOS Transfer resume:** progress and part-file cleanup exist;
    resuming needs offset uploads (app.js and httpd.c). Only if players
    report lost large transfers (ask on Discord).
  - **Powered-off charging:** first, on a Brick, whether a charger
    starts an off Brick at all; if so it is boot-path work.
  - **In-game settings:** mostly there (Display Mode, Integer, Crop
    Overscan, Shader, Overlay, Performance, Controls, Cheats, per-console
    core options). Add named options one at a time, not a raw list.
  - **Audio:** Audio Channels (stereo, mono, left, right) is there
    already, in Diatom (proto=8); whether Muse and ports honour it to
    check. Equaliser later; no boost above maximum (distortion, the
    speaker).
  - **Time zones:** checked list with DST already; no automatic
    detection (it sends the address to a third party); a region-first
    picker is low value.
  - **Game Boy wireless link:** mGBA's libretro core has none; Gambatte's
    network link (to confirm on the build we'd ship) would cost save
    states if it replaced mGBA, so opt-in per game only. Research.
  - **More systems:** Deadcast first (Flycast also runs NAOMI and
    Atomiswave); N64 and PSP research as standalone like Deadcast;
    Saturn no (too slow on this chip).
  - Left out at the maintainer's word: video previews and screensavers,
    a phone as NES player 2.

## Base TortOS 2.3.0 and Lore: drafted as 2.8.4-test

Both pushed, every GitHub check green, the committed launcher each
branch's own build (brick-build.yml); wip/lore's tree is 2.8.4-test's.
Engineering log, 2026-12-03. Brick Pro USB-C: held in 2.8.4-test (the maintainer), lifted with the Pro on the new base in 2.8.5-test's work (above).

- **`wip/base-2.3.0`** (f51bae0, from wip/next 03e16f7): the card image on
  TortOS 2.3.0 (TORTOS_BASE, VERSION). A card says 2.3.0+p2, so a 2.2.0
  card gets a full update, which writes the new kernel too: the small
  and root updates refuse another base (update.c), the whole-system one
  takes it (below).
  - Bluetooth: Eric's ead491b loop (launch.sh's bt_loop, asleep on
    /tmp/tortos_bton, the launcher's bt_loop_wake) in place of ChaOS's
    bt-reconnect.sh; check-btloop runs his loop.
  - USB-C headphones (708a1f6), the DAC on ChaOS's night ladder. Not for
    ports or PICO-8 (sound.sh knows the headset and the mixer only).
  - The games partition's ChaOS name after rootswitch's early mount
    (tools/chaos-datapart.sh, check-datapart).
  - Brick Pro (2.8.4-test): keeps ChaOS's 2.2.0-based kernel and tree;
    2.3.0's usbrole is left asleep there (chaos-usbrole). Rebuilt on 2.3.0
    in 2.8.5-test's work.
  - Not taken: f497fb9 (faster boot) doesn't apply to ChaOS.
- **`wip/lore`** (a940682, on wip/base-2.3.0): TortOS 2.3.0's Lore, every
  upstream commit in order: Lore's own card and shelf (START opens it as
  SELECT opens Muse), covers whole, parchment, places kept across
  power-off, book names from tags, read-along EPUB books (narration played
  inside the EPUB, the words on screen with X), the guide. ChaOS's own:
  Show Lore beside Show Muse (the maintainer, 2026-12-03); Muse's cards
  attach and detach per card (shelf_move, muse_back_to, g_muse_visit);
  Lore's Plain Jane card in ChaOS's style, its Fancy card TortOS's; Muse's
  protocol 5 (ChaOS's LETGO was 4); dist/brick/muse rebuilt with the EPUB
  reader. New checks: check-shelf-switch, cue cases in check-musesink,
  EPUB narration in check-musedec. Separate review done; its two real
  defects (Show switches turned inside Muse) and the cue cutting a fade
  are fixed. Left, as upstream has it: a menu wake lost in the instant the
  Bluetooth loop goes back to sleep; off, the headset withdrawn within
  about a second, not at once.
- **Needs a Brick before 2.8.4-test is published:**
  - a TortOS card's first ChaOS boot (named ChaOS on a computer after);
    an update from 2.8.3-test and from Public 2.7.7 by ChaOS Installer,
    saves and settings kept;
  - Bluetooth on from the menu after a boot with it off, a headset then;
  - a USB-C adapter: Muse and a game, volume, mute, pulled mid-game;
  - a Brick Pro booting it: buttons, sticks, no kernel log line every 10 s;
  - Lore: its card, START from the shelf, menus and the in-game menu,
    SELECT/START switching, a song and a book back paused after power-off
    (with a headset too), a read-along book playing and its words;
  - the four ports with sound (CLAUDE.md, Ports): ports' SDL and libraries
    are unchanged, but the base under them isn't.
- **Next:** the maintainer tests the 2.8.4-test draft and publishes it,
  or says "publish 2.8.4-test". wip/next held nothing beyond 2.8.3-test;
  new work starts from wip/lore. No Public release yet: Public 2.8.0 stays
  staged on base 2.2.0.
- On updated cards a stale ChaOS/bt-reconnect.sh is left (nothing runs
  it); init.d/tortos only ever adds. Removed by the launcher from
  2.8.5-test's work.

## Approved next, first (the maintainer, 2026-12-04): 2.8.7-test (planned as 2.8.6-test) and Public 2.8.5 - DRAFTED

Done 2026-12-04 (evening), both drafts on GitHub (engineering log, same day):
- 2.8.7-test: testing b00598e (2.8.6-test, d20a379, renumbered for the seed
  clash above); make check, check-asan, check-pro-detect passed; GitHub's
  build matched 2.8.6-test's committed launcher.
- Public 2.8.5: main dcff4e5, from wip/pub-2.8.5 (28753dd the tree,
  b0b8d10 pages.yml, 6d96d33 + 506e5d2 the website). make check,
  check-asan, check-pro-detect (Public passes without Pro Detect), 0
  warnings. Notes: everything since 2.7.7 in 3.4 KB (the Brick reads 4 KB).
  Website: every screenshot retaken (tools/webshots.py, on wip/next-2.8.6),
  Lore, read-along, places kept, Sound with USB-C, Home, time zones, the
  2.8.5 release entry; MENU+SELECT and Search LaunchBox restored to the
  site and the guide (they still work; Lore's guide text had dropped them).
- Separate review (one agent, both): finding 1 is the seed clash above;
  2: nothing stops a Brick Pro on Pre-Release that switches to Public, or
  a Pre-Release Pro if Public 2.8.5 is published before 2.8.7-test, from
  taking Public 2.8.5 by the whole-system update (no Pro Detect: a white
  screen). Proposed for the next Pre-Release: refuse a whole-system update
  on a Pro to a base without "+p". Until then, publish 2.8.7-test first. 5: the battery boot line can come during a game resumed at boot
  (one log line) and is lost if the Brick powers off within 5 s.
- The maintainer's Brick tests before publishing are item 3 below.

As planned:

1. **2.8.6-test** (Pre-Release, `testing`): 2.8.5-test plus the battery
   line at boot (item 3 below, done here instead), Brick Pro parts as now.
   Full checks, launcher rebuilt, notes plain and short, drafted. Needed so
   Pre-Release stays ahead of Public: a test build counts as its X.Y.Z less
   one, so Public 2.8.5 alone would outrank 2.8.5-test and every
   Pre-Release Brick would be offered it as a whole-system update (base
   2.3.0 against 2.3.0+p3), a Brick Pro an image with no Pro Detect and no
   Pro kernel.
2. **Public 2.8.5** (`main`): 2.8.5-test's tree with the Brick Pro parts
   out (Pro Detect, `PLASTRON_REV`, `dist/brick/plastron`, the Hardware
   Test kit: what wip/pub-2.8.0 left out of 2.8.0) and **the battery
   logging out** (revert f8839d2's lines on the Public side only: they are
   for the battery audit, not players; the maintainer). Card base plain
   2.3.0; `make check-pro-detect` must not fail a Public version without
   them. `main`'s own pages.yml kept; the website's changes since 2.7.7
   (wip/pub-2.8.0's and 2.8.x's) and a 2.8.5 release-list entry; README;
   notes merged from everything since 2.7.7 (Public 2.8.0 never shipped:
   wip/pub-2.8.0 is superseded). **The website is missing (checked
   2026-12-04):** Lore (no section or screenshots; the Muse tile still
   says "Music and audiobooks"), read-along books, music and books coming
   back where they were left, USB-C headphone adapters, and a 2.8.5
   release-list entry. Write them; screenshots from the native build with
   invented books (Lore's shelf, Now Playing, a read-along page); the
   maintainer reviews wording and pictures. Staged already: 2.8.0's
   additions, the hotkeys, NGP sorting, the Bluetooth delay note, the
   gb-sort and gmenu shots. **Then read the whole staged website
   against 2.8.5 (never done):** every section, table, tile and release
   entry checked against the code (menu paths, row names, buttons, what a
   feature does), in the native build where a screen is described, and
   each image checked for still showing the screen as it is; nothing
   Brick Pro presented as Public. Text written for 2.7.7 that 2.8.x made
   untrue is the likely kind (Muse with Lore, Bluetooth and ports). Give
   the maintainer the list of what changed and anything uncertain. Cherry-picked, never merged (CLAUDE.md).
   A separate reviewer looks for anything Pro-only left in, and at the
   update paths. Drafted; the website deploys when it is published.
3. **The maintainer tests both on a Brick before publishing:** Public 2.8.5
   by ChaOS Installer; the update over Wi-Fi from a Public 2.7.7 card (the
   whole-system update across a base change, 2.2.0 to 2.3.0, first time on
   a Brick); a Pre-Release card offered 2.8.7-test and not Public 2.8.5.
   Then 2.8.7-test is published first, or with Public 2.8.5, never after.
   Give the CHAOS_IMAGE install lines (below) for each draft.

## Approved next, first (the maintainer, 2026-12-05): 2.8.8-test, on `wip/next-2.8.8` - DRAFTED AS 2.8.9-test

**2.8.9-test drafted 2026-12-06** (`testing`, 465c8c4; the maintainer: "Make
it test 2.8.9"). **2.8.8-test stays a draft, never to publish:** its overlay
rule was replaced. The maintainer's rule (2026-12-06): an overlay that lays a
pattern over the game (a grid) never goes with a shader, any shader (PT,
lcd3x, CRT, Scanlines each draw a pattern); a frame or a tint (a colour, no
pattern) goes with any. The lists are dynamic: with the shader on, grids
aren't in the Overlay list ("Grid overlays show with the shader off"); with
a grid chosen, the Shader row opens nothing ("Not with a grid overlay:
choose another first"). Players' own overlays measured the same way
(ovl_measure: a grid by its pattern, 4% of the window's pixels differing
from a neighbour; a tint by 10% drawn on). A card holding a grid with the
shader on (the maintainer's option 1): the shader wins quietly, the overlay
reads None and comes back with the shader off, unless the Overlay row is
changed meanwhile. A second separate review's findings fixed (e66d143):
sparse and faint grids, the folder read twice a frame. Needs on a Brick, as
well as the list below: a tint with a shader on (the shaded path's blend,
sound); each console's menu opened first after the update (every PNG is
measured once again: a few seconds' stall is possible).


**Drafted 2026-12-06** (`testing`, c8092a4, "ChaOS 2.8.8-test", the
maintainer's "continue the 2.8.8-test ... to release that"): all five below,
with Diatom 0.9.27 (chaos-diatom `main` 2e99052, proto=12: SETBEZEL dx=,
dy=, over=1). A separate reviewer's findings fixed (ea09263): the Pro told
by `/proc/device-tree/model` ("TrimUI Brick Pro"), not the pad; PT refused
only when a change turns it on; the in-game menu reads the moved rect; a
grid is laid over the picture only with no shader on (with one, drawn
around, as before, keeping the per-pixel blend off the shaded path).
Geometry in src/ovlfit.c, `make check-ovlfit` (110 overlays shipped).
**Needs a Brick before publishing:** a GBA "(20 Y)" design at Integer (the
picture 20 px up, in the frame, and in the in-game menu's backdrop);
an LCD Grid with the shader off: the grid over the game, and the sound
clean and full speed (the blend was off for years because it once broke up
the sound; Logging > Performance shows frame times); PT on with a grid
chosen: row says so, nothing drawn; turning PT on with a grid in use is
refused; the PICO-8 overlay; a Pro: Updates on the Public channel says
"not for Pro" and offers nothing. Not verified here: the Pro's device-tree
model string as booted (taken from the dts in dist/brick/plastron).
Open: overlay dx/dy are in 1024x768 screen pixels, as is every overlay
(Diatom's Brick port takes only a panel-size bezel).


1. **Brick Pro guard:** a Pro refuses a whole-system update to a release
   without Pro Detect (a base with no "+p"), with a message: Public 2.8.5
   offered to a Pro on the Public channel leaves a white screen.
2. **release.yml:** a test build's seed must beat the newest Public
   release's, not only other test builds' (2.8.6-test tied Public 2.8.5).
3. **Offset overlays:** an overlay whose window is the game's size at the
   Display Mode but elsewhere on the screen is offered, and Diatom draws the
   picture there (a protocol change: launcher and Diatom). Test cases:
   KrutzOtrem's GBA "(20 Y)" designs (Integer, 20 px up), drkhrse's
   Perfect_GBA (Aspect, at the top; not shipped, no licence).
4. **Overlays that draw over the game** (grids: LCD Grid, DMG Grid, STN,
   PixelPop; filters: a colour or texture over the picture) are offered
   again, but clash with PT, which draws its own: the maintainer's option A
   (2026-12-05): with PT on, picking one doesn't take and a notice says to
   turn the shader off; with one on, PT doesn't turn on and a notice says to
   turn the overlay off. The same in the in-game menu. STN and PixelPop
   stop being retired. Detected by what the overlay draws inside its window,
   so a player's own is covered too.
5. **Overlays shipped:** KrutzOtrem's four GBA "(20 Y)" Special E. designs
   (MIT) and his Grid versions; SkyWalker541's STN and PixelPop again, and
   his PICO-8 overlay (P8/768p/SkyWalker541/Native/Pico8.png: CC0, the
   maintainer, 2026-12-05). Not shippable (no licence): drkhrse,
   mugwomp93, ourigen's perfect_overlays, LazaroFilm.

Then the headphones work below.

## RomM sync's backups, on `wip/next-2.8.10` (2026-12-08): for the next Pre-Release and Public, NOT drafted

The maintainer's "go ahead" (2026-12-06), in place of save import. Found by
reading: `Saves/.romm-backup/States` was made without `.romm-backup`, so on a
card where no save had been replaced yet every state's backup failed and the
state was replaced all the same. **Public 2.8.5 and 2.8.9-test have it.**
- src/rommbak.c: both folders made at each sync; what is here is copied and
  read back, then the server's takes its place by one rename; the server's is
  kept before one goes over it. Not kept, not replaced. One retry for a
  dropped connection, a full card said, long names cut in the backup only.
- Saves going up: RomM (4.9's source, read through summaries) pairs saves by
  slot; ChaOS sends none, so RomM always says "upload" and writes over the
  one of that name. Now that one is kept first, a newer one this card hasn't
  had isn't written over, and an unchanged save isn't sent. `saves-sync` in
  RomM's folder remembers what was agreed. A 409 is settled with
  overwrite=true once the other is kept, older and unchanged.
- A save planned down that is older than the one here isn't taken. A list cut
  short isn't read as empty. Names with a comma or semicolon go up (curl's
  form, src/net.c). Over 64 states of a game are compared.
- check-rommbak, check-rommsync (the launcher against the stand-in server).
  Three rounds of one separate reviewer; the last round's three fixes are
  covered by checks, not reviewed again.
- **Open, for the maintainer:** saves between two Bricks, or with RomM's web
  player, don't pair on RomM without a slot, so a save made elsewhere may
  never come down: sending a slot is a design change, to try on a real RomM.
  `.romm-backup` is never pruned. "RomM has a newer save" isn't said on
  screen, only "Some couldn't be synced".
- **Needs, before publishing (a real RomM, a Brick):** with no
  `Saves/.romm-backup` on the card, a state newer on RomM comes down and the
  old one is in `.romm-backup/States`; a newer save here goes up, RomM's old
  one in `.romm-backup`; a second sync says "Everything is in sync"; a game
  with a comma in its name syncs; Wi-Fi turned off mid-sync leaves every save
  as it was; the Brick's curl (older than the one tested here) takes the
  quoted name.

## Approved next, then (the maintainer, 2026-12-04): headphones (the battery line goes in 2.8.7-test above)

In a new chat, on `wip/next-2.8.6` (2.8.7-test's tree, plus the website
and guide of Public 2.8.5 and Lore's --shot screens, 734fd1f), with every
check, review and report CLAUDE.md asks for. Not drafted
until the maintainer says.

1. **Ports and PICO-8 follow the headphones mid-run.** Found on a Brick
   (2026-12-04, 2.8.5-test's log): Doukutsu-rs started on a Bluetooth
   headset, the headset went into its case (disconnected) and the port
   kept sending its sound to it, silent until quit. Every port and PICO-8
   picks its output at start (sound.sh, the ALSA helper, ports' SDL) and
   keeps it; games through Diatom and Muse already move. Make the sound
   move to the speaker or jack when the headset drops, and to the headset
   when it connects, while the port or PICO-8 runs. Nothing extra may run
   during a game (CLAUDE.md), and Bluetooth's reconnect loop stays as it
   is. Ports' sound paths are the riskiest thing here (2.8.0-test3 lost
   every port's sound): CLAUDE.md's Ports test on a Brick, the four ports
   with and without a headset, plus dropping and reconnecting it
   mid-port in each kind (LÖVE/OpenAL, SDL_mixer, linked ALSA, Godot) and
   in PICO-8. A separate reviewer.
2. **Fades on a headset for games and ports** starting and stopping (the
   headphones aim of 2026-12-02): Muse fades and ends on silence on a
   headset (LETGO); games and ports don't, and the maintainer heard
   distortion there. Ask the maintainer first whether it is still heard,
   and where; then fade games (Diatom) and ports in and out on a headset
   as Muse does. Check by ear on a Brick.
3. **Battery line at boot (done in 2.8.7-test, 12ec797):** `battery: at boot` said `?%` on three boots
   of four (2026-12-04): it is written about half a second before the
   gauge has a percent (`battery: 78%` follows at about +1.3 s); the mV is
   always there. Write it once the percent is known (the first reading
   the launcher takes anyway), never holding up the boot.

Left as it is (the maintainer, 2026-12-04): Home (F1 or F2 alone) stays off
in Muse and Lore, where F1+F2 lock the screen.

**2.8.5-test on a Brick (the maintainer, 2026-12-04):** everything testable
on a Brick tested; the logs show the hotkeys, Undo Load both ways, the
battery lines, ports with sound and Bluetooth off and on, nothing wrong but
items 1 and 3 above. Still untried: everything on a Brick Pro (it arrives
in a few days) and the update over Wi-Fi from 2.8.4-test, which needs
2.8.5-test published. The release notes' "2.8.4-test cards must use ChaOS
Installer" was wrong (below); both drafts' notes corrected on GitHub by
the maintainer, 2026-12-04 (a session can't edit releases: 403).

## A release on another base: over Wi-Fi too (settled 2026-12-04)

A card whose base (ChaOS-ota.txt's `base`, TortOS version + PLASTRON_REV)
differs from a newer release's can't take its small or root update
(update.c: UPD_INSTALLER), but Updates then offers **Update**, a
whole-system update: image_update_screen downloads the release's
`ChaOS-v<version>-brick.img.xz`, checks it, and the updater in the root
writes the whole card, boot partition included, at the restart; games,
saves and settings stay. Blocked only for no Wi-Fi, a low battery or too
little free space (up_blocked). Public 2.7.7 (base 2.2.0) has it too,
and every ChaOS card does: ChaOS began on TortOS 2.2.0 (the maintainer,
2026-12-04), so no card ever needs ChaOS Installer for a base change. So release notes for a base change say: "Over Wi-Fi, MENU >
Updates downloads the whole system and installs it, keeping your games,
saves and settings; ChaOS Installer works too." Not yet tried across a
base change on a Brick: try it when 2.8.5-test is published (2.8.4-test
card, Pre-Release channel).

## Save and load state hotkeys, in 2.8.5-test (2026-12-04)

As settled in chat (STATE.md's design of 2026-12-04), with these decisions
since: a load rolls the game's own save back, as RetroArch's default does,
and Undo Load is the way back (the maintainer); PICO-8 and ports are left
out (the maintainer); the note sits bottom-centre with every other
in-game note, not in a corner; no website release-list entry (Public
releases only). Engineering log, 2026-12-04.
- **Diatom 0.9.26, proto 11:** MENU+R1/L1/Left/Right say HOTKEY to the
  launcher, hidden from the game while MENU is down; UNDOLOAD; SAVE's
  preview=. check-statekeys. Also upstream's 277c7e3 (30 cores) and
  f006ccc (volume keys reach a USB-C DAC in a game), the latter on
  ChaOS's night-mode ladder.
- **Launcher:** a current slot per game (db `stslot:`), on the menu's Save
  and Load, which open on it; notes over the game (notice_render_pic);
  Undo Load and Undo Save rows by id (gm_drop_hidden); Undo Save copies to
  .userdata/<device>/undo (src/stslot.c, check-stslot); every reader passes
  SAVE/LOAD answers on (resident.c d_note_state). Controls page, guide,
  website, README; the website's gb-sort and gmenu shots retaken.
- Separate review: nine findings, seven fixed; left: a save over 5 s then
  another chord can drop Undo Save's copy (no player data), and nothing
  is offered on a failed launch (harmless).
- **Needs hardware before publishing:** on a Brick and a Brick Pro, each
  chord; a slot change's note and picture; save then Undo Save both ways;
  load then Undo Load both ways, the game's own save back with it; during
  fast forward and while rewinding; MENU alone still opening the menu;
  the volume keys on a USB-C adapter in a game, in night mode too.

## 2.8.5-test's work, on `wip/next-2.8.5` (2026-12-03): in the 2.8.5-test draft

From wip/lore, the six items the maintainer approved, in order; commits
3a6f2d7 to aee846e. GitHub's full suite passed on each push through
feffdf8 (check aee846e's). Two separate reviews: one for items 1-5 (its
findings fixed in feffdf8: a SIGPIPE the new wake could raise in the
launcher, a loop that could pass every 3 s, text naming the old row), one
for item 6 (below, nothing blocking). Drafted as 2.8.5-test (above); the version on this
branch is still wip/lore's (CHAOS_VERSION 2.8.0-test6), testing's is 2.8.5-test.

1. **Old ChaOS/bt-reconnect.sh** removed by the launcher's once-a-version
   cleanup (src/cleanup.c, cleanup_run takes the ChaOS folder): only a
   plain file, never a folder or link. Nothing loads it by name (launcher,
   launch.sh, image script, init, ChaOS Installer, Public 2.7.7; Diatom not
   searched: the session couldn't attach chaos-diatom).
2. **Pro patches renumbered** 0054-0056 after plastron 2.3.0's 0046-0053.
3. **Bluetooth:** TortOS has nothing newer than 2.3.0 (a6c9a23). ChaOS's
   bt_park (sd/brick/launch.sh; chaos-image.sh swaps it in over TortOS
   2.3.0's, line for line) holds the pipe open read and write, then looks
   for hci0, so a wake can't be lost; bt_loop_wake writes a line, opening
   read-write so it can't SIGPIPE; at most one early return a minute.
   Off: bt_sink_withdraw before the radio goes off. check-btloop (dash and
   busybox ash), check-bt.
4. **Battery log:** `battery: at boot, 63%, 3812 mV` and `at power off` /
   `at restart` (power_off), ", charging" on the charger.
5. **Neo Geo Pocket sorting** in the Game Boy sorter (gbsort pairs,
   gc_ngp_color: mode byte 0x23, non-zero is color as Beetle NeoPop's mem.c
   plays it, the three rom_hack overrides, SNK's licence required). The
   shelf asks a family at a time; ROM Management's row is now **Mono and
   Color Games** (PM_GBSORT); cards look once more after the update
   (gbsort_pairs). Sample images sent in chat (native build). The
   website's two Game Boy sort screenshots (img/gb-sort*.webp) show the
   old screen: retake for the release.
6. **Brick Pro on 2.3.0:** ImagePro.lz4 (plastron 2af44bf + 0054-0056,
   Ubuntu gcc 10.5 in plastron's paths, lz4 -9), brickpro.dtb (2.3.0's
   Brick tree + the Pro's changes: the old Pro tree plus ehci0/ohci0),
   brick-pad.ko (in-tree), boot.scr (comment only), PLASTRON_REV **p3**:
   2.8.4-test cards (2.3.0+p2), Bricks too, take 2.8.5-test as a
   whole-system update (over Wi-Fi or by ChaOS Installer), which writes
   the boot partition. Recipe proven:
   the same build of 2.2.0 gives the committed 2.2.0 Pro kernel's every
   byte but its build ID. A card image built from TortOS 2.3.0 as
   release.yml does passed every guard. usbrole now runs on a Pro
   (chaos-usbrole kept as the guard for an older kernel).
   Separate review of item 6: nothing blocking; a Brick boots byte for
   byte what it did, the Pro kernel's config and exports are 2.3.0's, and
   no card can end with a boot partition and root of different releases.
   Its points: the Pro's USB-C host side (5 V, Type-C, extcon) is untried
   on a Pro, and "usbrole's every-10-s restart is gone" rests on the Pro's
   AXP2202 driver registering its USB-HOST cable as the Brick's does; both
   are now steps in docs/brick-pro-test-plan.md (section 6).
   **The Pro and the Brick, what still differs** (the goal: the Pro does
   everything the Brick does):
   - USB-C headphones and the 2.3.0 kernel on a Pro: done in software,
     untried on a Pro. The Pro's USB-C wiring is the Brick's by its tree
     (made from TrimUI's Pro firmware compared whole; only panel timings,
     backlight pin and TWI3 differed): confirm with an adapter.
   - L3/R3 in ports: unmapped until the Pad Test gives their SDL numbers
     (docs/brick-pro-test-plan.md 4.3, src/portsticks.h).
   - Low-battery points (3310/3270 mV) were measured on a Brick; the
     Pro's battery may differ: a drain to the cut on a Pro to confirm.
   - Sleep, Wi-Fi, Bluetooth, sound on a Pro on this kernel: untried.
   - Diatom on a Pro: not reviewed for Pro differences (2026-12-04's
     session changed Diatom but looked at the chords, not the Pro).
   - Extras the Brick has none of (Calibrate Sticks, the left stick as
     d-pad) are the Pro's own and stay.

**Needs hardware before 2.8.5-test is published** (with 2.8.4-test's list
above, which it carries): a Brick Pro booting it (panel, buttons, sticks,
no kernel line every 10 s, sleep, Wi-Fi, Bluetooth, sound, a game, a port,
a USB-C adapter: Muse and a game, volume, pulled mid-game); a Brick
booting as before; an update from 2.8.4-test and 2.8.3-test, by ChaOS
Installer and over Wi-Fi once published (BASE 2.3.0+p3 after), saves and settings kept, and
ChaOS/bt-reconnect.sh gone after its first boot; Bluetooth off and on
quickly from the menu (the headset comes back); the Neo Geo Pocket
prompt with real cartridges (a mono .ngc in the Color folder, a color
.ngp in the mono one); the battery lines in chaos.log after a power off
and a boot.

**Engineering log:** moved to the private repository ChaOS-Private
(2026-12-04), its 2.8.5-test entry added; the maintainer's ~/ChaOS is now a
clone of it. CLAUDE.md's new wording for it is on wip/next-2.8.5 here and
wip/private-log in chaos-installer; chaos-diatom's still says ~/ChaOS (it
couldn't be attached).

## For a new session

- Attach all three repositories (chaos, chaos-diatom, chaos-installer)
  and ChaOS-Private with push access (add_repo, access "push": read-only
  can't take a change). The engineering log is ChaOS-Private's; link the
  maintainer's computer for the card when it is mounted.
- Work in progress is on GitHub, not only in a container: `wip/next` (the
  next Pre-Release's work), `wip/base-2.3.0` and `wip/lore` (above) and
  `wip/pub-2.8.0` (superseded), `wip/next-2.8.5` (2.8.5-test's work),
  `wip/pub-2.8.5` (Public 2.8.5, = main) and `wip/next-2.8.6` (the next
  Pre-Release's work). Start from those branches, never from a local copy
  that may be stale. The newest STATE.md is wip/battery-2.8.10's.
- **Website screenshots:** `tools/webshots.py` (after `make native`) retakes
  every one on an invented stage (tools/webstage.py); needs faketime, cwebp
  and Chrome. GitHub has an old tag named `testing` (2.7.0-test1): push to
  `refs/heads/testing` by its full name.
- The Brick Pro's kernel: `scripts/build-brick-kernel.sh`'s way (plastron),
  in its paths (/work/brick-kernel), with Ubuntu's gcc-10-aarch64-linux-gnu
  (10.5; Debian's 10.2.1 is out of reach from a cloud session), then
  ChaOS's patches from dist/brick/plastron/source; lz4 -9 --no-frame-crc.
  The kernel tarball downloads from plastron's release
  brick-linux-4.9.191-base.
- TortOS upstream is ericreinsmidt/TortOS (git remote `upstream`; its
  release images download from github.com without the API). A base image's
  root and boot files: tools/chaos-image.sh's own GPT reading, unsquashfs
  and mtools.
- **The website:** live from `main`'s `web/`. The 2.8.0 site changes are on
  `wip/pub-2.8.0` only, and go live when Public 2.8.0 is published (pages.yml
  then). A website-only fix in between goes to `main` and deploys at once,
  unless a Public draft is waiting (pages.yml holds then).
- Muse (`dist/brick/muse`) is built with `tools/build-muse.sh`, which needs
  the TortOS base image's root (download `TortOS-v<base>-brick.img.xz` from
  Eric's releases and take the `plastron-root` partition, as chaos-image.sh
  does) and, from Lore, src/epub.c and the root's zlib. Diatom's Brick
  build is plastron's.
- Only one session on a task at a time: two sessions on the same repository
  at once committed over each other here (2026-11-27).

## How work goes now

- **His card:** tell him in a message of its own the moment the card is done
  with, so he can unmount it (his ask, 2026-12-26).
- **Work branches:** push to `wip/<name>` freely; they never release.
  GitHub then runs every check (`checks.yml`), builds the Brick launcher
  (`brick-build.yml`: whether the committed `dist/brick/tortos.elf` is that
  source's build, in its summary and its log - `gh run view <id> --log`
  - since the API gives no summary; a Claude session can't download
  artifacts through its proxy, so it builds locally from
  tools/fixtures/brick-sysroot and the runner's aarch64 gcc, and GitHub
  confirms the match) and takes screenshots (`shots.yml`,
  `tools/shots.list`; by hand with other screens). Locally, run only the
  checks for what changed. A cloud session needs `apt install
  libsdl2-dev libsdl2-ttf-dev libsdl2-image-dev libsqlite3-dev zlib1g-dev
  gcc-aarch64-linux-gnu qemu-user busybox` first, as checks.yml does.
- `testing` and `main` only with the maintainer's word, as CLAUDE.md says.
- **Releases are drafts** (from 2026-12-02): a version pushed builds its
  release as a draft, which only the maintainer sees. They try it and
  publish it on GitHub, or say "publish <version>" in chat
  (`gh release edit v<version> --draft=false`). Publishing moves the testing
  channel (`release-published.yml`) and deploys the website (`pages.yml`,
  which waits while a Public draft does).
- **With every new draft, give the maintainer these lines** (the
  maintainer, 2026-12-04), the version filled in, in this form:
  To install: download `ChaOS-v<version>-brick.img.xz` from the draft on
  GitHub. Then, with the card in your Mac:
  ```
  CHAOS_IMAGE=~/Downloads/ChaOS-v<version>-brick.img.xz "/Applications/ChaOS Installer.app/Contents/MacOS/chaos-installer"
  ```
- **Logs from a card:** `tools/logsummary.sh <card>` first; the full logs
  only for what it points at.
- **Separate reviewer:** for update, boot, saves, settings and shared code;
  one per batch of changes.
- Diatom (`dist/brick/diatom`) and Muse (`dist/brick/muse`,
  `tools/build-muse.sh`) are still built locally. Diatom's Brick build:
  tools/fixtures/brick-sysroot's tarball extracted at
  /tmp/claude-0/sysroot, then in chaos-diatom
  `PKG_CONFIG_LIBDIR=/tmp/claude-0/sysroot/lib/pkgconfig make PORT=brick
  CC="aarch64-linux-gnu-gcc --sysroot=/tmp/claude-0/sysroot"` (Ubuntu's
  gcc 13.3); it rebuilt 0.9.25 byte for byte. Its source:
  `git archive --prefix=ChaOS-diatom/ HEAD | gzip -n -9`.
