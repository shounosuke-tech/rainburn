#pragma once
#include "CoreApi.h"
#include "Json.h"
#include <map>
#include <string>
#include <vector>

// 調整用の数値。値は Content/Data/*.json にだけ書き、ここには書かない。
// 項目を足すときは、下の一覧に1行足し、JSON にも足す。片方だけだと読み込みが失敗する (書き間違いに気付くため)。
// 名前は JSON のキーと同じ。長さは m、時間は秒、角度は度。

#define RIOT_PLAYER_FIELDS(X) \
	X(double, walk_speed) \
	X(double, sprint_speed) \
	X(double, acceleration) \
	X(double, deceleration) \
	X(double, air_acceleration) \
	X(double, air_control_speed) \
	X(double, overspeed_decay) \
	X(double, landing_grace_time) \
	X(double, jump_buffer_time) \
	X(double, tap_strafe_turn) \
	X(double, tap_strafe_speed_keep) \
	X(int, tap_strafe_count) \
	X(double, tap_strafe_min_speed) \
	X(double, wall_jump_height) \
	X(double, wall_jump_push_speed) \
	X(double, wall_jump_reach) \
	X(double, jump_height) \
	X(double, gravity) \
	X(double, mouse_sensitivity) \
	X(double, max_pitch) \
	X(double, max_step_height) \
	X(double, step_smooth_time) \
	X(double, crouch_speed) \
	X(double, crouch_height) \
	X(double, crouch_eye_height) \
	X(double, crouch_time) \
	X(double, slide_enter_speed) \
	X(double, slide_speed) \
	X(double, slide_deceleration) \
	X(double, slide_end_speed) \
	X(double, slide_turn_rate) \
	X(double, slide_boost_cooldown) \
	X(double, mantle_reach) \
	X(double, mantle_time) \
	X(double, wall_climb_min_speed) \
	X(double, wall_climb_speed) \
	X(double, wall_climb_height) \
	X(double, aim_speed) \
	X(int, max_health)

#define RIOT_WEAPON_FIELDS(X) \
	X(std::string, name_key) \
	X(int, view_frames) \
	X(bool, eject_on_cycle) \
	X(bool, slide_lock) \
	X(std::string, shoot_sound) \
	X(std::string, cycle_sound) \
	X(double, cycle_delay) \
	X(double, cycle_show_time) \
	X(std::string, mag_out_sound) \
	X(std::string, mag_in_sound) \
	X(std::string, rack_sound) \
	X(int, damage) \
	X(double, weak_point_multiplier) \
	X(double, shots_per_second) \
	X(int, magazine_size) \
	X(int, start_reserve) \
	X(int, max_reserve) \
	X(double, reload_time) \
	X(double, max_range) \
	X(double, fire_buffer_time) \
	X(bool, automatic) \
	X(int, pellets) \
	X(double, draw_time) \
	X(int, pickup_ammo) \
	X(double, hip_spread) \
	X(double, ads_spread) \
	X(double, falloff_start) \
	X(double, falloff_end) \
	X(double, falloff_min_multiplier) \
	X(bool, reload_one_by_one) \
	X(double, empty_reload_extra) \
	X(double, recoil_angle) \
	X(double, recoil_climb) \
	X(double, recoil_side) \
	X(double, recoil_side_bias) \
	X(double, recoil_recovery_time) \
	X(double, gun_kick) \
	X(double, ads_zoom) \
	X(double, ads_time) \
	X(double, ads_recoil_multiplier) \
	X(double, ads_move_multiplier) \
	X(bool, scope) \
	X(double, heat_per_shot) \
	X(double, heat_cool_delay) \
	X(double, heat_cool_per_second) \
	X(double, overheat_cool_per_second) \
	X(std::string, overheat_sound) \
	X(int, bounces) \
	X(bool, hits_self_after_bounce) \
	X(std::string, bounce_sound) \
	X(double, spin_up_time) \
	X(double, spin_down_time) \
	X(double, spin_start_rate) \
	X(std::string, spin_sound) \
	X(double, spin_sound_pitch_min) \
	X(double, spin_sound_quiet_db) \
	X(bool, show_beam) \
	X(std::string, beam_color) \
	X(double, beam_width) \
	X(double, beam_time)

