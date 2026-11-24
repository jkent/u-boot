// SPDX-License-Identifier: GPL-2.0+
/*
 * BCH correction only implementation for LF1000 syndrome ECC hardware
 *
 * Copyright (C) 2026 Jeff Kent <jeff@jkent.net>
 */

#include <errno.h>
#include <string.h>


struct gf_poly {
	int deg;
	int c[];
};

struct gf_poly_deg1 {
	int deg;
	int c[2];
};

struct gf_poly_elp {
	struct gf_poly_deg1 poly[5];
};

struct gf_poly_deg2t {
	int deg;
	int c[9];
};

static uint16_t a_pow_tab[8192];
static uint16_t a_log_tab[8192];

static inline int modulo(int v)
{
	while (v >= 8191) {
		v -= 8191;
		v = (v & 8191) + (v >> 13);
	}
	return v;
}

static inline int mod_s(const int v)
{
	return (v < 8191) ? v : v - 8191;
}

static inline int gf_mul(const int a, const int b)
{
	if (a == 0 || b == 0) {
		return 0;
	}
	return a_pow_tab[mod_s(a_log_tab[a] + a_log_tab[b])];
}

static inline int gf_sqr(const unsigned int a)
{
	if (a == 0) {
		return 0;
	}
	return a_pow_tab[mod_s(2 * a_log_tab[a])];
}

static inline int gf_div(const int a, const int b)
{
	if (a == 0) {
		return 0;
	}
	return a_pow_tab[mod_s(a_log_tab[a] + 8191 - a_log_tab[b])];
}

static inline int a_pow(const int i)
{
	return a_pow_tab[modulo(i)];
}

static inline int a_log(const int x)
{
	return a_log_tab[x];
}

static void gf_poly_copy(void *dst, const void *src)
{
	memcpy(dst, src, (((struct gf_poly *)src)->deg + 2) * sizeof(int));
}

static int compute_elp(const int *syn, struct gf_poly *elp)
{
	struct gf_poly_deg2t pelp = {0}, elp_copy;

	memset(elp, 0, sizeof(struct gf_poly_elp));
	elp->c[0] = 1;
	pelp.c[0] = 1;

	int d = syn[0], pd = 1, pp = -1;
	for (int i = 0; (i < 4) && (elp->deg <= 4); i++) {
		if (d) {
			const int k = 2*i-pp;
			gf_poly_copy(&elp_copy, elp);
			int tmp = a_log(d) + 8191 - a_log(pd);
			for (int j = 0; j <= pelp.deg; j++) {
				if (pelp.c[j]) {
					const int l = a_log(pelp.c[j]);
					elp->c[j + k] ^= a_pow(tmp + l);
				}
			}
			tmp = pelp.deg + k;
			if (tmp > elp->deg) {
				elp->deg = tmp;
				gf_poly_copy(&pelp, &elp_copy);
				pd = d;
				pp = 2 * i;
			}
		}
		if (i < 3) {
			d = syn[2 * i + 2];
			for (int j = 1; j <= elp->deg; j++) {
				d ^= gf_mul(elp->c[j], syn[2 * i + 2 - j]);
			}
		}
	}
	return (elp->deg > 4) ? -1 : elp->deg;
}

static void gf_poly_logrep(const struct gf_poly *a, int *rep)
{
	const int d = a->deg;
	const int l = 8191 - a_log(a->c[a->deg]);

	for (int i = 0; i < d; i++) {
		rep[i] = a->c[i] ? mod_s(a_log(a->c[i]) + l) : -1;
	}
}

static int chien_search(const struct gf_poly *p, int *roots)
{
	int cache[8];
	gf_poly_logrep(p, cache);
	cache[p->deg] = 0;
	const int syn0 = gf_div(p->c[0], p->c[p->deg]);

	int count = 0;
	for (int i = 4044; i <= 8191; i++) {
		int syn = syn0;
		for (int j = 1; j <= p->deg; j++) {
			int m = cache[j];
			if (m >= 0) {
				syn ^= a_pow(m + j * i);
			}
		}
		if (syn == 0) {
			roots[count++] = 8191 - i;
			if (count == p->deg) {
				break;
			}
		}
	}
	return (count == p->deg) ? count : 0;
}

void bch_init(void)
{
	int x = 1;

	for (int i = 0; i < 8191; i++) {
		a_pow_tab[i] = x;
		a_log_tab[x] = i;
		x <<= 1;
		if (x & 8192) {
			x ^= 0x25AF;
		}
	}
	a_pow_tab[8191] = 1;
	a_log_tab[0] = 0;
}

int bch_decode_syn(int *syn, int *errloc)
{
	struct gf_poly_elp elp;

	for (int j = 0; j < 4; j++) {
		syn[2 * j + 1] = gf_sqr(syn[j]);
	}

	int err = compute_elp(syn, (struct gf_poly *) &elp);
	if (err > 0) {
		const int nroots = chien_search((struct gf_poly *) &elp, errloc);
		if (err != nroots) {
			err = -1;
		}
	}
	if (err > 0) {
		for (int i = 0; i < err; i++) {
			if (errloc[i] > 4147) {
				err = -1;
				break;
			}
			errloc[i] = 4147 - errloc[i];
		}
	}
	return (err >= 0) ? err : -EBADMSG;
}

void bch_correct(const int errors, const int *errloc, void *data, void *ecc)
{
	for (int i = 0; i < errors; i++) {
		int loc = errloc[i];
		if (loc > 4096) {
			if (ecc) {
				loc = 52 - (loc - 4096) - 1;
				((uint8_t *)ecc)[loc >> 3] ^= 1 << (loc & 7);
			}
		} else {
			((uint8_t *)data)[loc >> 3] ^= 1 << (loc & 7);
		}
	}
}
