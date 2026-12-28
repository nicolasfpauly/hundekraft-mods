// GPL-3.0-or-later with OP-1 firmware permission. See LICENSE and NOTICE.
#pragma GCC optimize("Os", "no-tree-loop-distribute-patterns")
#include "../../op1_feature.h"
#include "../../op1_feature_tape.h"
#include "../../op1_input.h"
#include "api.h"
#include "engine.h"
#include "factory.h"
#define FENCE() __asm__ volatile("" ::: "memory")
typedef struct {
  uint32_t id, seq;
  Print p[3];
  uint32_t sum;
} Bank;
static Bank personal[WORDS], scratch;
static Print sample;
static int loaded, owner, target, trial, learning = -1, hook, processing, part,
                                         best, next, winner, blocked;
static volatile int recording, npcm, err, busy;
static const char *label(int i) { return i >= 0 && i < WORDS ? words[i] : ""; }
static void copybytes(void *d, const void *s, int n) {
  volatile uint8_t *p = d;
  const uint8_t *q = s;
  while (n--)
    *p++ = *q++;
}
static uint32_t checksum(Bank *b) {
  uint32_t h = 2166136261u;
  const uint8_t *v = (const uint8_t *)b;
  for (unsigned i = 0; i < sizeof(Bank) - 4; i++)
    h = (h ^ v[i]) * 16777619u;
  return h;
}
// Alternate slots; never truncate the last valid bank.
static int disk(int i, int slot, int write) {
  static const char prefix[] = "/yaffs2/user/dictate/fr00a.dat";
  char path[sizeof prefix];
  copybytes(path, prefix, sizeof prefix);
  int k = sizeof(path) - 6;
  path[k] += slot;
  path[k - 1] += i % 10;
  path[k - 2] += i / 10;
  int fd = op1_file_open(path, write ? OP1_FILE_WRITE | OP1_FILE_TRUNC |
                                           OP1_FILE_CREATE
                                     : OP1_FILE_READ);
  if (fd < 0)
    return 0;
  int n = write ? op1_file_write(fd, &scratch, sizeof scratch)
                : op1_file_read(fd, &scratch, sizeof scratch);
  return op1_file_close(fd) == 0 && n == sizeof scratch;
}
static void load_one(void) {
  int i = loaded / 2, s = loaded % 2;
  if (disk(i, s, 0) && scratch.id == 0x44540100u + i &&
      scratch.seq > personal[i].seq && (scratch.seq & 1) == s &&
      scratch.sum == checksum(&scratch))
    copybytes(&personal[i], &scratch, sizeof scratch);
  loaded++;
}
static int audio(const int16_t *in, int src, int jack, uint32_t rate) {
  (void)jack;
  busy = 1;
  FENCE();
  int mute = 0;
  if (recording && !err) {
    if (src != 0 || !in)
      err = 1;
    else if (rate != 22050 && rate != 44100)
      err = 2;
    else {
      mute = 1;
      int n = npcm, step = rate == 44100 ? 4 : 2;
      if (n + 64 / step > MAXPCM)
        err = 3;
      else {
        for (int j = 0; j < 64; j += step) {
          int x = in[j] + in[j + 1];
          if (step == 4)
            x += in[j + 2] + in[j + 3];
          pcm[n++] = x / step;
        }
        FENCE();
        npcm = n;
      }
    }
  }
  FENCE();
  busy = 0;
  return mute;
}
static void stop(void) {
  recording = 0;
  FENCE();
  if (hook) {
    op1_input_unobserve(audio);
    hook = 0;
  }
}
static void cancel(int id) {
  if (owner != id)
    return;
  stop();
  owner = processing = trial = 0;
  learning = -1;
}
static int fail(const char *msg) {
  stop();
  processing = 0;
  op1_toast(msg);
  return 0;
}
static int train(void) {
  if (trial && dist(&sample, &scratch.p[0]) > 2200)
    return fail("repeat word");
  copybytes(&scratch.p[trial++], &sample, sizeof sample);
  if (trial < 3) {
    op1_toast(trial == 1 ? "learn 1/3" : "learn 2/3");
    return 0;
  }
  trial = 0;
  scratch.id = 0x44540100u + target;
  scratch.seq = personal[target].seq + 1;
  scratch.sum = checksum(&scratch);
  if (op1_flash_free() < 65536)
    return fail("no space");
  op1_file_mkdir("/yaffs2/user/dictate");
  int slot = scratch.seq & 1;
  uint32_t expected = scratch.sum;
  if (!disk(target, slot, 1) || !disk(target, slot, 0) ||
      scratch.sum != expected || checksum(&scratch) != expected)
    return fail("learn failed");
  copybytes(&personal[target], &scratch, sizeof scratch);
  op1_toast("learned");
  return 2;
}
// Called by one active naming screen on SERVICE. Never run DTW in audio.
static int tick(int id, int down, int learn, const char **out) {
  *out = 0;
  if (blocked || loaded < 2 * WORDS ||
      op1_tape_transport() != OP1_TAPE_STOPPED || learn >= WORDS ||
      learn < -1) {
    cancel(id);
    return down ? fail("not ready") : 0;
  }
  if (owner && owner != id)
    return 0;
  owner = id;
  if (!processing && !hook) {
    if (learning != learn) {
      trial = 0;
      learning = learn;
    }
    if (!down || busy)
      return 0;
    target = learn;
    err = npcm = 0;
    if (op1_input_observe_at(audio, OP1_INPUT_READ))
      return fail("input busy");
    hook = 1;
    FENCE();
    recording = 1;
    op1_toast(learn < 0 ? "speak" : words[learn]);
    return 1;
  }
  if (hook) {
    if (down && !err)
      return 1;
    stop();
    processing = 1;
  }
  if (busy)
    return 1;
  if (processing == 1) {
    if (err)
      return fail(err == 3   ? "too long"
                  : err == 2 ? "input rate"
                             : "select mic");
    if (!region(npcm))
      return fail("no speech");
    part = 0;
    processing = 2;
  }
  if (processing == 2) {
    for (int i = 0; i < 4; i++) {
      frame(&sample, part);
      part++;
    }
    if (part < N)
      return 1;
    processing = 0;
    if (target >= 0)
      return train();
    part = 0;
    processing = 3;
    best = next = 1000000;
  }
  int i = part++, d = 1000000;
  for (int j = 0; j < 3; j++) {
    int s = dist(&sample, personal[i].seq ? &personal[i].p[j] : &factory[i][j]);
    if (s < d)
      d = s;
  }
  if (d < best) {
    next = best;
    best = d;
    winner = i;
  } else if (d < next)
    next = d;
  if (part < WORDS)
    return 1;
  processing = 0;
  if (best > 1900 || next - best < 65)
    return fail("try again");
  *out = words[winner];
  op1_toast(*out);
  return 0;
}
static const Dictate api = {sizeof api, 1, label, tick, cancel};

