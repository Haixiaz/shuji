// Pass 1: 「星弧海澜 (XingHu HaiLan)」6-Layer Deep-Space & Dark-Ocean Optical Shader
// Output: Linear HDR (R16G16B16A16_FLOAT) prior to Dual-Kawase optical bloom & AgX tone mapping.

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

// Signature «T-CD87» Gossamer Tilted Optical Orbital Ring + Orbiting Companion Star (Linear HDR + Color-Adapted)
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

float4 main(PSIn inp) : SV_Target {
    // Convert D3D top-left SV_Position to bottom-up optical coordinates
    float2 fragCoord = float2(inp.pos.x, u_res.y - inp.pos.y);
    float2 uv = fragCoord / max(u_res, float2(1.0, 1.0));
    float aspect = u_res.x / max(u_res.y, 1.0);
    float2 p = (uv - 0.5) * float2(aspect, 1.0);

    float2 par = u_mouse * lerp(0.018, 0.044, u_pure);
    float2 sp = p + float2(par.x, par.y * 0.52);

    float t = u_time;
    float energy = u_stream;

    float seaDrop   = clamp(u_mode.x, 0.0, 1.0);
    float orbitDome = clamp(u_mode.y, 0.0, 1.0);
    float introRaw  = clamp(u_mode.w, 0.0, 1.0);
    float inIntro   = step(0.0005, introRaw);
    float ip        = introRaw;

    // Dispatch exact bespoke intro physics per theme (0=星海, 1=主座, 2=星轨), ZERO cross-theme collision & ZERO horizon jump!
    float isSeaIntro   = inIntro * step(0.5, seaDrop);
    float isOrbitIntro = inIntro * (1.0 - step(0.5, seaDrop)) * step(0.5, orbitDome);
    float isStageIntro = inIntro * (1.0 - step(0.5, seaDrop)) * (1.0 - step(0.5, orbitDome));

    // 1. Curved Celestial Horizon Arc — strictly locked to each theme's native apex from Frame 0 (zero vertical slide glitch!)
    float arcRadius = lerp(3.25, 3.85, seaDrop);
    float baseApexY = lerp(0.10, 0.025, u_pure);
    float apexY = lerp(lerp(baseApexY, -0.365, seaDrop), -0.155, orbitDome);
    float2 arcCenter = float2(0.0, apexY - arcRadius);
    float2 fromCenter = sp - arcCenter;
    float distC = length(fromCenter);
    float h = distC - arcRadius;
    float theta = atan2(fromCenter.x, max(fromCenter.y, 0.001));
    float arcS = theta * arcRadius;

    // Theme-specific radial / meridian reveal masks (ALL converge smoothly to exactly 1.0 at ip = 1.0!)
    float2 heroPos = float2(0.0, 0.068);
    float2 hdHero  = sp - heroPos;
    float  hdist   = length(hdHero);
    float  seaNebWarp = (fbm3(hdHero * 4.6 + float2(1.7, -2.3)) - 0.5) * 0.26;
    float  seaWaveR = 0.02 + 1.72 * pow(smoothstep(0.14, 0.70, ip), 1.20);
    float  seaRadMask = smoothstep(seaWaveR + 0.42, seaWaveR - 0.16, hdist + seaNebWarp);

    float introSkyVis = 1.0;
    float introStarVis = 1.0;
    float introSeaVis = 1.0;
    float introArcVis = 1.0;
    float introSweepR = 99.0;
    float introZenith = 1.0;
    if (isSeaIntro > 0.5) {
        // 星海: cosmic vault blooms radially outward from 主四芒星; bottom crescent awakens quietly afterward
        introSkyVis  = smoothstep(0.16, 0.64, ip) * (0.20 + 0.80 * seaRadMask);
        introStarVis = smoothstep(0.20, 0.68, ip) * seaRadMask;
        introSeaVis  = smoothstep(0.28, 0.72, ip);
        introArcVis  = smoothstep(0.24, 0.62, ip);
        introSweepR  = 0.04 + 2.55 * pow(smoothstep(0.22, 0.66, ip), 1.25);
        introZenith  = smoothstep(0.26, 0.64, ip);
    } else if (isOrbitIntro > 0.5) {
        // 星轨: planetary dome sweeps briskly from center meridian outward, sky dome illuminates with astronomical clarity
        introSkyVis  = smoothstep(0.16, 0.60, ip);
        introStarVis = smoothstep(0.22, 0.66, ip);
        introSeaVis  = smoothstep(0.18, 0.62, ip);
        introArcVis  = smoothstep(0.10, 0.40, ip);
        introSweepR  = 0.03 + 2.55 * pow(smoothstep(0.10, 0.54, ip), 1.28);
        introZenith  = smoothstep(0.04, 0.28, ip);
    } else if (isStageIntro > 0.5) {
        // 主座: horizon singularity dawn sweeping symmetrically across planetary star-arc
        introSkyVis  = smoothstep(0.18, 0.62, ip);
        introStarVis = smoothstep(0.22, 0.68, ip);
        introSeaVis  = smoothstep(0.22, 0.68, ip);
        introArcVis  = smoothstep(0.14, 0.44, ip);
        introSweepR  = 0.02 + 2.45 * pow(smoothstep(0.14, 0.60, ip), 1.35);
        introZenith  = smoothstep(0.04, 0.30, ip);
    }

    // 2. Deep-Space Sky Base + Domain-Warped Milky Way Nebula + Dust Absorption
    float skyRise = smoothstep(-0.06, 0.68, h);
    float3 col = lerp(float3(0.0040, 0.0155, 0.0420), float3(0.0007, 0.0026, 0.0092), skyRise) * lerp(0.26, 1.0, introSkyVis);

    float2 galBase = sp + float2(par.x * 0.35, par.y * 0.25);
    float galCenterY = lerp(apexY + 0.21, 0.08, seaDrop);
    float galCurve = galBase.y - galCenterY + 0.14 * sin(galBase.x * 1.42 + 0.45) - galBase.x * 0.09;
    float galBand = exp(-galCurve * galCurve * lerp(12.5, 7.2, seaDrop));
    float armD = galBase.y - (galCenterY + 0.14) - 0.11 * cos(galBase.x * 1.68 - 0.35);
    float galArm2 = exp(-armD * armD * lerp(15.5, 9.8, seaDrop));
    float galMask = clamp(galBand + galArm2 * 0.72, 0.0, 1.0) * smoothstep(-0.02, 0.12, h);

    float absorption = 1.0;
    if (galMask > 0.002) {
        float2 gUv = galBase * float2(2.4, 3.2) + float2(t * 0.005, -t * 0.003);
        float2 warpG = float2(fbm3(gUv + float2(3.1, 1.7)), fbm3(gUv + float2(-4.2, 6.3)));
        float nebCloud = fbm5(gUv + warpG * 1.35);
        float silk     = ridgedFbm(gUv * 2.2 - warpG * 1.15 + float2(6.4, -3.8));
        float dustLane = smoothstep(0.45, 0.72, fbm5(gUv * 1.9 + warpG * 1.55 + float2(21.0, -13.0)));
        absorption = lerp(1.0, 0.18, dustLane * galBand);

        float3 galSapphire = float3(0.024, 0.084, 0.210) * pow(max(nebCloud, 1e-6), 2.35);
        float3 galSilk     = float3(0.066, 0.140, 0.250) * pow(max(silk, 1e-6), 2.65) * 0.62;
        float3 galWarmCore = float3(0.155, 0.100, 0.060) * pow(max(nebCloud * silk, 1e-6), 1.95) * exp(-galCurve * galCurve * 22.0) * 0.90;
        col += (galSapphire + galSilk + galWarmCore) * galMask * absorption * (0.98 + 0.37 * max(u_pure, seaDrop * 0.72)) * introSkyVis;
    }

    float arcSweepMask = smoothstep(introSweepR + 0.24, introSweepR - 0.14, abs(arcS));
    float limbAtmo = exp(-max(h, 0.0) * lerp(7.4, 9.2, seaDrop)) * exp(-sp.x * sp.x * 0.75) * smoothstep(-0.03, 0.025, h);
    col += float3(0.014, 0.056, 0.136) * limbAtmo * (0.60 + 0.22 * energy) * introArcVis * arcSweepMask;

    // 3. 4-Scale Blackbody Parallax Starfield
    if (h > -0.022 && introStarVis > 0.005) {
        float topGuard = smoothstep(0.0, 0.11, 1.0 - uv.y);
        float skyVis = smoothstep(-0.018, 0.040, h);
        float3 stars = float3(0.0, 0.0, 0.0);

        // Keep background stars naturally recessed in 星海 so added conversation 4-point stars shine clearly
        float heroBgScale = lerp(1.0, 0.56, seaDrop) * lerp(1.0, 0.78, orbitDome);
        stars += starField3x3(sp + float2(0.27, 0.11) + par * 0.45 + float2(t * 0.0004, 0.0), 6.4, 0.922, 1.08, 0.42 * heroBgScale, t)
                 * 1.02 * heroBgScale * (0.35 + 0.65 * topGuard);
        stars += starField3x3(sp + float2(-0.21, 0.09) + par * 0.24 + float2(-t * 0.00025, 0.0), 13.8, 0.865, 0.90, 0.14 * heroBgScale, t * 0.85) * 0.94;
        float galDensityBoost = 0.65 + 1.32 * galMask * absorption;
        stars += starField3x3(sp + float2(0.41, -0.17) + par * 0.10 + float2(t * 0.00012, 0.0), 28.0, 0.815, 0.72, 0.0, t * 0.7) * galDensityBoost * 0.84;
        stars += starField3x3(sp * 1.15 + float2(4.7, -2.1), 52.0, 0.835, 0.58, 0.0, t * 0.5) * (0.52 + 1.18 * galMask) * 0.68;

        col += stars * skyVis * (0.86 + 0.30 * max(u_pure, seaDrop * 0.65)) * introStarVis;
    }

    // 4. Perspective 3D Night Ocean + Fresnel + Caustics + Starlight Glint + Interactive Ripple
    if (h < 0.028) {
        float seaMask = 1.0 - smoothstep(-0.008, 0.007, h);
        float depthCoord = max(-h, 0.0012);
        float perspZ = 0.36 / (depthCoord + 0.022);
        float2 seaXZ = float2(sp.x * perspZ * 0.72, perspZ * 0.64 - t * 0.17);
        float detailFade = smoothstep(0.005, 0.14, depthCoord);

        float eps = lerp(0.054, 0.030, detailFade);
        float2 rp = (u_ripple.xy - 0.5) * float2(aspect, 1.0);
        float rwC = rippleWave(p, rp, u_ripple.z, u_ripple.w, depthCoord);
        float rwX = rippleWave(p + float2(0.0032, 0.0), rp, u_ripple.z, u_ripple.w, depthCoord);
        float rwZ = rippleWave(p + float2(0.0, 0.0032), rp, u_ripple.z, u_ripple.w, depthCoord);

        float hC = seaHeight(seaXZ, t, detailFade) + rwC;
        float hX = seaHeight(seaXZ + float2(eps, 0.0), t, detailFade) + rwX;
        float hZ = seaHeight(seaXZ + float2(0.0, eps), t, detailFade) + rwZ;
        float3 N = normalize(float3((hC - hX) * 2.25, 0.86, (hC - hZ) * 2.25));
        float3 V = normalize(float3(-sp.x * 0.40, 0.26 + depthCoord * 0.66, 1.0));
        float NoV = clamp(dot(N, V), 0.0, 1.0);
        float fresnel = 0.04 + 0.96 * pow(max(1.0 - NoV, 1e-6), 4.0);

        float horizonProx = exp(-depthCoord * 2.2);
        float3 seaBody = lerp(float3(0.0020, 0.0105, 0.0320), float3(0.0095, 0.0400, 0.0980), horizonProx);

        float slopeFacing = clamp(N.z * 0.68 + N.y * 0.32 + hC * 0.52, 0.0, 1.0);
        float crestF = smoothstep(-0.14, 0.42, hC);
        float silkVol = pow(max(slopeFacing, 1e-6), 2.35) * (0.40 + 0.60 * exp(-depthCoord * 0.95));
        float crestSq = crestF * crestF * exp(-depthCoord * 0.95);
        seaBody += float3(0.010, 0.064, 0.155) * silkVol + float3(0.016, 0.088, 0.185) * crestSq;

        // Strictly monotonic time in oceanCaustics (NEVER multiply t * energy -> zero click time-warp or rewind!)
        float c1 = oceanCaustics(seaXZ * 0.62, t * 0.92);
        float c2 = oceanCaustics(seaXZ * 1.15 + float2(5.4, -3.1), t * 1.12);
        float cEnv = smoothstep(0.010, 0.11, depthCoord) * exp(-depthCoord * 0.78);
        float3 caustHue = lerp(float3(0.07, 0.46, 0.90), float3(0.54, 0.90, 1.00), crestF);
        seaBody += caustHue * (c1 * 0.58 + c2 * 0.52) * cEnv * (0.35 + 0.95 * crestF) * (0.38 + 0.14 * energy + 0.22 * u_pure);

        float3 Lzenith = normalize(float3(-sp.x * 0.30, 0.20 + depthCoord * 0.42, 0.94));
        float3 Hvec = normalize(Lzenith + V);
        float NoH = clamp(dot(N, Hvec), 0.0, 1.0);

        float riverX = (sp.x + N.x * 0.42) * (2.60 - depthCoord * 0.85);
        float riverMask = exp(-riverX * riverX);
        float stageRiverSw = 1.0 + isStageIntro * smoothstep(0.06, 0.30, ip) * (1.0 - smoothstep(0.46, 0.82, ip)) * 0.88;
        float broadSheen = pow(max(NoH, 1e-6), 20.0) * 0.26 * (0.20 + 0.80 * riverMask) * stageRiverSw;
        float crispGlint = pow(max(NoH, 1e-6), 85.0) * 1.45 * (0.18 + 0.82 * riverMask) * stageRiverSw;
        float diamondPin = pow(max(NoH, 1e-6), 300.0) * 4.20 * (0.15 + 0.85 * riverMask) * stageRiverSw;

        float3 skyRefl = lerp(float3(0.014, 0.058, 0.138), float3(0.15, 0.48, 0.88), horizonProx * exp(-sp.x * sp.x * 0.78));
        float3 seaRefl = skyRefl * fresnel * 0.82;
        seaRefl += float3(0.24, 0.66, 1.00) * broadSheen;
        seaRefl += float3(0.84, 0.90, 0.88) * crispGlint * (0.78 + 0.26 * energy);
        seaRefl += float3(1.00, 0.96, 0.88) * diamondPin * (0.88 + 0.30 * energy);

        float sparkEnv = smoothstep(0.015, 0.11, depthCoord) * exp(-depthCoord * 0.92);
        float3 waterStars1 = starField3x3(seaXZ * 0.26 + N.xz * 0.70, 5.8, 0.845, 1.00, 0.0, t * 1.4);
        float3 waterStars2 = starField3x3(seaXZ * 0.48 - N.xz * 0.50 + float2(3.2, 0.0), 10.5, 0.875, 0.74, 0.0, t * 1.9);
        seaRefl += (waterStars1 + waterStars2 * 0.82) * sparkEnv * (0.82 + 0.40 * u_pure);

        // Subtle starlight crest catch on the physical normal-perturbed click wave (zero painted cyan oval!)
        if (u_ripple.w > 0.01) {
            float crestGlint = max(rwC, 0.0) * 1.35 * (0.35 + 0.65 * fresnel);
            seaRefl += float3(0.76, 0.92, 1.00) * crestGlint;
        }

        // Tidal handoff luminous wave across ocean
        if (u_handoff > 0.001) {
            float waveFront = u_handoff * 1.32;
            float waveDist = abs(depthCoord - waveFront * 0.82);
            float tideBand = exp(-waveDist * waveDist * 56.0) * sin(clamp(u_handoff, 0.0, 1.0) * 3.14159);
            float3 tideHue = lerp(float3(1.00, 0.82, 0.64), float3(0.38, 0.82, 1.00), smoothstep(0.15, 0.85, u_handoff));
            seaRefl += tideHue * tideBand * (0.88 + 1.45 * c1 + 0.85 * crestF);
        }

        // Cinema opening dawn tide: sculpted velvety caustic crest for 主座 / 星轨 (星海 keeps bottom water quiet!)
        if ((isStageIntro > 0.5 || isOrbitIntro > 0.5) && ip > 0.20 && ip < 0.78) {
            float iw = clamp((ip - 0.20) / 0.54, 0.0, 1.0);
            float iFront = pow(iw, 1.15) * (isOrbitIntro > 0.5 ? 0.58 : 0.76);
            float iDist = abs(depthCoord - iFront * 0.68);
            float iBand = exp(-iDist * iDist * 145.0) * sin(iw * 3.14159) * smoothstep(0.008, 0.06, depthCoord);
            float3 iHue = (isOrbitIntro > 0.5)
                ? lerp(float3(0.32, 0.78, 1.00), float3(0.92, 0.78, 0.58), smoothstep(0.20, 0.80, iw))
                : lerp(float3(0.86, 0.72, 0.54), float3(0.20, 0.64, 0.98), smoothstep(0.18, 0.80, iw));
            seaRefl += iHue * iBand * (0.26 + 0.95 * c1 + 0.36 * crestF);
        }

        float3 seaTotal = (seaBody + seaRefl * (0.82 + 0.26 * u_pure)) * lerp(0.16, 1.0, introSeaVis);
        col = lerp(col, seaTotal, seaMask);
    }

    // 5. Star-Arc Canopy Jewels + Rayleigh Horizon Crest + Warm Core
    float arcSpan = exp(-sp.x * sp.x * 0.92) * introArcVis * arcSweepMask;
    float canopyTight   = exp(-max(-h, 0.0) * 10.5) * exp(-max(h, 0.0) * 34.0) * arcSpan;
    float canopyCascade = exp(-max(-h, 0.0) * 6.2)  * exp(-max(h, 0.0) * 18.0) * exp(-sp.x * sp.x * 1.08) * introArcVis * arcSweepMask;
    if (canopyCascade > 0.010) {
        float3 fineDust = arcJewels3x3(float2(arcS + t * 0.005, h), 56.0, 0.52, 0.0, t) * canopyTight;
        float3 midDust  = arcJewels3x3(float2(arcS - t * 0.0035 + 2.3, h), 26.0, 0.64, 0.0, t * 0.9) * canopyCascade;
        col += fineDust * (1.45 + 0.40 * u_pure + 0.35 * energy);
        col += midDust  * (1.15 + 0.40 * u_pure);

        float pearlEnv = exp(-max(-h, 0.0) * 12.0) * exp(-max(h, 0.0) * 24.0) * arcSpan;
        if (pearlEnv > 0.018) {
            float3 bokehPearls = arcJewels3x3(float2(arcS * 0.94 + 5.7, h * 0.94 - 0.4), 14.0, 0.845, 1.0, t * 0.72) * pearlEnv;
            col += bokehPearls * (0.98 + 0.37 * u_pure);
        }
    }

    float rayleighOuter = exp(-max(h, 0.0) * 13.5) * smoothstep(-0.022, 0.004, h) * arcSpan;
    float rayleighInner = exp(-abs(h) * 68.0) * arcSpan;
    float diamondCrest  = exp(-abs(h) * 285.0) * pow(max(arcSpan, 1e-6), 1.45);
    float warmRim       = exp(-abs(h + 0.003) * 195.0) * exp(-sp.x * sp.x * 3.4) * introArcVis * arcSweepMask;

    col += float3(0.08, 0.40, 0.78) * rayleighOuter * (0.44 + 0.26 * energy + 0.18 * u_pure);
    col += float3(0.36, 0.78, 1.00) * rayleighInner * (0.40 + 0.30 * energy + 0.18 * u_pure);
    col += float3(0.96, 0.98, 1.00) * diamondCrest  * (0.64 + 0.28 * energy + 0.18 * u_pure);
    col += float3(1.00, 0.88, 0.74) * warmRim       * (0.42 + 0.22 * energy);

    // Leading-edge diamond wavefront racing symmetrically left/right along the curved horizon during intro dawn!
    if (inIntro > 0.5) {
        float wfStart = (isSeaIntro > 0.5) ? 0.22 : ((isOrbitIntro > 0.5) ? 0.10 : 0.13);
        float wfEnd   = (isSeaIntro > 0.5) ? 0.68 : ((isOrbitIntro > 0.5) ? 0.58 : 0.66);
        if (ip > wfStart && ip < wfEnd) {
            float wfEnv = smoothstep(wfStart, wfStart + 0.09, ip) * (1.0 - smoothstep(wfEnd - 0.18, wfEnd, ip));
            float wfD = abs(abs(arcS) - introSweepR);
            float wfCore = exp(-wfD * wfD * 64.0) * exp(-abs(h) * 110.0) * wfEnv;
            float wfHalo = exp(-wfD * wfD * 14.0) * exp(-abs(h) * 24.0) * wfEnv;
            float wfGain = (isSeaIntro > 0.5) ? 0.68 : 1.00;
            float3 wfTint = (isOrbitIntro > 0.5) ? float3(1.00, 0.88, 0.70) : float3(0.54, 0.88, 1.00);
            col += (float3(1.00, 0.98, 0.94) * wfCore * 2.10 + wfTint * wfHalo * 0.65) * wfGain;
        }
    }

    if (u_handoff > 0.001) {
        float arcWaveX = abs(abs(sp.x) - u_handoff * 1.35);
        float arcPulse = exp(-arcWaveX * arcWaveX * 28.0) * exp(-abs(h) * 64.0) * sin(clamp(u_handoff, 0.0, 1.0) * 3.14159);
        col += float3(1.00, 0.86, 0.70) * arcPulse * 1.55;
    }

    // 6. Zenith Anamorphic Star + Hero Center 4-Point Star (主四芒星 emerges vividly in 星海!)
    float2 starDelta = sp - float2(0.0, apexY);
    float sd2 = dot(starDelta, starDelta);
    float sd = sqrt(sd2);
    float breath = 1.0 + 0.07 * sin(t * 1.45) + energy * 0.42 + sin(clamp(u_handoff, 0.0, 1.0) * 3.14159) * 0.75;

    float zCore = (0.00030 / (sd2 + 0.00018)) * exp(-sd * 14.5);
    float zHalo = exp(-sd * 19.0) * 0.24;
    float zStreakH = exp(-abs(starDelta.y) * 410.0) * exp(-abs(starDelta.x) * 6.8) * 0.88;
    float zStreakHSoft = exp(-abs(starDelta.y) * 110.0) * exp(-abs(starDelta.x) * 9.2) * 0.22;
    float zStreakV = exp(-abs(starDelta.x) * 320.0) * exp(-abs(starDelta.y) * 28.0) * 0.60;
    float2 rot45 = float2(starDelta.x + starDelta.y, starDelta.x - starDelta.y) * 0.7071;
    float zDiag = (exp(-abs(rot45.x) * 250.0) * exp(-abs(rot45.y) * 60.0)
                 + exp(-abs(rot45.y) * 250.0) * exp(-abs(rot45.x) * 60.0)) * 0.30;

    float3 zenithHue = lerp(float3(0.48, 0.84, 1.00), float3(1.00, 0.86, 0.70), clamp(u_handoff * 1.8, 0.0, 1.0));
    float3 zenithCol = float3(1.00, 0.99, 0.96) * (zCore * 0.74 + zStreakH * 0.74 + zStreakV * 0.80 + zDiag)
                     + zenithHue * (zHalo + zStreakH * 0.46 + zStreakHSoft);
    col += zenithCol * breath * (0.70 + 0.30 * u_pure) * introZenith;

    // 6b. Bespoke Per-Theme Ultra Cinema Opening Optics (100% Volumetric Linear HDR — ZERO plastic 2D vectors!)
    //   · 主座 (isStageIntro): Planetary eclipse diamond-ring corona + Panavision anamorphic lens flare & optical glass ghosts
    //   · 星轨 (isOrbitIntro): Binary sapphire/champagne star conjunction + velvet atmospheric twilight veil
    //   · 星海 (isSeaIntro):   Direct telescope optical rack-focus & organic corona on 主四芒星 in Section 6c (ZERO duplicate star!)
    if (isStageIntro > 0.5 && ip < 0.72) {
        float singIn  = smoothstep(0.01, 0.14, ip);
        float singOut = 1.0 - smoothstep(0.28, 0.64, ip);
        float singEnv = singIn * singOut;

        // Eclipse diamond-ring ignition (racks from warm atmospheric blur into crisp incandescent diamond point)
        float blurS = 1.0 - smoothstep(0.01, 0.20, ip);
        float sScale = lerp(0.55, 1.15, smoothstep(0.02, 0.22, ip)) * lerp(1.0, 0.55, smoothstep(0.28, 0.64, ip));
        float2 sdS = starDelta / max(sScale, 0.14);
        float sdS2 = dot(sdS, sdS);
        float sdSR = sqrt(sdS2);
        float sCore = (0.00036 / (sdS2 + 0.00011 + 0.00045 * blurS)) * exp(-sdSR * lerp(14.5, 8.5, blurS));
        float sAst  = pow(abs(sdS.x) + 1e-5, 0.50) + pow(abs(sdS.y) + 1e-5, 0.50);
        float sBody = exp(-sAst * lerp(14.5, 9.5, blurS)) * (1.28 * (1.0 - 0.35 * blurS));

        // Organic atmospheric eclipse corona (FBM dust-modulated Rayleigh mist — zero hard geometry!)
        float corNoise = 0.72 + 0.28 * fbm3(starDelta * 8.5 + float2(t * 0.08, -t * 0.05));
        float warmCorona = exp(-sd * 13.5) * 0.28 * corNoise * singEnv;
        float coolCorona = exp(-sd * 5.8) * 0.18 * corNoise * singEnv;

        // Panavision C-Series Anamorphic horizontal lens streak + delicate chromatic dispersion
        float anamSpan = 0.06 + 1.42 * pow(smoothstep(0.03, 0.32, ip), 1.12);
        float anamEnv  = smoothstep(0.02, 0.14, ip) * (1.0 - smoothstep(0.26, 0.54, ip));
        float anamCut  = 1.0 - smoothstep(anamSpan * 0.48, anamSpan, abs(starDelta.x));
        float anamCore = exp(-abs(starDelta.y) * 560.0) * exp(-abs(starDelta.x) * 2.5) * anamCut * 1.42;
        float anamBlue = exp(-abs(starDelta.y + 0.0022) * 185.0) * exp(-abs(starDelta.x) * 2.8) * anamCut * 0.44;
        float anamGold = exp(-abs(starDelta.y - 0.0020) * 215.0) * exp(-abs(starDelta.x) * 3.6) * anamCut * 0.38;
        float anamVert = exp(-abs(starDelta.x) * 440.0) * exp(-abs(starDelta.y) * 18.0) * 0.76 * singEnv;

        // Physical anamorphic multi-coated glass-element optical bokeh ghosts (feathered translucent sapphire & amber ellipses!)
        float gSpread = 0.12 + 0.22 * smoothstep(0.06, 0.42, ip);
        float gEnv    = smoothstep(0.08, 0.24, ip) * (1.0 - smoothstep(0.32, 0.58, ip));
        float2 g1L = (starDelta - float2(-gSpread, 0.0)) * float2(1.0, 3.6);
        float2 g1R = (starDelta - float2( gSpread, 0.0)) * float2(1.0, 3.6);
        float2 g2L = (starDelta - float2(-gSpread * 1.88, 0.0)) * float2(1.0, 4.4);
        float2 g2R = (starDelta - float2( gSpread * 1.88, 0.0)) * float2(1.0, 4.4);
        float ghostNear = (exp(-dot(g1L, g1L) * 42.0) + exp(-dot(g1R, g1R) * 42.0)) * 0.14 * gEnv;
        float ghostFar  = (exp(-dot(g2L, g2L) * 24.0) + exp(-dot(g2R, g2R) * 24.0)) * 0.085 * gEnv;

        col += float3(1.00, 0.99, 0.97) * ((sCore * 0.78 + sBody) * singEnv + anamCore * anamEnv + anamVert)
             + float3(0.32, 0.76, 1.00) * (anamBlue * anamEnv + coolCorona + ghostNear)
             + float3(1.00, 0.84, 0.62) * (anamGold * anamEnv + warmCorona + ghostFar);

        // Signature «T-CD87» Gossamer Tilted -22° Optical Orbital Ring in Linear HDR (Color-Adapted: 主座破晓星蓝→香槟金!)
        float stRingIn  = smoothstep(0.05, 0.17, ip);
        float stRingOut = 1.0 - smoothstep(0.46, 0.62, ip);
        float stRingA   = stRingIn * stRingOut;
        if (stRingA > 0.005) {
            float swRaw = clamp((ip - 0.05) / 0.36, 0.0, 1.0);
            float swE   = 1.0 - pow(1.0 - swRaw, 3.0);
            float scR   = lerp(0.84, 1.00, swE) * lerp(1.0, 0.90, smoothstep(0.46, 0.62, ip));
            float satA  = -2.45 + swE * 5.85 + t * 0.35;
            col += celestialOrbitRing(
                starDelta, 0.132 * scR, 0.052 * scR, 0.384,
                satA, stRingA * 0.92, clamp(0.10 + swE * 0.94, 0.0, 1.0),
                float3(0.30, 0.72, 1.00), // Far rim: deep horizon sapphire
                float3(1.00, 0.88, 0.70), // Near rim: warm dawn champagne-gold
                float3(1.00, 0.84, 0.60), // Companion star: warm dawn gold
                0.42 * stRingA
            );
        }
    } else if (isOrbitIntro > 0.5 && ip < 0.70) {
        // 星轨: Binary sapphire + champagne twin stars orbit gracefully into dome conjunction with wide velvet twilight glow (ZERO T-pole!)
        float orbIn  = smoothstep(0.01, 0.12, ip);
        float orbOut = 1.0 - smoothstep(0.30, 0.64, ip);
        float orbEnv = orbIn * orbOut;

        float convU = pow(1.0 - smoothstep(0.02, 0.36, ip), 1.65);
        float ang   = 0.35 + ip * 7.6;
        float sep   = 0.135 * convU;
        float2 offA = float2(cos(ang) * sep, sin(ang) * sep * 0.24);
        float2 dA   = starDelta - offA;
        float2 dB   = starDelta + offA;
        float rA2 = dot(dA, dA), rB2 = dot(dB, dB);
        float rA  = sqrt(rA2),   rB  = sqrt(rB2);

        float starA = ((0.00014 / (rA2 + 0.00008)) * exp(-rA * 22.0) + exp(-rA * 26.0) * 0.28);
        float starB = ((0.00014 / (rB2 + 0.00008)) * exp(-rB * 22.0) + exp(-rB * 26.0) * 0.28);

        // First-version iconic vertical celestial meridian light spire ascending from dome zenith (frames_v11/00_orbit_2_dome)
        float spireH    = 0.04 + 0.60 * smoothstep(0.08, 0.42, ip);
        float spireEnv  = smoothstep(0.06, 0.20, ip) * (1.0 - smoothstep(0.40, 0.64, ip));
        float upY       = max(starDelta.y, 0.0);
        float spireMask = smoothstep(-0.015, 0.015, starDelta.y) * (1.0 - smoothstep(spireH * 0.62, spireH, upY));
        float spireCore = exp(-abs(starDelta.x) * 480.0) * exp(-upY * 3.8) * spireMask * 1.15;
        float spireGlow = exp(-abs(starDelta.x) * 130.0) * exp(-upY * 5.2) * spireMask * 0.30;

        // Delicate horizontal dome-crest sheen
        float domeWing = exp(-abs(starDelta.y) * 440.0) * exp(-abs(starDelta.x) * 4.2) * 0.78 * orbEnv;
        float domeAura = exp(-abs(starDelta.y) * 105.0) * exp(-abs(starDelta.x) * 4.8) * 0.16 * orbEnv;

        col += float3(0.36, 0.78, 1.00) * (starA * orbEnv * 1.15 + spireGlow * spireEnv + domeAura)
             + float3(1.00, 0.82, 0.56) * (starB * orbEnv * 1.15)
             + float3(0.98, 0.99, 1.00) * ((starA + starB) * 0.38 * orbEnv + spireCore * spireEnv + domeWing);
    }

    // 6c. Hero Center 4-Point Celestial Jewel (主四芒星 in 星海) — 100% Pure JWST Telescope Optics (ZERO crosshair ring!)
    if (seaDrop > 0.01) {
        float2 hd = hdHero;
        float hd2 = dot(hd, hd);
        float hdist = sqrt(hd2);
        float hBreath = 1.0 + 0.045 * sin(t * 1.10);

        // Telescope optical rack-focus during 星海 intro: rich jewel-sapphire optical bokeh -> crisp crystal infinity focus!
        float seaCoreIn   = lerp(1.0, smoothstep(0.01, 0.15, ip), isSeaIntro);
        float focusBlur   = isSeaIntro * (1.0 - smoothstep(0.02, 0.30, ip));
        float seaNeedleIn = lerp(1.0, smoothstep(0.07, 0.34, ip), isSeaIntro);
        float seaSurge    = isSeaIntro * smoothstep(0.04, 0.22, ip) * (1.0 - smoothstep(0.32, 0.66, ip));

        // Rich deep-sapphire / champagne apochromatic optical focus halo (zero muddy gray fog!)
        float bokehRad = 0.012 + 0.044 * focusBlur;
        float bokehEdge = exp(-pow(hdist / max(bokehRad, 0.005), 2.2)) * focusBlur * seaCoreIn;
        float bokehBlue = exp(-pow(length(hd - float2(0.005 * focusBlur, 0.002 * focusBlur)) / (bokehRad * 1.32), 2.0)) * focusBlur * seaCoreIn;
        float bokehGold = exp(-pow(length(hd + float2(0.005 * focusBlur, 0.002 * focusBlur)) / (bokehRad * 0.82), 2.2)) * focusBlur * seaCoreIn;

        // Strictly bounded diffraction envelope: zero intrusion into top nav bar OR bottom horizon star!
        float hEnvH = 1.0 - smoothstep(0.14 * lerp(0.18, 1.0, seaNeedleIn), 0.30 * lerp(0.22, 1.0, seaNeedleIn) + 0.15 * seaSurge, abs(hd.x));
        float hEnvV = 1.0 - smoothstep(0.11 * lerp(0.18, 1.0, seaNeedleIn), 0.23 * lerp(0.22, 1.0, seaNeedleIn) + 0.09 * seaSurge, abs(hd.y));

        // Pinpoint diamond core (crisp high-contrast jewel, softens subtly at earliest rack-focus)
        float coreSoft = 0.000095 + 0.00068 * focusBlur * focusBlur;
        float hCore = (0.00022 * (1.0 + 0.72 * seaSurge) / (hd2 + coreSoft)) * exp(-hdist * lerp(17.0, 12.0, max(seaSurge, focusBlur))) * seaCoreIn;
        float hHalo = (exp(-hdist * 12.5) * (0.12 + 0.11 * seaSurge) + exp(-hdist * 32.0) * (0.22 + 0.14 * seaSurge)) * seaCoreIn;

        // Razor concave 4-point diamond star body: |x|^0.50 + |y|^0.50
        float bodyTight = lerp(14.2, 19.0, 1.0 - seaNeedleIn);
        float ast = pow(abs(hd.x) + 1e-5, 0.50) + pow(abs(hd.y) + 1e-5, 0.50);
        float hStarBody = exp(-ast * bodyTight) * (1.36 + 0.34 * seaSurge) * seaCoreIn * (1.0 - 0.38 * focusBlur);

        // Ultra-delicate tapered JWST diffraction needles with physical sapphire/champagne chromatic prism dispersion
        float hNeedleH = exp(-abs(hd.y) * 355.0) * exp(-abs(hd.x) * lerp(13.5, 6.4, seaSurge)) * (1.02 + 0.58 * seaSurge) * hEnvH * seaNeedleIn;
        float hNeedleV = exp(-abs(hd.x) * 355.0) * exp(-abs(hd.y) * lerp(16.5, 10.8, seaSurge)) * (0.96 + 0.34 * seaSurge) * hEnvV * seaNeedleIn;
        float hDispHBlue = exp(-abs(hd.y + 0.0016) * 165.0) * exp(-abs(hd.x) * 14.5) * (0.24 + 0.22 * seaSurge) * hEnvH * seaNeedleIn;
        float hDispHGold = exp(-abs(hd.y - 0.0014) * 185.0) * exp(-abs(hd.x) * 17.0) * (0.20 + 0.18 * seaSurge) * hEnvH * seaNeedleIn;
        float hDispVBlue = exp(-abs(hd.x + 0.0014) * 175.0) * exp(-abs(hd.y) * 18.0) * (0.18 + 0.14 * seaSurge) * hEnvV * seaNeedleIn;
        float hDispVGold = exp(-abs(hd.x - 0.0014) * 185.0) * exp(-abs(hd.y) * 19.5) * (0.18 + 0.14 * seaSurge) * hEnvV * seaNeedleIn;

        // Whisper-fine 45-degree crystal micro-facets
        float2 h45 = float2(hd.x + hd.y, hd.x - hd.y) * 0.7071;
        float hDiag = (exp(-abs(h45.x) * 430.0) * exp(-abs(h45.y) * 50.0)
                     + exp(-abs(h45.y) * 430.0) * exp(-abs(h45.x) * 50.0)) * 0.28 * hEnvV * seaNeedleIn;

        // Rich deep-sapphire cosmic dust corona illuminated gently from within by 主四芒星
        float2 corUv = hd * 10.5 + float2(t * 0.018, -t * 0.012);
        float corWisp = pow(max(fbm3(corUv), 1e-6), 1.85);
        float corRadial = exp(-hdist * 9.6) * smoothstep(0.012, 0.070, hdist) * corWisp * (0.24 + 0.14 * seaSurge) * seaCoreIn;

        // Exact v11 «00_sea_3_stars» Soft Sapphire Optical Glow-Halo animated with v11's Clockwise 4-Arc Chasing Sweep!
        // MATHEMATICAL C-INFINITY CONTINUITY: Uses the EXACT SAME restingGap tapered envelope during intro & rest,
        // so as swEase -> 1.0 (ip >= 0.48) EVERY SINGLE PIXEL is bit-identical to resting state (ZERO 1-frame snap/jump!).
        float swRaw   = clamp((ip - 0.06) / 0.42, 0.0, 1.0);
        float swEase  = 1.0 - pow(1.0 - swRaw, 3.0);
        float ringVis = lerp(1.0, smoothstep(0.05, 0.16, ip), isSeaIntro);
        float ringIgn = isSeaIntro * smoothstep(0.06, 0.20, ip) * (1.0 - smoothstep(0.42, 0.62, ip));
        float rRing   = lerp(0.108, 0.103 + 0.005 * swEase, isSeaIntro);

        // Clockwise polar angle [0 .. 2*PI) folded into 4 symmetric 90-deg quadrants [0 .. PI/2)
        float cwAng      = frac((-atan2(hd.y, hd.x)) / 6.2831853 + 1.0) * 6.2831853;
        float qIdx       = floor(cwAng / 1.5707963);
        float qLocal     = cwAng - qIdx * 1.5707963; // 0 = cardinal axis -> PI/2 = next cardinal axis
        float restingGap = smoothstep(0.015, 0.055, min(abs(hd.x), abs(hd.y))); // exact graceful tapered 8°..82° silhouette!
        // Sweep front starts at 8° (0.14 rad) and sweeps past 90° (1.80 rad) -> sweepHeadMask === 1.000000 by swEase=1.0!
        float qHead      = 0.14 + 1.66 * lerp(1.0, swEase, isSeaIntro);
        float sweepMask  = 1.0 - smoothstep(qHead - 0.16, qHead + 0.04, qLocal);
        float arcAngular = restingGap * lerp(1.0, sweepMask, isSeaIntro);
        float wakeBoost  = isSeaIntro * exp(-max(0.0, qHead - qLocal) * 4.5) * (1.0 - smoothstep(0.76, 0.96, swRaw)) * 0.68;

        // Exact v11/00_sea_3_stars luminous soft optical glow-halo cross-section (converges identically to resting halo!)
        float drCore    = abs(hdist - rRing);
        float astGlow   = exp(-pow(drCore * 340.0, 2.0)) * (0.088 + 0.052 * ringIgn) * (1.0 + wakeBoost);
        float astSheath = exp(-drCore * 118.0) * (0.024 + 0.022 * ringIgn) * (1.0 + wakeBoost * 0.55);
        float astMask   = arcAngular * ringVis;

        // 4 delicate Linear HDR pinpoint star-sparks riding along the clockwise-sweeping tapered arcs (dissolve cleanly before 82° tip!)
        float3 tipCol = float3(0.0, 0.0, 0.0);
        if (isSeaIntro > 0.5 && swRaw > 0.02 && swRaw < 0.88) {
            float tipEnv = smoothstep(0.02, 0.12, swRaw) * (1.0 - smoothstep(0.62, 0.86, swRaw));
            float qTip   = min(qHead, 1.38); // smoothly stops before the 82° taper tip — never crashes into the spikes!
            [unroll]
            for (int qi = 0; qi < 4; ++qi) {
                float tipCw = (float)qi * 1.5707963 + qTip;
                float2 tipPos = float2(cos(tipCw), -sin(tipCw)) * rRing;
                float2 dt = hd - tipPos;
                float dt2 = dot(dt, dt);
                float dtr = sqrt(dt2);
                float tCore = (0.0000044 / (dt2 + 0.0000038)) * exp(-dtr * 60.0);
                float tHalo = exp(-dtr * 52.0) * 0.15;
                float tSpk  = (exp(-abs(dt.y) * 780.0) * exp(-abs(dt.x) * 74.0)
                             + exp(-abs(dt.x) * 780.0) * exp(-abs(dt.y) * 74.0)) * 0.30;
                float3 tHue = ((qi == 1) || (qi == 3)) ? float3(1.00, 0.87, 0.68) : float3(0.46, 0.84, 1.00);
                tipCol += (float3(1.00, 0.99, 0.97) * (tCore + tSpk) + tHue * tHalo) * tipEnv;
            }
        }

        // Soft volumetric nebula-awakening mist riding the organic nebula wave outward during 星海 Beat 2
        float seaNebPulse = isSeaIntro * smoothstep(0.14, 0.30, ip) * (1.0 - smoothstep(0.46, 0.74, ip))
                          * exp(-pow((hdist + seaNebWarp - seaWaveR * 0.65) * 6.5, 2.0)) * 0.10;

        float3 heroSapphire  = float3(0.32, 0.74, 1.00);
        float3 heroDeepBlue  = float3(0.10, 0.44, 0.92);
        float3 heroChampagne = float3(1.00, 0.86, 0.66);
        float3 heroCol = float3(1.00, 0.99, 0.97) * (hCore * 0.72 + hStarBody + hNeedleH * 0.74 + hNeedleV * 0.74 + hDiag + bokehEdge * 0.22 + astGlow * 0.28 * astMask)
                       + heroSapphire * (hHalo + hDispHBlue + hDispVBlue + seaNebPulse + (astGlow + astSheath) * astMask)
                       + heroDeepBlue * (corRadial * 1.15 + bokehBlue * 0.44 + astSheath * 0.55 * astMask)
                       + heroChampagne * (hDispHGold + hDispVGold + hHalo * 0.30 + corRadial * 0.24 + bokehGold * 0.22 + astGlow * wakeBoost * 0.32 * astMask)
                       + tipCol;

        col += heroCol * hBreath * seaDrop * 0.90;
    }

    // 6d. Native Linear HDR Ethereal Celestial Orbital Dust-Ribbons for 星轨 (0.0px locked, zero vertical clip seam, zero neon wire!)
    if (orbitDome > 0.01) {
        float uArc = clamp((uv.x - 0.05) / 0.90, 0.0, 1.0);
        float uSpan = smoothstep(0.035, 0.15, uv.x) * smoothstep(0.965, 0.85, uv.x);
        float domeUnder = max(0.01, 3.25 * 3.25 - p.x * p.x);
        float domeY = (-0.155 - 3.25) + sqrt(domeUnder);
        float archS = sin(uArc * 3.14159265);
        float distFromCenter = abs(uArc - 0.5) * 2.0; // 0 at meridian -> 1 at horizon wings

        // Inner champagne-amber orbital mist (lift = 0.152) & Outer deep ice-sapphire orbital mist (lift = 0.306)
        [unroll]
        for (int oi = 0; oi < 2; ++oi) {
            float liftN  = (oi == 0) ? 0.152 : 0.306;
            float tStart = (oi == 0) ? 0.08  : 0.14;
            float tEnd   = (oi == 0) ? 0.48  : 0.54;
            float swRaw  = clamp((ip - tStart) / max(0.05, tEnd - tStart), 0.0, 1.0);
            float swEase = 1.0 - pow(1.0 - swRaw, 3.0);
            float sweep  = lerp(1.0, swEase, isOrbitIntro);
            if (sweep <= 0.005) continue;

            float yArc = domeY + liftN * (1.0 + 0.22 * archS);
            float dy = abs(p.y - yArc);
            float slope = abs(-p.x / sqrt(domeUnder) + (liftN * 0.22 * 3.14159265 * cos(uArc * 3.14159265)) / max(0.90 * aspect, 0.25));
            float dn = dy / sqrt(1.0 + slope * slope);

            // Soft feathered sweep & horizon wing fade (zero hard edge!)
            float inSweep = 1.0 - smoothstep(max(0.001, sweep - 0.065), sweep + 0.015, distFromCenter);
            float edgeBell = pow(max(archS, 1e-5), 1.30) * uSpan;

            // Organic cosmic stardust density modulation (reads as luminous celestial dust stream, NEVER a solid neon bar!)
            float dustFlow = fbm3(float2(uArc * 20.0 + (float)oi * 5.7 - t * (0.09 + 0.04 * (float)oi), 1.8 + (float)oi * 3.4));
            float dustMod  = 0.34 + 0.66 * pow(max(dustFlow, 1e-5), 1.25);
            float microSpark = pow(max(vnoise(float2(uArc * 165.0 + t * 0.20, 13.7 + (float)oi * 6.1)), 1e-6), 9.5);

            // Subtle luminous ignition settles cleanly into whisper-fine gossamer resting presence
            float igniteGain = isOrbitIntro * smoothstep(tStart, tStart + 0.12, ip) * (1.0 - smoothstep(tEnd - 0.06, 0.70, ip));
            float ribbonGain = lerp(0.17, 0.48, igniteGain) * orbitDome * edgeBell * inSweep;

            // Razor-gossamer optical thread + soft sapphire/champagne star-mist sheath
            float coreFil  = exp(-dn * dn * 4200000.0) * dustMod;
            float softMist = exp(-dn * 115.0) * 0.095 * dustMod;
            float stardust = exp(-dn * 340.0) * microSpark * 0.42;

            float3 ribHue = (oi == 0)
                ? float3(0.96, 0.80, 0.58)
                : float3(0.36, 0.78, 1.00);
            col += (float3(0.96, 0.98, 1.00) * (coreFil * 0.30 + stardust) + ribHue * (coreFil * 0.62 + softMist)) * ribbonGain;

            // Delicate pinpoint 4-point diamond comet stars leading the symmetric sweep (NO bulky round white bulbs, NO clip box!)
            if (isOrbitIntro > 0.5 && swRaw > 0.01 && swRaw < 0.985) {
                float tipFade = smoothstep(0.01, 0.12, swRaw) * (1.0 - smoothstep(0.72, 0.985, swRaw));
                float uHeadR = 0.5 + 0.5 * swEase;
                float uHeadL = 0.5 - 0.5 * swEase;
                float xHR = (0.05 + 0.90 * uHeadR - 0.5) * aspect;
                float xHL = (0.05 + 0.90 * uHeadL - 0.5) * aspect;
                float archH = sin(uHeadR * 3.14159265);
                float yHR = (-0.155 - 3.25) + sqrt(max(0.01, 3.25 * 3.25 - xHR * xHR)) + liftN * (1.0 + 0.22 * archH);
                float yHL = (-0.155 - 3.25) + sqrt(max(0.01, 3.25 * 3.25 - xHL * xHL)) + liftN * (1.0 + 0.22 * archH);

                float2 dR = p - float2(xHR, yHR);
                float2 dL = p - float2(xHL, yHL);
                float dR2 = dot(dR, dR), dL2 = dot(dL, dL);
                float rR = sqrt(dR2),    rL = sqrt(dL2);

                // Crisp micro-diamond 4-point star head + slender optical spikes
                float astR = pow(abs(dR.x) + 1e-5, 0.52) + pow(abs(dR.y) + 1e-5, 0.52);
                float astL = pow(abs(dL.x) + 1e-5, 0.52) + pow(abs(dL.y) + 1e-5, 0.52);
                float headDia = (exp(-astR * 52.0) + exp(-astL * 52.0)) * 0.72
                              + (exp(-abs(dR.y) * 820.0) * exp(-abs(dR.x) * 58.0) + exp(-abs(dR.x) * 820.0) * exp(-abs(dR.y) * 64.0)
                               + exp(-abs(dL.y) * 820.0) * exp(-abs(dL.x) * 58.0) + exp(-abs(dL.x) * 820.0) * exp(-abs(dL.y) * 64.0)) * 0.55;
                float headCore = (0.0000075 / (dR2 + 0.0000055)) * exp(-rR * 52.0)
                               + (0.0000075 / (dL2 + 0.0000055)) * exp(-rL * 52.0);
                float headHalo = (exp(-rR * 44.0) + exp(-rL * 44.0)) * 0.14;

                // Feathered stardust wake dissolving smoothly behind each diamond tip
                float wakeD = max(0.0, sweep - distFromCenter);
                float wake = exp(-wakeD * 14.0) * exp(-dn * 320.0) * 0.34 * inSweep * uSpan;

                col += (float3(1.00, 0.99, 0.96) * (headCore * 0.85 + headDia) + ribHue * (headHalo + wake)) * tipFade * orbitDome;
            }
        }
    }

    // 7. Interactive Celestial Stars (星海对话星辰 & 星轨任务星体) — 100% Linear HDR + Dual-Kawase Bloom + Breathing Lighthouse!
    // Zero 2D flat D2D stickers: every interactive star is born directly inside linear optical light space!
    int starCount = clamp((int)(u_mode.z + 0.5), 0, 16);
    if (starCount > 0) {
        [loop]
        for (int si = 0; si < starCount; ++si) {
            float4 stInfo = u_stars[si];
            float4 stMeta = u_star_meta[si];
            float sz = stInfo.z;
            float visOp = stMeta.w;
            if (sz <= 0.01 || visOp <= 0.01) continue;

            // Exact 0.0px lock with top-down D2D coordinates (u_stars[si].xy in [0..1] top-down)
            float2 sPos = (float2(stInfo.x, 1.0 - stInfo.y) - 0.5) * float2(aspect, 1.0);
            float2 d = p - sPos;
            float r2 = dot(d, d);
            // Fast bounding cull for maximum GPU throughput
            if (r2 > 0.055) continue;
            float r = sqrt(r2);

            float beacon = clamp(stMeta.x, 0.0, 1.0);
            float phase  = stMeta.y;
            float isBin  = stMeta.z;

            // Organic Cepheid-variable breathing light for unread messages / running / review attention!
            // Pure velvet optical luminosity swell + spike flare (ZERO sharp circular target rings!)
            float cyc = 0.5 + 0.5 * sin(t * 2.15 + phase);
            float cycSmooth = pow(cyc, 1.65);
            float gentleTwinkle = 0.90 + 0.10 * sin(t * 1.15 + phase * 1.7);
            float breathMul = lerp(gentleTwinkle, 0.58 + 1.05 * cycSmooth, beacon);

            // Cohesive haute-horlogerie cosmic palette: ice-sapphire / champagne-gold / breathing pearl-gold
            float3 hueCol = float3(0.46, 0.84, 1.00);
            if (stInfo.w > 1.5)      hueCol = lerp(float3(0.54, 0.86, 1.00), float3(1.00, 0.88, 0.68), 0.30 + 0.55 * cycSmooth);
            else if (stInfo.w > 0.5) hueCol = float3(1.00, 0.84, 0.62);
            float3 coreWhite = lerp(float3(0.97, 0.99, 1.00), float3(1.00, 0.97, 0.91), clamp(stInfo.w * 0.45, 0.0, 1.0));

            // Refined jewel-scale constellation stars (preserves central 主四芒星 dominance & crisp label legibility!)
            float sc = sz * 0.62;
            float core = (0.0000068 * sc / (r2 + 0.0000048)) * exp(-r * 54.0);
            float haloDecay = lerp(52.0, 32.0, beacon * cycSmooth);
            float halo = exp(-r * haloDecay) * (0.095 * sc + 0.22 * beacon * cycSmooth);

            float ast = pow(abs(d.x) + 1e-5, 0.52) + pow(abs(d.y) + 1e-5, 0.52);
            float bodyScale = 44.0 / sqrt(max(sc * lerp(1.0, 1.25, beacon * cycSmooth), 0.30));
            float starBody = exp(-ast * bodyScale) * 0.72 * sc;

            float spikeTight = lerp(74.0, 36.0, clamp((sz - 0.8) * 0.55 + beacon * cycSmooth * 0.58, 0.0, 1.0));
            float spH = exp(-abs(d.y) * 760.0) * exp(-abs(d.x) * spikeTight) * 0.68 * sc;
            float spV = exp(-abs(d.x) * 760.0) * exp(-abs(d.y) * (spikeTight * 1.15)) * 0.64 * sc;

            // Whisper chromatic prism dispersion along spikes
            float dispH = exp(-abs(d.y) * 290.0) * exp(-abs(d.x) * (spikeTight * 1.20)) * 0.11 * sc;
            float dispV = exp(-abs(d.x) * 290.0) * exp(-abs(d.y) * (spikeTight * 1.30)) * 0.10 * sc;

            float3 sCol = coreWhite * (core * 0.92 + starBody * 0.80 + spH * 0.76 + spV * 0.76)
                        + hueCol * (halo + dispH + dispV);

            // Soft velvet breathing aura (pure Gaussian atmospheric breath — zero hard ring!)
            if (beacon > 0.05) {
                float velvetAura = exp(-r * 24.0) * 0.18 * cycSmooth * beacon;
                float3 bHue = lerp(float3(0.58, 0.88, 1.00), float3(1.00, 0.88, 0.68), cycSmooth);
                sCol += bHue * velvetAura;
            }

            // Binary companion star (orbiting warm-sapphire twin for dual-seat handoff / Codex relay!)
            if (isBin > 0.5) {
                float bAng = t * 1.15 + phase;
                float2 bOff = float2(cos(bAng) * 0.0110, sin(bAng) * 0.0045);
                float2 bRot = float2(bOff.x * 0.927 + bOff.y * 0.375, -bOff.x * 0.375 + bOff.y * 0.927);
                float2 db = d - bRot;
                float db2 = dot(db, db);
                float dbr = sqrt(db2);
                float bCore = (0.0000042 * sc / (db2 + 0.0000038)) * exp(-dbr * 68.0);
                float bHalo = exp(-dbr * 70.0) * 0.12 * sc;
                float3 twinHue = (stInfo.w > 0.5) ? float3(0.46, 0.84, 1.00) : float3(1.00, 0.85, 0.64);
                sCol += float3(1.00, 0.99, 0.97) * bCore + twinHue * bHalo;
            }

            col += sCol * breathMul * visOp;
        }
    }

    // Subtle cinema optical vignette (opens smoothly from deep framing during intro)
    float vig = 1.0 - dot(p * float2(0.34, 0.40), p * float2(0.34, 0.40));
    float introFadeIn = lerp(1.0, smoothstep(0.00, 0.08, ip), inIntro);
    col *= clamp(vig, 0.50, 1.0) * introFadeIn;

    return float4(max(col, float3(0.0, 0.0, 0.0)), 1.0);
}
