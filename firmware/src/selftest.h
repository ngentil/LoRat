// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
// 1 if the board's patterns match tests/protocol-vectors.json. scratch: at least selftest_scratch() bytes of working space
int selftest_vectors(char *why, int cap, void *scratch, int scratch_len);
int selftest_scratch(void);
