// Ported from DisciplesGL-Modern src/glsl/fsr (MIT, https://www.shadertoy.com/view/stXSWB).
Texture2D tex01 : register(t0, space2);
SamplerState samp01 : register(s0, space2);

struct PSInput {
    float4 v_color : TEXCOORD0;
    float2 v_uv : TEXCOORD1;
};
cbuffer Context : register(b0, space3) {
    float2 texSize;
    float2 coefs;
};

float3 RcasLoad(float2 p) { return tex01.SampleLevel(samp01, p / texSize, 0).rgb; }

float4 main(PSInput input) : SV_Target
{
    float2 ip = input.v_uv * texSize;
    float con = exp2(-coefs.x);

    float3 b = RcasLoad(ip + float2( 0.0, -1.0));
    float3 d = RcasLoad(ip + float2(-1.0,  0.0));
    float3 e = RcasLoad(ip);
    float3 f = RcasLoad(ip + float2( 1.0,  0.0));
    float3 h = RcasLoad(ip + float2( 0.0,  1.0));

    float bL = b.g + 0.5 * (b.b + b.r);
    float dL = d.g + 0.5 * (d.b + d.r);
    float eL = e.g + 0.5 * (e.b + e.r);
    float fL = f.g + 0.5 * (f.b + f.r);
    float hL = h.g + 0.5 * (h.b + h.r);

    float nz = 0.25 * (bL + dL + fL + hL) - eL;
    nz = saturate(abs(nz) / (max(max(bL, dL), max(eL, max(fL, hL))) - min(min(bL, dL), min(eL, min(fL, hL)))));
    nz = 1.0 - 0.5 * nz;

    float3 mn4 = min(min(b, d), min(f, h));
    float3 mx4 = max(max(b, d), max(f, h));
    float3 hitMin = mn4 / (4.0 * mx4);
    float3 hitMax = (1.0 - mx4) / (4.0 * mn4 - 4.0);
    float3 lobeRGB = max(-hitMin, hitMax);
    float lobe = max(-(0.25 - 1.0 / 16.0), min(max(lobeRGB.r, max(lobeRGB.g, lobeRGB.b)), 0.0)) * con;
    lobe *= nz;

    float3 c = (lobe * (b + d + h + f) + e) / (4.0 * lobe + 1.0);
    return float4(c, 1.0);
}
