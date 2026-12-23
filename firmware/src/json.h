// SPDX-License-Identifier: AGPL-3.0-or-later
// A small JSON reader and writer for the console: no heap, no libc printf. Enough for the Ratcomms console's commands.
#pragma once
#include <stdint.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

enum { J_NONE = 0, J_OBJ, J_ARR, J_STR, J_PRIM };   // J_PRIM: number, true, false, null
typedef struct { uint8_t type; int start, end, size, parent; } jtok_t;
typedef struct { const char *s; int n; jtok_t *t; int nt; } jdoc_t;

int json_parse(jdoc_t *d, const char *s, int n, jtok_t *toks, int max);   // tokens used, or -1
int json_get(const jdoc_t *d, int obj, const char *key);                  // token of key's value in object obj, or -1
int json_at(const jdoc_t *d, int arr, int i);                             // i-th element of an array, or -1
int json_next(const jdoc_t *d, int tok);                                   // the token after this value and everything in it
int json_bool(const jdoc_t *d, int tok, int dflt);
long json_int(const jdoc_t *d, int tok, long dflt);
int json_str(const jdoc_t *d, int tok, char *out, int cap);               // length copied (unescaped), or -1 if not a string
int json_eq(const jdoc_t *d, int tok, const char *s);
int json_hex(const jdoc_t *d, int tok, uint8_t *out, int n);              // exactly n bytes as 2n hex digits: 1, else 0

typedef struct { char *b; int n, cap, first, err; } jw_t;
void jw_init(jw_t *w, char *buf, int cap);
void jw_obj(jw_t *w);
void jw_end_obj(jw_t *w);
void jw_arr(jw_t *w, const char *key);       // key 0 inside an array
void jw_end_arr(jw_t *w);
void jw_key_obj(jw_t *w, const char *key);
void jw_str(jw_t *w, const char *key, const char *v);
void jw_int(jw_t *w, const char *key, long v);
void jw_uint(jw_t *w, const char *key, unsigned long v);
void jw_bool(jw_t *w, const char *key, int v);
void jw_hex(jw_t *w, const char *key, const uint8_t *p, int n);
void jw_raw(jw_t *w, const char *key, const char *json, int n);   // an already written value

void hex_of(const uint8_t *p, int n, char *out);   // 2n digits and a 0
int unhex(const char *s, uint8_t *out, int n);

#ifdef __cplusplus
}
#endif
