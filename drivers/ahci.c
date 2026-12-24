/* drivers/ahci.c — Pilote Disque SATA AHCI 1.3 (DMA + LBA48) */
#include "types.h"

#define HBA_PORT_IPM_ACTIVE  1
#define HBA_PORT_DET_PRESENT 3
#define SATA_SIG_ATA         0x00000101U
#define HBA_PxCMD_ST         0x0001U
#define HBA_PxCMD_FRE        0x0010U
#define HBA_PxCMD_FR         0x4000U
#define HBA_PxCMD_CR         0x8000U
#define ATA_CMD_READ_DMA_EX  0x25U
#define ATA_CMD_WRITE_DMA_EX 0x35U
#define FIS_TYPE_REG_H2D     0x27U

typedef volatile struct {
    uint32_t clb, clbu, fb, fbu, is, ie, cmd, rsv0;
    uint32_t tfd, sig, ssts, sctl, serr, sact, ci, sntf, fbs;
    uint32_t rsv1[11], vendor[4];
} hba_port_t;

typedef volatile struct {
    uint32_t cap, ghc, is, pi, vs, ccc_ctl, ccc_pts, em_loc, em_ctl, cap2, bohc;
    uint8_t  rsv[0xA0 - 0x2C];
    uint8_t  vendor[0x100 - 0xA0];
    hba_port_t ports[32];
} hba_mem_t;

typedef struct {
    uint8_t  cfl:5, a:1, w:1, p:1;
    uint8_t  r:1, b:1, c:1, rsv0:1, pmp:4;
    uint16_t prdtl;
    volatile uint32_t prdbc;
    uint32_t ctba, ctbau;
    uint32_t rsv1[4];
} __attribute__((packed)) hba_cmd_header_t;

typedef struct {
    uint32_t dba, dbau, rsv0;
    uint32_t dbc:22, rsv1:9, i:1;
} __attribute__((packed)) hba_prdt_entry_t;

typedef struct {
    uint8_t  cfis[64];
    uint8_t  acmd[16];
    uint8_t  rsv[48];
    hba_prdt_entry_t prdt_entry[1];
} __attribute__((packed)) hba_cmd_tbl_t;

typedef struct {
    uint8_t  fis_type;
    uint8_t  pmport:4, rsv0:3, c:1;
    uint8_t  command, featurel;
    uint8_t  lba0, lba1, lba2, device;
    uint8_t  lba3, lba4, lba5, featureh;
    uint8_t  countl, counth, icc, control;
    uint8_t  rsv1[4];
} __attribute__((packed)) fis_reg_h2d_t;

/* Buffers DMA alignes statiquement (identite physique = virtuelle sous 32 Mo) */
static uint8_t ahci_clb_mem[1024] __attribute__((aligned(1024)));
static uint8_t ahci_fb_mem[256]   __attribute__((aligned(256)));
static uint8_t ahci_ctba_mem[256] __attribute__((aligned(128)));
static uint8_t ahci_dma_buf[512]  __attribute__((aligned(16)));

static hba_mem_t*  abar = NULL;
static hba_port_t* active_port = NULL;
static int         ahci_ready = 0;

static void port_stop_cmd(hba_port_t* port) {
    port->cmd &= ~HBA_PxCMD_ST;
    port->cmd &= ~HBA_PxCMD_FRE;
    for (int i = 0; i < 500000; i++) {
        if (!(port->cmd & HBA_PxCMD_FR) && !(port->cmd & HBA_PxCMD_CR)) break;
    }
}

static void port_start_cmd(hba_port_t* port) {
    for (int i = 0; i < 500000; i++) {
        if (!(port->cmd & HBA_PxCMD_CR)) break;
    }
    port->cmd |= HBA_PxCMD_FRE;
    port->cmd |= HBA_PxCMD_ST;
}

static void port_rebase(hba_port_t* port) {
    port_stop_cmd(port);
    kmemset(ahci_clb_mem, 0, sizeof(ahci_clb_mem));
    kmemset(ahci_fb_mem, 0, sizeof(ahci_fb_mem));
    kmemset(ahci_ctba_mem, 0, sizeof(ahci_ctba_mem));

    port->clb  = (uint32_t)ahci_clb_mem;
    port->clbu = 0;
    port->fb   = (uint32_t)ahci_fb_mem;
    port->fbu  = 0;

    hba_cmd_header_t* cmdheader = (hba_cmd_header_t*)ahci_clb_mem;
    cmdheader[0].prdtl = 1;
    cmdheader[0].ctba  = (uint32_t)ahci_ctba_mem;
    cmdheader[0].ctbau = 0;

    port->serr = 0xFFFFFFFFU;
    port->is   = 0xFFFFFFFFU;
    port_start_cmd(port);
}

