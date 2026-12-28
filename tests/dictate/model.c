#include "dictate/engine.h"
const char *word(int i) { return words[i]; }
int make(int16_t *x, int n, Print *o) {
  if (n > MAXPCM)
    return 0;
  for (int i = 0; i < n; i++)
    pcm[i] = x[i];
  if (!region(n))
    return 0;
  for (int i = 0; i < N; i++)
    frame(o, i);
  return 1;
}
int score(Print *x, Print *y) { return dist(x, y); }
