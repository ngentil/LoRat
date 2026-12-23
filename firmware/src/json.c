// SPDX-License-Identifier: AGPL-3.0-or-later
#include "json.h"
#include <string.h>

static int alloc_tok(jdoc_t *d, int *used, int max, int type, int start, int parent) {
  if (*used >= max) return -1;
  jtok_t *t = &d->t[*used];
  t->type = (uint8_t)type; t->start = start; t->end = -1; t->size = 0; t->parent = parent;
  return (*used)++;
}

int json_parse(jdoc_t *d, const char *s, int n, jtok_t *toks, int max) {
  d->s = s; d->n = n; d->t = toks; d->nt = 0;
  int used = 0, cur = -1;   // cur: the open object or array
  for (int i = 0; i < n; i++) {
    char c = s[i];
    switch (c) {
    case '{': case '[': {
      int k = alloc_tok(d, &used, max, c == '{' ? J_OBJ : J_ARR, i, cur);
      if (k < 0) return -1;
      if (cur >= 0) toks[cur].size++;
      cur = k;
      break;
    }
    case '}': case ']': {
      int want = c == '}' ? J_OBJ : J_ARR;
      // a key's value closes first: walk up to the open container
      while (cur >= 0 && (toks[cur].type == J_STR || toks[cur].end >= 0)) cur = toks[cur].parent;
      if (cur < 0 || toks[cur].type != want) return -1;
      toks[cur].end = i + 1;
      cur = toks[cur].parent;
      while (cur >= 0 && toks[cur].type == J_STR) cur = toks[cur].parent;   // a key whose value just ended
      break;
    }
    case '"': {
      int st = ++i;
      for (; i < n && s[i] != '"'; i++) if (s[i] == '\\') i++;
      if (i >= n) return -1;
      int k = alloc_tok(d, &used, max, J_STR, st, cur);
      if (k < 0) return -1;
      toks[k].end = i;
      if (cur >= 0) toks[cur].size++;
      // a key: its value's parent is the key
      int j = i + 1;
      while (j < n && (s[j] == ' ' || s[j] == '\t' || s[j] == '\r' || s[j] == '\n')) j++;
      if (cur >= 0 && toks[cur].type == J_OBJ && j < n && s[j] == ':') { cur = k; toks[k].end = i; }
      else if (cur >= 0 && toks[cur].type == J_STR) cur = toks[cur].parent;
      break;
    }
    case ' ': case '\t': case '\r': case '\n': case ':': break;
    case ',':
      while (cur >= 0 && toks[cur].type == J_STR) cur = toks[cur].parent;
      break;
    default: {
      int st = i;
      for (; i < n && s[i] != ',' && s[i] != '}' && s[i] != ']' && s[i] != ' ' && s[i] != '\r' && s[i] != '\n' && s[i] != '\t'; i++) {}
      int k = alloc_tok(d, &used, max, J_PRIM, st, cur);
      if (k < 0) return -1;
      toks[k].end = i;
      if (cur >= 0) toks[cur].size++;
      if (cur >= 0 && toks[cur].type == J_STR) cur = toks[cur].parent;
      i--;
    }
    }
  }
  for (int k = 0; k < used; k++) if (toks[k].end < 0) return -1;
  d->nt = used;
  return used;
}

int json_next(const jdoc_t *d, int tok) {
  int k = tok + 1;
  while (k < d->nt && d->t[k].start < d->t[tok].end) k++;
  return k;
}

int json_get(const jdoc_t *d, int obj, const char *key) {
  if (obj < 0 || obj >= d->nt || d->t[obj].type != J_OBJ) return -1;
  int len = (int)strlen(key);
  for (int k = obj + 1; k < d->nt && d->t[k].start < d->t[obj].end;) {
    // k is a key, k+1 its value
    if (d->t[k].type == J_STR && d->t[k].parent == obj && d->t[k].end - d->t[k].start == len && !memcmp(d->s + d->t[k].start, key, len))
      return k + 1 < d->nt ? k + 1 : -1;
    k = json_next(d, k + 1);
  }
  return -1;
}

int json_at(const jdoc_t *d, int arr, int i) {
  if (arr < 0 || arr >= d->nt || d->t[arr].type != J_ARR || i >= d->t[arr].size) return -1;
  int k = arr + 1;
  while (i-- > 0) k = json_next(d, k);
  return k;
}

int json_eq(const jdoc_t *d, int tok, const char *s) {
  if (tok < 0) return 0;
  int len = (int)strlen(s);
  return d->t[tok].end - d->t[tok].start == len && !memcmp(d->s + d->t[tok].start, s, len);
}

int json_bool(const jdoc_t *d, int tok, int dflt) {
  if (tok < 0 || d->t[tok].type != J_PRIM) return dflt;
  if (json_eq(d, tok, "true")) return 1;
  if (json_eq(d, tok, "false")) return 0;
  return json_int(d, tok, dflt) != 0;
}

