# ChaOS's boot files, for the TrimUI Brick Pro

A test build carries these when the repository has `PLASTRON_REV`
(tools/chaos-image.sh). Everything else in the image is TortOS's, built from
[plastron](https://github.com/ericreinsmidt/plastron) by Eric Reinsmidt; these
are ChaOS's changes on top of it (plastron at 2af44bf, TortOS 2.3.0's), so one
card boots both the Brick and the Brick Pro, as fast as before:

| File | What | Where it goes |
|---|---|---|
| `u-boot-sunxi-with-spl.bin` | U-Boot's SPL with `source/0011-chaos-brick-pro-detect.patch` (it tells the Pro by its sticks answering on TWI3, in about 0.3 ms, sets the Pro's DRAM timings, and leaves "PRO!" or "BRIC" at 0x47f00000), then TortOS's own U-Boot unchanged from byte 40960 (the same in 2.2.0 and 2.3.0) | the card, at 128 KiB |
| `boot.scr` | `source/boot.cmd` made with mkimage (`-A arm64 -T script -C none -n "Brick boot"`): loads `brickpro.dtb` when the SPL left "PRO!", else `brick.dtb`; and the fallback kernel: each start counted in the RTC's general purpose register 7 (tagged "CB", register 4 holding the counted kernel's size), set back to none by the launcher at its first frame, and after two starts that never got there the kernel before, `ImageProSafe.lz4`, booted until a different kernel is installed (a kernel that won't load or unpack falls to it too); the kernel booted is named on the command line, `chaoskernel=main` or `safe` | the boot partition |
| `ImageProSafe.lz4` | the Brick Pro's kernel before this one (2.8.11 to 2.8.16-test's, p4: 0055 to 0059, tried on a Pro), which `boot.scr` falls back to | the boot partition |
| `brickpro.dtb` | `source/sun50iw10p1-trimui-brickpro.dts`: TortOS 2.3.0's Brick tree with the Pro's screen timings, backlight pin and TWI3; so it has the Brick's USB-C host side too (ehci0, ohci0), for a USB-C DAC | the boot partition |
| `brick-pad.ko` | the Brick's buttons, built in the kernel's tree as TortOS's is, with `source/0054-...patch`: on the Pro also L3, R3 and both sticks (ABS_X/Y, ABS_RX/RY); and `source/0056-...patch`: the Pro's Menu, Select, Start, M1 and M2 send what the Brick's do, as the Pro wires them to other pins; and `source/0059-...patch`: the Pro's L1 and L2, on each other's pins, the right way round | the root, /usr/lib/brick |
| `ImagePro.lz4` | the Brick Pro's kernel: TortOS 2.3.0's (plastron 2af44bf's patches 0001-0053, brick_defconfig, Ubuntu's gcc 10.5, in plastron's paths; `lz4 -9 --no-frame-crc`, as TortOS packs its own) with `source/0055-ChaOS-the-Brick-Pro-s-panel-a-gh7003.patch`, the Pro's panel (it reads 70 03 0a; TrimUI's Pro U-Boot calls it gh7003, and without it the Pro's screen stays white), and `source/0057-ChaOS-the-Brick-Pro-s-panel-lights-sooner-the-gh7003-is-quick.patch`, the gh7003 marked quick, as the Brick's jd9168 is: one power-up from the panel kept in the RTC and the short power-up waits, and its table's two 250 ms waits cut to 120 and 20 ms, so the Pro's screen lights sooner and the boot animation shows (tried on a Pro, 2026-12-09); and `source/0058-ChaOS-the-Brick-Pro-s-backlight-waits-for-the-first-picture.patch`, the Pro's backlight held at the first power-up until a picture has reached the panel (the splash's first pan), or 150 ms, so the lines over black before the animation are not seen. Version 4.9.191+, so TortOS's modules load as they are, the USB-C DAC's included | the boot partition; `boot.scr` loads it only on a Brick Pro |

On a Brick, all of it does what TortOS's does, and it boots TortOS's own kernel. GPL-2.0 (U-Boot, Linux), as
the files they change.
