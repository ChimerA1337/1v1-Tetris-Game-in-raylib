// W-252: tune63 - learns the "6-3 Learned" bot's feature weights with CMA-ES.
// Headless, no window, no audio. Build and run with tools/tune63.sh; the
// beginner's guide is tools/TUNE63.md.
//
//   tune63 [train] [--gens G] [--pop L] [--seeds N] [--pieces P] [--val-seeds V]
//          [--val-every K] [--jobs J] [--lookahead D] [--sigma S] [--init FILE]
//          [--rng SEED] [--resume] [--out DIR]
//   tune63 compare [--seeds N] [--pieces P] [--lookahead D] [--jobs J] SPEC...
//          SPEC = "stacker" (the hand-written 6-3 Stacker) or a weights file
//
// Fitness of one game (no garbage, character None, no mistakes, no speed cap;
// P = the --pieces target, T = Tetrises, B = lines cleared by non-Tetris clears,
// n = pieces actually placed, dead = 1 when the bot topped out):
//     fitness = 100 * (T - 0.25 * B) / P  +  5 * n / P  -  20 * dead
// i.e. Tetrises per 100 pieces, a quarter Tetris lost per burned line, up to 5
// points for surviving, and a 20-point penalty for topping out. A weight
// vector's fitness is the mean over the seeds.
//
// Seeds: training uses fresh seeds every generation (all candidates of one
// generation share them: "common random numbers"); validation uses one fixed
// held-out set; compare uses a third set that neither ever sees.
//
// Parallelism is fork()-based: the bot code keeps per-search state in globals
// (bot.c g_ctx/g_placed, botplan.c g_bfs, feat63.c's active weights), so it is
// not thread-safe, but separate processes are.
#include "model/gameState.h"
#include "model/bot.h"
#include "model/feat63.h"
#include "model/tetorisuLogic.h"
#include "model/replay.h"
#include "model/minos.h"
#include "view/preview.h"
#include "shared/definitions.h"
#include <errno.h>
#include <math.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <unistd.h>

#define N F63_COUNT
#define MAX_POP 128
#define MAX_JOBS 64
#define TRAIN_SEED_BASE 1000000u
#define VAL_SEED_BASE 500000u
#define TEST_SEED_BASE 2000000u

static FILE *g_out;
static volatile sig_atomic_t g_stop;
static void onSignal(int sig) { (void)sig; g_stop = 1; }
static double now(void) {
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return tv.tv_sec + tv.tv_usec * 1e-6;
}

// ---------------------------------------------------------------------------
// One game.
typedef struct { int pieces, tetrises, burnLines, burnClears, sent, dead; } GameOut;
#define PRESET_LEARNED -1
static void seedGame(GameState *gs, unsigned seed) {
    resetGame(gs);
    replaySeedBags(gs, seed);
    freeMino(gs->mino);
    freeMino(gs->ghostMino);
    gs->mino = NULL;
    gs->ghostMino = NULL;
    spawnMinoNoDelete(gs);
    spawnGhostMinoNoDelete(gs);
    updatePreviewCol(gs->previewCol, gs->bags);
    gs->countdown = 0;
}
static GameOut playGame(int preset, const double *w, unsigned seed, int pieces, int lookahead) {
    if (w != NULL) feat63SetActiveWeights(w);
    GameState *gs = createGameState();
    gs->botMode = 2;
    applyBotPreset(gs, preset == PRESET_LEARNED ? BOT_PRESET_SIX_THREE_LEARNED : preset);
    BotWeights bw = gs->botWeights;
    bw.lookahead = lookahead;
    bw.allowHold = 1;
    bw.mistakeRate = 0;
    bw.garbageReaction = 0;
    bw.ignoreStamina = 1;
    bw.staminaPace = 0;
    bw.thinkJitter = 0;
    bw.pps = 1000.0f;
    configureBotState(gs, &bw, 0);
    seedGame(gs, seed);
    srand(seed * 2654435761u + 7u);
    GameOut r;
    memset(&r, 0, sizeof(r));
    int guard = 0;
    while (gs->piecesPlaced < pieces && !gs->dead && guard++ < 4 * pieces) {
        int before = gs->linesCleared;
        botTickAuto(gs);
        int d = gs->linesCleared - before;
        if (d == 4) r.tetrises++;
        else if (d > 0) { r.burnLines += d; r.burnClears++; }
    }
    r.pieces = gs->piecesPlaced;
    r.sent = gs->linesSent;
    r.dead = gs->dead;
    freeGameState(gs);
    return r;
}
static double gameFitness(const GameOut *g, int pieces) {
    return 100.0 * (g->tetrises - 0.25 * g->burnLines) / pieces + 5.0 * g->pieces / pieces - 20.0 * g->dead;
}

