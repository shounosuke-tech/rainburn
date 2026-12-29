# 素材の記録

`unreal/Art` にある素材は、それぞれのフォルダの `about.json` に出典、ライセンス、AI生成を書く。一覧は `powershell -File unreal/tools/dev.ps1 art list`。下の表は、それ以外の物。

| ファイル | 内容 | 出典 | ライセンス | AI生成 | 使用箇所 |
|---|---|---|---|---|---|
| `assets/textures/placeholder_wall.png` | 仮の壁 | 自作（AIが書いたスクリプトで描画） | 自社 | あり | 試験用の部屋 |
| `assets/textures/placeholder_floor.png` | 仮の床 | 同上 | 自社 | あり | 試験用の部屋 |
| `assets/textures/city_*.png` | 1人用のステージ (サイバーパンクの裏街) の壁、床、貨物コンテナ、サーバーの棚、大きな画面 | 自作（AIが書いた `tools/generate_city_textures.gd` で描画） | 自社 | あり | ステージ1、対戦のマップ3枚 |
| `assets/sprites/placeholder_*.png` | 発射炎、的、敵の弾、気付きの印、回復の注射器、弾の箱、スキルの印2種 | 自作（AIが書いた `tools/generate_placeholders.gd` で描画） | 自社 | あり | 発射炎、試験用の的、拾う物、スキルの台 |
| `assets/sounds/placeholder_*.wav` | 仮の効果音20種 (敵と自分の側の音は電子音と機械音) | 自作（AIが書いた `tools/generate_placeholders.gd` で合成） | 自社 | あり | 武器、敵、プレイヤー、死亡とクリアの画面、出口 |
| `assets/sprites/guns/*_view.png`、`*_ads.png`、`*_world.png` | 対戦の銃9種 (拳銃、短機関銃、小銃、散弾銃、狙撃銃、軽機関銃、未来の銃3種 (レーザー、跳ね返る弾、回転する刃)) の手元の絵 (腰だめ、撃つ、ポンプ・遊底、弾倉を抜く、入れるの5枚)、のぞき込んだ絵、床に置かれた絵。実在の銃を参考にした架空の銃で、刻印や商標はない | 自作（AIが書いた `tools/generate_guns.gd` と `tools/gun_model.gd` で、箱と円柱の立体を光線で描いて点の絵にした） | 自社 | あり | 対戦と1人用の銃 |
| `assets/sprites/guns/blade_view.png` | 技「抜刀」で持つ刀の手元の絵 (構え、振りかぶり、振り抜く途中、振り抜いた後の4枚)。架空の刀で、実在の刀や作品の物を真似していない | 自作（AIが書いた `tools/generate_blade.gd` と `tools/gun_model.gd` で、箱と円柱の立体を光線で描いて点の絵にした） | 自社 | あり | 対戦のバイパーの ULT |
| `assets/sprites/guns/fists_view.png` | 素手の手元の絵 (構え、殴る、蹴る。指を曲げて握った拳と、蹴り出した靴) | 同上 | 自社 | あり | 対戦の素手 |
| `assets/sprites/guns/casing_*.png` | 飛び出す薬莢 2種 (真鍮、散弾) の回る絵 | 同上 | 自社 | あり | 対戦の銃 |
| `assets/sounds/guns/*.wav` | 銃の効果音25種 (発射音9種、刃の回るうなり (くり返す音)、熱くなりすぎた音、跳ね返りの音、ポンプ、ボルト、弾倉を抜く・入れる (3種ずつ)、遊底やレバーを引く (2種)、1発込める、殴る、蹴る) | 自作（AIが書いた `tools/generate_guns.gd` で合成） | 自社 | あり | 対戦の銃と素手 |
| `assets/sounds/abilities/*.wav` | 対戦のスキルと ULT の効果音9種 (突進、体当たり、斬る、探知、回復、壁、ULT の起動、砲台の発射、壁や砲台が壊れる音) | 自作（AIが書いた `tools/generate_ability_sounds.gd` で合成） | 自社 | あり | 対戦のキャラクターの技。Unreal 版では `unreal/Content/Audio` へ写して使う |
| `assets/music/music_explore.wav`、`music_combat.wav`、`music_title.wav` | 音楽3曲 (探索、戦闘、タイトル。どれも約1分)。チップチューン風に矩形波、三角波、ノイズで合成。和音の進行と旋律はスクリプトの中で決めた | 自作（AIが書いた `tools/generate_music.gd` で合成） | 自社 | あり | タイトル、1人用、対戦 |
| `assets/sprites/logo.png` | 題名のロゴ (LOW-RES RIOT)。文字の形はスクリプトの中で決めた点で描き、外部のフォントは使っていない | 自作（AIが書いた `tools/generate_logo.gd` で描画） | 自社 | あり | タイトル画面 |
| （ファイルなし。`scripts/versus/versus_model.gd` がゲームの中で組み立てる） | 対戦の相手の3Dの体 (サイバーパンクのキャラクター6人: ランナー、ブルーザー、グリッチ、バイパー、メディック、アンドロイド。名前、見た目、説明文、技の名前と説明文は独自にAIが考えた物) と、その動き、技で持つ刀、技で置く壁と砲台。キャラクターを選ぶ画面の紹介の絵 (同じ体をゲームの中で映す)。陰影と輪郭線のシェーダー (`shaders/toon.gdshader`、`shaders/outline.gdshader`) | 自作（AIが書いたスクリプト） | 自社 | あり | 対戦の相手 |
| （ファイルなし。`scripts/enemy/enemy_model.gd` と `scripts/render/toon_figure.gd` がゲームの中で組み立てる） | 1人用の敵の3Dの体 (警備ドローン兵、改造チンピラ。見た目と名前は独自にAIが考えた物) と、その動き | 自作（AIが書いたスクリプト） | 自社 | あり | 1人用の敵 |
| （ファイルなし） | 画面の文字 | Windows に入っている MS ゴシックを仮に使用。ゲームには同梱しない | 販売前に、商用利用できるドットフォントへ差し替える | なし | 死亡とクリアの画面、出口 |
| `addons/godotsteam/` | GodotSteam GDExtension 4.24 (Steamworks SDK 1.65)。Steam の部屋、招待、中継通信 (SteamMultiplayerPeer)。Windows 64bit 用だけを入れた | https://codeberg.org/godotsteam/godotsteam/releases/tag/v4.24-gde | MIT (`addons/godotsteam/license.md`)。配布するゲームに著作権表示と許諾文を含める | なし | 対戦の Steam の部屋 |
| `addons/godotsteam/win64/steam_api64.dll` | Steam の API (Valve の Steamworks SDK の再配布用ファイル。GodotSteam に同梱) | Valve | Steamworks SDK Access Agreement。Steam で配布するゲームに同梱してよい | なし | 同上 |
| `scenes/versus/maps/alley_01.tscn`、`rooftop_01.tscn` | 対戦のマップ2枚 (屋台通り、雨の屋上) の最初の形。建物、屋台、塔屋、雨の粒の配置 | 自作（AIが書いた `tools/build_versus_maps.gd` で組み立てた） | 自社 | あり | 対戦 |
| `unreal/Content/Audio/*.uasset` | 上の `assets/sounds/guns/*.wav` 25種、`assets/sounds/abilities/*.wav` のうち砲台を除く8種 (技の壁は `barrier` の名前)、`placeholder_*.wav` のうち8種 (当たり、弱点、倒した、壁、弾切れ、リロード2種、撃たれた) を Unreal に取り込んだ物。2026-12-29 から、どれも `unreal/Art/Audio` の物に替わり、鳴らない | 自作（Godot 版の素材と同じ）。取り込みは `unreal/tools/make_weapon_assets.py` | 自社 | あり | なし (`unreal/Art/Audio` に無い音を足したときの仮の音として残す) |
| `unreal/Content/Greybox/M_Flat.uasset`、`M_Glow.uasset` | 単色の材質と光る材質 | 自作（AIが書いた `unreal/tools/make_weapon_assets.py` で作成） | 自社 | あり | Unreal 版の仮の銃、体、火花、光の筋 |
| `unreal/Art/Audio/*`、`unreal/Art/Music/*` (出来上がりは `unreal/Content/Art` の同じ名前) | Unreal 版の銃声と手応えの音19種、弾倉・遊底・ポンプ・ボルト・装填の音11種、技の音8種 (防壁、壊れる、駆け出し、回復、探知、突進、斬る、ULT)、熱くなりすぎた音、刃のうなり (くり返す音)、リロードの始めと終わり、音楽3曲 (題名、待合室と結果、試合) | 自作（AIが書いた `unreal/tools/sound/make.py`、`music.py` の計算で作曲、合成。録音や既存の音源は使っていない） | 自社 | あり | 対戦、題名画面 |
| （ファイルなし。`unreal/Source/Riot/Private/RiotGunModel.cpp` がゲームの中で組み立てる） | Unreal 版の仮の銃9種と素手 (箱と円柱。手元、他の人の手、床で共通) | 自作（AIが書いたコード） | 自社 | あり | Unreal 版。小銃と素手は `unreal/Art` の物に替わった |
| `unreal/Content/Art/Shared/*.uasset` (元は `unreal/Art/Shared/surface`) | 共通の材質 (表面、壁、濡れた路面、雨) と、汚れと傷の絵 | 自作（AIが書いた `.hlsl` と `make.py` で作成。絵も計算で描いた） | 自社 | あり | Unreal 版の全部の素材 |
| `unreal/Content/Characters/Mannequins/` | 標準の人形の骨組み、重みの見本の体 (`SKM_Manny_Simple`。画面には出ない)、ライフルを持った歩き・走り・構え・落下の動き | Epic Games。Unreal Engine 5.9 の `Templates/TemplateResources/High/Characters` から写した | [Unreal Engine EULA](https://www.unrealengine.com/eula/unreal) の「Examples」(Samples と Templates のフォルダの物) に当たると読んだ。2026-12-17 に検索の要約で確かめただけなので、販売前に人が原文を読む | なし | Unreal 版の全員の体の動き |
| `unreal/Content/Data/fonts/MPLUS1p-Bold.ttf`、`MPLUS1p-Medium.ttf` | Unreal 版の画面の文字 (M PLUS 1p) | https://github.com/google/fonts/tree/main/ofl/mplus1p | SIL Open Font License 1.1 (`OFL.txt` を一緒に配る。書体だけを売るのは不可) | なし | 題名画面、メニュー、戦闘中の表示 |
| （エンジンに付属。書き出したゲームに `steam_api64.dll` が入る） | Steam の API。部屋、招待、中継の通信 | Valve の Steamworks SDK (Unreal Engine 5.9 に付属) | Steamworks SDK Access Agreement。Steam で配布するゲームに同梱してよい | なし | Unreal 版の Steam の部屋 |
