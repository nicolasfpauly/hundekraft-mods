static const char *fake_label(int i) { return "loop"; }
static int fake_tick(int who, int down, int learn, const char **result) {
  *result = down ? 0 : "loop";
  return down;
}
static void fake_cancel(int id) {}
static const Dictate fake = {sizeof fake, 1, fake_label, fake_tick,
                             fake_cancel};
static void speak(void) {
  k(0x3b, 1, 0);
  step();
  assert(!dc_pending);
  k(0x3b, 0, 0);
  assert(k(0x2b, 1, 0));
  step();
  assert(dc_pending);
  assert(k(0x2b, 0, 0));
  step();
}
