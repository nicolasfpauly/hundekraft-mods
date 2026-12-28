// Isolated words. 11025 Hz. Q14 FFT, 12 log spectral bands, time-normalised
// DTW.
#include <stdint.h>
enum { WORDS = 20, N = 28, B = 12, MAXPCM = 18432 };
typedef struct {
  int8_t x[N][B];
} Print;
static const char *const words[WORDS] = {"boucle", "clip", "prise", "batterie", "basse", "guitare", "piano", "voix", "synthe", "pluie", "rue", "bruit", "intro", "couplet", "refrain", "pont", "un", "deux", "trois", "quatre"};
static int16_t pcm[MAXPCM];
static int real[128], imag[128], start, span;
#include "tables.h"
static int mag(int x) { return x < 0 ? -x : x; }
static int region(int n) {
  int peak = 0, lo = -1, hi = 0;
  // Ignore isolated click impulses by gating on the mean absolute first
  // difference.
  for (int pass = 0; pass < 2; pass++)
    for (int i = 1; i + 110 <= n; i += 110) {
      int s = 0;
      for (int j = i; j < i + 110; j++)
        s += mag(pcm[j] - pcm[j - 1]);
      if (!pass) {
        if (s > peak)
          peak = s;
      } else if (s > peak / 12) {
        if (lo < 0)
          lo = i;
        hi = i + 110;
      }
    }
  if (peak < 110 * 12 || lo < 0 || hi - lo < 990)
    return 0;
  start = lo > 220 ? lo - 220 : 0;
  if (hi + 220 < n)
    hi += 220;
  else
    hi = n;
  span = hi - start - 128;
  return 1;
}
static int logq(int x) {
  int e = 0;
  while (x >= 16) {
    x >>= 1;
    e++;
  }
  return 8 * e + x;
}
static void frame(Print *p, int t) {
  static const int edge[] = {1, 3, 5, 7, 9, 12, 16, 20, 26, 33, 42, 53, 64};
  int a = start + t * span / (N - 1);
  for (int i = 0, j = 0; i < 128; i++) {
    int v = pcm[a + i] - (i ? pcm[a + i - 1] * 15 / 16 : pcm[a + i]);
    real[j] = v * win[i] >> 16;
    imag[j] = 0;
    int k = 64;
    while (k && (j & k)) {
      j ^= k;
      k >>= 1;
    }
    j ^= k;
  }
  for (int size = 2; size <= 128; size *= 2)
    for (int i = 0; i < 128; i += size)
      for (int j = 0; j < size / 2; j++) {
        int k = 128 * j / size, l = i + j, r = l + size / 2;
        int u = (real[r] * cs[k] + imag[r] * sn[k]) >> 14,
            v = (imag[r] * cs[k] - real[r] * sn[k]) >> 14;
        real[r] = (real[l] - u) >> 1;
        imag[r] = (imag[l] - v) >> 1;
        real[l] = (real[l] + u) >> 1;
        imag[l] = (imag[l] + v) >> 1;
      }
  int sum = 0;
  for (int b = 0; b < B; b++) {
    int s = 0;
    for (int j = edge[b]; j < edge[b + 1]; j++)
      s += mag(real[j]) + mag(imag[j]);
    int z = logq(8 + s / (edge[b + 1] - edge[b]));
    p->x[t][b] = z;
    sum += z;
  }
  for (int b = 0; b < B; b++)
    p->x[t][b] -= sum / B;
}
static int dist(const Print *a, const Print *b) {
  int row[2][N + 1];
  for (int i = 0; i <= N; i++)
    row[0][i] = i ? 1000000 : 0;
  for (int i = 1; i <= N; i++) {
    int *r = row[i & 1], *q = row[1 - (i & 1)];
    r[0] = 1000000;
    for (int j = 1; j <= N; j++) {
      if (mag(i - j) > 5) {
        r[j] = 1000000;
        continue;
      }
      int m = q[j - 1];
      if (q[j] + 12 < m)
        m = q[j] + 12;
      if (r[j - 1] + 12 < m)
        m = r[j - 1] + 12;
      for (int k = 0; k < B; k++)
        m += mag(a->x[i - 1][k] - b->x[j - 1][k]);
      r[j] = m;
    }
  }
  return row[N & 1][N];
}
