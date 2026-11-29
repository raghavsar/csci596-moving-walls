/*----------------------------------------------------------------------
mwmd.h -- "Moving Walls" parallel molecular dynamics.

Lennard-Jones MD with spatial decomposition whose partition planes
("walls") are rigid but movable.  The MD core (atom_copy, atom_move,
compute_accel, velocity Verlet) is derived from pmd.c by Prof. Aiichiro
Nakano (CSCI 596, USC) via the author's asynchronous-message version
pmd_irecv.c (Assignment 4).  See docs/DESIGN.md for every change.

Geometry in one paragraph:
  The periodic box [0,Lbox[a]) is cut along each axis a by a sorted
  array of planes wall[a][0..vproc[a]], wall[a][0]=0, wall[a][P]=Lbox[a],
  held identically by every rank (tensor-product walls).  Rank vid owns
  [wall[a][vid[a]], wall[a][vid[a]+1]) on every axis.  The six face
  neighbors never change; only the widths do.  Positions are stored in
  each rank's local frame [0, al[a]) with al[a] = width[a][vid[a]].
----------------------------------------------------------------------*/
#ifndef MWMD_H
#define MWMD_H

#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include "mpi.h"

/* Constants----------------------------------------------------------*/
#define RCUT 2.5            /* Potential cut-off length */
#define MOVED_OUT -1.0e10   /* Marks a moved-out resident in atom_move */
#define EMPTY -1            /* End of a linked list */
#define D2P31M 2147483647.0 /* Lehmer RNG constants (from pmd.h) */
#define DMUL 16807.0
#define MAXPATH 512

enum { INIT_GLOBAL = 0, INIT_PMD = 1 };
enum { LB_OFF = 0, LB_COUNT = 1, LB_TIME = 2 };

/* Run-time parameters (see inputs/README.md for the input format)----*/
typedef struct {
  int vproc[3];          /* # of ranks along x|y|z */
  int ucells[3];         /* GLOBAL # of FCC unit cells along x|y|z */
  double density;        /* Number density of the lattice (slab) */
  double init_temp;      /* Initial temperature (reduced units) */
  double dt;             /* Time step */
  int steps;             /* # of time steps */
  int step_avg;          /* Reporting interval */
  double slab_frac;      /* Fraction f of the box along x holding atoms */
  int init_mode;         /* INIT_GLOBAL (decomposition-independent) or
                            INIT_PMD (bit-compatible with pmd_irecv) */
  unsigned long seed;    /* Velocity seed for INIT_GLOBAL */
  /* Fixed walls */
  double *walls_in[3];   /* Interior walls read from input (P-1 values) */
  int nwalls_in[3];
  double wall_jitter;    /* Random uneven walls: +-jitter*uniform width */
  unsigned long wall_seed;
  /* Load balancing */
  int lb_mode;           /* LB_OFF | LB_COUNT | LB_TIME */
  int lb_every;          /* Rebalance every K steps */
  int lb_axis[3];        /* Axes whose walls may move */
  int lb_bins;           /* # of histogram bins per axis */
  int lb_initial;        /* Count-balance once before step 1 */
  double lb_alpha;       /* Damping: fraction of the way to the target */
  double lb_smooth;      /* Time metric: weight of the previous cost estimate (0 = none) */
  double lb_min_width;   /* Minimum sub-domain width (>= RCUT) */
  /* Output */
  char csv[MAXPATH];       /* Global time series (rank 0) */
  char rank_csv[MAXPATH];  /* Per-rank load time series (rank 0) */
  char dump_prefix[MAXPATH];
  char profile_csv[MAXPATH]; /* x-density profile every step_avg steps */
  int profile_bins;
  int dump_every;
} Params;

/* Global variables (defined in mwmd.c)--------------------------------*/
extern Params prm;

