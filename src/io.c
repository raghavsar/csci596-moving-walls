/*----------------------------------------------------------------------
io.c -- Input parameters and instrumentation output.

Input: a key-value file in the spirit of pmd.in, one parameter per line,
'#' starts a comment, values separated by blanks or commas.  Any
"key=value" command-line argument overrides the file, so sweeps need no
new input files:
    mpirun -n 16 ./mwmd inputs/slab.in lb_mode=count lb_every=50
----------------------------------------------------------------------*/
#include <string.h>
#include <ctype.h>
#include "mwmd.h"

#define MAXTOK 8192
static FILE *fcsv = NULL, *frank = NULL, *fprof = NULL;

/*--------------------------------------------------------------------*/
static void set_defaults(void) {
/*--------------------------------------------------------------------*/
  int a;
  memset(&prm,0,sizeof prm);
  for (a=0; a<3; a++) { prm.vproc[a] = 1; prm.ucells[a] = 4; }
  prm.density = 0.8;
  prm.init_temp = 1.0;
  prm.dt = 0.005;
  prm.steps = 100;
  prm.step_avg = 10;
  prm.slab_frac = 1.0;
  prm.init_mode = INIT_GLOBAL;
  prm.seed = 12345UL;
  prm.wall_jitter = 0.0;
  prm.wall_seed = 1UL;
  prm.lb_mode = LB_OFF;
  prm.lb_every = 100;
  prm.lb_axis[0] = 1; prm.lb_axis[1] = 0; prm.lb_axis[2] = 0;
  prm.lb_bins = 1024;
  prm.lb_initial = 1;
  prm.lb_alpha = 1.0;
  prm.lb_smooth = 0.0;
  prm.lb_min_width = RCUT;
  prm.dump_every = 0;
  prm.profile_bins = 200;
}

/*--------------------------------------------------------------------*/
static void need(const char *key, int nv, int want) {
/*--------------------------------------------------------------------*/
  char msg[256];
  if (nv != want) {
    snprintf(msg,sizeof msg,"parameter '%s' expects %d value(s), got %d",
             key,want,nv);
    die(msg);
  }
}

/*--------------------------------------------------------------------*/
static void read_doubles(double **dst, int *ndst, int nv, char **v) {
/*--------------------------------------------------------------------*/
  int i;
  free(*dst);
  *dst = malloc(sizeof(double)*(size_t)(nv > 0 ? nv : 1));
  if (!*dst) die("out of memory (params)");
  for (i=0; i<nv; i++) (*dst)[i] = atof(v[i]);
  *ndst = nv;
}

