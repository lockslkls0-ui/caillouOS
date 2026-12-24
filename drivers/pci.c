/* drivers/pci.c — Enumeration complete du bus PCI + BARs + Bus Mastering */
#include "types.h"
#define PCI_ADDR 0xCF8
#define PCI_DATA 0xCFC
#define MAX_PCI  64

static pci_dev_t list[MAX_PCI];
static int total = 0;

static uint32_t pci_r32(uint8_t bus, uint8_t slot, uint8_t func, uint8_t off) {
    uint32_t a = 0x80000000U | ((uint32_t)bus << 16) | ((uint32_t)slot << 11) | ((uint32_t)func << 8) | (off & 0xFCU);
    outl(PCI_ADDR, a);
    return inl(PCI_DATA);
}

static void pci_w32(uint8_t bus, uint8_t slot, uint8_t func, uint8_t off, uint32_t val) {
    uint32_t a = 0x80000000U | ((uint32_t)bus << 16) | ((uint32_t)slot << 11) | ((uint32_t)func << 8) | (off & 0xFCU);
    outl(PCI_ADDR, a);
    outl(PCI_DATA, val);
}

static void pci_add_func(uint8_t bus, uint8_t slot, uint8_t func) {
    if (total >= MAX_PCI) return;
    uint32_t id = pci_r32(bus, slot, func, 0x00);
    uint16_t v = (uint16_t)(id & 0xFFFFU);
    if (v == 0xFFFFU) return;

    uint32_t cls = pci_r32(bus, slot, func, 0x08);
    list[total].bus        = bus;
    list[total].slot       = slot;
    list[total].func       = func;
    list[total].vendor_id  = v;
    list[total].device_id  = (uint16_t)((id >> 16) & 0xFFFFU);
    list[total].prog_if    = (uint8_t)((cls >> 8) & 0xFFU);
    list[total].subclass   = (uint8_t)((cls >> 16) & 0xFFU);
    list[total].class_code = (uint8_t)((cls >> 24) & 0xFFU);

    for (int i = 0; i < 6; i++) {
        list[total].bar[i] = pci_r32(bus, slot, func, (uint8_t)(0x10 + i * 4));
    }
    total++;
}

void pci_scan(void) {
    total = 0;
    for (uint16_t bus = 0; bus < 256 && total < MAX_PCI; bus++) {
        for (uint8_t slot = 0; slot < 32 && total < MAX_PCI; slot++) {
            uint32_t id = pci_r32((uint8_t)bus, slot, 0, 0x00);
            if ((id & 0xFFFFU) == 0xFFFFU) continue;

            pci_add_func((uint8_t)bus, slot, 0);

            uint32_t hdr = pci_r32((uint8_t)bus, slot, 0, 0x0C);
            if ((hdr >> 16) & 0x80U) {
                for (uint8_t func = 1; func < 8 && total < MAX_PCI; func++) {
                    pci_add_func((uint8_t)bus, slot, func);
                }
            }
        }
    }
}

int pci_count(void) { return total; }
const pci_dev_t* pci_get(int idx) { return (idx >= 0 && idx < total) ? &list[idx] : NULL; }

const pci_dev_t* pci_find_device(uint8_t class_code, uint8_t subclass) {
    for (int i = 0; i < total; i++) {
        if (list[i].class_code == class_code && list[i].subclass == subclass) {
            return &list[i];
        }
    }
    return NULL;
}

void pci_enable_bus_master(const pci_dev_t* dev) {
    if (!dev) return;
    uint32_t cmd = pci_r32(dev->bus, dev->slot, dev->func, 0x04);
    cmd |= (1U << 2) | (1U << 1); /* Bit 2 = Bus Master (DMA), Bit 1 = Memory Space */
    pci_w32(dev->bus, dev->slot, dev->func, 0x04, cmd);
}

const char* pci_class_name(uint8_t cc, uint8_t sc) {
    if (cc == 0x06 && sc == 0x00) return "Host Bridge";
    if (cc == 0x06 && sc == 0x01) return "ISA Bridge";
    if (cc == 0x06) return "Bridge";
    if (cc == 0x03) return "Carte Graphique";
    if (cc == 0x02) return "Carte Reseau";
    if (cc == 0x01 && sc == 0x06) return "Disque AHCI/SATA";
    if (cc == 0x01 && sc == 0x08) return "Disque NVMe";
    if (cc == 0x01 && sc == 0x01) return "Disque IDE/ATA";
    if (cc == 0x01) return "Stockage";
    if (cc == 0x0C && sc == 0x03) return "Controleur USB";
    if (cc == 0x04) return "Carte Son";
    return "Periph. PCI";
}
