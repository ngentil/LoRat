// SPDX-License-Identifier: AGPL-3.0-or-later
// Start-up that can't loop. Each part of starting is noted in memory that a restart keeps. If the board crashes or hangs in one, it
// restarts, leaves that part out, and says over USB where it stopped. Unplugging it, or Restart in the app, tries everything again.
#pragma once
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
enum { ST_BOOT = 1, ST_PSRAM, ST_RADIO, ST_SETTINGS, ST_LISTEN, ST_REST, ST_RUNNING };
void start_begin(void);          // reads what the last start left, and starts the watchdog
void start_stage(int stage);     // now doing this
int start_skipped(int stage);    // it stopped here last time: leave it out
void start_step(int step);        // how far into it: a small number, for the report
void start_alive(void);         // still starting, and about to do something that takes seconds, like sending: the watchdog counts from here
void start_remark(const char *what);   // something failed, without crashing
enum { PSRAM_SETUPS = 3 };
int start_setup(void);           // which PSRAM set-up to begin with: the ones before it hung
void start_setup_is(int setup);
void start_done(void);           // up and running: the watchdog is off
const char *start_note(void);    // what happened last time, for the app and the log. "" if nothing did
#ifdef __cplusplus
}
#endif
