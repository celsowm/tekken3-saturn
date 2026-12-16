#ifndef T3_PSX_MATCH_H
#define T3_PSX_MATCH_H
#include "psx_ground.h"
#include "psx_round.h"
#include "psx_round_flow.h"
#include "psx_replay.h"
#include "psx_root.h"
#include "psx_body.h"
#include "psx_ik.h"
#include "psx_exact_contact.h"
#include "psx_hit_test_gate.h"
#include "psx_hit_apply.h"
#include "psx_move_events.h"
#include "psx_blend.h"
#include "psx_head.h"
#include "psx_local_pose.h"
#include "psx_world_pose.h"
#include "psx_hud_bar.h"
#include "psx_tap_latch.h"
#include "psx_blink.h"
#include "psx_hands.h"
#include "psx_fighter_sounds.h"
#include "psx_effect_pool.h"
#include "psx_fight_camera.h"

/* Fighters in a match: 2 for a duel (the versus program); Tekken Force's program is built with 3 and gives each
 * fighter its opponent (docs/TEKKEN_FORCE_PLAN.md). At 2 the opponent is the other fighter and the code is
 * the same as before. */
#ifndef T3_PSX_FIGHTERS
#define T3_PSX_FIGHTERS 2
#endif
#if T3_PSX_FIGHTERS==2
#define T3_PSX_OPP(match,i) (1u-(i))
#define T3_PSX_CUR_OPP(match,i) (1u-(i))
#define T3_PSX_PAIR_DIST(match,i) ((match)->pair_distance)
#else
/* FighterOpponentIndex (0x80045E50): the throw partner in a throw, else the last attacker when this move was
 * interrupted by a hit, else the last fighter this move touched, else the default opponent (the roles'). */
struct t3_psx_match;
static inline unsigned t3_psx_opponent(const struct t3_psx_match* match,unsigned i);
#define T3_PSX_OPP(match,i) t3_psx_opponent(match,i)
#define T3_PSX_CUR_OPP(match,i) ((unsigned)(match)->cur_opponent[i])
#define T3_PSX_PAIR_DIST(match,i) ((match)->pair_dist[i])
#include "psx_force_walls.h"
#include "psx_force_level.h"
#include "psx_force_camera.h"
#include "psx_force_target.h"
#endif

/* Throw situation code (0x800313B0), branch conditions 2..0x17. */
int16_t t3_psx_throw_situation(const t3_psx_ground_state_t* self,int contact,
                               const t3_psx_ground_state_t* opp);

/* InputSource control, not a physical pad button. The owned core consumes it
 * after physics at the original input phase. All pad bits are ignored on clear. */
enum { T3_PSX_INPUT_CLEAR = 1u << 15 };