// ---------------------------------------------------------------------------
// Parallel evaluation: tasks (candidate, seed) are dealt round-robin to forked
// workers, which stream results back through pipes.
typedef struct { int task; GameOut g; } TaskResult;
typedef struct {
    int preset;               // PRESET_LEARNED or a bot preset
    double w[N];
} Candidate;
// Returns false when interrupted. out[t] for task t = c * nseeds + s.
static bool evaluate(const Candidate *cands, int ncand, const unsigned *seeds, int nseeds, int pieces,
                     int lookahead, int jobs, GameOut *out) {
    int total = ncand * nseeds;
    if (jobs > total) jobs = total;
    if (jobs < 1) jobs = 1;
    int fds[MAX_JOBS][2];
    pid_t pids[MAX_JOBS];
    fflush(NULL);
    for (int j = 0; j < jobs; j++) {
        if (pipe(fds[j]) != 0) { perror("pipe"); exit(1); }
        pids[j] = fork();
        if (pids[j] < 0) { perror("fork"); exit(1); }
        if (pids[j] == 0) {
            signal(SIGINT, SIG_DFL);
            signal(SIGTERM, SIG_DFL);
            close(fds[j][0]);
            for (int k = j; k < total; k += jobs) {
                int c = k / nseeds, s = k % nseeds;
                TaskResult r = { k, playGame(cands[c].preset, cands[c].preset == PRESET_LEARNED ? cands[c].w : NULL,
                                             seeds[s], pieces, lookahead) };
                if (write(fds[j][1], &r, sizeof(r)) != (ssize_t)sizeof(r)) _exit(2);
            }
            _exit(0);
        }
        close(fds[j][1]);
    }
    int got = 0;
    for (int j = 0; j < jobs; j++) {
        TaskResult r;
        for (;;) {
            ssize_t n = read(fds[j][0], &r, sizeof(r));
            if (n < 0 && errno == EINTR) { if (g_stop) break; continue; }
            if (n != (ssize_t)sizeof(r)) break;
            out[r.task] = r.g;
            got++;
        }
        if (g_stop) break;
    }
    if (g_stop) for (int j = 0; j < jobs; j++) kill(pids[j], SIGTERM);
    for (int j = 0; j < jobs; j++) { close(fds[j][0]); waitpid(pids[j], NULL, 0); }
    return !g_stop && got == total;
}
static void meanFitness(const GameOut *out, int ncand, int nseeds, int pieces, double *fit) {
    for (int c = 0; c < ncand; c++) {
        double s = 0;
        for (int k = 0; k < nseeds; k++) s += gameFitness(&out[c * nseeds + k], pieces);
        fit[c] = s / nseeds;
    }
}

// ---------------------------------------------------------------------------
// Random numbers (splitmix64 + Box-Muller), saved in the checkpoint.
static unsigned long long g_rng = 0x9E3779B97F4A7C15ull;
static double rnd01(void) {
    unsigned long long z = (g_rng += 0x9E3779B97F4A7C15ull);
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
    z ^= z >> 31;
    return ((z >> 11) + 0.5) * (1.0 / 9007199254740992.0);
}
static double gauss(void) {
    double u = rnd01(), v = rnd01();
    return sqrt(-2.0 * log(u)) * cos(2.0 * M_PI * v);
}

