#!/usr/bin/env python3
"""Enrich provisional Lewistown NGS controls with the official PID service.

This is a control-quality review, not an alignment solver. It never changes
candidate coordinates or authorizes runtime integration.
"""
import argparse
import json
import urllib.parse
import urllib.request
from pathlib import Path

PID_URL = "https://geodesy.noaa.gov/api/nde/pid"


def fetch_pid_details(pids, opener=urllib.request.urlopen):
    if not pids:
        return []
    query = urllib.parse.urlencode({"pid": ",".join(pids)})
    request = urllib.request.Request(
        f"{PID_URL}?{query}",
        headers={"User-Agent": "StreetScience-NGS-Control-Review/1.0"},
    )
    with opener(request, timeout=25) as response:
        payload = json.loads(response.read().decode("utf-8"))
    if not isinstance(payload, list):
        raise RuntimeError("unexpected NGS PID response shape")
    return payload


def assess_control(inventory, detail, coordinate_tolerance_deg=0.00002):
    lon = float(detail.get("lon"))
    lat = float(detail.get("lat"))
    inv_lon = float(inventory["longitude"])
    inv_lat = float(inventory["latitude"])
    coordinate_match = (
        abs(lon - inv_lon) <= coordinate_tolerance_deg
        and abs(lat - inv_lat) <= coordinate_tolerance_deg
    )
    pos_source = str(detail.get("posSource", "")).strip().upper()
    pos_datum = str(detail.get("posDatum", "")).strip()
    pos_order = str(detail.get("posOrder", "")).strip()
    condition = str(detail.get("condition", "")).strip().upper()
    stability = str(detail.get("stability", "")).strip().upper()
    recovered = str(detail.get("lastRecovered", "")).strip()
    # Require current/recent field recovery before treating a passive mark as
    # a practical checkpoint. GOOD alone is historical status, not proof it
    # remains recoverable today.
    reasons = []
    if not coordinate_match:
        reasons.append("PID service coordinates differ from inventory coordinates")
    if pos_source != "ADJUSTED" or not pos_order:
        reasons.append("horizontal position is not explicitly ADJUSTED with an order")
    if not pos_datum:
        reasons.append("horizontal datum is missing")
    if condition != "GOOD":
        reasons.append("latest recorded mark condition is not GOOD")
    if not recovered or not recovered.isdigit() or len(recovered) not in {4, 8}:
        reasons.append("no usable last-recovered year/date is recorded")
    elif int(recovered[:4]) < 2020:
        reasons.append("last recorded recovery is older than 2020; field recovery needed")
    elif len(recovered) != 8:
        reasons.append("last-recovered year is present but no complete date is recorded")
    if stability not in {"A", "B", "C"}:
        reasons.append("stability class is missing or unsuitable")
    return {
        "pid": detail.get("pid"),
        "name": detail.get("name"),
        "coordinates_match_inventory": coordinate_match,
        "longitude": lon,
        "latitude": lat,
        "position_datum": pos_datum,
        "position_source": pos_source,
        "position_order": pos_order,
        "stability": stability,
        "condition": condition,
        "last_recovered": recovered,
        "last_recovered_by": detail.get("lastRecoveredBy"),
        "monument_type": detail.get("monumentType"),
        "stamping": detail.get("stamping"),
        "setting": detail.get("setting"),
        "network_accuracy_hz_cm": detail.get("netAccHz"),
        "review_status": "needs_field_recovery_or_rejection" if reasons else "eligible_for_checkpoint_screening",
        "review_reasons": reasons,
        "datasheet_url": f"https://www.ngs.noaa.gov/cgi-bin/ds_mark.prl?PidBox={detail.get('pid')}",
        "passive_mark_url": f"https://geodesy.noaa.gov/datasheets/passive-marks/index.html?PID={detail.get('pid')}",
    }


def audit(input_path, output_path, fetcher=fetch_pid_details):
    source = json.loads(Path(input_path).read_text(encoding="utf-8"))
    provisional = [row for row in source.get("controls", [])
                   if row.get("eligible_for_alignment_check") and row.get("pid")]
    pids = [row["pid"] for row in provisional]
    details = fetcher(pids)
    by_pid = {row.get("pid"): row for row in details}
    reviews = []
    for row in provisional:
        detail = by_pid.get(row["pid"])
        if not detail:
            reviews.append({
                "pid": row["pid"], "name": row.get("name"),
                "review_status": "unavailable",
                "review_reasons": ["NGS PID service returned no record"],
            })
        else:
            reviews.append(assess_control(row, detail))
    report = {
        "source": "NOAA NGS Data Explorer PID service",
        "service_url": PID_URL,
        "input_inventory": str(input_path),
        "provisional_control_count": len(provisional),
        "returned_detail_count": len(details),
        "reviewed_controls": reviews,
        "checkpoint_ready_count": sum(
            row.get("review_status") == "eligible_for_checkpoint_screening"
            for row in reviews
        ),
        "alignment_verified": False,
        "runtime_integration_authorized": False,
        "note": (
            "PID-service attributes are a screening aid, not a substitute for "
            "the authoritative full text datasheet or a current field recovery. "
            "No mark has been matched to an independently surveyed image point; "
            "no fit/holdout residuals have been computed."
        ),
    }
    out = Path(output_path)
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    print(json.dumps({
        "provisional_control_count": report["provisional_control_count"],
        "returned_detail_count": report["returned_detail_count"],
        "checkpoint_ready_count": report["checkpoint_ready_count"],
        "alignment_verified": False,
    }, indent=2))
    return report


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--inventory", default="build/ngs_control_candidates.json")
    parser.add_argument("--out", default="build/ngs_pid_detail_review.json")
    args = parser.parse_args()
    audit(args.inventory, args.out)


if __name__ == "__main__":
    main()
