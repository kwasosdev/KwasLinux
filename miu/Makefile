SHELL := /usr/bin/env bash

BINUTILS_VER := 2.43.1
GCC_VER      := 14.2.0
MAKE_VER     := 4.4.1

BUILD_DIR    := $(CURDIR)/build
LIBS_BUILD   := $(abspath $(CURDIR)/../libs/build)
SRC_DIR      := $(abspath $(CURDIR)/../src)
SYSROOT      := $(abspath $(CURDIR)/../libs/sysroot)
OUT_DIR      := $(CURDIR)/out
TARGET       := x86_64-linux-musl

BINUTILS_TAR := $(SRC_DIR)/binutils-$(BINUTILS_VER).tar.xz
GCC_TAR      := $(SRC_DIR)/gcc-$(GCC_VER).tar.xz
MAKE_TAR     := $(SRC_DIR)/make-$(MAKE_VER).tar.gz

BINUTILS_STAMP := $(OUT_DIR)/.binutils-$(BINUTILS_VER).done
MAKE_STAMP     := $(OUT_DIR)/.make-$(MAKE_VER).done
GCC_STAMP      := $(OUT_DIR)/.gcc-$(GCC_VER).done

NPROC := $(shell nproc)
export PATH := $(SYSROOT)/bin:$(PATH)
export gcc_cv_sys_sdt_h=no
export glibcxx_cv_sys_sdt_h=no

# Build-инструменты (gengtype, fixincludes) компилируются хост-GCC (Arch GCC 16,
# default gnu++20). -std=gnu++17 страхует от char8_t-проблемы, если попадётся C++.
# Host-код (cc1plus, libcody) компилируется musl-g++ (GCC 14, default gnu++17),
# там проблемы нет — CXXFLAGS не трогаем.
MIU_BUILD_CXXFLAGS := -O2 -std=gnu++17

define KBUILD_FMT
awk '{ \
	if ($$0 ~ /(warning:|error:|fatal error:|undefined reference)/) { print; fflush(); next } \
	if ($$0 ~ / -c /) { \
		for (i=1; i<=NF; i++) if ($$i ~ /\.(c|cc|cpp|S|s)$$/ && $$i !~ /conftest/) { \
			sub(/^\.\.\//, "", $$i); \
			op = ($$i ~ /\.(cc|cpp)$$/) ? "CXX" : ($$i ~ /\.(S|s)$$/ ? "AS" : "CC"); \
			printf "  %-7s %s\n", op, $$i; fflush(); break \
		} \
	} else if ($$0 ~ /(^|[ \/])ar[[:space:]]+r/) { \
		for (i=1; i<=NF; i++) if ($$i ~ /\.a$$/) { printf "  %-7s %s\n", "AR", $$i; fflush(); break } \
	} \
}'
endef

all: binutils make gcc

binutils: $(BINUTILS_STAMP)
make: $(MAKE_STAMP)
gcc: $(GCC_STAMP)
g++: $(GCC_STAMP)

$(SRC_DIR):
	@mkdir -p $(SRC_DIR)

$(MAKE_TAR): | $(SRC_DIR)
	@printf "  %-7s %s\n" "WGET" "$(notdir $@)"
	@wget -q --show-progress -O $@ https://ftp.gnu.org/gnu/make/$(notdir $@)

