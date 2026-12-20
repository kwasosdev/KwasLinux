ROOT_DIR  := $(abspath $(CURDIR)/..)
SRC_DIR   := $(ROOT_DIR)/src
BUILD_DIR := $(CURDIR)/build
SYSROOT   := $(CURDIR)/sysroot
TARGET    := x86_64-linux-musl
NPROC     := $(shell nproc)

BINUTILS_VER := 2.43.1
GCC_VER      := 14.2.0
MUSL_VER     := 1.2.5
MBEDTLS_VER  := 3.6.5

BINUTILS_TAR := $(SRC_DIR)/binutils-$(BINUTILS_VER).tar.xz
GCC_TAR      := $(SRC_DIR)/gcc-$(GCC_VER).tar.xz
MUSL_TAR     := $(SRC_DIR)/musl-$(MUSL_VER).tar.gz
MBEDTLS_TAR  := $(SRC_DIR)/mbedtls-$(MBEDTLS_VER).tar.bz2

BINUTILS_URL := https://ftp.gnu.org/gnu/binutils/binutils-$(BINUTILS_VER).tar.xz
GCC_URL      := https://ftp.gnu.org/gnu/gcc/gcc-$(GCC_VER)/gcc-$(GCC_VER).tar.xz
MUSL_URL     := https://toolchains.bootlin.com/downloads/releases/sources/musl-$(MUSL_VER)/musl-$(MUSL_VER).tar.gz
MBEDTLS_URL  := https://github.com/Mbed-TLS/mbedtls/releases/download/mbedtls-$(MBEDTLS_VER)/mbedtls-$(MBEDTLS_VER).tar.bz2

BINUTILS_DONE  := $(SYSROOT)/.binutils-$(BINUTILS_VER).done
GCC_STAGE1     := $(SYSROOT)/.gcc-stage1-$(GCC_VER).done
MUSL_DONE      := $(SYSROOT)/.musl-$(MUSL_VER).done
GCC_FINAL_DONE := $(SYSROOT)/.gcc-final-$(GCC_VER).done
MBEDTLS_DONE   := $(SYSROOT)/.mbedtls-$(MBEDTLS_VER).done

MBEDTLS_SRC    := $(BUILD_DIR)/mbedtls-$(MBEDTLS_VER)

export PATH := $(SYSROOT)/bin:$(PATH)

all: $(GCC_FINAL_DONE) $(MBEDTLS_DONE)

$(BINUTILS_TAR):
	@mkdir -p $(SRC_DIR)
	@printf "  %-7s %s\n" "WGET" "binutils-$(BINUTILS_VER).tar.xz"
	@wget -q --show-progress -O $@.tmp $(BINUTILS_URL) && mv $@.tmp $@

$(GCC_TAR):
	@mkdir -p $(SRC_DIR)
	@printf "  %-7s %s\n" "WGET" "gcc-$(GCC_VER).tar.xz"
	@wget -q --show-progress -O $@.tmp $(GCC_URL) && mv $@.tmp $@

$(MUSL_TAR):
	@mkdir -p $(SRC_DIR)
	@printf "  %-7s %s\n" "WGET" "musl-$(MUSL_VER).tar.gz"
	@wget -q --show-progress -O $@.tmp $(MUSL_URL) && mv $@.tmp $@

$(MBEDTLS_TAR):
	@mkdir -p $(SRC_DIR)
	@printf "  %-7s %s\n" "WGET" "mbedtls-$(MBEDTLS_VER).tar.bz2"
	@wget -q --show-progress -O $@.tmp $(MBEDTLS_URL) && mv $@.tmp $@

$(BINUTILS_DONE): $(BINUTILS_TAR)
	@rm -rf $(BUILD_DIR)/binutils-$(BINUTILS_VER) $(BUILD_DIR)/binutils-build
	@mkdir -p $(BUILD_DIR)/binutils-build $(SYSROOT)
	@printf "  %-7s %s\n" "TAR" "binutils-$(BINUTILS_VER)"
	@tar -xf $(BINUTILS_TAR) -C $(BUILD_DIR)
	@printf "  %-7s %s\n" "MAKE" "binutils-$(BINUTILS_VER) (cross)"
	@cd $(BUILD_DIR)/binutils-build && \
		CFLAGS="-O2 -std=gnu17" \
		CXXFLAGS="-O2 -std=gnu++17" \
		../binutils-$(BINUTILS_VER)/configure \
		--prefix=$(SYSROOT) \
		--target=$(TARGET) \
		--with-sysroot=$(SYSROOT) \
		--disable-nls \
		--disable-gprofng \
		--disable-werror \
		--disable-multilib >/dev/null
	@$(MAKE) -s -C $(BUILD_DIR)/binutils-build -j$(NPROC) >/dev/null
	@$(MAKE) -s -C $(BUILD_DIR)/binutils-build install >/dev/null
	@rm -rf $(BUILD_DIR)/binutils-$(BINUTILS_VER) $(BUILD_DIR)/binutils-build
	@touch $@

