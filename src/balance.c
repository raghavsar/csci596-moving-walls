/*----------------------------------------------------------------------
balance.c -- Moving the walls.

Called every lb_every steps right after atom_move (and once before step
1 if lb_initial), so the following atom_copy/compute_accel of the same
step already use the new partition -- no extra force evaluation.

  1. Cost per atom on this rank: 1 (count metric), or the measured
     compute_accel time since the last rebalance divided by the sum of
     the rank's atom count over those steps (time metric).
  2. For each balanced axis a: histogram the cost of my atoms on a fine
     global 1D grid (lb_bins bins over [0,Lbox[a])) and combine the
     histograms with ONE MPI_Allreduce per axis.
  3. Rank 0 places the interior walls at the equal-share points of the
     cumulative load (linear interpolation inside a bin), enforces the
     minimum width, applies damping (move a fraction lb_alpha of the way
     from the old wall to the target) and broadcasts the walls, so all
     ranks hold bit-identical walls.
  4. Every rank shifts its local coordinates by (old_lo - new_lo),
     recomputes al/lc/rc/sv and repeats atom_move until no atom lies
     outside its owner's walls (a wall may move past several ranks).
Tensor product: the cut along axis a uses the load projected onto a,
so every slab of ranks with the same vid[a] gets an equal share.
----------------------------------------------------------------------*/
#include <string.h>
#include "mwmd.h"

static double *hist = NULL, *ghist = NULL, *nw[3] = {NULL,NULL,NULL};
static int histcap = 0, ghistcap = 0, nwcap[3] = {0,0,0};

/*--------------------------------------------------------------------*/
static void equal_share_cuts(const double *h, int nbins, double L, int P,
                             double *cut) {
/*----------------------------------------------------------------------
cut[k], k=1..P-1: position where the cumulative load reaches k/P of the
total.  cut[0]=0, cut[P]=L.
----------------------------------------------------------------------*/
  double total = 0.0, cum = 0.0, target, dx = L/nbins;
  int b = 0, k;
  for (k=0; k<nbins; k++) total += h[k];
  cut[0] = 0.0; cut[P] = L;
  for (k=1; k<P; k++) {
    target = total*k/P;
    while (b < nbins && cum + h[b] < target) { cum += h[b]; b++; }
    if (b >= nbins) cut[k] = L;
    else cut[k] = (b + (h[b] > 0.0 ? (target-cum)/h[b] : 0.0))*dx;
  }
}

/*--------------------------------------------------------------------*/
static void enforce_min_width(double *w, int P, double wmin) {
/*----------------------------------------------------------------------
Make every width w[k+1]-w[k] >= wmin with w[0], w[P] fixed: a forward
pass pushes walls up, a backward pass pulls them down.  Feasible
whenever P*wmin <= w[P]-w[0].
----------------------------------------------------------------------*/
  int k;
  for (k=1; k<P; k++)    if (w[k] < w[k-1]+wmin) w[k] = w[k-1]+wmin;
  for (k=P-1; k>=1; k--) if (w[k] > w[k+1]-wmin) w[k] = w[k+1]-wmin;
}

/*--------------------------------------------------------------------*/
void rebalance(int mode) {
/*--------------------------------------------------------------------*/
  double t0,cost,cavg,X,wmin,oldlo,shift,loc[2],glob[2];
  int a,i,k,b,P,nbins,ok,passes;

  t0 = MPI_Wtime();
  nbins = prm.lb_bins;
  grow_dbl(&hist,&histcap,nbins);
  grow_dbl(&ghist,&ghistcap,nbins);

  /* 1. Cost per atom */
  cost = 1.0;
  if (mode == LB_TIME) {
    loc[0] = t_force_lb; loc[1] = n_acc_lb;
    MPI_Allreduce(loc,glob,2,MPI_DOUBLE,MPI_SUM,MPI_COMM_WORLD);
    cavg = (glob[1] > 0.0) ? glob[0]/glob[1] : 1.0;
    cost = (n_acc_lb > 0.0) ? t_force_lb/n_acc_lb : cavg;
    /* Optional exponential smoothing of this rank's cost estimate over windows:
       short windows on ranks with few atoms give noisy timings. */
    if (prm.lb_smooth > 0.0) {
      static double cost_prev = -1.0;
      if (cost_prev > 0.0) cost = prm.lb_smooth*cost_prev + (1.0-prm.lb_smooth)*cost;
      cost_prev = cost;
    }
  }

  for (a=0; a<3; a++) {
    P = vproc[a];
    if (!prm.lb_axis[a] || P == 1) continue;
    grow_dbl(&nw[a],&nwcap[a],P+1);

    /* 2. Global load histogram along axis a */
    for (b=0; b<nbins; b++) hist[b] = 0.0;
    for (i=0; i<n; i++) {
      X = lo[a] + r[i][a];
      b = (int)(X/Lbox[a]*nbins);
      if (b < 0) b = 0; else if (b >= nbins) b = nbins-1;
      hist[b] += cost;
    }
    MPI_Allreduce(hist,ghist,nbins,MPI_DOUBLE,MPI_SUM,MPI_COMM_WORLD);

    /* 3. New walls (rank 0), then broadcast */
    if (sid == 0) {
      equal_share_cuts(ghist,nbins,Lbox[a],P,nw[a]);
      wmin = prm.lb_min_width;
      if (wmin > Lbox[a]/P) wmin = Lbox[a]/P;
      enforce_min_width(nw[a],P,wmin);
      for (k=1; k<P; k++) nw[a][k] = wall[a][k] + prm.lb_alpha*(nw[a][k]-wall[a][k]);
      nw[a][0] = 0.0; nw[a][P] = Lbox[a];
      ok = 1;
      for (k=0; k<P; k++) if (!(nw[a][k+1]-nw[a][k] >= RCUT)) ok = 0;
      if (!ok) memcpy(nw[a],wall[a],sizeof(double)*(size_t)(P+1));
    }
    MPI_Bcast(nw[a],P+1,MPI_DOUBLE,0,MPI_COMM_WORLD);
  }

  /* 4. Shift local frames, update geometry, migrate */
  for (a=0; a<3; a++) {
    P = vproc[a];
    if (!prm.lb_axis[a] || P == 1) continue;
    oldlo = wall[a][vid[a]];
    memcpy(wall[a],nw[a],sizeof(double)*(size_t)(P+1));
    widths_from_walls(a);
    shift = oldlo - wall[a][vid[a]];
    if (shift != 0.0)
      for (i=0; i<n; i++) r[i][a] += shift;
  }
  set_geometry();
  passes = migrate_until_clean();
#ifdef MWMD_DEBUG
  check_ownership("rebalance");
#endif

  t_force_lb = 0.0; n_acc_lb = 0.0;
  t0 = MPI_Wtime() - t0;
  t_rebal_win += t0; t_rebal_total += t0;
  n_rebal++; mig_passes += passes;
}
