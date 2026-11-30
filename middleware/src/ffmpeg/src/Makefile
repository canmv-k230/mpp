MAIN_MAKEFILE=1
SDK_FFMPEG_SRC_DIR := $(patsubst %/,%,$(dir $(abspath $(lastword $(MAKEFILE_LIST)))))
include $(SDK_FFMPEG_SRC_DIR)/ffbuild/config.mak

SDK_FFMPEG_BUILD_DIR := $(abspath $(SDK_RTSMART_BUILD_DIR)/mpp/middleware/ffmpeg)

ifneq ($(filter config,$(MAKECMDGOALS)),)
ifneq ($(words $(MAKECMDGOALS)),1)
$(error Run FFmpeg config separately, then run make to build the new configuration)
endif
endif

ifneq ($(CURDIR),$(SDK_FFMPEG_BUILD_DIR))
# Keep the existing source-directory entry point, but build each SDK profile's
# objects, dependency files and configuration stamp in its own output directory.
.DEFAULT_GOAL := all
SDK_FFMPEG_GOALS := $(or $(MAKECMDGOALS),all)
.PHONY: $(SDK_FFMPEG_GOALS) sdk-ffmpeg-dispatch
$(SDK_FFMPEG_GOALS): sdk-ffmpeg-dispatch

sdk-ffmpeg-dispatch:
	@mkdir -p "$(SDK_FFMPEG_BUILD_DIR)/ffbuild" "$(SDK_FFMPEG_BUILD_DIR)/libavutil"
	+@$(MAKE) -C "$(SDK_FFMPEG_BUILD_DIR)" -f "$(SDK_FFMPEG_SRC_DIR)/Makefile" $(SDK_FFMPEG_GOALS)
else

# Default to size optimization; override with SDK_FFMPEG_OPT=-O3 or '-O0 -g'.
# CanMV's final link also uses --gc-sections for these static libraries.
SDK_FFMPEG_OPT ?= -Os
CFLAGS := $(filter-out -O%,$(CFLAGS)) $(SDK_FFMPEG_OPT) -ffunction-sections -fdata-sections
# Keep filenames in assertions relative to the FFmpeg source tree.
CPPFLAGS += -fmacro-prefix-map=$(SRC_PATH)/=
LDFLAGS += -Wl,--gc-sections

vpath %.c    $(SRC_PATH)
vpath %.cpp  $(SRC_PATH)
vpath %.h    $(SDK_FFMPEG_CONFIG_DIR) $(SRC_PATH)
vpath %.inc  $(SRC_PATH)
vpath %.m    $(SRC_PATH)
vpath %.S    $(SRC_PATH)
vpath %.asm  $(SRC_PATH)
vpath %.rc   $(SRC_PATH)
vpath %.v    $(SRC_PATH)
vpath %.texi $(SRC_PATH)
vpath %.cu   $(SRC_PATH)
vpath %.ptx  $(SRC_PATH)
vpath %/fate_config.sh.template $(SRC_PATH)

TESTTOOLS   = audiogen videogen rotozoom tiny_psnr tiny_ssim base64 audiomatch
HOSTPROGS  := $(TESTTOOLS:%=tests/%) doc/print_options

# $(FFLIBS-yes) needs to be in linking order
FFLIBS-$(CONFIG_AVDEVICE)   += avdevice
FFLIBS-$(CONFIG_AVFILTER)   += avfilter
FFLIBS-$(CONFIG_AVFORMAT)   += avformat
FFLIBS-$(CONFIG_AVCODEC)    += avcodec
FFLIBS-$(CONFIG_AVRESAMPLE) += avresample
FFLIBS-$(CONFIG_POSTPROC)   += postproc
FFLIBS-$(CONFIG_SWRESAMPLE) += swresample
FFLIBS-$(CONFIG_SWSCALE)    += swscale

FFLIBS := avutil

