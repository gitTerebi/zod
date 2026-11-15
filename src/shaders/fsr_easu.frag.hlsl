// Ported from DisciplesGL-Modern src/glsl/fsr (MIT, https://www.shadertoy.com/view/stXSWB).
Texture2D tex01 : register(t0, space2);
SamplerState samp01 : register(s0, space2);

struct PSInput {
    float4 v_color : TEXCOORD0;
    float2 v_uv : TEXCOORD1;
};
cbuffer Context : register(b0, space3) {
    float2 texSize;
    float2 dstSize;
};

float3 EasuCF(float2 p) { return tex01.SampleLevel(samp01, p, 0).rgb; }

void EasuTapF(inout float3 aC, inout float aW, float2 off, float2 dir, float2 len, float lob, float clp, float3 c)
{
    float2 v = float2(dot(off, dir), dot(off, float2(-dir.y, dir.x)));
    v *= len;
    float d2 = min(dot(v, v), clp);
    float wB = 0.4 * d2 - 1.0;
    float wA = lob * d2 - 1.0;
    wB *= wB;
    wA *= wA;
    wB = 1.5625 * wB - 0.5625;
    float w = wB * wA;
    aC += c * w;
    aW += w;
}

void EasuSetF(inout float2 dir, inout float len, float w, float lA, float lB, float lC, float lD, float lE)
{
    float lenX = max(abs(lD - lC), abs(lC - lB));
    float dirX = lD - lB;
    dir.x += dirX * w;
    lenX = saturate(abs(dirX) / lenX);
    lenX *= lenX;
    len += lenX * w;
    float lenY = max(abs(lE - lC), abs(lC - lA));
    float dirY = lE - lA;
    dir.y += dirY * w;
    lenY = saturate(abs(dirY) / lenY);
    lenY *= lenY;
    len += lenY * w;
}

float4 main(PSInput input) : SV_Target
{
    float2 ip = input.v_uv * dstSize - 0.5;

    float4 con0 = float4(texSize / dstSize, 0.5 * texSize / dstSize - 0.5);
    float4 con1 = float4(1.0, 1.0, 1.0, -1.0) / texSize.xyxy;
    float4 con2 = float4(-1.0, 2.0, 1.0, 2.0) / texSize.xyxy;
    float4 con3 = float4(0.0, 4.0, 0.0, 0.0) / texSize.xyxy;

    float2 pp = ip * con0.xy + con0.zw;
    float2 fp = floor(pp);
    pp -= fp;

    float2 p0 = fp * con1.xy + con1.zw;
    float2 p1 = p0 + con2.xy;
    float2 p2 = p0 + con2.zw;
    float2 p3 = p0 + con3.xy;

    float4 off = float4(-0.5, 0.5, -0.5, 0.5) * con1.xxyy;
    float3 bC = EasuCF(p0 + off.xw); float bL = bC.g + 0.5 * (bC.r + bC.b);
    float3 cC = EasuCF(p0 + off.yw); float cL = cC.g + 0.5 * (cC.r + cC.b);
    float3 iC = EasuCF(p1 + off.xw); float iL = iC.g + 0.5 * (iC.r + iC.b);
    float3 jC = EasuCF(p1 + off.yw); float jL = jC.g + 0.5 * (jC.r + jC.b);
    float3 fC = EasuCF(p1 + off.yz); float fL = fC.g + 0.5 * (fC.r + fC.b);
    float3 eC = EasuCF(p1 + off.xz); float eL = eC.g + 0.5 * (eC.r + eC.b);
    float3 kC = EasuCF(p2 + off.xw); float kL = kC.g + 0.5 * (kC.r + kC.b);
    float3 lC = EasuCF(p2 + off.yw); float lL = lC.g + 0.5 * (lC.r + lC.b);
    float3 hC = EasuCF(p2 + off.yz); float hL = hC.g + 0.5 * (hC.r + hC.b);
    float3 gC = EasuCF(p2 + off.xz); float gL = gC.g + 0.5 * (gC.r + gC.b);
    float3 oC = EasuCF(p3 + off.yz); float oL = oC.g + 0.5 * (oC.r + oC.b);
    float3 nC = EasuCF(p3 + off.xz); float nL = nC.g + 0.5 * (nC.r + nC.b);

    float2 dir = float2(0.0, 0.0);
    float len = 0.0;
    EasuSetF(dir, len, (1.0 - pp.x) * (1.0 - pp.y), bL, eL, fL, gL, jL);
    EasuSetF(dir, len, pp.x * (1.0 - pp.y), cL, fL, gL, hL, kL);
    EasuSetF(dir, len, (1.0 - pp.x) * pp.y, fL, iL, jL, kL, nL);
    EasuSetF(dir, len, pp.x * pp.y, gL, jL, kL, lL, oL);

    float2 dir2 = dir * dir;
    float dirR = dir2.x + dir2.y;
    bool zro = dirR < (1.0 / 32768.0);
    dirR = zro ? 1.0 : rsqrt(dirR);
    dir.x = zro ? 1.0 : dir.x;
    dir *= dirR;
    len = len * 0.5;
    len *= len;
    float stretch = dot(dir, dir) / max(abs(dir.x), abs(dir.y));
    float2 len2 = float2(1.0 + (stretch - 1.0) * len, 1.0 - 0.5 * len);
    float lob = 0.5 - 0.29 * len;
    float clp = 1.0 / lob;

    float3 min4 = min(min(fC, gC), min(jC, kC));
    float3 max4 = max(max(fC, gC), max(jC, kC));
    float3 aC = float3(0.0, 0.0, 0.0);
    float aW = 0.0;
    EasuTapF(aC, aW, float2( 0.0, -1.0) - pp, dir, len2, lob, clp, bC);
    EasuTapF(aC, aW, float2( 1.0, -1.0) - pp, dir, len2, lob, clp, cC);
    EasuTapF(aC, aW, float2(-1.0,  1.0) - pp, dir, len2, lob, clp, iC);
    EasuTapF(aC, aW, float2( 0.0,  1.0) - pp, dir, len2, lob, clp, jC);
    EasuTapF(aC, aW, float2( 0.0,  0.0) - pp, dir, len2, lob, clp, fC);
    EasuTapF(aC, aW, float2(-1.0,  0.0) - pp, dir, len2, lob, clp, eC);
    EasuTapF(aC, aW, float2( 1.0,  1.0) - pp, dir, len2, lob, clp, kC);
    EasuTapF(aC, aW, float2( 2.0,  1.0) - pp, dir, len2, lob, clp, lC);
    EasuTapF(aC, aW, float2( 2.0,  0.0) - pp, dir, len2, lob, clp, hC);
    EasuTapF(aC, aW, float2( 1.0,  0.0) - pp, dir, len2, lob, clp, gC);
    EasuTapF(aC, aW, float2( 1.0,  2.0) - pp, dir, len2, lob, clp, oC);
    EasuTapF(aC, aW, float2( 0.0,  2.0) - pp, dir, len2, lob, clp, nC);

    float3 pix = min(max4, max(min4, aC / aW));
    return float4(pix, 1.0);
}
