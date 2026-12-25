#!/usr/bin/env bash
set -u

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
SRC_DIR="$ROOT_DIR/src"
BUILD_DIR="$ROOT_DIR/build"
INITRAMFS="$ROOT_DIR/initramfs"
EARLY_INITRD="$BUILD_DIR/early-initrd"
SYSROOT="$ROOT_DIR/libs/sysroot"
MIU_DIR="$ROOT_DIR/miu/out"
TOOLS_DIR="$ROOT_DIR/tools/out"
CONFIGS_DIR="$ROOT_DIR/configs"

MAIN_LINUX_VER="6"
LINUX_VER="6.18.66"
NVIDIA_VER="580.105.08"
FIRMWARE_VER="20261124"

QEMU_MEM="512"

LINUX_TAR="$SRC_DIR/linux-$LINUX_VER.tar.xz"
LINUX_URL="https://os.kwaslinux.netcraze.pro/files/othersrc/linux-${LINUX_VER}.tar.xz"
LINUX_BUILD="$ROOT_DIR/linux/linux-$LINUX_VER"
FIRMWARE_DIR="$SRC_DIR/linux-firmware"
FIRMWARE_URL="https://www.kernel.org/pub/linux/kernel/firmware/linux-firmware-20261124.tar.xz"
FIRMWARE_TAR="${SRC_DIR}/linux-firmware-${FIRMWARE_VER}.tar.xz"
NVIDIA_RUN="$SRC_DIR/NVIDIA-Linux-x86_64-${NVIDIA_VER}.run"
NVIDIA_URL="https://us.download.nvidia.com/XFree86/Linux-x86_64/${NVIDIA_VER}/NVIDIA-Linux-x86_64-${NVIDIA_VER}.run"
KERN_CONF="$CONFIGS_DIR/kern.conf"
KERNEL="$ROOT_DIR/vmlinuz-linux"
INITRD="$ROOT_DIR/initrd.gz"
ROOTFS_SFS="$ROOT_DIR/rootfs.sfs"
ISO_DIR="$BUILD_DIR/iso"
ISO_IMG="$ROOT_DIR/kwaslinux.iso"

COREKWAS_CMDS="[ basename cat chmod cp cut dirname du echo env false head id install ln ls mkdir mktemp mv nproc printf pwd rm rmdir sleep sort tail test touch tr true uniq wc which"

KWASUTIL_CMDS="dhcp dmesg find free grep halt insmod ip kill lsmod modprobe mount ping poweroff ps reboot rmmod setfont shutdown umount uname uptime cpio depmod curl fetch wget"

log_step() {
    printf "  %-7s %s\n" "$1" "$2"
}

die() {
    printf "  %-7s %s\n" "ERROR" "$1" >&2
    exit 1
}

need_cmd() {
    if [ -x "/usr/bin/$1" ] || [ -x "/bin/$1" ] || [ -x "/usr/sbin/$1" ] || [ -x "/sbin/$1" ]; then
        return 0
    fi
    die "missing dependency: $1"
}

check_deps() {
    local missing=""
    for c in wget tar make gcc g++ cpio gzip mksquashfs; do
        if [ -x "/usr/bin/$c" ] || [ -x "/bin/$c" ] || [ -x "/usr/sbin/$c" ] || [ -x "/sbin/$c" ]; then
            :
        else
            missing="$missing $c"
        fi
    done
    if [ "$missing" != "" ]; then
        die "missing dependencies:$missing"
    fi
    if mksquashfs -help-comp ALL 2>&1 | grep -qw zstd; then
        :
    else
        die "mksquashfs built without zstd support (install squashfs-tools >= 4.4)"
    fi
}

is_native_kwaslinux() {
    if [ -f /lib/ld-musl-x86_64.so.1 ] && [ -x /usr/bin/g++ ] && [ ! -x "$SYSROOT/bin/x86_64-linux-musl-g++" ]; then
        return 0
    fi
    return 1
}