int ahci_init(void) {
    ahci_ready = 0;
    active_port = NULL;

    const pci_dev_t* dev = pci_find_device(0x01, 0x06);
    if (!dev) return -1;

    uint32_t bar5 = dev->bar[5] & 0xFFFFFFF0U;
    if (bar5 == 0) return -2;

    pci_enable_bus_master(dev);
    paging_map_mmio(bar5);

    abar = (hba_mem_t*)bar5;
    abar->ghc |= (1U << 31); /* Active le mode AHCI (AE) */

    uint32_t pi = abar->pi;
    for (int i = 0; i < 32; i++) {
        if (pi & (1U << i)) {
            uint32_t ssts = abar->ports[i].ssts;
            uint8_t ipm = (uint8_t)((ssts >> 8) & 0x0FU);
            uint8_t det = (uint8_t)(ssts & 0x0FU);
            if (det == HBA_PORT_DET_PRESENT && ipm == HBA_PORT_IPM_ACTIVE) {
                if (abar->ports[i].sig == SATA_SIG_ATA) {
                    active_port = &abar->ports[i];
                    port_rebase(active_port);
                    ahci_ready = 1;
                    return 0;
                }
            }
        }
    }
    return -3;
}

int ahci_is_ready(void) { return ahci_ready; }

static int ahci_rw_sector(uint32_t lba, uint8_t* buf, int write) {
    if (!ahci_ready || !active_port || !buf) return -1;

    active_port->is = 0xFFFFFFFFU;
    if (write) kmemcpy(ahci_dma_buf, buf, 512);

    hba_cmd_header_t* cmdheader = (hba_cmd_header_t*)ahci_clb_mem;
    cmdheader[0].cfl   = sizeof(fis_reg_h2d_t) / sizeof(uint32_t);
    cmdheader[0].w     = write ? 1 : 0;
    cmdheader[0].prdtl = 1;
    cmdheader[0].prdbc = 0;

    hba_cmd_tbl_t* cmdtbl = (hba_cmd_tbl_t*)ahci_ctba_mem;
    kmemset(cmdtbl, 0, sizeof(hba_cmd_tbl_t));
    cmdtbl->prdt_entry[0].dba  = (uint32_t)ahci_dma_buf;
    cmdtbl->prdt_entry[0].dbau = 0;
    cmdtbl->prdt_entry[0].dbc  = 511; /* 512 octets - 1 */
    cmdtbl->prdt_entry[0].i    = 1;

    fis_reg_h2d_t* cmdfis = (fis_reg_h2d_t*)(&cmdtbl->cfis);
    cmdfis->fis_type = FIS_TYPE_REG_H2D;
    cmdfis->c        = 1;
    cmdfis->command  = write ? ATA_CMD_WRITE_DMA_EX : ATA_CMD_READ_DMA_EX;
    cmdfis->lba0     = (uint8_t)(lba & 0xFFU);
    cmdfis->lba1     = (uint8_t)((lba >> 8) & 0xFFU);
    cmdfis->lba2     = (uint8_t)((lba >> 16) & 0xFFU);
    cmdfis->device   = 1U << 6; /* Mode LBA */
    cmdfis->lba3     = (uint8_t)((lba >> 24) & 0xFFU);
    cmdfis->lba4     = 0;
    cmdfis->lba5     = 0;
    cmdfis->countl   = 1;
    cmdfis->counth   = 0;

    for (int spin = 0; spin < 1000000; spin++) {
        if (!(active_port->tfd & (0x80U | 0x08U))) break;
    }

    active_port->ci = 1U;
    while (1) {
        if ((active_port->ci & 1U) == 0) break;
        if (active_port->is & (1U << 30)) return -2; /* Erreur disque */
    }

    if (!write) kmemcpy(buf, ahci_dma_buf, 512);
    return 0;
}

int ahci_read_sector(uint32_t lba, uint8_t buf[512])  { return ahci_rw_sector(lba, buf, 0); }
int ahci_write_sector(uint32_t lba, const uint8_t buf[512]) { return ahci_rw_sector(lba, (uint8_t*)buf, 1); }
