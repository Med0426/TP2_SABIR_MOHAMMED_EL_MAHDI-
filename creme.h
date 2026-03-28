#ifndef CREME_H
#define CREME_H

#include <netinet/in.h>

/* ------------------------------------------------------------------ */
/* BEUIP network constants                                              */
/* ------------------------------------------------------------------ */

#define PORT_BEUIP  9998
#define MAX_PEERS   255
#define BCAST_ADDR  "192.168.88.255"

/* ------------------------------------------------------------------ */
/* BEUIP message format (TP2 spec):                                     */
/*   byte  0     : code character ('0'–'9')                            */
/*   bytes 1–5   : magic string "BEUIP" (no null terminator)           */
/*   bytes 6–end : payload  (pseudo and/or message text)               */
/* ------------------------------------------------------------------ */

#define BEUIP_MAGIC     "BEUIP"
#define BEUIP_MAGIC_LEN 5
#define PAYLOAD_MAX     512

typedef struct {
    char code;
    char header[BEUIP_MAGIC_LEN];  /* "BEUIP" — checked with strncmp  */
    char payload[PAYLOAD_MAX];
} msg_beuip;

/* ------------------------------------------------------------------ */
/* Peer entry: one row in the peer table                               */
/* ------------------------------------------------------------------ */

typedef struct {
    struct in_addr addr;
    char           pseudo[64];
} Peer;

/* ------------------------------------------------------------------ */
/* Public API                                                           */
/* ------------------------------------------------------------------ */

/*
 * init_broadcast_socket()
 *   Open and return a UDP socket with SO_BROADCAST enabled.
 *   Exits on error — never returns a negative fd.
 */
int  init_broadcast_socket(void);

/*
 * send_beuip_msg()
 *   Build and send one BEUIP datagram on sock to dest.
 *
 *   Code '4' (private message):
 *     pseudo = recipient pseudo
 *     extra  = message text
 *     Payload layout: "<pseudo>\0<message>"
 *
 *   All other codes:
 *     pseudo = sender pseudo (may be NULL → empty payload)
 *     extra  = ignored
 */
void send_beuip_msg(int sock, struct sockaddr_in *dest,
                    char code, const char *pseudo, const char *extra);

#endif /* CREME_H */
