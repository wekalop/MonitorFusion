Texture2D<float4> tex0 : register(t0);
SamplerState sam0 : register(s0);

struct PS_IN {
    float4 pos : SV_POSITION;
    float2 tex : TEXCOORD0;
    float4 col : COLOR0;
};

float4 main(PS_IN input) : SV_TARGET {
    float4 color = tex0.Sample(sam0, input.tex);
    clip(color.a - 0.01f);
    return color;
}
