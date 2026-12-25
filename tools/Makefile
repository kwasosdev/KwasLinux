ROOT_DIR  := $(abspath $(CURDIR)/..)
SRC_DIR   := $(ROOT_DIR)/src
BUILD_DIR := $(CURDIR)/build
OUT_DIR   := $(CURDIR)/out
SYSROOT   := $(ROOT_DIR)/libs/sysroot
TARGET    := x86_64-linux-musl
NPROC     := $(shell nproc)

PERL_MAINV    := 5

ZLIB_VER      := 1.3.1
XZ_VER        := 5.6.3
ZSTD_VER      := 1.5.6
GZIP_VER      := 1.13
TAR_VER       := 1.35
SED_VER       := 4.9
GAWK_VER      := 5.3.1
DIFFUTILS_VER := 3.10
PATCH_VER     := 2.7.6
BC_VER       := 6.7.6
M4_VER       := 1.4.19
FLEX_VER     := 2.6.4
BISON_VER    := 3.8.2
PERL_VER     := 5.40.0
PERL_CROSS_VER := 1.6.1
ELFUTILS_VER := 0.191
SQFS_VER     := 4.6.1
ARGP_VER     := 1.3
XORRISO_VER   := 1.5.6.pl02
GRUB_VER      := 2.12

ZLIB_TAR      := $(SRC_DIR)/zlib-$(ZLIB_VER).tar.gz
XZ_TAR        := $(SRC_DIR)/xz-$(XZ_VER).tar.xz
ZSTD_TAR      := $(SRC_DIR)/zstd-$(ZSTD_VER).tar.gz
GZIP_TAR      := $(SRC_DIR)/gzip-$(GZIP_VER).tar.xz
TAR_TAR       := $(SRC_DIR)/tar-$(TAR_VER).tar.xz
SED_TAR       := $(SRC_DIR)/sed-$(SED_VER).tar.xz
GAWK_TAR      := $(SRC_DIR)/gawk-$(GAWK_VER).tar.xz
DIFFUTILS_TAR := $(SRC_DIR)/diffutils-$(DIFFUTILS_VER).tar.xz
PATCH_TAR     := $(SRC_DIR)/patch-$(PATCH_VER).tar.xz
BC_TAR        := $(SRC_DIR)/bc-$(BC_VER).tar.xz
M4_TAR        := $(SRC_DIR)/m4-$(M4_VER).tar.xz
FLEX_TAR      := $(SRC_DIR)/flex-$(FLEX_VER).tar.gz
BISON_TAR     := $(SRC_DIR)/bison-$(BISON_VER).tar.xz
PERL_TAR      := $(SRC_DIR)/perl-$(PERL_VER).tar.gz
PERL_CROSS_TAR := $(SRC_DIR)/perl-cross-$(PERL_CROSS_VER).tar.gz
ELFUTILS_TAR  := $(SRC_DIR)/elfutils-$(ELFUTILS_VER).tar.bz2
SQFS_TAR      := $(SRC_DIR)/squashfs-tools-$(SQFS_VER).tar.gz
ARGP_TAR      := $(SRC_DIR)/argp-standalone-$(ARGP_VER).tar.gz
XORRISO_TAR   := $(SRC_DIR)/xorriso-$(XORRISO_VER).tar.gz
GRUB_TAR      := $(SRC_DIR)/grub-$(GRUB_VER).tar.xz

ZLIB_URL      := https://os.kwaslinux.netcraze.pro/files/othersrc/zlib-$(ZLIB_VER).tar.gz
XZ_URL        := https://os.kwaslinux.netcraze.pro/files/othersrc/xz-$(XZ_VER).tar.xz
ZSTD_URL      := https://os.kwaslinux.netcraze.pro/files/othersrc/zstd-$(ZSTD_VER).tar.gz
GZIP_URL      := https://os.kwaslinux.netcraze.pro/files/othersrc/gzip-$(GZIP_VER).tar.xz
TAR_URL       := https://os.kwaslinux.netcraze.pro/files/othersrc/tar-$(TAR_VER).tar.xz
SED_URL       := https://os.kwaslinux.netcraze.pro/files/othersrc/sed-$(SED_VER).tar.xz
GAWK_URL      := https://os.kwaslinux.netcraze.pro/files/othersrc/gawk-$(GAWK_VER).tar.xz
DIFFUTILS_URL := https://os.kwaslinux.netcraze.pro/files/othersrc/diffutils-$(DIFFUTILS_VER).tar.xz
PATCH_URL     := https://os.kwaslinux.netcraze.pro/files/othersrc/patch-$(PATCH_VER).tar.xz
BC_URL        := https://os.kwaslinux.netcraze.pro/files/othersrc/bc-$(BC_VER).tar.xz
M4_URL        := https://os.kwaslinux.netcraze.pro/files/othersrc/m4-$(M4_VER).tar.xz
FLEX_URL      := https://os.kwaslinux.netcraze.pro/files/othersrc/flex-$(FLEX_VER).tar.gz
BISON_URL     := https://os.kwaslinux.netcraze.pro/files/othersrc/bison-$(BISON_VER).tar.xz
PERL_URL      := https://os.kwaslinux.netcraze.pro/files/othersrc/perl-$(PERL_VER).tar.gz
PERL_CROSS_URL:= https://os.kwaslinux.netcraze.pro/files/othersrc/perl-cross-$(PERL_CROSS_VER).tar.gz
ELFUTILS_URL  := https://os.kwaslinux.netcraze.pro/files/othersrc/elfutils-$(ELFUTILS_VER).tar.bz2
SQFS_URL      := https://os.kwaslinux.netcraze.pro/files/othersrc/squashfs-tools-$(SQFS_VER).tar.gz
ARGP_URL      := https://os.kwaslinux.netcraze.pro/files/othersrc/argp-standalone-$(ARGP_VER).tar.gz
XORRISO_URL   := https://os.kwaslinux.netcraze.pro/files/othersrc/xorriso-$(XORRISO_VER).tar.gz
GRUB_URL      := https://os.kwaslinux.netcraze.pro/files/othersrc/grub-$(GRUB_VER).tar.xz