# 1. Нативный Binutils (as, ld, ar, ranlib, strip)
$(BINUTILS_STAMP): $(BINUTILS_TAR)
	@rm -rf $(BUILD_DIR)/binutils-build $(BUILD_DIR)/binutils-inst $(OUT_DIR)/.binutils-*.done
	@mkdir -p $(BUILD_DIR)/binutils-build $(OUT_DIR)/usr/bin
	@if [[ ! -d $(LIBS_BUILD)/binutils-$(BINUTILS_VER) ]]; then \
		printf "  %-7s %s\n" "TAR" "binutils-$(BINUTILS_VER)"; \
		tar -xf $(BINUTILS_TAR) -C $(BUILD_DIR); \
	fi
	@BINUTILS_SRC=$$( [[ -d $(LIBS_BUILD)/binutils-$(BINUTILS_VER) ]] && echo $(LIBS_BUILD)/binutils-$(BINUTILS_VER) || echo $(BUILD_DIR)/binutils-$(BINUTILS_VER) ); \
	printf "  %-7s %s\n" "CONF" "binutils-$(BINUTILS_VER) (miu)"; \
	cd $(BUILD_DIR)/binutils-build && \
		CC="$(TARGET)-gcc" CXX="$(TARGET)-g++" AR="$(TARGET)-ar" RANLIB="$(TARGET)-ranlib" \
		CC_FOR_BUILD="gcc" CXX_FOR_BUILD="g++" \
		CFLAGS="-O2" CXXFLAGS="-O2" CXXFLAGS_FOR_BUILD="$(MIU_BUILD_CXXFLAGS)" MAKEINFO=true \
		$$BINUTILS_SRC/configure \
			--prefix=/usr \
			--host=$(TARGET) \
			--target=$(TARGET) \
			--with-sysroot=/ \
			--disable-nls \
			--disable-gprofng \
			--disable-werror >/dev/null
	@printf "  %-7s %s\n" "MAKE" "binutils-$(BINUTILS_VER) (miu)"
	@set -o pipefail; $(MAKE) -C $(BUILD_DIR)/binutils-build -j$(NPROC) MAKEINFO=true | $(KBUILD_FMT)
	@$(MAKE) -s -C $(BUILD_DIR)/binutils-build DESTDIR=$(BUILD_DIR)/binutils-inst install MAKEINFO=true >/dev/null
	@for tool in as ld ld.bfd ar ranlib strip; do \
		cp -a $(BUILD_DIR)/binutils-inst/usr/bin/$$tool $(OUT_DIR)/usr/bin/; \
		$(TARGET)-strip $(OUT_DIR)/usr/bin/$$tool 2>/dev/null || true; \
	done
	@touch $@
	@printf "  %-7s %s\n" "READY" "miu/binutils-$(BINUTILS_VER)"

# 2. Нативный GNU Make
$(MAKE_STAMP): $(MAKE_TAR)
	@rm -rf $(BUILD_DIR)/make-build $(OUT_DIR)/.make-*.done
	@mkdir -p $(BUILD_DIR)/make-build $(OUT_DIR)/usr/bin
	@printf "  %-7s %s\n" "TAR" "make-$(MAKE_VER)"
	@tar -xf $(MAKE_TAR) -C $(BUILD_DIR)
	@printf "  %-7s %s\n" "CONF" "make-$(MAKE_VER) (miu)"
	@cd $(BUILD_DIR)/make-build && \
		CC="$(TARGET)-gcc" CFLAGS="-O2" \
		../make-$(MAKE_VER)/configure \
			--prefix=/usr \
			--host=$(TARGET) \
			--disable-nls >/dev/null
	@printf "  %-7s %s\n" "MAKE" "make-$(MAKE_VER) (miu)"
	@set -o pipefail; $(MAKE) -C $(BUILD_DIR)/make-build -j$(NPROC) | $(KBUILD_FMT)
	@cp -a $(BUILD_DIR)/make-build/make $(OUT_DIR)/usr/bin/make
	@$(TARGET)-strip $(OUT_DIR)/usr/bin/make
	@touch $@
	@printf "  %-7s %s\n" "READY" "miu/make-$(MAKE_VER)"

