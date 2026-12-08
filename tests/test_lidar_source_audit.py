#!/usr/bin/env python3
"""Unit tests for the LiDAR GeoTIFF source metadata preflight."""
from types import SimpleNamespace

import importlib.util
from pathlib import Path

_spec = importlib.util.spec_from_file_location(
    "inspect_lidar_dem", Path(__file__).resolve().parents[1] / "tools" / "inspect_lidar_dem.py"
)
_module = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(_module)
EXPECTED_EPSG = _module.EXPECTED_EPSG
inspect_dataset = _module.inspect_dataset


class FakeCRS:
    def to_epsg(self):
        return EXPECTED_EPSG


class FakeWktCRS:
    is_projected = True

    def to_epsg(self):
        return None

    def to_wkt(self):
        return ('PROJCS["UTM",GEOGCS["D_NAD_1983_2011",'
                'DATUM["NAD83_National_Spatial_Reference_System_2011"],'
                'PROJECTION["Transverse_Mercator"],'
                'PARAMETER["central_meridian",-75],'
                'PARAMETER["false_easting",500000],'
                'PARAMETER["scale_factor",0.9996]]')


class FakeDataset:
    crs = FakeCRS()
    count = 1
    width = 1500
    height = 1500
    transform = SimpleNamespace(a=1.0, e=-1.0)
    bounds = SimpleNamespace(left=600000.0, bottom=4498000.0,
                              right=601500.0, top=4499500.0)
    dtypes = ["float32"]
    nodata = -9999.0

    def tags(self):
        return {"AREA_OR_POINT": "Area", "VERTICAL_DATUM": "NAVD88 GEOID12B"}


def main():
    result = inspect_dataset(FakeDataset())
    assert result["crs"] == "EPSG:6347"

    wkt_dataset = FakeDataset()
    wkt_dataset.crs = FakeWktCRS()
    try:
        inspect_dataset(wkt_dataset)
    except ValueError:
        pass
    else:
        raise AssertionError("Ambiguous WKT was accepted without PASDA metadata gate")
    assert inspect_dataset(wkt_dataset, allow_nad83_2011_wkt=True)["crs"] == "EPSG:6347"
    assert result["cell_size_m"] == [1.0, 1.0]
    assert result["vertical_datum_tag"] == "NAVD88 GEOID12B"
    assert result["source_bare_earth_verified"] is False

    bad = FakeDataset()
    bad.crs = SimpleNamespace(to_epsg=lambda: 32618)
    try:
        inspect_dataset(bad)
    except ValueError as exc:
        assert "Expected EPSG:6347" in str(exc)
    else:
        raise AssertionError("Wrong horizontal CRS was accepted")

    bad = FakeDataset()
    bad.transform = SimpleNamespace(a=5.0, e=-5.0)
    try:
        inspect_dataset(bad)
    except ValueError as exc:
        assert "cell size" in str(exc)
    else:
        raise AssertionError("Coarse DEM was accepted")

    print("LiDAR source audit tests passed: CRS, resolution, datum tag, bare-earth caution.")


if __name__ == "__main__":
    main()
