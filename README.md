# RAINBURN

近未来の裏街で撃ち合う FPS。オンライン対戦 (最大8人、ボットあり) と1人用モードがある。Steam での販売を目指している。

- 作っているのは Unreal 版 (`unreal/`)。Unreal Engine 5.9、C++、Windows
- それ以外のフォルダは Godot 版。仕様の見本として残してあり、変えない
- 仕様は [docs/GDD.md](docs/GDD.md)、移行の計画と決定は [docs/UNREAL_MIGRATION.md](docs/UNREAL_MIGRATION.md)

## 始め方

初めての PC では [docs/UNREAL_SETUP.md](docs/UNREAL_SETUP.md) の手順で環境を入れる (半日ほど)。

遊ぶだけなら [docs/UNREAL_LAUNCH.md](docs/UNREAL_LAUNCH.md)。`git pull` → `build` → `start` の3つで題名画面が開く。

命令はすべてリポジトリ直下で、`powershell -File unreal/tools/dev.ps1 <命令>` の形で打つ。

| 命令 | すること |
|---|---|
| `doctor` | 環境がそろっているか調べる |
| `start` | 題名画面から遊ぶ |
| `play` | ボットとの試合 (`play rooftop` でマップを選ぶ) |
| `range` | 射撃場。N キーで銃、M キーでキャラクターを替える |
| `check` | テストをすべて流す。変更を出す前に |
| `editor` | エディタを開く |
| `package` | ほかの PC で遊べる形に書き出す |
| `help` | 命令の一覧 |

## 決まり

- 開発の進め方、素材の作り方、見た目の方向は `.claude/skills/` にある。AI (Claude Code) も人も同じものを読む
- 外から入れた素材、AI で作った素材は、出典とライセンスを [docs/ASSETS.md](docs/ASSETS.md) か素材ごとの `about.json` に書く
- 非公開のリポジトリ。中身を外に出さない