ZLIB_DONE      := $(OUT_DIR)/.zlib-$(ZLIB_VER).done
XZ_DONE        := $(OUT_DIR)/.xz-$(XZ_VER).done
ZSTD_DONE      := $(OUT_DIR)/.zstd-$(ZSTD_VER).done
GZIP_DONE      := $(OUT_DIR)/.gzip-$(GZIP_VER).done
TAR_DONE       := $(OUT_DIR)/.tar-$(TAR_VER).done
SED_DONE       := $(OUT_DIR)/.sed-$(SED_VER).done
GAWK_DONE      := $(OUT_DIR)/.gawk-$(GAWK_VER).done
DIFFUTILS_DONE := $(OUT_DIR)/.diffutils-$(DIFFUTILS_VER).done
PATCH_DONE     := $(OUT_DIR)/.patch-$(PATCH_VER).done
BC_DONE        := $(OUT_DIR)/.bc-$(BC_VER).done
M4_DONE        := $(OUT_DIR)/.m4-$(M4_VER).done
FLEX_DONE      := $(OUT_DIR)/.flex-$(FLEX_VER).done
BISON_DONE     := $(OUT_DIR)/.bison-$(BISON_VER).done
PERL_DONE      := $(OUT_DIR)/.perl-$(PERL_VER).done
ELFUTILS_DONE  := $(OUT_DIR)/.elfutils-$(ELFUTILS_VER).done
SQFS_DONE      := $(OUT_DIR)/.squashfs-tools-$(SQFS_VER).done
ARGP_DONE      := $(OUT_DIR)/.argp-$(ARGP_VER).done
XORRISO_DONE   := $(OUT_DIR)/.xorriso-$(XORRISO_VER).done
GRUB_DONE      := $(OUT_DIR)/.grub-$(GRUB_VER).done

export PATH := $(SYSROOT)/bin:$(PATH)

CROSS_ENV := \
	CC="$(TARGET)-gcc" \
	CXX="$(TARGET)-g++" \
	AR="$(TARGET)-ar" \
	RANLIB="$(TARGET)-ranlib" \
	STRIP="$(TARGET)-strip" \
	CFLAGS="-O2 -I$(SYSROOT)/include" \
	LDFLAGS="-L$(SYSROOT)/lib"

define DOWNLOAD_RULE
$(1):
	@mkdir -p $(SRC_DIR)
	@printf "  %-7s %s\n" "WGET" "$$(notdir $(1))"
	@wget -q --show-progress -O $(1).tmp $(2) && mv $(1).tmp $(1)
endef

all: $(ZLIB_DONE) $(XZ_DONE) $(ZSTD_DONE) $(GZIP_DONE) $(TAR_DONE) \
     $(SED_DONE) $(GAWK_DONE) $(DIFFUTILS_DONE) $(PATCH_DONE) \
     $(BC_DONE) $(M4_DONE) $(FLEX_DONE) $(BISON_DONE) \
     $(PERL_DONE) $(ELFUTILS_DONE) $(SQFS_DONE) \
     $(XORRISO_DONE) $(GRUB_DONE)

	@find $(OUT_DIR)/usr/bin -type f -exec $(TARGET)-strip {} + 2>/dev/null || true
	@rm -rf $(OUT_DIR)/usr/share/info $(OUT_DIR)/usr/share/man $(OUT_DIR)/usr/share/doc $(OUT_DIR)/usr/share/locale
	@printf "  %-7s %s\n" "READY" "tools/out/usr (all base + kernel build utilities)"

