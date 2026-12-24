/* The button bits wii_game.c maps from. Real remotes are read by the console's
 * input library in platform/sdl/main.c, so none is ever probed here. */
#ifndef VIB_COMPAT_WPAD_H
#define VIB_COMPAT_WPAD_H
#include "gctypes.h"
#define WPAD_BUTTON_2     0x0001
#define WPAD_BUTTON_1     0x0002
#define WPAD_BUTTON_B     0x0004
#define WPAD_BUTTON_A     0x0008
#define WPAD_BUTTON_MINUS 0x0010
#define WPAD_BUTTON_HOME  0x0080
#define WPAD_BUTTON_LEFT  0x0100
#define WPAD_BUTTON_RIGHT 0x0200
#define WPAD_BUTTON_DOWN  0x0400
#define WPAD_BUTTON_UP    0x0800
#define WPAD_BUTTON_PLUS  0x1000
#define WPAD_ERR_NONE     0
#define WPAD_EXP_NONE     0
/* The Wii U's own wpad.h names these too; this header shadows it only for the
 * shared Wii sources, which are built apart from platform/sdl. */
typedef struct {
    int err;
    struct {
        int type;
    } exp;
} WPADData;
static inline int WPAD_Probe(int ch, u32 *type) { (void)ch; (void)type; return -1; }
static inline WPADData *WPAD_Data(int ch) { (void)ch; return 0; }
static inline u32 WPAD_ButtonsHeld(int ch) { (void)ch; return 0; }
#endif