/*--------------------------------------------------------------------*/
static int set_param(const char *key, int nv, char **v) {
/*----------------------------------------------------------------------
Returns 1 if the key is known.
----------------------------------------------------------------------*/
  int a;
  if (!strcmp(key,"vproc")) {
    need(key,nv,3); for (a=0; a<3; a++) prm.vproc[a] = atoi(v[a]);
  }
  else if (!strcmp(key,"ucells")) {
    need(key,nv,3); for (a=0; a<3; a++) prm.ucells[a] = atoi(v[a]);
  }
  else if (!strcmp(key,"density"))   { need(key,nv,1); prm.density = atof(v[0]); }
  else if (!strcmp(key,"init_temp")) { need(key,nv,1); prm.init_temp = atof(v[0]); }
  else if (!strcmp(key,"dt"))        { need(key,nv,1); prm.dt = atof(v[0]); }
  else if (!strcmp(key,"steps"))     { need(key,nv,1); prm.steps = atoi(v[0]); }
  else if (!strcmp(key,"step_avg"))  { need(key,nv,1); prm.step_avg = atoi(v[0]); }
  else if (!strcmp(key,"slab_frac")) { need(key,nv,1); prm.slab_frac = atof(v[0]); }
  else if (!strcmp(key,"seed"))      { need(key,nv,1); prm.seed = strtoul(v[0],NULL,10); }
  else if (!strcmp(key,"init_mode")) {
    need(key,nv,1);
    if (!strcmp(v[0],"pmd")) prm.init_mode = INIT_PMD;
    else if (!strcmp(v[0],"global")) prm.init_mode = INIT_GLOBAL;
    else die("init_mode must be pmd or global");
  }
  else if (!strcmp(key,"walls_x")) read_doubles(&prm.walls_in[0],&prm.nwalls_in[0],nv,v);
  else if (!strcmp(key,"walls_y")) read_doubles(&prm.walls_in[1],&prm.nwalls_in[1],nv,v);
  else if (!strcmp(key,"walls_z")) read_doubles(&prm.walls_in[2],&prm.nwalls_in[2],nv,v);
  else if (!strcmp(key,"wall_jitter")) { need(key,nv,1); prm.wall_jitter = atof(v[0]); }
  else if (!strcmp(key,"wall_seed")) { need(key,nv,1); prm.wall_seed = strtoul(v[0],NULL,10); }
  else if (!strcmp(key,"lb_mode")) {
    need(key,nv,1);
    if (!strcmp(v[0],"off")) prm.lb_mode = LB_OFF;
    else if (!strcmp(v[0],"count")) prm.lb_mode = LB_COUNT;
    else if (!strcmp(v[0],"time")) prm.lb_mode = LB_TIME;
    else die("lb_mode must be off, count or time");
  }
  else if (!strcmp(key,"lb_every"))   { need(key,nv,1); prm.lb_every = atoi(v[0]); }
  else if (!strcmp(key,"lb_axes")) {
    need(key,nv,1);
    for (a=0; a<3; a++) prm.lb_axis[a] = 0;
    for (a=0; v[0][a]; a++) {
      char ch = (char)tolower((unsigned char)v[0][a]);
      if (ch == 'x') prm.lb_axis[0] = 1;
      else if (ch == 'y') prm.lb_axis[1] = 1;
      else if (ch == 'z') prm.lb_axis[2] = 1;
      else die("lb_axes must be a combination of x, y, z");
    }
  }
  else if (!strcmp(key,"lb_bins"))    { need(key,nv,1); prm.lb_bins = atoi(v[0]); }
  else if (!strcmp(key,"lb_initial")) { need(key,nv,1); prm.lb_initial = atoi(v[0]); }
  else if (!strcmp(key,"lb_alpha"))   { need(key,nv,1); prm.lb_alpha = atof(v[0]); }
  else if (!strcmp(key,"lb_smooth"))  { need(key,nv,1); prm.lb_smooth = atof(v[0]); }
  else if (!strcmp(key,"lb_min_width")) { need(key,nv,1); prm.lb_min_width = atof(v[0]); }
  else if (!strcmp(key,"csv")) {
    need(key,nv,1); snprintf(prm.csv,MAXPATH,"%s",v[0]);
  }
  else if (!strcmp(key,"rank_csv")) {
    need(key,nv,1); snprintf(prm.rank_csv,MAXPATH,"%s",v[0]);
  }
  else if (!strcmp(key,"dump_prefix")) {
    need(key,nv,1); snprintf(prm.dump_prefix,MAXPATH,"%s",v[0]);
  }
  else if (!strcmp(key,"dump_every")) { need(key,nv,1); prm.dump_every = atoi(v[0]); }
  else if (!strcmp(key,"profile_csv")) {
    need(key,nv,1); snprintf(prm.profile_csv,MAXPATH,"%s",v[0]);
  }
  else if (!strcmp(key,"profile_bins")) { need(key,nv,1); prm.profile_bins = atoi(v[0]); }
  else return 0;
  return 1;
}

/*--------------------------------------------------------------------*/
static void parse_line(const char *line0, const char *src, int lineno) {
/*--------------------------------------------------------------------*/
  static char *tok[MAXTOK];
  char *line,*p,*save = NULL,msg[MAXPATH+128];
  int nt = 0;

  line = strdup(line0);
  if (!line) die("out of memory (parser)");
  p = strchr(line,'#');
  if (p) *p = '\0';
  for (p=line; *p; p++)
    if (*p==','||*p=='='||*p=='\t'||*p=='\r'||*p=='\n') *p = ' ';
  for (p=strtok_r(line," ",&save); p; p=strtok_r(NULL," ",&save)) {
    if (nt >= MAXTOK) die("too many values on one input line");
    tok[nt++] = p;
  }
  if (nt > 0 && !set_param(tok[0],nt-1,tok+1)) {
    snprintf(msg,sizeof msg,"unknown parameter '%s' (%s:%d)",tok[0],src,lineno);
    die(msg);
  }
  free(line);
}