// Symmetric eigen-decomposition by cyclic Jacobi rotations: A = V diag(d) V^T.
static void jacobiEigen(const double A[N][N], double V[N][N], double d[N]) {
    double a[N][N];
    memcpy(a, A, sizeof(a));
    for (int i = 0; i < N; i++)
        for (int j = 0; j < N; j++) V[i][j] = i == j;
    for (int sweep = 0; sweep < 100; sweep++) {
        double off = 0;
        for (int i = 0; i < N; i++)
            for (int j = i + 1; j < N; j++) off += a[i][j] * a[i][j];
        if (off < 1e-22) break;
        for (int p = 0; p < N; p++)
            for (int q = p + 1; q < N; q++) {
                if (fabs(a[p][q]) < 1e-300) continue;
                double theta = (a[q][q] - a[p][p]) / (2.0 * a[p][q]);
                double t = (theta >= 0 ? 1.0 : -1.0) / (fabs(theta) + sqrt(theta * theta + 1.0));
                double c = 1.0 / sqrt(t * t + 1.0), s = t * c;
                for (int k = 0; k < N; k++) {   // A <- A J (columns p, q)
                    double akp = a[k][p], akq = a[k][q];
                    a[k][p] = c * akp - s * akq;
                    a[k][q] = s * akp + c * akq;
                }
                for (int k = 0; k < N; k++) {   // A <- J^T A (rows p, q)
                    double apk = a[p][k], aqk = a[q][k];
                    a[p][k] = c * apk - s * aqk;
                    a[q][k] = s * apk + c * aqk;
                }
                for (int k = 0; k < N; k++) {
                    double vkp = V[k][p], vkq = V[k][q];
                    V[k][p] = c * vkp - s * vkq;
                    V[k][q] = s * vkp + c * vkq;
                }
            }
    }
    for (int i = 0; i < N; i++) d[i] = a[i][i];
}

