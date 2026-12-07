// Tekken Force closed-loop input search. Ordinary pad output only.
// --pad-bot force: a closed-loop player for the Tekken Force program, used to
// search a route that is then replayed as an ordinary --pad-script recording
// (--pad-bot-record). It reads the Force match out of High WRAM and only
// presses pad buttons; the guest sees an ordinary controller.

#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

bool g_pad_bot_enabled = false;
ymir::Saturn* g_pad_bot_saturn = nullptr;
FILE* g_pad_bot_record = nullptr;
FILE* g_pad_bot_log = nullptr;
uint32_t g_pad_bot_latch_frame = 0;
ymir::peripheral::Button g_pad_bot_latch = ymir::peripheral::Button::None;
bool g_pad_bot_latch_valid = false;
ymir::peripheral::Button g_pad_bot_recorded = ymir::peripheral::Button::None;
bool g_pad_bot_recorded_valid = false;
uint32_t g_pad_bot_log_frame = 0;
int32_t g_pad_bot_previous_health = -1;
bool g_pad_bot_was_live = false;
uint32_t g_pad_bot_guard_streak = 0;
int64_t g_dbg_reach2 = 0, g_dbg_range = 0;
int g_dbg_best = -1, g_dbg_dx = 0, g_dbg_dz = 0, g_dbg_dist = 0;
uint32_t g_pad_bot_guard_until = 0;
int g_pad_bot_target = -1;
ymir::peripheral::Button g_pad_bot_forward = ymir::peripheral::Button::Right;
ymir::peripheral::Button g_pad_bot_back = ymir::peripheral::Button::Left;

int32_t g_pad_bot_previous_enemy_hp[2] = {-1, -1};
uint32_t g_pad_bot_attacks = 0, g_pad_bot_guards = 0, g_pad_bot_advances = 0, g_pad_bot_dashes = 0;

int32_t g_pad_bot_last_x = 0, g_pad_bot_last_z = 0;
uint32_t g_pad_bot_stuck = 0;
int32_t g_pad_bot_z_bias = 2200;
uint32_t g_pad_bot_bias_until = 0;

uint32_t g_pad_bot_match = 0x0608d6f0u;
uint32_t g_pad_bot_force_offset = 0x58u;

uint8_t bot_read8(uint32_t address) {
    return g_pad_bot_saturn->mainBus.Peek<uint8_t>(address);
}
uint16_t bot_read16(uint32_t address) {
    return static_cast<uint16_t>((bot_read8(address) << 8u) | bot_read8(address + 1u));
}
uint32_t bot_read32(uint32_t address) {
    return (static_cast<uint32_t>(bot_read8(address)) << 24u) |
           (static_cast<uint32_t>(bot_read8(address + 1u)) << 16u) |
           (static_cast<uint32_t>(bot_read8(address + 2u)) << 8u) |
           static_cast<uint32_t>(bot_read8(address + 3u));
}
int32_t bot_read_s32(uint32_t address) {
    return static_cast<int32_t>(bot_read32(address));
}
int16_t bot_read_s16(uint32_t address) {
    return static_cast<int16_t>(bot_read16(address));
}
int bot_abs(int v) {
    return v < 0 ? -v : v;
}

struct ForceState {
    int32_t level, state, clock, timer, script_ptr, camera_x, origin, player_health;
    int16_t slot[2];
    int32_t enemy_health[2], enemy_x[2], enemy_z[2];
    int32_t player_x, player_z;
    int32_t player_screen_x, enemy_screen_x[2];
    int32_t item_state[2], item_x[2], item_z[2];
    int16_t enemy_vm_slot[2];
    int32_t enemy_pose[2];
    int16_t enemy_active_first[2], enemy_active_last[2];
    int32_t enemy_gstate[2];
    int16_t enemy_guard[2], enemy_pose_len[2];
    int16_t enemy_attack_alert[2];
    int32_t player_distance, player_gstate;
    int16_t player_attack_alert, player_recover;
    int32_t player_character;
    int16_t kills;
    int32_t bound[4];
};

