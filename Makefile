.SUFFIXES:

# Значения по умолчанию соответствуют образу ps3dev/ps3dev
PS3DEV  ?= /usr/local/ps3dev
PSL1GHT ?= $(PS3DEV)
export PS3DEV PSL1GHT

include $(PSL1GHT)/ppu_rules

TARGET    := TEST_PS3
TITLE     := Night Shift Security Game
APPID     := FNAF00001
CONTENTID := UP0001-$(APPID)_00-0000000000000000

# Стандартные ICON0.PNG и шаблон PARAM.SFO из SDK
ICON0     := $(PS3DEV)/bin/ICON0.PNG
SFOXML    := $(PS3DEV)/bin/sfo.xml

CFLAGS    = -O2 -std=gnu99 -Wall -Wextra -mcpu=cell $(MACHDEP) $(INCLUDE)
LDFLAGS   = $(MACHDEP)
PORTLIBS  ?= $(PS3DEV)/portlibs/ppu
LIBS      := -lpng -lz -lvorbisfile -lvorbis -logg -laudio -lrsx -lgcm_sys -lio -lsysutil -lrt -llv2 -lm

ifneq ($(notdir $(CURDIR)),build)
# ---------- запуск из корня репозитория ----------
# Линкуем через ppu-gcc (по умолчанию make взял бы системный ld)
export LD       := $(CC)
export OUTPUT   := $(CURDIR)/$(TARGET)
export BUILDDIR := $(CURDIR)/build
export DEPSDIR  := $(BUILDDIR)
export VPATH    := $(CURDIR)/source
export OFILES   := $(patsubst %.c,%.o,$(notdir $(wildcard source/*.c)))
export INCLUDE  := -I$(CURDIR)/source -I$(PORTLIBS)/include $(LIBPSL1GHT_INC)
export LIBPATHS := -L$(PORTLIBS)/lib $(LIBPSL1GHT_LIB)
# содержимое этого каталога правило %.pkg копирует в pkg/
export PKGFILES := $(BUILDDIR)/staging

.PHONY: all pkg clean

all:
	@mkdir -p $(BUILDDIR)
	@$(MAKE) --no-print-directory -C $(BUILDDIR) -f $(CURDIR)/Makefile $(OUTPUT).self

pkg:
	@rm -rf $(BUILDDIR)/pkg $(PKGFILES)
	@mkdir -p $(PKGFILES)/USRDIR/data
	@if [ -d data ]; then cp -r data/. $(PKGFILES)/USRDIR/data/; fi
	@$(MAKE) --no-print-directory -C $(BUILDDIR) -f $(CURDIR)/Makefile $(OUTPUT).pkg
	@cp $(BUILDDIR)/pkg/USRDIR/EBOOT.BIN $(CURDIR)/EBOOT.BIN
	@echo "Готово: $(TARGET).pkg и EBOOT.BIN"

clean:
	@rm -rf $(BUILDDIR) $(OUTPUT).elf $(OUTPUT).self $(OUTPUT).fake.self \
		$(OUTPUT).pkg $(OUTPUT).gnpdrm.pkg $(CURDIR)/EBOOT.BIN

else
# ---------- запуск внутри build/ ----------
$(OUTPUT).pkg:  $(OUTPUT).self
$(OUTPUT).self: $(OUTPUT).elf
$(OUTPUT).elf:  $(OFILES)

-include $(OFILES:.o=.d)

endif
