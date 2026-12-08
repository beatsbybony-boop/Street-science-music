#!/usr/bin/env python3
"""Offline tests for the PASDA LiDAR tile-index query utility."""
import importlib.util
from pathlib import Path

path = Path(__file__).resolve().parents[1] / "tools" / "find_pasda_lidar_tiles.py"
spec = importlib.util.spec_from_file_location("find_pasda_lidar_tiles", path)
module = importlib.util.module_from_spec(spec)
spec.loader.exec_module(module)


def main():
    url = module.build_query_url((-77.59, 40.58, -77.55, 40.61))
    assert "geometry=-77.59%2C40.58%2C-77.55%2C40.61" in url
    assert "outFields=Name%2CBare_Earth_DEM" in url
    assert "inSR=4326" in url and "outSR=4326" in url

    rows = module.parse_features({
        "features": [{
            "attributes": {
                "Name": "USNG tile A",
                "Bare_Earth_DEM": "https://example.invalid/tile.img",
                "First_Return_DSM": "dsm.img",
                "Intensity": "intensity.tif",
                "LAS": "tile.las",
                "Nav_Source": "USGS 2017",
            },
            "geometry": {"rings": [[[1, 2], [3, 2], [3, 4], [1, 2]]]},
        }]
    })
    assert len(rows) == 1
    assert rows[0]["tile_name"] == "USNG tile A"
    assert rows[0]["bare_earth_dem"].endswith("tile.img")
    assert rows[0]["geometry"]["rings"]

    try:
        module.parse_features({"error": {"message": "bad query"}})
    except ValueError as exc:
        assert "bad query" in str(exc)
    else:
        raise AssertionError("ArcGIS error payload was not rejected")
    class FakeResponse:
        def __init__(self, payload):
            self.payload = payload
        def __enter__(self):
            return self
        def __exit__(self, *args):
            return False
        def read(self):
            import json
            return json.dumps(self.payload).encode("utf-8")

    calls = []
    pages = [
        {"features": [{"attributes": {"Name": "tile-1", "Bare_Earth_DEM": "one.img"},
                       "geometry": {"rings": []}}], "exceededTransferLimit": True},
        {"features": [{"attributes": {"Name": "tile-2", "Bare_Earth_DEM": "two.img"},
                       "geometry": {"rings": []}}], "exceededTransferLimit": False},
    ]
    def fake_opener(request, timeout=60):
        calls.append(request.full_url)
        return FakeResponse(pages[len(calls) - 1])

    fetched = module.fetch_tiles((-77.59, 40.58, -77.55, 40.61), opener=fake_opener)
    assert [row["tile_name"] for row in fetched] == ["tile-1", "tile-2"]
    assert len(calls) == 2
    assert "resultOffset=0" in calls[0]
    assert "resultOffset=1" in calls[1]

    # A transient ArcGIS HTTP 500 should be retried before failing the run.
    from urllib.error import HTTPError
    retry_calls = []
    def flaky_opener(request, timeout=60):
        retry_calls.append(request.full_url)
        if len(retry_calls) == 1:
            raise HTTPError(request.full_url, 500, "temporary outage", {}, None)
        return FakeResponse({"features": [], "exceededTransferLimit": False})
    retried = module.fetch_tiles((-77.59, 40.58, -77.55, 40.61),
                                 opener=flaky_opener, sleep=lambda _: None)
    assert retried == [] and len(retry_calls) == 2

    print("PASDA tile-index tests passed: query params, tile fields, geometry, API errors, pagination.")


if __name__ == "__main__":
    main()
