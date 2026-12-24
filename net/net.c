/* net/net.c — Pile Reseau CaillouOS (Ethernet + ARP + IPv4 + ICMP Ping) */
#include "types.h"

extern int e1000_poll_rx(void* out_buf, uint16_t max_len);

static uint16_t net_htons(uint16_t v) { return (uint16_t)((v << 8) | (v >> 8)); }

static uint16_t net_checksum(const void* data, size_t len) {
    const uint16_t* p = (const uint16_t*)data;
    uint32_t sum = 0;
    while (len > 1) { sum += *p++; len -= 2; }
    if (len == 1) sum += *(const uint8_t*)p;
    while (sum >> 16) sum = (sum & 0xFFFFU) + (sum >> 16);
    return (uint16_t)(~sum);
}

static uint32_t parse_ipv4(const char* s) {
    uint32_t parts[4] = {0, 0, 0, 0};
    int idx = 0;
    for (int i = 0; s[i] && idx < 4; i++) {
        if (s[i] == '.') idx++;
        else if (s[i] >= '0' && s[i] <= '9') parts[idx] = parts[idx] * 10U + (uint32_t)(s[i] - '0');
    }
    return (parts[0] << 24) | (parts[1] << 16) | (parts[2] << 8) | parts[3];
}

int net_ping(const char* ip_str) {
    if (!e1000_is_ready()) {
        kputs("Erreur : aucune carte reseau active.\n");
        return -1;
    }

    uint32_t dst_ip = parse_ipv4(ip_str);
    uint32_t src_ip = (10U << 24) | (0U << 16) | (2U << 8) | 15U; /* 10.0.2.15 (QEMU NAT) */
    uint32_t gw_ip  = (10U << 24) | (0U << 16) | (2U << 8) | 2U;  /* 10.0.2.2 (Passerelle) */
    const uint8_t* mac = e1000_mac();

    kputs("PING "); kputs(ip_str); kputs(" depuis 10.0.2.15 (Intel e1000)...\n");

    /* 1. Resoudre MAC de la passerelle via requete ARP Broadcast */
    uint8_t arp_pkt[42];
    kmemset(arp_pkt, 0, sizeof(arp_pkt));
    for (int i = 0; i < 6; i++) arp_pkt[i] = 0xFFU;
    kmemcpy(arp_pkt + 6, mac, 6);
    arp_pkt[12] = 0x08; arp_pkt[13] = 0x06; /* EtherType ARP */
    arp_pkt[14] = 0x00; arp_pkt[15] = 0x01; /* Ethernet */
    arp_pkt[16] = 0x08; arp_pkt[17] = 0x00; /* IPv4 */
    arp_pkt[18] = 6; arp_pkt[19] = 4;
    arp_pkt[20] = 0x00; arp_pkt[21] = 0x01; /* ARP Request */
    kmemcpy(arp_pkt + 22, mac, 6);
    arp_pkt[28] = 10; arp_pkt[29] = 0; arp_pkt[30] = 2; arp_pkt[31] = 15;
    arp_pkt[38] = (uint8_t)(gw_ip >> 24); arp_pkt[39] = (uint8_t)(gw_ip >> 16);
    arp_pkt[40] = (uint8_t)(gw_ip >> 8);  arp_pkt[41] = (uint8_t)gw_ip;

    e1000_send_packet(arp_pkt, sizeof(arp_pkt));

    uint8_t gw_mac[6] = {0x52, 0x55, 0x0A, 0x00, 0x02, 0x02}; /* MAC QEMU SLIRP standard */
    uint8_t rx[1520];
    uint32_t t0 = pit_ticks();
    while ((pit_ticks() - t0) < 30U) {
        int rlen = e1000_poll_rx(rx, sizeof(rx));
        if (rlen >= 42 && rx[12] == 0x08 && rx[13] == 0x06 && rx[21] == 0x02) {
            kmemcpy(gw_mac, rx + 22, 6);
            break;
        }
    }

    /* 2. Construire et envoyer un paquet ICMP Echo Request (Ping) */
    uint8_t icmp_pkt[62];
    kmemset(icmp_pkt, 0, sizeof(icmp_pkt));
    kmemcpy(icmp_pkt, gw_mac, 6);
    kmemcpy(icmp_pkt + 6, mac, 6);
    icmp_pkt[12] = 0x08; icmp_pkt[13] = 0x00; /* IPv4 */

    /* En-tete IPv4 (20 octets) */
    uint8_t* ip = icmp_pkt + 14;
    ip[0] = 0x45; ip[2] = 0x00; ip[3] = 48;
    ip[6] = 0x40; ip[8] = 64; ip[9] = 1; /* Protocol ICMP = 1 */
    ip[12] = (uint8_t)(src_ip >> 24); ip[13] = (uint8_t)(src_ip >> 16);
    ip[14] = (uint8_t)(src_ip >> 8);  ip[15] = (uint8_t)src_ip;
    ip[16] = (uint8_t)(dst_ip >> 24); ip[17] = (uint8_t)(dst_ip >> 16);
    ip[18] = (uint8_t)(dst_ip >> 8);  ip[19] = (uint8_t)dst_ip;
    uint16_t ip_csum = net_checksum(ip, 20);
    ip[10] = (uint8_t)(ip_csum & 0xFFU); ip[11] = (uint8_t)(ip_csum >> 8);

    /* En-tete ICMP Echo Request (8 octets + 20 octets data) */
    uint8_t* ic = icmp_pkt + 34;
    ic[0] = 8; ic[1] = 0; /* Echo Request */
    ic[4] = 0xCA; ic[5] = 0x11; /* ID */
    ic[6] = 0x00; ic[7] = 0x01; /* Seq 1 */
    kmemcpy(ic + 8, "CaillouOS-Ping!", 15);
    uint16_t ic_csum = net_checksum(ic, 28);
    ic[2] = (uint8_t)(ic_csum & 0xFFU); ic[3] = (uint8_t)(ic_csum >> 8);

    uint32_t send_tick = pit_ticks();
    e1000_send_packet(icmp_pkt, sizeof(icmp_pkt));

    while ((pit_ticks() - send_tick) < 100U) {
        int rlen = e1000_poll_rx(rx, sizeof(rx));
        if (rlen >= 42 && rx[12] == 0x08 && rx[13] == 0x00 && rx[23] == 1 && rx[34] == 0) {
            uint32_t ms = (pit_ticks() - send_tick) * 10U;
            if (ms == 0) ms = 1;
            kputs("Reponse de "); kputs(ip_str);
            kputs(" : octets=32 temps="); kput_u32(ms); kputs("ms TTL=64\n");
            return 0;
        }
    }

    kputs("Delai d'attente depasse (note: QEMU NAT bloque parfois ICMP externe, teste ping 10.0.2.2).\n");
    return -2;
}