setup_toolchain() {
    if [ -x "$SYSROOT/bin/x86_64-linux-musl-g++" ]; then
        export CXX="$SYSROOT/bin/x86_64-linux-musl-g++"
        export STRIP="$SYSROOT/bin/x86_64-linux-musl-strip"
    elif [ -x /usr/bin/g++ ] && [ -f /lib/ld-musl-x86_64.so.1 ]; then
        export CXX="/usr/bin/g++"
        export STRIP="/usr/bin/strip"
    else
        die "musl C++ compiler not found — run './build.sh libs'"
    fi
}

verify_kernel_version() {
    if [ -f "$LINUX_TAR" ] || [ -d "$LINUX_BUILD" ]; then
        :
    else
        if wget -q --spider "$LINUX_URL" 2>/dev/null; then
            :
        else
            die "kernel source not found at $LINUX_URL — check LINUX_VER=$LINUX_VER"
        fi
    fi
}

clean() {
    log_step "CLEAN" "remove build artifacts, images and toolchains"
    rm -rf "$BUILD_DIR" "$LINUX_BUILD" \
           "$INITRAMFS/bin" "$INITRAMFS/sbin" "$INITRAMFS/usr" "$INITRAMFS/lib" "$INITRAMFS/init" \
           "$INITRD" "$ROOTFS_SFS" "$KERNEL" "$ISO_IMG" \
           "$ROOT_DIR/miu/build" "$ROOT_DIR/miu/out" \
           "$ROOT_DIR/libs/build" "$ROOT_DIR/libs/sysroot" \
           "$ROOT_DIR/tools/build" "$ROOT_DIR/tools/out" \
           "$ROOT_DIR/src"
}

ensure_libs() {
    if is_native_kwaslinux; then
        return 0
    fi
    if [[ -x "$SYSROOT/bin/x86_64-linux-musl-g++" && -f "$SYSROOT/lib/libc.so" && -f "$SYSROOT/lib/libmbedtls.a" ]]; then
        return 0
    fi
    need_cmd make
    make -s -C "$ROOT_DIR/libs" all
}

ensure_miu() {
    if is_native_kwaslinux; then
        return 0
    fi
    if [[ -x "$MIU_DIR/usr/bin/gcc" && -x "$MIU_DIR/usr/bin/make" && -x "$MIU_DIR/usr/bin/ld" ]]; then
        return 0
    fi
    need_cmd make
    make -s -C "$ROOT_DIR/miu" all
}

ensure_tools() {
    if is_native_kwaslinux; then
        return 0
    fi
    if [[ -x "$TOOLS_DIR/usr/bin/tar" && -x "$TOOLS_DIR/usr/bin/bc" && -x "$TOOLS_DIR/usr/bin/bison" && -x "$TOOLS_DIR/usr/bin/mksquashfs" && -x "$TOOLS_DIR/usr/bin/xorriso" && -x "$TOOLS_DIR/usr/bin/grub-mkrescue" ]]; then
        return 0
    fi
    need_cmd make
    make -s -C "$ROOT_DIR/tools" all
}

ensure_kernel_headers() {
    if is_native_kwaslinux && [[ -f "/usr/include/linux/reboot.h" ]]; then
        return 0
    fi
    if [ -f "$SYSROOT/include/linux/reboot.h" ]; then
        return 0
    fi
}

build_kernel() {
    local need_build=0
    if [ -f "$KERNEL" ]; then
        if [ "$KERN_CONF" -nt "$KERNEL" ]; then
            need_build=1
        fi
    else
        need_build=1
    fi

    if [ "$need_build" -eq 1 ]; then
        verify_kernel_version

        if [ -f "$LINUX_TAR" ]; then
            :
        else
            mkdir -p "$SRC_DIR"
            log_step "WGET" "$(basename "$LINUX_TAR")"
            wget -q --show-progress -O "$LINUX_TAR.tmp" "$LINUX_URL"
            mv "$LINUX_TAR.tmp" "$LINUX_TAR"
        fi

        if [ -d "$LINUX_BUILD" ]; then
            :
        else
            mkdir -p "$ROOT_DIR/linux"
            log_step "TAR" "linux-$LINUX_VER"
            tar -xf "$LINUX_TAR" -C "$ROOT_DIR/linux"
        fi

        log_step "CONF" "linux-$LINUX_VER (kern.conf)"
        cp "$KERN_CONF" "$LINUX_BUILD/.config"
        make -s -C "$LINUX_BUILD" ARCH=x86_64 olddefconfig

        log_step "MAKE" "linux-$LINUX_VER (bzImage + modules)"
        make -C "$LINUX_BUILD" ARCH=x86_64 -j"$(nproc)" bzImage modules

        mkdir -p "$(dirname "$KERNEL")"
        cp "$LINUX_BUILD/arch/x86/boot/bzImage" "$KERNEL"
        log_step "READY" "vmlinuz-linux ($(du -h "$KERNEL" | cut -f1))"
    fi
    ensure_kernel_headers
}

