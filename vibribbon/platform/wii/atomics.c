/* 32-bit PPC has no 8-byte atomics; the runtime uses them for counters, so plain
 * accesses with interrupts off are enough. */
#include <stdint.h>
#include <ogc/machine/processor.h>

uint64_t __atomic_load_8(const volatile void *p, int mo)
{ (void)mo; uint32_t l; _CPU_ISR_Disable(l); uint64_t v = *(const volatile uint64_t *)p; _CPU_ISR_Restore(l); return v; }
void __atomic_store_8(volatile void *p, uint64_t v, int mo)
{ (void)mo; uint32_t l; _CPU_ISR_Disable(l); *(volatile uint64_t *)p = v; _CPU_ISR_Restore(l); }
uint64_t __atomic_fetch_add_8(volatile void *p, uint64_t v, int mo)
{ (void)mo; uint32_t l; _CPU_ISR_Disable(l); uint64_t o = *(volatile uint64_t *)p; *(volatile uint64_t *)p = o + v; _CPU_ISR_Restore(l); return o; }
