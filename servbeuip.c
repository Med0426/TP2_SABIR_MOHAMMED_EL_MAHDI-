#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
#include <arpa/inet.h>
#include <ifaddrs.h>
#include "creme.h"

/* ------------------------------------------------------------------ */
/* Global state                                                         */
/* ------------------------------------------------------------------ */

static Peer           g_table[MAX_PEERS];
static int            g_nb_peers = 0;
static int            g_sock     = -1;
static char           g_pseudo[64];
static struct in_addr g_myip;      /* own non-loopback LAN address     */

/* ================================================================== */
/* Peer-table helpers                                                   */
/* ================================================================== */

/* add_peer: insert (addr, pseudo) if not already present. */
static void add_peer(struct in_addr addr, const char *pseudo)
{
    int i;
    for (i = 0; i < g_nb_peers; i++)
        if (g_table[i].addr.s_addr == addr.s_addr)
            return;
    if (g_nb_peers >= MAX_PEERS)
        return;
    g_table[g_nb_peers].addr = addr;
    strncpy(g_table[g_nb_peers].pseudo, pseudo, 63);
    g_table[g_nb_peers].pseudo[63] = '\0';
    g_nb_peers++;
}

/* remove_peer: delete the entry matching addr (swap with last). */
static void remove_peer(struct in_addr addr)
{
    int i;
    for (i = 0; i < g_nb_peers; i++) {
        if (g_table[i].addr.s_addr == addr.s_addr) {
            g_table[i] = g_table[--g_nb_peers];
            return;
        }
    }
}

/* find_pseudo: return the pseudo for addr, or NULL if not found. */
static const char *find_pseudo(struct in_addr addr)
{
    int i;
    for (i = 0; i < g_nb_peers; i++)
        if (g_table[i].addr.s_addr == addr.s_addr)
            return g_table[i].pseudo;
    return NULL;
}

/* find_addr: return the address for pseudo, or NULL if not found. */
static struct in_addr *find_addr(const char *pseudo)
{
    int i;
    for (i = 0; i < g_nb_peers; i++)
        if (strcmp(g_table[i].pseudo, pseudo) == 0)
            return &g_table[i].addr;
    return NULL;
}

/* ================================================================== */
/* Network helpers                                                      */
/* ================================================================== */

/* make_dest: fill a sockaddr_in targeting ip:PORT_BEUIP. */
static struct sockaddr_in make_dest(const char *ip)
{
    struct sockaddr_in dest;
    dest.sin_family      = AF_INET;
    dest.sin_port        = htons(PORT_BEUIP);
    dest.sin_addr.s_addr = inet_addr(ip);
    return dest;
}

/* send_to_ip: send a BEUIP datagram to a specific IP string. */
static void send_to_ip(const char *ip, char code,
                        const char *pseudo, const char *extra)
{
    struct sockaddr_in dest = make_dest(ip);
    send_beuip_msg(g_sock, &dest, code, pseudo, extra);
}

/* broadcast_announce: LAN broadcast + loopback copy for local tests. */
static void broadcast_announce(char code, const char *pseudo)
{
    send_to_ip(BCAST_ADDR,  code, pseudo, NULL);
    send_to_ip("127.0.0.1", code, pseudo, NULL);
}

/* first_lan_ip: scan ifaddrs list for the first non-loopback IPv4.   */
static struct in_addr first_lan_ip(struct ifaddrs *ifa_list)
{
    struct ifaddrs     *ifa;
    struct in_addr      loopback;
    struct in_addr      result;
    loopback.s_addr = inet_addr("127.0.0.1");
    result          = loopback;           /* fallback: return loopback  */
    for (ifa = ifa_list; ifa != NULL; ifa = ifa->ifa_next) {
        struct sockaddr_in *s;
        if (ifa->ifa_addr == NULL) continue;
        if (ifa->ifa_addr->sa_family != AF_INET) continue;
        s = (struct sockaddr_in *)ifa->ifa_addr;
        if (s->sin_addr.s_addr == loopback.s_addr) continue;
        result = s->sin_addr;
        break;
    }
    return result;
}

