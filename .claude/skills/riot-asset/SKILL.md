---
name: riot-asset
description: Unreal 版の素材 (銃、キャラクターの体、技の道具、小物、音) を1つずつ独立に作る、直す、検査する、撮る手順と、分担の決まり。「銃を作って」「モデルを作り込んで」「小物を足して」「音を差し替えて」「Blender のファイルを入れて」「素材の担当を分けたい」「Riot.Art のテストが失敗」で使う。見た目の方向と配色は riot-visual、強さの数値は riot-combat。
---

# 素材を1つ作る

1つの素材は1つのフォルダで完結する。ゲームは名前で探すだけで、素材はゲームも他の素材も知らない。まだない素材は仮の箱や仮の音で動くので、誰かの素材を待たずに作れる。

```
unreal/Art/contracts.json             種類ごとの決まり (部品、印、三角形の上限)
unreal/Art/<種類>/<名前>/             元。人と AI が直すのはここだけ
    asset.json   材質と印の位置
    about.json   担当、状態、出典、ライセンス、AI 生成か
    build.py     コードで作る形   または   <部品名>.glb / .fbx、音は .wav を1つ
unreal/Content/Art/<種類>/<名前>/     出来上がり。art build が作る。手で直さない
```

## 1周 (1分半ほど)

`powershell -File unreal/tools/dev.ps1 art …` を、リポジトリ直下から実行する。

1. `new Guns/smg` でひな形を作る。名前は小文字で、銃は `weapons.json`、音は JSON の `*_sound` と同じにする
2. スキル riot-visual を読み、元を書く。形の書き方は [references/build-py.md](references/build-py.md)、種類ごとの要点は [references/kinds.md](references/kinds.md)、Blender など外の道具は [references/external.md](references/external.md)
3. `build Guns/smg`
4. `shot Guns/smg` の後、`unreal/Saved/dev/art/Guns-smg.png` を Read で見る。横、前、後ろ、銃はのぞき込んだ絵 (ほかは上、キャラクターは4つの姿勢) の4枚が1枚になっている。音は撮れないので、人に聞いてもらう
5. 直す所を言葉で3つまで挙げ、2 へ戻る。1回に全部を変えると、どれが効いたか分からない
6. `check Guns/smg`。落ちたら文の通りに直す。決まりの数値を上げて通さない
7. 銃は `dev.ps1 range` で、手に持った絵、のぞき込み、リロードを見る (N キーで替える)

形のよしあしは人が決める。報告には画像の場所、三角形の数、見てほしい所を書く。

## 分担の決まり

- 1つのフォルダを同時に直すのは1人 (AI も1人と数える)。始める前に `about.json` の `owner` に名前を書く。違うフォルダどうしは、同時に進めてぶつからない
- `status` は `draft` → `review` (人に見てもらう) → `done` (人が決めた)。`done` にするのは人。AI は `review` まで
- 一覧は `art list`
- 他の素材の材質や形を使わない。2つ以上で使う物だけを `/Game/Art/Shared` に置く。Shared と `contracts.json` の変更は全員に響くので、素材の作業と分けて出し、その後に全部の素材を `check` する
- 元と出来上がりを一緒にコミットする。出来上がり (uasset) がぶつかったら、どちらも選ばず、元を合わせてから `art build` し直す
- 素材の作業で C++ を変えない。ゲーム側に足りない物 (新しい部品、動き) があれば、別の作業に分ける

## 検査が止める物 (`Riot.Art.<種類>.<名前>`。`dev.ps1 check` にも入る)

足りない部品と印、決まりにない名前、三角形、材質、大きさ、長さの超過、他の素材への依存、出典とライセンスの書き忘れ、元を変えた後の `art build` のし忘れ。

## 新しい種類を足すとき

`contracts.json` に1つ足し、ゲーム側で `RiotArt::Find` を呼び、なければ仮の物を使うように書く。エフェクトと画面の部品は、作り方を決めてから足す。決まる前に数を作らない。

## つまずき

| 起きること | 理由 |
|---|---|
| 金属が真っ黒に見える | 色が暗すぎる。金属は映り込みで見えるので、暗い色なら `metallic` を下げるか `roughness` を 0.4〜0.6 にする |
| `cut` の後に穴の中の色が違う | くり抜く側の形の材質が、穴の内側に付く |
| 画面なしの Python で撮ると形が写らない | 撮影はゲームとして起動する `ARiotArtStage` で行う。Python の SceneCapture に戻さない |
| `build` が材質の名前で止まる | ファイルの中の材質の名前と、`asset.json` の `materials` が違う |
| `lathe` の形に材質の名前が効かない | `tools/art.py` の `lathe` は、渡した材質を使わず、いつも1つ目の材質になる。`Art/Guns/rocket/build.py` の `turned()` のように作った後で塗り直す |
