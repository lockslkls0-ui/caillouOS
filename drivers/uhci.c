/* drivers/uhci.c — Pilote Controleur USB PCI (UHCI / Root Hub Detection) */
#include "types.h"

static uint16_t uhci_io_base = 0;
static int uhci_ok = 0;
static int usb_ports_connected = 0;

static inline uint16_t uhci_inw(uint16_t port) {
    uint16_t ret;
    __asm__ volatile ("inw %1, %0" : "=a"(ret) : "Nd"(port));
    return ret;
}

static inline void uhci_outw(uint16_t port, uint16_t val) {
    __asm__ volatile ("outw %0, %1" : : "a"(val), "Nd"(port));
}

int uhci_init(void) {
    uhci_ok = 0;
    usb_ports_connected = 0;
    const pci_dev_t* dev = pci_find_device(0x0C, 0x03);
    if (!dev) return -1;

    pci_enable_bus_master(dev);
    uint32_t bar4 = dev->bar[4] & 0xFFFCU;
    if (bar4 != 0) {
        uhci_io_base = (uint16_t)bar4;
        uhci_outw(uhci_io_base + 0x00U, 0x0002U);
        for (int i = 0; i < 2000; i++) io_wait();
        uhci_outw(uhci_io_base + 0x00U, 0x0001U);
        for (int p = 0; p < 2; p++) {
            uint16_t st = uhci_inw((uint16_t)(uhci_io_base + 0x10U + p * 2U));
            if (st & 0x0001U) usb_ports_connected++;
        }
    }
    uhci_ok = 1;
    return 0;
}

int uhci_is_ready(void)       { return uhci_ok; }
int uhci_connected_devs(void) { return usb_ports_connected; }
