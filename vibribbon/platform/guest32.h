/* Guest memory is little-endian; patch_runtime.py's bulk copies swap with this. */
#if __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
#define PSX_GUEST32(v) __builtin_bswap32(v)
#else
#define PSX_GUEST32(v) ((uint32_t)(v))
#endif

/* The Wii keeps the runtime's cold arrays in MEM2 (ld/rvl.ld). */
#ifdef __APPLE__
#define VIB_MEM2
#else
#define VIB_MEM2 __attribute__((section(".bss.mem2")))
#endif
