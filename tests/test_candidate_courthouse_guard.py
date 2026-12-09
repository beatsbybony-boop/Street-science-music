#!/usr/bin/env python3
"""Guard against placing the legacy courthouse belfry on the Embassy Theatre."""
from pathlib import Path

source = Path("tools/build_runtime_map_candidate_v2.py").read_text(encoding="utf-8")
assert "#define COURT_X -1" in source
assert "#define COURT_Y -1" in source
assert "#define COURT_X {int(spots[3][0])}" not in source
assert "#define COURT_Y {int(spots[3][1])}" not in source
print("candidate courthouse landmark guard: ok")
