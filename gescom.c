#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/wait.h>
#include "gescom.h"

char *Mots[100];
int   NMots = 0;

static CommandInt tabComInt[NBMAXC];
static int        nbComActual = 0;

/* ------------------------------------------------------------------ */
/* analyseCom: tokenise b (in-place) and fill global Mots/NMots.
 * The caller must pass a COPY of the original string because
 * strsep() modifies the buffer it walks.                              */
/* ------------------------------------------------------------------ */
int analyseCom(char *b)
{
    int i;
    for (i = 0; i < NMots; i++) {
        free(Mots[i]);
        Mots[i] = NULL;
    }
    NMots = 0;

    char *tok;
    while ((tok = strsep(&b, " \t\n")) != NULL) {
        if (*tok == '\0') continue;            /* skip runs of separators */
        Mots[NMots] = strdup(tok);
        if (!Mots[NMots]) { perror("strdup"); exit(EXIT_FAILURE); }
        NMots++;
    }
    Mots[NMots] = NULL;                        /* execvp needs NULL sentinel */
    return NMots;
}

/* ------------------------------------------------------------------ */
/* ajouteCom: register an internal command.
 * Exits with an error message if the table is full (TP requirement).  */
/* ------------------------------------------------------------------ */
void ajouteCom(char *nom, int (*f)(int, char **))
{
    if (nbComActual >= NBMAXC) {
        fprintf(stderr, "ajouteCom: table full (NBMAXC=%d), "
                        "increase NBMAXC\n", NBMAXC);
        exit(EXIT_FAILURE);
    }
    tabComInt[nbComActual].nom      = nom;
    tabComInt[nbComActual].fonction = f;
    nbComActual++;
}

/* ------------------------------------------------------------------ */
/* listeComInt: print all registered internal commands                  */
/* ------------------------------------------------------------------ */
void listeComInt(void)
{
    printf("Internal commands (%d):\n", nbComActual);
    for (int i = 0; i < nbComActual; i++)
        printf("  %s\n", tabComInt[i].nom);
}

/* ------------------------------------------------------------------ */
/* execComInt: run an internal command if its name matches p[0].
 * Returns 1 if handled, 0 if not found.                               */
/* ------------------------------------------------------------------ */
int execComInt(int n, char **p)
{
    for (int i = 0; i < nbComActual; i++) {
        if (strcmp(p[0], tabComInt[i].nom) == 0) {
            tabComInt[i].fonction(n, p);
            return 1;
        }
    }
    return 0;
}

/* ------------------------------------------------------------------ */
/* execComExt: fork + execvp for any external command                   */
/* ------------------------------------------------------------------ */
int execComExt(char **p)
{
    pid_t pid = fork();
    if (pid < 0) {
        perror("fork");
        return 0;
    }
    if (pid == 0) {
        execvp(p[0], p);
        fprintf(stderr, "biceps: command not found: %s\n", p[0]);
        exit(EXIT_FAILURE);
    }
    waitpid(pid, NULL, 0);
    return 1;
}

/* ------------------------------------------------------------------ */
/* Standard built-ins                                                   */
/* ------------------------------------------------------------------ */

int ChangeDir(int n, char **p)
{
    if (n < 2) { fprintf(stderr, "cd: missing argument\n"); return 1; }
    if (chdir(p[1]) < 0) perror("cd");
    return 1;
}

int PrintDir(int n, char **p)
{
    (void)n; (void)p;
    char cwd[1024];
    if (getcwd(cwd, sizeof(cwd))) printf("%s\n", cwd);
    else perror("pwd");
    return 1;
}

int Version(int n, char **p)
{
    (void)n; (void)p;
    printf("biceps version %s\n", BICEPS_VER);
    return 1;
}