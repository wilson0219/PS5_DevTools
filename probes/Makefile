include $(PS5_PAYLOAD_SDK)/toolchain/prospero.mk
CFLAGS := -std=gnu11 -O2 -g -Wall -Wno-unused-function
all: ps.elf crashme.elf crashwatch.elf audio.elf audio2.elf audio3.elf toast.elf libs.elf sig.elf sysctls.elf elfread.elf
%.elf: %.c common.h
	$(CC) $(CFLAGS) -o $@ $< $(LIBS_$*) -lpthread
crashme.elf: CFLAGS += -O0 -fno-omit-frame-pointer
LIBS_audio := -lSceAudioOut -lSceUserService
LIBS_audio2 := -lSceAudioOut -lSceUserService
LIBS_audio3 := -lSceAudioOut -lSceUserService