// ---------------------------------------------------------------------------
// CMA-ES state ((mu/mu_w, lambda)-CMA-ES, Hansen's tutorial notation). The
// search runs in scaled units: weight_i = scale_i * x_i, so every coordinate
// starts around +-1 whatever its natural size.
typedef struct {
    int gen, lambda, mu;
    long evals;
    double sigma;
    double xmean[N], pc[N], ps[N], C[N][N], B[N][N], D[N];
    double scale[N];
    double bestTrain, bestTrainX[N];      // best single training score so far (optimistic!)
    double bestVal, bestValX[N];          // best validation score so far: the model we keep
    int bestValGen;                       // the generation that scored it
    unsigned long long rng;
    double elapsed;
} Cma;
typedef struct {
    double wts[MAX_POP], mueff, cc, cs, c1, cmu, damps, chiN;
} CmaConst;
static void cmaConstants(const Cma *s, CmaConst *k) {
    double sum = 0, sum2 = 0;
    for (int i = 0; i < s->mu; i++) { k->wts[i] = log(s->mu + 0.5) - log(i + 1.0); sum += k->wts[i]; }
    for (int i = 0; i < s->mu; i++) { k->wts[i] /= sum; sum2 += k->wts[i] * k->wts[i]; }
    k->mueff = 1.0 / sum2;
    double n = N;
    k->cc = (4 + k->mueff / n) / (n + 4 + 2 * k->mueff / n);
    k->cs = (k->mueff + 2) / (n + k->mueff + 5);
    k->c1 = 2 / ((n + 1.3) * (n + 1.3) + k->mueff);
    k->cmu = 2 * (k->mueff - 2 + 1 / k->mueff) / ((n + 2) * (n + 2) + k->mueff);
    if (k->cmu > 1 - k->c1) k->cmu = 1 - k->c1;
    double r = sqrt((k->mueff - 1) / (n + 1)) - 1;
    k->damps = 1 + 2 * (r > 0 ? r : 0) + k->cs;
    k->chiN = sqrt(n) * (1 - 1 / (4 * n) + 1 / (21 * n * n));
}
static void cmaInit(Cma *s, const double w0[N], int lambda, double sigma0) {
    memset(s, 0, sizeof(*s));
    s->lambda = lambda;
    s->mu = lambda / 2;
    s->sigma = sigma0;
    for (int i = 0; i < N; i++) {
        s->scale[i] = fabs(w0[i]) > 0.5 ? fabs(w0[i]) : 0.5;
        s->xmean[i] = w0[i] / s->scale[i];
        s->C[i][i] = s->B[i][i] = s->D[i] = 1.0;
    }
    s->bestTrain = s->bestVal = -1e18;
}
static void toWeights(const Cma *s, const double x[N], double w[N]) {
    for (int i = 0; i < N; i++) w[i] = s->scale[i] * x[i];
}
static void cmaSample(const Cma *s, double X[][N]) {
    for (int k = 0; k < s->lambda; k++) {
        double z[N];
        for (int i = 0; i < N; i++) z[i] = gauss() * s->D[i];
        for (int i = 0; i < N; i++) {
            double y = 0;
            for (int j = 0; j < N; j++) y += s->B[i][j] * z[j];
            X[k][i] = s->xmean[i] + s->sigma * y;
        }
    }
}
// fit[k] for X[k]; higher is better.
static void cmaUpdate(Cma *s, double X[][N], const double *fit) {
    CmaConst k;
    cmaConstants(s, &k);
    int idx[MAX_POP];
    for (int i = 0; i < s->lambda; i++) idx[i] = i;
    for (int i = 1; i < s->lambda; i++)
        for (int j = i; j > 0 && fit[idx[j]] > fit[idx[j - 1]]; j--) { int t = idx[j]; idx[j] = idx[j - 1]; idx[j - 1] = t; }
    double xold[N], yw[N];
    memcpy(xold, s->xmean, sizeof(xold));
    for (int i = 0; i < N; i++) {
        s->xmean[i] = 0;
        for (int m = 0; m < s->mu; m++) s->xmean[i] += k.wts[m] * X[idx[m]][i];
        yw[i] = (s->xmean[i] - xold[i]) / s->sigma;
    }
    s->evals += s->lambda;
    // C^-1/2 yw = B diag(1/D) B^T yw
    double t1[N], invsq[N];
    for (int i = 0; i < N; i++) {
        t1[i] = 0;
        for (int j = 0; j < N; j++) t1[i] += s->B[j][i] * yw[j];
        t1[i] /= s->D[i];
    }
    for (int i = 0; i < N; i++) {
        invsq[i] = 0;
        for (int j = 0; j < N; j++) invsq[i] += s->B[i][j] * t1[j];
    }
    double psn = 0;
    for (int i = 0; i < N; i++) {
        s->ps[i] = (1 - k.cs) * s->ps[i] + sqrt(k.cs * (2 - k.cs) * k.mueff) * invsq[i];
        psn += s->ps[i] * s->ps[i];
    }
    psn = sqrt(psn);
    double gensDone = (double)s->evals / s->lambda;
    bool hsig = psn / sqrt(1 - pow(1 - k.cs, 2 * gensDone)) / k.chiN < 1.4 + 2.0 / (N + 1);
    for (int i = 0; i < N; i++)
        s->pc[i] = (1 - k.cc) * s->pc[i] + (hsig ? sqrt(k.cc * (2 - k.cc) * k.mueff) : 0.0) * yw[i];
    for (int i = 0; i < N; i++)
        for (int j = 0; j <= i; j++) {
            double rankMu = 0;
            for (int m = 0; m < s->mu; m++) {
                const double *x = X[idx[m]];
                rankMu += k.wts[m] * ((x[i] - xold[i]) / s->sigma) * ((x[j] - xold[j]) / s->sigma);
            }
            double c = (1 - k.c1 - k.cmu) * s->C[i][j]
                     + k.c1 * (s->pc[i] * s->pc[j] + (hsig ? 0.0 : k.cc * (2 - k.cc) * s->C[i][j]))
                     + k.cmu * rankMu;
            s->C[i][j] = s->C[j][i] = c;
        }
    s->sigma *= exp((k.cs / k.damps) * (psn / k.chiN - 1));
    if (s->sigma > 5) s->sigma = 5;
    double d2[N];
    jacobiEigen((const double (*)[N])s->C, s->B, d2);
    for (int i = 0; i < N; i++) s->D[i] = sqrt(d2[i] > 1e-20 ? d2[i] : 1e-20);
}

