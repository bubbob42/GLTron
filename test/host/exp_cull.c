/* exp_cull.c: what the explosion's view test costs, from a dump of the
 * timedemo (gmake expdump; FS-UAE test/auto/TimedemoExpDump writes
 * DEV:Test/expdump.bin).
 *
 * The dump holds every exploding cycle model's face table once ('M': per
 * face its centre, -(radius + margin), its direction, a pad) and for every
 * drawModelExplosion call ('E') the frame, the model, the radius, the cull
 * mode (0 all drawn, 1 a test per fragment, 2 none drawn) and the planes
 * that cut the explosion -- big-endian, as the 68k wrote it.
 *
 * It replays model.c's per-fragment test in single precision and counts
 * plane evaluations: the planes in their given order, and the plane that
 * last left a fragment out tried first (model.c since opt13).  Then runs
 * of K consecutive faces of a material tested as one sphere first (out:
 * no fragment of it tested; inside every plane: all drawn untested): the
 * run's sphere is a bound, so it may only save work, never change what is
 * drawn -- checked against the per-fragment answers.
 *
 *   cc -std=gnu99 -O2 -ffp-contract=off test/host/exp_cull.c -lm -o build/exp_cull
 *   build/exp_cull build/expdump.bin [K ...]
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAXMESH 8

typedef struct {
	int nmat, total;
	long *counts;
	float *t;               /* 8 floats a face */
} MeshT;

typedef struct {
	long frame, mesh, cull, nact;
	float radius;
	float planes[6][4];
} Call;

static unsigned char *buf;
static long len, pos;

static long rd_long(void)
{
	unsigned char *p = buf + pos;
	pos += 4;
	return (long) (int) (((unsigned) p[0] << 24) | ((unsigned) p[1] << 16) |
	                     ((unsigned) p[2] << 8) | p[3]);
}

static float rd_float(void)
{
	unsigned char *p = buf + pos;
	unsigned u = ((unsigned) p[0] << 24) | ((unsigned) p[1] << 16) |
	             ((unsigned) p[2] << 8) | p[3];
	float f;
	pos += 4;
	memcpy(&f, &u, 4);
	return f;
}