#define RIOT_ABILITY_FIELDS(X) \
	X(std::string, name_key) \
	X(std::string, description_key) \
	X(std::string, use_sound) \
	X(std::string, glow_color) \
	X(double, cooldown) \
	X(double, charge_time) \
	X(double, charge_damage) \
	X(int, heal_amount) \
	X(double, dash_distance) \
	X(double, dash_time) \
	X(bool, dash_follows_move) \
	X(int, hit_damage) \
	X(double, hit_push) \
	X(double, hit_lift) \
	X(double, hit_reach) \
	X(double, duration) \
	X(double, speed_multiplier) \
	X(double, reload_time_multiplier) \
	X(double, damage_taken_multiplier) \
	X(double, heal_per_second) \
	X(double, reveal_radius) \
	X(bool, blade) \
	X(double, melee_damage_multiplier) \
	X(double, melee_range_multiplier) \
	X(int, deploy) \
	X(double, deploy_time) \
	X(double, deploy_distance) \
	X(int, deploy_health) \
	X(std::string, break_sound) \
	X(std::vector<double>, wall_size) \
	X(double, turret_range) \
	X(double, turret_rate) \
	X(int, turret_damage) \
	X(double, turret_spread) \
	X(std::string, turret_sound) \
	X(int, bot_use) \
	X(double, bot_health_share)

// 技に足す部品 (ability_effects.json)。書いていない技には何も足さない。
// launch は目の前へ飛ばす物 (projectiles.json の名前)。shock_* は使った瞬間に、周りの相手へ1回だけ効く。field_* は続く間、周りの相手へ効き続ける。
// slow_time と slow_scale は、その2つで相手を遅くする時間と速さの倍率。cloak_distance は、姿を消し、これより近い相手にだけ見える (m)。攻撃すると解ける。
// xray は探知で映る相手を壁越しにも見せる。fire_rate_multiplier、endless_ammo (弾も熱も減らない)、resupply (弾倉と予備を満たす) は、飛ぶ弾と溜める銃には効かない
#define RIOT_ABILITY_EXTRA_FIELDS(X) \
	X(std::string, launch) \
	X(double, shock_radius) \
	X(int, shock_damage) \
	X(double, shock_push) \
	X(double, shock_lift) \
	X(double, shock_silence) \
	X(double, field_radius) \
	X(int, field_damage) \
	X(double, field_interval) \
	X(double, slow_time) \
	X(double, slow_scale) \
	X(double, cloak_distance) \
	X(bool, xray) \
	X(double, fire_rate_multiplier) \
	X(bool, endless_ammo) \
	X(bool, resupply)

// クラス (classes.json)。members は versus.json のキャラクターの名前。残りは、クラスの全員が持つ特性の倍率
#define RIOT_CLASS_FIELDS(X) \
	X(std::string, name_key) \
	X(std::string, trait_key) \
	X(std::vector<std::string>, members) \
	X(double, reload_time_multiplier) \
	X(double, blast_taken_multiplier) \
	X(double, step_multiplier) \
	X(double, skill_cooldown_multiplier) \
	X(double, ammo_found_multiplier)

#define RIOT_CHARACTER_FIELDS(X) \
	X(std::string, name_key) \
	X(std::string, role_key) \
	X(int, max_health) \
	X(double, speed_multiplier) \
	X(double, regen_rate_multiplier) \
	X(double, regen_delay_multiplier) \
	X(std::string, skill) \
	X(std::string, ult) \
	X(double, body_scale) \
	X(double, width_scale) \
	X(double, head_scale) \
	X(int, look) \
	X(std::string, top_ramp) \
	X(std::string, bottom_ramp) \
	X(std::string, skin_ramp) \
	X(std::string, shoe_ramp) \
	X(std::string, accent_ramp)

#define RIOT_VERSUS_FIELDS(X) \
	X(double, time_limit) \
	X(int, score_limit) \
	X(double, respawn_delay) \
	X(int, bot_count) \
	X(int, player_health) \
	X(int, spawn_reserve) \
	X(std::vector<std::string>, maps) \
	X(std::vector<std::string>, characters) \
	X(std::vector<std::string>, weapons) \
	X(double, gun_respawn_time) \
	X(double, dropped_gun_time) \
	X(double, spawn_protection_time) \
	X(double, regen_delay) \
	X(double, regen_per_second) \
	X(double, minimap_shot_time) \
	X(double, minimap_shot_length) \
	X(double, minimap_hurt_time)

