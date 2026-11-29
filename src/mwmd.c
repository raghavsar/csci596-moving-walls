/*----------------------------------------------------------------------
mwmd.c -- "Moving Walls" parallel molecular dynamics: MD core.

Derived from pmd.c by Prof. Aiichiro Nakano (CSCI 596, USC) through the
author's asynchronous-message version pmd_irecv.c (Assignment 4).  The
velocity-Verlet loop, linked-cell force routine and the atom_copy /
atom_move message patterns are kept as close to pmd_irecv.c as possible
so that, with uniform walls, mwmd reproduces pmd_irecv (gate G2).

Changes from pmd_irecv.c (details in docs/DESIGN.md):
  * Global box + run-time vproc; per-rank widths al[] come from the wall
    arrays (geom.c), so lc/rc/sv are per rank and recomputed on demand.
  * All atom arrays and message buffers grow dynamically (an imbalanced
    start can put most atoms on a few ranks).
  * Receives name their source rank explicitly (the opposite neighbor)
    instead of MPI_ANY_SOURCE.
  * bmv() uses a half-open interval [0,al): an atom exactly at al moves.
  * Cell indices are clamped (guards against round-off at al).
  * compute_accel() is timed (local work only) for the load metric.
----------------------------------------------------------------------*/
#include <string.h>
#include "mwmd.h"

/* Global variables---------------------------------------------------*/
Params prm;
int vproc[3], nproc, sid, vid[3], nn[6];
double Lbox[3];
double *wall[3], *width[3];
double lo[3], al[3];
int lc[3];
double rc[3];
double sv[6][3];
int n = 0, nb = 0, nglob = 0;
double (*r)[3] = NULL, (*rv)[3] = NULL, (*ra)[3] = NULL;
int cap = 0;
int *lscl = NULL, *head = NULL, headcap = 0;
double *dbuf = NULL, *dbufr = NULL;
int dbufcap = 0, dbufrcap = 0;
int *lsb[6] = {NULL,NULL,NULL,NULL,NULL,NULL};
int lsbcap[6] = {0,0,0,0,0,0};
static int *mvque[6] = {NULL,NULL,NULL,NULL,NULL,NULL};
static int mvcap[6] = {0,0,0,0,0,0};
double DeltaTH, Uc, Duc;
double kinEnergy, potEnergy, totEnergy, temperature;
int stepCount;
double cpu = 0.0, comt = 0.0, comt_copy = 0.0, comt_move = 0.0;
double t_force_win = 0.0, t_copy_win = 0.0, t_move_win = 0.0;
double t_rebal_win = 0.0;
double t_force_lb = 0.0, n_acc_lb = 0.0, t_rebal_total = 0.0;
int n_rebal = 0;
int mig_passes = 0;
double t_prog0 = 0.0;
double t_start = 0.0;

static void init_conf_pmd(void);
static void init_conf_global(void);

