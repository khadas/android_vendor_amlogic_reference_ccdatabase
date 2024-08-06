#ifndef _DS_UTILS_H_
#define _DS_UTILS_H_

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

int d2s(char *s, int ls, uint8_t *buf, size_t size);

#ifdef __cplusplus
}
#endif

#endif
