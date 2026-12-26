#ifndef NFP_GESTURE_API_H
#define NFP_GESTURE_API_H
#include <stdint.h>
#define GESTURE_LINK "gestures.rename"
enum gesture_encoder { G_BLUE, G_GREEN, G_WHITE, G_RED };
enum gesture_action {
    G_NONE, G_RENAME, G_NEXT, G_CONFIRM, G_BACKSPACE, G_CLEAR, G_CANCEL,
    G_MOVE, G_CHARACTER, G_TRIM_END, G_GRID, G_DELETE, G_NATIVE_TURN, G_DUPLICATE
};

typedef struct {
    uint32_t size, version;
    enum gesture_action (*click)(int editing, unsigned knob, int shift);
    enum gesture_action (*turn)(unsigned knob);
    int (*apply)(enum gesture_action action, int steps, char *name,
                 int capacity, int *cursor, const char *alphabet);
} gesture_api_v2;
#endif
