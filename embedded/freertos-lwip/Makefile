# The FreeRTOS + lwIP + Mbed TLS example for a Cortex-M4F, with arm-none-eabi-gcc and newlib-nano (GNU make):
#
#   ./fetch.sh && make            build/expcat.elf, build/footprint.txt
#
# SPDX-FileCopyrightText: 2026 7x (se7enx.com), Exponential Foundation and 7x
# SPDX-License-Identifier: MIT OR LGPL-2.1-or-later OR GPL-2.0-or-later

CROSS ?= arm-none-eabi-
CC = $(CROSS)gcc
AR = $(CROSS)ar
SIZE = $(CROSS)size
ROOT = ../..
D = deps
CPU = -mcpu=cortex-m4 -mthumb -mfloat-abi=hard -mfpu=fpv4-sp-d16
CFLAGS = $(CPU) -Os -g -ffunction-sections -fdata-sections -Wall -Wno-unused-function \
         -I. -I$(D)/freertos/include -I$(D)/freertos/portable/GCC/ARM_CM4F \
         -I$(D)/lwip/src/include -I$(D)/lwip/contrib/ports/freertos/include \
         -I$(D)/mbedtls/include -DMBEDTLS_USER_CONFIG_FILE='"exp_mbedtls_user_config.h"' \
         -I$(ROOT)/include -I$(ROOT)/src
LDFLAGS = $(CPU) -T cortex-m4.ld -nostartfiles --specs=nano.specs --specs=nosys.specs -Wl,--gc-sections \
          -Wl,-Map,build/expcat.map

FREERTOS_SRC = $(addprefix $(D)/freertos/,tasks.c queue.c list.c timers.c event_groups.c \
               portable/GCC/ARM_CM4F/port.c portable/MemMang/heap_4.c)
LWIP_SRC = $(wildcard $(D)/lwip/src/core/*.c $(D)/lwip/src/core/ipv4/*.c $(D)/lwip/src/api/*.c) \
           $(D)/lwip/src/netif/ethernet.c $(D)/lwip/contrib/ports/freertos/sys_arch.c
MBEDTLS_SRC = $(wildcard $(D)/mbedtls/library/*.c)
EXP_SRC = $(ROOT)/src/exp_json.c $(ROOT)/src/exp_client.c $(ROOT)/src/exp_api.c $(ROOT)/src/exp_net_socket.c
APP_SRC = main.c startup.c

obj = $(patsubst %.c,build/obj/%.o,$(subst $(ROOT)/,exp/,$(1)))

all: build/expcat.elf build/footprint.txt

build/obj/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

build/obj/exp/%.o: $(ROOT)/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -DEXP_LWIP -c $< -o $@

build/libfreertos.a: $(call obj,$(FREERTOS_SRC))
build/liblwip.a: $(call obj,$(LWIP_SRC))
build/libmbedtls.a: $(call obj,$(MBEDTLS_SRC))
build/libexponentialcms.a: $(call obj,$(EXP_SRC))
build/%.a:
	rm -f $@
	$(AR) rcs $@ $^

build/expcat.elf: $(call obj,$(APP_SRC)) build/libexponentialcms.a build/liblwip.a build/libmbedtls.a build/libfreertos.a
	$(CC) $(LDFLAGS) -o $@ $(call obj,$(APP_SRC)) -Wl,--start-group build/libexponentialcms.a build/liblwip.a \
	    build/libmbedtls.a build/libfreertos.a -lc -lm -lnosys -Wl,--end-group

# what each library leaves in the linked image (text+rodata: flash; data: flash and RAM; bss: RAM)
build/footprint.txt: build/expcat.elf
	$(SIZE) -A build/expcat.elf > build/size-sections.txt
	$(SIZE) build/expcat.elf | tee $@
	sh footprint.sh build/expcat.map >> $@
	cat $@

clean:
	rm -rf build

.PHONY: all clean