/*--------------------------------------------------------------------*/
void read_params(int argc, char **argv) {
/*----------------------------------------------------------------------
Usage: mwmd [input-file] [key=value ...]   (default input: mwmd.in)
Every rank parses the same file, as pmd.c does with pmd.in.
----------------------------------------------------------------------*/
  const char *fname = "mwmd.in";
  int first = 1, lineno = 0, i;
  char buf[65536], msg[MAXPATH+64];
  FILE *fp;

  set_defaults();
  if (argc > 1 && strchr(argv[1],'=') == NULL) { fname = argv[1]; first = 2; }
  fp = fopen(fname,"r");
  if (!fp) {
    snprintf(msg,sizeof msg,"cannot open input file '%s'",fname);
    die(msg);
  }
  while (fgets(buf,sizeof buf,fp)) parse_line(buf,fname,++lineno);
  fclose(fp);
  for (i=first; i<argc; i++) parse_line(argv[i],"command line",i);

  if (prm.step_avg < 1) die("step_avg must be >= 1");
  if (prm.lb_every < 1) die("lb_every must be >= 1");
  if (prm.lb_bins < 16) die("lb_bins must be >= 16");
  if (prm.lb_min_width < RCUT) die("lb_min_width must be >= RCUT");
  if (prm.lb_alpha <= 0.0 || prm.lb_alpha > 1.0) die("lb_alpha must be in (0,1]");
  if (prm.lb_smooth < 0.0 || prm.lb_smooth >= 1.0) die("lb_smooth must be in [0,1)");
  if (prm.slab_frac <= 0.0 || prm.slab_frac > 1.0) die("slab_frac must be in (0,1]");
  if (prm.profile_bins < 1) die("profile_bins must be >= 1");
}

/*--------------------------------------------------------------------*/
void print_params(FILE *fp, const char *pre) {
/*--------------------------------------------------------------------*/
  static const char *lbname[] = {"off","count","time"};
  int a,k;
  fprintf(fp,"%svproc %d %d %d\n",pre,prm.vproc[0],prm.vproc[1],prm.vproc[2]);
  fprintf(fp,"%sucells %d %d %d\n",pre,prm.ucells[0],prm.ucells[1],prm.ucells[2]);
  fprintf(fp,"%sbox %.10g %.10g %.10g\n",pre,Lbox[0],Lbox[1],Lbox[2]);
  fprintf(fp,"%sdensity %.10g\n",pre,prm.density);
  fprintf(fp,"%sinit_temp %.10g\n",pre,prm.init_temp);
  fprintf(fp,"%sdt %.10g\n",pre,prm.dt);
  fprintf(fp,"%ssteps %d\n",pre,prm.steps);
  fprintf(fp,"%sstep_avg %d\n",pre,prm.step_avg);
  fprintf(fp,"%sslab_frac %.10g\n",pre,prm.slab_frac);
  fprintf(fp,"%sinit_mode %s\n",pre,prm.init_mode==INIT_PMD ? "pmd" : "global");
  fprintf(fp,"%sseed %lu\n",pre,prm.seed);
  fprintf(fp,"%swall_jitter %.10g\n",pre,prm.wall_jitter);
  fprintf(fp,"%swall_seed %lu\n",pre,prm.wall_seed);
  fprintf(fp,"%slb_mode %s\n",pre,lbname[prm.lb_mode]);
  fprintf(fp,"%slb_every %d\n",pre,prm.lb_every);
  fprintf(fp,"%slb_axes %s%s%s\n",pre,prm.lb_axis[0]?"x":"",
          prm.lb_axis[1]?"y":"",prm.lb_axis[2]?"z":"");
  fprintf(fp,"%slb_bins %d\n",pre,prm.lb_bins);
  fprintf(fp,"%slb_initial %d\n",pre,prm.lb_initial);
  fprintf(fp,"%slb_alpha %.10g\n",pre,prm.lb_alpha);
  fprintf(fp,"%slb_smooth %.10g\n",pre,prm.lb_smooth);
  fprintf(fp,"%slb_min_width %.10g\n",pre,prm.lb_min_width);
  fprintf(fp,"%snglob %d\n",pre,nglob);
  for (a=0; a<3; a++) {
    fprintf(fp,"%swalls_%c",pre,"xyz"[a]);
    for (k=0; k<=vproc[a]; k++) fprintf(fp," %.10g",wall[a][k]);
    fprintf(fp,"\n");
  }
}

