// Pass 1 Main Entry: Star-Arc Hailan 6-Layer Deep-Space & Dark-Ocean Linear HDR Shader (<= 330L)
// Output: Linear HDR (R16G16B16A16_FLOAT) prior to Dual-Kawase optical bloom & AgX tone mapping.
#include "ps_xinghu_math.hlsl"
#include "ps_xinghu_optics.hlsl"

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

    col += evalCinemaOpeningOptics(starDelta, sd, t, ip, isStageIntro, isOrbitIntro);
    col += evalHeroSeaStarOptics(hdHero, t, ip, seaDrop, isSeaIntro, seaNebWarp, seaWaveR);
    col += evalOrbitDustRibbons(uv, p, aspect, t, ip, orbitDome, isOrbitIntro);
    col += evalInteractiveHdrStars(p, aspect, t);
    // Subtle cinema optical vignette (opens smoothly from deep framing during intro)
    float vig = 1.0 - dot(p * float2(0.34, 0.40), p * float2(0.34, 0.40));
    float introFadeIn = lerp(1.0, smoothstep(0.00, 0.08, ip), inIntro);
    col *= clamp(vig, 0.50, 1.0) * introFadeIn;

    return float4(max(col, float3(0.0, 0.0, 0.0)), 1.0);
}