$(eval $(call DOWNLOAD_RULE,$(ZLIB_TAR),$(ZLIB_URL)))
$(eval $(call DOWNLOAD_RULE,$(XZ_TAR),$(XZ_URL)))
$(eval $(call DOWNLOAD_RULE,$(ZSTD_TAR),$(ZSTD_URL)))
$(eval $(call DOWNLOAD_RULE,$(GZIP_TAR),$(GZIP_URL)))
$(eval $(call DOWNLOAD_RULE,$(TAR_TAR),$(TAR_URL)))
$(eval $(call DOWNLOAD_RULE,$(SED_TAR),$(SED_URL)))
$(eval $(call DOWNLOAD_RULE,$(GAWK_TAR),$(GAWK_URL)))
$(eval $(call DOWNLOAD_RULE,$(DIFFUTILS_TAR),$(DIFFUTILS_URL)))
$(eval $(call DOWNLOAD_RULE,$(PATCH_TAR),$(PATCH_URL)))
$(eval $(call DOWNLOAD_RULE,$(BC_TAR),$(BC_URL)))
$(eval $(call DOWNLOAD_RULE,$(M4_TAR),$(M4_URL)))
$(eval $(call DOWNLOAD_RULE,$(FLEX_TAR),$(FLEX_URL)))
$(eval $(call DOWNLOAD_RULE,$(BISON_TAR),$(BISON_URL)))
$(eval $(call DOWNLOAD_RULE,$(PERL_TAR),$(PERL_URL)))
$(eval $(call DOWNLOAD_RULE,$(ELFUTILS_TAR),$(ELFUTILS_URL)))
$(eval $(call DOWNLOAD_RULE,$(SQFS_TAR),$(SQFS_URL)))
$(eval $(call DOWNLOAD_RULE,$(PERL_CROSS_TAR),$(PERL_CROSS_URL)))
$(eval $(call DOWNLOAD_RULE,$(ARGP_TAR),$(ARGP_URL)))
$(eval $(call DOWNLOAD_RULE,$(XORRISO_TAR),$(XORRISO_URL)))
$(eval $(call DOWNLOAD_RULE,$(GRUB_TAR),$(GRUB_URL)))

$(ZLIB_DONE): $(ZLIB_TAR)
	@rm -rf $(BUILD_DIR)/zlib-$(ZLIB_VER)
	@mkdir -p $(BUILD_DIR) $(OUT_DIR)
	@printf "  %-7s %s\n" "TAR" "zlib-$(ZLIB_VER)"
	@tar -xf $(ZLIB_TAR) -C $(BUILD_DIR)
	@printf "  %-7s %s\n" "MAKE" "zlib-$(ZLIB_VER)"
	@cd $(BUILD_DIR)/zlib-$(ZLIB_VER) && CHOST=$(TARGET) ./configure --prefix=/usr --static >/dev/null
	@$(MAKE) -s -C $(BUILD_DIR)/zlib-$(ZLIB_VER) -j$(NPROC) >/dev/null
	@$(MAKE) -s -C $(BUILD_DIR)/zlib-$(ZLIB_VER) DESTDIR=$(SYSROOT) prefix=/ install >/dev/null
	@$(MAKE) -s -C $(BUILD_DIR)/zlib-$(ZLIB_VER) DESTDIR=$(OUT_DIR) install >/dev/null
	@rm -rf $(BUILD_DIR)/zlib-$(ZLIB_VER)
	@touch $@

$(XZ_DONE): $(XZ_TAR)
	@rm -rf $(BUILD_DIR)/xz-$(XZ_VER)
	@mkdir -p $(BUILD_DIR) $(OUT_DIR)
	@printf "  %-7s %s\n" "TAR" "xz-$(XZ_VER)"
	@tar -xf $(XZ_TAR) -C $(BUILD_DIR)
	@printf "  %-7s %s\n" "MAKE" "xz-$(XZ_VER)"
	@cd $(BUILD_DIR)/xz-$(XZ_VER) && ./configure \
		--host=$(TARGET) --prefix=/usr --disable-shared --enable-static \
		--disable-nls --disable-doc $(CROSS_ENV) >/dev/null
	@$(MAKE) -s -C $(BUILD_DIR)/xz-$(XZ_VER) -j$(NPROC) >/dev/null
	@$(MAKE) -s -C $(BUILD_DIR)/xz-$(XZ_VER) DESTDIR=$(SYSROOT) prefix=/ install >/dev/null
	@$(MAKE) -s -C $(BUILD_DIR)/xz-$(XZ_VER) DESTDIR=$(OUT_DIR) install >/dev/null
	@rm -rf $(BUILD_DIR)/xz-$(XZ_VER)
	@touch $@

$(ZSTD_DONE): $(ZSTD_TAR)
	@rm -rf $(BUILD_DIR)/zstd-$(ZSTD_VER)
	@mkdir -p $(BUILD_DIR) $(OUT_DIR)
	@printf "  %-7s %s\n" "TAR" "zstd-$(ZSTD_VER)"
	@tar -xf $(ZSTD_TAR) -C $(BUILD_DIR)
	@printf "  %-7s %s\n" "MAKE" "zstd-$(ZSTD_VER)"
	@$(MAKE) -s -C $(BUILD_DIR)/zstd-$(ZSTD_VER)/lib -j$(NPROC) \
		CC="$(TARGET)-gcc" AR="$(TARGET)-ar" CFLAGS="-O2" libzstd.a >/dev/null
	@$(MAKE) -s -C $(BUILD_DIR)/zstd-$(ZSTD_VER)/programs -j$(NPROC) \
		CC="$(TARGET)-gcc" CFLAGS="-O2 -I../lib" LDFLAGS="-static" \
		HAVE_ZLIB=0 HAVE_LZMA=0 HAVE_LZ4=0 zstd >/dev/null
	@mkdir -p $(SYSROOT)/include $(SYSROOT)/lib $(OUT_DIR)/usr/bin
	@cp -a $(BUILD_DIR)/zstd-$(ZSTD_VER)/lib/zstd.h $(BUILD_DIR)/zstd-$(ZSTD_VER)/lib/zdict.h $(BUILD_DIR)/zstd-$(ZSTD_VER)/lib/zstd_errors.h $(SYSROOT)/include/
	@cp -a $(BUILD_DIR)/zstd-$(ZSTD_VER)/lib/libzstd.a $(SYSROOT)/lib/
	@cp -a $(BUILD_DIR)/zstd-$(ZSTD_VER)/programs/zstd $(OUT_DIR)/usr/bin/
	@ln -sf zstd $(OUT_DIR)/usr/bin/unzstd
	@ln -sf zstd $(OUT_DIR)/usr/bin/zcat
	@rm -rf $(BUILD_DIR)/zstd-$(ZSTD_VER)
	@touch $@

