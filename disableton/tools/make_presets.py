#!/usr/bin/env python3
"""Writes Disableton's factory device presets into resources/presets/Devices/.

Each preset is a magda.preset version 1 file (third_party/magda-sdk/docs/preset.md): values in
the device's own units, keyed by stable parameter id; a control a preset leaves out keeps the
device's default. Run from the repository root after changing a preset below:

    python3 disableton/tools/make_presets.py
"""

import json
import pathlib
import uuid

ROOT = pathlib.Path(__file__).resolve().parents[2]
OUT = ROOT / "resources" / "presets" / "Devices"
NAMESPACE = uuid.UUID("6f1c5e1a-3d0b-4c8e-9a51-d15ab1e70000")

# Device folder (the device's name in the app), plugin id, then each preset's controls by the
# parameter's name in the app. Discrete controls take the choice's position, from 0.
PRESETS = {
    ("Compressor", "magda_compressor"): {
        # Disableton's own tunings. Engine: 0 Clean, 1 Glue. Detector: 0 Peak, 1 RMS.
        "Flatten": {
            "Threshold": -40.0, "Ratio": 30.0, "Attack": 0.3, "Release": 40.0, "Knee": 0.0,
            "Makeup": 0.0, "Autogain": 1, "Detector": 0,
        },
        "Flatten Soft": {
            "Threshold": -32.0, "Ratio": 12.0, "Attack": 2.0, "Release": 80.0, "Knee": 6.0,
            "Autogain": 1, "Detector": 1,
        },
        "Gentle Squash": {
            "Threshold": -20.0, "Ratio": 2.0, "Attack": 25.0, "Release": 200.0, "Knee": 10.0,
            "Makeup": 2.0, "Detector": 1,
        },
        "Vocal Leveler": {
            "Threshold": -24.0, "Ratio": 3.5, "Attack": 4.0, "Release": 120.0, "Knee": 8.0,
            "Makeup": 4.0, "Detector": 1, "SC HPF": 120.0,
        },
        "Drum Snap": {
            "Threshold": -22.0, "Ratio": 6.0, "Attack": 18.0, "Release": 70.0, "Knee": 3.0,
            "Makeup": 5.0,
        },
        "Bass Hold": {
            "Threshold": -26.0, "Ratio": 4.0, "Attack": 12.0, "Release": 180.0, "Knee": 6.0,
            "Makeup": 4.0, "Detector": 1,
        },
        "Parallel Smash": {
            "Threshold": -45.0, "Ratio": 20.0, "Attack": 0.5, "Release": 90.0, "Knee": 0.0,
            "Makeup": 18.0, "Mix": 0.35,
        },
        "Sidechain Duck": {
            "Threshold": -34.0, "Ratio": 10.0, "Attack": 0.3, "Release": 160.0, "Knee": 2.0,
        },
        "Brick Ceiling": {
            "Threshold": -4.0, "Ratio": 50.0, "Attack": 0.1, "Release": 50.0, "Knee": 0.0,
        },
        "Bus Glue": {
            "Engine": 1, "Threshold": -14.0, "Ratio": 2.0, "Attack": 10.0, "Release": 300.0,
            "Knee": 6.0, "Makeup": 2.0, "FBFF": 0.4,
        },
        "Master Touch": {
            "Engine": 1, "Threshold": -10.0, "Ratio": 1.5, "Attack": 30.0, "Release": 400.0,
            "Knee": 12.0, "Makeup": 1.0, "FBFF": 0.6,
        },
    },
    ("Bus Compressor", "magda_bus_compressor"): {
        # Ratio: 0 1.5:1, 1 2:1, 2 4:1, 3 10:1. Attack: 0 0.03 ms ... 6 30 ms.
        # Release: 0 0.1 s, 1 0.2 s, 2 0.4 s, 3 0.6 s, 4 0.8 s, 5 1.2 s, 6 Auto.
        "Drum Bus Glue": {
            "Threshold": -18.0, "Ratio": 2, "Attack": 5, "Release": 6, "Makeup": 4.0,
            "SC HPF": 80.0,
        },
        "Mix Bus Gentle": {
            "Threshold": -12.0, "Ratio": 1, "Attack": 6, "Release": 6, "Makeup": 2.0,
            "SC HPF": 60.0,
        },
        "Master Polish": {
            "Threshold": -8.0, "Ratio": 0, "Attack": 6, "Release": 6, "Makeup": 1.0,
            "Range": 3.0, "Soft Clip": 1,
        },
        "Parallel Slam": {
            "Threshold": -35.0, "Ratio": 3, "Attack": 1, "Release": 0, "Makeup": 16.0,
            "Mix": 0.4,
        },
        "Sidechain Pump": {
            "Threshold": -30.0, "Ratio": 3, "Attack": 0, "Release": 1, "Range": 18.0,
        },
        "Snappy Drums": {
            "Threshold": -20.0, "Ratio": 2, "Attack": 6, "Release": 0, "Makeup": 5.0,
        },
        "Vocal Glue": {
            "Threshold": -16.0, "Ratio": 1, "Attack": 4, "Release": 2, "Makeup": 3.0,
            "SC HPF": 150.0,
        },
    },
}


def slug(name):
    # As CompiledEffect's slotOf: spaces to underscores, lower case.
    return name.replace(" ", "_").lower()


def main():
    for (folder, plugin_id), presets in PRESETS.items():
        directory = OUT / folder
        directory.mkdir(parents=True, exist_ok=True)
        for name, controls in presets.items():
            document = {
                "format": "magda.preset",
                "version": 1,
                "id": str(uuid.uuid5(NAMESPACE, f"{plugin_id}/{name}")),
                "writer": "Disableton factory presets",
                "deviceType": plugin_id,
                "deviceVersion": 1,
                "name": name,
                "author": "Disableton",
                "tags": [folder.lower()],
                "created": "2026-12-17T00:00:00Z",
                "valueDomain": "display",
                "parameters": {f"{plugin_id}_{slug(k)}": float(v) for k, v in controls.items()},
                "device": {"kind": "magda", "state": {"schema": 2, "device": plugin_id}},
            }
            path = directory / f"{name}.mps"
            path.write_text(json.dumps(document, indent=2) + "\n")
            print(path.relative_to(ROOT))


if __name__ == "__main__":
    main()
