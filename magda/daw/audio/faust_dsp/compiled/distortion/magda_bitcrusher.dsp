declare name "MagdaBitcrusher";
declare description "Sample-rate and bit-depth reduction lo-fi crusher with input drive and a post-crush tone filter.";
declare license "GPL-3.0";
declare version "1.0";

import("stdfaust.lib");
msm = library("magda_smoothing.lib");

// ============================================================================
// User controls
// ============================================================================

// Target sample rate in Hz. Log scale because the perceptually useful
// range is 100 Hz to ~10 kHz; above 10 kHz the effect is subtle at typical
// host rates.
targetSR = hslider("Rate [unit:Hz] [scale:log] [scaleAnchor:4000] [idx:0]",
                   8000, 100, 48000, 1) : msm.smooth(ba.tau2pole(0.02));

// Quantization bit depth. Integer 1..16. No smoothing - integer steps,
// changes are deliberate.
bits = hslider("Bits [idx:1]", 8, 1, 16, 1);

// Pre-quantization drive in dB. Pushing the input harder before
// quantization shifts where the bit boundaries land, giving a different
// crushed character even at the same bit depth.
driveDb = hslider("Drive [unit:dB] [idx:2]", 0.0, 0.0, 24.0, 0.1)
          : msm.smooth(ba.tau2pole(0.02));

// Post-crush low-pass cutoff. Tames the aliasing and step harshness.
// Default 20 kHz means essentially off; lowering it gives a smoother,
// more "lo-fi cassette" character.
toneHz = hslider("Tone [unit:Hz] [scale:log] [scaleAnchor:2000] [idx:3]",
                 20000, 200, 20000, 1) : msm.smooth(ba.tau2pole(0.02));

mix = hslider("Mix [idx:4]", 1.0, 0.0, 1.0, 0.001)
      : msm.smooth(ba.tau2pole(0.02));

outDb = hslider("Output [unit:dB] [idx:5]", 0.0, -24.0, 12.0, 0.1)
        : msm.smooth(ba.tau2pole(0.02));

// DISABLETON: more ways to crush.
// Jitter wobbles the sample clock, so the steps land unevenly.
jitter = hslider("Jitter [idx:6]", 0.0, 0.0, 1.0, 0.001);
// Dither adds noise of up to one step before the quantizer, trading hiss for smoothness.
dither = hslider("Dither [idx:7]", 0.0, 0.0, 1.0, 0.001);
// Pre Filter removes what the lower rate cannot hold before it is held, for a cleaner, darker
// crush instead of aliasing.
preFilter = nentry("Pre Filter [idx:8] [style:menu{'Off':0;'On':1}]", 0, 0, 1, 1);
// Curve: Linear steps, or Warm, which spends the steps on the quiet parts (mu-law).
curve = nentry("Curve [idx:9] [style:menu{'Linear':0;'Warm':1}]", 0, 0, 1, 1);

// ============================================================================
// DSP
// ============================================================================

driveLin = pow(10.0, driveDb / 20.0);
outLin   = pow(10.0, outDb / 20.0);

// DISABLETON: a fractional sample clock, so every Rate is reachable and Jitter can wobble it.
// The clock's phase advances by Rate / SR each sample; a new value is held when it wraps.
clockStep = min(1.0, targetSR / ma.SR) * (1.0 + jitter * 0.9 * no.noise);
clockPhase = (+(clockStep) : \(x).(x - floor(x))) ~ _;
clockTick = (clockPhase < clockPhase') | (clockStep >= 0.999);
downsample(x) = ba.sAndH(clockTick, x);

// The pre filter: 4-pole low-pass under the new Nyquist.
preCutoff = max(20.0, min(targetSR * 0.45, ma.SR * 0.45));
antiAlias(x) = select2(preFilter, x, x : fi.lowpass(4, preCutoff));

// Mid-tread quantization to 2^(bits-1) levels per side. Clamp the input
// so post-drive overshoot still maps to the top quantization step rather
// than wrapping.
levels(b) = pow(2.0, b - 1.0);
quantizeLinear(x) = floor(clamped * L + 0.5 + ditherNoise) / L
with {
    L = levels(bits);
    clamped = max(-1.0, min(1.0, x));
    ditherNoise = dither * 0.5 * (no.noise + no.noise');
};

// Warm: compress with mu-law, quantize, expand.
MU = 255.0;
muCompress(x) = ma.signum(x) * log(1.0 + MU * abs(x)) / log(1.0 + MU);
muExpand(y) = ma.signum(y) * (pow(1.0 + MU, abs(y)) - 1.0) / MU;
quantize(x) = select2(curve, quantizeLinear(x),
                      muExpand(quantizeLinear(muCompress(max(-1.0, min(1.0, x))))));

// Post-crush 1-pole low-pass for tone shaping.
tone = fi.lowpass(1, toneHz);

crush(x) = (x * driveLin) : antiAlias : downsample : quantize : tone;

dryWetMix(d, w) = (1.0 - mix) * d + mix * w;

process(l, r) = wL, wR
with {
    wL = dryWetMix(l, crush(l)) * outLin;
    wR = dryWetMix(r, crush(r)) * outLin;
};
