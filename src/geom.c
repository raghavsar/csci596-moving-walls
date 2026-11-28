/*----------------------------------------------------------------------
geom.c -- Tensor-product walls and the per-rank geometry they imply.

Every rank holds the full arrays wall[a][0..vproc[a]] (global frame) and
width[a][0..vproc[a]-1].  For uniform walls width = Lbox/vproc exactly
(bit-identical to pmd.c's al[]); otherwise width[k] = wall[k+1]-wall[k].
The MD dynamics only ever uses widths: a rank's local frame is chained to
its neighbors' frames through the shift vectors sv[ku].
----------------------------------------------------------------------*/
#include <string.h>
#include "mwmd.h"

/*--------------------------------------------------------------------*/
static void validate_walls(int a) {
/*--------------------------------------------------------------------*/
  int k;
  char msg[256];
  for (k=0; k<vproc[a]; k++) {
    if (!(width[a][k] >= RCUT)) {
      snprintf(msg,sizeof msg,
        "axis %d: sub-domain %d has width %g < RCUT=%g (box %g, %d ranks)",
        a,k,width[a][k],RCUT,Lbox[a],vproc[a]);
      die(msg);
    }
  }
}

/*--------------------------------------------------------------------*/
void widths_from_walls(int a) {
/*--------------------------------------------------------------------*/
  int k;
  for (k=0; k<vproc[a]; k++) width[a][k] = wall[a][k+1] - wall[a][k];
}

/*--------------------------------------------------------------------*/
void init_walls(void) {
/*----------------------------------------------------------------------
Initial walls along each axis, in order of precedence:
  1. walls_<axis> from the input: the vproc[a]-1 interior walls;
  2. wall_jitter J > 0: uniform walls each displaced by a random amount
     in [-J,+J) x (uniform width), J < 0.5 (random fixed uneven walls,
     gate G4); identical on all ranks (drawn on rank 0, broadcast);
  3. uniform walls (the pmd.c decomposition), width = Lbox/P exactly.
----------------------------------------------------------------------*/
  int a,k,P;
  unsigned long long st;
  char msg[160];

  for (a=0; a<3; a++) {
    P = vproc[a];
    wall[a]  = malloc(sizeof(double)*(size_t)(P+1));
    width[a] = malloc(sizeof(double)*(size_t)P);
    if (!wall[a] || !width[a]) die("out of memory (walls)");
    wall[a][0] = 0.0;
    for (k=1; k<P; k++) wall[a][k] = Lbox[a]*k/P;
    wall[a][P] = Lbox[a];
    for (k=0; k<P; k++) width[a][k] = Lbox[a]/P;

    if (prm.nwalls_in[a] > 0) {
      if (prm.nwalls_in[a] != P-1) {
        snprintf(msg,sizeof msg,"walls_%c needs %d interior walls (vproc-1), got %d",
                 "xyz"[a],P-1,prm.nwalls_in[a]);
        die(msg);
      }
      for (k=1; k<P; k++) wall[a][k] = prm.walls_in[a][k-1];
      for (k=0; k<P; k++)
        if (!(wall[a][k] < wall[a][k+1])) die("walls must be increasing inside (0, box)");
      widths_from_walls(a);
    }
    else if (prm.wall_jitter > 0.0 && P > 1) {
      if (prm.wall_jitter >= 0.5) die("wall_jitter must be < 0.5");
      if (sid == 0) {
        st = (unsigned long long)prm.wall_seed*0xD1B54A32D192ED03ULL + (unsigned long long)a;
        for (k=1; k<P; k++)
          wall[a][k] = Lbox[a]*k/P + prm.wall_jitter*(Lbox[a]/P)*(2.0*urand(&st)-1.0);
      }
      MPI_Bcast(wall[a],P+1,MPI_DOUBLE,0,MPI_COMM_WORLD);
      widths_from_walls(a);
    }
    validate_walls(a);
  }
}

/*--------------------------------------------------------------------*/
void set_geometry(void) {
/*----------------------------------------------------------------------
From the wall arrays, set this rank's lower wall lo[], width al[], cell
counts lc[] and lengths rc[], and the shift vectors sv[ku][]:
  * to the HIGH neighbor, x' = x - (MY width);
  * to the LOW neighbor,  x' = x + (THAT NEIGHBOR's width),
including the periodic wrap (the formula is the same at the box edge).
pmd.c's dbuf = r - sv convention is kept, so sv = +al (high) and
sv = -width_low (low).
----------------------------------------------------------------------*/
  int a,ku,kd,klow;

  for (a=0; a<3; a++) {
    lo[a] = wall[a][vid[a]];
    al[a] = width[a][vid[a]];
    lc[a] = (int)(al[a]/RCUT);
    if (lc[a] < 1) die("sub-domain narrower than RCUT");
    rc[a] = al[a]/lc[a];
  }
  for (ku=0; ku<6; ku++) {
    kd = ku/2;
    for (a=0; a<3; a++) sv[ku][a] = 0.0;
    if (ku%2 == 0) {
      klow = (vid[kd]-1+vproc[kd])%vproc[kd];
      sv[ku][kd] = -width[kd][klow];
    }
    else
      sv[ku][kd] = al[kd];
  }
  grow_int(&head,&headcap,(lc[0]+2)*(lc[1]+2)*(lc[2]+2));
}

/*--------------------------------------------------------------------*/
int count_outside(void) {
/*----------------------------------------------------------------------
# of residents outside this rank's half-open box [0,al) (same test as
bmv(), so atom_move moves exactly these atoms).
----------------------------------------------------------------------*/
  int i,a,bad = 0;
  for (i=0; i<n; i++)
    for (a=0; a<3; a++)
      if (r[i][a] < 0.0 || r[i][a] >= al[a]) { bad++; break; }
  return bad;
}

/*--------------------------------------------------------------------*/
int migrate_until_clean(void) {
/*----------------------------------------------------------------------
Repeats atom_move until no resident lies outside its owner's walls.
One atom_move pass moves an atom by at most one rank per axis, and a
wall can move farther than one neighbor's width, so several passes may
be needed.  Returns the number of atom_move passes.
----------------------------------------------------------------------*/
  int pass,bad,gbad,maxpass;
  maxpass = vproc[0]+vproc[1]+vproc[2]+3;
  for (pass=0; ; pass++) {
    bad = count_outside();
    MPI_Allreduce(&bad,&gbad,1,MPI_INT,MPI_SUM,MPI_COMM_WORLD);
    if (gbad == 0) return pass;
    if (pass >= maxpass) die("migration did not converge");
    atom_move();
  }
}

/*--------------------------------------------------------------------*/
void check_ownership(const char *where) {
/*----------------------------------------------------------------------
Abort if any resident is outside its owner's walls.  Called at start-up
and, in the debug build (-DMWMD_DEBUG), after every migration.
----------------------------------------------------------------------*/
  int bad,gbad;
  char msg[256];
  bad = count_outside();
  MPI_Allreduce(&bad,&gbad,1,MPI_INT,MPI_SUM,MPI_COMM_WORLD);
  if (gbad > 0) {
    snprintf(msg,sizeof msg,"%d atoms outside their owner's walls after %s",
             gbad,where);
    die(msg);
  }
}