long json_int(const jdoc_t *d, int tok, long dflt) {
  if (tok < 0 || d->t[tok].type != J_PRIM) return dflt;
  const char *p = d->s + d->t[tok].start, *e = d->s + d->t[tok].end;
  int neg = 0;
  if (p < e && *p == '-') { neg = 1; p++; }
  if (p >= e || *p < '0' || *p > '9') return dflt;
  long v = 0;
  for (; p < e && *p >= '0' && *p <= '9'; p++) v = v * 10 + (*p - '0');
  return neg ? -v : v;
}

int json_str(const jdoc_t *d, int tok, char *out, int cap) {
  if (tok < 0 || d->t[tok].type != J_STR) return -1;
  int o = 0;
  for (int i = d->t[tok].start; i < d->t[tok].end && o < cap - 1; i++) {
    char c = d->s[i];
    if (c == '\\' && i + 1 < d->t[tok].end) {
      c = d->s[++i];
      c = c == 'n' ? '\n' : c == 't' ? '\t' : c == 'r' ? '\r' : c;
    }
    out[o++] = c;
  }
  out[o] = 0;
  return o;
}

static int hexval(char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; }
int unhex(const char *s, uint8_t *out, int n) {
  for (int i = 0; i < n; i++) {
    int a = hexval(s[2 * i]), b = a < 0 ? -1 : hexval(s[2 * i + 1]);
    if (b < 0) return 0;
    out[i] = (uint8_t)(a << 4 | b);
  }
  return s[2 * n] == 0;
}
int json_hex(const jdoc_t *d, int tok, uint8_t *out, int n) {
  char buf[130];
  if (n > 64 || json_str(d, tok, buf, sizeof buf) != 2 * n) return 0;
  return unhex(buf, out, n);
}
void hex_of(const uint8_t *p, int n, char *out) {
  static const char h[] = "0123456789abcdef";
  for (int i = 0; i < n; i++) { out[2 * i] = h[p[i] >> 4]; out[2 * i + 1] = h[p[i] & 15]; }
  out[2 * n] = 0;
}

// ---- writer ----------------------------------------------------------------------------------------------------------
static void put(jw_t *w, char c) { if (w->n < w->cap - 1) w->b[w->n++] = c; else w->err = 1; w->b[w->n] = 0; }
static void puts_(jw_t *w, const char *s) { while (*s) put(w, *s++); }
static void sep(jw_t *w, const char *key) {
  if (!w->first) put(w, ',');
  w->first = 0;
  if (key) { put(w, '"'); puts_(w, key); put(w, '"'); put(w, ':'); }
}
void jw_init(jw_t *w, char *buf, int cap) { w->b = buf; w->n = 0; w->cap = cap; w->first = 1; w->err = 0; buf[0] = 0; }
void jw_obj(jw_t *w) { sep(w, 0); put(w, '{'); w->first = 1; }
void jw_key_obj(jw_t *w, const char *key) { sep(w, key); put(w, '{'); w->first = 1; }
void jw_end_obj(jw_t *w) { put(w, '}'); w->first = 0; }
void jw_arr(jw_t *w, const char *key) { sep(w, key); put(w, '['); w->first = 1; }
void jw_end_arr(jw_t *w) { put(w, ']'); w->first = 0; }
void jw_str(jw_t *w, const char *key, const char *v) {
  sep(w, key);
  put(w, '"');
  for (; *v; v++) {
    unsigned char c = (unsigned char)*v;
    if (c == '"' || c == '\\') { put(w, '\\'); put(w, (char)c); }
    else if (c == '\n') puts_(w, "\\n");
    else if (c < 32) put(w, ' ');
    else put(w, (char)c);
  }
  put(w, '"');
}
void jw_uint(jw_t *w, const char *key, unsigned long v) {
  sep(w, key);
  char t[12]; int i = 0;
  do { t[i++] = (char)('0' + v % 10); v /= 10; } while (v);
  while (i) put(w, t[--i]);
}
void jw_int(jw_t *w, const char *key, long v) {
  if (v < 0) { sep(w, key); put(w, '-'); w->first = 1; jw_uint(w, 0, (unsigned long)(-v)); }
  else jw_uint(w, key, (unsigned long)v);
}
void jw_bool(jw_t *w, const char *key, int v) { sep(w, key); puts_(w, v ? "true" : "false"); }
void jw_hex(jw_t *w, const char *key, const uint8_t *p, int n) {
  char t[130];
  if (n > 64) n = 64;
  hex_of(p, n, t);
  jw_str(w, key, t);
}
void jw_raw(jw_t *w, const char *key, const char *json, int n) { sep(w, key); for (int i = 0; i < n; i++) put(w, json[i]); }
