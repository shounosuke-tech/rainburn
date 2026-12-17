// 雨の粒。細い板を、カメラの周りの箱の中で落とし続ける。1つずつの乱数は置いた場所から作る。
float3 cell = float3(1800, 1800, 900);
float fall = Time * Speed * (0.85 + 0.3 * frac(sin(dot(Origin.xy, float2(12.98, 78.23))) * 43758.5));
float3 drop = Origin - float3(0, 0, fall);
float3 near = drop - Camera;
near -= cell * floor(near / cell + 0.5);
// 目の前の粒は太い棒に見えるので、地面の下へ隠す。
near.z -= dot(near.xy, near.xy) < 22500 ? 100000 : 0;
return Camera + near - Origin;
