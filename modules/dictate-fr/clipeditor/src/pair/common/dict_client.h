#include "dict_api.h"
static const Dictate *voice;
static volatile int dc_down, dc_pending, dc_append;
static int dc_bind(void) {
  voice = op1_link_get(DICT_LINK, 1, sizeof(Dictate));
  if (voice && voice->version == 1 && voice->tick && voice->label &&
      voice->cancel)
    return 1;
  voice = 0;
  return 0;
}
static void dc_close(void) {
  if (voice)
    voice->cancel(DC_ID);
  dc_down = dc_pending = dc_append = 0;
}
static int dc_input(const op1_input *in) {
  if (!voice)
    return 0;
  if (in->type == OP1_IN_KEY && in->code == 0x2b) {
    if (!in->pressed)
      dc_down = 0;
    else if (!dc_down && !dc_pending) {
      dc_down = 1;
      dc_pending = 1;
    }
    return 1;
  }
  if (!dc_pending)
    return 0;
  return in->type == OP1_IN_KNOB || (in->code >= 0x3b && in->code <= 0x3d);
}
static void dc_service(int active, char *name, int *cursor) {
  if (!voice)
    return;
  if (!active) {
    dc_close();
    return;
  }
  if (!dc_pending)
    return;
  const char *s = 0;
  int r = voice->tick(DC_ID, dc_down, -1, &s);
  if (r == 1)
    return;

  if (s) {
    int n = 0, j = 0;
    if (dc_append)
      while (n < LIB_NAME && name[n])
        n++;
    while (s[j])
      j++;
    if (n + !!n + j > LIB_NAME)
      op1_toast("name too long");
    else {
      if (n)
        name[n++] = ' ';
      while (*s)
        name[n++] = *s++;
      name[n] = 0;
      *cursor = n ? n - 1 : 0;
      dc_append = 1;
    }
  }
  dc_pending = 0;
  op1_screen_redraw();
}
