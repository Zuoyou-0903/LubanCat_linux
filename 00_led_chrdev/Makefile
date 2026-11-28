KERNEL_DIR := $(abspath ../../kernel/)
BUILD_DIR := $(CURDIR)/build

ARCH := arm64
CROSS_COMPILE := aarch64-linux-gnu-
export ARCH CROSS_COMPILE

obj-m := led_chrdev.o

.PHONY: all clean

all:
	mkdir -p "$(BUILD_DIR)"
	ln -sfn "$(CURDIR)/led_chrdev.c" "$(BUILD_DIR)/led_chrdev.c"
	ln -sfn "$(CURDIR)/Makefile" "$(BUILD_DIR)/Makefile"
	$(MAKE) -C "$(KERNEL_DIR)" M="$(BUILD_DIR)" modules
	$(CROSS_COMPILE)gcc -Wall -Wextra -O2 led_blink.c -o "$(BUILD_DIR)/led_blink"

clean:
	rm -rf -- "$(BUILD_DIR)"