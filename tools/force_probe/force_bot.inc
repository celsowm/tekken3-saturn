// Tekken Force closed-loop input search. Ordinary pad output only.
// --pad-bot force: a closed-loop player for the Tekken Force program, used to
// search a route that is then replayed as an ordinary --pad-script recording
// (--pad-bot-record). It reads the Force match out of High WRAM and only
// presses pad buttons; the guest sees an ordinary controller.
//
// The Force program's t3_psx_match_t is the _g_owned_match symbol at
// 0x0608d6f0 (it was 0x0608c360 before the program grew) and the level
// runner t3_force_level_t is at match+0x58 (the
// 32-bit SH-2 build's layout). The field offsets inside the level runner are
// t3_force_level_t's, which are shared by every target.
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
uint32_t g_pad_bot_kills = 0;
int32_t g_pad_bot_prev_slot[2] = {-1, -1};

int32_t g_pad_bot_last_x = 0, g_pad_bot_last_z = 0;
uint32_t g_pad_bot_stuck = 0;
int32_t g_pad_bot_stuck_x = 0;   // player x last frame, for clamp detection
int32_t g_pad_bot_z_bias = 2200;
uint32_t g_pad_bot_bias_until = 0;

uint32_t g_pad_bot_match = 0x0608d508u;   // --pad-bot-match (the _g_owned_match symbol)
uint32_t g_pad_bot_force_offset = 0x58u; // --pad-bot-force-offset (offsetof(t3_psx_match_t, force))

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

// True once the Force program's level runner is in memory and its fields look
// like a live level (the menu's WRAM and other programs do not pass all of
// these).
int g_force_last_level = 0;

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
        // The enemy fighter records (match+0x5D4, 0xD34 apart on the SH-2
        // build): the move slot and pose frame say whether it is swinging.
        const uint32_t fighter = g_pad_bot_match + 0x5D4u + 0xD34u * (i + 1u);
        s->enemy_vm_slot[i] = bot_read_s16(fighter + 0x40u);
        s->enemy_pose[i] = bot_read_s32(fighter + 0x42u) & 0xFFFF;
        // The ground blob (+0xE4): its state word (+0x24), the guard bits
        // (+0xD4) and, through the VM's move record (+0x0C), the move's active
        // window (+0x29/+0x2A) and length (+0x24).
        s->enemy_attack_alert[i] = bot_read_s16(fighter + 0x14Cu);
        s->enemy_gstate[i] = bot_read_s32(fighter + 0x108u);
        s->enemy_guard[i] = bot_read_s16(fighter + 0x1B8u);
        // vm.move is an inline record at +0x0C, not a pointer.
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
    // The player's own ground blob: the plane distance to its target, its
    // state flags and its attack flag (match+0x5D4 is fighter 0).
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
    if (g_pad_bot_log != nullptr && std::getenv("PROBE_BOT_RAW") != nullptr) {
        static uint32_t raw_frame = 0;
        if (g_pad_bot_log_frame != raw_frame) {
            std::fprintf(g_pad_bot_log,
                         "RAW last=%u level=%d state=%d clock=%d timer=%d script=%d health=%d cam=%d "
                         "player=%d,%d slots=%d,%d kills=%d origin=%d config=%08X\n",
                         g_pad_bot_log_frame, s->level, s->state, s->clock, s->timer, s->script_ptr,
                         s->player_health >> 16, s->camera_x, s->player_x, s->player_z,
                         s->slot[0], s->slot[1], s->kills, s->origin, bot_read32(g_pad_bot_match + 4u));
            raw_frame = g_pad_bot_log_frame;
        }
    }
    return false;
}

