// Pass 1 Module A: Star-Arc Hailan SceneCB, Procedural Noise, Starfield, Ocean Caustics & Orbit Ring (<= 310L)

cbuffer SceneCB : register(b0) {
    float2 u_res;
    float  u_time;
    float  u_stream;
    float2 u_mouse;
    float  u_handoff;
    float  u_pure;
    float4 u_ripple;        // xy: normalized screen pos (bottom-up), z: age [0..1], w: active
    float4 u_mode;          // x: sea_drop [0..1] (星海), y: orbit_dome [0..1] (星轨), z: star_count [0..16], w: intro_p (0=idle, 0.001..1=cinema intro)
    float4 u_stars[16];     // xy: screen UV top-down [0..1], z: scale/intensity (0=off), w: hue (0=sapphire, 1=champagne, 2=jade)
    float4 u_star_meta[16]; // x: breath_alert [0..1], y: phase (rad), z: binary_flag (0/1), w: mode_opacity [0..1]
};

struct PSIn {
    float4 pos : SV_Position;
    float2 uv  : TEXCOORD0;
};

float2 rotFwd(float2 p) {
    return float2(0.80 * p.x + 0.60 * p.y, -0.60 * p.x + 0.80 * p.y);
}

float2 rotRev(float2 p) {
    return float2(0.80 * p.x - 0.60 * p.y, 0.60 * p.x + 0.80 * p.y);
}

float hash12(float2 p) {
    float3 p3 = frac(float3(p.xyx) * 0.1031);
    p3 += dot(p3, p3.yzx + 33.33);
    return frac((p3.x + p3.y) * p3.z);
}

float3 hash32(float2 p) {
    float3 p3 = frac(float3(p.xyx) * float3(0.1031, 0.1030, 0.0973));
    p3 += dot(p3, p3.yxz + 33.33);
    return frac((p3.xxy + p3.yzz) * p3.zyx);
}

float vnoise(float2 p) {
    float2 i = floor(p);
    float2 f = frac(p);
    float2 u = f * f * (3.0 - 2.0 * f);
    float a = hash12(i);
    float b = hash12(i + float2(1.0, 0.0));
    float c = hash12(i + float2(0.0, 1.0));
    float d = hash12(i + float2(1.0, 1.0));
    return lerp(lerp(a, b, u.x), lerp(c, d, u.x), u.y);
}

float fbm5(float2 p) {
    float s = 0.0;
    float a = 0.5;
    [unroll]
    for (int i = 0; i < 5; i++) {
        s += a * vnoise(p);
        p = rotFwd(p) * 2.04 + float2(19.3, 37.1);
        a *= 0.5;
    }
    return s;
}

float fbm3(float2 p) {
    float s = 0.0;
    float a = 0.5;
    [unroll]
    for (int i = 0; i < 3; i++) {
        s += a * vnoise(p);
        p = rotFwd(p) * 2.02 + float2(11.7, 29.4);
        a *= 0.5;
    }
    return s;
}

float ridgedFbm(float2 p) {
    float s = 0.0;
    float a = 0.5;
    [unroll]
    for (int i = 0; i < 4; i++) {
        float n = 1.0 - abs(vnoise(p) * 2.0 - 1.0);
        s += a * n * n;
        p = rotFwd(p) * 2.08 + float2(13.7, 27.3);
        a *= 0.5;
    }
    return s;
}

float3 starTempColor(float r) {
    float3 hotBlue   = float3(0.48, 0.80, 1.00);
    float3 iceWhite  = float3(0.88, 0.96, 1.00);
    float3 pureWhite = float3(1.00, 0.99, 0.97);
    float3 champagne = float3(1.00, 0.83, 0.63);
    float3 amberGold = float3(0.98, 0.68, 0.40);
    if (r < 0.34) return lerp(hotBlue, iceWhite, r / 0.34);
    if (r < 0.66) return lerp(iceWhite, pureWhite, (r - 0.34) / 0.32);
    if (r < 0.88) return lerp(pureWhite, champagne, (r - 0.66) / 0.22);
    return lerp(champagne, amberGold, (r - 0.88) / 0.12);
}

