/* Saves are stored, not compressed, in this build. */
#ifndef CTH_ZSTD_SHIM_H
#define CTH_ZSTD_SHIM_H
#include <string.h>
struct ZSTD_CCtx; struct ZSTD_DCtx;
#define ZSTD_CONTENTSIZE_UNKNOWN ((size_t)-1)
#define ZSTD_CONTENTSIZE_ERROR ((size_t)-2)
static inline ZSTD_CCtx *ZSTD_createCCtx(void) { return 0; }
static inline ZSTD_DCtx *ZSTD_createDCtx(void) { return 0; }
static inline void ZSTD_freeCCtx(ZSTD_CCtx *) {}
static inline void ZSTD_freeDCtx(ZSTD_DCtx *) {}
static inline size_t ZSTD_compressBound(size_t n) { return n; }
static inline size_t ZSTD_compressCCtx(ZSTD_CCtx *, void *d, size_t, const void *s, size_t n, int) { memcpy(d, s, n); return n; }
static inline size_t ZSTD_getFrameContentSize(const void *, size_t n) { return n; }
static inline size_t ZSTD_decompressDCtx(ZSTD_DCtx *, void *d, size_t, const void *s, size_t n) { memcpy(d, s, n); return n; }
static inline unsigned ZSTD_isError(size_t) { return 0; }
static inline const char *ZSTD_getErrorName(size_t) { return ""; }
#endif
