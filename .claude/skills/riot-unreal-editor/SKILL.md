---
name: riot-unreal-editor
description: Unreal エディタを AI から操作する方法 (公式の Unreal MCP、Python)、uasset の扱い、ビルドやエディタのつまずき。エディタで配置、材質、マップ、画面の確認、素材の取り込みをするとき、MCP がつながらないとき、Build.bat や UnrealEditor-Cmd が失敗するときに使う。
---

# エディタの操作

## 文字で書ける物を優先する

uasset と umap は中身を読めず、差分も取れず、同時に直すと合わせられない。次の順で選ぶ。

1. C++、JSON、ini で書く (メニューは Slate、戦闘中の表示は Canvas。どちらも C++ で組み、UMG は使わない。ロジックをブループリントに書かない)
2. 作り直せる物は、組み立てるスクリプトを残す (Python を `unreal/tools/` に置き、`dev.ps1 python <ファイル>` で実行する。何度実行しても同じ結果にする。例: `make_greybox_material.py`)
3. 手で整えるしかない物 (材質のつながり、光の配置、動き) だけを uasset に直接作る

C++ のクラスに値や参照を渡すだけの、中身のないブループリントはよい。

## Unreal MCP (公式、実験的)

確認日 2026-12-16、Unreal 5.9 の資料: https://dev.epicgames.com/documentation/en-us/unreal-engine/unreal-mcp-in-unreal-editor

- 接続先はリポジトリ直下の `.mcp.json` に書いてある。5.9 では `ModelContextProtocol` と `AllToolsets` のプラグインは既定で有効 (それぞれの uplugin の `EnabledByDefault`)
- 接続先は `http://127.0.0.1:8000/mcp`。エディタを開いている間だけつながる (`dev.ps1 editor`)
- 道具は一覧から探して使う: `list_toolsets` → `describe_toolsets` → `describe_tools` → `call_tool`。道具の名前を覚えで書かない
- 呼び出しはゲームのスレッドで1つずつ動く。長い処理は約 120 秒で切れるので分ける
- 認証がない。この PC の外へ開かない
- 道具を足すなら Python (`unreal.ToolsetDefinition`) が速い。C++ で足すとエディタの再起動が要る。足した後は `ModelContextProtocol.RefreshTools`
- 実験的な機能で、仕様が変わり得る。`build`、`test`、`core` は MCP に頼らない。つながらなくてもコードの作業は続ける

## 作業の順番

1. C++ を変えるときは、エディタを閉じてから `dev.ps1 build`。開いたままだと DLL がつかまれて失敗する。閉じる前に、人の保存していない作業がないか聞く
2. ヘッダーや UPROPERTY、UFUNCTION を変えたら、Live Coding で済ませず、閉じてビルドする
3. エディタで変えたら保存し、`git status` で意図した uasset だけが変わったか見る
4. 記録 (Output Log) の警告とエラーを見てから、終わったと言う

## つまずき

| 起きること | 見る所 |
|---|---|
| `test` が「報告がない」 | `unreal/Saved/dev/test.log` の Fatal error。`LogRiotData` なら JSON の誤りなので、先に `core` |
| テストが 0 件 | 名前の絞り込み、`EAutomationTestFlags`、モジュールが読み込まれたか |
| 起動時にモジュールの作り直しを聞かれて止まる | 先に `build`。`-unattended` を外さない |
| RiotCore だけ Unreal のビルドで失敗 | Unreal のマクロ (`check`、`PI`、`TEXT` など) と名前がぶつかっていないか。単体テストでは見つからない |
| 書き出したゲームだけ数値を読めない | `DefaultGame.ini` の `DirectoriesToAlwaysStageAsUFS` |
| 日本語が化ける | `.ps1` は BOM 付き UTF-8。C++ と JSON は BOM なし UTF-8 |
| コンパイラの版で止まる | 使ってよい版と禁止の版は `<エンジン>/Engine/Config/Windows/Windows_SDK.json`。5.9 では MSVC 14.51 が禁止 |
| エンジンが見つからない | 新しいランチャーの記録は `%LOCALAPPDATA%\com.epicgames.eglv2\installations.jsonl`。レジストリには書かれない。`dev.ps1` は両方を見る |
| RiotCore の `RIOTCORE_API` で `DLLEXPORT` が未定義 | `CoreApi.h` が `HAL/Platform.h` を読んでいるか |
| コンパイルの文が日本語で化ける | 直せていない。エラー番号 (C2065 など) と行で読む。VS に英語の言語パックを足せば英語になる |
| テスト用に作った世界で体が動かない | ゲームモードがない世界は `BeginPlay()` だけでは始まらない。`GetWorldSettings()->NotifyBeginPlay()` を呼び、1回ごとに `GFrameCounter` を進める |
| 通信のテスト (CQTest) が落ちる | `Then…` の中身は後で実行される。関数内の変数を参照で渡さず、クラスのメンバーに置く |
| 実行した `test` の記録にある `Condition failed`、`FError …` | エンジン自身の確認の出力。関係ない |
| Canvas の文字が出ない (エラーもなし) | `FCanvasTextItem` は `UFont` のない文字の設定を黙って捨てる。`FCoreStyle::GetDefaultFontStyle` ではなく、`UFont` から `FSlateFontInfo` を作る |
| 手元の銃の手前が切れる | `FirstPersonScale` で縮めた分、目に近づく。`DefaultEngine.ini` の `NearClipPlane` を 1 cm にしてある |
| `.ps1` で `"$map?Option"` の中身が消える | `?` まで変数名と読まれる。`${map}` と書く |
| 道具や SDK の不足 | `dev.ps1 doctor` と `docs/UNREAL_SETUP.md` |

エンジンの API は版で変わる。覚えで書かず、エンジンのヘッダー (`<エンジン>/Engine/Source`) を検索して今の形を確かめる。新しくつまずいて解決したら、この表に足す。

## 書き出し (`dev.ps1 package`)

- フォルダ名に機種の名前 (android、ios、mac、linux など) があると止まる。`DefaultGame.ini` の `[Staging]` の `AllowedDirectories` に足す
- 通信のテストの部品 (CQTest、PIENetwork) はエディタ用のビルドにしかない。テストのファイル全体を `#if WITH_EDITOR` で囲む
- エンジンの訳 (キーの名前など) は入らない。画面の文章は自分の表から出す
- Steam から起動しない間は、`steam_appid.txt` が実行ファイルの横に要る。`package` が置く
- 名前で読む素材は、`DirectoriesToAlwaysCook` に足さないと入らない
- メニューを自動で操作するときは、窓へ Tab、矢印、Enter、Esc の知らせを送る。マウスの知らせは、本物のカーソルの位置と食い違って効かない
