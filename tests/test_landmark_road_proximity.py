#!/usr/bin/env python3
import sys
sys.path.insert(0, "tools")
from audit_landmark_road_proximity import audit, point_segment_distance, lonlat_to_web_mercator

assert abs(point_segment_distance(1, 1, (0, 0), (2, 0)) - 1) < 1e-9
x, y = lonlat_to_web_mercator(-77.57488, 40.59761)
roads = {"features": [{
    "geometry": {"type": "LineString", "coordinates": [[x - 20, y], [x + 20, y]]},
    "properties": {"feat_name": "MAIN", "feat_type": "ST", "municipali": "LEWISTOWN"}
}]}
controls = [{"name": "Monument Square", "longitude": "-77.57488", "latitude": "40.59761"}]
result = audit(controls, roads)
assert result["control_count"] == 1
assert result["road_segment_count"] == 1
assert result["controls"][0]["nearest_distance_m"] < 0.01
assert result["controls"][0]["nearest_roads"][0]["name"] == "MAIN ST"
print("Landmark-to-road proximity tests passed.")
