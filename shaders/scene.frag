#version 330 core
in vec3 vWorldPos;
in vec3 vNormal;
in vec2 vUV;

out vec4 FragColor;

uniform sampler2D uTexture;
uniform vec3 uViewPos;
uniform vec3 uTint;
uniform float uEmissive;
uniform float uTime;
uniform float uFogDensity;
uniform vec3 uFogColor;
uniform float uAmbientScale;
uniform vec2 uResolution;

uniform int uLightCount;
uniform vec3 uLightPos[16];
uniform vec3 uLightColor[16];
uniform float uLightPower[16];

float hash21(vec2 p)
{
    p = fract(p * vec2(123.34, 456.21));
    p += dot(p, p + 45.32);
    return fract(p.x * p.y);
}

void main()
{
    vec3 albedo = texture(uTexture, vUV).rgb * uTint;
    vec3 N = normalize(vNormal);
    vec3 toCam = uViewPos - vWorldPos;
    float camDist = length(toCam);

    vec3 lightAccum = vec3(0.0);
    for (int i = 0; i < 16; ++i)
    {
        if (i >= uLightCount)
            break;
        vec3 L = uLightPos[i] - vWorldPos;
        float d = max(length(L), 0.001);
        vec3 dir = L / d;
        // distance attenuation, inverse of a quadratic falloff
        float atten = uLightPower[i] / (1.0 + 0.09 * d + 0.028 * d * d);
        float ndl = max(dot(N, dir), 0.0);
        // a small omnidirectional term stands in for bounce light; the ceiling
        // takes a little more of it so the slabs read like real diffusers
        float bounce = 0.20 + 0.16 * max(-N.y, 0.0);
        lightAccum += uLightColor[i] * (ndl + bounce) * atten * 0.82;
    }

    // very low ambient so corners never go completely flat
    vec3 ambient = vec3(0.080, 0.075, 0.061) * (0.55 + 0.45 * max(N.y, 0.0)) * uAmbientScale;
    vec3 col = albedo * (lightAccum + ambient);

    // self lit surfaces: fluorescent diffuser and the EXIT plate
    col += albedo * uEmissive;

    // exponential distance fog, the corridor slowly vanishes into a warm haze
    float fog = 1.0 - exp(-uFogDensity * camDist);
    fog = clamp(fog, 0.0, 1.0);
    col = mix(col, uFogColor, fog * 0.94);

    // video-tape grade: grain, a cold far field and a warm near field
    float grain = hash21(gl_FragCoord.xy + vec2(uTime * 37.0, uTime * 91.0)) - 0.5;
    col += grain * 0.038;

    float far = smoothstep(8.0, 36.0, camDist);
    col *= mix(vec3(1.02, 1.0, 0.93), vec3(0.86, 0.90, 0.96), far * 0.45);

    // vignette
    vec2 uv = gl_FragCoord.xy / uResolution;
    float r = length(uv - vec2(0.5)) * 1.44;
    col *= 1.0 - 0.52 * pow(clamp(r, 0.0, 1.0), 2.2);

    // gentle desaturation, keeps the sickly yellow feel
    float lum = dot(col, vec3(0.299, 0.587, 0.114));
    col = mix(vec3(lum), col, 0.88);

    FragColor = vec4(clamp(col, 0.0, 1.0), 1.0);
}