/* get_my_ip: populate g_myip with our LAN address.                   */
static void get_my_ip(void)
{
    struct ifaddrs *ifa_list;
    g_myip.s_addr = inet_addr("127.0.0.1");
    if (getifaddrs(&ifa_list) < 0) return;
    g_myip = first_lan_ip(ifa_list);
    freeifaddrs(ifa_list);
}

/* is_local: true if the packet comes from loopback or our own LAN IP. */
static int is_local(struct in_addr addr)
{
    return (addr.s_addr == inet_addr("127.0.0.1") ||
            addr.s_addr == g_myip.s_addr);
}

/* ================================================================== */
/* BEUIP protocol — one handler per code                               */
/* ================================================================== */

/* handle_code1: peer broadcast — register them and send AR. */
static void handle_code1(struct sockaddr_in *cli, const char *payload)
{
    if (strcmp(payload, g_pseudo) == 0)
        return;
    add_peer(cli->sin_addr, payload);
    cli->sin_port = htons(PORT_BEUIP);
    send_beuip_msg(g_sock, cli, '2', g_pseudo, NULL);
#ifdef TRACE
    printf("[TRACE] '1' from %s (%s), AR sent\n",
           payload, inet_ntoa(cli->sin_addr));
#endif
}

/* handle_code2: AR — register the peer's pseudo and address. */
static void handle_code2(struct sockaddr_in *cli, const char *payload)
{
    if (strcmp(payload, g_pseudo) == 0)
        return;
    add_peer(cli->sin_addr, payload);
#ifdef TRACE
    printf("[TRACE] '2' AR from %s (%s)\n",
           payload, inet_ntoa(cli->sin_addr));
#endif
}

/* handle_code3: list all known peers (localhost only). */
static void handle_code3(struct in_addr src)
{
    int i;
    if (!is_local(src))
        return;
    printf("\n--- Peers on the network (%d) ---\n", g_nb_peers);
    for (i = 0; i < g_nb_peers; i++)
        printf("  %-20s  [%s]\n",
               g_table[i].pseudo, inet_ntoa(g_table[i].addr));
    printf("---------------------------------\n");
}

/* handle_code4: send private message to a peer (localhost only). */
static void handle_code4(struct in_addr src, const char *payload)
{
    const char         *dest_pseudo;
    const char         *msg_text;
    struct in_addr     *dest_ip;
    struct sockaddr_in  dest_addr;

    if (!is_local(src))
        return;
    dest_pseudo = payload;
    msg_text    = payload + strlen(dest_pseudo) + 1;
    dest_ip     = find_addr(dest_pseudo);
    if (dest_ip == NULL) {
        printf("Unknown pseudo: %s\n", dest_pseudo);
        return;
    }
    dest_addr = make_dest(inet_ntoa(*dest_ip));
    send_beuip_msg(g_sock, &dest_addr, '9', msg_text, NULL);
}

/* handle_code5: forward message to all peers (localhost only). */
static void handle_code5(struct in_addr src, const char *payload)
{
    int                i;
    struct sockaddr_in dest_addr;

    if (!is_local(src))
        return;
    for (i = 0; i < g_nb_peers; i++) {
        dest_addr = make_dest(inet_ntoa(g_table[i].addr));
        send_beuip_msg(g_sock, &dest_addr, '9', payload, NULL);
    }
}

/* handle_code9: display an incoming message. */
static void handle_code9(struct in_addr src, const char *payload)
{
    const char *sender = find_pseudo(src);
    if (sender != NULL)
        printf("\nMessage from %s: %s\n", sender, payload);
    else
        printf("\nMessage from unknown (%s): %s\n",
               inet_ntoa(src), payload);
}