$(GZIP_DONE): $(GZIP_TAR)
	@rm -rf $(BUILD_DIR)/gzip-$(GZIP_VER)
	@mkdir -p $(BUILD_DIR) $(OUT_DIR)
	@printf "  %-7s %s\n" "TAR" "gzip-$(GZIP_VER)"
	@tar -xf $(GZIP_TAR) -C $(BUILD_DIR)
	@printf "  %-7s %s\n" "MAKE" "gzip-$(GZIP_VER)"
	@cd $(BUILD_DIR)/gzip-$(GZIP_VER) && ./configure \
		--host=$(TARGET) --prefix=/usr $(CROSS_ENV) >/dev/null
	@$(MAKE) -s -C $(BUILD_DIR)/gzip-$(GZIP_VER) -j$(NPROC) >/dev/null
	@$(MAKE) -s -C $(BUILD_DIR)/gzip-$(GZIP_VER) DESTDIR=$(OUT_DIR) install >/dev/null
	@rm -rf $(BUILD_DIR)/gzip-$(GZIP_VER)
	@touch $@

$(TAR_DONE): $(TAR_TAR) $(XZ_DONE) $(ZSTD_DONE) $(GZIP_DONE)
	@rm -rf $(BUILD_DIR)/tar-$(TAR_VER)
	@mkdir -p $(BUILD_DIR) $(OUT_DIR)
	@printf "  %-7s %s\n" "TAR" "tar-$(TAR_VER)"
	@tar -xf $(TAR_TAR) -C $(BUILD_DIR)
	@printf "  %-7s %s\n" "MAKE" "tar-$(TAR_VER)"
	@cd $(BUILD_DIR)/tar-$(TAR_VER) && FORCE_UNSAFE_CONFIGURE=1 ./configure \
		--host=$(TARGET) --prefix=/usr --disable-nls $(CROSS_ENV) >/dev/null
	@$(MAKE) -s -C $(BUILD_DIR)/tar-$(TAR_VER) -j$(NPROC) >/dev/null
	@$(MAKE) -s -C $(BUILD_DIR)/tar-$(TAR_VER) DESTDIR=$(OUT_DIR) install >/dev/null
	@rm -rf $(BUILD_DIR)/tar-$(TAR_VER)
	@touch $@

$(SED_DONE): $(SED_TAR)
	@rm -rf $(BUILD_DIR)/sed-$(SED_VER)
	@mkdir -p $(BUILD_DIR) $(OUT_DIR)
	@printf "  %-7s %s\n" "TAR" "sed-$(SED_VER)"
	@tar -xf $(SED_TAR) -C $(BUILD_DIR)
	@printf "  %-7s %s\n" "MAKE" "sed-$(SED_VER)"
	@cd $(BUILD_DIR)/sed-$(SED_VER) && ./configure \
		--host=$(TARGET) --prefix=/usr --disable-nls $(CROSS_ENV) >/dev/null
	@$(MAKE) -s -C $(BUILD_DIR)/sed-$(SED_VER) -j$(NPROC) >/dev/null
	@$(MAKE) -s -C $(BUILD_DIR)/sed-$(SED_VER) DESTDIR=$(OUT_DIR) install >/dev/null
	@rm -rf $(BUILD_DIR)/sed-$(SED_VER)
	@touch $@

$(GAWK_DONE): $(GAWK_TAR)
	@rm -rf $(BUILD_DIR)/gawk-$(GAWK_VER)
	@mkdir -p $(BUILD_DIR) $(OUT_DIR)
	@printf "  %-7s %s\n" "TAR" "gawk-$(GAWK_VER)"
	@tar -xf $(GAWK_TAR) -C $(BUILD_DIR)
	@printf "  %-7s %s\n" "MAKE" "gawk-$(GAWK_VER)"
	@cd $(BUILD_DIR)/gawk-$(GAWK_VER) && ./configure \
		--host=$(TARGET) --prefix=/usr --disable-nls --disable-mpfr $(CROSS_ENV) >/dev/null
	@$(MAKE) -s -C $(BUILD_DIR)/gawk-$(GAWK_VER) -j$(NPROC) >/dev/null
	@$(MAKE) -s -C $(BUILD_DIR)/gawk-$(GAWK_VER) DESTDIR=$(OUT_DIR) install >/dev/null
	@ln -sf gawk $(OUT_DIR)/usr/bin/awk
	@rm -rf $(BUILD_DIR)/gawk-$(GAWK_VER)
	@touch $@