float3 starField3x3(float2 uv, float scale, float threshold, float sizeMul, float spikeStrength, float t) {
    float2 gv = uv * scale;
    float2 baseId = floor(gv);
    float2 f = frac(gv);
    float3 acc = float3(0.0, 0.0, 0.0);

    [unroll]
    for (int oy = -1; oy <= 1; oy++) {
        [unroll]
        for (int ox = -1; ox <= 1; ox++) {
            float2 cell = float2((float)ox, (float)oy);
            float2 id = baseId + cell;
            float3 rnd = hash32(id);
            if (rnd.x < threshold) continue;

            float mag = smoothstep(threshold, 1.0, rnd.x);
            float mag2 = mag * mag;
            float2 pos = cell + 0.12 + 0.76 * rnd.yz;
            float2 delta = f - pos;
            float d2 = dot(delta, delta);
            if (d2 > 1.25) continue;
            float d = sqrt(d2);

            float twinkle = 0.80 + 0.20 * sin(t * (1.1 + rnd.y * 3.6) + rnd.z * 62.83);
            float rad = (0.00014 + 0.00072 * mag2) * sizeMul;
            float cut = 1.0 - smoothstep(0.48, 1.05, d);
            float core = (rad / (d2 + rad * 0.42)) * cut;
            float innerGlow = exp(-d * (24.0 - mag * 7.5)) * 0.18 * mag * cut;

            float spikes = 0.0;
            if (spikeStrength > 0.01 && mag > 0.58) {
                float sMask = smoothstep(0.58, 1.0, mag) * cut;
                float spH = exp(-abs(delta.y) * 130.0) * exp(-abs(delta.x) * 12.0);
                float spV = exp(-abs(delta.x) * 130.0) * exp(-abs(delta.y) * 12.0);
                spikes = (spH + spV * 0.85) * 0.42 * spikeStrength * sMask;
            }

            float3 col = starTempColor(frac(rnd.z * 7.13));
            float3 finalCol = lerp(col, float3(1.0, 1.0, 1.0), clamp(core * 0.45, 0.0, 0.82));
            acc += finalCol * (core * 0.52 + innerGlow + spikes) * twinkle * (0.42 + 0.88 * mag);
        }
    }
    return acc;
}

float3 arcJewels3x3(float2 arcPos, float scale, float threshold, float jewelMode, float t) {
    float2 gv = arcPos * scale;
    float2 baseId = floor(gv);
    float2 f = frac(gv);
    float3 acc = float3(0.0, 0.0, 0.0);

    [unroll]
    for (int oy = -1; oy <= 1; oy++) {
        [unroll]
        for (int ox = -1; ox <= 1; ox++) {
            float2 cell = float2((float)ox, (float)oy);
            float2 id = baseId + cell;
            float3 rnd = hash32(id + float2(31.7, 19.3));
            if (rnd.x < threshold) continue;

            float mag = smoothstep(threshold, 1.0, rnd.x);
            float mag2 = mag * mag;
            float2 pos = cell + 0.12 + 0.76 * rnd.yz;
            float2 delta = f - pos;
            float d2 = dot(delta, delta);
            if (d2 > 1.15) continue;
            float d = sqrt(d2);

            float shimmer = 0.62 + 0.38 * sin(t * (1.8 + rnd.y * 4.8) + rnd.z * 55.0);
            float cut = 1.0 - smoothstep(0.45, 1.05, d);

            float intensity;
            if (jewelMode > 0.5) {
                float rad = 0.0020 + 0.0085 * mag2;
                float glow = exp(-d * (11.5 - mag * 3.5)) * 0.65 * mag;
                float pinpoint = (rad / (d2 + rad * 0.55)) * 0.65;
                intensity = (pinpoint + glow) * cut * shimmer;
            } else {
                float rad = 0.00050 + 0.0021 * mag2;
                intensity = ((rad / (d2 + rad * 0.42)) * 0.58 + exp(-d * 19.0) * 0.28 * mag) * cut * shimmer;
            }

            float hueR = frac(rnd.y * 6.37 + rnd.z * 2.1);
            float3 col = (hueR < 0.44)
                ? lerp(float3(0.16, 0.64, 1.00), float3(0.72, 0.94, 1.00), hueR / 0.44)
                : (hueR < 0.72)
                    ? float3(0.94, 0.98, 1.00)
                    : lerp(float3(1.00, 0.86, 0.66), float3(1.00, 0.70, 0.44), (hueR - 0.72) / 0.28);

            float3 finalCol = lerp(col, float3(1.0, 1.0, 1.0), clamp(intensity * 0.42, 0.0, 0.80));
            acc += finalCol * intensity;
        }
    }
    return acc;
}

