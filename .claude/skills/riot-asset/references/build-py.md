# build.py の書き方

見本は `unreal/Art/Guns/rifle/build.py`。`build(a)` が `{"Body": [形, …], "Magazine": […]}` を返す。単位は cm、X 前、Y 右、Z 上。

| 書き方 | 形 |
|---|---|
| `a.box((x, y, z), (長さ, 幅, 高さ), "Metal", bevel=0.3)` | 箱。位置は中心 |
| `a.tube((x, y, z), 長さ, 半径, "Metal", inner=0.5, axis="x")` | 筒。`inner` は穴の半径、`axis` は向き |
| `a.profile([(x, z), …], 幅, "Wood", y=0, bevel=0.6)` | 横から見た形を左右へ押し出す。銃は主にこれで作る |
| `形.cut(別の形)` | くり抜く |
| `形.moved((x, y, z), yaw=0, pitch=0, roll=0)` | 動かした写し。くり返しに使う |
| `a.ball((x, y, z), 半径か (rx, ry, rz), "Cloth")` | 球、つぶした球 |
| `a.pipe([(x, y, z), …], 太さ, "Steel")` | 点をつなぐ管。電線、配管、ネオン管 |
| `a.limb(始点, 終点, 太さ, 終わりの太さ, "Cloth")` | 両端の丸い棒。手足、指 |
| `a.ring(中心, 軸の向き, 半径, 太さ, "Steel")` | 輪。帯、ベルト |
| `a.lathe([(半径, 位置), …], "Steel", at=…, axis="z")` | 回した形。丼、瓶、傘 |
| `a.blend([形, …], "Cloth", cell=0.8, smooth=8, triangles=5000, folds=0.7)` | 重なった形を1つに溶かす。体と布に使う。`folds` はしわの深さ |
| `形.mirrored()` | 左右 (x) を裏返した写し |

- 材質の名前は `asset.json` の `materials` にある物だけ。項目は `color` (#RRGGBB)、`metallic`、`roughness`、`glow` (光の強さ)、`wear` (角の擦れ) `wear_color` `wear_metal`、`grime` (汚れ)、`bump` (表面の細かい凹凸)、`tiling` (模様の細かさ)、`rim` (縁の光。キャラクターだけに使う) `rim_color`
- 共通の材質の計算は `unreal/Art/Shared/surface/*.hlsl`。変えたら `art build Shared/surface` と、全部の素材を `check`
- 作る順: 横から見た大きな形 → 面取り → くぼみと穴 → 小さな部品。大きな形が決まる前に細かい物を足さない
- 大きな形には必ず `bevel` を付ける (0.3〜0.7)。角に光の線が入り、作り込んで見える
- `bevel` は、形のいちばん細い所の半分より小さくする。超えると形が壊れる
- 形は少し食い込ませる。面をぴったり重ねると、ちらつく
- 同じ物を並べるときは `for` を使う