build_userland() {
    setup_toolchain

    local j="-j$(nproc)"
    make -s -C "$ROOT_DIR/kwasinit"  BUILD_DIR="$BUILD_DIR/kwasinit"  $j
    make -s -C "$ROOT_DIR/ksh"       BUILD_DIR="$BUILD_DIR/ksh"       $j
    make -s -C "$ROOT_DIR/kvi"       BUILD_DIR="$BUILD_DIR/kvi"       $j
    make -s -C "$ROOT_DIR/corekwas"  BUILD_DIR="$BUILD_DIR/corekwas"  $j
    make -s -C "$ROOT_DIR/kwasutil"  BUILD_DIR="$BUILD_DIR/kwasutil"  $j
}

require_userland() {
    local b
    for b in \
        "$BUILD_DIR/kwasinit/init" \
        "$BUILD_DIR/ksh/ksh" \
        "$BUILD_DIR/kvi/kvi" \
        "$BUILD_DIR/corekwas/corekwas" \
        "$BUILD_DIR/kwasutil/kwasutil"
    do
        [[ -f "$b" ]] || die "missing binary: $b — run './build.sh build'"
    done
    if ! is_native_kwaslinux; then
        [[ -d "$MIU_DIR/usr" ]] || die "missing $MIU_DIR/usr — run './build.sh miu'"
    fi
}

