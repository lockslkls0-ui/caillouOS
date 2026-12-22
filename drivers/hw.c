/* drivers/hw.c — Detection materielle reelle (CPUID + ATA + PCI + COM1) */
#include "types.h"

static hw_info_t g_hw;

static void cpuid_call(uint32_t leaf, uint32_t* a, uint32_t* b, uint32_t* c, uint32_t* d) {
    __asm__ volatile ("cpuid" : "=a"(*a), "=b"(*b), "=c"(*c), "=d"(*d) : "a"(leaf));
}

void hw_probe(void) {
    kmemset(&g_hw, 0, sizeof(g_hw));
    uint32_t a = 0, b = 0, c = 0, d = 0;

    /* Vendor string CPUID leaf 0 */
    cpuid_call(0, &a, &b, &c, &d);
    kmemcpy(g_hw.vendor + 0, &b, 4);
    kmemcpy(g_hw.vendor + 4, &d, 4);
    kmemcpy(g_hw.vendor + 8, &c, 4);
    g_hw.vendor[12] = '\0';

    /* Brand string CPUID 0x80000002..0x80000004 */
    cpuid_call(0x80000000U, &a, &b, &c, &d);
    if (a >= 0x80000004U) {
        uint32_t* out = (uint32_t*)g_hw.brand;
        for (uint32_t i = 0; i < 3; i++) {
            cpuid_call(0x80000002U + i, &out[i*4], &out[i*4+1], &out[i*4+2], &out[i*4+3]);
        }
        g_hw.brand[48] = '\0';
    } else {
        kstrncpy(g_hw.brand, "CPU x86 (brand non expose)", sizeof(g_hw.brand) - 1);
    }

    /* Sonde port serie COM1 et controleur ATA primaire (lecture seule) */
    g_hw.com1_present = (inb(0x3F8 + 5) != 0xFF) ? 1 : 0;
    g_hw.ata_primary_present = (inb(0x1F7) != 0xFF && inb(0x1F7) != 0x00) ? 1 : 0;

    /* Resume reel des classes PCI detectees */
    for (int i = 0; i < pci_count(); i++) {
        const pci_dev_t* p = pci_get(i);
        if (p->class_code == 0x03) g_hw.has_gpu_pci = 1;
        if (p->class_code == 0x02) g_hw.has_nic_pci = 1;
        if (p->class_code == 0x0C && p->subclass == 0x03) g_hw.has_usb_pci = 1;
        if (p->class_code == 0x04) g_hw.has_audio_pci = 1;
        if (p->class_code == 0x01) g_hw.has_storage_pci = 1;
    }
}

void hw_set_mouse_ok(int ok) { g_hw.ps2_mouse_ok = ok ? 1 : 0; }
const hw_info_t* hw_info(void) { return &g_hw; }