int main(int argc, char **argv)
{
	MeshT mesh[MAXMESH];
	Call *calls = NULL;
	long ncalls = 0, cap = 0;
	FILE *f;
	int runs[16], nruns = 0, r, m;
	long i, j;
	long ncull[3] = { 0, 0, 0 };
	long faces = 0, culled = 0, tested = 0;
	long ev_given = 0, ev_mtf = 0;

	if(argc < 2) {
		fprintf(stderr, "usage: exp_cull <expdump.bin> [K ...]\n");
		return 2;
	}
	for(r = 2; r < argc && nruns < 16; r++)
		runs[nruns++] = atoi(argv[r]);
	if(nruns == 0) {
		runs[0] = 4; runs[1] = 8; runs[2] = 16; runs[3] = 32;
		nruns = 4;
	}
	f = fopen(argv[1], "rb");
	if(!f) {
		perror(argv[1]);
		return 2;
	}
	fseek(f, 0, SEEK_END);
	len = ftell(f);
	fseek(f, 0, SEEK_SET);
	buf = malloc(len);
	if(fread(buf, 1, len, f) != (size_t) len)
		return 2;
	fclose(f);
	memset(mesh, 0, sizeof(mesh));

	while(pos < len) {
		long kind = rd_long();
		if(kind == 'M') {
			long id = rd_long();
			MeshT *me = &mesh[id];
			me->nmat = (int) rd_long();
			me->total = (int) rd_long();
			me->counts = malloc(sizeof(long) * me->nmat);
			for(m = 0; m < me->nmat; m++)
				me->counts[m] = rd_long();
			me->t = malloc(sizeof(float) * 8 * me->total);
			for(i = 0; i < 8L * me->total; i++)
				me->t[i] = rd_float();
			printf("model %ld: %d materials, %d faces\n", id, me->nmat, me->total);
		} else if(kind == 'E') {
			Call *c;
			if(ncalls == cap) {
				cap = cap ? cap * 2 : 1024;
				calls = realloc(calls, sizeof(Call) * cap);
			}
			c = &calls[ncalls++];
			c->frame = rd_long();
			c->mesh = rd_long();
			c->cull = rd_long();
			c->radius = rd_float();
			c->nact = rd_long();
			if(c->cull == 1)
				for(i = 0; i < c->nact; i++)
					for(j = 0; j < 4; j++)
						c->planes[i][j] = rd_float();
		} else {
			fprintf(stderr, "bad record %ld at %ld\n", kind, pos - 4);
			return 2;
		}
	}

	{
		/* per run size: evaluations of run spheres, of faces in cut runs,
		   runs out / in / cut, faces skipped / drawn untested */
		long rev[16] = { 0 }, fev[16] = { 0 }, rout[16] = { 0 }, rin[16] = { 0 },
		     rcut[16] = { 0 }, fskip[16] = { 0 }, funt[16] = { 0 }, wrong[16] = { 0 };
		unsigned char *out = NULL;
		int *firstout = NULL;
		long outcap = 0;

		for(i = 0; i < ncalls; i++) {
			Call *c = &calls[i];
			MeshT *me = &mesh[c->mesh];
			long q, total = me->total;
			int order[6], k, pl;

			ncull[c->cull]++;
			faces += total;
			if(c->cull == 2) {
				culled += total;
				continue;
			}
			if(c->cull == 0)
				continue;
			if(total > outcap) {
				outcap = total;
				out = realloc(out, outcap);
				firstout = realloc(firstout, sizeof(int) * outcap);
			}
			tested += total;
			/* per face: out?, and planes evaluated in the given order */
			for(q = 0; q < total; q++) {
				const float *fd = me->t + 8 * q;
				float ox = c->radius * fd[4];
				float oy = c->radius * fd[5];
				float oz = fabsf(c->radius * fd[6]);
				float sx = fd[0] + ox, sy = fd[1] + oy, sz = fd[2] + oz;
				out[q] = 0;
				firstout[q] = (int) c->nact;
				for(pl = 0; pl < c->nact; pl++)
					if(c->planes[pl][0] * sx + c->planes[pl][1] * sy +
					   c->planes[pl][2] * sz + c->planes[pl][3] < fd[3]) {
						out[q] = 1;
						firstout[q] = pl + 1;
						break;
					}
				culled += out[q];
				ev_given += firstout[q];
			}
			/* the last plane that said out goes first (model.c) */
			for(k = 0; k < c->nact; k++)
				order[k] = k;
			for(q = 0; q < total; q++) {
				const float *fd = me->t + 8 * q;
				float ox = c->radius * fd[4];
				float oy = c->radius * fd[5];
				float oz = fabsf(c->radius * fd[6]);
				float sx = fd[0] + ox, sy = fd[1] + oy, sz = fd[2] + oz;
				for(k = 0; k < c->nact; k++) {
					pl = order[k];
					ev_mtf++;
					if(c->planes[pl][0] * sx + c->planes[pl][1] * sy +
					   c->planes[pl][2] * sz + c->planes[pl][3] < fd[3]) {
						if(k > 0) {
							int t = order[0];
							order[0] = order[k];
							order[k] = t;
						}
						break;
					}
				}
			}
			/* runs of K faces within each material */
			for(r = 0; r < nruns; r++) {
				int K = runs[r];
				long base = 0;
				double rr = fabs((double) c->radius);
				for(m = 0; m < me->nmat; m++) {
					long n = me->counts[m], j0;
					for(j0 = 0; j0 < n; j0 += K) {
						long j1 = j0 + K < n ? j0 + K : n, a = base + j0, b = base + j1;
						double cm[3] = { 0, 0, 0 }, dm[3] = { 0, 0, 0 }, A = 0, B = 0;
						double ctr[3], rho;
						int anyout = 0, allin = 1, kk;
						for(q = a; q < b; q++) {
							const float *fd = me->t + 8 * q;
							cm[0] += fd[0]; cm[1] += fd[1]; cm[2] += fd[2];
							dm[0] += fd[4]; dm[1] += fd[5]; dm[2] += fabs(fd[6]);
						}
						for(kk = 0; kk < 3; kk++) {
							cm[kk] /= (double) (b - a);
							dm[kk] /= (double) (b - a);
						}
						for(q = a; q < b; q++) {
							const float *fd = me->t + 8 * q;
							double dx = fd[0] - cm[0], dy = fd[1] - cm[1], dz = fd[2] - cm[2];
							double ex = fd[4] - dm[0], ey = fd[5] - dm[1], ez = fabs(fd[6]) - dm[2];
							double ca = sqrt(dx * dx + dy * dy + dz * dz) - fd[3];
							double cb = sqrt(ex * ex + ey * ey + ez * ez);
							if(ca > A) A = ca;
							if(cb > B) B = cb;
						}
						for(kk = 0; kk < 3; kk++)
							ctr[kk] = cm[kk] + rr * dm[kk];
						rho = A + rr * B + 1e-3;
						rev[r] += c->nact;
						for(pl = 0; pl < c->nact; pl++) {
							double d = c->planes[pl][0] * ctr[0] + c->planes[pl][1] * ctr[1] +
							           c->planes[pl][2] * ctr[2] + c->planes[pl][3];
							if(d < -rho)
								anyout = 1;
							if(!(d > rho))
								allin = 0;
						}
						if(anyout) {
							rout[r]++;
							fskip[r] += b - a;
							for(q = a; q < b; q++)
								if(!out[q])
									wrong[r]++;
						} else if(allin) {
							rin[r]++;
							funt[r] += b - a;
							for(q = a; q < b; q++)
								if(out[q])
									wrong[r]++;
						} else {
							rcut[r]++;
							for(q = a; q < b; q++)
								fev[r] += firstout[q];
						}
					}
					base += n;
				}
			}
		}
		printf("calls: %ld all drawn, %ld tested, %ld none drawn\n",
		       ncull[0], ncull[1], ncull[2]);
		printf("fragments %ld, left out %ld (%.1f%%), tested one by one %ld\n",
		       faces, culled, 100.0 * culled / (faces ? faces : 1), tested);
		printf("plane evaluations: given order %ld (%.2f a tested fragment), "
		       "last-out plane first %ld (%.2f)\n",
		       ev_given, (double) ev_given / (tested ? tested : 1),
		       ev_mtf, (double) ev_mtf / (tested ? tested : 1));
		for(r = 0; r < nruns; r++)
			printf("runs of %2d: %ld out, %ld inside, %ld cut; fragments skipped %ld, "
			       "drawn untested %ld; evaluations %ld (runs) + %ld (faces) = %ld; "
			       "wrong %ld\n",
			       runs[r], rout[r], rin[r], rcut[r], fskip[r], funt[r],
			       rev[r], fev[r], rev[r] + fev[r], wrong[r]);
	}
	return 0;
}