DATA_FILES := $(wildcard $(SRC_PATH)/presets/*.ffpreset) $(SRC_PATH)/doc/ffprobe.xsd

SKIPHEADERS = compat/w32pthreads.h

# first so "all" becomes default target
all: all-yes

# Changing flags or the toolchain must still invalidate this output's objects.
SDK_FFMPEG_CONFIG_INCLUDE := -I$(SDK_FFMPEG_CONFIG_DIR)
SDK_FFMPEG_BUILD_CONFIG := config=$(SDK_FFMPEG_CONFIG_DIR) include=$(MPP_MIDDLEWARE_INC_INSTALL_PATH) cc=$(CC) cppflags=$(CPPFLAGS) cflags=$(CFLAGS) ecflags=$(ECFLAGS) asflags=$(ASFLAGS)
FFMPEG_BUILD_DEPS = $(SRC_PATH)/Makefile $(SRC_PATH)/ffbuild/config.mak $(SDK_FFMPEG_CONFIG_DIR)/ffbuild/config.mak $(SRC_PATH)/ffbuild/common.mak ffbuild/.sdk-build-config
.PHONY: sdk-ffmpeg-force
sdk-ffmpeg-force:

ffbuild/.sdk-build-config: sdk-ffmpeg-force
	@printf '%s\n' '$(subst ','"'"',$(SDK_FFMPEG_BUILD_CONFIG))' > $@.tmp
	@if cmp -s $@.tmp $@; then rm -f $@.tmp; else mv -f $@.tmp $@; fi

# Both the checked-in preset and an output's custom configuration use the SDK's
# current install paths when generating pkg-config files.
ffbuild/config.sh: $(SDK_FFMPEG_CONFIG_DIR)/ffbuild/config.sh ffbuild/.sdk-build-config
	@printf '%s\n' \
		'. "$(SDK_FFMPEG_CONFIG_DIR)/ffbuild/config.sh"' \
		'prefix="$(SDK_RTSMART_BUILD_DIR)/mpp/middleware"' \
		'libdir="$(MPP_MIDDLEWARE_LIB_INSTALL_PATH)"' \
		'incdir="$(MPP_MIDDLEWARE_INC_INSTALL_PATH)"' \
		'source_path="$(SRC_PATH)"' > $@.tmp
	@if cmp -s $@.tmp $@; then rm -f $@.tmp; else mv -f $@.tmp $@; fi

include $(SRC_PATH)/tools/Makefile
include $(SRC_PATH)/ffbuild/common.mak

FF_EXTRALIBS := $(FFEXTRALIBS)
FF_DEP_LIBS  := $(DEP_LIBS)
FF_STATIC_DEP_LIBS := $(STATIC_DEP_LIBS)

$(TOOLS): %$(EXESUF): %.o
	$(LD) $(LDFLAGS) $(LDEXEFLAGS) $(LD_O) $^ $(EXTRALIBS-$(*F)) $(EXTRALIBS) $(ELIBS)

target_dec_%_fuzzer$(EXESUF): target_dec_%_fuzzer.o $(FF_DEP_LIBS)
	$(LD) $(LDFLAGS) $(LDEXEFLAGS) $(LD_O) $^ $(ELIBS) $(FF_EXTRALIBS) $(LIBFUZZER_PATH)

tools/target_bsf_%_fuzzer$(EXESUF): tools/target_bsf_%_fuzzer.o $(FF_DEP_LIBS)
	$(LD) $(LDFLAGS) $(LDEXEFLAGS) $(LD_O) $^ $(ELIBS) $(FF_EXTRALIBS) $(LIBFUZZER_PATH)

tools/target_dem_fuzzer$(EXESUF): tools/target_dem_fuzzer.o $(FF_DEP_LIBS)
	$(LD) $(LDFLAGS) $(LDEXEFLAGS) $(LD_O) $^ $(ELIBS) $(FF_EXTRALIBS) $(LIBFUZZER_PATH)

tools/sofa2wavs$(EXESUF): ELIBS = $(FF_EXTRALIBS)
tools/uncoded_frame$(EXESUF): $(FF_DEP_LIBS)
tools/uncoded_frame$(EXESUF): ELIBS = $(FF_EXTRALIBS)
tools/target_dec_%_fuzzer$(EXESUF): $(FF_DEP_LIBS)

CONFIGURABLE_COMPONENTS =                                           \
    $(wildcard $(FFLIBS:%=$(SRC_PATH)/lib%/all*.c))                 \
    $(SRC_PATH)/libavcodec/bitstream_filters.c                      \
    $(SRC_PATH)/libavcodec/parsers.c                                \
    $(SRC_PATH)/libavformat/protocols.c                             \

config.h: $(SDK_FFMPEG_CONFIG_DIR)/ffbuild/.config
$(SDK_FFMPEG_CONFIG_DIR)/ffbuild/.config: $(CONFIGURABLE_COMPONENTS)
	@-tput bold 2>/dev/null
	@-printf '\nWARNING: $(?) newer than config.h, rerun configure\n\n'
	@-tput sgr0 2>/dev/null

SUBDIR_VARS := CLEANFILES FFLIBS HOSTPROGS TESTPROGS TOOLS               \
               HEADERS ARCH_HEADERS BUILT_HEADERS SKIPHEADERS            \
               ARMV5TE-OBJS ARMV6-OBJS ARMV8-OBJS VFP-OBJS NEON-OBJS     \
               ALTIVEC-OBJS VSX-OBJS MMX-OBJS X86ASM-OBJS                \
               MIPSFPU-OBJS MIPSDSPR2-OBJS MIPSDSP-OBJS MSA-OBJS         \
               MMI-OBJS OBJS SLIBOBJS HOSTOBJS TESTOBJS

define RESET
$(1) :=
$(1)-yes :=
endef

define DOSUBDIR
$(foreach V,$(SUBDIR_VARS),$(eval $(call RESET,$(V))))
SUBDIR := $(1)/
include $(SRC_PATH)/$(1)/Makefile
-include $(SRC_PATH)/$(1)/$(ARCH)/Makefile
-include $(SRC_PATH)/$(1)/$(INTRINSICS)/Makefile
include $(SRC_PATH)/ffbuild/library.mak
endef

$(foreach D,$(FFLIBS),$(eval $(call DOSUBDIR,lib$(D))))

include $(SRC_PATH)/fftools/Makefile
include $(SRC_PATH)/doc/Makefile
include $(SRC_PATH)/doc/examples/Makefile

libavcodec/utils.o libavformat/utils.o libavdevice/avdevice.o libavfilter/avfilter.o libavutil/utils.o libpostproc/postprocess.o libswresample/swresample.o libswscale/utils.o : libavutil/ffversion.h

$(PROGS): %$(PROGSSUF)$(EXESUF): %$(PROGSSUF)_g$(EXESUF)
ifeq ($(STRIPTYPE),direct)
	$(STRIP) -o $@ $<
else
	$(CP) $< $@
	$(STRIP) $@
endif

%$(PROGSSUF)_g$(EXESUF): $(FF_DEP_LIBS)
	$(LD) $(LDFLAGS) $(LDEXEFLAGS) $(LD_O) $(OBJS-$*) $(FF_EXTRALIBS)

VERSION_SH  = $(SRC_PATH)/ffbuild/version.sh
GIT_LOG     = $(SRC_PATH)/.git/logs/HEAD

.version: $(wildcard $(GIT_LOG)) $(VERSION_SH) $(SDK_FFMPEG_CONFIG_DIR)/ffbuild/config.mak
.version: M=@

libavutil/ffversion.h .version:
	$(M)$(VERSION_SH) $(SRC_PATH) libavutil/ffversion.h $(EXTRA_VERSION)
	$(Q)touch .version

# force version.sh to run whenever version might have changed
-include .version

install: install-libs install-headers

install-libs: install-libs-yes

install-data: $(DATA_FILES)
	$(Q)mkdir -p "$(DATADIR)"
	$(INSTALL) -m 644 $(DATA_FILES) "$(DATADIR)"

uninstall: uninstall-data uninstall-headers uninstall-libs uninstall-pkgconfig

uninstall-data:
	$(RM) -r "$(DATADIR)"

clean::
	$(RM) $(CLEANSUFFIXES)
	$(RM) $(addprefix compat/,$(CLEANSUFFIXES)) $(addprefix compat/*/,$(CLEANSUFFIXES)) $(addprefix compat/*/*/,$(CLEANSUFFIXES))
	$(RM) -r coverage-html
	$(RM) -rf coverage.info coverage.info.in lcov

