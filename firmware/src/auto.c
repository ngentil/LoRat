// SPDX-License-Identifier: AGPL-3.0-or-later
#include "auto.h"
#include <string.h>

auto_t auto_board;

#define GAIN_MIN 35
#define GAIN_MAX 76
#define POWER_STEP 2                   // dBm: the chip's own step

// First guesses, to be tuned from real logs.
void auto_defaults(auto_set_t *s, int slow) {
  s->low = 40; s->high = 80; s->better = 8; s->full = -32; s->readings = 4; s->calm = 4; s->gain_step = 6; s->rest_s = slow ? 1800 : 900;
  s->silent_s = 300; s->search_s = slow ? 180 : 90;
}
const char *auto_check(const auto_set_t *s) {
  if (s->low < 1 || s->high > 255 || s->high < s->low + 10) return "auto: high has to be at least 10 above low, and both 1 to 255";
  if (s->better < 1 || s->better > 100) return "auto: better is 1 to 100";
  if (s->full < -80 || s->full > 0) return "auto: full is -80 to 0";
  if (s->readings < 1 || s->readings > 50 || s->calm < 1 || s->calm > 100) return "auto: readings is 1 to 50, calm 1 to 100";
  if (s->gain_step < 1 || s->gain_step > 20) return "auto: gain_step is 1 to 20";
  if (s->rest_s < 10 || s->silent_s < 60 || s->search_s < 20) return "auto: rest_s from 10, silent_s from 60, search_s from 20";
  return 0;
}
static int within(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }
static void note(auto_t *a, uint32_t now, int why, int rx, int tx) {
  auto_log_t *l = &a->log[a->logged++ % AUTO_LOG];
  l->ms = now; l->why = (uint8_t)why; l->dbm = (uint8_t)a->dbm; l->gain = (uint8_t)a->gain;
  l->rx = (uint8_t)within(rx, 0, 255); l->tx = (uint8_t)within(tx, 0, 255);
}
static void fresh(auto_t *a) { a->rx = a->tx = a->tries = 0; a->n = 0; }
void auto_start(auto_t *a, int mode, int max_dbm, int user_gain, uint32_t now) {
  // the log and the numbers stay
  memset(&a->mode, 0, (size_t)((char *)a->log - (char *)&a->mode));
  a->mode = mode; a->max_dbm = a->dbm = a->good_dbm = a->told_dbm = max_dbm; a->user_gain = a->gain = a->good_gain = a->told_gain = user_gain;
  a->dir = 1; a->heard_ms = a->search_ms = now; a->rest_until = a->down_after = now;
  if (mode) note(a, now, AU_START, 0, 0);
}
// When it's only watching, the board goes on using the user's settings. Each decision starts from those again, or it would drift off into
// settings that nobody has tried.
static void decided(auto_t *a, uint32_t now, int why, int rx, int tx) {
  note(a, now, why, rx, tx);
  if (a->mode == AUTO_WATCH) { a->dbm = a->max_dbm; a->gain = a->user_gain; a->trying = 0; a->rest_until = now + (uint32_t)a->set.rest_s * 1000u; }
}
void auto_reading(auto_t *a, uint32_t now, int rx, int rx_dbm, int tx, int tries) {
  const auto_set_t *s = &a->set;
  if (!a->mode) return;
  a->heard_ms = now;
  if (rx_dbm >= s->full && a->gain > GAIN_MIN) {             // don't wait for an average
    if (a->mode == AUTO_WATCH && (int32_t)(now - a->rest_until) < 0) return;
    a->gain = within(a->gain - s->gain_step, GAIN_MIN, GAIN_MAX); a->trying = 0; a->dir = -1; fresh(a);
    decided(a, now, AU_SWAMPED, rx, tx);
    return;
  }
  a->rx += rx; a->tx += tx; a->tries += tries;
  if (++a->n < s->readings) return;
  const int n = a->n, r = a->rx / n, t = a->tx / n, retried = a->tries * 2 >= n * 3;      // one and a half tries each, or more
  fresh(a);
  if (a->trying) {                                           // was that gain any better?
    a->trying = 0;
    if (r < a->before + s->better) {
      a->gain = a->old_gain; a->dir = -a->dir; a->rest_until = now + (uint32_t)s->rest_s * 1000u / (a->dir > 0 ? 1 : 8);   // the other way soon, then a long rest
      decided(a, now, AU_GAIN_BACK, r, t);
      return;
    }
    a->good_gain = a->gain;
    decided(a, now, AU_GAIN_KEPT, r, t);
  } else { a->good_dbm = a->dbm; a->good_gain = a->gain; }
  if (a->mode == AUTO_WATCH && (int32_t)(now - a->rest_until) < 0) return;                    // it has said what it would do
  // one change at a time, and then see what it did
  if ((t < s->low || (retried && t < s->high)) && a->dbm < a->max_dbm) {
    a->calm = 0; a->dbm = within(a->dbm + POWER_STEP, 0, a->max_dbm); a->down_after = now + (uint32_t)s->rest_s * 1000u;
    decided(a, now, AU_POWER_UP, r, t);
  } else if (r < s->low && (int32_t)(now - a->rest_until) >= 0) {
    if (a->gain >= GAIN_MAX) a->dir = -1;
    if (a->gain <= GAIN_MIN) a->dir = 1;
    a->calm = 0; a->before = r; a->old_gain = a->gain; a->trying = 1;
    a->gain = within(a->gain + a->dir * s->gain_step, GAIN_MIN, GAIN_MAX);
    decided(a, now, AU_GAIN_TRY, r, t);
  } else if (t > s->high && !retried && a->dbm > 0 && (int32_t)(now - a->down_after) >= 0) {
    if (++a->calm >= s->calm) { a->calm = 0; a->dbm = within(a->dbm - POWER_STEP, 0, a->max_dbm); decided(a, now, AU_POWER_DOWN, r, t); }
  } else a->calm = 0;
}
int auto_poll(auto_t *a, uint32_t now, int locked) {
  static const uint8_t OTHERS[] = {60, 40, 76, 50};
  if (!a->mode) return 0;
  const int gain = a->gain;
  const uint32_t each = (uint32_t)a->set.search_s * 1000u;
  if (locked && !a->locked) {                                // found it, with this gain: start from here
    a->locked = 1; a->heard_ms = now; a->search = 0; fresh(a);
    note(a, now, AU_FOUND, 0, 0);
  } else if (a->locked && (!locked || (int32_t)(now - a->heard_ms) > (int32_t)a->set.silent_s * 1000)) {
    a->locked = 0; a->trying = a->calm = a->search = 0; a->search_ms = now; fresh(a);
    a->dbm = a->max_dbm; a->gain = a->good_gain;             // whatever was being tried is dropped too
    note(a, now, AU_LOST, 0, 0);
  } else if (!locked && a->mode == AUTO_ON && now - a->search_ms >= each) {
    // Still nothing. The gain could be what's wrong, so every other turn is a different one.
    a->search_ms = now; a->search++;
    a->gain = a->search & 1 ? OTHERS[a->search / 2 % 4] : a->good_gain;
    if (a->gain != gain) note(a, now, AU_SEARCH, 0, 0);
  }
  const int changed = a->dbm != a->told_dbm || a->gain != a->told_gain;      // auto_reading changes them too
  a->told_dbm = a->dbm; a->told_gain = a->gain;
  return changed;
}
