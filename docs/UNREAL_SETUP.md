# Unreal 版の開発環境を入れる

新しい PC で1回だけ行う。管理者の許可、Epic Games のアカウント、このリポジトリを読める GitHub のアカウントが要る。ダウンロードが多いので、半日ほど見ておく。

命令はすべて PowerShell で、リポジトリ直下から打つ。

## 要る物

| 物 | 版 |
|---|---|
| Windows | 10 か 11 (64 bit) |
| Git と Git LFS | Git for Windows (LFS が付いてくる) |
| Visual Studio | 2022 の 17.14 以上、または 2026 |
| MSVC | 14.44.35211 以上の 14.44、または 14.50.35723 以上の 14.50。**14.51 は使えない** |
| Windows SDK | 10.0.22621 以上 (推奨 10.0.26100) |
| Unreal Engine | 5.9 |
| ディスクの空き | C: に 60 GB 以上。内蔵の SSD に入れる |

## 1. Git と Git LFS

1. [Git for Windows](https://git-scm.com/download/win) を入れる
2. LFS を有効にする (PC ごとに1回):

   ```
   git lfs install
   ```

LFS を有効にする前に取り込むと、素材 (`.uasset`、音、画像) が中身のない小さなファイルになり、エディタで開けない。そうなったら、リポジトリの中で `git lfs pull` を打つ。

## 2. Visual Studio

Visual Studio Installer で、Community 2022 (17.14 以上) か 2026 を入れ、次の項目に印を付ける。

- ワークロード: 「C++ によるデスクトップ開発」「C++ によるゲーム開発」「.NET デスクトップ開発」
- 個別のコンポーネント: Windows 11 SDK (10.0.26100)
- 2026 なら、個別のコンポーネントで MSVC 14.50 (x64/x86) も入れる

MSVC 14.51 は誤ったコードを作る不具合があり、Unreal 5.9 では使用禁止になっている (`Engine/Config/Windows/Windows_SDK.json`)。

## 3. Unreal Engine 5.9

Epic Games Launcher → Unreal Engine → ライブラリ → エンジンのバージョンの「+」→ 5.9 を選んで入れる。

- オプションで、Windows 以外の対象 (Android、iOS、Linux など) とデバッグ用のシンボルを外すと小さくなる
- 決まった場所以外に入れたときは、環境変数 `UE_ROOT` にエンジンのフォルダを入れる (例 `C:\Program Files\Epic Games\UE_5.9`)。`dev.ps1` は、ふだんはランチャーの記録から自動で探す

## 4. リポジトリを取り込む

```
git clone https://github.com/shounosuke-tech/rainburn.git
cd rainburn
```

## 5. 確かめる

1. `powershell -File unreal/tools/dev.ps1 doctor` → 「足りない物: 0 件」
2. `powershell -File unreal/tools/dev.ps1 check` → 「check: すべて成功」。初回は C++ のビルドに 10 分ほどかかる。失敗したら `unreal/Saved/dev/` の記録を見る (Claude Code に渡せば読んでくれる)
3. `powershell -File unreal/tools/dev.ps1 start` → 題名画面が出る

ここまでで、遊ぶ、コードを直す、テストする、ができる。 2回目からの起動のしかたは [UNREAL_LAUNCH.md](UNREAL_LAUNCH.md)。

## 6. 音を作る人だけ

効果音と音楽は、Python の計算で作っている (`unreal/tools/sound/`)。エンジンに付いている Python に numpy を足す。エンジンの場所は `doctor` の1行目に出る。

```
$py = "<エンジンの場所>\Engine\Binaries\ThirdParty\Python3\3.13\Win64\python.exe"
& $py -m pip install --target unreal/Saved/dev/python numpy
```

作るとき:

```
$env:PYTHONPATH = "unreal/Saved/dev/python"
& $py unreal/tools/sound/make.py shoot_rifle
powershell -File unreal/tools/dev.ps1 art build Audio/shoot_rifle
```

## 7. Claude Code とつなぐ

[Claude Code](https://claude.com/claude-code) を入れ、リポジトリ直下で開く。作業の決まりは `CLAUDE.md` と `.claude/skills/` にあり、自動で読まれる。

エディタを AI から動かすときは、`powershell -File unreal/tools/dev.ps1 editor` でエディタを開いてから Claude Code を開き直し、`/mcp` で `unreal-mcp` がつながっているか見る。接続先はリポジトリ直下の `.mcp.json`。つながらなければ、エディタの「編集 → プラグイン」で「Unreal MCP」と「All Toolsets」が有効かを見る。

## 8. ほかの PC の人と遊ぶ

相手の PC には開発環境は要らない。

準備 (1回だけ):

1. `powershell -File unreal/tools/dev.ps1 package` (約4分) で、`unreal/Build/Package/Windows` に書き出す
2. このフォルダを zip にして相手に渡す (約 700 MB)
3. 2人が Steam のフレンドになり、2人とも Steam を起動しておく

遊ぶとき:

1. 2人とも `Riot.exe` を起動する。Windows の警告が出たら「詳細情報」→「実行」。署名がないため
2. 1人が「対戦」→「Steam で部屋を立てる」→「招待する」で相手を選ぶ
3. 相手は、ゲームを起動したまま Steam の招待を受ける。待合室に2人並んだら「始める」

- 遊んでいる間、Steam には「Spacewar」と出る。自分の App ID を取るまで、Valve のテスト用の番号 (480) を借りているため
- ゲームを起動せずに招待を受けると、別のゲーム (Spacewar) が始まる
- 「版が違う」と出たら、同じときに書き出した物を2人で使う。数値を1つ変えただけでも別の版になる

## うまくいかないとき

| 起きること | 見る所 |
|---|---|
| `doctor` で NG が出る | その行の物を、上の手順で入れ直す |
| エディタで素材が開けない、灰色の箱ばかり | Git LFS (手順 1)。`git lfs pull` |
| ビルドが MSVC や SDK の版で止まる | 手順 2。14.51 が入っていたら、14.50 か 14.44 を足す |
| 5.9 で大きな不具合に当たる | 5.8 に下げる。`unreal/Riot.uproject` の `EngineAssociation` を変える |
