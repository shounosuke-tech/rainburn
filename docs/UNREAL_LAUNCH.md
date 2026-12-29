# Unreal 版の起動のしかた

自分の PC で遊ぶ手順と、ほかの PC の人に遊んでもらう手順。開発環境をまだ入れていなければ、先に [UNREAL_SETUP.md](UNREAL_SETUP.md) を済ませる。

命令はすべて PowerShell で、リポジトリ直下 (`rainburn` のフォルダ) から打つ。

## いちばん早い手順

```
git pull
powershell -File unreal/tools/dev.ps1 build
powershell -File unreal/tools/dev.ps1 start
```

1. `git pull`: 最新を取る
2. `build`: C++ をビルドする。ふだんは数十秒、初回は 10 分ほどかかる。「Result: Succeeded」と出れば成功
3. `start`: 題名画面が窓で開く。「対戦」→「ボットと遊ぶ」で試合が始まる

`build` を省くと、古いプログラムのまま起動するか、起動できない。`git pull` で誰かの変更を取り込んだら、毎回 `build` する。

## 遊び方を選ぶ

| したいこと | 命令 | 補足 |
|---|---|---|
| 買った人と同じ始め方で遊ぶ | `start` | 題名画面、設定、キャラクター選び、待合室、Steam の部屋がそろっている |
| ボットとすぐ試合をする | `play` | 題名画面を飛ばす。マップは `play alley` (屋台通り)、`play rooftop` (雨の屋上)、`play arena` (試験場)、`play datacenter` (データセンター)、`play subway` (地下鉄の駅)、`play docks` (港のコンテナ置き場)、`play market` (高架下の市場)、`play chemical` (化学工場)、`play ruins` (地下の遺跡)、`play depot` (軍用車庫) |
| 銃と技を試す | `range` | 歩く的が並ぶ射撃場。N キーで銃、M キーでキャラクターを替え、K キーで技をすぐ使える |
| 1台の PC で2人の通信を試す | `host` を打ち、続けて別の窓で `join` | 待合室なしで部屋が立ち、2つ目の窓が入る。窓を切り替えて操作する |

ボットの数とキャラクターは、起動の前に環境変数で変えられる (`play`、`range`、`host`、`join`)。

```
$env:RIOT_BOTS = "3"            # ボットを3体にする
$env:RIOT_CHARACTER = "medic"   # 自分のキャラクター (runner、bruiser、glitch、viper、medic、android)
powershell -File unreal/tools/dev.ps1 play rooftop
```

元に戻すときは `Remove-Item Env:RIOT_BOTS` のように消すか、PowerShell を開き直す。

## 終わり方

- `start`: 題名画面の「終了」。試合中は Esc →「タイトルへ戻る」で題名画面へ
- `play`、`range`、`host`、`join`: Alt+F4 で窓を閉じる
- 試合が終わると結果が出る。「もう一度」で次の試合、「タイトルへ」で題名画面

## 操作 (初期設定)

| 操作 | キー |
|---|---|
| 移動 | W A S D |
| 視点 | マウス |
| 走る | 左 Shift |
| ジャンプ | Space |
| しゃがむ (走りながらでスライディング) | 左 Ctrl |
| 撃つ / のぞき込む | 左クリック / 右クリック |
| リロード | R |
| 落ちている銃と入れ替える | F |
| 1つ目の銃 / 2つ目の銃 / しまう (素手) | 1 / 2 / 3 |
| スキル / ULT | Q / Z |
| 一時停止 | Esc |

壁ジャンプ、壁登り、よじ登り、タップストレイフの操作は [GDD.md](GDD.md) の4章。キーは「設定」で変えられる。

## ほかの PC の人に遊んでもらう

相手の PC には開発環境は要らない。手順は [UNREAL_SETUP.md](UNREAL_SETUP.md) の「8. ほかの PC の人と遊ぶ」。要点だけ書く。

1. `powershell -File unreal/tools/dev.ps1 package` (約4分) で、`unreal/Build/Package/Windows` に書き出す
2. そのフォルダを zip にして渡す (約 700 MB)
3. 相手は zip を展開し、`Riot.exe` を起動する。Windows の警告が出たら「詳細情報」→「実行」
4. 一緒に遊ぶときは、2人とも Steam を起動しておく。1人が「対戦」→「Steam で部屋を立てる」→「招待する」で招き、相手はゲームを起動したまま招待を受ける

数値を1つでも変えると版が変わり、前に書き出した物とは一緒に遊べない。変えたら書き出し直して、全員に配り直す。

## うまくいかないとき

| 起きること | すること |
|---|---|
| 「Unreal Engine 5.9 が見つからない」 | [UNREAL_SETUP.md](UNREAL_SETUP.md) の 3。別の場所に入れたなら環境変数 `UE_ROOT` |
| 起動すると「モジュールを作り直すか」と聞かれる、すぐ落ちる | `build` を忘れている。`build` してから起動し直す |
| `build` が失敗する | `unreal/Saved/dev/build.log` で `error` を探す。Claude Code に渡すと読んでくれる |
| マップが灰色の箱ばかり、素材が開けない | Git LFS が入っていない。`git lfs install` の後に `git lfs pull` |
| 窓は開いたが様子がおかしい | 記録は `unreal/Saved/Logs/<命令>.log` (例 `play.log`) |
| 「Steam で部屋を立てる」が押せない | Steam を起動してから、ゲームを起動し直す |
| 「版が違う」と出る | 同じときに書き出した物を全員で使う |