// ---------------------------------------------------------------------------
// Checkpoint: plain text, written to a temp file and renamed (never half-written).
static bool saveCheckpoint(const char *path, const Cma *s) {
    char tmp[600];
    snprintf(tmp, sizeof(tmp), "%s.tmp", path);
    FILE *f = fopen(tmp, "w");
    if (!f) return false;
    fprintf(f, "tune63-checkpoint 1\n%d %d %d %ld %.17g %llu %.17g %.17g %.17g\n", s->gen, s->lambda, s->mu,
            s->evals, s->sigma, s->rng, s->elapsed, s->bestTrain, s->bestVal);
    const double *vecs[] = { s->xmean, s->pc, s->ps, s->D, s->scale, s->bestTrainX, s->bestValX };
    for (size_t v = 0; v < sizeof(vecs) / sizeof(vecs[0]); v++) {
        for (int i = 0; i < N; i++) fprintf(f, "%.17g ", vecs[v][i]);
        fprintf(f, "\n");
    }
    for (int i = 0; i < N; i++) { for (int j = 0; j < N; j++) fprintf(f, "%.17g ", s->C[i][j]); fprintf(f, "\n"); }
    for (int i = 0; i < N; i++) { for (int j = 0; j < N; j++) fprintf(f, "%.17g ", s->B[i][j]); fprintf(f, "\n"); }
    fprintf(f, "%d\n", s->bestValGen);
    bool ok = fclose(f) == 0;
    return ok && rename(tmp, path) == 0;
}
static bool loadCheckpoint(const char *path, Cma *s) {
    FILE *f = fopen(path, "r");
    if (!f) return false;
    memset(s, 0, sizeof(*s));
    int version = 0;
    bool ok = fscanf(f, "tune63-checkpoint %d", &version) == 1 && version == 1 &&
              fscanf(f, "%d %d %d %ld %lg %llu %lg %lg %lg", &s->gen, &s->lambda, &s->mu, &s->evals, &s->sigma,
                     &s->rng, &s->elapsed, &s->bestTrain, &s->bestVal) == 9;
    double *vecs[] = { s->xmean, s->pc, s->ps, s->D, s->scale, s->bestTrainX, s->bestValX };
    for (size_t v = 0; ok && v < sizeof(vecs) / sizeof(vecs[0]); v++)
        for (int i = 0; ok && i < N; i++) ok = fscanf(f, "%lg", &vecs[v][i]) == 1;
    for (int i = 0; ok && i < N; i++) for (int j = 0; ok && j < N; j++) ok = fscanf(f, "%lg", &s->C[i][j]) == 1;
    for (int i = 0; ok && i < N; i++) for (int j = 0; ok && j < N; j++) ok = fscanf(f, "%lg", &s->B[i][j]) == 1;
    if (ok && fscanf(f, "%d", &s->bestValGen) != 1) s->bestValGen = s->gen;   // older checkpoints
    fclose(f);
    return ok && s->lambda >= 2 && s->lambda <= MAX_POP;
}

