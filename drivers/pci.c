/* drivers/pci.c — Enumeration reelle du bus PCI */
#include "types.h"
#define PCI_ADDR 0xCF8
#define PCI_DATA 0xCFC
#define MAX_PCI  24

static pci_dev_t list[MAX_PCI];
static int total = 0;

static uint32_t pci_r32(uint8_t bus, uint8_t slot, uint8_t func, uint8_t off) {
    uint32_t a = 0x80000000U | ((uint32_t)bus << 16) | ((uint32_t)slot << 11) | ((uint32_t)func << 8) | (off & 0xFCU);
    outl(PCI_ADDR, a);
    return inl(PCI_DATA);
}

void pci_scan(void) {
    total = 0;
    for (uint8_t slot = 0; slot < 32 && total < MAX_PCI; slot++) {
        uint32_t id = pci_r32(0, slot, 0, 0x00);
        uint16_t v = (uint16_t)(id & 0xFFFFU);
        if (v == 0xFFFFU) continue;
        uint32_t cls = pci_r32(0, slot, 0, 0x08);
        list[total].bus = 0; list[total].slot = slot; list[total].func = 0;
        list[total].vendor_id = v;
        list[total].device_id = (uint16_t)((id >> 16) & 0xFFFFU);
        list[total].class_code = (uint8_t)((cls >> 24) & 0xFFU);
        list[total].subclass = (uint8_t)((cls >> 16) & 0xFFU);
        total++;
    }
}

int pci_count(void) { return total; }
const pci_dev_t* pci_get(int idx) { return (idx >= 0 && idx < total) ? &list[idx] : NULL; }

const char* pci_class_name(uint8_t cc, uint8_t sc) {
    if (cc == 0x06 && sc == 0x00) return "Host Bridge";
    if (cc == 0x06 && sc == 0x01) return "ISA Bridge";
    if (cc == 0x06) return "Bridge";
    if (cc == 0x03) return "Carte Graphique";
    if (cc == 0x02) return "Carte Reseau";
    if (cc == 0x01 && sc == 0x06) return "Disque AHCI/SATA";
    if (cc == 0x01 && sc == 0x01) return "Disque IDE/ATA";
    if (cc == 0x01) return "Stockage";
    if (cc == 0x0C && sc == 0x03) return "Controleur USB";
    if (cc == 0x04) return "Carte Son";
    return "Periph. PCI";
}