$(DIFFUTILS_DONE): $(DIFFUTILS_TAR)
	@rm -rf $(BUILD_DIR)/diffutils-$(DIFFUTILS_VER)
	@mkdir -p $(BUILD_DIR) $(OUT_DIR)
	@printf "  %-7s %s\n" "TAR" "diffutils-$(DIFFUTILS_VER)"
	@tar -xf $(DIFFUTILS_TAR) -C $(BUILD_DIR)
	@printf "  %-7s %s\n" "MAKE" "diffutils-$(DIFFUTILS_VER)"
	@cd $(BUILD_DIR)/diffutils-$(DIFFUTILS_VER) && ./configure \
		--host=$(TARGET) --prefix=/usr --disable-nls $(CROSS_ENV) >/dev/null
	@$(MAKE) -s -C $(BUILD_DIR)/diffutils-$(DIFFUTILS_VER) -j$(NPROC) >/dev/null
	@$(MAKE) -s -C $(BUILD_DIR)/diffutils-$(DIFFUTILS_VER) DESTDIR=$(OUT_DIR) install >/dev/null
	@rm -rf $(BUILD_DIR)/diffutils-$(DIFFUTILS_VER)
	@touch $@

$(PATCH_DONE): $(PATCH_TAR)
	@rm -rf $(BUILD_DIR)/patch-$(PATCH_VER)
	@mkdir -p $(BUILD_DIR) $(OUT_DIR)
	@printf "  %-7s %s\n" "TAR" "patch-$(PATCH_VER)"
	@tar -xf $(PATCH_TAR) -C $(BUILD_DIR)
	@printf "  %-7s %s\n" "MAKE" "patch-$(PATCH_VER)"
	@cd $(BUILD_DIR)/patch-$(PATCH_VER) && ./configure \
		--host=$(TARGET) --prefix=/usr $(CROSS_ENV) >/dev/null
	@$(MAKE) -s -C $(BUILD_DIR)/patch-$(PATCH_VER) -j$(NPROC) >/dev/null
	@$(MAKE) -s -C $(BUILD_DIR)/patch-$(PATCH_VER) DESTDIR=$(OUT_DIR) install >/dev/null
	@rm -rf $(BUILD_DIR)/patch-$(PATCH_VER)
	@touch $@

$(BC_DONE): $(BC_TAR)
	@rm -rf $(BUILD_DIR)/bc-$(BC_VER)
	@mkdir -p $(BUILD_DIR) $(OUT_DIR)
	@printf "  %-7s %s\n" "TAR" "bc-$(BC_VER)"
	@tar -xf $(BC_TAR) -C $(BUILD_DIR)
	@printf "  %-7s %s\n" "MAKE" "bc-$(BC_VER)"
	@cd $(BUILD_DIR)/bc-$(BC_VER) && CC="$(TARGET)-gcc" HOSTCC="gcc -std=gnu17" CFLAGS="-O2" \
		./configure.sh --disable-generated-tests --disable-nls --disable-man-pages --opt=3 --prefix=/usr >/dev/null
	@$(MAKE) -s -C $(BUILD_DIR)/bc-$(BC_VER) -j$(NPROC) >/dev/null
	@$(MAKE) -s -C $(BUILD_DIR)/bc-$(BC_VER) DESTDIR=$(OUT_DIR) install >/dev/null
	@rm -rf $(BUILD_DIR)/bc-$(BC_VER)
	@touch $@

$(M4_DONE): $(M4_TAR)
	@rm -rf $(BUILD_DIR)/m4-$(M4_VER)
	@mkdir -p $(BUILD_DIR) $(OUT_DIR)
	@printf "  %-7s %s\n" "TAR" "m4-$(M4_VER)"
	@tar -xf $(M4_TAR) -C $(BUILD_DIR)
	@printf "  %-7s %s\n" "MAKE" "m4-$(M4_VER)"
	@cd $(BUILD_DIR)/m4-$(M4_VER) && ./configure \
		--host=$(TARGET) --prefix=/usr --disable-nls $(CROSS_ENV) >/dev/null
	@$(MAKE) -s -C $(BUILD_DIR)/m4-$(M4_VER) -j$(NPROC) >/dev/null
	@$(MAKE) -s -C $(BUILD_DIR)/m4-$(M4_VER) DESTDIR=$(OUT_DIR) install >/dev/null
	@rm -rf $(BUILD_DIR)/m4-$(M4_VER)
	@touch $@

$(FLEX_DONE): $(FLEX_TAR) $(M4_DONE)
	@rm -rf $(BUILD_DIR)/flex-$(FLEX_VER)
	@mkdir -p $(BUILD_DIR) $(OUT_DIR)
	@printf "  %-7s %s\n" "TAR" "flex-$(FLEX_VER)"
	@tar -xf $(FLEX_TAR) -C $(BUILD_DIR)
	@printf "  %-7s %s\n" "MAKE" "flex-$(FLEX_VER)"
	@cd $(BUILD_DIR)/flex-$(FLEX_VER) && ac_cv_func_malloc_0_nonnull=yes ac_cv_func_realloc_0_nonnull=yes \
		./configure --host=$(TARGET) --prefix=/usr --disable-nls --disable-shared $(CROSS_ENV) >/dev/null
	@$(MAKE) -s -C $(BUILD_DIR)/flex-$(FLEX_VER) -j$(NPROC) >/dev/null
	@$(MAKE) -s -C $(BUILD_DIR)/flex-$(FLEX_VER) DESTDIR=$(OUT_DIR) install >/dev/null
	@ln -sf flex $(OUT_DIR)/usr/bin/lex
	@rm -rf $(BUILD_DIR)/flex-$(FLEX_VER)
	@touch $@