#define RIOT_FIST_FIELDS(X) \
	X(std::string, punch_sound) \
	X(std::string, kick_sound) \
	X(double, draw_time) \
	X(int, punch_damage) \
	X(double, punch_range) \
	X(double, punch_interval) \
	X(int, kick_damage) \
	X(double, kick_range) \
	X(double, kick_interval) \
	X(double, kick_push) \
	X(double, kick_lift) \
	X(double, jab_distance) \
	X(double, buffer_time)

#define RIOT_BOT_FIELDS(X) \
	X(double, sight_range) \
	X(double, field_of_view) \
	X(double, reaction_time) \
	X(double, lose_time) \
	X(double, turn_speed) \
	X(double, aim_error) \
	X(double, aim_error_interval) \
	X(double, fire_tolerance) \
	X(double, fight_distance) \
	X(double, fight_band) \
	X(double, short_reach_share) \
	X(double, strafe_time_min) \
	X(double, strafe_time_max) \
	X(double, roam_time)

#define RIOT_NET_FIELDS(X) \
	X(int, port) \
	X(int, max_players) \
	X(int, snapshot_rate) \
	X(double, interpolation_delay) \
	X(double, max_rewind) \
	X(double, correction_threshold) \
	X(double, simulated_latency) \
	X(int, steam_app_id)

// 飛ぶ弾 (ロケット、投げ物)。使わない部品は 0。lift は狙った向きから上へ足す角度、fuse は破裂するまでの時間、
// self_damage は投げた本人への倍率、thing_damage は壁と砲台への威力、silence_time は技を使えなくする時間。
// cloud_* は破裂した所に残る煙や炎。cloud_slow_time が正なら、中の相手を cloud_slow_scale 倍の速さに落とす床。bot_use は ProjectileUse
#define RIOT_PROJECTILE_FIELDS(X) \
	X(std::string, name_key) \
	X(double, speed) \
	X(double, lift) \
	X(double, gravity) \
	X(double, radius) \
	X(double, fuse) \
	X(bool, burst_on_hit) \
	X(double, bounce) \
	X(double, slide) \
	X(int, damage) \
	X(double, blast_radius) \
	X(double, blast_full) \
	X(double, blast_edge) \
	X(double, blast_push) \
	X(double, self_damage) \
	X(int, thing_damage) \
	X(double, silence_time) \
	X(double, cloud_time) \
	X(double, cloud_radius) \
	X(bool, cloud_blocks_sight) \
	X(int, cloud_damage) \
	X(double, cloud_interval) \
	X(double, cloud_slow_time) \
	X(double, cloud_slow_scale) \
	X(std::string, launch_sound) \
	X(std::string, bounce_sound) \
	X(std::string, burst_sound) \
	X(std::string, cloud_sound) \
	X(std::string, color) \
	X(int, bot_use)

// 投げ物の持ち方と、ボットの使い方
#define RIOT_THROW_FIELDS(X) \
	X(std::vector<std::string>, throwables) \
	X(std::string, start) \
	X(int, max_carry) \
	X(double, throw_time) \
	X(double, bot_interval) \
	X(double, bot_min_distance) \
	X(double, bot_max_distance) \
	X(double, bot_cover_health) \
	X(double, bot_smoke_sight)

// 引き金の部品 (gun_triggers.json)。書いていない銃は、1発ずつの普通の引き金。
// burst_count は1回で続けて出る数、burst_rate はその間の速さ (発/秒)。最後の1発から次までは shots_per_second で決まる。
// charge_time は押し続けて撃てるまでの時間 (離すとやり直し)。pierces なら人も、壁も、技で置いた物も突き抜け、届く距離の端まで進む
#define RIOT_TRIGGER_FIELDS(X) \
	X(int, burst_count) \
	X(double, burst_rate) \
	X(double, charge_time) \
	X(std::string, charge_sound) \
	X(bool, pierces)