$(GCC_STAGE1): $(BINUTILS_DONE) $(GCC_TAR)
	@rm -rf $(BUILD_DIR)/gcc-$(GCC_VER) $(BUILD_DIR)/gcc-s1
	@mkdir -p $(BUILD_DIR)/gcc-s1
	@printf "  %-7s %s\n" "TAR" "gcc-$(GCC_VER) (stage1)"
	@tar -xf $(GCC_TAR) -C $(BUILD_DIR)
	@cd $(BUILD_DIR)/gcc-$(GCC_VER) && ./contrib/download_prerequisites >/dev/null 2>&1
	@printf "  %-7s %s\n" "MAKE" "gcc-$(GCC_VER) (stage1)"
	@cd $(BUILD_DIR)/gcc-s1 && \
		CC="gcc -std=gnu17" \
		CXX="g++ -std=c++17" \
		CFLAGS="-O2" \
		CXXFLAGS="-O2" \
		../gcc-$(GCC_VER)/configure \
		--prefix=$(SYSROOT) \
		--target=$(TARGET) \
		--with-sysroot=$(SYSROOT) \
		--with-newlib \
		--without-headers \
		--enable-languages=c \
		--disable-nls \
		--disable-shared \
		--disable-multilib \
		--disable-threads \
		--disable-libatomic \
		--disable-libgomp \
		--disable-libquadmath \
		--disable-libssp \
		--disable-libvtv >/dev/null
	@$(MAKE) -s -C $(BUILD_DIR)/gcc-s1 -j$(NPROC) all-gcc all-target-libgcc >/dev/null
	@$(MAKE) -s -C $(BUILD_DIR)/gcc-s1 install-gcc install-target-libgcc >/dev/null
	@rm -rf $(BUILD_DIR)/gcc-s1
	@touch $@

$(MUSL_DONE): $(GCC_STAGE1) $(MUSL_TAR)
	@rm -rf $(BUILD_DIR)/musl-$(MUSL_VER)
	@mkdir -p $(BUILD_DIR)
	@printf "  %-7s %s\n" "TAR" "musl-$(MUSL_VER)"
	@tar -xf $(MUSL_TAR) -C $(BUILD_DIR)
	@printf "  %-7s %s\n" "MAKE" "musl-$(MUSL_VER)"
	@cd $(BUILD_DIR)/musl-$(MUSL_VER) && ./configure \
		--prefix=/ \
		--target=$(TARGET) \
		CC=$(TARGET)-gcc \
		CROSS_COMPILE=$(TARGET)- >/dev/null
	@$(MAKE) -s -C $(BUILD_DIR)/musl-$(MUSL_VER) -j$(NPROC) >/dev/null
	@$(MAKE) -s -C $(BUILD_DIR)/musl-$(MUSL_VER) DESTDIR=$(SYSROOT) install >/dev/null
	@ln -sf libc.so $(SYSROOT)/lib/ld-musl-x86_64.so.1
	@rm -rf $(BUILD_DIR)/musl-$(MUSL_VER)
	@touch $@

$(GCC_FINAL_DONE): $(MUSL_DONE)
	@rm -rf $(BUILD_DIR)/gcc-final
	@mkdir -p $(BUILD_DIR)/gcc-final
	@ln -sfn . $(SYSROOT)/usr
	@printf "  %-7s %s\n" "MAKE" "gcc-$(GCC_VER) (final + libstdc++)"
	@cd $(BUILD_DIR)/gcc-final && \
		CC="gcc -std=gnu17" \
		CXX="g++ -std=c++17" \
		CFLAGS="-O2" \
		CXXFLAGS="-O2" \
		../gcc-$(GCC_VER)/configure \
		--prefix=$(SYSROOT) \
		--target=$(TARGET) \
		--with-sysroot=$(SYSROOT) \
		--with-native-system-header-dir=/include \
		--enable-languages=c,c++ \
		--disable-nls \
		--disable-multilib \
		--disable-libsanitizer \
		--disable-libquadmath \
		--disable-libssp \
		--disable-libvtv >/dev/null \
		--enable-shared
	@$(MAKE) -s -C $(BUILD_DIR)/gcc-final -j$(NPROC) >/dev/null
	@$(MAKE) -s -C $(BUILD_DIR)/gcc-final install >/dev/null
	@rm -rf $(BUILD_DIR)/gcc-$(GCC_VER) $(BUILD_DIR)/gcc-final
	@touch $@


$(MBEDTLS_DONE): $(GCC_FINAL_DONE) $(MBEDTLS_TAR)
	@rm -rf $(MBEDTLS_SRC)
	@mkdir -p $(BUILD_DIR)
	@printf "  %-7s %s\n" "TAR" "mbedtls-$(MBEDTLS_VER)"
	@tar -xf $(MBEDTLS_TAR) -C $(BUILD_DIR)
	@printf "  %-7s %s\n" "MAKE" "mbedtls-$(MBEDTLS_VER) (musl static)"
	@$(MAKE) -s -C $(MBEDTLS_SRC)/library -j$(NPROC) \
		CC=$(TARGET)-gcc \
		AR=$(TARGET)-ar \
		CFLAGS="-O2 -I$(MBEDTLS_SRC)/include" \
		libmbedcrypto.a libmbedx509.a libmbedtls.a
	@cp -a $(MBEDTLS_SRC)/include/mbedtls $(MBEDTLS_SRC)/include/psa $(SYSROOT)/include/
	@cp -a $(MBEDTLS_SRC)/library/libmbed*.a $(SYSROOT)/lib/
	@rm -rf $(MBEDTLS_SRC)
	@touch $@
	@printf "  %-7s %s\n" "READY" "mbedtls-$(MBEDTLS_VER)"

clean:
	@rm -rf $(BUILD_DIR) $(SYSROOT)

.PHONY: all clean