typedef struct {
    t3_vec3i_t anchor,root;
    uint16_t facing,heading;
} t3_psx_spawn_t;
typedef struct {
    /* `bank` is both fighters' character bank unless actor_bank names one. */
    const t3_divmot_t *bank,*common;
    const t3_divmot_t* actor_bank[T3_PSX_FIGHTERS];
    uint8_t character[T3_PSX_FIGHTERS]; /* character ids, for restrictions 0x46..0x5C */
    t3_psx_ground_tables_t ground_tables;
    t3_motion_tables_t spline;
    const t3_command_sequence_t* sequences;size_t sequence_count;
    t3_psx_spawn_t spawn[T3_PSX_FIGHTERS];
    unsigned scale_percent;
    /* Each actor's model scale; zero uses scale_percent. */
    unsigned actor_scale_percent[T3_PSX_FIGHTERS];
    int32_t max_health_q16;
    /* Optional full original world pose + normal-mode body/arena integration. */
    const t3_psx_part_t* parts[T3_PSX_FIGHTERS]; /* Each actor's model, even in mirror matches. */
    t3_psx_ik_tables_t ik;
    t3_psx_rsqrt_t rsqrt; /* Optional original transition blend, requires body poses. */
    const uint8_t* body_tables;size_t body_tables_size;
    /* Each actor's 48 bytes of body joints and radii (0x80097384); NULL uses
     * the block at body_tables+384. */
    const uint8_t* actor_body_shapes[T3_PSX_FIGHTERS];
    uint8_t enable_body,enable_combat;
    /* 1: every attack may start (matched against original-code fights,
     * docs/FIGHT_ORACLE.md); 0: only the first qualified Paul attacks
     * (slots 295, 355, 357). Reversal rows need the private tag lists. */
    uint8_t all_attacks;
    const uint8_t* reactions;size_t reactions_size;
    /* g_closeReactions: s16 reaction, s16 distance per move +0x34 index. */
    const uint8_t* close_reactions;size_t close_reactions_size;
    /* g_throwVictimSlots (0x800174C4): s16 victim slots of move +0x32 0x1nnn. */
    const uint8_t* throw_victim_slots;size_t throw_victim_slots_size;
    const uint8_t* reversal_lists;size_t reversal_lists_size;
    uint8_t chip_enabled,collapse_on_ko;
    /* GAME OPTION: rounds to win (0 means 2) and the round's timer in frames (0 means 2400). */
    uint8_t to_win;
    uint16_t round_frames;
    uint8_t practice; /* mode 5: fight->practice, hits do no damage (HitApply) */
    uint8_t practice_counter[2]; /* practice's COUNTER ATTACKS per defender: a clean hit outside a reaction counts as a counter hit */
    uint8_t ball_court; /* mode 7, Tekken Ball: the court's bounds replace the arena's (psx_body.c t3_psx_arena_bounds_ball) */
    uint8_t enable_rounds; /* 0 none, 1 bounded slice, 2 original frame API. */
    /* Production round-one placement/intro. Zero preserves the neutral
     * mid-fight initializer used by existing oracle seeds. */
    uint8_t start_intro;
    uint8_t start_force; /* with start_intro: Tekken Force's level start (three fighters): the player alone, at the origin */
    /* With start_force: the constant tables (T3_FORCE_TABLE_BYTES), the level's script (T3_FORCE_SCRIPT_BYTES),
     * the level (0..3) and the executable's sine table (the camera's); null tables run no level. */
    const uint8_t *force_tables,*force_script,*force_trig;
    const uint8_t* forced_reaction; /* the 44-byte sparse record of a forced hit (psx_forced_reaction.bin) */
    uint8_t force_level;
    /* The level's boss takes record 1 over (FightMain's area change): host runs name an existing actor (1 + index) whose
     * character, bank, model and sounds the boss uses; the device program will look the boss up in BOSS.BIN. */
    uint8_t force_boss_like;
    /* Or the boss's own data (host evaluators): bank, model, body shapes (48 bytes), scale, character and voice set. */
    uint8_t round_gap_frames; /* FightMain frames between a round's end and the next placement; 0 is the versus 2 (a Force level change loads for 50) */
#if T3_PSX_FIGHTERS>2
    /* A level after the first starts with the score, hi-score and health of the last (health 0: full). */
    uint32_t force_carry_score,force_carry_hiscore;int32_t force_carry_health;
    const t3_divmot_t* force_boss_bank;const t3_psx_part_t* force_boss_parts;const uint8_t* force_boss_shapes;
    unsigned force_boss_scale;uint8_t force_boss_character,force_boss_voice;
#endif
    uint16_t start_physical[T3_PSX_FIGHTERS]; /* Original PsyQ buttons at first placement. */
    uint32_t start_seed; /* srand seed; zero is a valid original seed. */
    /* With start_intro: the score of a match carried over (the arcade's True Ogre
     * reload keeps the round number and both round-win counts; modes.md#match-flow). */
    uint8_t start_wins[T3_PSX_FIGHTERS],start_played;
    t3_psx_replay_storage_t* replay_storage;
    t3_motion_sample_cache_t* sample_cache; /* Optional, derived, immutable-bank lifetime. */
    t3_psx_local_pose_cache_t* local_pose_cache; /* Optional raw FK/IK only, same lifetime contract. */
    /* Optional, with local_pose_cache and two fighters: computes the second
     * fighter's local pose elsewhere during the per-fighter body pass. */
    const t3_psx_pose_helper_t* pose_helper;
    t3_psx_world_pose_cache_t* world_pose_cache; /* Optional exact post-blend composition, derived storage. */
    /* Optional original fight camera (enable_rounds=2 and the body only). */
    const t3_psx_fight_camera_config_t* camera;
    /* Optional CPU opponents (psx_ai_game.h), caller-owned mutable storage
     * like replay_storage; requires enable_rounds=2 and combat. */
    struct t3_psx_ai_game* ai;
    t3_psx_sound_tables_t sound_tables;
    uint8_t sound_voice_set[T3_PSX_FIGHTERS]; /* private metadata, not inferred from costume */
    /* Each costume's hand shapes (0x80095D74 attacking and its own, 0x80095DA8 on a
     * clean hit): presentation only, nothing in the simulation reads the hands. */
#if defined(T3_PSX_HAND_CHANNELS)
    uint8_t face_attack[T3_PSX_FIGHTERS],face_hit[T3_PSX_FIGHTERS];
#endif
    /* Optional consumer of every original sound request, in call order. Voice
     * ids arrive already resolved to the character's sound code. */
    t3_psx_sound_emit_t sound_sink;void* sound_sink_user;
    t3_psx_effect_pool_t* effects;
    const uint8_t* effect_tables;size_t effect_table_bytes;

    /* Team Battle (mode 2) */
    uint8_t team_size[2];            /* 1-8 per side */
    uint8_t team_member[2][8];       /* character ids per team */
    uint8_t team_costume[2][8];      /* costumes per team member */
    uint8_t team_bout,team_human_mask,team_health_side;
    int32_t team_carried_health;
} t3_psx_match_config_t;
typedef struct {
    t3_move_vm_t vm;
    t3_psx_ground_state_t ground;
    t3_input_history_t input;
    t3_psx_tap_latch_t taps;
    t3_psx_blink_t blink;
    t3_motion_cache_t root_cache,pose_cache;
    t3_psx_joint_t world[T3_PSX_DRAW_PARTS]; /* Original joint-slot order, not KMD mesh order. */
    int16_t pose[T3_PSX_POSE_CHANNELS],fk_root_xx;
    uint32_t fk_mask,ik_mask,parts_mask;
    uint8_t pose_frames;
    t3_psx_body_actor_t body;
    t3_psx_blend_t blend;
    /* The limb slots (4,5,8,9,12,13,15,16) of the last displayed local pose:
     * the original slot buffer (+0xF74) keeps them when IK cannot solve. */
    t3_psx_matrix_t limbs[8];uint8_t limbs_valid;
    t3_psx_head_t head;
    uint8_t no_look_at;
    int16_t ogre_sway,ogre_level,ogre_target,ogre_rate; /* True Ogre's +0x1294 and level channel */
    int16_t ogre_amount,ogre_tilt; /* this image's sway amplitude and tilt, for the tail attachments */
#if defined(T3_PSX_HAND_CHANNELS) /* only the hand variants read them */
    t3_psx_hands_t hands;
    uint8_t hand_event_move; /* +0xBC: a hand event ran in this move, so no face shape */
#endif
    uint8_t blend_guarded_previous,blend_in_reaction;
    int32_t ramp_step;
    uint32_t body_contacts;
    t3_vec3i_t previous_anchor;
    t3_world_attack_t strike;
    t3_world_segment_t projectile; /* the effect object's segment that hit this tick */
    uint8_t projectile_hit;
    uint8_t strike_joint; /* the sampled descriptor's first joint (hand below 12, foot from 12) */
    t3_psx_shadow_result_t geometry;
    t3_psx_hit_test_gate_t hit_gate;
#if T3_PSX_FIGHTERS>2
    /* Tekken Force tests every pair of the three records (HitTest in the order 0-1, 1-0, 0-2, 2-0, 1-2, 2-1):
     * this fighter's gate against each defender, and the hit-done flag it keeps per defender (+0x83 + index). */
    t3_psx_hit_test_gate_t pair_gate[T3_PSX_FIGHTERS];
    uint8_t hit_done_for[T3_PSX_FIGHTERS];
#endif
    uint32_t contact_frames,gate_frames,registered_hits,registered_blocks,unsupported_moves;
    /* Diagnostics: the last move dropped as unsupported. */
    uint16_t unsupported_slot,unsupported_transition;
    uint8_t side_flag; /* +0xC6, FighterUpdateSide: the stick mirrors on side 1 */
    uint8_t last_attacker,last_hit_target; /* FighterOpponent's persistent indices. */
    uint8_t throw_partner; /* the throw's pair plus one, 0 when none was recorded */
    uint8_t hit_done,contact,contact_this_move,whiffed,ko_collapse;
    t3_psx_hit_apply_result_t hit;
    t3_psx_move_events_t events;
    t3_psx_reaction_pick_t reaction;
    int32_t health_q16;
    int32_t health_max; /* +0x3F8: the health a full bar holds (the level's per-enemy value in Tekken Force) */
    uint8_t got_hit;int16_t hit_freeze_in;
    uint8_t last_guarded,last_counter; /* +0xCF/+0xD3: valid on the hit frame only (cleared per frame) */
    uint16_t previous_pose_frame;uint8_t started;
} t3_psx_fighter_t;
typedef struct t3_psx_match {
    int16_t practice_replay_back; /* practice's REPLAY: frames to play back from the next step, 0 for none */
    const t3_psx_match_config_t* config;
#if T3_PSX_FIGHTERS>2
    uint8_t opponent[T3_PSX_FIGHTERS]; /* the fighter each one faces (FUN_800B5EC0 in Tekken Force) */
    uint8_t cur_opponent[T3_PSX_FIGHTERS]; /* +0x1F: FighterOpponentIndex as the roles pass last stored it */
    /* Tekken Force: set for an enemy whose slot is free and while its level still runs (FUN_800B2EEC), which
     * PairwiseDistances counts as off screen. The Force program sets it each frame from psx_force_level. */
    uint8_t off_screen_extra[T3_PSX_FIGHTERS];
#if T3_PSX_FIGHTERS>2
    uint8_t whiff_pairs[T3_PSX_FIGHTERS]; /* the whiff flag as the ordered HitTest calls leave it */
    int8_t slot_zone[T3_PSX_FIGHTERS][2];   /* each defender's hit slots keep the cylinder of their last contact (+0x18) */
#endif
    uint32_t pair_dist[T3_PSX_FIGHTERS]; /* each fighter's distance to its opponent (MoveStep's `dist`) */
    /* Tekken Force's walls replace the arena's limits while `force_walls_on` (ArenaBounds in mode 8). */
    t3_force_walls_t force_walls;int32_t force_view_x;uint8_t force_stage,force_walls_on;
    uint32_t pair_all[3]; /* the pair table's distances for pairs (0,1), (0,2), (1,2) */
    uint8_t level_ended; /* 0x800B70E8: the level's enemies are over, the third fighter no longer steps */
    t3_force_level_t force;     /* the level runner's state (psx_force_level.c) */
    t3_force_camera_t force_cam;t3_divmot_t boss_bank,player_bank;t3_psx_match_config_t force_cfg;uint8_t boss_swapped;/* a private copy of the config while a step runs: the boss changes record 1's data */int32_t force_roll;int16_t force_screen[T3_PSX_FIGHTERS];t3_psx_camera_matrix_t force_view;
    t3_force_target_t force_target; /* the roles' wait and manual switch */
    t3_input_t third_pad;
#endif
    t3_psx_fighter_t fighter[T3_PSX_FIGHTERS];
    t3_psx_sound_state_t sound[T3_PSX_FIGHTERS];
    uint32_t ticks;
    uint32_t input_frame_seen;
    t3_psx_round_t round;
    t3_psx_round_flow_t flow;
    t3_psx_round_actor_t round_actor[T3_PSX_FIGHTERS];
    /* HUD state is advanced after RoundFlow and before this tick's combat,
     * then published with the same committed match as the fighter image. */
    t3_psx_hud_bar_t hud_bars[T3_PSX_FIGHTERS];
    uint8_t hud_replay_entry;
    uint32_t fight_clock;
    t3_psx_replay_t replay;
    int32_t intro_camera_left,replay_skip;
    uint8_t round_gap; /* FightMain frames since the round ended */
    uint8_t force_enemy_reset; /* a resumed Force level: the enemy records are set up on the next frame */
    /* Without a fight camera: the screen x supplied by the frames. */
    uint8_t screen_known;int16_t screen_x[T3_PSX_FIGHTERS];
    /* Diagnostic: this tick's fighter draw consumed frame->fighter_view
     * (the host exports that view into the sparse reference fixture). */
    uint8_t frame_view_used;
    /* Tekken Ball: a charged ball that reached a player (ball_game.c sets it after its tick). The next HitApply takes it as a hit
     * from the other fighter on cylinder `zone` with `charge` as its damage (the original runs it with the ball's stand-in record
     * as the attacker, the ball being the only source of damage). */
#if defined(T3_PSX_BALL)
    struct {uint8_t pending,victim,zone;int16_t charge;const t3_psx_fighter_t* stand_in;} ball_hit;   /* stand_in: the hitter's record as the ball was struck */
    uint8_t ball_shows;   /* Tekken Ball: the deciding point's replays (0x800AFF8C), as the ball's tick left it */
#endif
    uint32_t pair_distance; /* PairwiseDistances' pair table (0x8009EA08) */
    uint32_t frame_counter; /* g_frameCounter of the frame being stepped */
    uint32_t fighter_distance; /* g_fighterDistance: fighter 0's after PairwiseDistances */
    /* Fighters in a throw after MoveStartAll (0x800958C4), the count the link
     * last saw, and the link that moves both by arena corrections. */
    uint8_t throw_count,throw_count_seen,throw_link;
    uint8_t reversal_cancelled; /* consumed by HitApply: slots bits 0/1, contact bits 2/3 */
    t3_psx_fight_camera_t camera;

} t3_psx_match_t;
#if T3_PSX_FIGHTERS>2
static inline unsigned t3_psx_opponent(const struct t3_psx_match* match,unsigned i) {
    const t3_psx_fighter_t* f=&match->fighter[i];
    if(f->ground.in_throw && f->throw_partner)return (unsigned)f->throw_partner-1u;
    if(f->ground.was_hit_this_move)return f->last_attacker;
    if(f->contact)return f->last_hit_target;
    return match->opponent[i];
}
#endif
typedef struct {
    uint32_t frame_counter;
    uint16_t physical[T3_PSX_FIGHTERS],pressed[T3_PSX_FIGHTERS];
    /* Without a fight camera there is no screen position: side_known supplies
     * each fighter's side for this frame (otherwise the side is kept). */
    uint8_t side_known,side[T3_PSX_FIGHTERS];
    /* Likewise each fighter's screen x (+0x1278) after the previous frame,
     * for PairwiseDistances' off-screen rule. */
    uint8_t screen_known;int16_t screen_x[T3_PSX_FIGHTERS];
    /* Without a fight camera: the fighter view the previous frame left
     * (0x800AE2E8 with H), which a draw before CameraFrame uses; NULL when
     * unknown. */
    const t3_psx_camera_matrix_t* fighter_view;
    /* Default PS1 physical controls mapped at InputSource, after drawing.
     * Requires the owned camera; p0/p1 retain only optional port aliases. */
    uint8_t physical_inputs;
    t3_input_t third; /* Tekken Force: the third record's pad (the first two are the arguments) */
} t3_psx_match_frame_t;
int t3_psx_match_effects_update(t3_psx_match_t* match,int replay);
int t3_psx_match_effects_hit(t3_psx_match_t* match,unsigned defender);
void t3_psx_match_effects_sound(void* match,unsigned kind,unsigned player,uint16_t code);

