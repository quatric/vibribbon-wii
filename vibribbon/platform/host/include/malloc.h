#include <stdlib.h>
static inline void *memalign(size_t align, size_t size)
{
    void *p = 0;
    return posix_memalign(&p, align < sizeof(void *) ? sizeof(void *) : align, size) ? 0 : p;
}
