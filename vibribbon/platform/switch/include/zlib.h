/* devkitPro's Switch toolchain ships no zlib here, and the runtime only uses it
 * to pack save states, which this port does not offer: report failure. */
#ifndef VIB_ZLIB_STUB_H
#define VIB_ZLIB_STUB_H

typedef unsigned char Bytef;
typedef unsigned long uLong;
typedef unsigned long uLongf;
#define Z_OK 0
#define Z_DATA_ERROR (-3)
#define Z_BEST_SPEED 1

static inline uLong compressBound(uLong n) { return n + 64; }
static inline int compress2(Bytef *d, uLongf *dn, const Bytef *s, uLong sn, int level)
{ (void)d; (void)dn; (void)s; (void)sn; (void)level; return Z_DATA_ERROR; }
static inline int uncompress(Bytef *d, uLongf *dn, const Bytef *s, uLong sn)
{ (void)d; (void)dn; (void)s; (void)sn; return Z_DATA_ERROR; }

#endif