int g_force_last_level = 0;

// True once the Force program's level runner is in memory and its fields look
// like a live level (the menu's WRAM and other programs do not pass all of
// these).
bool force_state_read_primary(ForceState* s) {
    if (g_pad_bot_saturn == nullptr) {
        return false;
    }
    const uint32_t config = bot_read32(g_pad_bot_match + 4u);
    if (config < 0x06000000u || config >= 0x06100000u) {
        return false;
    }
    s->level = bot_read_s32(g_pad_bot_match + g_pad_bot_force_offset + 0x00u);
    s->state = bot_read_s32(g_pad_bot_match + g_pad_bot_force_offset + 0x04u);
    s->clock = bot_read_s32(g_pad_bot_match + g_pad_bot_force_offset + 0x08u);
    s->timer = bot_read_s32(g_pad_bot_match + g_pad_bot_force_offset + 0x20u);
    s->script_ptr = bot_read_s32(g_pad_bot_match + g_pad_bot_force_offset + 0x48u);
    s->camera_x = bot_read_s32(g_pad_bot_match + g_pad_bot_force_offset + 0x6cu);
    s->origin = bot_read_s32(g_pad_bot_match + g_pad_bot_force_offset + 0x70u);
    s->player_health = bot_read_s32(g_pad_bot_match + g_pad_bot_force_offset + 0x74u);
    s->kills = bot_read_s16(g_pad_bot_match + g_pad_bot_force_offset + 0x8eu);
    s->player_x = bot_read_s32(g_pad_bot_match + g_pad_bot_force_offset + 0x150u);
    s->player_z = bot_read_s32(g_pad_bot_match + g_pad_bot_force_offset + 0x154u);
    // The level runner's own fields only look like this when a Force level is
    // live: the menu's WRAM, the result screen and the load between levels
    // hold other structures at the same address.
    if (s->level < 0 || s->level > 4 || s->state < 0 || s->state > 10 || s->clock < 0 ||
        s->clock <= 30 || s->clock > 200000 || s->timer < 0 || s->timer > 0x7530 ||
        // script_ptr / health can read garbage during tally (state 7) and boss setup (state 8 / state 9); skip those checks there.
        (s->state != 7 && s->state != 8 && s->state != 9 &&
         (s->script_ptr < 0 || s->script_ptr > 128u ||
          s->player_health < (1 << 16) || s->player_health > (999 << 16))) ||
        s->camera_x < 0 || s->camera_x > 20000000 || s->player_x < -8000 || s->player_x > 20000000 ||
        s->origin < -1000000 || s->origin > 20000000 || s->kills < 0 || s->kills > 200) {
        return false;
    }
    for (unsigned i = 0; i < 2u; ++i) {
        s->slot[i] = bot_read_s16(g_pad_bot_match + g_pad_bot_force_offset + 0xa8u + 16u * i);
        s->enemy_health[i] = bot_read_s32(g_pad_bot_match + g_pad_bot_force_offset + 0xc8u + 48u * i);
        s->enemy_x[i] = bot_read_s32(g_pad_bot_match + g_pad_bot_force_offset + 0xc8u + 48u * i + 0x20u);
        s->enemy_z[i] = bot_read_s32(g_pad_bot_match + g_pad_bot_force_offset + 0xc8u + 48u * i + 0x24u);
        if (s->state <= 2 && (s->slot[i] < 0 || s->slot[i] > 7)) {
            return false;
        }
    }
    for (unsigned i = 0; i < 2u; ++i) {
        const uint32_t fighter = g_pad_bot_match + 0x5D4u + 0xD34u * (i + 1u);
        s->enemy_vm_slot[i] = bot_read_s16(fighter + 0x40u);
        s->enemy_pose[i] = bot_read_s32(fighter + 0x42u) & 0xFFFF;
        s->enemy_attack_alert[i] = bot_read_s16(fighter + 0x14Cu);
        s->enemy_gstate[i] = bot_read_s32(fighter + 0x108u);
        s->enemy_guard[i] = bot_read_s16(fighter + 0x1B8u);
        s->enemy_active_first[i] = bot_read8(fighter + 0x0Cu + 0x29u);
        s->enemy_active_last[i] = bot_read8(fighter + 0x0Cu + 0x2Au);
        s->enemy_pose_len[i] = bot_read8(fighter + 0x0Cu + 0x24u);
    }
    for (unsigned i = 0; i < 2u; ++i) {
        s->item_state[i] = bot_read_s32(g_pad_bot_match + g_pad_bot_force_offset + 0x128u + 20u * i);
        s->item_x[i] = bot_read_s32(g_pad_bot_match + g_pad_bot_force_offset + 0x12cu + 20u * i);
        s->item_z[i] = bot_read_s32(g_pad_bot_match + g_pad_bot_force_offset + 0x130u + 20u * i);
    }
    s->player_screen_x = bot_read_s32(g_pad_bot_match + g_pad_bot_force_offset + 0x15cu);
    for (unsigned i = 0; i < 4u; ++i) {
        s->bound[i] = bot_read_s32(g_pad_bot_match + g_pad_bot_force_offset + 0x94u + 4u * i);
    }
    s->player_distance = bot_read_s32(g_pad_bot_match + 0x5D4u + 0x10Cu);
    s->player_gstate = bot_read_s32(g_pad_bot_match + 0x5D4u + 0x108u);
    s->player_attack_alert = bot_read_s16(g_pad_bot_match + 0x5D4u + 0x14Cu);
    s->player_recover = bot_read_s16(g_pad_bot_match + 0x5D4u + 0x150u);
    s->player_character = bot_read8(g_pad_bot_match + 0x5D4u + 0x1BAu);
    s->enemy_screen_x[0] = bot_read_s32(g_pad_bot_match + g_pad_bot_force_offset + 0xc8u + 0x28u);
    s->enemy_screen_x[1] = bot_read_s32(g_pad_bot_match + g_pad_bot_force_offset + 0xf8u + 0x28u);
    g_force_last_level = s->level;
    return true;
}

