// The board's own vector check, run on the PC with the plain C SHA-256.
#include <stdio.h>
#include "selftest.h"
static char scratch[8192];
int main(void) { char why[80]; int ok = selftest_vectors(why, sizeof why, scratch, sizeof scratch); printf("%s: %s\n", ok ? "pass" : "FAIL", why); return !ok; }
