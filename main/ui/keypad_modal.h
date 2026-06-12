#pragma once

#ifdef __cplusplus
extern "C" {
#endif

/* Pre-build the modal at boot (call from ui_init). */
void keypad_modal_init(void);

/* Show the frequency keypad modal. */
void keypad_modal_show(void);

#ifdef __cplusplus
}
#endif