float oceanCaustics(float2 p, float t) {
    float2 q = p * 2.15;
    float2 warp = float2(
        sin(q.y * 1.40 + t * 0.42) + cos(q.x * 1.20 - t * 0.31),
        cos(q.x * 1.30 + t * 0.36) - sin(q.y * 1.25 + t * 0.27)
    ) * 0.55;
    float n1 = vnoise(q + warp + float2(t * 0.12, -t * 0.09));
    float n2 = vnoise(rotFwd(q) * 1.85 - warp * 0.55 + float2(-t * 0.11, t * 0.16));
    float n3 = vnoise(rotRev(q) * 3.40 + warp * 0.40 + float2(t * 0.20, -t * 0.15));
    float r1 = clamp(1.0 - abs(n1 - n2) * 1.65, 0.0, 1.0);
    float r2 = clamp(1.0 - abs(n2 - n3) * 1.75, 0.0, 1.0);
    return pow(max(r1, 1e-6), 5.5) * 0.55 + pow(max(r2, 1e-6), 6.5) * 0.65;
}

float seaHeight(float2 xz, float t, float detailFade) {
    float h = 0.0;
    h += sin(xz.x * 0.46 + xz.y * 0.88 + t * 0.36) * 0.26;
    h += sin(xz.x * -0.38 + xz.y * 1.28 - t * 0.29) * 0.20;
    h += sin(xz.x * 0.92 - xz.y * 1.45 + t * 0.48) * 0.10;
    float2 p = float2(xz.x * 0.68 + t * 0.09, xz.y * 1.05 - t * 0.19);
    h += (vnoise(p) - 0.5) * 0.30;
    float2 p2 = rotFwd(p) * 2.15 + float2(-t * 0.22, t * 0.17);
    h += (vnoise(p2) - 0.5) * 0.16;
    float2 p3 = rotFwd(p2) * 2.45 + float2(t * 0.35, t * 0.28);
    h += (vnoise(p3) - 0.5) * 0.095 * detailFade;
    float2 p4 = rotFwd(p3) * 2.35 - float2(t * 0.46, t * 0.33);
    h += (vnoise(p4) - 0.5) * 0.048 * detailFade * detailFade;
    return h;
}

float rippleWave(float2 px, float2 rp, float age, float active, float depthC) {
    if (active < 0.01) return 0.0;
    float a = clamp(age, 0.0, 1.0);
    float ease = 1.0 - pow(1.0 - a, 2.2);
    float2 d = (px - rp) * float2(1.0, 2.35);
    float rd = length(d);
    float front = 0.014 + ease * 0.28;
    float env = smoothstep(0.0, 0.08, a) * pow(1.0 - a, 1.9) * smoothstep(0.014, 0.070, depthC);
    float pack = exp(-pow((rd - front) * 19.0, 2.0));
    return sin((rd - front) * 96.0) * pack * env * active * 0.11;
}