// ---------------------------------------------------------------------------
typedef struct {
    int gens, pop, seeds, pieces, valSeeds, valEvery, jobs, lookahead, resume;
    double sigma;
    unsigned long long rngSeed;
    const char *out, *init;
} Opts;
static void weightsHeader(char *buf, size_t n, const char *what, int gen, const Cma *s, const Opts *o, double score) {
    snprintf(buf, n, "6-3 Learned weights (tools/tune63): %s\n"
             "from generation %d, score %.3f, pop %d, %d train seeds x %d pieces, lookahead %d\n"
             "one \"name value\" per line; see tools/TUNE63.md for what each feature means",
             what, gen, score, s->lambda, o->seeds, o->pieces, o->lookahead);
}
static int train(const Opts *o) {
    char ckpt[512], csv[512], meanPath[512], bestPath[512];
    snprintf(ckpt, sizeof(ckpt), "%s/tune63_checkpoint.txt", o->out);
    snprintf(csv, sizeof(csv), "%s/tune63_log.csv", o->out);
    snprintf(meanPath, sizeof(meanPath), "%s/tune63_mean.txt", o->out);
    snprintf(bestPath, sizeof(bestPath), "%s/tune63_best.txt", o->out);
    char dir[512];
    snprintf(dir, sizeof(dir), "%s", o->out);
    for (char *p = dir + 1; *p; p++)
        if (*p == '/') { *p = '\0'; mkdir(dir, 0755); *p = '/'; }
    mkdir(dir, 0755);
    Cma s;
    if (o->resume && loadCheckpoint(ckpt, &s)) {
        g_rng = s.rng;
        fprintf(g_out, "resumed %s at generation %d (sigma %.3f)\n", ckpt, s.gen, s.sigma);
    } else {
        if (o->resume) fprintf(g_out, "no usable checkpoint at %s; starting fresh\n", ckpt);
        double w0[N];
        feat63DefaultWeights(w0);
        if (o->init) {
            if (feat63LoadWeights(o->init, w0) < 0) { fprintf(stderr, "cannot read %s\n", o->init); return 1; }
        } else {
            feat63LoadWeights(F63_WEIGHTS_PATH, w0);
        }
        g_rng = o->rngSeed;
        cmaInit(&s, w0, o->pop, o->sigma);
        FILE *f = fopen(csv, "w");
        if (!f) { perror(csv); return 1; }
        fprintf(f, "generation,elapsed_s,best_train,mean_train,center_train,validation,val_best_train,sigma");
        for (int i = 0; i < N; i++) fprintf(f, ",%s", feat63Name(i));
        fprintf(f, "\n");
        fclose(f);
    }
    static double X[MAX_POP + 2][N];
    static Candidate cands[MAX_POP + 2];
    unsigned seeds[512], vseeds[512];
    int nseeds = o->seeds > 512 ? 512 : o->seeds, nval = o->valSeeds > 512 ? 512 : o->valSeeds;
    for (int k = 0; k < nval; k++) vseeds[k] = VAL_SEED_BASE + (unsigned)k * 7u;
    GameOut *out = malloc(sizeof(GameOut) * (MAX_POP + 2) * (nseeds > nval ? nseeds : nval));
    fprintf(g_out, "training %d dims, pop %d, %d seeds x %d pieces per candidate, validation %d seeds every %d gens, "
                   "lookahead %d, %d jobs -> %s\n", N, s.lambda, nseeds, o->pieces, nval, o->valEvery, o->lookahead,
            o->jobs, o->out);
    int target = s.gen + o->gens;   // --gens counts the generations of this run, resumed or not
    while (s.gen < target && !g_stop) {
        double t0 = now();
        g_rng = s.rng ? s.rng : g_rng;
        cmaSample(&s, X);
        memcpy(X[s.lambda], s.xmean, sizeof(X[0]));     // the centre, scored on the same seeds
        int ncand = s.lambda + 1;
        for (int c = 0; c < ncand; c++) { cands[c].preset = PRESET_LEARNED; toWeights(&s, X[c], cands[c].w); }
        for (int k = 0; k < nseeds; k++) seeds[k] = TRAIN_SEED_BASE + (unsigned)(s.gen * nseeds + k) * 13u;
        if (!evaluate(cands, ncand, seeds, nseeds, o->pieces, o->lookahead, o->jobs, out)) break;
        double fit[MAX_POP + 2];
        meanFitness(out, ncand, nseeds, o->pieces, fit);
        int bi = 0;
        double popMean = 0;
        for (int c = 0; c < s.lambda; c++) { popMean += fit[c] / s.lambda; if (fit[c] > fit[bi]) bi = c; }
        double centreTrain = fit[s.lambda];
        Cma next = s;
        if (fit[bi] > next.bestTrain) { next.bestTrain = fit[bi]; memcpy(next.bestTrainX, X[bi], sizeof(X[0])); }
        cmaUpdate(&next, X, fit);
        next.gen = s.gen + 1;
        next.rng = g_rng;
        // Validation: the new centre and the best-scoring candidate so far, on
        // the fixed held-out seeds.
        double val = NAN, valBest = NAN;
        if (next.gen % o->valEvery == 0 || next.gen == 1 || next.gen == target) {
            Candidate vc[2];
            vc[0].preset = vc[1].preset = PRESET_LEARNED;
            toWeights(&next, next.xmean, vc[0].w);
            toWeights(&next, next.bestTrainX, vc[1].w);
            if (!evaluate(vc, 2, vseeds, nval, o->pieces, o->lookahead, o->jobs, out)) break;
            double vf[2];
            meanFitness(out, 2, nval, o->pieces, vf);
            val = vf[0];
            valBest = vf[1];
            for (int v = 0; v < 2; v++)
                if (vf[v] > next.bestVal) {
                    next.bestVal = vf[v];
                    next.bestValGen = next.gen;
                    memcpy(next.bestValX, v == 0 ? next.xmean : next.bestTrainX, sizeof(X[0]));
                }
        }
        if (g_stop) break;
        double dt = now() - t0;
        next.elapsed = s.elapsed + dt;
        s = next;
        // Outputs for this generation, then the checkpoint (resume restarts after it).
        FILE *f = fopen(csv, "a");
        if (f) {
            fprintf(f, "%d,%.1f,%.4f,%.4f,%.4f,", s.gen, s.elapsed, fit[bi], popMean, centreTrain);
            if (isnan(val)) fprintf(f, ",,"); else fprintf(f, "%.4f,%.4f,", val, valBest);
            fprintf(f, "%.5f", s.sigma);
            double w[N];
            toWeights(&s, s.xmean, w);
            for (int i = 0; i < N; i++) fprintf(f, ",%.5f", w[i]);
            fprintf(f, "\n");
            fclose(f);
        }
        char header[512];
        double w[N];
        toWeights(&s, s.xmean, w);
        weightsHeader(header, sizeof(header), "current CMA-ES mean (train-seed score)", s.gen, &s, o, centreTrain);
        feat63SaveWeights(meanPath, w, header);
        if (s.bestVal > -1e17) {
            toWeights(&s, s.bestValX, w);
            weightsHeader(header, sizeof(header), "best validation score so far", s.bestValGen, &s, o, s.bestVal);
            feat63SaveWeights(bestPath, w, header);
        }
        saveCheckpoint(ckpt, &s);
        fprintf(g_out, "gen %3d | train best %6.2f  pop mean %6.2f  centre %6.2f", s.gen, fit[bi], popMean, centreTrain);
        if (!isnan(val)) fprintf(g_out, " | validation centre %6.2f  best-train %6.2f", val, valBest);
        fprintf(g_out, " | sigma %.3f | %.1f s\n", s.sigma, dt);
    }
    free(out);
    if (g_stop) {
        fprintf(g_out, "interrupted: the checkpoint after generation %d is intact; rerun with --resume to continue\n", s.gen);
        return 130;
    }
    fprintf(g_out, "done: %d generations, best validation %.3f -> %s\n", s.gen, s.bestVal, bestPath);
    return 0;
}

