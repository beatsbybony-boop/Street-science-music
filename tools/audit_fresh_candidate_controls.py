#!/usr/bin/env python3
"""Check fresh 5 km candidate landmark coordinates against its declared UTM grid.

This is a coordinate-convention and pin-consistency audit, NOT independent
proof that County GIS roads match the orthophoto. It deliberately leaves
alignment_verified false and never authorizes runtime integration.
"""
import argparse
import csv
import json
import math
from pathlib import Path
from pyproj import Transformer


def audit(controls, manifest, tolerance_tiles=0.03):
    extent = manifest["extent_m"]
    width = int(round(extent[0] / manifest["metres_per_tile"]))
    height = int(round(extent[1] / manifest["metres_per_tile"]))
    if width != 512 or height != 512 or abs(extent[0] - extent[1]) > 1e-6:
        raise ValueError("fresh candidate must be a square 512x512 grid")
    origin = manifest["origin"]
    if manifest.get("projection") != "EPSG:32618":
        raise ValueError("unexpected candidate projection")
    if "north-up" not in manifest.get("orientation", ""):
        raise ValueError("candidate orientation must be explicitly north-up")
    project = Transformer.from_crs("EPSG:4326", "EPSG:32618", always_xy=True)
    ox, oy = project.transform(float(origin["longitude"]), float(origin["latitude"]))
    radius_x, radius_y = extent[0] / 2.0, extent[1] / 2.0
    landmark_pins = manifest.get("landmarks", {})
    checked = []
    errors = []
    for row in controls:
        name = row["name"].strip()
        east, north = project.transform(float(row["longitude"]), float(row["latitude"]))
        tx = (east - ox + radius_x) / manifest["metres_per_tile"]
        ty = (radius_y - (north - oy)) / manifest["metres_per_tile"]
        if not (0.0 <= tx < width and 0.0 <= ty < height):
            errors.append(f"{name}: control falls outside candidate extent")
            continue
        if name not in landmark_pins:
            errors.append(f"{name}: missing from candidate landmark pins")
            continue
        px, py = landmark_pins[name]
        dx, dy = float(px) - tx, float(py) - ty
        residual = math.hypot(dx, dy)
        checked.append({
            "name": name,
            "expected_tile": [round(tx, 4), round(ty, 4)],
            "manifest_tile": [float(px), float(py)],
            "residual_tiles": round(residual, 5),
            "residual_metres": round(residual * manifest["metres_per_tile"], 3),
        })
        if residual > tolerance_tiles:
            errors.append(f"{name}: manifest pin differs by {residual:.4f} tiles")
    anchor_rows = [r for r in controls if r["name"].strip() == origin["name"]]
    if len(anchor_rows) != 1:
        errors.append("origin must match exactly one landmark control")
    elif (abs(float(anchor_rows[0]["longitude"]) - float(origin["longitude"])) > 1e-8 or
          abs(float(anchor_rows[0]["latitude"]) - float(origin["latitude"])) > 1e-8):
        errors.append("candidate origin does not match its named control")
    required = {"Monument Square", "Embassy Theatre", "Lewistown Station",
                "Mitchell Field", "Old Stone Arch Bridge"}
    missing = sorted(required - {r["name"].strip() for r in controls})
    if missing:
        errors.append("missing required controls: " + ", ".join(missing))
    return {
        "status": "candidate_control_coordinates_consistent" if not errors else "candidate_control_audit_failed",
        "control_count": len(controls),
        "checked_count": len(checked),
        "grid_dimensions": [width, height],
        "extent_m": extent,
        "metres_per_tile": manifest["metres_per_tile"],
        "projection": manifest["projection"],
        "origin": origin,
        "controls": checked,
        "errors": errors,
        "alignment_verified": False,
        "runtime_integration_authorized": False,
        "scope_note": "Checks declared UTM grid, scale, axis convention, origin, and landmark pin consistency only. It does not independently verify source-road or orthophoto alignment.",
    }


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--controls", default="data/lewistown_landmark_controls.csv")
    ap.add_argument("--manifest", required=True)
    ap.add_argument("--out", default="build/fresh_candidate_control_audit.json")
    args = ap.parse_args()
    with open(args.controls, newline="", encoding="utf-8-sig") as f:
        controls = list(csv.DictReader(f))
    manifest = json.loads(Path(args.manifest).read_text(encoding="utf-8"))
    report = audit(controls, manifest)
    out = Path(args.out)
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    print(json.dumps({k: report[k] for k in (
        "status", "control_count", "checked_count", "errors",
        "alignment_verified", "runtime_integration_authorized"
    )}, indent=2))
    if report["errors"]:
        raise SystemExit(1)


if __name__ == "__main__":
    main()