// One field's buttons: advance along x when no enemy is up, line the player up
// on the enemy's side of the corridor, then attack until it is gone. The menu
// portion of the run still comes from --pad-script.
//
// The level scrolls along x with the camera fixed during a wave, and the
// player's x limit is a line in z, so standing on the enemy's side of the
// corridor buys the reach that kills the wave. A direction pressed, released
// and pressed again dashes, which is the only way to cross the corridor (or
// the depth axis) fast enough for the level clock.
ymir::peripheral::Button force_bot_buttons(uint32_t frame) {
    using ymir::peripheral::Button;
    ForceState s{};
    if (!force_state_read(&s)) {
        // Not in a Force level (the menu, the result screen, the load between
        // levels): the level's own runner owns the pad, so drop the bot's
        // latched state instead of carrying it into the next level.
        g_pad_bot_previous_health = -1;
        g_pad_bot_guard_until = 0;
        g_pad_bot_was_live = false;
        if (g_pad_bot_log != nullptr && g_pad_bot_log_frame >= frame - 60u) {
            std::fprintf(g_pad_bot_log, "READFAIL frame=%u last=%u\n", frame, g_pad_bot_log_frame);
        }
        static const uint32_t continue_after = std::getenv("PROBE_BOT_CONTINUE") != nullptr
                                                   ? (uint32_t)std::strtoul(std::getenv("PROBE_BOT_CONTINUE"), nullptr, 0)
                                                   : 0u;
        if (continue_after != 0u && frame >= continue_after && (frame % 40u) < 2u) return Button::Start;
        return buttons_at_frame(frame);
    }
    if (s.clock <= 60 || !g_pad_bot_was_live) {
        // The first level of a new run: the bot's latched state belongs to the
        // program that just ran (or to the menu's WRAM), so start the level
        // with a neutral pad.
        g_pad_bot_was_live = true;
        g_pad_bot_previous_health = s.player_health;
        g_pad_bot_guard_until = 0;
        g_pad_bot_forward = ymir::peripheral::Button::Right;
        g_pad_bot_back = ymir::peripheral::Button::Left;
    }
    const bool trace_every_frame = g_pad_bot_log != nullptr && std::getenv("PROBE_BOT_TRACE") != nullptr;
    for (unsigned i = 0; i < 2u; ++i) {
        if (g_pad_bot_prev_slot[i] == 5 && s.slot[i] == 6) {
            ++g_pad_bot_kills;
            if (g_pad_bot_log != nullptr) {
                std::fprintf(g_pad_bot_log, "KILL frame=%u slot=%u total=%u clock=%d timer=%d\n", frame, i,
                             g_pad_bot_kills, s.clock, s.timer);
            }
        }
        g_pad_bot_prev_slot[i] = s.slot[i];
    }
    if (g_pad_bot_log != nullptr &&
        (trace_every_frame || frame < g_pad_bot_log_frame || frame - g_pad_bot_log_frame >= 6u)) {
        std::fprintf(g_pad_bot_log,
                     "frame=%u level=%d state=%d clock=%d timer=%d health=%d(%08X) player=%d,%d cam=%d org=%d "
                     "atk=%u guard=%u adv=%u bnd=%d,%d,%d,%d "
                     "slot=%d,%d hp=%d,%d enemy=%d,%d|%d,%d "
                     "eslot=%d,%d pose=%d,%d alert=%d,%d dist=%d char=%d item=%d,%d "
                     "itempos=%d,%d|%d,%d pgst=%d\n",
                     frame, s.level, s.state, s.clock, s.timer, s.player_health >> 16,
                     static_cast<unsigned>(s.player_health), s.player_x, s.player_z,
                     s.camera_x, s.origin, g_pad_bot_attacks, g_pad_bot_guards, g_pad_bot_advances,
                     s.bound[0], s.bound[1], s.bound[2], s.bound[3],
                     s.slot[0], s.slot[1], s.enemy_health[0] >> 16,
                     s.enemy_health[1] >> 16, s.enemy_x[0], s.enemy_z[0], s.enemy_x[1], s.enemy_z[1],
                     s.enemy_vm_slot[0], s.enemy_vm_slot[1], s.enemy_pose[0], s.enemy_pose[1],
                     s.enemy_attack_alert[0], s.enemy_attack_alert[1], s.player_distance,
                     s.player_character, s.item_state[0], s.item_state[1],
                     s.item_x[0], s.item_z[0], s.item_x[1], s.item_z[1], s.player_gstate);
        if (g_pad_bot_previous_health >= 0 && s.player_health + 0x10000 <= g_pad_bot_previous_health) {
            std::fprintf(g_pad_bot_log, "HURT frame=%u dmg=%d eslot=%d,%d pose=%d,%d af=%d,%d al=%d,%d dx=%d,%d\n",
                         frame, (g_pad_bot_previous_health - s.player_health) >> 16,
                         s.enemy_vm_slot[0], s.enemy_vm_slot[1], s.enemy_pose[0], s.enemy_pose[1],
                         s.enemy_active_first[0], s.enemy_active_first[1],
                         s.enemy_active_last[0], s.enemy_active_last[1],
                         s.enemy_x[0] - s.player_x, s.enemy_z[0] - s.player_z);
        }
        for (unsigned i = 0; i < 2u; ++i) {
            if (g_pad_bot_previous_enemy_hp[i] >= 0 && s.enemy_health[i] < g_pad_bot_previous_enemy_hp[i] &&
                s.enemy_health[i] > 0) {
                std::fprintf(g_pad_bot_log, "HIT frame=%u slot=%u dx=%d dz=%d esx=%d psx=%d dmg=%d\n", frame,
                             i, s.enemy_x[i] - s.player_x, s.enemy_z[i] - s.player_z, s.enemy_screen_x[i],
                             s.player_screen_x, (g_pad_bot_previous_enemy_hp[i] - s.enemy_health[i]) >> 16);
            }
            g_pad_bot_previous_enemy_hp[i] = s.enemy_health[i];
        }
        g_pad_bot_log_frame = frame;
    }
    // Replay a known route up to a frame, then take over. This keeps boss
    // experiments on the same earlier inputs and RNG history.
    static const uint32_t bot_after = std::getenv("PROBE_BOT_AFTER") != nullptr
                                         ? (uint32_t)std::strtoul(std::getenv("PROBE_BOT_AFTER"), nullptr, 0)
                                         : 0u;
    if (bot_after != 0u && frame < bot_after) return buttons_at_frame(frame);
    // PROBE_BOT_OBSERVE: log the level but leave the pad to --pad-script, so a
    // recorded input stream can be measured without the bot driving it.
    if (std::getenv("PROBE_BOT_OBSERVE") != nullptr) {
        Button b = buttons_at_frame(frame);
        // PROBE_BOT_ASSIST: the recorded stream keeps the player alive but
        // attacks too rarely to beat the level's timer. Add a press when a
        // live enemy is inside the jab's reach and the stream is not already
        // attacking; the stream's own movement is left untouched.
        static const bool assist = std::getenv("PROBE_BOT_ASSIST") != nullptr;
        if (assist && (s.state == 0 || s.state == 1 || s.state == 9)) {
            static const int64_t arange = std::getenv("PROBE_BOT_ASSIST_RANGE") != nullptr
                                              ? (int64_t)std::atoi(std::getenv("PROBE_BOT_ASSIST_RANGE"))
                                              : (int64_t)1900;
            static const uint32_t aperiod = std::getenv("PROBE_BOT_ASSIST_PERIOD") != nullptr
                                                ? (uint32_t)std::atoi(std::getenv("PROBE_BOT_ASSIST_PERIOD"))
                                                : 8u;
            static const char* akeys = std::getenv("PROBE_BOT_ASSIST_KEYS") != nullptr
                                           ? std::getenv("PROBE_BOT_ASSIST_KEYS")
                                           : "Y";
            const Button attacks = Button::X | Button::Y | Button::A | Button::B;
            if ((b & attacks) == Button::None && (frame % aperiod) < 2u) {
                for (unsigned i = 0; i < 2u; ++i) {
                    if (s.slot[i] < 4 || s.slot[i] > 6 || s.enemy_health[i] <= 0) {
                        continue;
                    }
                    const int64_t dx = (int64_t)s.enemy_x[i] - s.player_x;
                    const int64_t dz = (int64_t)s.enemy_z[i] - s.player_z;
                    if (dx * dx + dz * dz > arange * arange) {
                        continue;
                    }
                    for (const char* c = akeys; *c != '\0'; ++c) {
                        if (*c == 'X') b |= Button::X;
                        if (*c == 'Y') b |= Button::Y;
                        if (*c == 'A') b |= Button::A;
                        if (*c == 'B') b |= Button::B;
                    }
                    ++g_pad_bot_attacks;
                    break;
                }
            }
        }
        return b;
    }
    // Tally, area change, bonus, boss setup and the level's end: leave the pad alone.
    if (s.state == 3 || s.state == 4 || s.state == 5 || s.state == 6 || s.state == 7 || s.state == 8 ||
        s.state == 10) {
        return Button::None;
    }
    // A hit is a real drop of at least a point. Reading the field while the
    // guest writes it can return a value one 16.16 tick lower, and guarding on
    // that walks the player backwards out of the level forever.
    // PROBE_BOT_HOLD: hold a fixed set of buttons (letters R,L,U,D,X,Y,A,B,S)
    // and log the state, to check what one pad direction actually does.
    {
        static const char* hold = std::getenv("PROBE_BOT_HOLD");
        if (hold != nullptr && *hold != '\0') {
            Button b = Button::None;
            for (const char* c = hold; *c != '\0'; ++c) {
                switch (*c) {
                    case 'R': b |= Button::Right; break;
                    case 'L': b |= Button::Left; break;
                    case 'U': b |= Button::Up; break;
                    case 'D': b |= Button::Down; break;
                    case 'X': b |= Button::X; break;
                    case 'Y': b |= Button::Y; break;
                    case 'A': b |= Button::A; break;
                    case 'B': b |= Button::B; break;
                    case 'S': b |= Button::Start; break;
                    default: break;
                }
            }
            if (g_pad_bot_log != nullptr) {
                std::fprintf(g_pad_bot_log, "HOLD frame=%u buttons=%04X player=%d,%d state=%d level=%d\n",
                             frame, static_cast<unsigned>(b), s.player_x, s.player_z, s.state, s.level);
            }
            return b;
        }
    }
    // PROBE_BOT_GENERAL=N: the original research harness's general-purpose
    // Tekken player, with a reproducible local RNG. It uses ordinary inputs:
    // approach, single attacks and strings, motion inputs, throws, sidesteps,
    // jumps, backdashes and get-up actions. N selects the route to search.
    if (std::getenv("PROBE_BOT_GENERAL") != nullptr) {
        struct GeneralStep { int direction; Button buttons; };
        static std::vector<GeneralStep> queue;
        static size_t queue_at = 0;
        static uint32_t rng = 1;
        static bool initialised = false;
        if (!initialised) {
            rng = static_cast<uint32_t>(std::atoi(std::getenv("PROBE_BOT_GENERAL")));
            if (rng == 0) rng = 1;
            initialised = true;
        }
        auto random = [&](uint32_t n) {
            rng = rng * 1664525u + 1013904223u;
            return (rng >> 8) % n;
        };
        auto hold = [&](int direction, uint32_t frames, Button buttons = Button::None) {
            for (uint32_t i = 0; i < frames; ++i) queue.push_back({direction, buttons});
        };
        auto tap = [&](int direction, Button buttons = Button::None, uint32_t gap = 1) {
            queue.push_back({direction, buttons});
            for (uint32_t i = 0; i < gap; ++i) queue.push_back({5, Button::None});
        };
        auto attack_button = [](unsigned mask) {
            Button b = Button::None;
            if (mask & 1u) b |= Button::X; // LP
            if (mask & 2u) b |= Button::Y; // RP
            if (mask & 4u) b |= Button::A; // LK
            if (mask & 8u) b |= Button::B; // RK
            return b;
        };
        int target = -1;
        int64_t target_d2 = (int64_t)1 << 40;
        for (unsigned i = 0; i < 2u; ++i) {
            if (s.slot[i] < 4 || s.slot[i] > 6 || s.enemy_health[i] <= 0) continue;
            const int64_t dx = (int64_t)s.enemy_x[i] - s.player_x;
            const int64_t dz = (int64_t)s.enemy_z[i] - s.player_z;
            const int64_t d2 = dx * dx + dz * dz;
            if (d2 < target_d2) { target_d2 = d2; target = static_cast<int>(i); }
        }
        if (target < 0 && s.state == 0) {
            queue.clear(); queue_at = 0;
            g_pad_bot_forward = Button::Right; g_pad_bot_back = Button::Left;
            return Button::Right;
        }
        if (target >= 0) {
            g_pad_bot_forward = s.enemy_screen_x[target] > s.player_screen_x ? Button::Right : Button::Left;
            g_pad_bot_back = g_pad_bot_forward == Button::Right ? Button::Left : Button::Right;
        }
        if (queue_at >= queue.size()) {
            queue.clear(); queue_at = 0;
            if ((s.player_gstate & 4) != 0) {
                const uint32_t choice = random(100);
                if (choice < 40) {
                    const uint32_t n = 2 + random(5);
                    for (uint32_t i = 0; i < n; ++i) tap(5, attack_button(1u << random(4)), 1 + random(3));
                } else if (choice < 60) {
                    tap(random(2) ? 8 : 2, Button::None, 2 + random(7));
                } else if (choice < 80) {
                    tap(5, attack_button((random(2) ? 4u : 8u) | (random(3) == 0 ? 12u : 0u)), 5 + random(11));
                } else {
                    hold(random(3) == 0 ? 6 : (random(2) ? 4 : 5), 5 + random(21));
                }
            } else {
                const bool opp_attacking = (s.enemy_attack_alert[0] != 0 && s.slot[0] >= 4 && s.slot[0] <= 6) ||
                                           (s.enemy_attack_alert[1] != 0 && s.slot[1] >= 4 && s.slot[1] <= 6);
                if (opp_attacking && s.player_distance < 0x900 && random(100) < 35) {
                    static const int guards[3] = {4, 4, 1};
                    hold(guards[random(3)], 6 + random(15));
                } else if (s.player_distance > 0xB00 && random(100) < 70) {
                    if (random(100) < 30) {
                        tap(6); tap(6, Button::None, 0); hold(6, 4 + random(13));
                    } else {
                        hold(6, 8 + random(23));
                    }
                } else {
                    const uint32_t choice = random(100);
                    if (choice < 45) {
                        static const int directions[11] = {5, 5, 5, 6, 3, 2, 1, 4, 9, 8, 7};
                        static const uint32_t lengths[5] = {1, 1, 1, 2, 3};
                        uint32_t n = lengths[random(5)];
                        if (random(5) == 0) n = 4;
                        for (uint32_t i = 0; i < n; ++i) {
                            static const unsigned single[4] = {1, 2, 4, 8};
                            static const unsigned sets[11] = {1, 2, 4, 8, 3, 12, 5, 10, 9, 6, 15};
                            const unsigned mask = random(100) < 70 ? single[random(4)] : sets[random(11)];
                            tap(directions[random(11)], attack_button(mask), 2 + random(13));
                        }
                    } else if (choice < 55) {
                        static const int motions[7][7] = {{2,3,6},{2,1,4},{6,2,3},{4,6},{6,6},{2,2},{4,1,2,3,6}};
                        static const unsigned lengths[7] = {3,3,3,2,2,2,5};
                        const unsigned m = random(7);
                        for (unsigned i = 0; i < lengths[m]; ++i) tap(motions[m][i], Button::None, 0);
                        static const unsigned single[4] = {1, 2, 4, 8};
                        tap(motions[m][lengths[m]-1], attack_button(single[random(4)]), 3 + random(10));
                    } else if (choice < 62) {
                        tap(random(2) ? 6 : 5, attack_button(random(2) ? 5u : 10u), 10 + random(21));
                    } else if (choice < 70) {
                        tap(random(2) ? 8 : 2, Button::None, 3 + random(10));
                    } else if (choice < 76) {
                        static const int jumps[3] = {7,8,9};
                        static const unsigned attacks[5] = {0,0,4,8,1};
                        hold(jumps[random(3)], 3 + random(18), attack_button(attacks[random(5)]));
                    } else if (choice < 82) {
                        tap(4); tap(4, Button::None, 0); hold(4, 4 + random(9));
                    } else if (choice < 90) {
                        static const int crouches[3] = {2,1,3};
                        hold(crouches[random(3)], 5 + random(21));
                    } else {
                        static const int walks[3] = {5,6,4};
                        hold(walks[random(3)], 3 + random(18));
                    }
                }
            }
        }
        const GeneralStep step = queue[queue_at++];
        Button b = step.buttons;
        if (step.direction == 1 || step.direction == 2 || step.direction == 3) b |= Button::Down;
        if (step.direction == 7 || step.direction == 8 || step.direction == 9) b |= Button::Up;
        if (step.direction == 1 || step.direction == 4 || step.direction == 7) b |= g_pad_bot_back;
        if (step.direction == 3 || step.direction == 6 || step.direction == 9) b |= g_pad_bot_forward;
        if ((step.buttons & (Button::X | Button::Y | Button::A | Button::B)) != Button::None) ++g_pad_bot_attacks;
        return b;
    }
    // PROBE_BOT_SIMPLE: stand and mash. A wave's enemies walk to the player,
    // so the level clock is spent on hits instead of on crossing the corridor.
    {
        static int simple = -1;
        if (simple < 0) {
            const char* e = std::getenv("PROBE_BOT_SIMPLE");
            simple = (e != nullptr && *e != '\0') ? (*e - '0') : 0;
        }
        if (simple) {
            int target = -1, td = 0x7fffffff;
            for (unsigned i = 0; i < 2u; ++i) {
                if (s.slot[i] < 4 || s.slot[i] > 6 || s.enemy_health[i] <= 0) continue;
                const int d = bot_abs(s.enemy_x[i] - s.player_x);
                if (d < td) { td = d; target = static_cast<int>(i); }
            }
            if (target < 0) {
                // No live enemy: the level runs toward +x, which is Right
                // unless the player has been turned around by the pad mirroring.
                g_pad_bot_forward = Button::Right; g_pad_bot_back = Button::Left;
                return Button::Right;
            }
            g_pad_bot_forward = s.enemy_screen_x[target] > s.player_screen_x ? Button::Right : Button::Left;
            g_pad_bot_back = g_pad_bot_forward == Button::Right ? Button::Left : Button::Right;
            if (simple == 4) {
                // Approach and jab: line up the depth by tapping, walk in
                // until the jab reaches (it connected from 1126 units), then
                // press X two fields on, two off.
                const int adx = s.enemy_x[target] - s.player_x;
                const int adz = s.enemy_z[target] - s.player_z;
                Button b = Button::None;
                if (bot_abs(adz) > 350 && (frame % 12u) < 6u) b |= adz > 0 ? Button::Up : Button::Down;
                if (bot_abs(adx) > 1000) {
                    b |= adx > 0 ? g_pad_bot_forward : g_pad_bot_back;
                } else if (bot_abs(adz) <= 350 || bot_abs(adz) <= 700) {
                    if ((frame % 4u) < 2u) b |= Button::X;
                }
                return b;
            }
            if (simple == 3) {
                // Turtle and poke: hold back through the enemy's swing, then
                // step in with every attack while it recovers.
                const int sdx = s.enemy_x[target] - s.player_x;
                if (bot_abs(sdx) > 0x1000) {
                    if (s.player_x < 200) { g_pad_bot_forward = Button::Right; g_pad_bot_back = Button::Left; }
                    return g_pad_bot_forward;
                }
                static const uint32_t gper = std::getenv("PROBE_BOT_P") ? std::atoi(std::getenv("PROBE_BOT_P")) : 24;
                static const uint32_t ggrd = std::getenv("PROBE_BOT_G") ? std::atoi(std::getenv("PROBE_BOT_G")) : 14;
                Button zb = Button::None;
                {
                    int zt = s.enemy_z[target];
                    if (zt > 2200) zt = 2200;
                    if (zt < -2200) zt = -2200;
                    const int zd = zt - s.player_z;
                    if (std::getenv("PROBE_BOT_Z") && bot_abs(zd) > 300 && (frame % 12u) < 6u)
                        zb = zd > 0 ? Button::Up : Button::Down;
                }
                if (frame % gper < ggrd) return g_pad_bot_back | zb;
                Button b = zb;
                if (sdx > 0x900) b |= g_pad_bot_forward;
                else if (sdx < -0x900) b |= g_pad_bot_back;
                const uint32_t ph = (frame >> 1) % 4u;
                if ((frame & 1u) == 0u) {
                    if (ph == 0u) b |= Button::X;
                    else if (ph == 1u) b |= Button::Y;
                    else if (ph == 2u) b |= Button::A;
                    else b |= Button::B;
                }
                return b;
            }
            if (simple == 2) {
                // PROBE_BOT_SIMPLE=2: guard only, to measure whether holding
                // back actually reduces the damage a wave deals.
                return g_pad_bot_back;
            }
            const int dx = s.enemy_x[target] - s.player_x;
            const int dz = s.enemy_z[target] - s.player_z;
            Button b = Button::None;
            // A wave's enemies hold their distance and give it back at the
            // player's own walking speed, so the only way to land a hit is to
            // strike while stepping in. The depth is tapped first: a whiffed
            // attack in the wrong band costs the whole level clock.
            if (bot_abs(dz) > 0x500) {
                // A direction held flat does not side-step: the pad has to see
                // press-release-press, so the depth is tapped.
                if (frame % 12u < 6u) b = dz > 0 ? Button::Up : Button::Down;
            } else if (s.player_health < (80 << 16) && frame % 24u < 12u) {
                // Guard between strikes: holding back is the only damage
                // reduction the pad has, and a hurt player cannot trade.
                b = dx > 0 ? g_pad_bot_back : g_pad_bot_forward;
            } else if (bot_abs(dx) > 0x900 && s.player_health < (40 << 16)) {
                // Cornered and hurt: give ground rather than walk into the
                // second enemy's arc.
                b = dx > 0 ? g_pad_bot_back : g_pad_bot_forward;
            } else {
                // Hold the line during a wave: walking into a fresh spawn
                // trades the level clock for a hit from both sides. Close only
                // when the wave is still far off.
                if (dx > 0x1400) b |= g_pad_bot_forward;
                else if (dx < -0x1400) b |= g_pad_bot_back;
                // Every button in turn: the four attacks differ in reach and
                // damage, and the level clock is too short to find out which
                // one the wave needs by trying one at a time.
                const uint32_t ph = (frame >> 1) % 4u;
                if ((frame & 1u) == 0u) {
                    if (ph == 0u) b |= Button::X;
                    else if (ph == 1u) b |= Button::Y;
                    else if (ph == 2u) b |= Button::A;
                    else b |= Button::B;
                }
            }
            if (g_pad_bot_log != nullptr && (b & Button::X) != Button::None) {
                std::fprintf(g_pad_bot_log, "SATT frame=%u dx=%d dz=%d\n", frame, dx, dz);
            }
            return b;
        }
    }
    if (g_pad_bot_previous_health >= 0 && s.player_health + 0x10000 <= g_pad_bot_previous_health) {
        // The player just took a hit: its recovery frames are a free hit for
        // the enemy, so stand off and guard (back is away from the enemy).
        if (std::getenv("PROBE_BOT_NO_HIT_GUARD") == nullptr) {
            g_pad_bot_guard_until = frame + 10u;
        }
    }
    g_pad_bot_previous_health = s.player_health;
    if (frame < g_pad_bot_guard_until) {
        ++g_pad_bot_guards;
        return g_pad_bot_back;
    }
    // PROBE_BOT_DUEL: a dedicated boss policy. The duel is a normal 1v1 in
    // which the boss keeps its distance and pokes; the wave policy spends the
    // level's bonus time chasing it. A forward, forward + button dash closes
    // to the slide's 500 units (moves.md "Displacement and slides") so the
    // following jabs land instead of whiffing at 2,000 units.
    if (s.state == 9 && std::getenv("PROBE_BOT_DUEL") != nullptr) {
        const char* mode = std::getenv("PROBE_BOT_DUEL");
        const bool world = std::getenv("PROBE_BOT_DUEL_DIR") == nullptr ||
                           *std::getenv("PROBE_BOT_DUEL_DIR") != 'F';
        const int dx = s.enemy_x[0] - s.player_x;
        Button fwd = world ? (dx >= 0 ? Button::Right : Button::Left)
                           : (s.enemy_screen_x[0] > s.player_screen_x ? Button::Right : Button::Left);
        Button back = fwd == Button::Right ? Button::Left : Button::Right;
        Button key = Button::Y;
        if (std::getenv("PROBE_BOT_DUEL_KEYS") != nullptr) {
            const char* k = std::getenv("PROBE_BOT_DUEL_KEYS");
            key = Button::None;
            for (; *k != '\0'; ++k) {
                if (*k == 'X') key |= Button::X;
                if (*k == 'Y') key |= Button::Y;
                if (*k == 'A') key |= Button::A;
                if (*k == 'B') key |= Button::B;
            }
            if (key == Button::None) key = Button::Y;
        }
        const int range = std::getenv("PROBE_BOT_DUEL_RANGE") != nullptr
                              ? std::atoi(std::getenv("PROBE_BOT_DUEL_RANGE"))
                              : 900;
        if (g_pad_bot_log != nullptr && std::getenv("PROBE_BOT_DUEL_TRACE") != nullptr) {
            std::fprintf(g_pad_bot_log,
                         "DT frame=%u hp=%d ehp=%d pdx=%d pdz=%d bpose=%d bfirst=%d blast=%d "
                         "bgstate=%08X balert=%d bguard=%d pgstate=%08X palert=%d pdist=%d "
                         "bvm=%d bchar=%d\n",
                         frame, s.player_health >> 16, s.enemy_health[0] >> 16, dx,
                         s.enemy_z[0] - s.player_z, s.enemy_pose[0], s.enemy_active_first[0],
                         s.enemy_active_last[0], s.enemy_gstate[0], s.enemy_attack_alert[0],
                         s.enemy_guard[0], s.player_gstate, s.player_attack_alert,
                         s.player_distance, s.enemy_vm_slot[0], s.player_character);
        }
        if (g_pad_bot_log != nullptr && (frame % 30u) == 0u) {
            std::fprintf(g_pad_bot_log,
                         "DUELB frame=%u mode=%s hp=%d ehp=%d dx=%d dz=%d px=%d pz=%d ex=%d ez=%d\n",
                         frame, mode, s.player_health >> 16, s.enemy_health[0] >> 16, dx,
                         s.enemy_z[0] - s.player_z, s.player_x, s.player_z, s.enemy_x[0],
                         s.enemy_z[0]);
        }
        // PROBE_BOT_DUEL_GUARD: block the boss's swings instead of trading
        // into them. The boss's move record carries its active window; hold
        // back from the first pose frame, as the wave policy does.
        static const int duel_guard = std::getenv("PROBE_BOT_DUEL_GUARD") != nullptr
                                          ? std::atoi(std::getenv("PROBE_BOT_DUEL_GUARD"))
                                          : 0;
        if (duel_guard > 0 && bot_abs(dx) < duel_guard && s.enemy_active_last[0] > 0 &&
            s.enemy_active_last[0] >= s.enemy_active_first[0] && s.enemy_pose[0] >= 1 &&
            s.enemy_pose[0] <= s.enemy_active_last[0]) {
            ++g_pad_bot_guards;
            return back;
        }
        if (std::strcmp(mode, "DASH") == 0 && bot_abs(dx) > range) {
            const uint32_t ph = frame % 4u;
            ++g_pad_bot_advances;
            if (ph == 0u) return fwd;
            if (ph == 1u) {
                ++g_pad_bot_attacks;
                return fwd | key;
            }
            return Button::None;
        }
        if (bot_abs(dx) > range) {
            ++g_pad_bot_advances;
            return fwd;
        }
        // In range: attack, and keep the gap closed between swings.
        const uint32_t ph = frame % 5u;
        if (ph < 2u) {
            ++g_pad_bot_attacks;
            return key;
        }
        if (ph == 2u && bot_abs(dx) > range - 250) return fwd;
        (void)back;
        return Button::None;
    }
    if (s.state == 9 && std::getenv("PROBE_BOT_DUEL_OLD") != nullptr) {
        // The level's boss duel: one real fighter, the health carried out of the
        // wave section, and no second enemy to hide behind. The engine turns the
        // player to face the opponent, so the pad only closes the gap and jabs;
        // a direction held while the attack is pressed makes a slower move.
        if (s.slot[0] < 4 || s.slot[0] > 6 || s.enemy_health[0] <= 0) {
            return Button::None;
        }
        const int bdx = s.enemy_x[0] - s.player_x;
        g_pad_bot_forward = s.enemy_screen_x[0] > s.player_screen_x ? Button::Right : Button::Left;
        g_pad_bot_back = g_pad_bot_forward == Button::Right ? Button::Left : Button::Right;
        const uint32_t cycle = frame % 16u;
        Button b = Button::None;
        if (bot_abs(bdx) > 0x384) {
            if (cycle < 8u) b |= g_pad_bot_forward;
        } else if (cycle < 4u) {
            ++g_pad_bot_guards;
            b |= g_pad_bot_back;
        } else if (cycle >= 8u && cycle < 12u) {
            ++g_pad_bot_attacks;
            b |= Button::X;
        }
        if (g_pad_bot_log != nullptr && (frame % 30u) == 0u) {
            std::fprintf(g_pad_bot_log, "DUEL frame=%u dx=%d dz=%d hp=%d ehp=%d\n", frame, bdx,
                         s.enemy_z[0] - s.player_z, s.player_health >> 16, s.enemy_health[0] >> 16);
        }
        return b;
    }
    // ---- PROBE_BOT_TAS: guard the swing, punish the recovery ----
    // The enemy's own move record carries its active window (+0x29/+0x2A of
    // vm.move) and the pose frame (+0x42). Holding back from the first pose
    // frame of an attack move blocks it; the frames after the last active one
    // are free hits. This is the policy a human uses, written out frame by
    // frame: it does not read anything the pad cannot see, it only reacts a
    // frame earlier than a person could.
    if (std::getenv("PROBE_BOT_TAS") != nullptr) {
        static const uint32_t tas_run_tap = std::getenv("PROBE_BOT_RUN_TAP") != nullptr
                                                ? (uint32_t)std::atoi(std::getenv("PROBE_BOT_RUN_TAP"))
                                                : 16u;
        const bool tas_gap = tas_run_tap != 0u && (frame % tas_run_tap) >= tas_run_tap - 2u;
        // Between gates the corridor rewards distance, not kills: the script's
        // spawns stand off to +/-1,100 in depth and cannot catch a player who
        // runs down the middle, and only a gate's kills are counted anyway.
        // So walk the centre line forward and leave them behind.
        static const bool tas_gate_only = std::getenv("PROBE_BOT_GATE_ONLY") != nullptr;
        if (tas_gate_only && s.state != 1) {
            Button b = Button::None;
            if (s.player_z > 150) b |= Button::Down;
            else if (s.player_z < -150) b |= Button::Up;
            if (!tas_gap) b |= Button::Right;
            ++g_pad_bot_advances;
            return b;
        }
        int target = -1, ahead = -1;
        int64_t target_reach2 = (int64_t)1 << 40, ahead_reach2 = (int64_t)1 << 40;
        for (unsigned i = 0; i < 2u; ++i) {
            if (s.slot[i] < 4 || s.slot[i] > 6 || s.enemy_health[i] <= 0) continue;
            const int64_t dx = (int64_t)s.enemy_x[i] - s.player_x;
            const int64_t dz = (int64_t)s.enemy_z[i] - s.player_z;
            const int64_t reach2 = dx * dx + dz * dz;
            if (reach2 < target_reach2) {
                target_reach2 = reach2;
                target = static_cast<int>(i);
            }
            if (dx > -600 && reach2 < ahead_reach2) {
                ahead_reach2 = reach2;
                ahead = static_cast<int>(i);
            }
        }
        // Prefer the wave ahead of the camera: chasing an enemy passed earlier
        // gives the scroll back. Only when the gate has nothing ahead (level 1
        // records 67/70 spawn the wave at cam-5000) is the one behind the
        // nearest target, and then the camera is frozen and it is safe to walk
        // back to meet it.
        static uint32_t last_ahead_frame = 0u;
        if (ahead >= 0) last_ahead_frame = frame;
        static const bool tas_face = std::getenv("PROBE_BOT_TAS_FACE") != nullptr;
        if (ahead >= 0 && !tas_face) target = ahead;
        if (target < 0) {
            g_pad_bot_forward = Button::Right;
            g_pad_bot_back = Button::Left;
            ++g_pad_bot_advances;
            return tas_gap ? Button::None : Button::Right;
        }
        if (!tas_face) {
            const int behind = s.enemy_x[target] - s.player_x;
            if (behind < -1200) {
                // The only live enemy is behind the camera. Facing it, RIGHT
                // is the pad direction that walks toward it.
                g_pad_bot_forward = Button::Right;
                g_pad_bot_back = Button::Left;
                static const bool tas_behind = std::getenv("PROBE_BOT_TAS_BEHIND") != nullptr;
                static const uint32_t tas_behind_wait = std::getenv("PROBE_BOT_TAS_BEHIND_WAIT") != nullptr
                                                           ? (uint32_t)std::atoi(std::getenv("PROBE_BOT_TAS_BEHIND_WAIT"))
                                                           : 90u;
                static const int tas_behind_from = std::getenv("PROBE_BOT_TAS_BEHIND_FROM") != nullptr
                                                       ? std::atoi(std::getenv("PROBE_BOT_TAS_BEHIND_FROM"))
                                                       : 0x7FFFFFFF;
                if (s.state == 1 && tas_behind &&
                    (frame - last_ahead_frame > tas_behind_wait || s.camera_x >= tas_behind_from)) {
                    // A gate locks the camera, so the scroll cannot be lost:
                    // walk back and meet the wave instead of waiting at a line
                    // it will never reach.
                    ++g_pad_bot_advances;
                    return tas_gap ? Button::None : Button::Right;
                }
                // Between gates the scroll is the goal: hold the forward line.
                if (s.player_x < s.camera_x + 1500) {
                    ++g_pad_bot_advances;
                    return tas_gap ? Button::None : Button::Right;
                }
                return Button::None;
            }
        }
        if (tas_face) {
            // The engine turns the player to face the enemy its own targeting
            // rules chose, and RIGHT is the pad's forward: it always walks
            // toward that enemy, whichever side of the corridor it is on.
            g_pad_bot_forward = Button::Right;
            g_pad_bot_back = Button::Left;
        } else {
            g_pad_bot_forward = s.enemy_screen_x[target] > s.player_screen_x ? Button::Right : Button::Left;
            g_pad_bot_back = g_pad_bot_forward == Button::Right ? Button::Left : Button::Right;
        }
        const int dx = s.enemy_x[target] - s.player_x;
        const int dz = s.enemy_z[target] - s.player_z;
        const int pose = s.enemy_pose[target];
        if (s.state == 9 && g_pad_bot_log != nullptr && (frame % 30u) == 0u) {
            std::fprintf(g_pad_bot_log,
                         "DUELT frame=%u hp=%d ehp=%d px=%d pz=%d ex=%d ez=%d dx=%d dz=%d "
                         "epose=%d first=%d last=%d dist=%d\n",
                         frame, s.player_health >> 16, s.enemy_health[0] >> 16, s.player_x,
                         s.player_z, s.enemy_x[0], s.enemy_z[0], dx, dz, s.enemy_pose[0],
                         s.enemy_active_first[0], s.enemy_active_last[0], s.player_distance);
        }
        const int first = s.enemy_active_first[target];
        const int last = s.enemy_active_last[target];
        if (g_pad_bot_log != nullptr && s.level == 1 && s.camera_x > 4050 && (frame % 8u) == 0u) {
            std::fprintf(g_pad_bot_log,
                         "DBGL2 frame=%u cam=%d px=%d pz=%d target=%d dx=%d dz=%d "
                         "ehp0=%d ehp1=%d ex0=%d ez0=%d ex1=%d ez1=%d\n",
                         frame, s.camera_x, s.player_x, s.player_z, target, dx, dz,
                         s.enemy_health[0] >> 16, s.enemy_health[1] >> 16,
                         s.enemy_x[0], s.enemy_z[0], s.enemy_x[1], s.enemy_z[1]);
        }
        static const int tas_z = std::getenv("PROBE_BOT_TAS_Z") != nullptr
                                     ? std::atoi(std::getenv("PROBE_BOT_TAS_Z"))
                                     : 260;
        static const int tas_range = std::getenv("PROBE_BOT_TAS_RANGE") != nullptr
                                         ? std::atoi(std::getenv("PROBE_BOT_TAS_RANGE"))
                                         : 1150;
        static const int tas_guard = std::getenv("PROBE_BOT_TAS_GUARD") != nullptr
                                         ? std::atoi(std::getenv("PROBE_BOT_TAS_GUARD"))
                                         : 2200;
        // A move with a real active window is an attack. Its startup is guarded
        // from the first pose frame; a move with no active window (a walk, a
        // stance) is ignored and is free to hit.
        const bool is_attack = last > 0 && last < 120 && last >= first && first >= 0;
        const bool in_startup = is_attack && pose >= 1 && pose <= last;
        if (in_startup && bot_abs(dx) < tas_guard && bot_abs(dz) < 700) {
            ++g_pad_bot_guards;
            return g_pad_bot_back;
        }
        // PROBE_BOT_TAS_NOZ: attacks track the opponent in depth (the move
        // engine's slides move the root in x and z), so an enemy that stands
        // off in z is still reachable. Standing still to "align" z with the
        // pad is what deadlocked the last behind wave of gate 3: the player
        // held a direction that does not move in z at all and never attacked.
        static const bool tas_noz = std::getenv("PROBE_BOT_TAS_NOZ") != nullptr;
        if (!tas_noz && bot_abs(dz) > tas_z && bot_abs(dx) > tas_range) {
            // Too far in x to jab; walk toward the enemy. Up/Down alone does
            // not move in z, so only nudge depth while closing x.
            Button b = Button::None;
            if ((frame % 6u) < 3u) b |= dz > 0 ? Button::Up : Button::Down;
            ++g_pad_bot_advances;
            if (!tas_gap) b |= g_pad_bot_forward;
            return b;
        }
        // Clamp detection every frame: holding forward while the player does not
        // advance means the camera is locked at a gate and the player is against
        // its wall (game levels 2+). Walking closer is futile there.
        if (bot_abs(s.player_x - g_pad_bot_stuck_x) < 24) {
            if (g_pad_bot_stuck < 0xFFFEu) ++g_pad_bot_stuck;
        } else {
            g_pad_bot_stuck = 0;
            g_pad_bot_stuck_x = s.player_x;
        }
        const bool clamped = g_pad_bot_stuck > 24u;

        // A forward, forward + button dash slides up to 0xA0C units toward the
        // opponent in x and z (moves.md "Slides"), closing a gap a walk cannot
        // when the clamp stops walking. Only used while clamped and the enemy is
        // still beyond jab reach, so level 1's neutral-jab clears are unaffected.
        static const bool tas_dash = std::getenv("PROBE_BOT_TAS_DASH") != nullptr;
        static const char* tas_dash_key = std::getenv("PROBE_BOT_TAS_DASH_KEY") != nullptr
                                              ? std::getenv("PROBE_BOT_TAS_DASH_KEY")
                                              : "Y";
        auto clamped_dash = [&]() -> Button {
            const uint32_t ph = frame % 12u;
            if (ph == 0u) return g_pad_bot_forward;
            if (ph == 2u) {
                ++g_pad_bot_attacks;
                Button b = Button::None;
                for (const char* c = tas_dash_key; *c != '\0'; ++c) {
                    if (*c == 'X') b |= Button::X;
                    if (*c == 'Y') b |= Button::Y;
                    if (*c == 'A') b |= Button::A;
                    if (*c == 'B') b |= Button::B;
                }
                return g_pad_bot_forward | b;
            }
            return Button::None;
        };

        if (bot_abs(dx) > tas_range) {
            // Game levels 2+ gate locks park enemies on the far wall (dx large),
            // unlike level 1 whose gate-lock enemies come to the player (dx=0).
            // Dash (forward + button) closes the gap; walking alone drains the
            // timer. Level 1 is unaffected (dx=0 at its gate locks).
            if (s.level >= 1 && tas_dash && bot_abs(dx) > 900) {
                // Game levels 2+ gate locks park enemies on the far wall;
                // the f,f+button dash slide closes the gap the clamp stops
                // walking. Level 1 unaffected (dx=0 at its locks).
                const uint32_t ph = frame % 12u;
                if (ph == 0u) return g_pad_bot_forward;
                if (ph == 2u) {
                    ++g_pad_bot_attacks;
                    Button b = Button::None;
                    for (const char* c = tas_dash_key; *c != '\0'; ++c) {
                        if (*c == 'X') b |= Button::X;
                        if (*c == 'Y') b |= Button::Y;
                        if (*c == 'A') b |= Button::A;
                        if (*c == 'B') b |= Button::B;
                    }
                    return g_pad_bot_forward | b;
                }
                return Button::None;
            }
            if (clamped) return Button::None;
            ++g_pad_bot_advances;
            // g_pad_bot_forward is the pad direction that closes the gap on
            // screen, so it is correct on both sides of the camera.
            if (!tas_gap) return g_pad_bot_forward;
            return Button::None;
        }
        g_pad_bot_stuck_x = s.player_x;
        // Close to the target in x but far in z: a neutral jab whiffs on depth.
        // Dash (forward + button) to z-align, then the jab phase below lands.
        static const int z_reach = std::getenv("PROBE_BOT_TAS_ZREACH") != nullptr
                                       ? std::atoi(std::getenv("PROBE_BOT_TAS_ZREACH"))
                                       : 744;
        if (s.level >= 1 && bot_abs(dz) > z_reach) {
            static const char* zr_keys = std::getenv("PROBE_BOT_TAS_ZR_KEYS") != nullptr
                                             ? std::getenv("PROBE_BOT_TAS_ZR_KEYS")
                                             : "Y";
            // Continuous depth dash-attack: hold the depth direction (Down
            // closes -z, Up +z) + button every frame. The dash slide closes z
            // by min(distance-500, 0xA0C), landing in jab range where a
            // neutral jab whiffs (dz ~ +/-1600 at gate locks). L2+ only.
            ++g_pad_bot_attacks;
            Button b = (dz < 0 ? Button::Down : Button::Up);
            for (const char* c = zr_keys; *c != '\0'; ++c) {
                if (*c == 'X') b |= Button::X;
                if (*c == 'Y') b |= Button::Y;
                if (*c == 'A') b |= Button::A;
                if (*c == 'B') b |= Button::B;
            }
            return b;
        }
        static const uint32_t tas_period = std::getenv("PROBE_BOT_PERIOD") != nullptr
                                               ? (uint32_t)std::atoi(std::getenv("PROBE_BOT_PERIOD"))
                                               : 8u;
        static const uint32_t tas_on = std::getenv("PROBE_BOT_ON") != nullptr
                                           ? (uint32_t)std::atoi(std::getenv("PROBE_BOT_ON"))
                                           : 2u;
        static const char* tas_keys = std::getenv("PROBE_BOT_KEYS") != nullptr
                                          ? std::getenv("PROBE_BOT_KEYS")
                                          : "Y";
        // PROBE_BOT_TAS_MOTION: the attack is the forward, forward + button
        // dash move instead of the neutral one. The dashing moves slide the
        // player up to 0xA0C units toward the opponent (moves.md "Slides"),
        // which is the only way to reach a wave that stands on its own wall.
        static const bool tas_motion = std::getenv("PROBE_BOT_TAS_MOTION") != nullptr;
        if (tas_motion) {
            Button b = Button::None;
            for (const char* c = tas_keys; *c != '\0'; ++c) {
                if (*c == 'X') b |= Button::X;
                if (*c == 'Y') b |= Button::Y;
                if (*c == 'A') b |= Button::A;
                if (*c == 'B') b |= Button::B;
            }
            const uint32_t ph = frame % tas_period;
            if (ph == 0u) return g_pad_bot_forward;
            if (ph == 2u) {
                ++g_pad_bot_attacks;
                return g_pad_bot_forward | b;
            }
            return Button::None;
        }
        if ((frame % tas_period) < tas_on) {
            Button b = Button::None;
            ++g_pad_bot_attacks;
            for (const char* c = tas_keys; *c != '\0'; ++c) {
                if (*c == 'X') b |= Button::X;
                if (*c == 'Y') b |= Button::Y;
                if (*c == 'A') b |= Button::A;
                if (*c == 'B') b |= Button::B;
            }
            // Game levels 2+ use the dash attack (forward + button): it slides
            // toward the opponent and its hitbox connects where a neutral jab
            // whiffs on the far-wall gate-lock enemies. Level 1 keeps the
            // neutral jab (verified clear).
            if (s.level >= 1) b |= g_pad_bot_forward;
            return b;
        }
        // Between presses hold the ground: walking in is what put the player
        // inside the enemy's swing. Only a target that has drifted out of jab
        // reach is followed. Game levels 2+ gate-lock enemies stay out of jab
        // reach, so close x until in range; level 1's enemies come to the
        // player (dx=0 at locks), so holding ground there is fine.
        static const int jab_reach = 700;
        if (bot_abs(dx) > (s.level >= 1 ? jab_reach : tas_range - 150)) return g_pad_bot_forward;
        return Button::None;
    }
    // ---- PROBE_BOT_RUSH: the corridor plan the level's script rewards ----
    // A gate asks for one kill and the spawn stands 5,000 units ahead of the
    // camera at a depth of +/-1,100. Standing still while it walks in is what
    // spends the clock: run at it, line the depth up on the way, kill it and
    // keep going. Enemies behind are left alone; they cannot pass the player.
    if (std::getenv("PROBE_BOT_RUSH") != nullptr) {
        int target = -1;
        int64_t target_reach2 = (int64_t)1 << 40;
        for (unsigned i = 0; i < 2u; ++i) {
            if (s.slot[i] < 4 || s.slot[i] > 6 || s.enemy_health[i] <= 0) continue;
            const int64_t dx = (int64_t)s.enemy_x[i] - s.player_x;
            if (dx < -500) continue; // behind: it follows, and turning back costs the level
            const int64_t dz = (int64_t)s.enemy_z[i] - s.player_z;
            const int64_t reach2 = dx * dx + dz * dz;
            if (reach2 < target_reach2) {
                target_reach2 = reach2;
                target = static_cast<int>(i);
            }
        }
        static const uint32_t run_tap = std::getenv("PROBE_BOT_RUN_TAP") != nullptr
                                            ? (uint32_t)std::atoi(std::getenv("PROBE_BOT_RUN_TAP"))
                                            : 16u;
        // A direction held from a standstill walks; press, release, press is the
        // run. The two neutral fields release the horizontal only, so a depth
        // correction can keep holding through the run.
        const bool tap_gap = run_tap != 0u && (frame % run_tap) >= run_tap - 2u;
        if (target < 0) {
            g_pad_bot_forward = Button::Right;
            g_pad_bot_back = Button::Left;
            ++g_pad_bot_advances;
            return tap_gap ? Button::None : Button::Right;
        }
        g_pad_bot_forward = s.enemy_screen_x[target] > s.player_screen_x ? Button::Right : Button::Left;
        g_pad_bot_back = g_pad_bot_forward == Button::Right ? Button::Left : Button::Right;
        const int dx = s.enemy_x[target] - s.player_x;
        const int dz = s.enemy_z[target] - s.player_z;
        static const int rush_z = std::getenv("PROBE_BOT_RUSH_Z") != nullptr
                                      ? std::atoi(std::getenv("PROBE_BOT_RUSH_Z"))
                                      : 150;
        static const int rush_reach = std::getenv("PROBE_BOT_RUSH_REACH") != nullptr
                                          ? std::atoi(std::getenv("PROBE_BOT_RUSH_REACH"))
                                          : 1850;
        Button b = Button::None;
        // The enemy holds its distance and does not come to the player's
        // depth, so the depth has to be closed here. A direction held flat
        // walks (and pins z at the arena edge); press-release-press is the
        // sidestep, which covers ~35 units a field in bursts.
        if (bot_abs(dz) > rush_z) {
            if ((frame % 6u) < 2u) b |= dz > 0 ? Button::Up : Button::Down;
            if (bot_abs(dx) > rush_reach) {
                ++g_pad_bot_advances;
                if (!tap_gap) b |= g_pad_bot_forward;
            }
            return b;
        }
        if (bot_abs(dx) > rush_reach) {
            ++g_pad_bot_advances;
            if (!tap_gap) b |= g_pad_bot_forward;
            return b;
        }
        static const uint32_t period = std::getenv("PROBE_BOT_PERIOD") != nullptr
                                           ? (uint32_t)std::atoi(std::getenv("PROBE_BOT_PERIOD"))
                                           : 6u;
        static const uint32_t on = std::getenv("PROBE_BOT_ON") != nullptr
                                       ? (uint32_t)std::atoi(std::getenv("PROBE_BOT_ON"))
                                       : 4u;
        static const char* rush_keys = std::getenv("PROBE_BOT_KEYS") != nullptr
                                          ? std::getenv("PROBE_BOT_KEYS")
                                          : "Y";
        if ((frame % period) < on) {
            ++g_pad_bot_attacks;
            for (const char* c = rush_keys; *c != '\0'; ++c) {
                if (*c == 'X') b |= Button::X;
                if (*c == 'Y') b |= Button::Y;
                if (*c == 'A') b |= Button::A;
                if (*c == 'B') b |= Button::B;
            }
        } else if (dx > 200) {
            // The hit knocks the target back; walk the gap up between presses.
            b |= g_pad_bot_forward;
        }
        return b;
    }
    // ---- the level's own script is the plan ---------------------------
    // The runner spends its time in one of two states. State 0 scrolls the
    // camera freely: the level advances only while the player runs to the
    // right, and everything already spawned can be left behind. State 1 is a
    // kill gate (script command 3): it ends when the number of enemies it
    // asks for is dead. Fighting every spawn is what spent the level clock.
    bool scroll_enemy = false;
    for (unsigned i = 0; i < 2u; ++i) {
        if (s.slot[i] >= 4 && s.slot[i] <= 6 && s.enemy_health[i] > 0) scroll_enemy = true;
    }
    static const bool fight_scroll = std::getenv("PROBE_BOT_FIGHT_SCROLL") != nullptr;
    if (s.state == 0 && !(fight_scroll && scroll_enemy)) {
        g_pad_bot_forward = Button::Right;
        g_pad_bot_back = Button::Left;
        ++g_pad_bot_advances;
        // forward, forward is the run. A direction held from a standstill only
        // walks, and walking is what lets the wave catch the player from
        // behind; releasing for two fields re-arms the dash.
        static const uint32_t run_period = std::getenv("PROBE_BOT_RUN_TAP") != nullptr
                                               ? (uint32_t)std::atoi(std::getenv("PROBE_BOT_RUN_TAP"))
                                               : 0u;
        if (run_period != 0u && (frame % run_period) >= run_period - 2u) {
            return Button::None;
        }
        // Attack on the run as well: a wave that is left alone hits the player
        // in the back for free, and a kill on the way adds two seconds to the
        // level's timer. PROBE_BOT_RUN_ATTACK=X/Y/A/B chooses the button.
        // Chickens on the scroll heal 50 and cost nothing to collect: the run
        // only has to be steered onto their depth on the way past.
        static const bool run_chicken = std::getenv("PROBE_BOT_CHICKEN") != nullptr;
        if (run_chicken) {
            for (unsigned i = 0; i < 2u; ++i) {
                if (s.item_state[i] != 1) {
                    continue;
                }
                const int cdx = s.item_x[i] - s.player_x;
                const int cdz = s.item_z[i] - s.player_z;
                if (cdx < -200 || cdx > 4000 || bot_abs(cdz) < 250) {
                    continue;
                }
                ++g_pad_bot_advances;
                return Button::Right | (cdz > 0 ? Button::Up : Button::Down);
            }
        }
        static const char* run_attack = std::getenv("PROBE_BOT_RUN_ATTACK");
        if (run_attack != nullptr && (frame % 6u) < 2u) {
            Button b = Button::Right;
            for (const char* c = run_attack; *c != '\0'; ++c) {
                if (*c == 'X') b |= Button::X;
                if (*c == 'Y') b |= Button::Y;
                if (*c == 'A') b |= Button::A;
                if (*c == 'B') b |= Button::B;
            }
            ++g_pad_bot_attacks;
            return b;
        }
        return Button::Right;
    }
    // PROBE_BOT_GATE_HOLD: at a kill gate only, hold a fixed set of buttons.
    // Used to measure what a swing costs guarded and unguarded.
    {
        static const char* ghold = std::getenv("PROBE_BOT_GATE_HOLD");
        if (ghold != nullptr && s.state == 1) {
            Button b = Button::None;
            for (const char* c = ghold; *c != '\0'; ++c) {
                switch (*c) {
                    case 'R': b |= Button::Right; break;
                    case 'L': b |= Button::Left; break;
                    case 'U': b |= Button::Up; break;
                    case 'D': b |= Button::Down; break;
                    case 'X': b |= Button::X; break;
                    case 'Y': b |= Button::Y; break;
                    case 'A': b |= Button::A; break;
                    case 'B': b |= Button::B; break;
                    default: break;
                }
            }
            return b;
        }
    }
    int best = -1;
    int64_t best_reach2 = (int64_t)1 << 40;
    static const bool weakest = std::getenv("PROBE_BOT_WEAKEST") != nullptr;
    // Prefer an enemy that is ahead of the player. Spawns on the far side of the
    // corridor come from behind too, and chasing those walks the player away
    // from the wall the level's own script needs it at.
    static const bool prefer_ahead = std::getenv("PROBE_BOT_PREFER_AHEAD") != nullptr;
    int best_ahead = -1;
    int64_t best_ahead_reach2 = (int64_t)1 << 40;
    int best_hp = 0x7fffffff;
    for (unsigned i = 0; i < 2u; ++i) {
        if (g_pad_bot_log != nullptr && std::getenv("PROBE_BOT_CAND") != nullptr) {
            std::fprintf(g_pad_bot_log, "CAND %u slot=%d hp=%d x=%d z=%d\n", frame, s.slot[i],
                         s.enemy_health[i] >> 16, s.enemy_x[i], s.enemy_z[i]);
        }
        if (s.slot[i] < 4 || s.slot[i] > 6 || s.enemy_health[i] <= 0) {
            continue;
        }
        const int64_t dx = (int64_t)s.enemy_x[i] - s.player_x;
        const int64_t dz = (int64_t)s.enemy_z[i] - s.player_z;
        const int64_t reach2 = dx * dx + dz * dz;
        const bool better = weakest ? (s.enemy_health[i] < best_hp ||
                                       (s.enemy_health[i] == best_hp && reach2 < best_reach2))
                                    : (reach2 < best_reach2);
        if (better) {
            best_hp = s.enemy_health[i];
            best_reach2 = reach2;
            best = static_cast<int>(i);
        }
        if (dx > -400 && reach2 < best_ahead_reach2) {
            best_ahead_reach2 = reach2;
            best_ahead = static_cast<int>(i);
        }
    }
    if (prefer_ahead && best_ahead >= 0) {
        best = best_ahead;
        best_reach2 = best_ahead_reach2;
    }
    if (best < 0) {
        // The gate has nothing to fight yet (the spawn is on its way, or both
        // slots are already empty): keep the level moving.
        g_pad_bot_forward = Button::Right;
        g_pad_bot_back = Button::Left;
        ++g_pad_bot_advances;
        return Button::Right;
    }
    // A roast chicken on the ground heals 50. It is only worth the walk when
    // the player is hurt enough that the health buys more than the clock.
    {
        int chicken = -1;
        int chicken_distance = 0x7fffffff;
        static const int chicken_range = std::getenv("PROBE_BOT_CHICKEN_RANGE") != nullptr
                                             ? std::atoi(std::getenv("PROBE_BOT_CHICKEN_RANGE"))
                                             : 1200;
        static const int chicken_health = std::getenv("PROBE_BOT_CHICKEN_HEALTH") != nullptr
                                              ? std::atoi(std::getenv("PROBE_BOT_CHICKEN_HEALTH"))
                                              : 90;
        for (unsigned i = 0; i < 2u; ++i) {
            if (s.item_state[i] != 1) {
                continue;
            }
            const int cdx = s.item_x[i] - s.player_x;
            const int cdz = s.item_z[i] - s.player_z;
            if (bot_abs(cdx) > chicken_range || bot_abs(cdz) > chicken_range) {
                continue;
            }
            const int distance = bot_abs(cdx) + bot_abs(cdz);
            if (distance < chicken_distance) {
                chicken_distance = distance;
                chicken = static_cast<int>(i);
            }
        }
        static const bool want_chicken = std::getenv("PROBE_BOT_CHICKEN") != nullptr;
        if (want_chicken && chicken >= 0 && s.player_health < (chicken_health << 16)) {
            const int cdx = s.item_x[chicken] - s.player_x;
            const int cdz = s.item_z[chicken] - s.player_z;
            Button b = Button::None;
            if (cdx > 100) {
                b |= Button::Right;
            } else if (cdx < -100) {
                b |= Button::Left;
            }
            if ((frame % 12u) < 6u) {
                if (cdz > 100) {
                    b |= Button::Up;
                } else if (cdz < -100) {
                    b |= Button::Down;
                }
            }
            ++g_pad_bot_advances;
            return b;
        }
    }
    // Which pad direction closes the gap: the engine mirrors the pad by the
    // target's screen side, so with the enemy standing screen-left, RIGHT
    // walks the player away from it.
    g_pad_bot_forward = s.enemy_screen_x[best] > s.player_screen_x ? Button::Right : Button::Left;
    g_pad_bot_back = g_pad_bot_forward == Button::Right ? Button::Left : Button::Right;
    const int dx = s.enemy_x[best] - s.player_x;
    const int dz = s.enemy_z[best] - s.player_z;
    // PROBE_BOT_EXTRA_DIR=D/U: crouch (or jump) through the approach and the
    // attack. The original game's own trace bot attacks with a direction held
    // far more often than neutral, and a crouching attack goes under the wave's
    // high swings instead of trading into them.
    Button extra = Button::None;
    if (std::getenv("PROBE_BOT_EXTRA_DIR") != nullptr) {
        if (*std::getenv("PROBE_BOT_EXTRA_DIR") == 'D') extra = Button::Down;
        if (*std::getenv("PROBE_BOT_EXTRA_DIR") == 'U') extra = Button::Up;
    }
    Button buttons = Button::None;
    // Guard the swing, not the proximity. The ground blob's attack flag is the
    // same signal the original game's own trace bot guards on: the opponent's
    // attack inside 0x900. A cap keeps a wave that swings forever from
    // turning the guard into a way to lose on time.
    static const int32_t guard_dist = std::getenv("PROBE_BOT_GUARD_DIST") != nullptr
                                          ? std::atoi(std::getenv("PROBE_BOT_GUARD_DIST"))
                                          : 0x900;
    static const int32_t duel_guard_dist = std::getenv("PROBE_BOT_DUEL_GUARD_DIST") != nullptr
                                               ? std::atoi(std::getenv("PROBE_BOT_DUEL_GUARD_DIST"))
                                               : guard_dist;
    const int32_t active_guard_dist = s.state == 9 ? duel_guard_dist : guard_dist;
    const bool active0 = s.enemy_active_first[0] >= 0 && s.enemy_active_last[0] >= s.enemy_active_first[0] &&
                         s.enemy_pose[0] >= s.enemy_active_first[0] && s.enemy_pose[0] <= s.enemy_active_last[0];
    const bool active1 = s.enemy_active_first[1] >= 0 && s.enemy_active_last[1] >= s.enemy_active_first[1] &&
                         s.enemy_pose[1] >= s.enemy_active_first[1] && s.enemy_pose[1] <= s.enemy_active_last[1];
    const bool swinging = (s.slot[0] >= 4 && s.slot[0] <= 6 && (s.enemy_attack_alert[0] != 0 || active0)) ||
                          (s.slot[1] >= 4 && s.slot[1] <= 6 && (s.enemy_attack_alert[1] != 0 || active1));
    if (swinging && s.player_distance < active_guard_dist && g_pad_bot_guard_streak < 45u) {
        ++g_pad_bot_guards;
        ++g_pad_bot_guard_streak;
        return g_pad_bot_back | extra;
    }
    if (!swinging) {
        g_pad_bot_guard_streak = 0;
    }
    static const int64_t range = std::getenv("PROBE_BOT_RANGE") != nullptr
                                     ? (int64_t)std::atoi(std::getenv("PROBE_BOT_RANGE"))
                                     : (int64_t)800;
    g_dbg_reach2 = best_reach2;
    g_dbg_range = range;
    g_dbg_best = best;
    g_dbg_dx = dx;
    g_dbg_dz = dz;
    g_dbg_dist = s.player_distance;
    if (best_reach2 > range * range) {
        // Close in. Both axes have to be tapped: a direction held flat walks,
        // while a direction pressed, released and pressed again dashes, which
        // is the only way to cross the corridor inside the level clock.
        static const uint32_t move_tap = std::getenv("PROBE_BOT_MOVE_TAP") != nullptr
                                             ? (uint32_t)std::atoi(std::getenv("PROBE_BOT_MOVE_TAP"))
                                             : 0u;
        if (move_tap != 0u && (frame % move_tap) >= move_tap - 2u) {
            ++g_pad_bot_advances;
            return Button::None;
        }
        if (dx > 0x80) {
            buttons |= g_pad_bot_forward;
        } else if (dx < -0x80) {
            buttons |= g_pad_bot_back;
        }
        static const int z_tolerance = std::getenv("PROBE_BOT_Z_TOL") != nullptr
                                           ? std::atoi(std::getenv("PROBE_BOT_Z_TOL"))
                                           : 250;
        if (bot_abs(dz) > z_tolerance && (frame % 12u) < 6u) {
            buttons |= dz > 0 ? Button::Up : Button::Down;
        }
        ++g_pad_bot_advances;
        return buttons | extra;
    }
    // In range: jab and keep jabbing. A gate's enemy has 15 health and dies to
    // two jabs, and the jab knocks it back; the two fields after the press are
    // spent walking the gap back up, so the next jab meets it in range again.
    // Stepping back between jabs is what walked the player out of its own
    // reach and spent the clock on whiffs.
    static const uint32_t period = std::getenv("PROBE_BOT_PERIOD") != nullptr
                                       ? (uint32_t)std::atoi(std::getenv("PROBE_BOT_PERIOD"))
                                       : 6u;
    static const uint32_t on = std::getenv("PROBE_BOT_ON") != nullptr
                                   ? (uint32_t)std::atoi(std::getenv("PROBE_BOT_ON"))
                                   : 3u;
    // Spacing, not chasing: the wave's enemy hits from about 900-1500 units,
    // and the player's jab connects out to about 1800. Standing inside the
    // enemy's reach is what cost the health; standing at the jab's own reach
    // and backing out of anything closer is the trade the level wants.
    static const int64_t too_close = std::getenv("PROBE_BOT_MIN") != nullptr
                                         ? (int64_t)std::atoi(std::getenv("PROBE_BOT_MIN"))
                                         : (int64_t)1100;
    static const int64_t duel_too_close = std::getenv("PROBE_BOT_DUEL_MIN") != nullptr
                                              ? (int64_t)std::atoi(std::getenv("PROBE_BOT_DUEL_MIN"))
                                              : too_close;
    const int64_t active_too_close = s.state == 9 ? duel_too_close : too_close;
    static const uint32_t turtle = std::getenv("PROBE_BOT_TURTLE") != nullptr
                                       ? (uint32_t)std::atoi(std::getenv("PROBE_BOT_TURTLE"))
                                       : 0u;
    // Depth must line up before a jab can land: a spawn walks in at z +/-1100 and
    // a neutral jab pressed from there whiffs for the whole swing. Close the
    // depth first, then attack.
    static const int atk_z = std::getenv("PROBE_BOT_ATK_Z") != nullptr
                                 ? std::atoi(std::getenv("PROBE_BOT_ATK_Z"))
                                 : 300;
    if (bot_abs(dz) > atk_z) {
        if (dx > 0x60) {
            buttons |= g_pad_bot_forward;
        } else if (dx < -0x60) {
            buttons |= g_pad_bot_back;
        }
        if ((frame % 12u) < 8u) {
            buttons |= dz > 0 ? Button::Up : Button::Down;
        }
        ++g_pad_bot_advances;
        return buttons | extra;
    }
    if (turtle != 0u && (frame % turtle) >= 3u) {
        ++g_pad_bot_guards;
        return g_pad_bot_back | extra;
    }
    if (best_reach2 < active_too_close * active_too_close) {
        ++g_pad_bot_guards;
        return g_pad_bot_back | extra;
    }
    // PROBE_BOT_ATTACK_DIR=F holds the approach direction through the press:
    // a direction with the button is a different, usually stronger move than
    // the neutral one. The original game's own trace bot attacks with forward
    // and single buttons most of the time.
    static const bool attack_forward = std::getenv("PROBE_BOT_ATTACK_DIR") != nullptr &&
                                       *std::getenv("PROBE_BOT_ATTACK_DIR") == 'F';
    if ((frame % period) < on) {
        ++g_pad_bot_attacks;
        if (attack_forward) {
            buttons |= dx >= 0 ? g_pad_bot_forward : g_pad_bot_back;
        }
        const char* keys0 = s.state == 9 && std::getenv("PROBE_BOT_DUEL_KEYS") != nullptr
                                ? std::getenv("PROBE_BOT_DUEL_KEYS")
                                : std::getenv("PROBE_BOT_KEYS");
        const std::string key_set = keys0 != nullptr ? std::string(keys0) : std::string("X");
        if (key_set.find('X') != std::string::npos) buttons |= Button::X;
        if (key_set.find('Y') != std::string::npos) buttons |= Button::Y;
        if (key_set.find('A') != std::string::npos) buttons |= Button::A;
        if (key_set.find('B') != std::string::npos) buttons |= Button::B;
    } else if (dx > 0x60) {
        buttons |= g_pad_bot_forward;
    } else if (dx < -0x60) {
        buttons |= g_pad_bot_back;
    }
    return buttons | extra;
}

