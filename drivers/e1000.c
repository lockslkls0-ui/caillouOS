/* drivers/e1000.c — Pilote Carte Reseau Gigabit Intel 82540EM (e1000) */
#include "types.h"

#define E1000_REG_CTRL   0x0000U
#define E1000_REG_STATUS 0x0008U
#define E1000_REG_EERD   0x0014U
#define E1000_REG_RCTL   0x0100U
#define E1000_REG_TCTL   0x0400U
#define E1000_REG_RDBAL  0x2800U
#define E1000_REG_RDBAH  0x2804U
#define E1000_REG_RDLEN  0x2808U
#define E1000_REG_RDH    0x2810U
#define E1000_REG_RDT    0x2818U
#define E1000_REG_TDBAL  0x3800U
#define E1000_REG_TDBAH  0x3804U
#define E1000_REG_TDLEN  0x3808U
#define E1000_REG_TDH    0x3810U
#define E1000_REG_TDT    0x3818U

typedef struct {
    uint64_t addr;
    uint16_t length;
    uint16_t checksum;
    uint8_t  status;
    uint8_t  errors;
    uint16_t special;
} __attribute__((packed)) e1000_rx_desc_t;

typedef struct {
    uint64_t addr;
    uint16_t length;
    uint8_t  cso;
    uint8_t  cmd;
    uint8_t  status;
    uint8_t  css;
    uint16_t special;
} __attribute__((packed)) e1000_tx_desc_t;

static volatile uint8_t* e1000_mmio = NULL;
static int e1000_ok = 0;
static uint8_t mac_addr[6];

static e1000_rx_desc_t rx_descs[8] __attribute__((aligned(16)));
static e1000_tx_desc_t tx_descs[8] __attribute__((aligned(16)));
static uint8_t rx_bufs[8][2048] __attribute__((aligned(16)));
static uint8_t tx_bufs[8][2048] __attribute__((aligned(16)));
static uint16_t tx_cur = 0;

static void e1000_w32(uint32_t reg, uint32_t val) {
    *(volatile uint32_t*)(e1000_mmio + reg) = val;
}

static uint32_t e1000_r32(uint32_t reg) {
    return *(volatile uint32_t*)(e1000_mmio + reg);
}

static uint16_t e1000_read_eeprom(uint8_t addr) {
    e1000_w32(E1000_REG_EERD, 1U | ((uint32_t)addr << 8));
    uint32_t tmp = 0;
    for (int i = 0; i < 10000; i++) {
        tmp = e1000_r32(E1000_REG_EERD);
        if (tmp & (1U << 4)) break;
    }
    return (uint16_t)((tmp >> 16) & 0xFFFFU);
}

int e1000_init(void) {
    e1000_ok = 0;
    const pci_dev_t* dev = pci_find_device(0x02, 0x00);
    if (!dev) return -1;

    uint32_t bar0 = dev->bar[0] & 0xFFFFFFF0U;
    if (bar0 == 0) return -2;

    pci_enable_bus_master(dev);
    paging_map_mmio(bar0);
    e1000_mmio = (volatile uint8_t*)bar0;

    /* Reset controleur et lecture de l'adresse MAC materielle */
    e1000_w32(E1000_REG_CTRL, e1000_r32(E1000_REG_CTRL) | (1U << 26));
    for (int i = 0; i < 5000; i++) io_wait();

    uint16_t m0 = e1000_read_eeprom(0);
    uint16_t m1 = e1000_read_eeprom(1);
    uint16_t m2 = e1000_read_eeprom(2);
    mac_addr[0] = (uint8_t)(m0 & 0xFFU); mac_addr[1] = (uint8_t)(m0 >> 8);
    mac_addr[2] = (uint8_t)(m1 & 0xFFU); mac_addr[3] = (uint8_t)(m1 >> 8);
    mac_addr[4] = (uint8_t)(m2 & 0xFFU); mac_addr[5] = (uint8_t)(m2 >> 8);

    /* Initialiser anneaux RX et TX */
    for (int i = 0; i < 8; i++) {
        rx_descs[i].addr = (uint32_t)rx_bufs[i];
        rx_descs[i].status = 0;
        tx_descs[i].addr = (uint32_t)tx_bufs[i];
        tx_descs[i].status = 1;
    }

    e1000_w32(E1000_REG_RDBAL, (uint32_t)rx_descs);
    e1000_w32(E1000_REG_RDBAH, 0);
    e1000_w32(E1000_REG_RDLEN, sizeof(rx_descs));
    e1000_w32(E1000_REG_RDH, 0);
    e1000_w32(E1000_REG_RDT, 7);
    e1000_w32(E1000_REG_RCTL, (1U << 1) | (1U << 4) | (1U << 15));

    e1000_w32(E1000_REG_TDBAL, (uint32_t)tx_descs);
    e1000_w32(E1000_REG_TDBAH, 0);
    e1000_w32(E1000_REG_TDLEN, sizeof(tx_descs));
    e1000_w32(E1000_REG_TDH, 0);
    e1000_w32(E1000_REG_TDT, 0);
    e1000_w32(E1000_REG_TCTL, (1U << 1) | (1U << 3));

    e1000_w32(E1000_REG_CTRL, e1000_r32(E1000_REG_CTRL) | (1U << 6)); /* Link Up */
    e1000_ok = 1;
    return 0;
}

int e1000_is_ready(void) { return e1000_ok; }
const uint8_t* e1000_mac(void) { return mac_addr; }

int e1000_send_packet(const void* data, uint16_t len) {
    if (!e1000_ok || !data || len > 1518) return -1;
    kmemcpy(tx_bufs[tx_cur], data, len);
    tx_descs[tx_cur].length = len;
    tx_descs[tx_cur].cmd = (1U << 0) | (1U << 1) | (1U << 3); /* EOP | IFCS | RS */
    tx_descs[tx_cur].status = 0;
    tx_cur = (uint16_t)((tx_cur + 1U) % 8U);
    e1000_w32(E1000_REG_TDT, tx_cur);
    return 0;
}

static uint16_t rx_cur = 0;

int e1000_poll_rx(void* out_buf, uint16_t max_len) {
    if (!e1000_ok || !out_buf) return 0;
    if (!(rx_descs[rx_cur].status & 0x01U)) return 0;
    uint16_t len = rx_descs[rx_cur].length;
    if (len > max_len) len = max_len;
    kmemcpy(out_buf, rx_bufs[rx_cur], len);
    rx_descs[rx_cur].status = 0;
    uint16_t old = rx_cur;
    rx_cur = (uint16_t)((rx_cur + 1U) % 8U);
    e1000_w32(E1000_REG_RDT, old);
    return (int)len;
}