// Signature Star-Arc Gossamer Tilted Optical Orbital Ring + Orbiting Companion Star (Linear HDR + Color-Adapted)
// Exact front-bright / back-faded translucent hairline depth matching the approved 星轨 binary-star aesthetic.
float3 celestialOrbitRing(float2 d, float rx, float ry, float tiltRad, float satAng, float satVis,
                          float sweepLim, float3 colBack, float3 colFront, float3 colSat, float gain) {
    // Rotate d into ellipse local space (positive tiltRad = CCW visual tilt in bottom-up HLSL coords)
    float c = cos(tiltRad), s = sin(tiltRad);
    float2 q = float2(d.x * c + d.y * s, -d.x * s + d.y * c);

    float2 qn = float2(q.x / rx, q.y / ry);
    float rNorm = length(qn);
    if (rNorm < 0.001 || rNorm > 6.5) return float3(0.0, 0.0, 0.0);

    // True analytical Euclidean distance to ellipse perimeter (uniform optical hairline thickness everywhere!)
    float gradLen = length(float2(qn.x / rx, qn.y / ry)) / max(rNorm, 1e-4);
    float distE = abs(rNorm - 1.0) / max(gradLen, 1e-4);

    // 3D depth shading: back rim (q.y > 0) whisper-recessed -> near front rim (q.y < 0) luminously catching starlight
    float sinT = qn.y / max(rNorm, 1e-4);
    float cosT = qn.x / max(rNorm, 1e-4);
    float frontShade  = lerp(0.20, 1.00, smoothstep(0.75, -0.78, sinT));
    float centerSheen = 0.34 + 0.66 * (1.0 - abs(cosT) * 0.68);

    // Progressive orbital reveal trailing behind the companion star during intro sweeps
    float sweepMask = 1.0;
    if (sweepLim < 0.995) {
        float ang = atan2(qn.y, qn.x);
        float trail = frac((satAng - ang) / 6.2831853 + 1.0);
        sweepMask = 1.0 - smoothstep(max(0.01, sweepLim - 0.16), sweepLim + 0.03, trail);
    }

    // Companion star position along the tilted orbit (also softly illuminates the adjacent segment of the ring!)
    float2 satLocal = float2(cos(satAng) * rx, sin(satAng) * ry);
    float2 dSat = q - satLocal;
    float dSat2 = dot(dSat, dSat);
    float dSatR = sqrt(dSat2);
    float satProx = exp(-dSatR / max(rx * 0.42, 0.004)) * satVis;

    // Razor-crisp optical hairline (~0.65px Gaussian) + scale-adaptive micro-sheath (ZERO hazy oval patch & ZERO cutoff shell!)
    float coreHair = exp(-distE * distE * 5800000.0);
    float mistDecay = max(460.0, 8.5 / max(ry, 0.004));
    float softMist = exp(-distE * mistDecay) * 0.032 * smoothstep(5.0, 1.6, rNorm);

    float3 ringCol = lerp(colBack, colFront, clamp(frontShade * 0.60 + centerSheen * 0.40, 0.0, 1.0));
    float3 acc = (ringCol * (coreHair * (0.78 + 0.56 * satProx) + softMist)
                + float3(1.00, 0.99, 0.97) * coreHair * 0.24 * frontShade * (0.40 + 0.60 * satProx))
               * frontShade * centerSheen * sweepMask * gain;

    if (satVis > 0.01) {
        float sc = clamp(rx / 0.024, 0.55, 2.00);
        float sCut = smoothstep(6.2, 3.0, rNorm);
        float sCore = (0.0000038 * sc / (dSat2 + 0.0000030 * sc)) * exp(-dSatR * (64.0 / sqrt(sc)));
        float sHalo = exp(-dSatR * (58.0 / sqrt(sc))) * 0.14 * sqrt(sc) * sCut;
        acc += (float3(1.00, 0.99, 0.97) * sCore + colSat * sHalo) * satVis;
    }
    return acc;
}