// ---------------------------------------------------------------------------
static int compare(const Opts *o, int nspec, char **specs) {
    Candidate *cands = calloc((size_t)nspec, sizeof(Candidate));
    for (int i = 0; i < nspec; i++) {
        if (strcmp(specs[i], "stacker") == 0) { cands[i].preset = BOT_PRESET_SIX_THREE; continue; }
        cands[i].preset = PRESET_LEARNED;
        feat63DefaultWeights(cands[i].w);
        if (feat63LoadWeights(specs[i], cands[i].w) < 0) { fprintf(stderr, "cannot read %s\n", specs[i]); return 1; }
    }
    unsigned seeds[1024];
    int ns = o->seeds > 1024 ? 1024 : o->seeds;
    for (int k = 0; k < ns; k++) seeds[k] = TEST_SEED_BASE + (unsigned)k * 11u;
    GameOut *out = malloc(sizeof(GameOut) * (size_t)nspec * ns);
    if (!evaluate(cands, nspec, seeds, ns, o->pieces, o->lookahead, o->jobs, out)) return 130;
    fprintf(g_out, "held-out test seeds: %d x %d pieces, lookahead %d, hold on, no mistakes, character None\n\n",
            ns, o->pieces, o->lookahead);
    fprintf(g_out, "| bot | tetrises/100 pieces | non-tetris clears/100 | burned lines/100 | top-outs | APP | mean pieces | fitness |\n"
                   "|---|---|---|---|---|---|---|---|\n");
    for (int i = 0; i < nspec; i++) {
        long pieces = 0, tet = 0, bc = 0, bl = 0, sent = 0, dead = 0;
        double fit = 0;
        for (int k = 0; k < ns; k++) {
            const GameOut *g = &out[i * ns + k];
            pieces += g->pieces; tet += g->tetrises; bc += g->burnClears; bl += g->burnLines;
            sent += g->sent; dead += g->dead;
            fit += gameFitness(g, o->pieces) / ns;
        }
        fprintf(g_out, "| %s | %.2f | %.2f | %.2f | %ld/%d | %.3f | %.0f | %.2f |\n", specs[i],
                100.0 * tet / pieces, 100.0 * bc / pieces, 100.0 * bl / pieces, dead, ns,
                (double)sent / pieces, (double)pieces / ns, fit);
    }
    free(out);
    free(cands);
    return 0;
}

