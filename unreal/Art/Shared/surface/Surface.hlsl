// 小物、銃、キャラクターの共通の材質。頂点の色: R は角の擦れ (1 が擦れなし)、G は奥まった所の暗さ (1 が明るい)。
float4 d = Texture2DSample(Tex, TexSampler, UV * Tiling);
float4 big = Texture2DSample(Tex, TexSampler, UV * Tiling * 0.23 + 0.37);
float dirt = saturate((big.r * 0.65 + d.r * 0.45 + (1 - VColor.g) * 0.8 - 0.62) * 3.0) * Grime;
float edge = saturate((1 - VColor.r) * 1.6 + d.g * 0.5 - 0.35 - big.b * 0.75);
float worn = saturate(edge * 2.0 + d.g * 0.35 * Wear) * Wear;
float3 base = Color.rgb * lerp(0.82, 1.12, d.b);
base = lerp(base, Color.rgb * 0.22 + float3(0.006, 0.005, 0.004), dirt);
base = lerp(base, WearColor.rgb, worn);
base *= lerp(0.35, 1.0, VColor.g);
Metal = lerp(Metallic, WearMetal, worn) * (1 - dirt * 0.7);
// 全体をマットに寄せる (2026-12-17 に決定)。Roughness の 0〜1 を 0.3〜1 に読み替えるので、つるつるにはならない。
Rough = lerp(0.3, 1.0, saturate(Roughness + (d.r - 0.5) * 0.2 + dirt * 0.3 - worn * 0.06));
// 縁の光。暗い所でも形が背景から浮く。
float facing = saturate(dot(normalize(N), normalize(View)));
Light = Color.rgb * Glow + RimColor.rgb * pow(1 - facing, 3.5) * Rim * lerp(0.4, 1.0, saturate(N.z + 0.5));
// 技の効果: 輪郭ほど強く光る。
Light += Aura.rgb * (0.12 + 2.2 * pow(1 - facing, 1.8));
// 撃たれた瞬間の赤 (GDD の危険の赤)
Light = lerp(Light, float3(0.80, 0.056, 0.05), Hit);
base *= 1 - Hit;
float e = 1.0 / 1024.0 * 1.5;
float hx = Texture2DSample(Tex, TexSampler, UV * Tiling + float2(e, 0)).b - d.b;
float hy = Texture2DSample(Tex, TexSampler, UV * Tiling + float2(0, e)).b - d.b;
Bumped = normalize(float3(-hx * Bump, -hy * Bump, 1));
return base;
