# KwasLinux

**KwasLinux** is an independent Linux distribution for the `x86_64` architecture built around the `musl libc` standard library and a custom userland written from scratch in **C++20**. The system operates in Live mode (SquashFS + OverlayFS) and ships with a complete native development toolchain (`gcc`, `g++`, `binutils`, `make`, `perl`, `bison`, `flex`), allowing it to compile kernels and software directly inside itself.

> 📖 **Русская версия документации доступна в [docs/README_ru.md](docs/README_ru.md).**

---

## Table of Contents
1. [Architecture & Boot Flow](#1-architecture--boot-flow)
2. [Repository Structure](#2-repository-structure)
3. [Userland Components](#3-userland-components)
4. [Toolchain & External Packages](#4-toolchain--external-packages)
5. [Build System & Running in QEMU](#5-build-system--running-in-qemu)
6. [System Configuration](#6-system-configuration)

---

## 1. Architecture & Boot Flow

* **Target Triplet:** `x86_64-linux-musl`
* **Kernel Version:** Linux `6.18.66`
* **Filesystem Hierarchy:** `usr-merge` layout (`/bin -> usr/bin`, `/sbin -> usr/sbin`, `/init -> usr/sbin/init`).
* **License:** GNU General Public License v3.0 (GPLv3).

### Boot Flow

1. **GRUB2 Bootloader (`configs/grub.cfg`):**
   Loads the kernel image `vmlinuz-linux` and early ramdisk `initrd.gz`. Three boot profiles are provided: default, safe mode (`nomodeset`), and serial console mode (`console=ttyS0`).
2. **Early Stage (`kwasinit` inside `initrd.gz`):**
   * Detects the marker file `/.kwas_initrd`.
   * Mounts temporary `/proc`, `/sys`, and `/dev` filesystems and scans available block devices (`/dev/sr0`, `/dev/vda*`, `/dev/sda*`, `/dev/nvme*`, as well as dynamic entries from `/sys/class/block`).
   * Searches for `rootfs.sfs` across `iso9660`, `vfat`, and `ext4` partitions or directly on raw block devices.
   * Allocates a free loop device via `/dev/loop-control` (`LOOP_CTL_GET_FREE`), mounts `rootfs.sfs` (SquashFS) to `/mnt/ro`, and creates a writable `tmpfs` layer at `/mnt/rw`.
   * Merges both layers via `overlayfs` at `/mnt/newroot`, moves mount points (`/proc`, `/sys`, `/dev`, `/mnt/media`), cleans up the initial `ramfs`, and hands over control via `chroot` + `exec("/usr/sbin/init")`.
3. **Main Stage (`kwasinit` as PID 1):**
   * Mounts virtual filesystems (`/proc`, `/sys`, `/dev`, `/dev/pts`, `/dev/shm`, `/tmp`, `/run`) and sets the hostname to `kwaslinux`.
   * Opens the active console (`/dev/tty1` or `/dev/ttyS0` depending on kernel command-line parameters).
   * Scans PCI and USB buses (`/sys/bus/{pci,usb}/devices`), automatically loads kernel modules by `modalias`, and initializes GPU drivers (NVIDIA, AMD, Intel, VirtIO/QEMU).
   * Detects the optimal screen resolution from the connected monitor's EDID and applies it via `FBIOPUT_VSCREENINFO`.
   * Brings up the `lo` interface (`127.0.0.1/8`) and spawns a background DHCP client on detected physical network interfaces.
   * Loads the `ter-u20n` console font and launches an interactive `/bin/ksh -l` shell with automatic respawn on exit.
   * Handles system signals via `signalfd` (`SIGCHLD`, `SIGTERM` -> reboot, `SIGINT`/`SIGUSR2` -> poweroff, `SIGUSR1` -> halt) and monitors display hotplug events over `NETLINK_KOBJECT_UEVENT`.

---

## 2. Repository Structure

| Path | Description |
| :--- | :--- |
| `build.sh` | Main orchestration script for building the toolchain, kernel, userland, SquashFS, and bootable ISO. |
| `configs/` | Linux kernel configuration (`kern.conf`) and GRUB2 bootloader menu (`grub.cfg`). |
| `kwasinit/` | PID 1 init daemon and early `initrd` Live-boot mounter (`switch_root`, uevent hotplug, hardware detection). |
| `ksh/` | Interactive POSIX-compatible command shell with a built-in line editor. |
| `kvi/` | Lightweight modal console text editor in the style of Vi. |
| `corekwas/` | Multi-call binary providing 30 core file, directory, and text-processing utilities. |
| `kwasutil/` | Multi-call binary providing 27 system, networking, module, and power management utilities. |
| `libs/` | Cross-toolchain (`binutils 2.43.1`, `gcc 14.2.0`, `musl 1.2.5`) and static `mbedTLS 3.6.5` build rules. |
| `miu/` | Native on-target compiler and build utilities (`gcc`, `g++`, `binutils`, `make`). |
| `tools/` | Standard build tools (`tar`, `zstd`, `xz`, `gzip`, `sed`, `gawk`, `perl`, `flex`, `bison`, `elfutils`, `squashfs-tools`) compiled against `musl`. |
| `initramfs/` | Base root filesystem layout and `/etc` configuration files. |

---

## 3. Userland Components

The entire core userland is written in C++20 with zero external library dependencies (except statically linked `mbedTLS` in `kwasutil` for HTTPS support).

### 3.1. `kwasinit` — Init System
* `init.cpp` — PID 1 entry point and main `poll`-based event loop.
* `live.cpp` — Boot media discovery, `loop` device setup, `overlayfs` assembly, and `switch_root` execution.
* `kmod.cpp` — Hardware discovery via `modalias` and GPU driver selection (`0x10de` NVIDIA, `0x1002` AMD, `0x8086` Intel).
* `display.cpp` — DRM connector probing (`/sys/class/drm/card*-*`), framebuffer configuration, and monitor `hotplug` handling.
* `net.cpp` — Basic loopback setup and background DHCP client spawning.
* `process.cpp` / `shutdown.cpp` — User session management (`setsid`, `TIOCSCTTY`), zombie process reaping, and clean system shutdown (`SIGTERM` -> `SIGKILL` -> `sync` -> `umount2` -> `reboot`).

### 3.2. `ksh` — Command Shell
POSIX-compatible shell supporting both interactive sessions and script execution (`-c`, script files, `source`/`.`):
* **Line Editor (`line_editor.cpp`):** Operates in terminal `raw` mode; supports cursor navigation (arrow keys, `Home`/`End`, `Ctrl+A`/`Ctrl+E`), editing, automatic line wrapping based on terminal width (`TIOCGWINSZ`), and persistent command history up to 500 entries (`~/.ksh_history`).
* **Parser & Expansions (`parser.cpp`):**
  * Variables and parameter modifiers: `$VAR`, `${VAR:-word}`, `${VAR:=word}`, `${VAR:+word}`, `${#VAR}`.
  * One-dimensional arrays: `ARR=(a b c)`, `${ARR[0]}`, `${ARR[@]}`.
  * Special parameters: `$?`, `$$`, `$#`, `$@`, `$*`, `$0..$9`.
  * Command substitution (`$(...)` and `` `...` ``), integer arithmetic (`$((...))`), tilde expansion (`~`), and pathname globbing (`*`, `?`).
* **Executor (`executor.cpp`):** Pipelines (`|`), logical lists (`&&`, `||`, `;`, `!`), background jobs (`&`), I/O redirections (`<`, `>`, `>>`, `2>`, `2>&1`, `&>`, Here-Documents `<<EOF`), shell functions, and control flow constructs (`if/elif/else/fi`, `for`, `while`, `until`, `case/esac`, `break`, `continue`, `return`).
* **Built-in Commands (`builtins.cpp`):** `cd` (including `cd -`), `pwd`, `export`, `local`, `unset`, `set` (`-e`, `-u`, `-x`, `-o pipefail`), `shift`, `source`/`.`, `exit`, `history`, `clear`, `true`, `false`, `:`, `test`, `[`, `[[` (with regex matching `=~`).

### 3.3. `kvi` — Console Text Editor
Modal Vi-style text editor running on the alternate screen buffer (`\033[?1049h`) with fallback window-size probing for serial consoles (`ttyS0`):
* **Modes:** `Normal`, `Insert`, `Command` (`:` and `/`).
* **Navigation & Editing:** `h/j/k/l` and arrow keys, `0`/`^` (start of line), `$` (end of line), `gg` / `G` (top/bottom of file), `PageUp`/`PageDown`, insert modes (`i`, `a`, `A`, `o`, `O`), character deletion (`x`, `Del`), line deletion (`dd`), and line yank/paste (`yy`, `p`).
* **Commands & Search:** `:w`, `:w <file>`, `:q`, `:q!`, `:wq`, `:x`, `:<line_number>`, substring search via `/<text>`, and jumping to the next match with `n`.

### 3.4. `corekwas` — Core Utilities (30 Applets)
Single multi-call binary dispatching commands by `argv`:
* **Files & Directories:** `cp` (`-r`), `mv`, `rm` (`-rf`), `mkdir` (`-p`), `rmdir`, `ln` (`-sf`), `touch`, `chmod`, `install` (`-d`, `-D`, `-m`, `-o`, `-g`, `-t`, `-v`), `basename`, `dirname`.
* **Reading & Text Processing:** `cat`, `head` (`-n`), `tail` (`-n`), `ls` (`-a`, `-l`, `-1`, color-coded file types and multi-column formatting), `wc` (`-l`, `-w`, `-c`), `cut` (`-f`, `-c`, `-b`, `-d`, `-s`), `tr` (`-d`, `-s`, `-c`, character classes `[:upper:]`, `[:lower:]`, `[:digit:]`, `[:space:]`), `sort` (`-r`, `-n`, `-u`, `-f`, `-o`), `uniq` (`-c`, `-d`, `-u`, `-i`).
* **Environment & Misc:** `echo` (`-n`, `-e`), `printf`, `env` (`-i`, `-u`), `pwd`, `id` (`-u`, `-g`, `-n`), `sleep` (`s/m/h/d`), `true`, `false`, `test`, `[`.

### 3.5. `kwasutil` — System & Networking Utilities (27 Applets)
Multi-call binary for system administration and networking:
* **Networking & HTTP/HTTPS:**
  * `ip` — interface state management (`ip link set <iface> up|down`), IPv4 address assignment via `NETLINK_ROUTE` (`ip addr add|del <cidr> dev <iface>`), and route configuration (`ip route add default via <gw>`).
  * `dhcp` — raw-socket (`AF_PACKET`) DHCP client (`DISCOVER` -> `OFFER` -> `REQUEST` -> `ACK`) that automatically configures the IP address, default gateway, and `/etc/resolv.conf`.
  * `ping` — ICMP Echo requests over `SOCK_RAW` with RTT and packet-loss statistics.
  * `fetch`, `wget`, `curl` — HTTP/HTTPS download client (using statically linked `mbedTLS` with certificate verification via `/etc/ssl/certs/ca-certificates.crt` or `-k` to skip), supporting redirects (`301/302/307/308`) and `Transfer-Encoding: chunked`.
* **Kernel Modules:**
  * `lsmod`, `insmod` (via `SYS_finit_module`), `rmmod` (via `SYS_delete_module`).
  * `depmod` — parses `.modinfo` ELF sections in `.ko` modules to generate `modules.dep` and `modules.alias`.
  * `modprobe` — recursive module dependency loading and hardware `modalias` resolution.
* **Filesystems & Archives:** `mount` (`-t`, `-o ro|remount|bind`), `umount` (`-l`, `-f`), `find` (`-name`, `-type f|d|l`), `cpio` (creating and extracting `newc` `070701` archives).
* **Monitoring, Search & Fonts:** `dmesg` (`-c`), `uname` (`-a/-s/-n/-r/-v/-m`), `uptime`, `free` (`-k/-m/-h`), `ps`, `kill` (`-l`, `-s`), `grep` (`-E/-F/-i/-v/-q/-n/-c/-l/-w/-r/-h/-H/-e`), `setfont` (loads PSF1/PSF2 console fonts into the kernel via `KDFONTOP`).
* **Power Management:** `reboot`, `poweroff`, `halt`, `shutdown` (sends control signals to PID 1 or invokes `SYS_reboot` directly when `-f` is passed).

---

## 4. Toolchain & External Packages

All external dependencies are built automatically through three subprojects:

* **`libs/` (Cross-Toolchain & Cryptography):**
  Builds the `x86_64-linux-musl` cross-compiler (`binutils 2.43.1`, `gcc 14.2.0`, `musl 1.2.5`), installs Linux UAPI headers into `libs/sysroot/`, and compiles static `mbedTLS 3.6.5`.
* **`miu/` (Native On-Target Compiler):**
  Builds native versions of `binutils`, `gcc`/`g++`, and `make`, enabling C/C++ compilation directly inside a running KwasLinux system.
* **`tools/` (Standard Build Utilities):**
  Cross-compiles tools required for self-hosting kernel and package builds against `musl`: `tar`, `zstd`, `xz`, `gzip`, `sed`, `gawk`, `perl`, `flex`, `bison`, `elfutils` (`libelf`), `squashfs-tools` (`mksquashfs`, `unsquashfs`), and installs Mozilla root SSL certificates (`cacert.pem`).

---

## 5. Build System & Running in QEMU

Builds are managed through the top-level `./build.sh` script.

### Host Prerequisites
Ensure the following packages are installed on the build host:
`wget`, `tar`, `make`, `gcc`, `g++`, `cpio`, `gzip`, `mksquashfs` (with `zstd` compression support), `grub-mkrescue`, `xorriso`, and `qemu-system-x86_64`.

### `./build.sh` Commands

| Command | Description |
| :--- | :--- |
| `./build.sh build` | Full build pipeline: cross-toolchain, kernel, firmware, native compiler, tools, userland, `rootfs.sfs`, `initrd.gz`, and bootable `kwaslinux.iso`. |
| `./build.sh kernel` | Downloads Linux `6.18.66` sources, builds the kernel using `configs/kern.conf`, and installs UAPI headers. |
| `./build.sh firmware` | Downloads `linux-firmware` blobs (microcode and firmware for AMD/Intel/NVIDIA GPUs and network adapters). |
| `./build.sh nvidia` | Downloads and compiles proprietary NVIDIA (`580.105.08`) kernel modules. |
| `./build.sh <component>` | Rebuilds a single component (`kwasinit`, `ksh`, `kvi`, `corekwas`, `kwasutil`) and repackages the images. |
| `./build.sh run` | Boots the kernel and `rootfs.sfs` in QEMU in headless serial mode (`console=ttyS0 -nographic`). |
| `./build.sh run-gui` | Boots in QEMU with a `virtio-vga` graphics adapter (`1280x720`) and user-mode networking. |
| `./build.sh run-iso` | Boots the generated hybrid ISO image (`kwaslinux.iso`) in QEMU via virtual CD-ROM. |
| `./build.sh clean` | Removes all temporary build directories, downloaded sources, and output images. |

> **Note:** QEMU guest RAM size can be overridden via the `KWAS_QEMU_MEM` environment variable (e.g., `KWAS_QEMU_MEM=2048 ./build.sh run-gui`).

---

## 6. System Configuration

Base system configuration files are located in `initramfs/etc/`:

* `passwd` / `group` — defines the `root` superuser account (UID 0, GID 0, home `/root`, shell `/bin/ksh`) and standard system groups (`root`, `tty`, `disk`, `wheel`, `video`, `audio`, `input`, `network`).
* `profile` — sets default user session environment variables (`PATH`, `HOME`, `TERM=linux`, `PS1`, `EDITOR=kvi`).
* `hosts` — maps `localhost` and `kwaslinux` to `127.0.0.1`.
* `resolv.conf` — default DNS resolvers (`1.1.1.1`, `8.8.8.8`; automatically updated by `dhcp` when acquiring a lease).


See our Wiki at https://os.kwaslinux.netcraze.pro/
