/* "Interrupts off" for wii_stubs.c's 64-bit atomics: one lock off libogc. */
#ifndef VIB_COMPAT_PROCESSOR_H
#define VIB_COMPAT_PROCESSOR_H
void vib_atomic_lock(void);
void vib_atomic_unlock(void);
#define _CPU_ISR_Disable(l) (vib_atomic_lock(), (l) = 0)
#define _CPU_ISR_Restore(l) ((void)(l), vib_atomic_unlock())
#endif