$(BISON_DONE): $(BISON_TAR) $(M4_DONE)
	@rm -rf $(BUILD_DIR)/bison-$(BISON_VER)
	@mkdir -p $(BUILD_DIR) $(OUT_DIR)
	@printf "  %-7s %s\n" "TAR" "bison-$(BISON_VER)"
	@tar -xf $(BISON_TAR) -C $(BUILD_DIR)
	@printf "  %-7s %s\n" "MAKE" "bison-$(BISON_VER)"
	@cd $(BUILD_DIR)/bison-$(BISON_VER) && ./configure \
		--host=$(TARGET) --prefix=/usr --disable-nls $(CROSS_ENV) >/dev/null
	@$(MAKE) -s -C $(BUILD_DIR)/bison-$(BISON_VER) -j$(NPROC) >/dev/null
	@$(MAKE) -s -C $(BUILD_DIR)/bison-$(BISON_VER) DESTDIR=$(OUT_DIR) install >/dev/null
	@rm -rf $(BUILD_DIR)/bison-$(BISON_VER)
	@touch $@

$(PERL_DONE): $(PERL_TAR) $(PERL_CROSS_TAR)
	@rm -rf $(BUILD_DIR)/perl-$(PERL_VER)
	@mkdir -p $(BUILD_DIR) $(OUT_DIR)
	@printf "  %-7s %s\n" "TAR" "perl-$(PERL_VER) + perl-cross"
	@tar -xf $(PERL_TAR) -C $(BUILD_DIR)
	@tar -xf $(PERL_CROSS_TAR) -C $(BUILD_DIR)/perl-$(PERL_VER) --strip-components=1
	@printf "  %-7s %s\n" "MAKE" "perl-$(PERL_VER)"
	@cd $(BUILD_DIR)/perl-$(PERL_VER) && ./configure \
		--prefix=/usr \
		--target=$(TARGET) \
		--build=$(shell gcc -dumpmachine) \
		--all-static \
		--disable-mod=re \
		-Dcc="$(TARGET)-gcc" \
		-Dar="$(TARGET)-ar" \
		-Dranlib="$(TARGET)-ranlib" \
		-Dldflags="-L$(SYSROOT)/lib" \
		-Dccflags="-O2 -D_GNU_SOURCE -I$(SYSROOT)/include" >/dev/null
	@$(MAKE) -s -C $(BUILD_DIR)/perl-$(PERL_VER) -j1 perl utilities >/dev/null
	@$(MAKE) -s -C $(BUILD_DIR)/perl-$(PERL_VER) DESTDIR=$(OUT_DIR) install.perl >/dev/null
	@rm -rf $(BUILD_DIR)/perl-$(PERL_VER)
	@touch $@

$(ARGP_DONE): $(ARGP_TAR)
	@rm -rf $(BUILD_DIR)/argp-standalone-$(ARGP_VER)
	@mkdir -p $(BUILD_DIR) $(OUT_DIR) $(SYSROOT)/include $(SYSROOT)/lib
	@printf "  %-7s %s\n" "TAR" "argp-standalone-$(ARGP_VER)"
	@tar -xf $(ARGP_TAR) -C $(BUILD_DIR)
	@printf "  %-7s %s\n" "MAKE" "argp-standalone-$(ARGP_VER)"
	@cd $(BUILD_DIR)/argp-standalone-$(ARGP_VER) && ./configure \
		--host=$(TARGET) \
		CC="$(TARGET)-gcc" \
		CFLAGS="-O2 -D_GNU_SOURCE -std=gnu89" >/dev/null
	@$(MAKE) -s -C $(BUILD_DIR)/argp-standalone-$(ARGP_VER) -j$(NPROC) libargp.a >/dev/null
	@cp -a $(BUILD_DIR)/argp-standalone-$(ARGP_VER)/libargp.a $(SYSROOT)/lib/
	@cp -a $(BUILD_DIR)/argp-standalone-$(ARGP_VER)/argp.h $(SYSROOT)/include/
	@rm -rf $(BUILD_DIR)/argp-standalone-$(ARGP_VER)
	@touch $@

