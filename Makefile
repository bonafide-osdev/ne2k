C_CODE = ne2k.c
ASM_CODE = 
CLEAN = ne2k.bin

all: ne2k.bin

USER_BIN_FILE = ne2k
INSTALL_BINS = ne2k.bin

include $(BUILD_HELPERS)/Makefile.common
include $(BUILD_HELPERS)/Makefile.user
