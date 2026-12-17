# Unreal の開発環境を入れる

人が1回だけ行う。管理者の許可と Epic のアカウントが要るため。終わったら `powershell -File unreal/tools/dev.ps1 doctor` で、足りない物が 0 件になることを確かめる。

2026-12-16 のこの PC の状態:

| 物 | 要る版 | 今 |
|---|---|---|
| Unreal Engine | 5.9 | あり (`C:\Users\81702\Epic Games\UE_5.9`) |
| Visual Studio | 2022 の 17.14 以上、または 2026 | 2022 の 17.0 (C++ なし) と、2019 Build Tools |
| MSVC | 14.44.35211 以上の 14.44、または 14.50.35723 以上の 14.50 | 14.29 |
| Windows SDK | 10.0.22621 以上 (推奨 10.0.26100) | 10.0.19041 |
| C: の空き | 60 GB 以上 (目安) | 147 GB |

## 1. Visual Studio

今ある Visual Studio Community 2022 を、Visual Studio Installer の「更新」で 17.14 にし、「変更」で次を足す。Epic がエンジンのビルドに使っている版。

- 「C++ によるデスクトップ開発」
- 「C++ によるゲーム開発」
- 「.NET デスクトップ開発」
- 個別のコンポーネント: Windows 11 SDK (10.0.26100)

Visual Studio 2026 を使うなら、個別のコンポーネントで MSVC 14.50 (x64/x86) も入れる。新しい 14.51 は、誤ったコードを作る不具合があり、Unreal 5.9 では使用禁止になっている (`Engine/Config/Windows/Windows_SDK.json`)。

古い 2019 Build Tools は、他で使っていなければ後で消してよい。

## 2. Unreal Engine 5.9 (済み)

Epic Games Launcher → Unreal Engine → ライブラリ → エンジンのバージョンの「+」→ 5.9。オプションでは、Windows 以外の対象 (Android、iOS、Linux など) とデバッグ用のシンボルを外すと小さくなる。C: (内蔵の SSD) に入れる。D: は外付けで空きも 44 GB しかない。

5.9 は 2026-12-10 に出たばかりの版。大きな不具合に当たったら 5.8 に下げる (`unreal/Riot.uproject` の `EngineAssociation` を変える)。公式の AI 連携 (Unreal MCP) はどちらにもある。

## 3. 初めての確認

1. `powershell -File unreal/tools/dev.ps1 doctor` → 足りない物 0 件
2. `powershell -File unreal/tools/dev.ps1 check` → すべて成功 (2026-12-16 に確認)。失敗したら記録ごと Claude に渡す
3. `powershell -File unreal/tools/dev.ps1 editor` → エディタが開く

## 4. Claude Code とつなぐ

接続先はリポジトリ直下の `.mcp.json` に書いてある。エディタを開いた状態で Claude Code を開き直し、`/mcp` で `unreal-mcp` がつながっているか見る。つながらなければ、エディタの「編集 → プラグイン」で「Unreal MCP」と「All Toolsets」が有効かを見る。

## 5. ほかの PC の人と遊ぶ

準備 (1回だけ):

1. `powershell -File unreal/tools/dev.ps1 package` (約4分) で、`unreal/Build/Package/Windows` に書き出す
2. このフォルダを zip にして相手に渡す (約 700 MB)。開発環境は要らない
3. 2人が Steam のフレンドになり、2人とも Steam を起動しておく

遊ぶとき:

1. 2人とも `Riot.exe` を起動する。Windows の警告が出たら「詳細情報」→「実行」。署名がないため
2. 1人が「対戦」→「Steam で部屋を立てる」→「招待する」で相手を選ぶ
3. 相手は、ゲームを起動したまま Steam の招待を受ける。待合室に2人並んだら「始める」

- 遊んでいる間、Steam には「Spacewar」と出る。自分の App ID を取るまで、Valve のテスト用の番号 (480) を借りているため
- ゲームを起動せずに招待を受けると、別のゲーム (Spacewar) が始まる
- 「版が違う」と出たら、同じときに書き出した物を2人で使う。数値を1つ変えただけでも別の版になる
- うまく行かないときは `dev.ps1 package Development` で書き出すと、`Riot/Saved/Logs/Riot.log` に記録が残る
- 同じ家の PC なら、「部屋を立てる (IP・開発用)」と「IP で入る」でも試せる

## 出典

- 必要な版: https://dev.epicgames.com/documentation/en-us/unreal-engine/setting-up-visual-studio-development-environment-for-cplusplus-projects-in-unreal-engine と 5.9 のリリースノート
- MCP: https://dev.epicgames.com/documentation/en-us/unreal-engine/unreal-mcp-in-unreal-editor