/*--------------------------------------------------------------------*/
int main(int argc, char **argv) {
/*--------------------------------------------------------------------*/
  int a;

  MPI_Init(&argc,&argv); /* Initialize the MPI environment */
  MPI_Comm_rank(MPI_COMM_WORLD, &sid);  /* My processor ID */
  MPI_Comm_size(MPI_COMM_WORLD, &nproc);
  t_prog0 = MPI_Wtime();

  read_params(argc,argv);
  for (a=0; a<3; a++) vproc[a] = prm.vproc[a];
  if (vproc[0]*vproc[1]*vproc[2] != nproc)
    die("vproc[0]*vproc[1]*vproc[2] must equal the number of MPI ranks");
  /* Vector index of this processor */
  vid[0] = sid/(vproc[1]*vproc[2]);
  vid[1] = (sid/vproc[2])%vproc[1];
  vid[2] = sid%vproc[2];

  init_params();
  set_topology();
  init_walls();
  set_geometry();
  if (sid == 0) {
    printf("al = %e %e %e\n",al[0],al[1],al[2]);
    printf("lc = %d %d %d\n",lc[0],lc[1],lc[2]);
    printf("rc = %e %e %e\n",rc[0],rc[1],rc[2]);
  }
  init_conf();
  migrate_until_clean(); /* INIT_GLOBAL: fixes round-off at the walls */
  check_ownership("init");
  /* Optional initial balance by atom count (no timings exist yet) */
  if (prm.lb_mode != LB_OFF && prm.lb_initial) {
    double alpha = prm.lb_alpha;  /* the initial balance is never damped: */
    prm.lb_alpha = 1.0;           /* damping smooths later moves, not the start */
    rebalance(LB_COUNT);
    prm.lb_alpha = alpha;
  }
  atom_copy();
  compute_accel(); /* Computes initial accelerations */
  output_open();
  stepCount = 0;
  if (prm.dump_every > 0) dump_xyz();

  t_start = MPI_Wtime();
  for (stepCount=1; stepCount<=prm.steps; stepCount++) {
    single_step();
    if (stepCount%prm.step_avg == 0) eval_props();
    if (prm.dump_every > 0 && stepCount%prm.dump_every == 0) dump_xyz();
  }
  cpu = MPI_Wtime() - t_start;
  if (sid == 0) printf("CPU & COMT = %le %le\n",cpu,comt);
  output_close();

  MPI_Finalize(); /* Clean up the MPI environment */
  return 0;
}

/*--------------------------------------------------------------------*/
void die(const char *msg) {
/*--------------------------------------------------------------------*/
  fprintf(stderr,"[rank %d] mwmd: %s\n",sid,msg);
  fflush(stderr);
  MPI_Abort(MPI_COMM_WORLD,1);
  exit(1);
}

/*----------------------------------------------------------------------
Growable arrays.  Capacities grow by 1.5x so that reallocation is rare.
----------------------------------------------------------------------*/
void grow_atoms(int need) {
  int newcap;
  void *p1,*p2,*p3,*p4;
  if (need <= cap) return;
  newcap = cap + cap/2 + 1024;
  if (newcap < need) newcap = need;
  p1 = realloc(r,  sizeof(double[3])*(size_t)newcap);
  p2 = realloc(rv, sizeof(double[3])*(size_t)newcap);
  p3 = realloc(ra, sizeof(double[3])*(size_t)newcap);
  p4 = realloc(lscl, sizeof(int)*(size_t)newcap);
  if (!p1 || !p2 || !p3 || !p4) die("out of memory (atoms)");
  r = p1; rv = p2; ra = p3; lscl = p4;
  cap = newcap;
}
void grow_int(int **p, int *capacity, int need) {
  int newcap;
  void *q;
  if (need <= *capacity) return;
  newcap = *capacity + *capacity/2 + 1024;
  if (newcap < need) newcap = need;
  q = realloc(*p, sizeof(int)*(size_t)newcap);
  if (!q) die("out of memory (int buffer)");
  *p = q; *capacity = newcap;
}
void grow_dbl(double **p, int *capacity, int need) {
  int newcap;
  void *q;
  if (need <= *capacity) return;
  newcap = *capacity + *capacity/2 + 4096;
  if (newcap < need) newcap = need;
  q = realloc(*p, sizeof(double)*(size_t)newcap);
  if (!q) die("out of memory (double buffer)");
  *p = q; *capacity = newcap;
}

/*--------------------------------------------------------------------*/
void init_params(void) {
/*----------------------------------------------------------------------
Global box and potential constants.  The box is ucells unit cells of an
FCC lattice at the given density, exactly as pmd.c sizes one processor.
----------------------------------------------------------------------*/
  int a;
  double rr,ri2,ri6,r1;

  DeltaTH = 0.5*prm.dt;
  for (a=0; a<3; a++) Lbox[a] = prm.ucells[a]/pow(prm.density/4.0,1.0/3.0);

  /* Constants for potential truncation */
  rr = RCUT*RCUT; ri2 = 1.0/rr; ri6 = ri2*ri2*ri2; r1=sqrt(rr);
  Uc = 4.0*ri6*(ri6 - 1.0);
  Duc = -48.0*ri6*(ri6 - 0.5)/r1;
}

