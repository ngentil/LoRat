# LoRat firmware for the ESP32-S3 N16R8, from esp32-sdr-trx's Makefile (0BSD; see sdr/NOTICE).
#
# Needs ESP-IDF v5.5 (its headers, ROM linker scripts, bootloader, a few SDK sources and the vendor PHY library) and its
# xtensa-esp32s3-elf toolchain, as in the espressif/idf:v5.5.5 container. `make` builds build/lorat.bin, the bootloader
# and the partition table; `make flash-image` puts them together into one image for a 16 MB board.

IDF_PATH ?= $(error IDF_PATH is not set; source ESP-IDF v5.5's export.sh)
CROSS ?= xtensa-esp32s3-elf-
ESPTOOL ?= esptool.py
BUILD ?= build
VERSION ?= 0.1.0
RUN ?= 0

CC := $(CROSS)gcc
CXX := $(CROSS)g++
NM := $(CROSS)nm
SIZE := $(CROSS)size
OBJDUMP := $(CROSS)objdump
IDF := $(IDF_PATH)/components
R := ../receiver

APP_INCLUDE_DIRS := \
	soc/esp32s3/include soc/esp32s3/register soc/include esp_common/include \
	hal/esp32s3/include hal/include hal/platform_port/include \
	esp_rom/include esp_rom/esp32s3/include esp_rom/esp32s3 \
	esp_hw_support/include esp_hw_support/port/esp32s3/include \
	esp_phy/include esp_phy/esp32s3/include xtensa/include xtensa/esp32s3/include \
	esp_system/include esp_libc/include log/include esp_timer/include esp_psram/device/include
SDK_INCLUDE_DIRS := \
	esp_hw_support/include esp_hw_support/include/soc esp_hw_support/include/soc/esp32s3 \
	esp_hw_support/dma/include esp_hw_support/ldo/include esp_hw_support/debug_probe/include \
	esp_hw_support/mspi_timing_tuning/include \
	esp_hw_support/mspi_timing_tuning/tuning_scheme_impl/include \
	esp_hw_support/power_supply/include esp_hw_support/port/include \
	esp_hw_support/include/esp_private esp_hw_support/port/esp32s3 \
	esp_hw_support/port/esp32s3/include esp_hw_support/mspi_timing_tuning/port/esp32s3 \
	esp_hw_support/mspi_timing_tuning/port/esp32s3/include \
	log/include esp_rom/include esp_rom/esp32s3/include esp_rom/esp32s3/include/esp32s3 \
	esp_rom/esp32s3 esp_common/include newlib/platform_include \
	xtensa/esp32s3/include xtensa/include xtensa/deprecated_include \
	soc/include soc/esp32s3 soc/esp32s3/include soc/esp32s3/register \
	efuse/include efuse/esp32s3/include spi_flash/include \
	hal/platform_port/include hal/esp32s3/include hal/include \
	bootloader_support/include bootloader_support/bootloader_flash/include \
	bootloader_support/private_include esp_security/include \
	esp_phy/include esp_phy/esp32s3/include esp_psram/device/include esp_psram/include esp_gpio/include esp_driver_gpio/include
APP_INCLUDES := -I. -Isdr -Isrc -Iratcomms -I$(R) $(addprefix -I$(IDF)/,$(APP_INCLUDE_DIRS))
SDK_INCLUDES := -I. $(addprefix -I$(IDF)/,$(SDK_INCLUDE_DIRS))

COMMON_FLAGS := -g -mlongcalls -ffunction-sections -fdata-sections -mtext-section-literals
# Loop-pattern replacement is off so the compiler never puts memset/memcpy calls into core 1's own code.
APP_CFLAGS := $(COMMON_FLAGS) -O2 -std=gnu11 -ffreestanding -fno-builtin -fno-tree-loop-distribute-patterns \
	-Wall -Wextra $(EXTRA_CFLAGS) -DESPDR_NARROWBAND=1 -DLORAT_VERSION=\"$(VERSION)\" -DLORAT_RUN=$(RUN) $(APP_INCLUDES)
APP_CXXFLAGS := $(COMMON_FLAGS) -Os -std=gnu++17 -ffreestanding -fno-exceptions -fno-rtti -fno-threadsafe-statics \
	-fno-use-cxa-atexit -Wall -Wextra $(EXTRA_CFLAGS) -DLORAT_VERSION=\"$(VERSION)\" $(APP_INCLUDES)
SDK_CFLAGS := $(COMMON_FLAGS) -Os -std=gnu17 -freorder-blocks -fstrict-volatile-bitfields \
	-fno-builtin-memcpy -fno-builtin-memset -fno-builtin-bzero \
	-fno-jump-tables -fno-tree-switch-conversion -fno-stack-protector \
	-DBOOTLOADER_BUILD=1 -DESP_PLATFORM -DNON_OS_BUILD=1 -D_GNU_SOURCE \
	-DSOC_MMU_PAGE_SIZE=CONFIG_MMU_PAGE_SIZE -DSOC_XTAL_FREQ_MHZ=CONFIG_XTAL_FREQ \
	-Wno-unused-parameter $(SDK_INCLUDES)
ASFLAGS := -g -mlongcalls -mtext-section-literals -Isdr

SDR_SOURCES := app_desc.c capture.c dsp_fast.c libc.c platform.c radio.c
SRC_SOURCES := air.c auto.c chat.c chip.c feed.c flashcode.c json.c main.c proto.c selftest.c start.c update.c delta.c
SDK_SOURCES := \
	$(IDF)/esp_hw_support/port/esp32s3/rtc_clk.c \
	$(IDF)/esp_hw_support/port/esp32s3/rtc_init.c \
	$(IDF)/esp_hw_support/port/esp32s3/rtc_sleep.c \
	$(IDF)/esp_hw_support/port/esp32s3/rtc_time.c \
	$(IDF)/log/src/noos/log_timestamp.c \
	$(IDF)/esp_phy/esp32s3/phy_init_data.c \
	$(IDF)/esp_psram/esp32s3/esp_psram_impl_octal.c \
	$(IDF)/soc/esp32s3/gpio_periph.c

OBJECTS := \
	$(addprefix $(BUILD)/,$(SDR_SOURCES:.c=.o)) $(addprefix $(BUILD)/,$(SRC_SOURCES:.c=.o)) \
	$(BUILD)/rx.o $(BUILD)/s3.o $(BUILD)/lorat.o $(BUILD)/router.o $(BUILD)/missing.o $(BUILD)/dsp_fast_s.o $(BUILD)/dsp_fast_core1.o $(BUILD)/dsp_fast_core1_s.o \
	$(addprefix $(BUILD)/sdk/,$(notdir $(SDK_SOURCES:.c=.o))) $(BUILD)/startup.o $(BUILD)/vectors.o

ROM_LD := $(IDF)/esp_rom/esp32s3/ld
LINKER_SCRIPTS := -T lorat.ld -T $(ROM_LD)/esp32s3.rom.ld -T $(BUILD)/rom-libc.ld \
	-T $(ROM_LD)/esp32s3.rom.libgcc.ld -T $(ROM_LD)/esp32s3.rom.api.ld \
	-T $(IDF)/soc/esp32s3/ld/esp32s3.peripherals.ld
LIBRARIES := $(IDF)/esp_phy/lib/esp32s3/libphy.a -lm -lgcc
HEADERS := $(wildcard src/*.h) $(wildcard sdr/*.h) $(wildcard ratcomms/*.h) $(R)/rx.h src/vectors_gen.h sdkconfig.h

# The emulator's build: no radio and no PSRAM (QEMU has neither), so the rest can be checked there. make qemu-test
QEMU ?= qemu-system-xtensa
BOOTLOADER ?= flash/bootloader.bin
qemu-test:
	$(MAKE) BUILD=build-qemu EXTRA_CFLAGS=-DLORAT_NO_RADIO=1 build-qemu/lorat.bin build-qemu/partitions.bin
	sh tools/dsp_check.sh $(QEMU)
	python3 tools/qemu_check.py $(QEMU) $(BOOTLOADER) build-qemu
	python3 tools/qemu_slots.py $(QEMU) $(BOOTLOADER) build-qemu
	for n in 1 2 3 5; do $(MAKE) BUILD=build-qemu-$$n EXTRA_CFLAGS="-DLORAT_NO_RADIO=1 -DLORAT_CRASH_AT=$$n" build-qemu-$$n/lorat.bin build-qemu-$$n/partitions.bin && \
	  python3 tools/qemu_crash.py $(QEMU) $(BOOTLOADER) build-qemu-$$n $$n || exit 1; done

.PHONY: all clean flash-image size qemu-test
.DEFAULT_GOAL := all
all: $(BUILD)/lorat.bin $(BUILD)/partitions.bin size

src/vectors_gen.h: ../tests/protocol-vectors.json tools/make_vectors_h.py
	python3 tools/make_vectors_h.py $< $@

$(BUILD)/%.o: sdr/%.c $(HEADERS) | $(BUILD)
	$(CC) $(APP_CFLAGS) -c $< -o $@
$(BUILD)/%.o: src/%.c $(HEADERS) | $(BUILD)
	$(CC) $(APP_CFLAGS) -c $< -o $@
$(BUILD)/lorat.o: src/lorat.cpp $(HEADERS) | $(BUILD)
	$(CXX) $(APP_CXXFLAGS) -c $< -o $@
$(BUILD)/%.o: ratcomms/%.cpp $(HEADERS) | $(BUILD)
	$(CXX) $(APP_CXXFLAGS) -c $< -o $@
$(BUILD)/rx.o: $(R)/rx.c $(R)/rx.h $(R)/tables.h | $(BUILD)
	$(CC) $(APP_CFLAGS) -c $< -o $@
$(BUILD)/s3.o: $(R)/s3.S | $(BUILD)
	$(CC) $(ASFLAGS) -c $< -o $@
# The radio's filter, built twice so each core has its own copy in its own memory. sdr/dsp.c is the plain version it's checked against.
CORE1 := '-DDSP_NAME(x)=x\#\#_core1'
$(BUILD)/dsp_fast_s.o: sdr/dsp_fast.S | $(BUILD)
	$(CC) $(ASFLAGS) -c $< -o $@
$(BUILD)/dsp_fast_core1_s.o: sdr/dsp_fast.S | $(BUILD)
	$(CC) $(ASFLAGS) $(CORE1) -DDSP_SECTION=.core1_text -c $< -o $@
$(BUILD)/dsp_fast_core1.o: sdr/dsp_fast.c sdr/dsp.h | $(BUILD)
	$(CC) $(APP_CFLAGS) $(CORE1) -DDSP_FUNC=dsp_unit_core1 '-DDSP_ATTR=__attribute__((section(".core1_text")))' -c $< -o $@
$(BUILD)/sdk/%.o: | $(BUILD)/sdk
	$(CC) $(SDK_CFLAGS) -c $(filter %/$*.c,$(SDK_SOURCES)) -o $@
$(BUILD)/startup.o: sdr/startup.S | $(BUILD)
	$(CC) $(ASFLAGS) -c $< -o $@
$(BUILD)/vectors.o: sdr/vectors.S | $(BUILD)
	$(CC) $(ASFLAGS) -c $< -o $@

# The ROM's memcpy/memset/memmove use ROM working memory that captures overwrite; libc.c's are used instead.
$(BUILD)/rom-libc.ld: $(ROM_LD)/esp32s3.rom.libc.ld | $(BUILD)
	sed -E '/^(memcpy|memset|memmove) = /d' $< > $@

$(BUILD)/lorat.elf: $(OBJECTS) $(BUILD)/rom-libc.ld lorat.ld
	$(CC) -nostdlib -Wl,--gc-sections -Wl,--orphan-handling=warn -Wl,--fatal-warnings \
		-Wl,-Map,$(BUILD)/lorat.map $(LINKER_SCRIPTS) $(OBJECTS) \
		-Wl,--start-group $(LIBRARIES) -Wl,--end-group -o $@
	$(NM) -n $@ > $(BUILD)/lorat.sym
	@for symbol in $$($(NM) -g --defined-only $(filter $(BUILD)/%.o,$(OBJECTS)) | awk 'NF == 3 {print $$3}'); do \
		address=$$(awk -v s="$$symbol" '$$3 == s {print $$1}' $(BUILD)/lorat.sym); \
		case $$address in 400[0-5]*) echo "error: $$symbol resolves to ROM at 0x$$address" >&2; exit 1;; esac; \
	done

$(BUILD)/lorat.bin: $(BUILD)/lorat.elf
	$(ESPTOOL) --chip esp32s3 elf2image --flash-mode dio --flash-freq 80m --flash-size 16MB $< -o $@

# One image for a 16 MB N16R8, flashed at 0x0: bootloader, partition table, then the app at 0x10000. The gaps are
# 0xFF, so installing it clears the settings at 0x9000 too. The app carries this file.
flash-image: $(BUILD)/lorat.bin $(BUILD)/partitions.bin
	$(ESPTOOL) --chip esp32s3 merge-bin -o $(BUILD)/lorat-esp32s3-n16r8.bin --flash-mode dio --flash-freq 80m --flash-size 16MB \
		0x0 $(BOOTLOADER) 0x8000 $(BUILD)/partitions.bin 0x10000 $(BUILD)/lorat.bin

$(BUILD)/partitions.bin: partitions.csv | $(BUILD)
	python3 $(IDF)/partition_table/gen_esp32part.py --flash-size 16MB $< $@

size: $(BUILD)/lorat.elf
	python3 tools/fill.py $(BUILD)/lorat.elf $(BUILD)/lorat.map | tee $(BUILD)/fill.txt

$(BUILD) $(BUILD)/sdk:
	mkdir -p $@

clean:
	rm -rf $(BUILD)
