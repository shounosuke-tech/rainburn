---
name: riot-port-feature
description: Godot 版 (scripts/, scenes/, config/) の機能を Unreal 版 (unreal/) へ移す手順、対応表、座標の変換、移すときに直す不具合。「移植」「Godot 版と同じに」「まだ Unreal にない機能を作る」「golden」「Parity のテストが失敗」で使う。
---

# Godot 版からの移植

Godot 版は動く見本で、`docs/GDD.md` と並ぶ仕様の元。587 項目の自動テストが通る状態で凍結している。対戦の試合のテストはボットの動きが無作為なので、まれに1、2件失敗する。もう一度流して通れば問題ない。Godot 側のゲームのコードと `.tres` は変えない (正解の値が動くため)。

## 手順

1. `docs/GDD.md` の章、元の GDScript、`tests/run_tests.gd` の対応する `_test_*` を読む。テストに、何が守るべき動きかが書いてある
2. ノードに依存しない計算なら、`unreal/tools/export_from_godot.gd` に `_golden_*` を足す。無作為な入力を数百件流し、入力と結果を残す。`dev.ps1 golden` で書き出す
3. `unreal/Tests/ParityTests.cpp` に照合を足し、RiotCore に実装する
4. 世界が要る動き (体の当たり、段差、経路) は、`run_tests.gd` の場面を `Riot.*` の自動テストとして作り直す
5. 下の進み具合の表を直す

golden は入力の偏りに注意する。例えば一度も撃っていない記録は、何も照合していない。`Parity_Weapons` のように、起きるべきことが起きた数も確かめる。

## 座標と単位

| | Godot | RiotCore | Unreal |
|---|---|---|---|
| 前 / 右 / 上 | -Z / +X / +Y | +X / +Y / +Z | +X / +Y / +Z |
| 長さ | m | m | cm |
| ヨーの正 | 反時計回り (上から見て) | 時計回り | 時計回り |
| ピッチの正 | 上 | 上 | 上 |

- 変換は (x, y, z) → (-z, x, y)、ヨーは符号を反転。書き出しの `_point` で済ませるので、C++ 側で軸を入れ替えない
- `PlayerInput.move.y` は前が負。RiotCore の `forward` は前が正
- Godot の位置は足元、Unreal の Character はカプセルの中心。`Pose.position` は足元

## 進み具合と対応表

| Godot | Unreal | 状態 |
|---|---|---|
| `player_motion.gd` | `RiotCore/Motion` | 済み (照合あり) |
| `weapon_state.gd` | `RiotCore/WeaponState` | 済み (照合あり) |
| `ballistics.gd`、`Weapon.recoil_side`、`spread_at` | `RiotCore/Ballistics` | 済み。乱数は別物なので、散り方は性質だけを確かめる |
| `pose_history.gd`、`lag_compensation.gd` | `RiotCore/HitTest` | 済み (照合あり) |
| `versus_rules.gd`、`health_regen.gd`、`ability_state.gd` | `RiotCore/Versus` | 済み。通信の突き合わせは、技の状態を `Combat` に載せて行う (スキル riot-netcode) |
| `config/**/*.tres` | `Content/Data/*.json` | 済み |
| 対戦マップ3枚の形、復活地点、銃の場所 | `Content/Data/maps/*.json` | 形は `RiotCore/MapData` と `RiotMapActor` で済み。`size` は辺の長さ、`axes` はその軸の向き。復活地点2つを Unreal 側で直したので、書き出し直すと戻る |
| `loadout.gd` | `RiotCore/Combat` の `Loadout` | 済み |
| `bot_brain.gd`、`map_layout.gd` | `RiotCore/Bot`、`MapLayout` | 済み |
| NavigationRegion (経路) | `RiotCore/NavGrid`。格子と A*。エンジンなしで試せる | 済み |
| `body_pose.gd` | 移さない。`RiotFigure` | — |
| `player.gd` (壁、段差、よじ登り) | `RiotCore/MoveState` (決まり)、`RiotMovementComponent` (体) | 済み。のぞき込みの速さと押し飛ばしも済み。突進も済み |
| `weapon.gd` | `RiotCore/Combat` (決まり)、`RiotWeaponComponent` (撃つ、音)、`RiotGunView` (手元)、`RiotGunModel` (銃の形) | 済み |
| `gun_pickup.gd` | `RiotCore/FloorItems` (決まり)、`RiotPickup` (見た目) | 済み |
| `ability_*`、`characters/*.tres` | `RiotCore/Versus` と `Combat` (技の決まり)、`RiotWeaponComponent` (使う、当てる)、`RiotDeployable` (壁、砲台)、`RiotBodyComponent::SetCharacter` | 済み |
| `versus_main.gd` | `RiotGameMode` (部屋だけの決まり)、`RiotMatch` (全員に見せる得点と時間)、`RiotHUD`、`RiotMinimap` | 済み。待合室は未 |
| `net_*`、`prediction.gd`、`input_queue.gd` | スキル riot-netcode。そのままは移さない | 未 |
| `ui/*`、`user_settings.gd`、`translations/ui.csv` | `RiotMenuPages.cpp` (Slate)、`RiotCore/UserSettings` と `RiotUser`、`Content/Data/text/ui_*.csv` | 済み。音楽の音量は音楽と一緒に |
| 音 (`assets/sounds`、`assets/music`) | 新しく作った物は `Art/Audio`、`Art/Music` (スキル riot-asset)。残りは `tools/make_weapon_assets.py` で `/Game/Audio` へ。JSON の `*_sound` は元のファイル名 | 銃、素手、技は済み。音楽は未 |
| `*_view.png`、`toon_figure.gd`、`tools/generate_*.gd` | 移さない。3D で作り直す (スキル riot-visual) | — |
| 1人用 (`enemy/`、`stage/`、`skill/`) | 対戦の後 | 保留 |

## 移すときに直す、元の不具合と半端

- 遅れの補正の当たりが、キャラクターの体の大きさを見ていない (`LagCompensation` は頭 0.22 m、胴 0.35 m で固定)。通信の参加者がブルーザーなどを撃つと、見た目と当たりがずれる。RiotCore では `hit_shape_of` で直してある。`hit_body` には必ずキャラクターの形を渡す
- ドット単位の値が残っている: `gun_kick`、`jab_distance`、`minimap_*`。3D の手元では意味が変わるので、使うときに cm や度の項目へ作り直す
- 経路探索は Godot の NavigationRegion。マップごとに `agent_max_climb` を 0.3 にしていた。段差 0.35 m より高くすると、ボットが上れない所へ向かう