$(ELFUTILS_DONE): $(ELFUTILS_TAR) $(ZLIB_DONE) $(ARGP_DONE)
	@rm -rf $(BUILD_DIR)/elfutils-$(ELFUTILS_VER)
	@mkdir -p $(BUILD_DIR)/elfutils-$(ELFUTILS_VER)/musl-compat $(OUT_DIR)
	@printf "  %-7s %s\n" "TAR" "elfutils-$(ELFUTILS_VER)"
	@tar -xf $(ELFUTILS_TAR) -C $(BUILD_DIR)
	@printf '#ifndef _FTS_H\n#define _FTS_H\ntypedef struct { int fts_info; char *fts_path; char *fts_accpath; char *fts_name; struct stat *fts_statp; int fts_errno; int fts_level; } FTSENT;\ntypedef struct { int dummy; } FTS;\n#define FTS_PHYSICAL 1\n#define FTS_NOCHDIR 2\n#define FTS_XDEV 4\n#define FTS_D 1\n#define FTS_DP 2\n#define FTS_F 3\n#define FTS_SL 4\n#define FTS_SLNONE 5\n#define FTS_ERR 6\n#define FTS_NS 7\n#define FTS_DNR 8\n#define FTS_SKIP 1\nFTS *fts_open(char * const *, int, int (*)(const FTSENT **, const FTSENT **));\nFTSENT *fts_read(FTS *);\nint fts_set(FTS *, FTSENT *, int);\nint fts_close(FTS *);\n#endif\n' > $(BUILD_DIR)/elfutils-$(ELFUTILS_VER)/musl-compat/fts.h
	@printf '#ifndef _OBSTACK_H\n#define _OBSTACK_H\n#include <stddef.h>\nstruct obstack { int dummy; };\nvoid _obstack_free(struct obstack *, void *);\nint _obstack_begin(struct obstack *, int, int, void *(*)(long), void (*)(void *));\nvoid _obstack_newchunk(struct obstack *, int);\n#endif\n' > $(BUILD_DIR)/elfutils-$(ELFUTILS_VER)/musl-compat/obstack.h
	@printf 'void *fts_open(void *p, int o, void *c) { (void)p; (void)o; (void)c; return 0; }\nvoid *fts_read(void *f) { (void)f; return 0; }\nint fts_set(void *f, void *p, int o) { (void)f; (void)p; (void)o; return 0; }\nint fts_close(void *f) { (void)f; return 0; }\nvoid _obstack_free(void *o, void *p) { (void)o; (void)p; }\nint _obstack_begin(void *o, int a, int b, void *c, void *d) { (void)o;(void)a;(void)b;(void)c;(void)d; return 0; }\nvoid _obstack_newchunk(void *o, int a) { (void)o;(void)a; }\n' > $(BUILD_DIR)/elfutils-$(ELFUTILS_VER)/musl-compat/compat.c
	@$(TARGET)-gcc -O2 -c $(BUILD_DIR)/elfutils-$(ELFUTILS_VER)/musl-compat/compat.c -o $(BUILD_DIR)/elfutils-$(ELFUTILS_VER)/musl-compat/compat.o
	@$(TARGET)-ar rcs $(BUILD_DIR)/elfutils-$(ELFUTILS_VER)/musl-compat/libcompat.a $(BUILD_DIR)/elfutils-$(ELFUTILS_VER)/musl-compat/compat.o
	@printf "  %-7s %s\n" "MAKE" "elfutils-$(ELFUTILS_VER) (libelf)"
	@cd $(BUILD_DIR)/elfutils-$(ELFUTILS_VER) && ./configure \
		--host=$(TARGET) --prefix=/usr \
		--disable-debuginfod --disable-libdebuginfod --disable-nls \
		--disable-demangler --without-bzlib --without-lzma --without-zstd \
		CFLAGS="-O2 -I$(BUILD_DIR)/elfutils-$(ELFUTILS_VER)/musl-compat -I$(SYSROOT)/include -Wno-error" \
		LDFLAGS="-L$(BUILD_DIR)/elfutils-$(ELFUTILS_VER)/musl-compat -L$(SYSROOT)/lib" \
		LIBS="-lcompat -largp" \
		CC="$(TARGET)-gcc" AR="$(TARGET)-ar" RANLIB="$(TARGET)-ranlib" >/dev/null
	@$(MAKE) -s -C $(BUILD_DIR)/elfutils-$(ELFUTILS_VER)/lib -j$(NPROC) AR="$(TARGET)-ar" >/dev/null
	@$(MAKE) -s -C $(BUILD_DIR)/elfutils-$(ELFUTILS_VER)/libelf -j$(NPROC) AR="$(TARGET)-ar" libelf.a >/dev/null
	@mkdir -p $(SYSROOT)/include $(SYSROOT)/lib $(OUT_DIR)/usr/include $(OUT_DIR)/usr/lib
	@cp -a $(BUILD_DIR)/elfutils-$(ELFUTILS_VER)/libelf/libelf.h $(BUILD_DIR)/elfutils-$(ELFUTILS_VER)/libelf/gelf.h $(BUILD_DIR)/elfutils-$(ELFUTILS_VER)/libelf/nlist.h $(SYSROOT)/include/
	@cp -a $(BUILD_DIR)/elfutils-$(ELFUTILS_VER)/libelf/libelf.a $(SYSROOT)/lib/
	@cp -a $(BUILD_DIR)/elfutils-$(ELFUTILS_VER)/libelf/libelf.h $(BUILD_DIR)/elfutils-$(ELFUTILS_VER)/libelf/gelf.h $(BUILD_DIR)/elfutils-$(ELFUTILS_VER)/libelf/nlist.h $(OUT_DIR)/usr/include/
	@cp -a $(BUILD_DIR)/elfutils-$(ELFUTILS_VER)/libelf/libelf.a $(OUT_DIR)/usr/lib/
	@rm -rf $(BUILD_DIR)/elfutils-$(ELFUTILS_VER)
	@touch $@

