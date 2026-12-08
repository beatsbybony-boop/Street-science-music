#!/usr/bin/env python3
"""Ensure the retired centre-point DEM workflow cannot write terrain."""
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SCRIPT = ROOT / "tools" / "fetch_lewistown_dem.py"


def main():
    with tempfile.TemporaryDirectory() as temp:
        output = Path(temp) / "terrain_data.h"
        result = subprocess.run(
            [sys.executable, str(SCRIPT),
             "--center-lat", "40.5976", "--center-lon", "-77.5749",
             "--georef-verified", "--out", str(output)],
            text=True, capture_output=True, check=False,
        )
        assert result.returncode == 2, (result.returncode, result.stderr)
        assert "Refusing to bake terrain" in result.stderr, result.stderr
        assert not output.exists(), "Deprecated downloader unexpectedly wrote terrain"
    print("Legacy DEM safety test passed: centre-point workflow is disabled.")


if __name__ == "__main__":
    main()