distclean:: clean
	$(RM) .version avversion.h config.asm config.h mapfile  \
		ffbuild/.config ffbuild/config.* libavutil/avconfig.h \
		version.h libavutil/ffversion.h libavcodec/codec_names.h \
		libavcodec/bsf_list.c libavformat/protocol_list.c \
		libavcodec/codec_list.c libavcodec/parser_list.c \
		libavfilter/filter_list.c libavdevice/indev_list.c libavdevice/outdev_list.c \
		libavformat/muxer_list.c libavformat/demuxer_list.c
ifeq ($(SRC_LINK),src)
	$(RM) src
endif
	$(RM) -rf doc/examples/pc-uninstalled
	$(RM) -rf .sdk-config

config:
	@python3 "$(SRC_PATH)/ffbuild/sdk_configure.py" \
		--source "$(SRC_PATH)" --output "$(SDK_FFMPEG_BUILD_DIR)" -- \
		$(FFMPEG_CONFIGURATION) \
		--cross-prefix="$(CROSS_COMPILE)" \
		--prefix="$(SDK_RTSMART_BUILD_DIR)/mpp/middleware" \
		--libdir="$(MPP_MIDDLEWARE_LIB_INSTALL_PATH)" \
		--incdir="$(MPP_MIDDLEWARE_INC_INSTALL_PATH)" \
		--extra-cflags="-mcmodel=medany -march=rv64imafdcv -mabi=lp64d" \
		--extra-ldflags="-mcmodel=medany -march=rv64imafdcv -mabi=lp64d -n --static"

build: all alltools examples testprogs
check: all alltools examples testprogs fate

include $(SRC_PATH)/tests/Makefile

$(sort $(OUTDIRS)):
	$(Q)mkdir -p $@

# Dummy rule to stop make trying to rebuild removed or renamed headers
%.h:
	@:

# Disable suffix rules.  Most of the builtin rules are suffix rules,
# so this saves some time on slow systems.
.SUFFIXES:

.PHONY: all all-yes alltools build check config testprogs
.PHONY: *clean install* uninstall*
endif