/*--------------------------------------------------------------------*/
void set_topology(void) {
/*----------------------------------------------------------------------
Neighbor-node table nn[6].  With tensor-product walls the six face
neighbors never change, so this runs once.  (Shift vectors depend on
the widths and are set in set_geometry.)
----------------------------------------------------------------------*/
  int iv[6][3] = {
    {-1,0,0}, {1,0,0}, {0,-1,0}, {0,1,0}, {0,0,-1}, {0,0,1}
  };
  int ku,a,k1[3];

  for (ku=0; ku<6; ku++) {
    for (a=0; a<3; a++)
      k1[a] = (vid[a]+iv[ku][a]+vproc[a])%vproc[a];
    nn[ku] = k1[0]*vproc[1]*vproc[2]+k1[1]*vproc[2]+k1[2];
  }
}

/*--------------------------------------------------------------------*/
void init_conf(void) {
/*--------------------------------------------------------------------*/
  if (prm.init_mode == INIT_PMD) init_conf_pmd();
  else init_conf_global();
}

/*----------------------------------------------------------------------
INIT_PMD: pmd.c's init_conf verbatim -- each rank builds its own
InitUcell = ucells/vproc lattice in its local frame and draws velocities
with seed 13597+sid.  Valid only for uniform walls and a full box; used
for the G2 equivalence gate.
----------------------------------------------------------------------*/
static void init_conf_pmd(void) {
  double c[3],gap[3],e[3],vSum[3],gvSum[3],vMag;
  int j,a,nX,nY,nZ,InitUcell[3];
  double seed;
  double origAtom[4][3] = {{0.0, 0.0, 0.0}, {0.0, 0.5, 0.5},
                           {0.5, 0.0, 0.5}, {0.5, 0.5, 0.0}};

  if (prm.slab_frac != 1.0) die("init_mode pmd requires slab_frac 1");
  for (a=0; a<3; a++) {
    if (prm.ucells[a]%vproc[a] != 0)
      die("init_mode pmd requires ucells divisible by vproc");
    if (prm.nwalls_in[a] > 0 || prm.wall_jitter > 0.0)
      die("init_mode pmd requires uniform walls");
    InitUcell[a] = prm.ucells[a]/vproc[a];
  }
  grow_atoms(4*InitUcell[0]*InitUcell[1]*InitUcell[2]);

  /* Set up a face-centered cubic (fcc) lattice */
  for (a=0; a<3; a++) gap[a] = al[a]/InitUcell[a];
  n = 0;
  for (nZ=0; nZ<InitUcell[2]; nZ++) {
    c[2] = nZ*gap[2];
    for (nY=0; nY<InitUcell[1]; nY++) {
      c[1] = nY*gap[1];
      for (nX=0; nX<InitUcell[0]; nX++) {
        c[0] = nX*gap[0];
        for (j=0; j<4; j++) {
          for (a=0; a<3; a++)
            r[n][a] = c[a] + gap[a]*origAtom[j][a];
          ++n;
        }
      }
    }
  }
  /* Total # of atoms summed over processors */
  MPI_Allreduce(&n,&nglob,1,MPI_INT,MPI_SUM,MPI_COMM_WORLD);
  if (sid == 0) printf("nglob = %d\n",nglob);

  /* Generate random velocities */
  seed = 13597.0+sid;
  vMag = sqrt(3*prm.init_temp);
  for(a=0; a<3; a++) vSum[a] = 0.0;
  for(j=0; j<n; j++) {
    RandVec3(e,&seed);
    for (a=0; a<3; a++) {
      rv[j][a] = vMag*e[a];
      vSum[a] = vSum[a] + rv[j][a];
    }
  }
  MPI_Allreduce(vSum,gvSum,3,MPI_DOUBLE,MPI_SUM,MPI_COMM_WORLD);

  /* Make the total momentum zero */
  for (a=0; a<3; a++) gvSum[a] /= nglob;
  for (j=0; j<n; j++)
    for(a=0; a<3; a++) rv[j][a] -= gvSum[a];
}

