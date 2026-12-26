#ifndef NFP_SAVE_HOLD_H
#define NFP_SAVE_HOLD_H
enum { SAVE_SHOW_MS=300, SAVE_RENAME_MS=1000, SAVE_RENAME_AT_MS=3000 };
static inline int save_cancel(int ms,int delay){
    return ms>=delay/2 && ms<delay;
}
static inline int save_progress(int ms,int delay){
    return ms<=SAVE_SHOW_MS?320:ms>=delay?0:(delay-ms)*320/(delay-SAVE_SHOW_MS);
}
#define SAVE_DELAY() 2000
#endif