// Read only FORCE.BIN. Its boss replaces fighter 1 in the same match; stale
// addresses from other programs must never be mistaken for a live boss.
bool force_state_read(ForceState* s) {
    if (force_state_read_primary(s)) {
        // The boss replaces fighter 1 inside FORCE.BIN. States 5/6 are the
        // closing duel; the level runner's old grunt slots are not its state.
        const uint32_t f0 = g_pad_bot_match + 0x5D4u, f1 = f0 + 0xD34u;
        const int32_t boss_health = bot_read_s32(f1 + 0xD20u);
        if ((s->state == 5 || s->state == 6 || s->state == 9) && boss_health > 0 && boss_health <= (400 << 16)) {
            s->state = 9;
            s->player_x = bot_read_s32(f0 + 0xF0u);
            s->player_z = bot_read_s32(f0 + 0xF8u);
            s->enemy_health[0] = boss_health;
            s->enemy_x[0] = bot_read_s32(f1 + 0xF0u);
            s->enemy_z[0] = bot_read_s32(f1 + 0xF8u);
            s->slot[0] = 5;
            s->slot[1] = 1;
            s->enemy_health[1] = 0;
            const bool right_side = bot_read8(f0 + 0xCACu) != 0;
            s->player_screen_x = right_side ? 1 : 0;
            s->enemy_screen_x[0] = right_side ? 0 : 1;
            s->player_distance = bot_read_s32(g_pad_bot_match + 0x2FB8u);
            s->player_gstate = bot_read_s32(f0 + 0x108u);
            s->enemy_attack_alert[0] = bot_read_s16(f1 + 0x14Cu);
            s->enemy_gstate[0] = bot_read_s32(f1 + 0x108u);
            s->enemy_guard[0] = bot_read_s16(f1 + 0x1B8u);
            s->enemy_vm_slot[0] = bot_read_s16(f1 + 0x40u);
            s->enemy_pose[0] = bot_read_s32(f1 + 0x42u) & 0xFFFF;
        }
        return true;
    }
    return false;
}