/*----------------------------------------------------------------------
INIT_GLOBAL: FCC lattice of ucells unit cells along y,z and a centered
slab of nslab = round(slab_frac*ucells[0]) unit cells along x; vacuum
elsewhere.  Each rank keeps the sites inside its own walls.
----------------------------------------------------------------------*/
static void init_conf_global(void) {
  double gap[3],X[3],e[3],vSum[3],gvSum[3],vMag,x,y,s;
  int nuc[3],off[3],ilo[3],ihi[3],ic[3],j,a,own,nslab;
  long long nexpect;
  unsigned long long g,st;
  double origAtom[4][3] = {{0.0, 0.0, 0.0}, {0.0, 0.5, 0.5},
                           {0.5, 0.0, 0.5}, {0.5, 0.5, 0.0}};

  nslab = (int)(prm.slab_frac*prm.ucells[0] + 0.5);
  if (nslab < 1) nslab = 1;
  if (nslab > prm.ucells[0]) nslab = prm.ucells[0];
  nuc[0] = nslab; nuc[1] = prm.ucells[1]; nuc[2] = prm.ucells[2];
  off[0] = (prm.ucells[0]-nslab)/2; off[1] = 0; off[2] = 0;

  /* Unit-cell index range that can hold sites inside my walls */
  for (a=0; a<3; a++) {
    gap[a] = Lbox[a]/prm.ucells[a];
    ilo[a] = (int)floor(lo[a]/gap[a]) - off[a] - 1;
    ihi[a] = (int)ceil((lo[a]+al[a])/gap[a]) - off[a] + 1;
    if (ilo[a] < 0) ilo[a] = 0;
    if (ihi[a] > nuc[a]-1) ihi[a] = nuc[a]-1;
  }

  vMag = sqrt(3*prm.init_temp);
  n = 0;
  for (ic[2]=ilo[2]; ic[2]<=ihi[2]; ic[2]++)
  for (ic[1]=ilo[1]; ic[1]<=ihi[1]; ic[1]++)
  for (ic[0]=ilo[0]; ic[0]<=ihi[0]; ic[0]++)
  for (j=0; j<4; j++) {
    own = 1;
    for (a=0; a<3; a++) {
      X[a] = (ic[a] + off[a] + origAtom[j][a])*gap[a];
      if (!(X[a] >= wall[a][vid[a]] && X[a] < wall[a][vid[a]+1])) own = 0;
    }
    if (!own) continue;
    grow_atoms(n+1);
    for (a=0; a<3; a++) r[n][a] = X[a] - lo[a];
    /* Velocity: random direction, magnitude sqrt(3T), keyed by the
       global site index g (as in pmd.c, but decomposition independent) */
    g = ((((unsigned long long)ic[0]*nuc[1] + ic[1])*nuc[2] + ic[2])*4 + j);
    st = (unsigned long long)prm.seed*0xD1B54A32D192ED03ULL ^ (g*0x9E3779B97F4A7C15ULL);
    s = 2.0; x = y = 0.0;
    while (s > 1.0) {
      x = 2.0*urand(&st) - 1.0; y = 2.0*urand(&st) - 1.0; s = x*x + y*y;
    }
    e[2] = 1.0 - 2.0*s; s = 2.0*sqrt(1.0 - s); e[0] = s*x; e[1] = s*y;
    for (a=0; a<3; a++) rv[n][a] = vMag*e[a];
    n++;
  }

  MPI_Allreduce(&n,&nglob,1,MPI_INT,MPI_SUM,MPI_COMM_WORLD);
  if (sid == 0) printf("nglob = %d\n",nglob);
  nexpect = 4LL*nuc[0]*nuc[1]*nuc[2];
  if (nglob != nexpect) die("init: lattice sites lost or duplicated");

  /* Make the total momentum zero */
  for (a=0; a<3; a++) vSum[a] = 0.0;
  for (j=0; j<n; j++) for (a=0; a<3; a++) vSum[a] += rv[j][a];
  MPI_Allreduce(vSum,gvSum,3,MPI_DOUBLE,MPI_SUM,MPI_COMM_WORLD);
  for (a=0; a<3; a++) gvSum[a] /= nglob;
  for (j=0; j<n; j++)
    for (a=0; a<3; a++) rv[j][a] -= gvSum[a];
}

