declare name "MagdaGate";
declare description "Stereo gate/downward expander with linked detector, range, parallel mix, and output trim.";
declare license "GPL-3.0";
declare version "1.0";

import("stdfaust.lib");
msm = library("magda_smoothing.lib");

// Knob-only controls (slots 0-3) - shown in param grid.
attackMs  = hslider("Attack [unit:ms] [scale:log] [scaleAnchor:1] [idx:0]",  1.0,   0.1,  100.0, 0.1) : msm.smooth(ba.tau2pole(0.02));
releaseMs = hslider("Release [unit:ms] [scale:log] [scaleAnchor:100] [idx:1]", 120.0, 5.0, 1000.0, 1.0) : msm.smooth(ba.tau2pole(0.02));
mix       = hslider("Mix [idx:2]",                                              1.0, 0.0,    1.0, 0.001) : msm.smooth(ba.tau2pole(0.02));
outputDb  = hslider("Output [unit:dB] [idx:3]",                                 0.0, -24.0, 24.0, 0.1)  : msm.smooth(ba.tau2pole(0.02));

// Curve-editor controls (slots 4-6) - hidden from knob grid.
thresholdDb = hslider("Threshold [unit:dB] [idx:4]", -40.0, -80.0,  0.0, 0.1) : msm.smooth(ba.tau2pole(0.02));
ratio       = hslider("Ratio [scale:log] [scaleAnchor:4] [idx:5]", 4.0, 1.0, 50.0, 0.01) : msm.smooth(ba.tau2pole(0.02));
rangeDb     = hslider("Range [unit:dB] [idx:6]",        60.0,  0.0, 80.0, 0.1)  : msm.smooth(ba.tau2pole(0.02));

// DISABLETON: Hold keeps the gate open after the level falls, Flip ducks above the threshold
// instead, Key Filter high-passes what the detector hears; the key can be a sidechain.
holdMs     = hslider("Hold [unit:ms] [idx:7]", 0.0, 0.0, 500.0, 1.0);
flip       = nentry("Flip [idx:8] [style:menu{'Off':0;'On':1}]", 0, 0, 1, 1);
keyHpfHz   = hslider("Key Filter [unit:Hz] [scale:log] [scaleAnchor:200] [idx:9]", 20.0, 20.0, 2000.0, 1.0);
useSidechain = nentry("Use Sidechain [hidden:1] [idx:63]", 0, 0, 1, 1);

db2lin(db) = pow(10.0, db / 20.0);
attackS = max(0.0001, attackMs * 0.001);
releaseS = max(0.001, releaseMs * 0.001);

holdSamples = holdMs * 0.001 * ma.SR;
keyOf(l, r, sc) = select2(useSidechain > 0.5, max(abs(l), abs(r)), abs(sc));
detector(l, r, sc) = (l, r, sc) : par(i, 3, fi.highpass(2, keyHpfHz)) : keyOf
    : ba.peakholder(holdSamples) : si.lag_ud(attackS, releaseS) : max(ma.EPSILON) : ba.linear2db;

// Below threshold, ratio controls how aggressively the signal closes. Range
// caps attenuation so low ratios can be used as an expander and high ratios
// become a practical gate.
overDb(levelDb) = select2(flip > 0.5, thresholdDb - levelDb, levelDb - thresholdDb);
gainDb(levelDb) = 0.0 - min(rangeDb, max(0.0, overDb(levelDb)) * (max(1.0, ratio) - 1.0));

process(l, r, sc) = outL, outR
with {
    g = detector(l, r, sc) : gainDb : db2lin;
    wetL = l * g;
    wetR = r * g;
    outL = ((1.0 - mix) * l + mix * wetL) * db2lin(outputDb);
    outR = ((1.0 - mix) * r + mix * wetR) * db2lin(outputDb);
};