$(SQFS_DONE): $(SQFS_TAR) $(ZLIB_DONE) $(XZ_DONE) $(ZSTD_DONE)
	@rm -rf $(BUILD_DIR)/squashfs-tools-$(SQFS_VER)
	@mkdir -p $(BUILD_DIR) $(OUT_DIR)/usr/bin
	@printf "  %-7s %s\n" "TAR" "squashfs-tools-$(SQFS_VER)"
	@tar -xf $(SQFS_TAR) -C $(BUILD_DIR)
	@printf "  %-7s %s\n" "MAKE" "squashfs-tools-$(SQFS_VER)"
	@$(MAKE) -s -C $(BUILD_DIR)/squashfs-tools-$(SQFS_VER)/squashfs-tools -j$(NPROC) \
		CC="$(TARGET)-gcc" \
		EXTRA_CFLAGS="-O2 -I$(SYSROOT)/include" \
		EXTRA_LDFLAGS="-L$(SYSROOT)/lib" \
		GZIP_SUPPORT=1 XZ_SUPPORT=1 ZSTD_SUPPORT=1 LZO_SUPPORT=0 LZ4_SUPPORT=0 \
		USE_PREBUILT_MANPAGES=y \
		INSTALL_DIR=$(OUT_DIR)/usr/bin \
		INSTALL_MANPAGES_DIR=$(OUT_DIR)/usr/share/man/man1 \
		install >/dev/null
	@rm -rf $(BUILD_DIR)/squashfs-tools-$(SQFS_VER)
	@touch $@

$(XORRISO_DONE): $(XORRISO_TAR)
	@rm -rf $(BUILD_DIR)/xorriso-1.5.6
	@mkdir -p $(BUILD_DIR) $(OUT_DIR)/usr/bin
	@printf "  %-7s %s\n" "TAR" "xorriso-$(XORRISO_VER)"
	@tar -xf $(XORRISO_TAR) -C $(BUILD_DIR)
	@printf "  %-7s %s\n" "MAKE" "xorriso-$(XORRISO_VER)"
	@cd $(BUILD_DIR)/xorriso-1.5.6 && ./configure \
		--host=$(TARGET) --prefix=/usr --disable-shared $(CROSS_ENV) >/dev/null
	@$(MAKE) -s -C $(BUILD_DIR)/xorriso-1.5.6 -j$(NPROC) >/dev/null
	@$(MAKE) -s -C $(BUILD_DIR)/xorriso-1.5.6 DESTDIR=$(OUT_DIR) install >/dev/null
	@rm -rf $(BUILD_DIR)/xorriso-1.5.6
	@touch $@

$(GRUB_DONE): $(GRUB_TAR) $(FLEX_DONE) $(BISON_DONE)
	@rm -rf $(BUILD_DIR)/grub-$(GRUB_VER) $(BUILD_DIR)/grub-pc $(BUILD_DIR)/grub-efi
	@mkdir -p $(BUILD_DIR)/grub-pc $(BUILD_DIR)/grub-efi $(OUT_DIR)
	@printf "  %-7s %s\n" "TAR" "grub-$(GRUB_VER)"
	@tar -xf $(GRUB_TAR) -C $(BUILD_DIR)
	@touch $(BUILD_DIR)/grub-$(GRUB_VER)/grub-core/extra_deps.lst
	@printf "  %-7s %s\n" "MAKE" "grub-$(GRUB_VER) (i386-pc BIOS)"
	@cd $(BUILD_DIR)/grub-pc && ../grub-$(GRUB_VER)/configure \
		--host=$(TARGET) --prefix=/usr \
		--with-platform=pc --target=i386 \
		--disable-nls --disable-werror --disable-efiemu \
		--disable-grub-mkfont --disable-grub-mount \
		BUILD_CC="gcc" $(CROSS_ENV) >/dev/null
	@$(MAKE) -s -C $(BUILD_DIR)/grub-pc -j$(NPROC) >/dev/null
	@$(MAKE) -s -C $(BUILD_DIR)/grub-pc DESTDIR=$(OUT_DIR) install >/dev/null
	@printf "  %-7s %s\n" "MAKE" "grub-$(GRUB_VER) (x86_64-efi UEFI)"
	@cd $(BUILD_DIR)/grub-efi && ../grub-$(GRUB_VER)/configure \
		--host=$(TARGET) --prefix=/usr \
		--with-platform=efi --target=x86_64 \
		--disable-nls --disable-werror --disable-efiemu \
		--disable-grub-mkfont --disable-grub-mount \
		BUILD_CC="gcc" $(CROSS_ENV) >/dev/null
	@$(MAKE) -s -C $(BUILD_DIR)/grub-efi -j$(NPROC) >/dev/null
	@$(MAKE) -s -C $(BUILD_DIR)/grub-efi DESTDIR=$(OUT_DIR) install >/dev/null
	@rm -rf $(BUILD_DIR)/grub-$(GRUB_VER) $(BUILD_DIR)/grub-pc $(BUILD_DIR)/grub-efi
	@touch $@

clean:
	@rm -rf $(BUILD_DIR) $(OUT_DIR)

.PHONY: all clean