// 足音 (footsteps.json)。音の名前は step_<surfaces>_<1 から variants>。quiet はしゃがみと、quiet_speed より遅い歩き。
// own_volume は自分の足音に掛ける割合、near_distance は小さくなり始める距離。wall_* は壁の向こうの足音の大きさと、残す高さの上限 (Hz)
#define RIOT_FOOTSTEP_FIELDS(X) \
	X(std::vector<std::string>, surfaces) \
	X(int, variants) \
	X(std::string, land_sound) \
	X(std::string, slide_sound) \
	X(double, stride_slow) \
	X(double, stride_run) \
	X(double, still_speed) \
	X(double, quiet_speed) \
	X(double, run_speed) \
	X(double, quiet_volume) \
	X(double, walk_volume) \
	X(double, run_volume) \
	X(double, quiet_distance) \
	X(double, walk_distance) \
	X(double, run_distance) \
	X(double, near_distance) \
	X(double, own_volume) \
	X(double, land_drop_min) \
	X(double, land_drop_max) \
	X(double, land_volume_min) \
	X(double, land_volume_max) \
	X(double, slide_volume) \
	X(double, pitch_spread) \
	X(double, wall_volume) \
	X(double, wall_muffle)

// 音楽。名前は Art/Music のフォルダ。volume は設定の音量に掛ける
#define RIOT_MUSIC_FIELDS(X) \
	X(std::string, title) \
	X(std::string, explore) \
	X(std::string, combat) \
	X(double, volume) \
	X(double, fade_time)

// 手元の銃の見た目の揺れ。長さは cm、角度は度、pose は前、右、上、ピッチ、ヨー、ロール
#define RIOT_SWAY_FIELDS(X) \
	X(double, spring_frequency) \
	X(double, spring_damping) \
	X(double, step_length_slow) \
	X(double, step_length_fast) \
	X(double, bob_forward) \
	X(double, bob_side) \
	X(double, bob_up) \
	X(double, bob_pitch) \
	X(double, bob_yaw) \
	X(double, bob_roll) \
	X(double, step_jolt) \
	X(double, step_jolt_pitch) \
	X(double, run_pose_from) \
	X(std::vector<double>, run_pose) \
	X(std::vector<double>, slide_pose) \
	X(double, strafe_roll) \
	X(double, push) \
	X(double, push_max) \
	X(double, push_time) \
	X(double, turn_lag) \
	X(double, turn_lag_max) \
	X(double, turn_shift) \
	X(double, turn_roll) \
	X(double, air_lift) \
	X(double, air_lift_max) \
	X(double, air_turn) \
	X(double, land_jolt) \
	X(double, land_jolt_pitch) \
	X(double, land_speed_max) \
	X(double, breath) \
	X(double, breath_turn) \
	X(double, breath_rate) \
	X(double, tremble) \
	X(double, aim_share) \
	X(double, crouch_share)

// 銃ごとの重さとリロードの動き。*_at はリロードの中の時刻 (0〜1)。0 ならその動きはない
#define RIOT_GUN_MOTION_FIELDS(X) \
	X(double, weight) \
	X(double, out_at) \
	X(double, in_at) \
	X(double, rack_at) \
	X(double, rack_span) \
	X(bool, rack_right_hand) \
	X(std::vector<double>, mag_grip) \
	X(std::vector<double>, mag_pull) \
	X(double, mag_tilt) \
	X(std::vector<double>, bolt_grip) \
	X(double, bolt_travel) \
	X(std::vector<double>, bolt_turn) \
	X(std::vector<double>, reload_pose) \
	X(std::vector<double>, rack_pose)

namespace riot
{
#define RIOT_DECLARE(type, name) type name{};
struct PlayerSettings
{
	RIOT_PLAYER_FIELDS(RIOT_DECLARE)
};

struct TriggerSettings
{
	RIOT_TRIGGER_FIELDS(RIOT_DECLARE)
};

struct FootstepSettings
{
	RIOT_FOOTSTEP_FIELDS(RIOT_DECLARE)
};

struct WeaponSettings
{
	RIOT_WEAPON_FIELDS(RIOT_DECLARE)

	// 飛ぶ弾を撃つ銃なら、その弾の名前。weapons.json ではなく、projectiles.json の guns から入る
	std::string projectile;
	// gun_triggers.json から入る
	TriggerSettings trigger;