install_kernel_modules_and_fw() {
    local krel=""
    if [[ -f "$LINUX_BUILD/include/config/kernel.release" ]]; then
        krel="$(<"$LINUX_BUILD/include/config/kernel.release")"
    else
        krel="$LINUX_VER"
    fi

    if [[ -f "$LINUX_BUILD/.config" ]] && grep -q '^CONFIG_MODULES=y' "$LINUX_BUILD/.config"; then
        log_step "MODS" "installing kernel modules ($krel)"
        make -s -C "$LINUX_BUILD" ARCH=x86_64 \
            INSTALL_MOD_PATH="$INITRAMFS" \
            INSTALL_MOD_STRIP=1 \
            modules_install
        rm -f "$INITRAMFS/lib/modules/$krel/build" "$INITRAMFS/lib/modules/$krel/source"
    elif is_native_kwaslinux && [[ -d "/lib/modules/$krel" ]]; then
        log_step "MODS" "copying running kernel modules ($krel)"
        mkdir -p "$INITRAMFS/lib/modules"
        cp -a "/lib/modules/$krel" "$INITRAMFS/lib/modules/"
    fi

    if [ -d "$BUILD_DIR/nvidia-ko" ] && ls "$BUILD_DIR/nvidia-ko/"*.ko >/dev/null 2>&1; then
        log_step "NVIDIA" "installing external kernel modules"
        mkdir -p "$INITRAMFS/lib/modules/$krel/extra"
        cp -a "$BUILD_DIR/nvidia-ko/"*.ko "$INITRAMFS/lib/modules/$krel/extra/"
        if command -v depmod >/dev/null 2>&1 && [[ -f "$LINUX_BUILD/System.map" ]]; then
            depmod -b "$INITRAMFS" -F "$LINUX_BUILD/System.map" "$krel"
        fi
    fi

    if [[ -d "$FIRMWARE_DIR" ]]; then
        log_step "FW" "copying firmware"
        mkdir -p "$INITRAMFS/lib/firmware"
        cp -a "$FIRMWARE_DIR/"* "$INITRAMFS/lib/firmware/" 2>/dev/null || true
    elif is_native_kwaslinux && [[ -d "/lib/firmware" ]]; then
        log_step "FW" "copying system firmware"
        mkdir -p "$INITRAMFS/lib/firmware"
        cp -a /lib/firmware/* "$INITRAMFS/lib/firmware/" 2>/dev/null || true
    fi

    if [[ -d "$FIRMWARE_DIR/intel/iwlwifi" ]]; then
        mkdir -p "$INITRAMFS/lib/firmware/intel"
        cp -a "$FIRMWARE_DIR/intel/iwlwifi" "$INITRAMFS/lib/firmware/intel/"
        cp -a "$FIRMWARE_DIR/intel/iwlwifi/"* "$INITRAMFS/lib/firmware/" 2>/dev/null || true
    fi
}

pack_images() {
    setup_toolchain
    require_userland

    # 1. Полное дерево системы (для rootfs.sfs) в схеме usr-merge
    rm -rf "$INITRAMFS/bin" "$INITRAMFS/sbin" "$INITRAMFS/usr" "$INITRAMFS/lib" "$INITRAMFS/init"
    mkdir -p "$INITRAMFS/usr/bin" "$INITRAMFS/usr/sbin" "$INITRAMFS/etc" "$INITRAMFS/lib"
    ln -sfn usr/bin  "$INITRAMFS/bin"
    ln -sfn usr/sbin "$INITRAMFS/sbin"

    log_step "INSTALL" "initramfs/lib (musl + libstdc++ + libgcc_s)"
    if [[ -f "$SYSROOT/lib/libc.so" ]]; then
        cp -a "$SYSROOT/lib/libc.so" "$INITRAMFS/lib/"
        find "$SYSROOT" \( -name 'libstdc++.so*' -o -name 'libgcc_s.so*' \) \
            -exec cp -a {} "$INITRAMFS/lib/" \;
    else
        cp -a /lib/libc.so "$INITRAMFS/lib/"
        cp -a /lib/libstdc++.so* /lib/libgcc_s.so* "$INITRAMFS/lib/" 2>/dev/null || true
    fi
    ln -sf libc.so "$INITRAMFS/lib/ld-musl-x86_64.so.1"
    find -L "$INITRAMFS/lib" -maxdepth 1 -type f \
        \( -name 'libstdc++.so*' -o -name 'libgcc_s.so*' \) \
        -exec "$STRIP" --strip-unneeded {} + 2>/dev/null || true

    install_kernel_modules_and_fw

    if [[ -d "$MIU_DIR/usr" ]]; then
        log_step "INSTALL" "initramfs/usr (miu: gcc + g++ + binutils + make)"
        cp -a "$MIU_DIR/usr/"* "$INITRAMFS/usr/"
    elif is_native_kwaslinux; then
        log_step "INSTALL" "initramfs/usr (copying native toolchain & tools from /usr)"
        cp -a /usr/* "$INITRAMFS/usr/"
    fi

    if [[ -d "$TOOLS_DIR/usr" ]]; then
        log_step "INSTALL" "initramfs/usr (tools: tar, gzip, xz, zstd, sed, gawk, diff, patch)"
        cp -a "$TOOLS_DIR/usr/"* "$INITRAMFS/usr/"
    fi

    log_step "INSTALL" "initramfs/usr/sbin/init (+ /init symlink)"
    install -m 0755 "$BUILD_DIR/kwasinit/init" "$INITRAMFS/usr/sbin/init"
    ln -sfn usr/sbin/init "$INITRAMFS/init"

    log_step "INSTALL" "initramfs/usr/bin/ksh (+ sh symlink)"
    install -m 0755 "$BUILD_DIR/ksh/ksh" "$INITRAMFS/usr/bin/ksh"
    ln -sf ksh "$INITRAMFS/usr/bin/sh"

    log_step "INSTALL" "initramfs/usr/bin/ksh (+ sh, bash symlinks)"
    install -m 0755 "$BUILD_DIR/ksh/ksh" "$INITRAMFS/usr/bin/ksh"
    ln -sf ksh "$INITRAMFS/usr/bin/sh"
    ln -sf ksh "$INITRAMFS/usr/bin/bash"

    log_step "INSTALL" "initramfs/usr/bin/kvi (+ vi symlink)"
    install -m 0755 "$BUILD_DIR/kvi/kvi" "$INITRAMFS/usr/bin/kvi"
    ln -sf kvi "$INITRAMFS/usr/bin/vi"

    set -- $COREKWAS_CMDS
    log_step "INSTALL" "initramfs/usr/bin/corekwas (+$# applets)"
    install -m 0755 "$BUILD_DIR/corekwas/corekwas" "$INITRAMFS/usr/bin/corekwas"
    for cmd in $COREKWAS_CMDS; do
        ln -sf corekwas "$INITRAMFS/usr/bin/$cmd"
    done

    set -- $KWASUTIL_CMDS
    log_step "INSTALL" "initramfs/usr/bin/kwasutil (+$# applets)"
    install -m 0755 "$BUILD_DIR/kwasutil/kwasutil" "$INITRAMFS/usr/bin/kwasutil"
    for cmd in $KWASUTIL_CMDS; do
        ln -sf kwasutil "$INITRAMFS/usr/bin/$cmd"
    done

    if [ -d "$CONFIGS_DIR/fonts" ] && ls "$CONFIGS_DIR/fonts/"*.psf >/dev/null 2>&1; then

        log_step "INSTALL" "initramfs/usr/share/consolefonts"
        mkdir -p "$INITRAMFS/usr/share/consolefonts"
        cp -a "$CONFIGS_DIR/fonts/"*.psf "$INITRAMFS/usr/share/consolefonts/"
    fi

    # 2. SquashFS
    log_step "SQFS" "rootfs.sfs"
    mksquashfs "$INITRAMFS" "$ROOTFS_SFS" -comp zstd -noappend -quiet \
        -e .gitkeep .metadata_never_index .DS_Store
    log_step "READY" "rootfs.sfs ($(du -h "$ROOTFS_SFS" | cut -f1))"

    log_step "CPIO" "initrd.gz (early live boot)"
    rm -rf "$EARLY_INITRD"
    mkdir -p "$EARLY_INITRD/lib"
    cp -a "$INITRAMFS/lib/libc.so" "$EARLY_INITRD/lib/"
    ln -sf libc.so "$EARLY_INITRD/lib/ld-musl-x86_64.so.1"
    cp -a "$INITRAMFS/lib/libstdc++.so"* "$EARLY_INITRD/lib/"
    cp -a "$INITRAMFS/lib/libgcc_s.so"* "$EARLY_INITRD/lib/"
    install -m 0755 "$BUILD_DIR/kwasinit/init" "$EARLY_INITRD/init"
    touch "$EARLY_INITRD/.kwas_initrd"

    (
        cd "$EARLY_INITRD"
        find . -print0 | cpio --null -o --format=newc --quiet | gzip -1 > "$INITRD"
    )
    log_step "READY" "initrd.gz ($(du -h "$INITRD" | cut -f1))"
    rm -f "$ISO_IMG"
}

build() {
    check_deps
    build_kernel
    ensure_libs
    ensure_miu
    ensure_tools
    build_userland
    pack_images
    build_iso
}

rebuild_component() {
    setup_toolchain
    local name="$1"
    ensure_libs
    ensure_miu

    make -s -C "$ROOT_DIR/$name" BUILD_DIR="$BUILD_DIR/$name" -j"$(nproc)"
    pack_images
}

fetch_firmware() {
    need_cmd wget
    need_cmd tar
    mkdir -p "$SRC_DIR"

    if [[ ! -f "$FIRMWARE_TAR" ]]; then
        log_step "WGET" "$(basename "$FIRMWARE_TAR")"
        wget -q --show-progress -O "$FIRMWARE_TAR.tmp" "$FIRMWARE_URL"
        mv "$FIRMWARE_TAR.tmp" "$FIRMWARE_TAR"
    fi

    rm -rf "$FIRMWARE_DIR"
    mkdir -p "$FIRMWARE_DIR"
    log_step "TAR" "extracting firmware from linux-firmware-${FIRMWARE_VER}"
    tar -xf "$FIRMWARE_TAR" -C "$FIRMWARE_DIR" --strip-components=1 \
        "linux-firmware-${FIRMWARE_VER}/amdgpu" \
        "linux-firmware-${FIRMWARE_VER}/radeon" \
        "linux-firmware-${FIRMWARE_VER}/i915" \
        "linux-firmware-${FIRMWARE_VER}/xe" \
        "linux-firmware-${FIRMWARE_VER}/nvidia" \
        "linux-firmware-${FIRMWARE_VER}/rtl_nic" \
        "linux-firmware-${FIRMWARE_VER}/rtw88" \
        "linux-firmware-${FIRMWARE_VER}/rtw89" \
        "linux-firmware-${FIRMWARE_VER}/ath10k" \
        "linux-firmware-${FIRMWARE_VER}/ath11k" \
        "linux-firmware-${FIRMWARE_VER}/mediatek" \
        "linux-firmware-${FIRMWARE_VER}/intel/iwlwifi"

    log_step "READY" "Firmware ready in $FIRMWARE_DIR"
}

build_nvidia() {
    need_cmd wget
    need_cmd make
    need_cmd depmod

    [[ -f "$LINUX_BUILD/Module.symvers" ]] || build_kernel

    mkdir -p "$SRC_DIR" "$BUILD_DIR/nvidia-ko"
    if [[ ! -f "$NVIDIA_RUN" ]]; then
        log_step "WGET" "$(basename "$NVIDIA_RUN")"
        wget -q --show-progress -O "$NVIDIA_RUN.tmp" "$NVIDIA_URL"
        mv "$NVIDIA_RUN.tmp" "$NVIDIA_RUN"
    fi

    local extract_dir="$BUILD_DIR/nvidia-src"
    rm -rf "$extract_dir"
    log_step "EXTRACT" "$(basename "$NVIDIA_RUN")"
    sh "$NVIDIA_RUN" --extract-only --target "$extract_dir" >/dev/null

    local krel
    krel="$(<"$LINUX_BUILD/include/config/kernel.release")"

    log_step "MAKE" "nvidia-$NVIDIA_VER kernel modules ($krel)"
    make -C "$extract_dir/kernel" \
        SYSSRC="$LINUX_BUILD" \
        KERNEL_UNAME="$krel" \
        IGNORE_CC_MISMATCH=1 \
        -j"$(nproc)" \
        modules

    rm -f "$BUILD_DIR/nvidia-ko/"*.ko
    cp -a "$extract_dir/kernel/"*.ko "$BUILD_DIR/nvidia-ko/"
    rm -rf "$extract_dir"

    pack_images

    log_step "READY" "NVIDIA modules built: $(ls -1 "$BUILD_DIR/nvidia-ko" | tr '\n' ' ')"
}

build_iso() {
    need_cmd grub-mkrescue
    need_cmd xorriso

    [[ -f "$KERNEL" && -f "$INITRD" && -f "$ROOTFS_SFS" ]] || build

    log_step "ISO" "preparing GRUB2 hybrid ISO layout"
    rm -rf "$ISO_DIR"
    mkdir -p "$ISO_DIR/boot/grub/fonts"

    for f in /usr/share/grub/unicode.pf2 /usr/lib/grub/unicode.pf2; do
        if [[ -f "$f" ]]; then
            cp "$f" "$ISO_DIR/boot/grub/fonts/unicode.pf2"
            break
        fi
    done

    cp "$KERNEL" "$ISO_DIR/boot/vmlinuz-linux"
    cp "$INITRD" "$ISO_DIR/boot/initrd.gz"
    cp "$ROOTFS_SFS" "$ISO_DIR/rootfs.sfs"
    cp "$CONFIGS_DIR/grub.cfg" "$ISO_DIR/boot/grub"

    log_step "XORRISO" "building kwaslinux.iso"
    grub-mkrescue -o "$ISO_IMG" "$ISO_DIR" -iso-level 3

    rm -rf "$ISO_DIR"
    log_step "READY" "kwaslinux.iso ($(du -h "$ISO_IMG" | cut -f1))"
}

run_qemu() {
    need_cmd qemu-system-x86_64
    local append="$1"
    local mem="${KWAS_QEMU_MEM:-1024}"
    [[ -f "$KERNEL" && -f "$INITRD" && -f "$ROOTFS_SFS" ]] || build
    if [[ "$append" == *"ttyS0"* ]]; then
        qemu-system-x86_64 \
            -m "$mem" \
            -cpu max \
            -kernel "$KERNEL" \
            -initrd "$INITRD" \
            -drive file="$ROOTFS_SFS",format=raw,if=virtio,readonly=on \
            -append "$append" \
            shift
    else
        qemu-system-x86_64 \
            -m "$mem" \
            -cpu max \
            -vga none \
            -device virtio-vga,xres=1280,yres=720 \
            -display gtk,zoom-to-fit=off \
            -kernel "$KERNEL" \
            -initrd "$INITRD" \
            -drive file="$ROOTFS_SFS",format=raw,if=virtio,readonly=on \
            -append "$append" \
            -nic user,model=virtio-net-pci \
            shift
    fi
}

run_iso() {
    need_cmd qemu-system-x86_64
    local mem="${KWAS_QEMU_MEM:-1024}"
    [[ -f "$ISO_IMG" ]] || build_iso
    qemu-system-x86_64 \
        -m "$mem" \
        -cpu max \
        -vga none \
        -device virtio-vga,xres=1280,yres=720 \
        -cdrom "$ISO_IMG" \
        -boot d \
        -nic user,model=virtio-net-pci \
        "$@"
}

run_iso_kvm() {
    need_cmd qemu-system-x86_64
    local mem="${KWAS_QEMU_MEM:-1024}"
    [[ -f "$ISO_IMG" ]] || build_iso
    qemu-system-x86_64 \
        -enable-kvm \
        -smp "$(nproc)" \
        -m "$mem" \
        -cpu host \
        -vga none \
        -device virtio-vga,xres=1280,yres=720 \
        -cdrom "$ISO_IMG" \
        -boot d \
        -nic user,model=virtio-net-pci \
        "$@"
}

case "${1:-build}" in
    build)
        build
        ;;
    kernel)
        check_deps
        build_kernel
        ;;
    firmware)
        fetch_firmware
        ;;
    nvidia)
        check_deps
        build_nvidia
        ;;
    libs)
        check_deps
        ensure_kernel_headers
        ensure_libs
        ;;
    miu)
        check_deps
        ensure_kernel_headers
        ensure_libs
        ensure_miu
        ;;
    miugcc|miug++)
        check_deps
        ensure_kernel_headers
        ensure_libs
        make -s -C "$ROOT_DIR/miu" rebuild-gcc
        ;;
    miumake)
        check_deps
        ensure_kernel_headers
        ensure_libs
        make -s -C "$ROOT_DIR/miu" rebuild-make
        ;;
    miubinutils)
        check_deps
        ensure_kernel_headers
        ensure_libs
        make -s -C "$ROOT_DIR/miu" rebuild-binutils
        ;;
    tools)
        check_deps
        ensure_kernel_headers
        ensure_tools
        ;;
    kwasinit|ksh|kvi|corekwas|kwasutil)
        check_deps
        rebuild_component "$1"
        ;;
    pack)
        check_deps
        pack_images
        ;;
    run)
        run_qemu "console=ttyS0 loglevel=3" -nographic
        ;;
    run-gui)
        run_qemu "console=tty0 loglevel=3"
        ;;
    clean)
        clean
        ;;
    iso)
        build_iso
        ;;
    run-iso)
        run_iso
        ;;
    run-iso-kvm)
        run_iso_kvm
        ;;
    *)
        cat <<EOF
Usage: $0 {build|kernel|firmware|nvidia|libs|miu|tools|miugcc|miug++|miumake|miubinutils|kwasinit|ksh|kvi|corekwas|kwasutil|pack|run|run-gui|iso|run-iso|run-iso-kvm|clean}

Env:
  KWAS_QEMU_MEM  memory for QEMU in MB (default: 512)
EOF
        exit 1
        ;;
esac