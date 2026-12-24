AS      = nasm
CC      = gcc
LD      = ld
CFLAGS  = -m32 -ffreestanding -O2 -Wall -Wextra -fno-pic -fno-stack-protector -nostdlib -Iinclude
LDFLAGS = -m elf_i386 -T linker.ld

ASM_SRCS = arch/x86/boot.s arch/x86/isr.s
C_SRCS   = arch/x86/gdt.c arch/x86/idt.c \
           mm/pmm.c mm/paging.c mm/heap.c \
           drivers/serial.c drivers/pit.c drivers/keyboard.c drivers/mouse.c drivers/pci.c drivers/hw.c drivers/fb.c drivers/pcspeaker.c drivers/ac97.c drivers/media.c drivers/e1000.c drivers/uhci.c drivers/ata.c drivers/ahci.c kernel/tools.c fs/trash.c drivers/rtc.c \
           fs/vfs.c \
           kernel/kstring.c kernel/desktop.c kernel/shell.c kernel/elf.c kernel/sched.c net/net.c fs/fat32.c kernel/main.c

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
	qemu-system-x86_64 -cdrom build/caillou-os.iso -boot d -drive id=disk,file=build/sata-disk.img,format=raw,if=none -device ahci,id=ahci -device ide-hd,drive=disk,bus=ahci.0 -audiodev pa,id=snd0 -device AC97,audiodev=snd0 -netdev user,id=net0 -device e1000,netdev=net0 -device piix3-usb-uhci -accel kvm -accel tcg -display gtk,zoom-to-fit=on -serial stdio -m 128M
