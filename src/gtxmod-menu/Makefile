.RECIPEPREFIX := >
TITLE      := GTXMOD Menu
VERSION    := 01.07
TITLE_ID   := YAHI00004
CONTENT_ID := IV0000-YAHI00004_00-GTXMODMENU000001
LIBS       := -lc -lkernel -lc++ -lSceVideoOut -lScePad -lSceUserService -lSceSysmodule
TOOLCHAIN  := $(OO_PS4_TOOLCHAIN)
PROJDIR    := source
INTDIR     := build
OBJS       := $(INTDIR)/graphics.o $(patsubst $(PROJDIR)/%.cpp,$(INTDIR)/%.o,$(wildcard $(PROJDIR)/*.cpp))
ASSETS     := $(shell find assets -type f -print 2>/dev/null)
CXXFLAGS   := -Wno-c++11-narrowing --target=x86_64-pc-freebsd12-elf -D_GNU_SOURCE -O2 -fPIC -funwind-tables -c -isysroot $(TOOLCHAIN) -isystem $(TOOLCHAIN)/include -std=c++11 -isystem $(TOOLCHAIN)/include/c++/v1 -I$(TOOLCHAIN)/samples/_common -I$(PROJDIR)
LDFLAGS    := -m elf_x86_64 -pie --script $(TOOLCHAIN)/link.x --eh-frame-hdr -L$(TOOLCHAIN)/lib $(LIBS) $(TOOLCHAIN)/lib/crt1.o
TOOLS      := $(TOOLCHAIN)/bin/linux
all: $(CONTENT_ID).pkg
$(CONTENT_ID).pkg: pkg.gp4
> $(TOOLS)/PkgTool.Core pkg_build $< .
pkg.gp4: eboot.bin sce_sys/param.sfo sce_sys/icon0.png sce_module/libc.prx sce_module/libSceFios2.prx $(ASSETS)
> python3 ../../tools/create_gp4_from_tree.py $@ $(CONTENT_ID)
> python3 ../../tools/fix_gp4_dirs.py $@
$(PROJDIR)/graphics.cpp:
> cp ../gtxmod-mod-installer/installer/graphics.cpp $@
$(PROJDIR)/graphics.h:
> cp ../gtxmod-mod-installer/installer/graphics.h $@
$(PROJDIR)/font8x8_basic.h:
> curl -L --fail --retry 3 -o $@ https://raw.githubusercontent.com/dhepper/font8x8/master/font8x8_basic.h
sce_module/libc.prx:
> mkdir -p sce_module
> cp ../gtxmod-mod-installer/sce_module/libc.prx $@
sce_module/libSceFios2.prx:
> mkdir -p sce_module
> cp ../gtxmod-mod-installer/sce_module/libSceFios2.prx $@
sce_sys/icon0.png:
> mkdir -p sce_sys
> cp ../gtxmod-mod-installer/sce_sys/icon0.png $@
sce_sys/param.sfo: Makefile
> mkdir -p sce_sys
> $(TOOLS)/PkgTool.Core sfo_new $@
> $(TOOLS)/PkgTool.Core sfo_setentry $@ APP_TYPE --type Integer --maxsize 4 --value 1
> $(TOOLS)/PkgTool.Core sfo_setentry $@ APP_VER --type Utf8 --maxsize 8 --value '$(VERSION)'
> $(TOOLS)/PkgTool.Core sfo_setentry $@ ATTRIBUTE --type Integer --maxsize 4 --value 0
> $(TOOLS)/PkgTool.Core sfo_setentry $@ CATEGORY --type Utf8 --maxsize 4 --value 'gd'
> $(TOOLS)/PkgTool.Core sfo_setentry $@ CONTENT_ID --type Utf8 --maxsize 48 --value '$(CONTENT_ID)'
> $(TOOLS)/PkgTool.Core sfo_setentry $@ DOWNLOAD_DATA_SIZE --type Integer --maxsize 4 --value 0
> $(TOOLS)/PkgTool.Core sfo_setentry $@ SYSTEM_VER --type Integer --maxsize 4 --value 0
> $(TOOLS)/PkgTool.Core sfo_setentry $@ TITLE --type Utf8 --maxsize 128 --value '$(TITLE)'
> $(TOOLS)/PkgTool.Core sfo_setentry $@ TITLE_ID --type Utf8 --maxsize 12 --value '$(TITLE_ID)'
> $(TOOLS)/PkgTool.Core sfo_setentry $@ VERSION --type Utf8 --maxsize 8 --value '$(VERSION)'
eboot.bin: $(INTDIR) $(OBJS)
> ld.lld $(INTDIR)/*.o -o $(INTDIR)/menu.elf $(LDFLAGS)
> $(TOOLS)/create-fself -in=$(INTDIR)/menu.elf -out=$(INTDIR)/menu.oelf --eboot "eboot.bin" --paid 0x3800000000000011
$(INTDIR)/%.o: $(PROJDIR)/%.cpp $(PROJDIR)/font8x8_basic.h $(PROJDIR)/graphics.h | $(INTDIR)
> clang++ $(CXXFLAGS) -o $@ $<
$(INTDIR):
> mkdir -p $(INTDIR)
clean:
> rm -f $(CONTENT_ID).pkg pkg.gp4 eboot.bin sce_sys/param.sfo $(INTDIR)/*.elf $(INTDIR)/*.o
.PHONY: all clean
