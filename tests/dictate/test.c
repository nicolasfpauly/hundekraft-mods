#include "plugins/dictate/dictate.c"
#include <stdlib.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>
static op1_input_observer_fn obs;
static const char *message;
static int transport, full;
int op1_input_observe_at(op1_input_observer_fn f, int p) {
  assert(!obs && p == OP1_INPUT_READ);
  if (full)
    return -1;
  obs = f;
  return 0;
}
int op1_input_unobserve(op1_input_observer_fn f) {
  assert(f == obs);
  obs = 0;
  return 0;
}
int op1_tape_transport(void) { return transport; }
uint32_t op1_flash_free(void) { return 1000000; }
void op1_toast(const char *s) { message = s; }
static FILE *file;
int op1_file_mkdir(const char *p) { return 0; }
int op1_file_open(const char *p, int flags) {
  assert(!file);
  assert(!strncmp(p, "/yaffs2/user/dictate/", 21));
  file = fopen(p + 21, flags ? "wb" : "rb");
  return file ? 1 : -1;
}
int op1_file_close(int f) {
  int r = fclose(file);
  file = 0;
  return r;
}
int op1_file_read(int f, void *p, int n) { return fread(p, 1, n, file); }
int op1_file_write(int f, const void *p, int n) {
  return fwrite(p, 1, n, file);
}
int op1_link_publish(const char *k, uint16_t v, const void *a, uint32_t n) {
  return 0;
}
static int setting;
int32_t op1_setting_value(const char *f, const char *id) {
  assert(!strcmp(f, "dictate") && !strcmp(id, "learn"));
  return setting;
}
static const char *out;
static int speak(int i, int learn, int rate) {
  char path[40];
  snprintf(path,sizeof path, "%02d.raw", i);
  FILE *f = fopen(path, "rb");
  assert(f);
  assert(tick(1, 1, learn, &out) == 1 && obs);
  int16_t x[64];
  int count = 64 / (rate / 11025);
  while (fread(x, sizeof *x, count, f) == count) {
    for (int j = 63; j >= 0; j--)
      x[j] = x[j * count / 64];
    assert(obs(x, 0, 0, rate) == 1);
    assert(tick(1, 1, learn, &out) == 1 && !out);
  }
  fclose(f);
  int r = 1;
  for (int k = 0; k < 50 && r == 1; k++)
    r = tick(1, 0, learn, &out);
  assert(!obs && r != 1);
  return r;
}
static void boot(void) {
  loaded = 0;
  memset(personal, 0, sizeof personal);
  for (int i = 0; i < 40; i++)
    event(OP1_EV_SERVICE, 0);
}
int main(void) {
  boot();
  int ok = 0;
  for (int i = 0; i < 80; i++) {
    assert(!speak(i, -1, i % 2 ? 22050 : 44100));
    if (out && !strcmp(out, words[i % 20]))
      ok++;
    else if(out)abort();else printf("miss %d %s -> %s\n", i, words[i%20],out?out:"?");
  }
  printf("%d/80 synthetic test utterances\n", ok);
  assert(ok >= 79);
  event(OP1_EV_MODE,12);
  op1_input mic = {.mode = 12, .type = OP1_IN_KEY, .code = 0x2b, .pressed = 1};
  assert(!learn_input(&mic));
  setting = 1;
  event(OP1_EV_SETTING, 0);
  for (int i = 0; i < 3; i++) {
    mic.pressed = 1;
    assert(learn_input(&mic));
    event(OP1_EV_SERVICE, 0);
    assert(obs);
    FILE *f = fopen("00.raw", "rb");
    assert(f);
    int16_t x[64];
    while (fread(x, 2, 16, f) == 16) {
      for (int j = 63; j >= 0; j--)
        x[j] = x[j / 4];
      assert(obs(x, 0, 0, 44100));
      event(OP1_EV_SERVICE, 0);
    }
    fclose(f);
    assert(!personal[0].seq);
    mic.pressed = 0;
    assert(learn_input(&mic));
    for (int j = 0; j < 15; j++)
      event(OP1_EV_SERVICE, 0);
    assert(!obs && !request);
  }
  assert(personal[0].seq == 1);
  op1_input blue = {.mode = 12, .type = OP1_IN_KNOB, .code = 0, .delta = 1024};
  assert(!learn_input(&blue));
  mic.pressed = 1;
  assert(!learn_input(&mic));
  setting = 2;
  event(OP1_EV_SETTING, 0);
  mic.mode = 2;
  assert(!learn_input(&mic));
  puts("PASS native LEARN setting, MIC down/up three times, leave topic and "
       "mode");
  boot();
  assert(personal[0].seq == 1);
  assert(!speak(60, -1, 22050) && out && !strcmp(out, "boucle"));
  for (int i = 0; i < 3; i++)
    speak(i * 20, 0, 44100);
  assert(personal[0].seq == 2);
  remove("fr00a.dat");
  boot();
  assert(personal[0].seq == 1);
  assert(tick(1, 1, -1, &out));
  int16_t zero[64] = {0};
  assert(!obs(zero, 1, 0, 44100));
  assert(!tick(1, 0, -1, &out) && !out && !obs);
  assert(tick(1, 1, -1, &out));
  for (int i = 0; i < 200; i++)
    obs(zero, 0, 0, 44100);
  assert(!tick(1, 0, -1, &out) && !out && !obs);
  assert(tick(1, 1, -1, &out));
  event(OP1_EV_DISK, 1);
  assert(!obs && !recording);
  event(OP1_EV_DISK, 0);
  full = 1;
  assert(!tick(1, 1, -1, &out) && !obs);
  full = 0;
  transport = 1;
  assert(!tick(1, 1, -1, &out) && !obs);
  puts("PASS Learn, recall, slot fallback, silence, line input, DISK, slots "
       "full and transport");
}