static inline const t3_divmot_t* t3_psx_match_bank(const t3_psx_match_config_t* c,unsigned i) {
    return c->actor_bank[i]?c->actor_bank[i]:c->bank;
}

/* Experimental owned original state. Config/banks/tables must outlive it.
 * Currently integrates move starts, ground movement, original root placement
 * poses, body/arena, exact contact/gate queries and end-of-tick input queues.
 * Optional bounded combat activates original damage, grounded reactions and
 * USA VS KO collapse, with an optional bounded round/reset policy.
 * Original round-flow/full replay parity are not yet complete. */
int t3_psx_match_init(t3_psx_match_t* match,const t3_psx_match_config_t* config);
/* Pair-atomic normal two-fighter HitApply + queued reactions. Consumes the
 * two current gates and MoveEvents facts. Normal reactions are queued; USA VS
 * KO collapse starts immediately. No physics/input step is advanced. */
int t3_psx_match_apply_hits(t3_psx_match_t* match);
/* Internal FightFrame phase, after current HitTest and before HitApply.
 * Mutates in place; the outer match step owns transactional publication. */
int t3_psx_match_reversals(t3_psx_match_t* match);
/* BranchCondition's facts for fighter i from the current state (combat). */
void t3_psx_match_branch_facts(const t3_psx_match_t* match,unsigned i,struct t3_branch_context* facts);
int t3_psx_match_step(t3_psx_match_t* match,t3_input_t first,t3_input_t second);
/* Original RoundFlow precedes movement. Inputs are external, mapped relative
 * pad samples; input mode 0/2 is generated by the native round controller.
 * Requires enable_rounds=2. Includes selective later-round placement/intro.
 * KO playback requires zero-initialized caller-owned replay storage. An
 * unavailable history/unsupported pose fails atomically. The terminal result
 * screen keeps an input tick clock without advancing fighters. No original
 * fighter or round state is supplied per tick. */
