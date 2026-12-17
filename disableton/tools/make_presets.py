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
# Instruments list every control, so a preset sounds the same whatever was loaded before it.
WAVETABLE = {
    "Osc1 Table": 0, "Osc1 Position": 60, "Osc1 Octave": 0, "Osc1 Semi": 0, "Osc1 Detune": 0,
    "Osc1 Level": 80, "Osc2 Table": 1, "Osc2 Position": 0, "Osc2 Octave": 0, "Osc2 Semi": 0,
    "Osc2 Detune": 7, "Osc2 Level": 0, "Sub Level": 0, "Noise Level": 0, "Unison": 0,
    "Unison Detune": 12, "Unison Spread": 60, "Filter Type": 1, "Cutoff": 6000, "Resonance": 15,
    "Drive": 0, "Key Track": 50, "Amp Attack": 3, "Amp Decay": 600, "Amp Sustain": 80,
    "Amp Release": 250, "Mod Attack": 5, "Mod Decay": 800, "Mod Sustain": 0, "Mod Release": 400,
    "Env Position": 0, "Env Cutoff": 0, "LFO Shape": 0, "LFO Rate": 2, "LFO Position": 0,
    "LFO Cutoff": 0, "LFO Pitch": 0, "Velocity": 50, "Glide": 0, "Volume": -6,
}
STRING = {
    "Exciter": 0, "Strike Point": 18, "Exciter Tone": 55, "Force": 50, "Decay": 4, "Damping": 30,
    "Stiffness": 0, "Release": 150, "Body": 1, "Body Mix": 50, "Vibrato": 0, "Vibrato Rate": 5,
    "Velocity": 60, "Tune": 0, "Width": 50, "Volume": -6,
}


def wavetable(**changes):
    return {**WAVETABLE, **{k.replace("_", " "): v for k, v in changes.items()}}