/*--------------------------------------------------------------------*/
void single_step(void) {
/*----------------------------------------------------------------------
r & rv are propagated by DeltaT using the velocity-Verlet scheme.
----------------------------------------------------------------------*/
  int i,a;

  half_kick(); /* First half kick to obtain v(t+Dt/2) */
  for (i=0; i<n; i++) /* Update atomic coordinates to r(t+Dt) */
    for (a=0; a<3; a++) r[i][a] = r[i][a] + prm.dt*rv[i][a];
  atom_move();
  /* Move the walls every lb_every steps (before the halo exchange, so
     this step's forces already use the new partition) */
  if (prm.lb_mode != LB_OFF && stepCount%prm.lb_every == 0)
    rebalance(prm.lb_mode);
#ifdef MWMD_DEBUG
  check_ownership("atom_move");
  {
    int ng;
    MPI_Allreduce(&n,&ng,1,MPI_INT,MPI_SUM,MPI_COMM_WORLD);
    if (ng != nglob) die("atom count not conserved");
  }
#endif
  atom_copy();
  compute_accel(); /* Computes new accelerations, a(t+Dt) */
  half_kick(); /* Second half kick to obtain v(t+Dt) */
}

/*--------------------------------------------------------------------*/
void half_kick(void) {
/*----------------------------------------------------------------------
Accelerates atomic velocities, rv, by half the time step.
----------------------------------------------------------------------*/
  int i,a;
  for (i=0; i<n; i++)
    for (a=0; a<3; a++) rv[i][a] = rv[i][a]+DeltaTH*ra[i][a];
}

/*--------------------------------------------------------------------*/
void atom_copy(void) {
/*----------------------------------------------------------------------
Exchanges boundary-atom coordinates among neighbor nodes:  Makes
boundary-atom list, LSB, then sends & receives boundary atoms.
Message pattern of pmd_irecv.c: MPI_Irecv -> MPI_Send -> MPI_Wait.
----------------------------------------------------------------------*/
  int kd,kdd,i,ku,inode,isrc,nsd,nrc,a;
  int nbnew = 0; /* # of "received" boundary atoms */
  double com1;
  MPI_Request request;
  MPI_Status status;

  for (kd=0; kd<3; kd++) {

    /* Make a boundary-atom list, LSB---------------------------------*/
    for (kdd=0; kdd<2; kdd++) {
      ku = 2*kd+kdd;
      grow_int(&lsb[ku],&lsbcap[ku],n+nbnew+1);
      lsb[ku][0] = 0;
    }
    for (i=0; i<n+nbnew; i++) {
      for (kdd=0; kdd<2; kdd++) {
        ku = 2*kd+kdd; /* Neighbor ID */
        if (bbd(r[i],ku)) lsb[ku][++(lsb[ku][0])] = i;
      }
    }

    /* Message passing------------------------------------------------*/
    com1=MPI_Wtime();
    for (kdd=0; kdd<2; kdd++) {
      inode = nn[ku=2*kd+kdd]; /* Neighbor I send to */
      isrc  = nn[ku^1];        /* Opposite neighbor sends to me */
      nsd = lsb[ku][0];

      /* Exchange the # of boundary atoms */
      MPI_Irecv(&nrc,1,MPI_INT,isrc,10,MPI_COMM_WORLD,&request);
      MPI_Send(&nsd,1,MPI_INT,inode,10,MPI_COMM_WORLD);

      /* Message buffering (overlaps the pending receive) */
      grow_dbl(&dbuf,&dbufcap,3*nsd);
      for (i=1; i<=nsd; i++)
        for (a=0; a<3; a++) /* Shift the coordinate origin */
          dbuf[3*(i-1)+a] = r[lsb[ku][i]][a]-sv[ku][a];

      MPI_Wait(&request,&status); /* Now nrc is the # to be received */

      /* Exchange the boundary-atom coordinates */
      grow_dbl(&dbufr,&dbufrcap,3*nrc);
      grow_atoms(n+nbnew+nrc);
      MPI_Irecv(dbufr,3*nrc,MPI_DOUBLE,isrc,20,MPI_COMM_WORLD,&request);
      MPI_Send(dbuf,3*nsd,MPI_DOUBLE,inode,20,MPI_COMM_WORLD);
      MPI_Wait(&request,&status);

      /* Message storing */
      for (i=0; i<nrc; i++)
        for (a=0; a<3; a++) r[n+nbnew+i][a] = dbufr[3*i+a];
      nbnew = nbnew+nrc;

      /* Internode synchronization */
      MPI_Barrier(MPI_COMM_WORLD);
    }
    com1 = MPI_Wtime()-com1;
    comt += com1; comt_copy += com1; t_copy_win += com1;
  }
  nb = nbnew;
}

