# 素材の記録

`unreal/Art` にある素材は、それぞれのフォルダの `about.json` に出典、ライセンス、AI生成を書く。一覧は `powershell -File unreal/tools/dev.ps1 art list`。下の表は、それ以外の物。Godot 版 (2026-12-29 に消した) だけで使っていた素材の記録は、git の履歴の同じファイルにある。

| ファイル | 内容 | 出典 | ライセンス | AI生成 | 使用箇所 |
|---|---|---|---|---|---|
| `unreal/Content/Audio/*.uasset` | Godot 版の効果音 42種 (銃、技、当たりの知らせなど) を取り込んだ仮の音。2026-12-29 から、どれも `unreal/Art/Audio` の物に替わり、鳴らない | 自作（AIが書いた Godot 版のスクリプトで合成。元の wav は Godot 版と一緒に消した） | 自社 | あり | なし (`unreal/Art/Audio` に無い音を足したときの仮の音として残す) |
| `unreal/Content/Data/characters.json`、`abilities.json`、`text/ui_*.csv` | キャラクター10人 (ランナー、ブルーザー、グリッチ、バイパー、メディック、アンドロイドと、2026-12-30 に足したバラスト、シェイド、クライオ、ディーラー)、技20個、クラス5種の名前、設定、説明文、画面の文章 (日本語、英語)。他の作品のキャラクターを真似していない | 自作（AIが考えた物。最初の6人は Godot 版から引き継いだ） | 自社 | あり | 対戦、メニュー |
| `unreal/Content/Data/maps/*.json` | 対戦のマップ10枚 (屋台通り、雨の屋上、試験場、データセンター、地下鉄の駅、港のコンテナ置き場、高架下の市場、化学工場、地下の遺跡、軍用車庫) の形、復活地点、銃の置き場所。`dressing/*.json` は同じマップの見た目 (材質の色、小物の置き場所、光) | 自作（最初の3枚は AIが書いた Godot 版のスクリプトで組み立て、書き出した。2026-12-29 に足した4枚は AI が書いたスクリプトで組み立てた。2026-12-30 に足した3枚は `unreal/tools/maps/*.py` の間取りから組み立てる。間取りは独自の物で、他のゲームのマップを写していない） | 自社 | あり | 対戦 |
| `unreal/Content/Greybox/M_Flat.uasset`、`M_Glow.uasset`、`M_Beam.uasset` | 単色の材質と光る材質 | 自作（AIが書いた `unreal/tools/make_weapon_assets.py` で作成。`M_Beam` は太い光の筋の材質） | 自社 | あり | Unreal 版の仮の銃、体、火花、光の筋 |
| `unreal/Art/Audio/*`、`unreal/Art/Music/*` (出来上がりは `unreal/Content/Art` の同じ名前) | Unreal 版の銃声と手応えの音19種、弾倉・遊底・ポンプ・ボルト・装填の音11種、技の音8種 (防壁、壊れる、駆け出し、回復、探知、突進、斬る、ULT)、熱くなりすぎた音、刃のうなり (くり返す音)、リロードの始めと終わり、ロケットと投げ物の音9種 (発射、装填、爆発、煙、炎2種、電磁、投げる、跳ねる)、2026-12-30 に足した銃声7種、レールガンのうなり、オーメンの玉のはじける音、足音12種 (石、金属、濡れた路面、土を3つずつ)、着地、滑り込み、技の音4種 (衝撃波、光学迷彩、凍る、補給)、音楽3曲 (題名、待合室と結果、試合) | 自作（AIが書いた `unreal/tools/sound/make.py`、`music.py` の計算で作曲、合成。録音や既存の音源は使っていない） | 自社 | あり | 対戦、題名画面 |
| （ファイルなし。`unreal/Source/Riot/Private/RiotGunModel.cpp` がゲームの中で組み立てる） | Unreal 版の仮の銃と素手 (箱と円柱。手元、他の人の手、床で共通) | 自作（AIが書いたコード） | 自社 | あり | Unreal 版。小銃と素手は `unreal/Art` の物に替わった |
| `unreal/Content/Art/Shared/*.uasset` (元は `unreal/Art/Shared/surface`) | 共通の材質 (表面、壁、濡れた路面、雨) と、汚れと傷の絵 | 自作（AIが書いた `.hlsl` と `make.py` で作成。絵も計算で描いた） | 自社 | あり | Unreal 版の全部の素材 |
| `unreal/Content/Characters/Mannequins/` | 標準の人形の骨組み、重みの見本の体 (`SKM_Manny_Simple`。画面には出ない)、ライフルを持った歩き・走り・構え・落下の動き | Epic Games。Unreal Engine 5.9 の `Templates/TemplateResources/High/Characters` から写した | [Unreal Engine EULA](https://www.unrealengine.com/eula/unreal) の「Examples」(Samples と Templates のフォルダの物) に当たると読んだ。2026-12-17 に検索の要約で確かめただけなので、販売前に人が原文を読む | なし | Unreal 版の全員の体の動き |
| `unreal/Content/Data/fonts/MPLUS1p-Bold.ttf`、`MPLUS1p-Medium.ttf` | Unreal 版の画面の文字 (M PLUS 1p) | https://github.com/google/fonts/tree/main/ofl/mplus1p | SIL Open Font License 1.1 (`OFL.txt` を一緒に配る。書体だけを売るのは不可) | なし | 題名画面、メニュー、戦闘中の表示 |
| （エンジンに付属。書き出したゲームに `steam_api64.dll` が入る） | Steam の API。部屋、招待、中継の通信 | Valve の Steamworks SDK (Unreal Engine 5.9 に付属) | Steamworks SDK Access Agreement。Steam で配布するゲームに同梱してよい | なし | Unreal 版の Steam の部屋 |