	// 弾を使わず、熱で撃てる回数を決める銃
	bool uses_heat() const { return heat_per_shot > 0.0; }
	// 刃の回る速さで連射が変わる銃
	bool uses_spin() const { return spin_up_time > 0.0; }
	bool uses_burst() const { return trigger.burst_count > 1; }
	// 押し続けて溜めると撃てる銃
	bool uses_charge() const { return trigger.charge_time > 0.0; }
	// 1発で倒す重い銃 (飛ぶ弾、溜める銃)。弾を増やす技と、連射を上げる技が効かない
	bool is_heavy() const { return !projectile.empty() || uses_charge(); }
};

struct AbilityExtra
{
	RIOT_ABILITY_EXTRA_FIELDS(RIOT_DECLARE)
	AbilityExtra() { slow_scale = fire_rate_multiplier = 1.0; }
};

struct AbilitySettings
{
	RIOT_ABILITY_FIELDS(RIOT_DECLARE)
	AbilityExtra extra;
};

struct ClassSettings
{
	RIOT_CLASS_FIELDS(RIOT_DECLARE)
	ClassSettings() { reload_time_multiplier = blast_taken_multiplier = step_multiplier = skill_cooldown_multiplier = ammo_found_multiplier = 1.0; }
};

struct CharacterSettings
{
	RIOT_CHARACTER_FIELDS(RIOT_DECLARE)
	// 属するクラス (classes.json)
	ClassSettings role;
};

struct VersusSettings
{
	RIOT_VERSUS_FIELDS(RIOT_DECLARE)
};

struct FistSettings
{
	RIOT_FIST_FIELDS(RIOT_DECLARE)
};

struct BotSettings
{
	RIOT_BOT_FIELDS(RIOT_DECLARE)
};

struct NetSettings
{
	RIOT_NET_FIELDS(RIOT_DECLARE)
};

// ボットが投げる場面: 投げない、隠れた相手を追い出す、撃ち合いの相手の技を止める、体力が減ったら間を隠す
enum class ProjectileUse { None, Flush, Jam, Cover };

struct ProjectileSettings
{
	RIOT_PROJECTILE_FIELDS(RIOT_DECLARE)
};

struct ThrowSettings
{
	RIOT_THROW_FIELDS(RIOT_DECLARE)
};

struct MusicSettings
{
	RIOT_MUSIC_FIELDS(RIOT_DECLARE)
};

struct SwaySettings
{
	RIOT_SWAY_FIELDS(RIOT_DECLARE)
};

struct GunMotionSettings
{
	RIOT_GUN_MOTION_FIELDS(RIOT_DECLARE)
};

#undef RIOT_DECLARE

struct GameData
{
	PlayerSettings player;
	VersusSettings versus;
	FistSettings fists;
	BotSettings bot;
	NetSettings net;
	MusicSettings music;
	SwaySettings sway;
	ThrowSettings throwing;
	FootstepSettings footsteps;
	std::map<std::string, ProjectileSettings> projectiles;
	std::map<std::string, GunMotionSettings> gun_motion;
	std::map<std::string, WeaponSettings> weapons;
	std::map<std::string, CharacterSettings> characters;
	std::map<std::string, AbilitySettings> abilities;
	// 画面に並べる順
	std::vector<ClassSettings> classes;
};

// files はファイル名 (player.json など) と中身の組。errors が空なら成功。
// 足りない項目、知らない項目、型の違い、存在しない名前への参照をすべて errors に入れる。
RIOTCORE_API GameData load_game_data(const std::map<std::string, std::string>& files, std::vector<std::string>& errors);

// 技の説明文の {time} などに入れる値。数値を変えても、説明がずれない。
RIOTCORE_API std::map<std::string, std::string> ability_text_values(const AbilitySettings& ability);

// 数値ファイルの中身から決まる短い文字列。部屋と参加者で違えば、同じ計算にならないので入れない。
RIOTCORE_API std::string data_fingerprint(const std::map<std::string, std::string>& files);

// load_game_data に渡すファイルの名前。
RIOTCORE_API const std::vector<std::string>& game_data_files();
} // namespace riot
