// 濡れた路面。低い所に水がたまり、雨の波紋が広がる。
struct F
{
	static float2 hash(float2 p) { return frac(sin(float2(dot(p, float2(127.1, 311.7)), dot(p, float2(269.5, 183.3)))) * 43758.5453); }
	static float2 ring(float2 uv, float t)
	{
		float2 id = floor(uv), f = frac(uv) - 0.5, r = hash(id);
		float age = frac(t + r.x);
		float2 d = f - (r - 0.5) * 0.5;
		float l = length(d) + 1e-4;
		float w = sin((l - age * 0.45) * 60) * smoothstep(0.09, 0.0, abs(l - age * 0.45)) * (1 - age);
		return d / l * w;
	}
};
float2 uv = P.xy;
float4 fine = Texture2DSample(Tex, TexSampler, uv * 0.9);
float4 big = Texture2DSample(Tex, TexSampler, uv * 0.055 + 0.13);
float4 mid = Texture2DSample(Tex, TexSampler, uv * 0.21);
// 舗装の板の目地
float2 plate = uv / float2(2.0, 1.0);
plate.x += floor(plate.y) * 0.5;
float2 pf = min(frac(plate), 1 - frac(plate)) * float2(2.0, 1.0);
float joint = smoothstep(0.008, 0.02, min(pf.x, pf.y));
float height = big.r * 0.7 + mid.r * 0.3 + (joint - 1) * 0.05;
float water = saturate((Puddles - height) * 14) * step(0.7, N.z);
float damp = saturate((Puddles + 0.14 - height) * 5);
float e = 0.004;
float gx = Texture2DSample(Tex, TexSampler, (uv + float2(e, 0)) * 0.9).b, gy = Texture2DSample(Tex, TexSampler, (uv + float2(0, e)) * 0.9).b;
float2 rough2 = float2(gx - fine.b, gy - fine.b) * 1.6;
float2 ripple = (F::ring(uv * 3.1, Time * 0.9) + F::ring(uv * 4.3 + 7.7, Time * 1.1)) * 0.06;
float2 slope = lerp(rough2, ripple, water);
Bumped = normalize(float3(N.xy - slope, N.z));
float3 base = lerp(Color.rgb, Color2.rgb, mid.r) * lerp(0.55, 1.15, fine.r) * lerp(0.4, 1.0, joint);
base *= lerp(1.0, 0.5, damp);
base = lerp(base, base * 0.35, water);
Metal = 0;
Rough = lerp(lerp(0.62, 0.3, damp) + (fine.r - 0.5) * 0.2, 0.03, water);
Light = 0;
return base;