/*--------------------------------------------------------------------*/
void compute_accel(void) {
/*----------------------------------------------------------------------
Given atomic coordinates, r[0:n+nb-1][], for the extended (i.e.,
resident & copied) system, computes the acceleration, ra[0:n-1][], for
the residents.  The local work (everything before the Allreduce) is
timed: it is the load measure of the time-based balancer.
----------------------------------------------------------------------*/
  int i,j,a,lc2[3],lcyz2,lcxyz2,mc[3],c,mc1[3],c1;
  int bintra;
  double dr[3],rr,ri2,ri6,r1,rrCut,fcVal,f,vVal,lpe,t0;

  t0 = MPI_Wtime();

  /* Reset the potential & forces */
  lpe = 0.0;
  for (i=0; i<n; i++) for (a=0; a<3; a++) ra[i][a] = 0.0;

  /* Make a linked-cell list, lscl------------------------------------*/
  for (a=0; a<3; a++) lc2[a] = lc[a]+2;
  lcyz2 = lc2[1]*lc2[2];
  lcxyz2 = lc2[0]*lcyz2;
  grow_int(&head,&headcap,lcxyz2);
  grow_atoms(n+nb);

  for (c=0; c<lcxyz2; c++) head[c] = EMPTY;

  for (i=0; i<n+nb; i++) {
    for (a=0; a<3; a++) {
      mc[a] = (int)((r[i][a]+rc[a])/rc[a]);
      /* Round-off guard: residents in 1..lc, copies in 0..lc+1 */
      if (i < n) {
        if (mc[a] < 1) mc[a] = 1; else if (mc[a] > lc[a]) mc[a] = lc[a];
      }
      else {
        if (mc[a] < 0) mc[a] = 0; else if (mc[a] > lc[a]+1) mc[a] = lc[a]+1;
      }
    }
    c = mc[0]*lcyz2+mc[1]*lc2[2]+mc[2];
    lscl[i] = head[c];
    head[c] = i;
  }

  /* Calculate pair interaction---------------------------------------*/
  rrCut = RCUT*RCUT;

  for (mc[0]=1; mc[0]<=lc[0]; (mc[0])++)
  for (mc[1]=1; mc[1]<=lc[1]; (mc[1])++)
  for (mc[2]=1; mc[2]<=lc[2]; (mc[2])++) {

    c = mc[0]*lcyz2+mc[1]*lc2[2]+mc[2];
    if (head[c] == EMPTY) continue;

    for (mc1[0]=mc[0]-1; mc1[0]<=mc[0]+1; (mc1[0])++)
    for (mc1[1]=mc[1]-1; mc1[1]<=mc[1]+1; (mc1[1])++)
    for (mc1[2]=mc[2]-1; mc1[2]<=mc[2]+1; (mc1[2])++) {

      c1 = mc1[0]*lcyz2+mc1[1]*lc2[2]+mc1[2];
      if (head[c1] == EMPTY) continue;

      i = head[c];
      while (i != EMPTY) {

        j = head[c1];
        while (j != EMPTY) {

          if (j != i) {
            bintra = (j < n);

            for (rr=0.0, a=0; a<3; a++) {
              dr[a] = r[i][a]-r[j][a];
              rr += dr[a]*dr[a];
            }

            if (i<j && rr<rrCut) {
              ri2 = 1.0/rr; ri6 = ri2*ri2*ri2; r1 = sqrt(rr);
              fcVal = 48.0*ri2*ri6*(ri6-0.5) + Duc/r1;
              vVal = 4.0*ri6*(ri6-1.0) - Uc - Duc*(r1-RCUT);
              if (bintra) lpe += vVal; else lpe += 0.5*vVal;
              for (a=0; a<3; a++) {
                f = fcVal*dr[a];
                ra[i][a] += f;
                if (bintra) ra[j][a] -= f;
              }
            }
          }

          j = lscl[j];
        }

        i = lscl[i];
      }
    }
  }

  t0 = MPI_Wtime()-t0;
  t_force_win += t0;
  t_force_lb += t0;
  n_acc_lb += n;

  /* Global potential energy */
  MPI_Allreduce(&lpe,&potEnergy,1,MPI_DOUBLE,MPI_SUM,MPI_COMM_WORLD);
}

