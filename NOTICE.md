# Legal notices and provenance

This repository contains newly authored source code under the local MIT
license, except files explicitly identified below. It is **not** a redistribution of the Tekken 3 game or the Godot
implementation of Tekken3Remake.

- **Tekken 3**, characters, artwork, models, audio, animations and original
  game data: rights belong to Bandai Namco and relevant rightsholders.
  No such assets are checked into this repository. This is not official.
- **LibSaturn**: external dependency,
  https://github.com/celsowm/libsaturn . Its own license applies separately.
  `scripts/build_cd_audio.py` and `scripts/convert_cd_audio.py` are adapted
  from LibSaturn, Copyright (c) 2026 libsaturn contributors, under MIT; the
  full MIT permission notice is in [LICENSE](LICENSE).
- **Tekken3Remake**, by n0madic:
  https://github.com/n0madic/Tekken3Remake . Its current project source is
  licensed under PolyForm Noncommercial 1.0.0 and carries the required notice
  "Copyright (c) 2026 n0madic". It is pinned under `third_party/Tekken3Remake` as a separate Git submodule. The upstream license and notices still apply to its checkout and adapted code.
- **Original engine adaptations**: `src/game/arcade_ladder.c` (the arcade ladder
  of ArcadeBuildLadder and its `x·5 + 1` draws, from `docs/research/code/modes.md`; the costume
  pick, the opponents' costume and the costume endings in `src/game/arcade_ladder.h`, from
  `docs/research/code/modes.md` and `docs/research/formats/sound-and-video.md` "Movie table"),
  `src/game/run_rules.c` (Survival level and opponent selection from `docs/research/code/modes.md`
  and `tools/research/screens_sim.py`, FUN_800B2B98),
  `src/game/team_fill.c` (team selection from `tools/research/screens_sim.py`,
  FUN_800B2724), `src/game/team_battle.c` (team progression and health
  recovery from `remake/core/game/mode_rules.gd` and `remake/core/fight/round_flow.gd`),
  `scripts/pack_team_faces.py` (LUT4 conversion of the private HUD faces extracted by `scripts/pack_menu_art.py`),
  `scripts/build_force_boss_packs.py` (boss costume/model/voice selection from
  `docs/research/code/modes.md` and `tools/research/char_records.py`),
  `scripts/build_force_items.py` and the Force pickup/popup presentation in
  `src/saturn/force_main.c` (texture rectangles, billboards and popup placement
  from `tools/remake_import/stage.py`, `tools/research/force_sim.py` and
  `remake/core/force/tekken_force.gd`),
  the Force panorama and level 4's staircase in `src/saturn/force_main.c` (scale, top edge, scroll, the
  tan(0xD8) steps and the camera roll 0x82, from `docs/research/code/modes.md` "Panorama",
  `tools/research/force_sim.py` `background_draw` and `remake/core/force/tekken_force.gd`; the rolled
  CameraBuildView in `src/game/psx_camera.c` from `docs/research/code/camera.md`),
  Force enemy model selection in `src/saturn/force_main.c` (the level's two
  costume keys and slot model requests from `remake/core/force/tekken_force.gd`
  and `docs/research/code/modes.md`; resource residency/rebinding is newly authored),
  `scripts/pack_ending_movies.py` (the ending movie selection of `ending.ovl`, from
  `docs/research/formats/sound-and-video.md`); `src/saturn/vs_screen.c` and `scripts/pack_vs_art.py`
  (the pre-fight VS screen's layout, tint and captions, from
  `docs/research/code/modes.md` and `tools/research/draw_sim.py`);
  `src/game/psx_fighter_sounds.c` and
  `scripts/extract_psx_sound_tables.py` (fighter sound state, scripts, voice
  selection and shared RNG from `remake/core/fighter/fighter_sounds.gd`,
  `docs/research/code/sound.md` and `tools/remake_import/tables.py`),
  `src/game/psx_replay_sounds.c` (sound ring scheduling and half-frame playback
  from `remake/core/fight/replay_state.gd` and `docs/research/code/sound.md`),
  `src/game/psx_spark.c` (normal/power hit-spark phases and integer trajectories
  from `remake/core/effects/effect_objects.gd` and `docs/research/code/effects.md`),
  `src/game/psx_effect_fire.c` (fire breath, clouds, Gon's flame and gas, smoke,
  floor fire and burning from `remake/core/effects/effect_objects.gd`; the
  frame ids of `src/game/psx_effect_uv.h` and the tables read by
  `scripts/extract_psx_fire_flipbook.py` from its `UvTable` and
  `tools/remake_import/effects.py`),
  True Ogre's sway in `src/game/psx_match.c` (from
  `remake/core/fighter/fighter_animation.gd`, `fighter_hands.gd` and
  `docs/research/formats/animation.md`),
  the Ogre scene in `src/game/psx_match.c`, `src/game/psx_match_camera.c` and
  its camera reel in `src/game/psx_camera.c` (from
  `tools/research/ogre_scene_sim.py`, `docs/research/code/modes.md` "Ogre scene"
  and `docs/research/code/camera.md` "Camera reels"),
  the ranking's headers and turning stage in `src/saturn/menu_main.c` and
  `scripts/pack_ranking_art.py` (from `docs/research/formats/overlay-images.md` and
  `docs/research/code/modes.md` "Ranking screen"),
  the ranking's name entry in `src/game/name_entry.c` (from
  `tools/research/screens_sim.py` name_init/name_entry and
  `docs/research/code/modes.md` "Ranking screen"),
  `src/game/psx_effect_pool.c`, `src/game/psx_match_effects.c` and
  `scripts/extract_psx_effect_tables.py` (effect allocation/update ordering,
  power glows/particles, hit spawning and metadata from the same effect
  sources, plus `fight_simulation.gd`, `combat.gd` and `tables.py`),
  `scripts/extract_psx_particle_assets.py` and
  `scripts/audit_psx_particle_assets.py` (private sprite/CLUT/model extraction
  and independent asset checks from `tools/remake_import/effects.py`,
  `tools/research/system_textures.py` and `docs/research/code/effects.md`),
  `src/game/psx_particle_assets.c`, `src/game/psx_particle_snapshot.c`,
  `src/game/psx_particle_prepare.c`, `src/game/psx_particle_order.c`,
  `src/game/psx_scene_ot.c` and
  `src/game/psx_particle_tile.c` (private asset access, sprite-list selection,
  original sprite/model conventions, particle ordering and diagnostic tiles),
  `src/saturn/particle_prepare.c` (native preparation using those particle assets),
  `src/game/psx_vertex_exchange.c` (projected vertex seam and exchange rules
  from `docs/research/formats/3dmk-models.md` and `tools/research/verify_kmd_skin.py`),
  `src/game/psx_fighter_ot.c`, `src/game/psx_face_coverage.c` and
  `scripts/audit_psx_fighter_particle_order.py`
  (original fighter ordering-table arithmetic, packed face selection and
  observed fighter/effect links),
  `scripts/kmd_to_ska.py` and `scripts/build_local_kmd_assets.py` (preservation
  of original KMD face type and ordering flags; with `scripts/build_fighter_packs.py`, the
  KMD normal exchange, face colour offsets and stage light rigs),
  `scripts/build_fighter_packs.py` and `src/saturn/move_probe.c` (costume
  attachment rest angles from `tools/remake_import/character.py` and
  `docs/research/formats/animation.md`),
  `src/saturn/fighter_hands.c` and `scripts/kmd_to_ska.py` `hand_variants`
  (PartSelectVertexVariant's hand and jaw vertex variants from
  `docs/research/formats/3dmk-models.md`), `scripts/kmd_variants.py`,
  `src/saturn/fighter_light.c` (the fighter light rig and per-normal colour rule from
  `docs/research/code/stages.md`, Lighting),
  `src/saturn/fighter_shadow.c` and `scripts/build_fighter_packs.py` `shadow_mesh` and
  `shadow_shear` (the TK3psSDW drop-shadow mesh and its floor shear from
  `docs/research/formats/pssdw-member.md` and `docs/research/code/stages.md`, Lighting),
  `src/game/psx_particle_projection.c` (billboard transform, signed relative
  coordinates and OT insertion rules from `docs/research/code/effects.md`
  and `tools/research/projection_sim.py`, checked against original code),
  `src/game/psx_hands.c` (HandFaceCommand and FighterHandPoses hand channels from
  `remake/core/fighter/fighter_hands.gd`, `move_events.gd` and `fighter_physics.gd`),
  `src/game/psx_blink.c` (eye timer and
  shared RNG from `remake/core/fighter/fighter_animation.gd`), `src/game/move_clock.c`,
  `src/game/psx_tap_latch.c` (button tap retention and original bug #52 from
  `remake/core/fighter/fighter_input.gd`),
  `src/game/psx_reversal.c` (reversal predicates from
  `remake/core/fighter/move_system.gd`),
  `src/game/psx_match_reversal.c` (reversal selection/hit replacement and
  FighterOpponent from `move_system.gd` and `fight_state.gd`),
  `src/game/psx_hud_messages.c` (normal round text selection from
  `remake/core/fight/round_hud.gd` and the replay label from `fight-frame.md`),
  `src/saturn/menu_main.c` (also the Tekken Force result screen from `modes.md` state 15,
  `tools/research/draw_sim.py` `force_screen_draw`/`force_portrait` and `hud.md`'s font CLUT rule; and
  Tekken Ball's type choice on the select from `modes.md` and `tools/research/select_sim.py` `BallHooks`),
  `scripts/pack_force_result_art.py` (the result picture, `modes.md` and `draw_sim.py` `result_picture`),
  `scripts/pack_menu_art.py`,
  `scripts/extract_menu_art.py`, `scripts/extract_select_music.py`, `scripts/extract_menu_sfx.py`,
  `scripts/pcsx_redux_menu_capture.lua` (the title sequence timings, main menu, character
  select grid order, layout, big portrait bands and HUD portrait source from
  `docs/research/code/modes.md`, `formats/system-textures.md`,
  `formats/overlay-images.md` and `tools/research/select_sim.py`),
  `src/saturn/original_hud.c`, `scripts/extract_psx_hud.py` (HUD sprites,
  font texels, metrics and CLUT rules from `docs/research/code/hud.md`
  and `tools/remake_import/hud.py`),
  `src/saturn/force_hud.c`, `scripts/extract_force_hud.py` (the Tekken Force fight HUD: bar,
  name, score line, key and progress bar layout and colours from `docs/research/code/hud.md`,
  `remake/presentation/hud/mode_hud_view.gd`, `tools/research/draw_sim.py` and
  `tools/research/force_sim.py`),
  `src/saturn/ball_hud_art.c`, `scripts/extract_ball_hud.py` (Tekken Ball's HUD mode line, coin prompt and
  power gauges: positions, texts, CLUTs and the pulse from `docs/research/code/hud.md`, `modes.md` and
  `tools/research/draw_sim.py`),
  `src/game/move_lifecycle.c`, `src/game/psx_ground.c`,
  `src/game/psx_match.c`, `src/game/psx_body.c`,
  `src/game/psx_exact_contact.c`, `src/game/psx_hit_transaction.c` and
  `src/game/psx_round.c`, `src/game/psx_round_flow.c`, `src/game/psx_replay.c`,
  `src/game/psx_blend.c`, `src/game/psx_attachment.c`, `src/game/psx_head.c`, `src/game/practice_data.c`, `src/game/practice_dummy.c`, `src/game/practice_menu.c`, `src/game/practice_keys.c`, `src/game/practice_guide.c`, `src/game/practice_replay.c`, `src/game/practice_commands.c`, `src/saturn/practice_icons.c`, `src/saturn/practice_font.c`, `src/saturn/practice_hud.c`, `src/game/practice_signal.c`, `src/game/psx_force_level.c`, `src/game/force_progress.c`, `src/game/psx_force_target.c`, `src/game/ball_rules.c`, `src/game/ball_flow.c`, `src/game/ball_hud.c`, `src/game/ball_backdrop.c`, `src/game/ball_ai.c`, `src/game/ball_pose.c`, `src/game/ball_light.c`, `src/game/psx_force_walls.c`, `src/game/psx_force_camera.c`, `src/game/psx_camera.c`,
  `src/game/psx_match_camera.c`, `src/game/psx_motion.c`,
  `src/game/stage_backdrop.c`, `src/game/stage_rules.c`,
  `src/game/input_history.c`, `src/game/psx_reaction.c`,
  `src/game/move_index.c`, `src/game/attack_records.c`,
  `src/game/psx_ai.c`, `src/game/psx_ai_game.c`, `tools/psx_ai_flat.c`,
  `scripts/extract_psx_sfx.py` (sound codes, among them Tekken Ball's, playback rate and the PS-ADPCM rule from
  `docs/research/code/sound.md` and `formats/vab-banks.md`), and
  `src/game/psx_blend_math.c` adapt
  grounded physics, original hit transaction/reaction queuing and KO collapse,
  root/attack placement, exact integer collision, normal arena bounds, body
  spheres/separation, blend matrix normalization and scaling,
  clock advancement, queued move starts and
  branch scheduling from the pinned research's `tools/research/fight_sim.py`
  and `fight_math.py`, plus body profiles from
  `remake/core/combat/combat.gd`, procedural head tracking from
  `remake/core/fighter/fighter_animation.gd` and result classification from
  `remake/core/fight/round_flow.gd` (with Tekken Ball's deciding-point
  replays, serve side and result from its `_ball_replays` and `_ball_result`),
  plus selective round placement from `remake/core/fight/fight_simulation.gd`
  and Tekken Ball's court-end placement from `remake/core/ball/tekken_ball.gd`,
  and replay state/pose hooks from
  `remake/core/fight/replay_state.gd` (with Tekken Ball's replay start, speed
  and end), plus the fight camera director, view
  matrix, backdrop turn, camera streams, round-end phases and shake from
  `remake/core/camera/camera_director.gd`, `camera_math.gd`,
  `view_matrix.gd`, `backdrop_turn.gd`, `camera_reel.gd`, `camera_phase.gd`
  and `camera_shake.gd`, the GTE projection from `remake/core/math/gte.gd`,
  with original camera edge bugs 53/54/55 from
  `docs/research/code/game-bugs.md` preserved in faithful mode,
  and the camera's place in the fight frame (its fighter inputs, the screen
  joint and the landing and move-event shakes) from
  `remake/core/fight/fight_simulation.gd` and
  `remake/core/fighter/fighter_animation.gd`, plus the stage panorama's
  placement (scale, height and turn) from `docs/research/code/stages.md` and
  `remake/presentation/stage/stage_view.gd`, plus PairwiseDistances and its
  off-screen stand-in, the throw link and arena partner correction from
  `remake/core/combat/combat.gd`, the throw situation code, MoveStartAll's
  throw order, ThrowVictimStart, the thrower and victim starts and throw
  pairing, MoveBranchStep's branch window and the attack segment count
  from `remake/core/fighter/move_system.gd`, the built-in attack
  descriptors from `remake/core/combat/attack_records.gd`, the merged move
  index from `remake/core/fight/fight_simulation.gd`, MoveTotalDamage from
  `remake/content/move_row.gd`, RoundFlow's win-pose draw from
  `remake/core/fight/round_flow.gd`, the double tap from
  `tools/research/fight_sim.py`, and the round gap and placement
  resets from `remake/core/fight/fight_simulation.gd` and
  `docs/research/code/fight-frame.md`, plus the CPU opponent (AiUpdate,
  AiInitRound, AiReset and their helpers) from `tools/research/ai_sim.py` and
  `ai_update.py`, and the bank linking it reads (DivmotLinkBank's relocated
  pointers) from `docs/research/formats/divmot-banks.md`, to C.
  These files are under [PolyForm Noncommercial 1.0.0](https://polyformproject.org/licenses/noncommercial/1.0.0/),
  not MIT. Required Notice: Copyright (c) 2026 n0madic.
  Its header identifies the changes. Builds linking this adaptation include
  that separately licensed component; the local MIT license does not replace
  its terms.

The projected fighter vertex exchange and per-part projection in
`src/game/psx_vertex_exchange.[ch]`, `src/game/psx_vertex_project.[ch]`,
and `src/game/psx_projected_mesh.[ch]`,
and camera/joint matrix composition in `src/game/psx_camera.c`, adapt the
Tekken3Remake research in `docs/research/formats/3dmk-models.md` and
`tools/research/projection_sim.py`. Required Notice: Copyright (c) 2026
n0madic. These adaptations are subject to PolyForm Noncommercial 1.0.0.

MIT terms on this project's independently written code do not relicense or
grant permissions for Tekken 3 data, LibSaturn, or Tekken3Remake code.
Future contributions must keep imported materials and their license records
separate and must not publish proprietary converted game assets.

`scripts/extract_psx_stage_music.py` uses the pinned Tekken3Remake XA stream
tables and media decoder. Required Notice: Copyright (c) 2026 n0madic.
This adaptation is subject to PolyForm Noncommercial 1.0.0.

`scripts/arcade_raycast.py`, `scripts/build_arcade_stage_packs.py` and
`scripts/arcade_layer_budget.py` use the pinned Tekken3Remake arcade decoder
(`tools/remake_import/arcade.py`) and adapt its sky, floor and texture rules,
scene placement from `remake/presentation/stage/stage_view.gd` and the initial
carousel pose from `tools/research/arcade_props_sim.py`. Required Notice:
Copyright (c) 2026 n0madic. These adaptations are subject to PolyForm
Noncommercial 1.0.0.

The cart image builder `scripts/build_arcade_cart.py` and the Saturn loader
`src/saturn/arcade_cart.c` use the hardware observations in
`docs/RAM_CART_60FPS_STUDY.md`. The T3S1 layout is local to this project.