def string(**changes):
    return {**STRING, **{k.replace("_", " "): v for k, v in changes.items()}}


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
    ("Hybrid Reverb", "magda_hybrid_reverb"): {
        # Routing: 0 Serial, 1 Parallel, 2 Algorithm, 3 Convolution. Space: 0 Small Room,
        # 1 Studio, 2 Chamber, 3 Concert Hall, 4 Cathedral, 5 Cave, 6 Plate, 7 Spring, 8 Tunnel.
        "Vocal Plate": {
            "Routing": 3, "Space": 6, "Predelay": 25.0, "Low Cut": 150.0, "High Cut": 10000.0,
            "Mix": 0.25,
        },
        "Drum Room": {
            "Routing": 1, "Space": 0, "Blend": 0.3, "Size": 25.0, "Decay": 0.8, "Predelay": 0.0,
            "Mix": 0.2,
        },
        "Big Hall": {
            "Routing": 0, "Space": 3, "Blend": 0.5, "Size": 80.0, "Decay": 4.5, "Predelay": 30.0,
            "Mix": 0.3,
        },
        "Cathedral Wash": {
            "Routing": 1, "Space": 4, "Blend": 0.6, "Size": 100.0, "Decay": 9.0,
            "Modulation": 40.0, "Mix": 0.4,
        },
        "Endless Pad": {
            "Routing": 2, "Size": 90.0, "Decay": 20.0, "Diffusion": 90.0, "Modulation": 60.0,
            "Damping": 50.0, "Mix": 0.5,
        },
        "Spring Tank": {
            "Routing": 3, "Space": 7, "Low Cut": 200.0, "High Cut": 6000.0, "Mix": 0.3,
        },
        "Tunnel Echo": {"Routing": 3, "Space": 8, "Mix": 0.3},
        "Ducked Vocal Hall": {
            "Routing": 0, "Space": 3, "Decay": 3.0, "Ducking": 60.0, "Predelay": 40.0,
            "Mix": 0.3,
        },
        "Cave Drips": {
            "Routing": 1, "Space": 5, "Blend": 0.4, "Decay": 5.0, "Damping": 70.0, "Mix": 0.35,
        },
        "Tight Studio": {"Routing": 3, "Space": 1, "Mix": 0.18},
        "Long Shimmer Tail": {
            "Routing": 2, "Decay": 15.0, "Modulation": 80.0, "Damping": 10.0,
            "High Cut": 16000.0, "Width": 160.0, "Mix": 0.35,
        },
        "Chamber Blend": {
            "Routing": 1, "Space": 2, "Blend": 0.5, "Decay": 2.0, "Mix": 0.25,
        },
    },
    ("Reverb", "magda_reverb"): {
        # Engine: 0 Plate, 1 Hall, 2 Room. Decay and Damping run 0 to 100.
        "Small Room": {
            "Engine": 2, "Decay": 25.0, "Damping": 40.0, "Predelay": 5.0, "Mix": 0.2,
        },
        "Vocal Plate": {
            "Engine": 0, "Decay": 45.0, "Damping": 30.0, "Predelay": 30.0, "Low Cut": 150.0,
            "Mix": 0.25,
        },
        "Bright Plate": {
            "Engine": 0, "Decay": 55.0, "Damping": 10.0, "High Cut": 16000.0, "Mix": 0.25,
        },
        "Large Hall": {
            "Engine": 1, "Decay": 70.0, "Damping": 35.0, "Predelay": 35.0, "Mix": 0.3,
        },
        "Dark Hall": {
            "Engine": 1, "Decay": 65.0, "Damping": 75.0, "High Cut": 5000.0, "Mix": 0.3,
        },
        "Drum Ambience": {
            "Engine": 2, "Decay": 15.0, "Damping": 50.0, "Predelay": 0.0, "Low Cut": 120.0,
            "Mix": 0.15,
        },
        "Wide Hall": {"Engine": 1, "Decay": 60.0, "Width": 180.0, "Mix": 0.3},
        "Snare Plate": {
            "Engine": 0, "Decay": 35.0, "Damping": 20.0, "Low Cut": 250.0, "Mix": 0.3,
        },
    },
    ("Bitcrusher", "magda_bitcrusher"): {
        # Pre Filter and Curve: 0 Off / Linear, 1 On / Warm.
        "Console 8-Bit": {"Rate": 11025.0, "Bits": 8.0, "Mix": 1.0},
        "Old Sampler": {
            "Rate": 26040.0, "Bits": 12.0, "Pre Filter": 1, "Curve": 1, "Tone": 12000.0,
        },
        "Telephone Grit": {
            "Rate": 8000.0, "Bits": 8.0, "Curve": 1, "Pre Filter": 1, "Tone": 3400.0,
            "Drive": 6.0,
        },
        "Crunchy Drums": {"Rate": 16000.0, "Bits": 6.0, "Drive": 8.0, "Mix": 0.6},
        "Wobbly Tape Crush": {
            "Rate": 12000.0, "Bits": 10.0, "Jitter": 0.6, "Tone": 8000.0, "Mix": 0.8,
        },
        "Destroyed": {"Rate": 1500.0, "Bits": 3.0, "Drive": 12.0, "Jitter": 0.3},
        "Soft Lo-Fi": {
            "Rate": 22050.0, "Bits": 9.0, "Dither": 0.7, "Pre Filter": 1, "Tone": 9000.0,
            "Mix": 0.7,
        },
        "Bit Fuzz": {"Rate": 48000.0, "Bits": 2.0, "Drive": 18.0, "Tone": 6000.0, "Mix": 0.5},
    },
    ("Echo", "magda_echo"): {
        # Sync/Link/Freeze: 0 Off, 1 On. Mode: 0 Stereo, 1 Ping Pong. Division: 0 1/32,
        # 2 1/16, 4 1/8T, 5 1/8, 6 1/8D, 8 1/4, 9 1/4D, 10 1/2, 12 1 Bar.
        "Dotted Eighth": {"Sync": 1, "Division L": 6, "Feedback": 0.4, "Mix": 0.3},
        "Slapback": {
            "Sync": 0, "Time L": 110.0, "Feedback": 0.08, "High Cut": 5000.0, "Wobble": 0.1,
            "Mix": 0.3,
        },
        "Ping Pong Eighths": {"Mode": 1, "Division L": 5, "Feedback": 0.45, "Mix": 0.3},
        "Triplet Bounce": {"Mode": 1, "Division L": 4, "Feedback": 0.5, "Mix": 0.3},
        "Warm Tape": {
            "Division L": 6, "Feedback": 0.55, "Low Cut": 150.0, "High Cut": 3500.0,
            "Wobble": 0.35, "Wobble Rate": 0.8, "Drive": 0.35, "Mix": 0.35,
        },
        "Worn Tape": {
            "Division L": 8, "Feedback": 0.6, "Low Cut": 200.0, "High Cut": 2500.0,
            "Wobble": 0.8, "Wobble Rate": 1.5, "Drive": 0.5, "Mix": 0.35,
        },
        "Dub Spiral": {
            "Division L": 8, "Feedback": 0.85, "Low Cut": 300.0, "High Cut": 2500.0,
            "Drive": 0.45, "Wobble": 0.2, "Mix": 0.4,
        },
        "Vocal Throw": {
            "Division L": 8, "Feedback": 0.3, "Low Cut": 300.0, "High Cut": 6000.0,
            "Ducking": 0.7, "Mix": 0.3,
        },
        "Wide Eighths": {
            "Link": 0, "Division L": 5, "Division R": 6, "Feedback": 0.4, "Width": 150.0,
            "Mix": 0.3,
        },
        "Doubler": {
            "Sync": 0, "Link": 0, "Time L": 15.0, "Time R": 23.0, "Feedback": 0.0,
            "Wobble": 0.15, "Wobble Rate": 2.0, "Mix": 0.35,
        },
        "Long Ambient": {
            "Division L": 12, "Feedback": 0.7, "Low Cut": 200.0, "High Cut": 4000.0,
            "Wobble": 0.3, "Mix": 0.3,
        },
        "Lo-Fi Radio": {
            "Division L": 6, "Feedback": 0.5, "Low Cut": 600.0, "High Cut": 2500.0,
            "Drive": 0.6, "Wobble": 0.4, "Wobble Rate": 3.0, "Mix": 0.4,
        },
    },
    ("Delay", "magda_delay"): {
        # Sync: 0 Off, 1 On. Division: 2 1/16, 5 1/8, 7 1/8 dotted, 8 1/4, 11 1/2.
        "Clean Quarter": {"Sync": 1, "Division": 8, "Feedback": 0.35, "Mix": 0.3},
        "Clean Dotted": {"Sync": 1, "Division": 7, "Feedback": 0.4, "Mix": 0.3},
        "Short Slap": {"Time": 90.0, "Feedback": 0.1, "Tone": -0.2, "Mix": 0.3},
        "Dark Repeats": {"Sync": 1, "Division": 8, "Feedback": 0.55, "Tone": -0.7, "Mix": 0.3},
        "Bright Sixteenths": {"Sync": 1, "Division": 2, "Feedback": 0.3, "Tone": 0.5, "Mix": 0.25},
        "Cross Bounce": {"Sync": 1, "Division": 5, "Feedback": 0.5, "Cross": 0.8, "Mix": 0.3},
    },
    ("Auto Pan", "magda_auto_pan"): {
        # Mode: 0 Pan, 1 Tremolo. Sync: 0 Hz, 1 Sync. Division: 2 1/16, 5 1/8, 4 1/8T, 8 1/4,
        # 10 1/2, 11 1 Bar, 12 2 Bars. Shape: 0 Sine, 1 Triangle, 4 Square, 5 Random.
        "Gentle Sway": {"Amount": 0.4, "Division": 11, "Shape": 0},
        "Quarter Pan": {"Amount": 0.8, "Division": 8},
        "Slow Drift": {"Amount": 0.6, "Division": 12, "Shape": 1},
        "Hard Ping": {"Amount": 1.0, "Division": 5, "Shape": 4, "Smooth": 0.15},
        "Random Scatter": {"Amount": 0.7, "Division": 2, "Shape": 5, "Smooth": 0.4},
        "Classic Tremolo": {"Mode": 1, "Sync": 0, "Rate": 5.0, "Amount": 0.6},
        "Chop Eighths": {"Mode": 1, "Division": 5, "Shape": 4, "Amount": 1.0, "Smooth": 0.1},
        "Triplet Stutter": {"Mode": 1, "Division": 4, "Shape": 4, "Amount": 1.0, "Smooth": 0.05},
        "Pump": {"Mode": 1, "Division": 8, "Shape": 2, "Amount": 0.8, "Offset": 0.0},
        "Fast Shimmer": {"Mode": 0, "Sync": 0, "Rate": 9.0, "Amount": 0.35, "Phase": 90.0},
    },
    ("Kit Bus", "magda_kit_bus"): {
        # Compress: 0 Off, 1 On. Crunch: 0 Soft, 1 Warm, 2 Hard.
        "Gentle Glue": {"Compress": 1, "Drive": 0.1, "Transients": 0.1},
        "Punchy Kit": {"Compress": 1, "Drive": 0.25, "Transients": 0.5, "Damp": 14000.0},
        "Fat Kick": {"Drive": 0.3, "Crunch": 1, "Boom": 0.5, "Boom Freq": 50.0, "Boom Decay": 0.5},
        "808 Weight": {"Drive": 0.2, "Boom": 0.8, "Boom Freq": 45.0, "Boom Decay": 0.8},
        "Crushed Room": {
            "Compress": 1, "Drive": 0.8, "Crunch": 2, "Transients": -0.3, "Damp": 7000.0,
            "Mix": 0.6,
        },
        "Soft Hits": {"Drive": 0.1, "Transients": -0.6, "Damp": 9000.0},
        "Snappy Snare": {"Drive": 0.35, "Crunch": 2, "Transients": 0.8},
        "Lo-Fi Drums": {"Compress": 1, "Drive": 0.6, "Crunch": 1, "Damp": 4500.0},
        "Parallel Smack": {"Compress": 1, "Drive": 0.7, "Crunch": 2, "Transients": 0.4, "Mix": 0.4},
        "Sub Thump": {"Boom": 0.6, "Boom Freq": 38.0, "Boom Decay": 0.35},
    },
    ("Overdrive", "magda_overdrive"): {
        # Shape: 0 Soft, 1 Warm, 2 Hard.
        "Edge of Breakup": {"Drive": 0.2, "Tight": 150.0, "Tone": 5000.0},
        "Warm Crunch": {"Drive": 0.45, "Tight": 120.0, "Tone": 3500.0},
        "Tight Rhythm": {"Drive": 0.55, "Tight": 400.0, "Tone": 4500.0, "Shape": 2},
        "Singing Lead": {"Drive": 0.8, "Tight": 200.0, "Tone": 3000.0, "Shape": 0},
        "Fuzzy Bass": {"Drive": 0.6, "Tight": 20.0, "Tone": 2500.0, "Shape": 2, "Mix": 0.6},
        "Dirty Keys": {"Drive": 0.35, "Tight": 100.0, "Tone": 6000.0, "Shape": 0},
        "Vocal Grit": {"Drive": 0.4, "Tight": 300.0, "Tone": 7000.0, "Mix": 0.35},
        "Blown Speaker": {"Drive": 1.0, "Tight": 600.0, "Tone": 1800.0, "Shape": 2},
    },
    ("Repeater", "magda_repeater"): {
        # Interval: 0 1/4, 1 1/2, 2 1 Bar, 3 2 Bars, 4 4 Bars. Grid: 0 1/32, 1 1/16T, 2 1/16,
        # 3 1/8T, 4 1/8, 6 1/4. Mode: 0 Mix, 1 Insert, 2 Gate. Offset and Gate in 16ths.
        "Bar End Stutter": {"Interval": 2, "Offset": 12, "Grid": 2, "Gate": 4},
        "Snare Roll": {"Interval": 3, "Offset": 28, "Grid": 0, "Gate": 4, "Decay": 0.1},
        "Triplet Skip": {"Interval": 2, "Offset": 8, "Grid": 3, "Gate": 6},
        "Random Glitch": {
            "Interval": 0, "Offset": 0, "Grid": 2, "Gate": 2, "Chance": 0.25, "Variation": 0.6,
        },
        "Fading Echoes": {"Interval": 2, "Offset": 8, "Grid": 4, "Gate": 8, "Decay": 0.35, "Mode": 0},
        "Half Bar Loop": {"Interval": 3, "Offset": 16, "Grid": 6, "Gate": 16},
        "Gated Chops": {"Interval": 0, "Offset": 0, "Grid": 2, "Gate": 2, "Mode": 2},
        "Build Up": {"Interval": 4, "Offset": 48, "Grid": 0, "Gate": 16, "Variation": 0.3},
    },
    ("Resonators", "magda_resonators"): {
        # Chord: 0 Unison, 1 Octaves, 2 Fifths, 3 Major, 4 Minor, 5 Sus4, 6 Major 9, 7 Minor 9,
        # 8 Dominant 7, 9 Pentatonic. Note is a MIDI note (48 is C3).
        "Bright Major": {"Note": 48, "Chord": 3, "Decay": 2.0, "Bright": 0.8, "Mix": 0.4},
        "Dark Minor": {"Note": 45, "Chord": 4, "Decay": 3.0, "Bright": 0.3, "Mix": 0.4},
        "Metal Drone": {"Note": 36, "Chord": 2, "Decay": 8.0, "Bright": 0.9, "Mix": 0.5},
        "Soft Pad": {"Note": 48, "Chord": 6, "Decay": 5.0, "Bright": 0.4, "Spread": 0.9, "Mix": 0.3},
        "Plucked Unison": {"Note": 52, "Chord": 0, "Decay": 0.6, "Bright": 0.7, "Mix": 0.5},
        "Octave Shimmer": {"Note": 60, "Chord": 1, "Decay": 4.0, "Bright": 0.95, "Mix": 0.3},
        "Bluesy Seventh": {"Note": 43, "Chord": 8, "Decay": 2.5, "Bright": 0.6, "Mix": 0.4},
        "Gamelan": {"Note": 55, "Chord": 9, "Decay": 3.5, "Bright": 0.85, "Spread": 0.8, "Mix": 0.5},
    },
    ("Wavetable", "magda_wavetable"): {
        # Tables: 0 Basic (sine, triangle, saw, square along Position), 1 Pulse, 2 Sync, 3 Fold,
        # 4 FM, 5 Vowel, 6 Harmonics, 7 Organ, 8 Digital, 9 Noise. Unison: 0..5 = 1, 2, 3, 4, 6, 8.
        # Filter Type: 0 Low 12, 1 Low 24, 2 Band, 3 High, 4 Notch. LFO Shape: 0 Sine .. 4 Random.
        "Big Saw Lead": wavetable(Osc1_Position=66, Osc2_Table=0, Osc2_Position=66, Osc2_Level=60,
                                 Osc2_Detune=9, Unison=5, Unison_Detune=18, Unison_Spread=80,
                                 Cutoff=9000, Resonance=10, Amp_Decay=400, Amp_Sustain=85,
                                 Amp_Release=300, Glide=40),
        "Warm Pad": wavetable(Osc1_Table=5, Osc1_Position=20, Osc2_Table=0, Osc2_Position=33,
                              Osc2_Level=50, Osc2_Octave=-1, Unison=3, Unison_Detune=10,
                              Cutoff=2500, Amp_Attack=900, Amp_Decay=2000, Amp_Release=1800,
                              LFO_Rate=0.2, LFO_Position=30),
        "Vowel Sweep": wavetable(Osc1_Table=5, Osc1_Position=0, Env_Position=100, Mod_Attack=3000,
                                 Mod_Decay=5000, Mod_Sustain=50, Mod_Release=2000, Cutoff=8000,
                                 Amp_Attack=600, Amp_Release=2000),
        "Sync Lead": wavetable(Osc1_Table=2, Osc1_Position=20, Env_Position=70, Mod_Decay=600,
                               Cutoff=12000, Glide=60, Amp_Sustain=90),
        "Fold Bass": wavetable(Osc1_Table=3, Osc1_Position=25, Osc1_Octave=-1, Sub_Level=50,
                               Cutoff=600, Resonance=30, Env_Cutoff=3, Mod_Decay=250,
                               Amp_Sustain=100, Amp_Release=80, Key_Track=20),
        "FM Bell": wavetable(Osc1_Table=4, Osc1_Position=70, Osc2_Table=4, Osc2_Position=40,
                             Osc2_Octave=1, Osc2_Level=30, Env_Position=-70, Mod_Decay=1500,
                             Cutoff=15000, Amp_Attack=1, Amp_Decay=3000, Amp_Sustain=0,
                             Amp_Release=2000),
        "Drawbar Organ": wavetable(Osc1_Table=7, Osc1_Position=66, Cutoff=12000, Amp_Attack=5,
                                   Amp_Decay=10, Amp_Sustain=100, Amp_Release=60, LFO_Rate=6,
                                   LFO_Pitch=8),
        "Digital Pluck": wavetable(Osc1_Table=8, Osc1_Position=40, Cutoff=3000, Env_Cutoff=3,
                                   Mod_Decay=200, Amp_Decay=350, Amp_Sustain=0, Amp_Release=200),
        "Pulse Bass": wavetable(Osc1_Table=1, Osc1_Position=30, Osc1_Octave=-1, Cutoff=400,
                                Resonance=40, Env_Cutoff=4, Mod_Decay=180, Drive=6,
                                Amp_Sustain=90, Amp_Release=60, Key_Track=20),
        "Harmonic Choir": wavetable(Osc1_Table=6, Osc1_Position=30, Osc2_Table=5, Osc2_Position=50,
                                    Osc2_Level=50, Unison=2, LFO_Rate=0.3, LFO_Position=25,
                                    Amp_Attack=1200, Amp_Release=2500),
        "Noise Wind": wavetable(Osc1_Table=9, Osc1_Position=50, Osc1_Level=40, Noise_Level=30,
                                Filter_Type=2, Cutoff=1200, Resonance=70, LFO_Rate=0.15,
                                LFO_Cutoff=2, Amp_Attack=2000, Amp_Release=3000),
        "Wobble Bass": wavetable(Osc1_Position=66, Osc1_Octave=-1, Sub_Level=60, Cutoff=300,
                                 Resonance=50, LFO_Shape=1, LFO_Rate=3, LFO_Cutoff=3, Drive=9,
                                 Amp_Sustain=100, Amp_Release=80, Key_Track=0),
        "Soft Keys": wavetable(Osc1_Position=20, Osc2_Table=7, Osc2_Position=0, Osc2_Level=40,
                               Osc2_Octave=1, Cutoff=4000, Amp_Decay=1500, Amp_Sustain=30,
                               Amp_Release=400, Velocity=80),
        "Hollow Square": wavetable(Osc1_Position=100, Filter_Type=0, Cutoff=5000, LFO_Rate=5.5,
                                   LFO_Pitch=15, Glide=80, Amp_Sustain=90),
        "Brass Stab": wavetable(Osc1_Position=66, Osc2_Table=0, Osc2_Position=66, Osc2_Level=70,
                                Osc2_Detune=6, Cutoff=800, Env_Cutoff=4, Mod_Attack=40,
                                Mod_Decay=300, Mod_Sustain=30, Amp_Attack=20, Amp_Release=150),
        "Arp Pluck": wavetable(Osc1_Table=1, Osc1_Position=60, Cutoff=2000, Resonance=35,
                               Env_Cutoff=3.5, Mod_Decay=120, Amp_Decay=220, Amp_Sustain=0,
                               Amp_Release=150),
    },
    ("String", "magda_string"): {
        # Exciter: 0 Pluck, 1 Pick, 2 Hammer, 3 Bow, 4 Mallet.
        # Body: 0 None, 1 Guitar, 2 Violin, 3 Cello, 4 Piano, 5 Box.
        "Nylon Guitar": string(Exciter_Tone=40, Decay=3, Damping=45, Strike_Point=20),
        "Steel Guitar": string(Exciter=1, Exciter_Tone=75, Decay=6, Damping=15, Stiffness=10,
                               Strike_Point=12),
        "Harp": string(Exciter_Tone=50, Decay=5, Damping=35, Strike_Point=40, Body=5,
                       Body_Mix=30, Width=80),
        "Koto": string(Exciter=1, Exciter_Tone=85, Decay=2.5, Damping=10, Strike_Point=8, Body=5,
                       Body_Mix=60, Vibrato=10),
        "Upright Piano": string(Exciter=2, Exciter_Tone=60, Decay=8, Damping=20, Stiffness=35,
                                Strike_Point=12, Body=4, Body_Mix=50, Release=250),
        "Dulcimer": string(Exciter=2, Exciter_Tone=85, Decay=6, Damping=10, Stiffness=20,
                           Strike_Point=10, Body=5, Body_Mix=40),
        "Violin": string(Exciter=3, Exciter_Tone=60, Force=60, Decay=4, Damping=25, Body=2,
                         Body_Mix=70, Vibrato=18, Vibrato_Rate=5.5, Release=200),
        "Cello": string(Exciter=3, Exciter_Tone=45, Force=65, Decay=6, Damping=30, Body=3,
                        Body_Mix=70, Vibrato=14, Vibrato_Rate=5, Release=300),
        "Bowed Drone": string(Exciter=3, Exciter_Tone=30, Force=80, Decay=12, Damping=40,
                              Body=5, Body_Mix=50, Release=1500, Width=80),
        "Mallet Strings": string(Exciter=4, Exciter_Tone=50, Decay=5, Damping=40, Stiffness=40,
                                 Body=5, Body_Mix=60),
        "Muted Pluck": string(Exciter=1, Exciter_Tone=60, Decay=0.4, Damping=60, Release=60),
        "Bass Pluck": string(Exciter_Tone=35, Decay=3, Damping=55, Strike_Point=25, Body=3,
                             Body_Mix=40),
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
