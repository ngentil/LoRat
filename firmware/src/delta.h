// The changes between two firmwares, put back together on the board. No memory of its own: the caller gives the old firmware, the changes and
// room to work. It never reads or writes outside what it's given, whatever the changes say. The caller checks the SHA-256 and who signed it.
#pragma once
#include <stdint.h>
#include <stddef.h>
#define DELTA_HEAD 108
// Unpacks raw deflate. Returns how many bytes came out, or a negative number. On the chip this is the ROM's own.
typedef int32_t (*delta_unpack_t)(uint8_t *to, uint32_t room, const uint8_t *from, uint32_t n);
enum { DELTA_OK = 0, DELTA_NOT_ONE = -1, DELTA_OTHER_VERSION = -2, DELTA_TOO_BIG = -3, DELTA_BROKEN = -4 };
uint32_t delta_room(const uint8_t *p, uint32_t n);          // the room to work it needs, 0 if it isn't one
int delta_apply(const uint8_t *old, uint32_t oldn, const uint8_t *p, uint32_t n, uint8_t *out, uint32_t outroom, uint32_t *outn,
                uint8_t *work, uint32_t workroom, delta_unpack_t unpack);
