#ifndef GESCOM_H
#define GESCOM_H

#define NBMAXC    10   /* max number of internal commands */
#define BICEPS_VER "2.0"

typedef struct {
    char *nom;
    int (*fonction)(int, char **);
} CommandInt;

extern char *Mots[];
extern int   NMots;

/* Core shell helpers */
int  analyseCom(char *b);
void ajouteCom(char *nom, int (*f)(int, char **));
void listeComInt(void);
int  execComInt(int n, char **p);
int  execComExt(char **p);

/* Built-in commands */
int ChangeDir(int n, char **p);
int PrintDir(int n, char **p);
int Version(int n, char **p);

#endif /* GESCOM_H */