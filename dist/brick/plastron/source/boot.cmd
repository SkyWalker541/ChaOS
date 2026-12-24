# The Brick's boot, as its U-Boot runs it from boot.scr (made from
# this by board/brick/post-image.sh). It installs a waiting root (root-update,
# below): said here at the top, as the launcher's updater looks for that word
# in this file's first 4 KB before 2.8.17 (src/update.c, the separate review). If anything here fails, U-Boot's own boot
# command carries on and boots the uncompressed Image as before.

# The PLLs boot0 starts, at TrimUI's running values (Allwinner's 4.9 kernel
# can't start them itself)
mw.l 0x03001128 0xd1303333; mw.l 0x03001160 0xc0014396; mw.l 0x03001178 0xc001eb85
mw.l 0x03001028 0xa9003100; mw.l 0x03001030 0xa8007403; mw.l 0x03001040 0xa8001803
mw.l 0x03001048 0xa8006203; mw.l 0x03001050 0xa8003701; mw.l 0x03001058 0xa8002301
mw.l 0x03001060 0xa9002401; mw.l 0x03001068 0xa8003101; mw.l 0x03001078 0xa9042701

# The CPU's PLL as the boot loader left it, for Linux to read in
# /proc/device-tree/chosen/brick,pll-cpux
setexpr.l pllcpux *0x03001000

# ChaOS: which device tree. ChaOS's boot loader (U-Boot's patch 0011, in its
# SPL) tells the Brick Pro from the Brick by whether the Pro's sticks answer on
# TWI3, and leaves which it found in memory at 0x47f00000: "PRO!" (0x50524f21)
# for the Brick Pro, "BRIC" for the Brick. A boot loader from before it leaves
# nothing there, and gets the Brick's. brickpro.dtb is board/brick/dts's Brick
# Pro tree.
setexpr.l chaosmark *0x47f00000
# The Brick Pro also gets its own kernel, ImagePro.lz4: the Brick's, with the
# Pro's panel (Linux patch 0055, the gh7003) added. A Brick boots Image.lz4,
# ChaOS's build of TortOS's with what ports need (patch 0061); a card without
# ImagePro.lz4 gives the Pro that one too.
setenv kimg Image.lz4
setenv ksafe ImageSafe.lz4
if test "${chaosmark}" = 50524f21; then
	setenv dtb brickpro.dtb
	setenv ksafe ImageProSafe.lz4
	if size mmc 0:1 ImagePro.lz4; then setenv kimg ImagePro.lz4; elif size mmc 0:1 ${ksafe}; then setenv kimg ${ksafe}; fi
else
	setenv dtb brick.dtb
fi

# ChaOS: the fallback kernel. Each start is counted in the RTC's general
# purpose register 7, which keeps its value through a power-off while the
# battery is connected (5 is the panel kept by Linux, 6 the kernel's restart
# flag, 0 and 3 are set before Linux, 2 is the IR receiver's; U-Boot and TF-A
# use none), tagged "CB" (0x4342) above the count, so a register never
# written reads as none; register 4 holds the size of the kernel counted, so
# a different kernel is counted afresh. The launcher sets the count back to
# none once it has run 20 s, past its first frame and any first sound
# (plat_boot_reached). After two
# starts that never got there, the kernel before, ImageProSafe.lz4 on the
# Pro, ImageSafe.lz4 (TortOS's own) on the Brick, is booted once; a safe start that reaches the
# shelf sets the count to 1, so the next start tries the newer kernel again
# (a flat battery or two forced offs mid-boot don't leave it on the old one).
# A kernel that won't load or unpack falls to the safe one at once.
setenv kid 0
if size mmc 0:1 ${kimg}; then setenv kid ${filesize}; fi
setexpr.l chaostries *0x0700011c
setexpr.l chaoskid *0x07000110
if test "${chaoskid}" != "${kid}"; then setenv chaostries 0; fi
setenv kfirst ${kimg}
setenv kpanic
if test "${chaostries}" = 43420002 && size mmc 0:1 ${ksafe}; then
	setenv kfirst ${ksafe}
elif test "${chaostries}" = 43420001; then
	mw.l 0x0700011c 43420002
elif test "${chaostries}" != 43420002; then
	mw.l 0x0700011c 43420001
fi
mw.l 0x07000110 ${kid}
# With a kernel to fall back to, a panic restarts rather than hangs, so it is
# counted like any start that failed
if size mmc 0:1 ${ksafe}; then setenv kpanic " panic=10"; fi

# The kernel LZ4-compressed (Image.lz4, 4.1 MB for 8.8), unpacked straight to
# where it runs: U-Boot reads the card at about 17 MB/s, and the smaller file
# saves 194 ms of reading for 33 ms of unpacking (with U-Boot's patch 0010; it
# took 213 before). Image stays on the card for U-Boot's own boot command,
# which boots it if this fails. The chosen kernel first, then the safe one.
for k in ${kfirst} ${ksafe}; do
	if test "${k}" = "${ksafe}"; then setenv kwhich safe; setenv kp; else setenv kwhich main; setenv kp "${kpanic}"; fi
	# One line: U-Boot's shell takes a line ending in && as a line of its own,
	# so a chain over several lines tested only its last command, and a kernel
	# that didn't load or unpack was booted anyway (found 2026-12-17)
	if load mmc 0:1 ${kernel_comp_addr_r} ${k} && unlz4 ${kernel_comp_addr_r} ${kernel_addr_r} 0x2000000 && load mmc 0:1 ${ramdisk_addr_r} initramfs.cpio.gz && setenv rdsize ${filesize} && load mmc 0:1 ${fdt_addr_r} ${dtb}; then
		fdt addr ${fdt_addr_r}
		fdt resize 4096
		fdt rsvmem add 0x40000000 0x40000
		# The Brick's own storage (the eMMC, sdc2 at 04022000) is never touched:
		# brick.dtb has no node for it at all, so Linux never sees it. Keep it out
		# of the device tree.
		fdt set /chosen brick,pll-cpux "${pllcpux}"
		# A new root waiting on the card (rootswitch applies it, then removes this
		# marker): one look in this partition's folder
		if size mmc 0:1 root-update; then setenv rootupdate " rootupdate=1"; else setenv rootupdate; fi
		setenv bootargs console=ttyS0,115200 loglevel=1 rdinit=/rdinit cma=64M bootscr=1${rootupdate} chaoskernel=${kwhich}${kp}
		booti ${kernel_addr_r} ${ramdisk_addr_r}:${rdsize} ${fdt_addr_r}
	fi
done
