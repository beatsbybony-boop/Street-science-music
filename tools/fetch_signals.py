#!/usr/bin/env python3
"""Traffic signals mapped in OpenStreetMap inside the game area."""
import json
from fetch_osm_reference import fetch
q = '[out:json][timeout:90];(node["highway"="traffic_signals"](40.574,-77.606,40.621,-77.545);node["crossing"="traffic_signals"](40.574,-77.606,40.621,-77.545););out body;'
e = fetch(q)["elements"]
json.dump(e, open("out/signals.json", "w"), indent=1)
print(len(e), "signal nodes")
for n in e: print(round(n["lat"], 6), round(n["lon"], 6), n.get("tags", {}))
