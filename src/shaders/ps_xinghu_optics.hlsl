// Pass 1 Module B: Star-Arc Hailan Foreground Linear HDR Optics (Opening, Hero Star, Dust Ribbons, 16-Slot Stars)

float3 evalCinemaOpeningOptics(float2 starDelta, float sd, float t, float ip, float isStageIntro, float isOrbitIntro) {
    float3 col = float3(0.0, 0.0, 0.0);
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

        // Signature Star-Arc Gossamer Tilted -22° Optical Orbital Ring in Linear HDR (Color-Adapted: 主座破晓星蓝→香槟金!)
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

        // First-version iconic vertical celestial meridian light spire ascending from dome zenith (Star-Arc vertical meridian spire)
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

    return col;
}

float3 evalHeroSeaStarOptics(float2 hdHero, float t, float ip, float seaDrop, float isSeaIntro, float seaNebWarp, float seaWaveR) {
    float3 col = float3(0.0, 0.0, 0.0);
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

        // Star-Arc Sea Soft Sapphire Optical Glow-Halo animated with Clockwise 4-Arc Chasing Sweep!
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

        // Star-Arc Sea luminous soft optical glow-halo cross-section (converges identically to resting halo!)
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

    return col;
}

float3 evalOrbitDustRibbons(float2 uv, float2 p, float aspect, float t, float ip, float orbitDome, float isOrbitIntro) {
    float3 col = float3(0.0, 0.0, 0.0);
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

    return col;
}

float3 evalInteractiveHdrStars(float2 p, float aspect, float t) {
    float3 col = float3(0.0, 0.0, 0.0);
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

            // Binary companion star (orbiting warm-sapphire twin for dual-seat handoff / dual-agent relay!)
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

    return col;
}