// A persisted menu value must never arm the microphone at boot.
// Only a live change to this row arms MIC in clock mode. Leaving disarms.
enum { SETTINGS_OWNER = 3 };
static volatile int armed = -1, held, request, abort_learn;
static void disarm(void) {
  armed = -1;
  held = request = 0;
  abort_learn = 1;
}
static int learn_input(const op1_input *in) {
  if (armed < 0)
    return 0;
  if (in->mode != 0x0c) {
    disarm();
    return 0;
  }
  if (in->type == OP1_IN_KEY && in->code == 0x2b) {
    if (!in->pressed)
      held = 0;
    else if (!held && !request) {
      held = 1;
      request = 1;
    }
    return 1;
  }
  if (in->type == OP1_IN_KNOB) {
    if (in->code == 0)
      disarm();
    else if (request)
      return 1;
  } else if (in->pressed && in->code != 0x3d && in->code != 0x3e)
    disarm();
  return 0;
}
static void event(int id, int32_t arg) {
  if (id == OP1_EV_SETTING && arg == 0) {
    disarm();
    int v = op1_setting_value("dictate", "learn");
    if (v > 0 && v <= WORDS)
      armed = v - 1;
  }
  if (id == OP1_EV_MODE || id == OP1_EV_DISK || id == OP1_EV_TAPE_SWITCH ||
      id == OP1_EV_TRANSPORT)
    disarm();
  if (id == OP1_EV_SERVICE) {
    if (abort_learn) {
      cancel(SETTINGS_OWNER);
      abort_learn = 0;
    }
    if (request && armed >= 0) {
      const char *unused = 0;
      int result = tick(SETTINGS_OWNER, held, armed, &unused);
      if (result != 1)
        request = 0;
      if (result == 2)
        cancel(SETTINGS_OWNER);
    }
  }

  if (id == OP1_EV_REGISTER) {
    if (op1_link_publish(DICT_LINK, 1, &api, sizeof api))
      blocked = 2;
  }
  if (id == OP1_EV_DISK && blocked != 2)
    blocked = !!arg;
  if (id == OP1_EV_DISK || id == OP1_EV_TAPE_SWITCH || id == OP1_EV_MODE ||
      (id == OP1_EV_TRANSPORT && op1_tape_transport() != OP1_TAPE_STOPPED))
    cancel(owner);
  if (id == OP1_EV_SERVICE && loaded < 2 * WORDS && !blocked)
    load_one();
}
const op1_feature_t FEATURE_dictate = {.api = OP1_FEATURE_API,
                                       .priority = 602,
                                       .name = "dictate",
                                       .input = learn_input,
                                       .event = event};
