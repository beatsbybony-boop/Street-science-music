#!/usr/bin/env python3
import importlib.util

spec = importlib.util.spec_from_file_location("topology", "tools/rank_junction_topology.py")
mod = importlib.util.module_from_spec(spec)
spec.loader.exec_module(mod)

roads = [
    {"type":"Feature","properties":{},"geometry":{"type":"LineString","coordinates":[[0,0],[1,0]]}},
    {"type":"Feature","properties":{},"geometry":{"type":"LineString","coordinates":[[1,0],[2,0]]}},
    {"type":"Feature","properties":{},"geometry":{"type":"LineString","coordinates":[[1,0],[1,1]]}},
]
nodes = mod.junctions(roads, snap=0.01)
assert len(nodes) == 1, nodes
assert nodes[0]["degree"] == 3, nodes
assert len(nodes[0]["gaps"]) == 3
assert mod.signature_distance(nodes[0], nodes[0]) == 0
assert mod.signature_distance(nodes[0], {"degree":4,"gaps":[.25]*4}) is None
other = dict(nodes[0], neighbour_degrees=[4, 4, 4])
assert mod.signature_distance(nodes[0], other) > 0
print("Junction topology tests passed: split polylines, T-junction and signature ranking.")
