#!/usr/bin/env python3
"""Turns tests/protocol-vectors.json into a C header, so the board checks its own patterns against the same vectors
as the PC. Run by the firmware's Makefile."""
import json, sys

v = json.load(open(sys.argv[1]))
out = ["// Made by tools/make_vectors_h.py from tests/protocol-vectors.json. Don't edit.", "#pragma once", "#include <stdint.h>"]
def arr(name, spots):
    flat = [s for sym in spots for s in sym]
    out.append(f"static const uint8_t {name}[{len(flat)}] = {{{','.join(map(str, flat))}}};")
    return len(spots)
out.append(f'static const char VEC_GROUP[] = "{v["group_key_hex"]}", VEC_RANDOM[] = "{v["random_hex"]}", VEC_RANDOM_B[] = "{v["answerer_random_hex"]}";')
rows = []
for i, c in enumerate(v["cases"]):
    nm = arr(f"VEC_M{i}", c["message_spots"]); na = arr(f"VEC_A{i}", c["answer_spots"])
    rows.append(f'{{"{c["tx"]}","{c["rx"]}",{int(c["key"] == "session")},{c["slot"]},{c["number"]},{c["try"]},"{c["message_hex"]}","{c["answer_hex"]}",VEC_M{i},{nm},VEC_A{i},{na}}}')
lo = v["lost"]
nl = arr("VEC_LOST", lo["message_spots"])
out.append("typedef struct { const char *tx, *rx; int session; uint32_t slot; int number, attempt; const char *msg, *ans;"
           " const uint8_t *mspots; int nm; const uint8_t *aspots; int na; } vec_case_t;")
out.append(f"static const vec_case_t VEC_CASES[{len(rows)}] = {{" + ",\n  ".join(rows) + "};")
out.append(f'static const struct {{ const char *tx, *rx; int attempt; const uint8_t *spots; int n; }} VEC_LOST_CASE = {{"{lo["tx"]}","{lo["rx"]}",{lo["try"]},VEC_LOST,{nl}}};')
open(sys.argv[2], "w").write("\n".join(out) + "\n")