/* handle_code0: peer leaving — remove from table. */
static void handle_code0(struct in_addr src)
{
    remove_peer(src);
#ifdef TRACE
    printf("[TRACE] '0' (leaving) from %s\n", inet_ntoa(src));
#endif
}

/* ================================================================== */
/* Signal handler & receive loop                                        */
/* ================================================================== */

/* handle_stop: broadcast departure and exit cleanly. */
static void handle_stop(int sig)
{
    (void)sig;
    broadcast_announce('0', g_pseudo);
#ifdef TRACE
    printf("[TRACE] Broadcast '0' sent, server stopping.\n");
#endif
    close(g_sock);
    exit(0);
}

/* dispatch_message: route one received datagram to the right handler. */
static void dispatch_message(msg_beuip *msg, struct sockaddr_in *cli)
{
    if (strncmp(msg->header, BEUIP_MAGIC, BEUIP_MAGIC_LEN) != 0)
        return;
#ifdef TRACE
    printf("[TRACE] code='%c' from=%s\n",
           msg->code, inet_ntoa(cli->sin_addr));
#endif
    switch (msg->code) {
    case '1': handle_code1(cli, msg->payload);             break;
    case '2': handle_code2(cli, msg->payload);             break;
    case '3': handle_code3(cli->sin_addr);                 break;
    case '4': handle_code4(cli->sin_addr, msg->payload);   break;
    case '5': handle_code5(cli->sin_addr, msg->payload);   break;
    case '9': handle_code9(cli->sin_addr, msg->payload);   break;
    case '0': handle_code0(cli->sin_addr);                 break;
    default:  break;
    }
}

/* receive_loop: block-receive datagrams and dispatch them forever. */
static void receive_loop(void)
{
    while (1) {
        msg_beuip          msg;
        struct sockaddr_in cli;
        socklen_t          cli_len = sizeof(cli);
        ssize_t            n;

        n = recvfrom(g_sock, &msg, sizeof(msg), 0,
                     (struct sockaddr *)&cli, &cli_len);
        if (n < 0)
            continue;
        dispatch_message(&msg, &cli);
    }
}

/* ================================================================== */
/* Initialisation helpers                                               */
/* ================================================================== */

/* setup_socket: create socket, set options, bind to PORT_BEUIP. */
static void setup_socket(void)
{
    struct sockaddr_in local;
    int                on = 1;

    g_sock = init_broadcast_socket();
    setsockopt(g_sock, SOL_SOCKET, SO_REUSEADDR, &on, sizeof(on));
    setsockopt(g_sock, SOL_SOCKET, SO_REUSEPORT, &on, sizeof(on));

    local.sin_family      = AF_INET;
    local.sin_port        = htons(PORT_BEUIP);
    local.sin_addr.s_addr = INADDR_ANY;

    if (bind(g_sock, (struct sockaddr *)&local, sizeof(local)) < 0) {
        perror("bind");
        exit(EXIT_FAILURE);
    }
}

/* ================================================================== */
/* main                                                                 */
/* ================================================================== */

/* init_server: validate args, set pseudo, wire signals, bind socket.  */
static void init_server(int argc, char **argv)
{
    if (argc != 2) {
        fprintf(stderr, "Usage: %s <pseudo>\n", argv[0]);
        exit(EXIT_FAILURE);
    }
    strncpy(g_pseudo, argv[1], 63);
    g_pseudo[63] = '\0';
    get_my_ip();
    signal(SIGINT,  handle_stop);
    signal(SIGTERM, handle_stop);
    setup_socket();
}

int main(int argc, char **argv)
{
    init_server(argc, argv);
    /* TP2 §2.2: broadcast our presence as soon as we are bound. */
    broadcast_announce('1', g_pseudo);
#ifdef TRACE
    printf("[TRACE] Server started: pseudo=%s\n", g_pseudo);
#endif
    receive_loop();
    return 0;   /* unreachable */
}