# 3. Нативный GCC / G++ (с очисткой плагинов, python-скриптов и тяжелых .a)
$(GCC_STAMP): $(GCC_TAR)
	@rm -rf $(BUILD_DIR)/gcc-build $(BUILD_DIR)/gcc-$(GCC_VER) $(OUT_DIR)/.gcc-*.done
	@mkdir -p $(BUILD_DIR)/gcc-build $(OUT_DIR)/usr/include $(OUT_DIR)/usr/lib $(OUT_DIR)/usr/bin
	@if [[ ! -d $(LIBS_BUILD)/gcc-$(GCC_VER) ]]; then \
		printf "  %-7s %s\n" "TAR" "gcc-$(GCC_VER)"; \
		tar -xf $(GCC_TAR) -C $(BUILD_DIR); \
		cd $(BUILD_DIR)/gcc-$(GCC_VER) && ./contrib/download_prerequisites --directory=$(SRC_DIR); \
	fi
	@GCC_SRC=$$( [[ -d $(LIBS_BUILD)/gcc-$(GCC_VER) ]] && echo $(LIBS_BUILD)/gcc-$(GCC_VER) || echo $(BUILD_DIR)/gcc-$(GCC_VER) ); \
	printf "  %-7s %s\n" "CONF" "gcc-$(GCC_VER) (miu)"; \
	cd $(BUILD_DIR)/gcc-build && \
		CC="$(TARGET)-gcc" CXX="$(TARGET)-g++" AR="$(TARGET)-ar" RANLIB="$(TARGET)-ranlib" \
		CC_FOR_BUILD="gcc -std=gnu17" CXX_FOR_BUILD="g++ -std=c++17" \
		CFLAGS="-O2" CXXFLAGS="-O2" CXXFLAGS_FOR_BUILD="$(MIU_BUILD_CXXFLAGS)" MAKEINFO=true \
		$$GCC_SRC/configure \
			--prefix=/usr \
			--host=$(TARGET) \
			--target=$(TARGET) \
			--with-sysroot=/ \
			--with-native-system-header-dir=/usr/include \
			--enable-languages=c,c++ \
			--enable-clocale=generic \
			--libdir=/usr/lib \
			--disable-multilib \
			--disable-nls \
			--disable-libsanitizer \
			--disable-libquadmath \
			--disable-libssp \
			--disable-libvtv \
			--disable-libgomp \
			--disable-bootstrap \
			--disable-werror >/dev/null
	@printf "  %-7s %s\n" "MAKE" "gcc-$(GCC_VER) (miu)"
	@set -o pipefail; $(MAKE) -C $(BUILD_DIR)/gcc-build -j$(NPROC) all-gcc all-target-libgcc all-target-libstdc++-v3 MAKEINFO=true | $(KBUILD_FMT)
	@printf "  %-7s %s\n" "INST" "gcc-$(GCC_VER) (miu)"
	@$(MAKE) -s -C $(BUILD_DIR)/gcc-build DESTDIR=$(OUT_DIR) install-gcc MAKEINFO=true >/dev/null
	@rm -rf $(OUT_DIR)/usr/include/*
	@cp -a $(SYSROOT)/include/* $(OUT_DIR)/usr/include/
	@rm -f $(OUT_DIR)/usr/lib/libstdc++.so* $(OUT_DIR)/usr/lib/libgcc_s.so*
	@rm -rf $(OUT_DIR)/usr/$(TARGET)/lib
	@cp -a $(SYSROOT)/lib/*.o $(SYSROOT)/lib/*.a $(OUT_DIR)/usr/lib/ 2>/dev/null || true
	@ln -sf /lib/libc.so $(OUT_DIR)/usr/lib/libc.so
	@ln -sf /lib/libstdc++.so.6 $(OUT_DIR)/usr/lib/libstdc++.so
	@ln -sf /lib/libstdc++.so.6 $(OUT_DIR)/usr/lib/libstdc++.so.6
	@ln -sf /lib/libgcc_s.so.1 $(OUT_DIR)/usr/lib/libgcc_s.so
	@ln -sf /lib/libgcc_s.so.1 $(OUT_DIR)/usr/lib/libgcc_s.so.1
	@rm -rf $(OUT_DIR)/usr/lib/gcc/$(TARGET)/$(GCC_VER)/plugin $(OUT_DIR)/usr/share $(OUT_DIR)/usr/lib64
	@find $(OUT_DIR)/usr \( -name "libstdc++*.a" -o -name "libsupc++.a" \) -delete
	@find $(OUT_DIR)/usr/libexec \( -name "lto1" -o -name "lto-wrapper" \) -delete
	@rm -rf $(OUT_DIR)/usr/include/drm $(OUT_DIR)/usr/include/rdma $(OUT_DIR)/usr/include/sound $(OUT_DIR)/usr/include/video $(OUT_DIR)/usr/include/media
	@ln -sf gcc $(OUT_DIR)/usr/bin/cc
	@ln -sf g++ $(OUT_DIR)/usr/bin/c++
	@find $(OUT_DIR)/usr/bin $(OUT_DIR)/usr/libexec -type f -exec $(TARGET)-strip {} + 2>/dev/null || true
	@cp -a $(SYSROOT)/lib/gcc/$(TARGET)/$(GCC_VER)/*.o $(SYSROOT)/lib/gcc/$(TARGET)/$(GCC_VER)/*.a $(OUT_DIR)/usr/lib/gcc/$(TARGET)/$(GCC_VER)/
	@touch $@
	@printf "  %-7s %s\n" "READY" "miu/gcc-$(GCC_VER) (cleaned)"


rebuild-binutils:
	@rm -f $(OUT_DIR)/.binutils-*.done
	@$(MAKE) -s binutils

rebuild-make:
	@rm -f $(OUT_DIR)/.make-*.done
	@$(MAKE) -s make

rebuild-gcc rebuild-g++:
	@rm -f $(OUT_DIR)/.gcc-*.done
	@$(MAKE) -s gcc

clean:
	@printf "  %-7s %s\n" "CLEAN" "miu/build miu/out"
	@rm -rf $(BUILD_DIR) $(OUT_DIR)

.PHONY: all binutils make gcc g++ rebuild-binutils rebuild-make rebuild-gcc rebuild-g++ clean