std::string buttons_to_spec(ymir::peripheral::Button buttons) {
    using ymir::peripheral::Button;
    if (buttons == Button::None) {
        return "NONE";
    }
    const struct {
        Button button;
        const char* name;
    } names[] = {
        {Button::Up, "UP"},       {Button::Down, "DOWN"},   {Button::Left, "LEFT"},
        {Button::Right, "RIGHT"}, {Button::Start, "START"}, {Button::A, "A"},
        {Button::B, "B"},         {Button::C, "C"},         {Button::X, "X"},
        {Button::Y, "Y"},         {Button::Z, "Z"},         {Button::L, "L"},
        {Button::R, "R"},
    };
    std::string spec;
    for (const auto& entry : names) {
        if ((static_cast<uint16_t>(buttons) & static_cast<uint16_t>(entry.button)) != 0u) {
            if (!spec.empty()) spec += '+';
            spec += entry.name;
        }
    }
    return spec.empty() ? std::string("NONE") : spec;
}

// --pad-bot-record: the resolved buttons, one line per change. Replaying the
// file with --pad-script and no bot repeats the session frame for frame.
ymir::peripheral::Button pad_bot_frame_buttons(uint32_t frame) {
    const ymir::peripheral::Button buttons = force_bot_buttons(frame);
    if (g_pad_bot_record != nullptr &&
        (!g_pad_bot_recorded_valid || buttons != g_pad_bot_recorded)) {
        std::fprintf(g_pad_bot_record, "%u %s\n", frame, buttons_to_spec(buttons).c_str());
        g_pad_bot_recorded = buttons;
        g_pad_bot_recorded_valid = true;
    }
    return buttons;
}
