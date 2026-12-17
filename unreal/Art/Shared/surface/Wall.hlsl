// 建物の壁。世界の位置から模様を作るので、箱の大きさが違っても伸びない。
// Pattern: 0 打ちっぱなし、1 レンガ、2 金属の板、3 ガラスと窓。1階より上だけに窓の明かりがつく。
struct F
{
	static float2 hash(float2 p) { return frac(sin(float2(dot(p, float2(127.1, 311.7)), dot(p, float2(269.5, 183.3)))) * 43758.5453); }
	// x: 目地の内側なら 1、y: 1枚ごとの乱数、z: 高さ
	static float3 cell(float2 uv, float2 size, float shift, float gap)
	{
		float row = floor(uv.y / size.y);
		float2 q = float2(uv.x / size.x + row * shift, uv.y / size.y);
		float2 f = frac(q), m = min(f, 1 - f) * size;
		float inside = smoothstep(gap * 0.5, gap, min(m.x, m.y));
		return float3(inside, hash(floor(q)).x, inside);
	}
};
float3 an = abs(N);
float2 uv = an.x > 0.7 ? P.yz : an.y > 0.7 ? P.xz : P.xy;
float3 tu = an.x > 0.7 ? float3(0, 1, 0) : float3(1, 0, 0);
float3 tv = an.z > 0.7 ? float3(0, 1, 0) : float3(0, 0, 1);
float side = an.z > 0.7 ? 0 : 1;
float4 g = Texture2DSample(Tex, TexSampler, uv * 0.45);
float4 big = Texture2DSample(Tex, TexSampler, uv * 0.09 + 0.2);
float streak = Texture2DSample(Tex, TexSampler, float2(uv.x * 0.7, uv.y * 0.05)).r;
float2 size = Pattern < 0.5 ? float2(2.5, 1.5) : Pattern < 1.5 ? float2(0.24, 0.08) : Pattern < 2.5 ? float2(1.25, 0.625) : float2(1.25, 1.6);
float gap = Pattern < 0.5 ? 0.015 : Pattern < 1.5 ? 0.012 : Pattern < 2.5 ? 0.02 : 0.07;
float shift = Pattern > 0.5 && Pattern < 1.5 ? 0.5 : 0.0;
float3 c = F::cell(uv, size, shift, gap);
float e = 0.006;
float3 cx = F::cell(uv + float2(e, 0), size, shift, gap), cy = F::cell(uv + float2(0, e), size, shift, gap);
float gx = Texture2DSample(Tex, TexSampler, (uv + float2(e, 0)) * 0.45).b, gy = Texture2DSample(Tex, TexSampler, (uv + float2(0, e)) * 0.45).b;
float depth = Pattern < 0.5 ? 0.25 : 0.55;
float2 slope = float2(cx.z - c.z, cy.z - c.z) * depth + float2(gx - g.b, gy - g.b) * 0.28;
float near = saturate(1.2 - length(View) * 0.0004);
Bumped = normalize(N - (tu * slope.x + tv * slope.y) * near);
float3 base = lerp(Color.rgb, Color2.rgb, c.y * 0.55 + big.r * 0.45);
base *= lerp(0.45, 1.1, g.r) * lerp(0.35, 1.0, c.x);
// 雨だれと、地面に近い所の汚れ
base *= lerp(1.0, 0.4, saturate((streak - 0.42) * 3) * side);
base *= lerp(0.45, 1.0, saturate(P.z / 1.3 + big.r * 0.4));
Metal = Pattern > 1.5 && Pattern < 2.5 ? 0.65 : 0.0;
Rough = clamp(lerp(0.75, 0.32, Wet) + (g.r - 0.5) * 0.3 - saturate((streak - 0.45) * 2) * 0.25 * Wet, 0.08, 1);
Light = 0;
if (Pattern > 2.5 && side > 0.5)
{
	float2 id = floor(uv / size);
	float2 r = F::hash(id + floor(P.x * 0.05) * 7);
	float floorUp = smoothstep(2.9, 3.1, P.z);
	float lit = step(0.62, r.x) * floorUp;
	float2 f = frac(uv / size);
	// 室内: 上から照らす光と、家具のような影
	float shade = lerp(0.25, 1.0, f.y) * lerp(0.35, 1.0, smoothstep(0.0, 0.12, abs(f.x - r.y)));
	float blind = lerp(1.0, 0.55 + 0.45 * step(0.5, frac(f.y * 14)), step(0.5, r.y));
	float3 tone = lerp(float3(1.0, 0.55, 0.22), float3(0.35, 0.75, 1.0), step(0.75, r.y));
	Light = tone * lit * c.x * shade * blind * Glow;
	base = lerp(base, float3(0.012, 0.016, 0.024), c.x * floorUp);
	Rough = lerp(Rough, 0.12, c.x * floorUp);
	Bumped = lerp(Bumped, N, c.x * floorUp * 0.9);
}
return base;
