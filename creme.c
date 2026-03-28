#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <arpa/inet.h>
#include "creme.h"

/* ------------------------------------------------------------------ */
/* init_broadcast_socket                                                */
/* Open a UDP socket and enable the SO_BROADCAST option on it.        */
/* ------------------------------------------------------------------ */
int init_broadcast_socket(void)
{
    int sock = socket(AF_INET, SOCK_DGRAM, 0);
    if (sock < 0) {
        perror("socket");
        exit(EXIT_FAILURE);
    }
    int on = 1;
    if (setsockopt(sock, SOL_SOCKET, SO_BROADCAST, &on, sizeof(on)) < 0) {
        perror("setsockopt SO_BROADCAST");
        exit(EXIT_FAILURE);
    }
    return sock;
}

/* ------------------------------------------------------------------ */
/* build_payload_code4                                                  */
/* Fill msg payload for a private message (code '4').                  */
/* Layout: <dest_pseudo>\0<message_text>                               */
/* ------------------------------------------------------------------ */
static void build_payload_code4(msg_beuip *msg,
                                 const char *pseudo, const char *extra)
{
    size_t plen = strlen(pseudo);
    if (plen > 63)
        plen = 63;
    strncpy(msg->payload, pseudo, plen);
    msg->payload[plen] = '\0';
    strncpy(msg->payload + plen + 1, extra,
            (size_t)(PAYLOAD_MAX - 1) - plen - 1);
}

/* ------------------------------------------------------------------ */
/* send_beuip_msg                                                       */
/* Build a BEUIP datagram and send it to dest.                         */
/* ------------------------------------------------------------------ */
void send_beuip_msg(int sock, struct sockaddr_in *dest,
                    char code, const char *pseudo, const char *extra)
{
    msg_beuip msg;
    memset(&msg, 0, sizeof(msg));
    msg.code = code;
    memcpy(msg.header, BEUIP_MAGIC, BEUIP_MAGIC_LEN);

    if (code == '4' && pseudo != NULL && extra != NULL)
        build_payload_code4(&msg, pseudo, extra);
    else if (pseudo != NULL)
        strncpy(msg.payload, pseudo, PAYLOAD_MAX - 1);

    sendto(sock, &msg, sizeof(msg), 0,
           (struct sockaddr *)dest, sizeof(*dest));
}