/*--------------------------------------------------------------------*/
void output_open(void) {
/*--------------------------------------------------------------------*/
  int a,k;
  char msg[MAXPATH+64];
  if (sid != 0) return;
  print_params(stdout,"# ");
  if (prm.csv[0]) {
    fcsv = fopen(prm.csv,"w");
    if (!fcsv) { snprintf(msg,sizeof msg,"cannot open %s",prm.csv); die(msg); }
    print_params(fcsv,"# ");
    fprintf(fcsv,"step,time,wall_s,ke,pe,te,temp,nglob,"
                 "tforce_max,tforce_avg,tcopy_max,tmove_max,trebal_max,"
                 "nrebal,mig_passes,lambda,lambda_atoms,nmax,nmin");
    for (a=0; a<3; a++)
      if (vproc[a] > 1)
        for (k=1; k<vproc[a]; k++) fprintf(fcsv,",w%c%d","xyz"[a],k);
    fprintf(fcsv,"\n");
  }
  if (prm.rank_csv[0]) {
    frank = fopen(prm.rank_csv,"w");
    if (!frank) { snprintf(msg,sizeof msg,"cannot open %s",prm.rank_csv); die(msg); }
    fprintf(frank,"step,rank,n,tforce,lo_x,lo_y,lo_z,w_x,w_y,w_z\n");
  }
  if (prm.profile_csv[0]) {
    fprof = fopen(prm.profile_csv,"w");
    if (!fprof) { snprintf(msg,sizeof msg,"cannot open %s",prm.profile_csv); die(msg); }
    fprintf(fprof,"# x-density profile: atoms per bin, %d bins over [0,%.10g)\nstep",
            prm.profile_bins,Lbox[0]);
    for (k=0; k<prm.profile_bins; k++) fprintf(fprof,",b%d",k);
    fprintf(fprof,"\n");
  }
}

/*--------------------------------------------------------------------*/
void output_record(void) {
/*----------------------------------------------------------------------
Called every step_avg steps (from eval_props) on all ranks.  Reduces the
window timers, checks exact atom-count conservation, writes one CSV row
on rank 0 and resets the window timers.
lambda       = max/avg of the force-computation time over ranks;
lambda_atoms = max/avg of the resident-atom count.
----------------------------------------------------------------------*/
  double loc[6],mx[6],sm[6],mn,lambda,lambda_atoms,wall_s,*all = NULL;
  double row[8];
  int a,k,p,ng;
  char msg[128];

  loc[0] = t_force_win; loc[1] = t_copy_win; loc[2] = t_move_win;
  loc[3] = t_rebal_win; loc[4] = (double)n; loc[5] = -(double)n;
  MPI_Allreduce(loc,mx,6,MPI_DOUBLE,MPI_MAX,MPI_COMM_WORLD);
  MPI_Allreduce(loc,sm,6,MPI_DOUBLE,MPI_SUM,MPI_COMM_WORLD);
  mn = -mx[5];
  ng = (int)(sm[4] + 0.5);
  if (ng != nglob) {
    snprintf(msg,sizeof msg,"atom count not conserved: %d != %d",ng,nglob);
    die(msg);
  }
  lambda = (sm[0] > 0.0) ? mx[0]/(sm[0]/nproc) : 1.0;
  lambda_atoms = mx[4]/(sm[4]/nproc);
  wall_s = MPI_Wtime() - t_start;

  if (prm.rank_csv[0]) {
    row[0] = (double)n; row[1] = t_force_win;
    for (a=0; a<3; a++) { row[2+a] = lo[a]; row[5+a] = al[a]; }
    if (sid == 0) all = malloc(sizeof(double)*8*(size_t)nproc);
    MPI_Gather(row,8,MPI_DOUBLE,all,8,MPI_DOUBLE,0,MPI_COMM_WORLD);
    if (sid == 0) {
      for (p=0; p<nproc; p++)
        fprintf(frank,"%d,%d,%d,%.6e,%.8g,%.8g,%.8g,%.8g,%.8g,%.8g\n",
                stepCount,p,(int)all[8*p],all[8*p+1],all[8*p+2],all[8*p+3],
                all[8*p+4],all[8*p+5],all[8*p+6],all[8*p+7]);
      free(all);
    }
  }

  if (sid == 0 && fcsv) {
    fprintf(fcsv,"%d,%.6f,%.6f,%.15e,%.15e,%.15e,%.15e,%d,"
                 "%.6e,%.6e,%.6e,%.6e,%.6e,%d,%d,%.6f,%.6f,%d,%d",
            stepCount,stepCount*prm.dt,wall_s,kinEnergy,potEnergy,totEnergy,
            temperature,ng,mx[0],sm[0]/nproc,mx[1],mx[2],mx[3],n_rebal,mig_passes,
            lambda,lambda_atoms,(int)mx[4],(int)mn);
    for (a=0; a<3; a++)
      if (vproc[a] > 1)
        for (k=1; k<vproc[a]; k++) fprintf(fcsv,",%.10g",wall[a][k]);
    fprintf(fcsv,"\n");
    fflush(fcsv);
  }

  if (prm.profile_csv[0]) {
    double *hx = calloc((size_t)prm.profile_bins,sizeof(double));
    double *gx = calloc((size_t)prm.profile_bins,sizeof(double));
    if (!hx || !gx) die("out of memory (profile)");
    for (int i=0; i<n; i++) {
      int b = (int)((lo[0]+r[i][0])/Lbox[0]*prm.profile_bins);
      if (b < 0) b = 0; else if (b >= prm.profile_bins) b = prm.profile_bins-1;
      hx[b] += 1.0;
    }
    MPI_Reduce(hx,gx,prm.profile_bins,MPI_DOUBLE,MPI_SUM,0,MPI_COMM_WORLD);
    if (sid == 0) {
      fprintf(fprof,"%d",stepCount);
      for (k=0; k<prm.profile_bins; k++) fprintf(fprof,",%d",(int)gx[k]);
      fprintf(fprof,"\n");
      fflush(fprof);
    }
    free(hx); free(gx);
  }

  t_force_win = t_copy_win = t_move_win = t_rebal_win = 0.0;
}

