#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <arpa/inet.h>
#include <readline/readline.h>
#include <readline/history.h>
#include "gescom.h"
#include "creme.h"

#define HISTORY_FILE ".biceps_history"

extern char *Mots[];
extern int   NMots;

/* PID of the background servbeuip child process (0 = not running). */
static pid_t server_pid = 0;

/* Async-signal-safe flag set by the SIGINT handler.               */
static volatile sig_atomic_t got_sigint = 0;

/* ================================================================== */
/* Signal handling                                                      */
/* ================================================================== */

/* handle_sigint: only set a flag — no stdio inside a signal handler. */
static void handle_sigint(int sig)
{
    (void)sig;
    got_sigint = 1;
}

/* print_sigint_notice: called from the main loop when the flag is set. */
static void print_sigint_notice(void)
{
    got_sigint = 0;
    printf("\nType 'exit' to quit.\n");
    rl_on_new_line();
    rl_replace_line("", 0);
    rl_redisplay();
}

/* ================================================================== */
/* Built-in: exit                                                       */
/* ================================================================== */

/* Sortie: stop the server (if any), save history and exit cleanly.   */
int Sortie(int n, char **p)
{
    (void)n; (void)p;
    if (server_pid > 0) {
        kill(server_pid, SIGTERM);
        server_pid = 0;
    }
    write_history(HISTORY_FILE);
    printf("Goodbye!\n");
    exit(0);
}

/* ================================================================== */
/* Built-in: beuip                                                      */
/* ================================================================== */

/* beuip_start: fork + exec servbeuip with the given pseudo.          */
static int beuip_start(const char *pseudo)
{
    if (server_pid > 0) {
        printf("Server already running (PID %d)\n", server_pid);
        return 1;
    }
    server_pid = fork();
    if (server_pid < 0) { perror("fork"); return 1; }
    if (server_pid == 0) {
        execl("./servbeuip", "servbeuip", pseudo, NULL);
        perror("execl ./servbeuip");
        exit(EXIT_FAILURE);
    }
    printf("BEUIP server started (PID %d, pseudo: %s)\n",
           server_pid, pseudo);
    return 1;
}

/* beuip_stop: send SIGTERM to servbeuip and wait for it.             */
static int beuip_stop(void)
{
    if (server_pid <= 0) { printf("No server running.\n"); return 1; }
    kill(server_pid, SIGTERM);
    waitpid(server_pid, NULL, 0);
    server_pid = 0;
    printf("BEUIP server stopped.\n");
    return 1;
}

/* StartStopBeuip: dispatch "beuip start <pseudo>" / "beuip stop".    */
int StartStopBeuip(int n, char **p)
{
    if (n < 2) {
        printf("Usage: beuip start <pseudo>\n"
               "       beuip stop\n");
        return 1;
    }
    if (strcmp(p[1], "start") == 0) {
        if (n < 3) { printf("beuip start: missing pseudo\n"); return 1; }
        return beuip_start(p[2]);
    }
    if (strcmp(p[1], "stop") == 0)
        return beuip_stop();
    printf("beuip: unknown sub-command '%s'\n", p[1]);
    return 1;
}

/* ================================================================== */
/* Built-in: mess                                                       */
/* ================================================================== */

/* open_local_socket: open a UDP socket aimed at 127.0.0.1:PORT_BEUIP. */
static int open_local_socket(struct sockaddr_in *srv)
{
    int sock = socket(AF_INET, SOCK_DGRAM, 0);
    if (sock < 0) { perror("socket"); return -1; }
    srv->sin_family      = AF_INET;
    srv->sin_port        = htons(PORT_BEUIP);
    srv->sin_addr.s_addr = inet_addr("127.0.0.1");
    return sock;
}

/* join_words: concatenate p[from..n-1] into buf with spaces.         */
static void join_words(char *buf, size_t bufsz, int from, int n, char **p)
{
    int i;
    buf[0] = '\0';
    for (i = from; i < n; i++) {
        if (i > from) strncat(buf, " ", bufsz - strlen(buf) - 1);
        strncat(buf, p[i], bufsz - strlen(buf) - 1);
    }
}