int t3_psx_match_step_original(t3_psx_match_t* match,t3_input_t first,t3_input_t second,
                               const t3_psx_match_frame_t* frame);
/* The same step without the atomic copy: a failure may leave `match` partly
 * advanced. For callers that treat any failure as fatal. */
int t3_psx_match_step_original_in_place(t3_psx_match_t* match,t3_input_t first,t3_input_t second,
                                        const t3_psx_match_frame_t* frame);

/* The fight camera's parts of the original step (psx_match_camera.c); each
 * does nothing without a camera config and returns 0 on invalid state.
 * Round start (FUN_8002AB68), after the fighters are placed. */
int t3_psx_match_camera_round(t3_psx_match_t* match,int first);
/* A live frame after RoundFlow: CameraDirector, CameraShakeStep, CameraFrame. */
int t3_psx_match_camera_frame(t3_psx_match_t* match);
/* The Ogre scene: see psx_match.c. Returns 1, or a negative failure code. */
int t3_psx_match_scene_step(t3_psx_match_t* match,const t3_divmot_t* bank,const uint16_t slot[2],unsigned frame,int first);
int t3_psx_match_camera_scene(t3_psx_match_t* match,int first);
/* A replay frame: `before` holds the fighters captured before the replay
 * renders the frame; `first` on the replay's first frame. */
