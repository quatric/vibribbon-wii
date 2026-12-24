/* libwiiinput's calls, fed by the console's own input library. Buttons are
 * reported in the Wii's WPAD_BUTTON_* bits (wiiuse/wpad.h). */
#ifndef VIB_COMPAT_INPUT_WII_H
#define VIB_COMPAT_INPUT_WII_H
#include <stdint.h>
/* Renamed: the console libraries export INPUT_* names of their own. */
#define INPUT_Init                                 vib_input_init
#define INPUT_Update                               vib_input_update
#define INPUT_PadsHeld                             vib_input_held
#define INPUT_IgnoreWiimoteButtons(channel, mask) ((void)(channel))
void vib_input_init(void);
void vib_input_update(void);
uint32_t vib_input_held(void);
#endif