/*--------------------------------------------------------------------*/
void eval_props(void) {
/*----------------------------------------------------------------------
Evaluates physical properties: kinetic, potential & total energies.
----------------------------------------------------------------------*/
  double vv,lke;
  int i,a;

  for (lke=0.0, i=0; i<n; i++) {
    for (vv=0.0, a=0; a<3; a++) vv += rv[i][a]*rv[i][a];
    lke += vv;
  }
  lke *= 0.5;
  MPI_Allreduce(&lke,&kinEnergy,1,MPI_DOUBLE,MPI_SUM,MPI_COMM_WORLD);

  /* Energy per atom */
  kinEnergy /= nglob;
  potEnergy /= nglob;
  totEnergy = kinEnergy + potEnergy;
  temperature = kinEnergy*2.0/3.0;

  if (sid == 0) printf("%9.6f %9.6f %9.6f %9.6f\n",
                stepCount*prm.dt,temperature,potEnergy,totEnergy);
  output_record();
}

/*--------------------------------------------------------------------*/
void atom_move(void) {
/*----------------------------------------------------------------------
Sends moved-out atoms to neighbor nodes and receives moved-in atoms
from neighbor nodes.  Called with n, r[0:n-1] & rv[0:n-1], atom_move
returns a new n' together with r[0:n'-1] & rv[0:n'-1].
mvque[ku][0] is the # of to-be-moved atoms to neighbor ku; mvque[ku][k>0]
is the atom ID, used in r, of the k-th atom to be moved.
----------------------------------------------------------------------*/
  int newim = 0; /* # of new immigrants */
  int ku,kd,i,kdd,kul,kuh,inode,isrc,ipt,a,nsd,nrc;
  double com1;
  MPI_Request request;
  MPI_Status status;

  for (ku=0; ku<6; ku++) {
    grow_int(&mvque[ku],&mvcap[ku],n+1);
    mvque[ku][0] = 0;
  }

  for (kd=0; kd<3; kd++) {

    /* Make a moved-atom list, mvque----------------------------------*/
    kul = 2*kd  ;
    kuh = 2*kd+1;
    grow_int(&mvque[kul],&mvcap[kul],mvque[kul][0]+n+newim+1);
    grow_int(&mvque[kuh],&mvcap[kuh],mvque[kuh][0]+n+newim+1);
    for (i=0; i<n+newim; i++) {
      if (r[i][0] > MOVED_OUT) { /* Don't scan moved-out atoms */
        if (bmv(r[i],kul)) mvque[kul][++(mvque[kul][0])] = i;
        else if (bmv(r[i],kuh)) mvque[kuh][++(mvque[kuh][0])] = i;
      }
    }

    /* Message passing with neighbor nodes----------------------------*/
    com1 = MPI_Wtime();
    for (kdd=0; kdd<2; kdd++) {
      inode = nn[ku=2*kd+kdd];
      isrc  = nn[ku^1];
      nsd = mvque[ku][0];

      MPI_Irecv(&nrc,1,MPI_INT,isrc,110,MPI_COMM_WORLD,&request);
      MPI_Send(&nsd,1,MPI_INT,inode,110,MPI_COMM_WORLD);

      /* Message buffering (overlaps the pending receive) */
      grow_dbl(&dbuf,&dbufcap,6*nsd);
      for (i=1; i<=nsd; i++)
        for (a=0; a<3; a++) {
          dbuf[6*(i-1)  +a] = r [mvque[ku][i]][a]-sv[ku][a];
          dbuf[6*(i-1)+3+a] = rv[mvque[ku][i]][a];
          r[mvque[ku][i]][0] = MOVED_OUT; /* Mark the moved-out atom */
        }

      MPI_Wait(&request,&status);

      grow_dbl(&dbufr,&dbufrcap,6*nrc);
      grow_atoms(n+newim+nrc);
      MPI_Irecv(dbufr,6*nrc,MPI_DOUBLE,isrc,120,MPI_COMM_WORLD,&request);
      MPI_Send(dbuf,6*nsd,MPI_DOUBLE,inode,120,MPI_COMM_WORLD);
      MPI_Wait(&request,&status);

      /* Message storing */
      for (i=0; i<nrc; i++)
        for (a=0; a<3; a++) {
          r [n+newim+i][a] = dbufr[6*i  +a];
          rv[n+newim+i][a] = dbufr[6*i+3+a];
        }
      newim = newim+nrc;

      MPI_Barrier(MPI_COMM_WORLD);
    }
    com1 = MPI_Wtime()-com1;
    comt += com1; comt_move += com1; t_move_win += com1;
  }

  /* Compress resident arrays including new immigrants */
  ipt = 0;
  for (i=0; i<n+newim; i++) {
    if (r[i][0] > MOVED_OUT) {
      for (a=0; a<3; a++) {
        r [ipt][a] = r [i][a];
        rv[ipt][a] = rv[i][a];
      }
      ++ipt;
    }
  }
  n = ipt;
}

/*----------------------------------------------------------------------
Bit condition functions:
1. bbd(ri,ku) is .true. if coordinate ri[3] is in the boundary to
     neighbor ku.
2. bmv(ri,ku) is .true. if an atom with coordinate ri[3] has moved out
     to neighbor ku.  Ownership is the half-open interval [0,al).
----------------------------------------------------------------------*/
int bbd(double* ri, int ku) {
  int kd,kdd;
  kd = ku/2; /* x(0)|y(1)|z(2) direction */
  kdd = ku%2; /* Lower(0)|higher(1) direction */
  if (kdd == 0)
    return ri[kd] < RCUT;
  else
    return al[kd]-RCUT < ri[kd];
}
int bmv(double* ri, int ku) {
  int kd,kdd;
  kd = ku/2; /* x(0)|y(1)|z(2) direction */
  kdd = ku%2; /* Lower(0)|higher(1) direction */
  if (kdd == 0)
    return ri[kd] < 0.0;
  else
    return al[kd] <= ri[kd];
}