void t3_psx_match_camera_capture(const t3_psx_match_t* match,t3_psx_camera_fighter_t before[2]);
/* A replay inside a running fight (practice) ended: the fight camera takes over again. */
void t3_psx_match_camera_replay_end(t3_psx_match_t* match);
int t3_psx_match_camera_replay(t3_psx_match_t* match,t3_psx_camera_fighter_t before[2],int first);
/* After the fighters moved: their screen x and, when live, the shakes they start. */
int t3_psx_match_camera_after(t3_psx_match_t* match,int live);
/* The view the fighters are drawn with (FUN_80036254). */
void t3_psx_match_fighter_view(const t3_psx_fight_camera_t* camera,t3_psx_camera_matrix_t* out);
/* FighterDrawParts (0x80037B78): drawing part 11 stores fighter i's screen
 * x; an inactive fighter or one without the part keeps it. */
void t3_psx_match_draw_screen(const t3_psx_match_t* match,unsigned i,
                              const t3_psx_camera_matrix_t* view,int16_t* screen_x);
/* False while RoundFlow has made the fighter inactive: the other fighter's win
 * pose, with the camera on them alone. The original neither moves, collides nor
 * draws an inactive fighter (Tekken3Remake fight_view.gd). */
static inline int t3_psx_match_fighter_shown(const t3_psx_match_t* match,unsigned i) {
    return i<T3_PSX_FIGHTERS && match->fighter[i].body.active!=0;
}
int t3_psx_ogre_sway_matrix(const t3_psx_fighter_t* f,const t3_psx_trig_t* trig,unsigned k,t3_psx_matrix_t* dst);
#endif
