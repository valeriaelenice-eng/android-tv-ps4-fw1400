/*
 * memcpy.c -- freestanding x86-64 byte-copy primitive.
 *
 * The compiler may lower an inlined byte-copy loop to an external memcpy
 * call. Keep a local implementation available when building without libc.
 * Licensed under the 2-clause BSD license.
 */

#include "types.h"

void *memcpy(void *destination, const void *source, size_t length)
{
    void *result = destination;

    __asm__ volatile(
        "cld\n\trep movsb"
        : "+D"(destination), "+S"(source), "+c"(length)
        :
        : "cc", "memory"
    );

    return result;
}
