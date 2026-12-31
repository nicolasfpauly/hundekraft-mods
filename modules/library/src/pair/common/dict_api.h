#include "../../op1_link.h"
typedef struct {
  uint32_t size, version;
  const char *(*label)(int);
  int (*tick)(int owner, int down, int learn, const char **result);
  void (*cancel)(int owner);
} Dictate;
#define DICT_LINK "dictate.words"
