#ifndef NFP_SAVE_HOLD_H
#define NFP_SAVE_HOLD_H
enum { SAVE_SHOW_MS=400, SAVE_AT_MS=2000, SAVE_RENAME_AT_MS=SAVE_AT_MS+1000 };
static inline int save_cancel(int ms,int delay){
    return ms>=SAVE_SHOW_MS && ms<delay;
}
static inline int save_progress(int ms,int delay){
    return ms<=SAVE_SHOW_MS?320:ms>=delay?0:(delay-ms)*320/(delay-SAVE_SHOW_MS);
}
#define SAVE_DELAY() SAVE_AT_MS
#endif