static void usage(void) {
    fprintf(stderr, "usage: tune63 [train] [--gens G] [--pop L] [--seeds N] [--pieces P] [--val-seeds V] [--val-every K]\n"
                    "              [--jobs J] [--lookahead D] [--sigma S] [--init FILE] [--rng SEED] [--resume] [--out DIR]\n"
                    "       tune63 compare [--seeds N] [--pieces P] [--lookahead D] [--jobs J] stacker|WEIGHTS_FILE...\n");
}
int main(int argc, char **argv) {
    g_out = fdopen(dup(1), "w");
    setvbuf(g_out, NULL, _IOLBF, 0);
    if (!freopen("/dev/null", "w", stdout)) return 1;   // the game logs to stdout
    Opts o = { .gens = 50, .pop = 16, .seeds = 8, .pieces = 500, .valSeeds = 32, .valEvery = 5, .jobs = 12,
               .lookahead = 3, .sigma = 0.3, .rngSeed = 12345, .out = "tools/out" };
    int a = 1;
    bool isCompare = false;
    if (a < argc && strcmp(argv[a], "compare") == 0) { isCompare = true; a++; }
    else if (a < argc && strcmp(argv[a], "train") == 0) a++;
    if (isCompare) o.seeds = 24;
    char *specs[64];
    int nspec = 0;
    for (; a < argc; a++) {
        const char *k = argv[a];
        bool hasVal = a + 1 < argc;
        if (strcmp(k, "--resume") == 0) o.resume = 1;
        else if (strcmp(k, "--gens") == 0 && hasVal) o.gens = atoi(argv[++a]);
        else if (strcmp(k, "--pop") == 0 && hasVal) o.pop = atoi(argv[++a]);
        else if (strcmp(k, "--seeds") == 0 && hasVal) o.seeds = atoi(argv[++a]);
        else if (strcmp(k, "--pieces") == 0 && hasVal) o.pieces = atoi(argv[++a]);
        else if (strcmp(k, "--val-seeds") == 0 && hasVal) o.valSeeds = atoi(argv[++a]);
        else if (strcmp(k, "--val-every") == 0 && hasVal) o.valEvery = atoi(argv[++a]);
        else if (strcmp(k, "--jobs") == 0 && hasVal) o.jobs = atoi(argv[++a]);
        else if (strcmp(k, "--lookahead") == 0 && hasVal) o.lookahead = atoi(argv[++a]);
        else if (strcmp(k, "--sigma") == 0 && hasVal) o.sigma = atof(argv[++a]);
        else if (strcmp(k, "--init") == 0 && hasVal) o.init = argv[++a];
        else if (strcmp(k, "--rng") == 0 && hasVal) o.rngSeed = strtoull(argv[++a], NULL, 10);
        else if (strcmp(k, "--out") == 0 && hasVal) o.out = argv[++a];
        else if (isCompare && k[0] != '-' && nspec < 64) specs[nspec++] = argv[a];
        else { usage(); return 1; }
    }
    if (o.pop < 4) o.pop = 4;
    if (o.pop > MAX_POP) o.pop = MAX_POP;
    if (o.jobs < 1) o.jobs = 1;
    if (o.jobs > MAX_JOBS) o.jobs = MAX_JOBS;
    if (o.valEvery < 1) o.valEvery = 1;
    if (o.pieces < 10) o.pieces = 10;
    if (o.seeds < 1) o.seeds = 1;
    if (o.valSeeds < 1) o.valSeeds = 1;
    if (o.lookahead < 1) o.lookahead = 1;
    if (o.lookahead > 6) o.lookahead = 6;
    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = onSignal;   // no SA_RESTART: a blocking read returns EINTR
    sigaction(SIGINT, &sa, NULL);
    sigaction(SIGTERM, &sa, NULL);
    if (isCompare) {
        if (nspec == 0) { usage(); return 1; }
        return compare(&o, nspec, specs);
    }
    return train(&o);
}