/* mess_list: ask the server to print the peer list.                   */
static void mess_list(int sock, struct sockaddr_in *srv)
{
    send_beuip_msg(sock, srv, '3', NULL, NULL);
}

/* mess_private: send a private message to a specific pseudo.         */
static void mess_private(int sock, struct sockaddr_in *srv,
                          int n, char **p)
{
    char message[PAYLOAD_MAX];
    join_words(message, sizeof(message), 2, n, p);
    send_beuip_msg(sock, srv, '4', p[1], message);
}

/* mess_all: broadcast a message to every peer.                        */
static void mess_all(int sock, struct sockaddr_in *srv, int n, char **p)
{
    char message[PAYLOAD_MAX];
    join_words(message, sizeof(message), 2, n, p);
    send_beuip_msg(sock, srv, '5', message, NULL);
}

/* mess_usage: print mess command usage.                               */
static void mess_usage(void)
{
    printf("Usage: mess                  — list peers\n"
           "       mess <pseudo> <msg>   — private message\n"
           "       mess all <msg>        — broadcast\n");
}

/* mess_dispatch: route the mess sub-command to the right handler.    */
static void mess_dispatch(int sock, struct sockaddr_in *srv, int n, char **p)
{
    if (n < 2 || strcmp(p[1], "list") == 0)
        mess_list(sock, srv);
    else if (n >= 3 && strcmp(p[1], "all") == 0)
        mess_all(sock, srv, n, p);
    else if (n >= 3)
        mess_private(sock, srv, n, p);
    else
        mess_usage();
}

/* MessCmd: dispatch mess [list | <pseudo> <msg> | all <msg>].        */
int MessCmd(int n, char **p)
{
    struct sockaddr_in srv;
    int                sock;

    if (server_pid <= 0) {
        printf("mess: no server running. Use 'beuip start <pseudo>'.\n");
        return 1;
    }
    sock = open_local_socket(&srv);
    if (sock < 0) return 1;
    mess_dispatch(sock, &srv, n, p);
    close(sock);
    return 1;
}

/* ================================================================== */
/* Command registration                                                 */
/* ================================================================== */

/* majComInt: register all internal commands.                          */
static void majComInt(void)
{
    ajouteCom("exit",  Sortie);
    ajouteCom("cd",    ChangeDir);
    ajouteCom("pwd",   PrintDir);
    ajouteCom("vers",  Version);
    ajouteCom("beuip", StartStopBeuip);
    ajouteCom("mess",  MessCmd);
}

/* ================================================================== */
/* Main loop helpers                                                    */
/* ================================================================== */

/* build_prompt: write "user@host$ " into buf.                        */
static void build_prompt(char *buf, size_t bufsz)
{
    char hostname[256];
    gethostname(hostname, sizeof(hostname));
    snprintf(buf, bufsz, "%s@%s$ ",
             getenv("USER") ? getenv("USER") : "user", hostname);
}

/* exec_line: split on ';' and run each segment sequentially.         */
static void exec_line(char *line)
{
    char *seg;
    char *rest = line;
    while ((seg = strsep(&rest, ";")) != NULL) {
        char *copy = strdup(seg);
        if (copy == NULL) continue;
        if (analyseCom(copy) > 0) {
            if (!execComInt(NMots, Mots))
                execComExt(Mots);
        }
        free(copy);
    }
}

/* shell_init: wire signals, register commands, restore history.       */
static void shell_init(void)
{
    signal(SIGINT, handle_sigint);
    majComInt();
#ifdef TRACE
    listeComInt();
#endif
    read_history(HISTORY_FILE);
}

/* shell_step: handle one readline iteration; returns 0 on EOF.       */
static void shell_step(const char *prompt)
{
    char *line = readline(prompt);
    if (line == NULL)
        Sortie(0, NULL);
    if (*line) {
        add_history(line);
        exec_line(line);
    }
    free(line);
}

/* ================================================================== */
/* main                                                                 */
/* ================================================================== */

int main(void)
{
    char prompt[512];
    shell_init();
    while (1) {
        if (got_sigint)
            print_sigint_notice();
        build_prompt(prompt, sizeof(prompt));
        shell_step(prompt);
    }
    return 0;
}
