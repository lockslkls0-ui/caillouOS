AS      = nasm
CC      = gcc
LD      = ld
CFLAGS  = -m32 -ffreestanding -O2 -Wall -Wextra -fno-pic -fno-stack-protector -nostdlib -Iinclude
LDFLAGS = -m elf_i386 -T linker.ld

ASM_SRCS = arch/x86/boot.s arch/x86/isr.s
C_SRCS   = arch/x86/gdt.c arch/x86/idt.c \
           mm/pmm.c mm/paging.c mm/heap.c \
           drivers/serial.c drivers/pit.c drivers/keyboard.c drivers/mouse.c drivers/pci.c drivers/hw.c drivers/fb.c drivers/pcspeaker.c drivers/ata.c kernel/tools.c fs/trash.c drivers/rtc.c \
           fs/vfs.c \
           kernel/kstring.c kernel/desktop.c kernel/shell.c kernel/main.c

OBJS = $(patsubst %.s,build/%.o,$(ASM_SRCS)) $(patsubst %.c,build/%.o,$(C_SRCS))

all: build/kernel.bin

build/%.o: %.s
	@mkdir -p $(dir $@)
	$(AS) -f elf32 $< -o $@

build/%.o: %.c include/types.h
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

build/kernel.bin: $(OBJS) linker.ld
	$(LD) $(LDFLAGS) -o $@ $(OBJS)

iso: build/kernel.bin grub.cfg
	@mkdir -p build/iso/boot/grub
	cp build/kernel.bin build/iso/boot/kernel.bin
	cp grub.cfg build/iso/boot/grub/grub.cfg
	grub-mkrescue -o build/caillou-os.iso build/iso

qemu: iso
	@if [ -r /dev/kvm ] && [ -w /dev/kvm ]; then \
		qemu-system-x86_64 -cdrom build/caillou-os.iso -serial stdio -m 128M -accel kvm -accel tcg -display gtk,zoom-to-fit=on; \
	else \
		qemu-system-x86_64 -cdrom build/caillou-os.iso -serial stdio -m 128M -accel tcg -display gtk,zoom-to-fit=on; \
	fi

qemu-safe: iso
	qemu-system-x86_64 -cdrom build/caillou-os.iso -serial stdio -m 128M

audit:
	bash tests/audit.sh

selftest: iso
	@echo "[SELFTEST] Verification boot headless QEMU (12s)..."
	@rm -f build/serial.log
	@timeout 12 qemu-system-x86_64 -cdrom build/caillou-os.iso -display none -serial file:build/serial.log -m 128M >/dev/null 2>&1 || true
	@cat build/serial.log 2>/dev/null || true
	@grep -q "CaillouOS" build/serial.log && echo "[OK] Kernel demarre et repond sur COM1" || (echo "[FAIL] Aucune sortie CaillouOS sur COM1" && exit 1)

clean:
	rm -rf build