/*--------------------------------------------------------------------*/
void dump_xyz(void) {
/*----------------------------------------------------------------------
Extended-XYZ frame <dump_prefix>_<step>.xyz written by rank 0: GLOBAL
coordinates of all atoms plus the owner rank, with the box and the
current walls in the comment line (readable by OVITO and ASE).
----------------------------------------------------------------------*/
  int i,a,p,k,ntot,*cnt = NULL,*dis = NULL;
  double *buf,*all = NULL;
  char fname[MAXPATH+32];
  FILE *fp;

  buf = malloc(sizeof(double)*3*(size_t)(n > 0 ? n : 1));
  if (!buf) die("out of memory (dump)");
  for (i=0; i<n; i++) for (a=0; a<3; a++) buf[3*i+a] = lo[a] + r[i][a];
  if (sid == 0) {
    cnt = malloc(sizeof(int)*(size_t)nproc);
    dis = malloc(sizeof(int)*(size_t)nproc);
  }
  k = 3*n;
  MPI_Gather(&k,1,MPI_INT,cnt,1,MPI_INT,0,MPI_COMM_WORLD);
  if (sid == 0) {
    for (ntot=0, p=0; p<nproc; p++) { dis[p] = ntot; ntot += cnt[p]; }
    all = malloc(sizeof(double)*(size_t)(ntot > 0 ? ntot : 1));
    if (!all) die("out of memory (dump)");
  }
  MPI_Gatherv(buf,k,MPI_DOUBLE,all,cnt,dis,MPI_DOUBLE,0,MPI_COMM_WORLD);
  if (sid == 0) {
    snprintf(fname,sizeof fname,"%s_%07d.xyz",
             prm.dump_prefix[0] ? prm.dump_prefix : "dump",stepCount);
    fp = fopen(fname,"w");
    if (!fp) die("cannot open dump file");
    fprintf(fp,"%d\nLattice=\"%.6f 0 0 0 %.6f 0 0 0 %.6f\" "
               "Properties=species:S:1:pos:R:3:rank:I:1 Time=%.4f Step=%d",
            nglob,Lbox[0],Lbox[1],Lbox[2],stepCount*prm.dt,stepCount);
    for (a=0; a<3; a++) {
      fprintf(fp," walls_%c=\"",'x'+a);
      for (k=0; k<=vproc[a]; k++) fprintf(fp,k ? " %.6f" : "%.6f",wall[a][k]);
      fprintf(fp,"\"");
    }
    fprintf(fp,"\n");
    for (p=0; p<nproc; p++)
      for (i=dis[p]/3; i<(dis[p]+cnt[p])/3; i++)
        fprintf(fp,"Ar %.5f %.5f %.5f %d\n",all[3*i],all[3*i+1],all[3*i+2],p);
    fclose(fp);
    free(all); free(cnt); free(dis);
  }
  free(buf);
}

/*--------------------------------------------------------------------*/
void output_close(void) {
/*--------------------------------------------------------------------*/
  if (fcsv) {
    fprintf(fcsv,"# cpu %.6e comt %.6e comt_copy %.6e comt_move %.6e "
                 "t_rebal_total %.6e n_rebal %d mig_passes %d total_s %.6e\n",
            cpu,comt,comt_copy,comt_move,t_rebal_total,n_rebal,mig_passes,
            MPI_Wtime()-t_prog0);
    fclose(fcsv);
  }
  if (frank) fclose(frank);
  if (fprof) fclose(fprof);
  fcsv = frank = fprof = NULL;
}