/* Decomposition */
extern int vproc[3], nproc, sid, vid[3], nn[6];
extern double Lbox[3];        /* Global box */
extern double *wall[3];       /* wall[a][0..vproc[a]] */
extern double *width[3];      /* width[a][0..vproc[a]-1] */
extern double lo[3];          /* My lower walls (global frame) */
extern double al[3];          /* My widths */
extern int lc[3];             /* # of cells per axis (this rank) */
extern double rc[3];          /* Cell lengths (this rank) */
extern double sv[6][3];       /* Shift vectors to the 6 neighbors */

/* Atoms: residents r[0:n-1], copies r[n:n+nb-1] */
extern int n, nb, nglob;
extern double (*r)[3], (*rv)[3], (*ra)[3];
extern int cap;               /* Capacity of r, rv, ra, lscl */
extern int *lscl, *head, headcap;
extern double *dbuf, *dbufr;
extern int dbufcap, dbufrcap;
extern int *lsb[6], lsbcap[6];

/* Physics */
extern double DeltaTH, Uc, Duc;
extern double kinEnergy, potEnergy, totEnergy, temperature;
extern int stepCount;

/* Timers (seconds) */
extern double cpu, comt, comt_copy, comt_move;
extern double t_force_win, t_copy_win, t_move_win, t_rebal_win;
extern double t_force_lb;     /* Force time since the last rebalance */
extern double n_acc_lb;       /* Sum of n over steps since last rebalance */
extern double t_rebal_total;
extern double t_start;       /* MPI_Wtime() at the start of the MD loop */
extern int n_rebal;
extern int mig_passes;         /* atom_move passes spent in rebalancing */
extern double t_prog0;        /* MPI_Wtime() right after MPI_Init */

/* Functions----------------------------------------------------------*/
/* mwmd.c */
void init_params(void);
void set_topology(void);
void init_conf(void);
void single_step(void);
void half_kick(void);
void atom_copy(void);
void compute_accel(void);
void eval_props(void);
void atom_move(void);
int bbd(double *ri, int ku);
int bmv(double *ri, int ku);
void grow_atoms(int need);
void grow_int(int **p, int *capacity, int need);
void grow_dbl(double **p, int *capacity, int need);
void die(const char *msg);

/* geom.c */
void init_walls(void);
void widths_from_walls(int a);
void set_geometry(void);
int count_outside(void);
int migrate_until_clean(void);
void check_ownership(const char *where);

/* balance.c */
void rebalance(int mode);

/* io.c */
void dump_xyz(void);
void read_params(int argc, char **argv);
void print_params(FILE *fp, const char *prefix);
void output_open(void);
void output_record(void);
void output_close(void);

/* RNG helpers (header-only, from pmd.h) */
static inline double Dmod(double a, double b) {
  int k = (int) (a/b);
  return (a - b*k);
}
static inline double RandR(double *seed) {
  *seed = Dmod(*seed*DMUL,D2P31M);
  return (*seed/D2P31M);
}
static inline void RandVec3(double *p, double *seed) {
  double x = 0.0, y = 0.0, s = 2.0;
  while (s > 1.0) {
    x = 2.0*RandR(seed) - 1.0; y = 2.0*RandR(seed) - 1.0; s = x*x + y*y;
  }
  p[2] = 1.0 - 2.0*s; s = 2.0*sqrt(1.0 - s); p[0] = s*x; p[1] = s*y;
}

/* Counter-based RNG (splitmix64): every atom's initial velocity is a
   function of its GLOBAL lattice index only, so the initial state is
   identical for any number of ranks and any wall positions (gate G4). */
static inline unsigned long long splitmix64(unsigned long long *state) {
  unsigned long long z = (*state += 0x9E3779B97F4A7C15ULL);
  z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
  z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
  return z ^ (z >> 31);
}
static inline double urand(unsigned long long *state) {
  return (double)(splitmix64(state) >> 11) * (1.0/9007199254740992.0);
}

#endif
