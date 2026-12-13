/* SPDX-License-Identifier: LicenseRef-PolyForm-Noncommercial-1.0.0
 * Required Notice: Copyright (c) 2026 n0madic
 * https://polyformproject.org/licenses/noncommercial/1.0.0/
 * Integration of pinned Tekken3Remake HitApply, HitCopySlotFlags and grounded
 * HitSelectReaction/MoveStep order. Changes: typed pair-atomic state and
 * sparse private reaction records. No prototype damage or timing policy.
 * Includes immediate USA VS KO collapse. Air reactions, reversals and throw
 * pairing remain unsupported by this bounded transaction.
 * See NOTICE.md and third_party/Tekken3Remake/LICENSE.md. */
#include "sim_profile.h"
#include "psx_match.h"

#if defined(T3_PSX_BALL)
#define BALL_CHARGE(m) ((m)->ball_hit.charge)
/* A charged ball's hit is made by the stand-in record: the hitter's, copied when the ball was struck (0x800AC808). */
#define ATTACKER_PTR(m,idx,from_ball) ((from_ball)&&(m)->ball_hit.stand_in?(m)->ball_hit.stand_in:&(m)->fighter[idx])
#else
#define BALL_CHARGE(m) 0
#define ATTACKER_PTR(m,idx,from_ball) (&(m)->fighter[idx])
#endif
/* vm and ground are staged (copied from the fighter) only when this transaction
 * changes more than ground's last_damage and hit_clean: a hit, or a KO. Until
 * then those two wait in the scalars below, and publishing writes just them.
 * Each store leaves the SH-2 for the bus, at about 7.7 cycles on the Slave
 * (docs/PERF_PLAN_2026-12-11.md), and most ticks have no hit. */
typedef struct {
    t3_move_vm_t vm;
    t3_psx_ground_state_t ground;
    t3_psx_hit_apply_result_t hit;
    uint8_t got_hit,collapsed,attacker,forced_in,full;
#if T3_PSX_FIGHTERS>2
    int32_t score; /* Tekken Force: the points this hit adds (before the x10) */
#endif
    int16_t freeze;
    __typeof__(((t3_psx_ground_state_t*)0)->last_damage) last_damage;
    __typeof__(((t3_psx_ground_state_t*)0)->hit_clean) hit_clean;
} staged_t;
static void stage(staged_t* s,const t3_psx_fighter_t* f) {
    if(!s->full){s->vm=f->vm;s->ground=f->ground;s->full=1;}
}
/* After the preview: stages vm and ground with the scalars the preview set. */
static void stage_after_preview(staged_t* s,const t3_psx_fighter_t* f) {
    if(s->full)return;
    stage(s,f);
    s->ground.last_damage=s->last_damage;s->ground.hit_clean=s->hit_clean;
}
static int16_t abs_damage(int16_t n) {
    int32_t v=n<0?-(int32_t)n:n;
    return (int16_t)(v<32768?v:v-65536);
}
#if T3_PSX_FIGHTERS==2
#define HIT_ATTACKER(match,i) (1u-(i))
#define ATTACKER_COUNT 1u
#define ATTACKER_AT(match,i,k) HIT_ATTACKER(match,i)
#define GATE_OF(match,i,aa) (&(match)->fighter[aa].hit_gate)
#else
#define ATTACKER_COUNT (T3_PSX_FIGHTERS-1u)
#define ATTACKER_AT(match,i,k) ((k)<(i)?(k):(k)+1u)
#define GATE_OF(match,i,aa) (&(match)->fighter[aa].pair_gate[i])
/* The fighter the defender's own opponent index names: the default for what no hit decides. */
#define HIT_ATTACKER(match,i) T3_PSX_OPP(match,i)
#endif
#define GATE_APPLIES(match,i,a) 1
/* HitApply copies the attacker's AttackVelocity (0x80040CF8): its first attack segment's end minus its start; the
 * attacker is that of the last slot used. */
#ifdef T3_PSX_FIGHTERS
#define FORCED_NO_DIR(a) ((a)->ground.forced_hit)   /* a thrown body has no strike direction */
#else
#define FORCED_NO_DIR(a) 0
#endif
static void set_hit_dir(staged_t* s,const t3_psx_fighter_t* attacker) {
    const t3_world_segment_t* g=&attacker->strike.segments[0];
    s->ground.hit_dir=(attacker->projectile_hit||FORCED_NO_DIR(attacker))?(t3_vec3i_t){0,0,0}:
        (t3_vec3i_t){(int32_t)((uint32_t)g->end.x-(uint32_t)g->start.x),
        (int32_t)((uint32_t)g->end.y-(uint32_t)g->start.y),(int32_t)((uint32_t)g->end.z-(uint32_t)g->start.z)};
}
/* HitSelectReaction for a staged defender that took a hit: the reaction record's move, queued over what was pending. */
static int select_reaction(const t3_psx_match_config_t* c,staged_t* s,const t3_psx_fighter_t* f,const t3_psx_fighter_t* attacker,int air) {
    t3_psx_hit_candidate_t forced=s->hit.slots[(unsigned)s->hit.best_slot];
    if(air){forced.airborne=1;forced.guarded=0;} /* the alternate KO selects as if the defender were in the air */
    const t3_psx_hit_candidate_t* best=&forced;
    t3_psx_reaction_facts_t reaction_facts={0};
    reaction_facts.defender_state=(uint16_t)s->ground.state;
    reaction_facts.facing_quadrant=s->ground.facing_quadrant;reaction_facts.in_air=s->ground.in_air;
    /* (HitApply's hit_dir, the attacker's AttackVelocity, was copied before this: see set_hit_dir) */
    reaction_facts.defender_slot=f->vm.slot;reaction_facts.defender_pose_frame=f->vm.clock.pose_frame;
    reaction_facts.defender_root_y=s->ground.root.y;reaction_facts.hit_dir_y=s->ground.hit_dir.y;
    reaction_facts.attacker_bank=attacker->vm.bank?attacker->vm.bank->bank_type:0u;
    reaction_facts.attacker_slot=attacker->vm.slot;
    reaction_facts.attacker_pending_slot=attacker->vm.pending_valid?(int32_t)attacker->vm.pending_slot:-1;
    if(s->forced_in && c->forced_reaction) {
        /* HitApply: a forced hit takes the one forced reaction record whatever the attacker's move says. */
        t3_psx_hit_candidate_t record=*best;
        record.reaction_kind=T3_HIT_REACTION_RECORD;record.reaction_word=0;
        if(!t3_psx_reaction_select_sparse(&record,&reaction_facts,c->forced_reaction,44u,
                          c->ground_tables.air_kinds,&s->hit.reaction))return 0;
    } else
#ifdef T3_PSX_FIGHTERS
    if(best->reaction_kind==T3_HIT_REACTION_THROW_SLOT) {
        /* a throw that reaches the hit: the victim's slot comes from the throw table */
        t3_psx_reaction_tables_t tables={0};
        tables.throw_victim_slots=c->throw_victim_slots;tables.throw_slots_size=c->throw_victim_slots_size;
        tables.air_kinds=c->ground_tables.air_kinds;
        if(!t3_psx_reaction_select(best,&reaction_facts,&tables,&s->hit.reaction))return 0;
    } else
#endif
    if(!t3_psx_reaction_select_sparse(best,&reaction_facts,c->reactions,c->reactions_size,
                      c->ground_tables.air_kinds,&s->hit.reaction))return 0;
    if(s->hit.reaction.air) {
        /* AirReactionKind writes the kind and ground offset at once. */
        s->ground.air_kind=s->hit.reaction.air_kind;
        s->ground.ground_offset=s->hit.reaction.ground_offset;
    }
    s->hit.reaction_known=1;
    if(s->hit.reaction.selected) {
        /* A reaction replaces an already queued input/continuation;
         * MoveStep leaves the last branch window (+0x6C) in place. */
        s->hit.prior_pending_valid=s->vm.pending_valid;s->hit.prior_pending_slot=s->vm.pending_slot;
        s->vm.pending_valid=0;
        if(!t3_move_vm_queue(&s->vm,s->hit.reaction.move_slot,s->hit.reaction.transition,
             1u,f->vm.clock.pose_frame,s->vm.branch_window))return 0;
    }
    return 1;
}
int T3_SIM_IMPL(t3_psx_match_apply_hits)(t3_psx_match_t* match) {
    staged_t staged[T3_PSX_FIGHTERS];
    const t3_psx_match_config_t* c;
    if(!match || !match->config || !match->config->enable_combat)return 0;
    c=match->config;
#if T3_PSX_FIGHTERS>2
    /* MoveStepAll steps the records in this order, each defender reading what the ones before it left (an enemy
     * that took the alternate KO has attack class 1, which gives its opponent no move reaction). */
    uint8_t ko_alt[T3_PSX_FIGHTERS]={0};
    static const uint8_t step_odd[3]={0,1,2},step_even[3]={1,0,2};
#endif
    for(unsigned idx=0;idx<T3_PSX_FIGHTERS;++idx) {
#if T3_PSX_FIGHTERS>2
        const unsigned i=(match->frame_counter&1u)?step_odd[idx]:step_even[idx];
#else
        const unsigned i=idx;
#endif
        const unsigned a=HIT_ATTACKER(match,i);
        const t3_psx_fighter_t *f=&match->fighter[i],*attacker=&match->fighter[a];
        t3_psx_hit_apply_frame_t frame={0};t3_psx_hit_facts_t slot_facts[2]={{0},{0}};unsigned slot_attacker[2]={a,a};t3_move_record_t slot_move[2];
        staged_t* s=&staged[i];
        s->full=0;s->got_hit=0;s->collapsed=0;s->freeze=0;s->forced_in=0;
        frame.health_q16=f->health_q16;frame.max_health_q16=f->health_max;
        /* Once the round is over a move's exchange events no longer change health. */
        /* Tekken Ball: only the ball does damage (HitApply restores health unless the attacker is the ball's record) */
#if defined(T3_PSX_BALL)
        const int from_ball=c->ball_court && match->ball_hit.pending && match->ball_hit.victim==i;
        frame.suppress_health_change=(uint8_t)((c->enable_rounds==2 && match->flow.no_damage) || c->practice || (c->ball_court && !from_ball));
#else
        const int from_ball=0;
        frame.suppress_health_change=(uint8_t)((c->enable_rounds==2 && match->flow.no_damage) || c->practice);
#endif
        frame.defender_extra=(t3_psx_hit_extra_t){f->events.extra_kind,f->events.extra_damage,f->ground.damage,f->ground.throw_state};
        frame.opponent_extra=(t3_psx_hit_extra_t){attacker->events.extra_kind,attacker->events.extra_damage,attacker->ground.damage,attacker->ground.throw_state};
        for(unsigned k=0;k<ATTACKER_COUNT;++k) {
            const unsigned aa=ATTACKER_AT(match,i,k);
            const t3_psx_fighter_t* atk=&match->fighter[aa];
            const t3_psx_hit_test_gate_t* g=GATE_OF(match,i,aa);
#if defined(T3_PSX_BALL)
            t3_psx_hit_test_gate_t ball_gate;
#endif
#if defined(T3_PSX_BALL)
            if(from_ball) {
                /* the charged ball's hit: accepted on the cylinder the ball touched, with the attacker's freeze */
                __builtin_memset(&ball_gate,0,sizeof ball_gate);
                ball_gate.status=T3_HIT_GATE_ACCEPT;ball_gate.hit_slot=0;ball_gate.zone=(int8_t)match->ball_hit.zone;ball_gate.segment=0;
                ball_gate.hit_freeze_in=atk->vm.move.hit_freeze;ball_gate.set_defender_got_hit=1;
                g=&ball_gate;
            }
#endif
            if(g->status!=T3_HIT_GATE_ACCEPT || !GATE_APPLIES(match,i,aa) || (match->reversal_cancelled&(1u<<i)))continue;
            if(g->hit_slot<0 || g->hit_slot>1 || g->zone<0 || g->zone>=14)return 0;
            t3_psx_hit_facts_t* facts=&slot_facts[(unsigned)g->hit_slot];
            stage(s,f);
            s->ground.fixed_facing=0;
            if(!t3_psx_ground_angles(&s->ground,&atk->ground,&c->ground_tables))return 0;
            facts->attacker_damage=from_ball?BALL_CHARGE(match):atk->ground.damage;facts->defender_damage=f->ground.damage;
            facts->defender_guard=f->ground.guard;facts->defender_rel_angle=s->ground.relative_angle;
            facts->defender_pose_frame=f->vm.clock.pose_frame;facts->defender_active_first=f->vm.move.active_first;
            facts->defender_state=(uint16_t)f->vm.move.state_word;
            facts->juggle_count=(uint16_t)f->ground.juggle_count;
            /* The close reaction reads g_fighterDistance (fighter 0's). */
            facts->fighter_distance=match->fighter_distance;
            facts->attacker_power=atk->ground.power_timer!=0;facts->defender_power=f->ground.power_timer!=0;
            facts->chip_enabled=c->chip_enabled;facts->defender_in_air=f->ground.in_air!=0;
            {
                /* HitClassify: the close entry of the attacking move (+0x34). */
                const size_t close=4u*atk->vm.move.close_reaction;
                if(atk->vm.move.close_reaction && c->close_reactions && close+4u<=c->close_reactions_size) {
                    const uint8_t* p=c->close_reactions+close;
                    facts->close_reaction_word=(uint16_t)(p[0]|(p[1]<<8));
                    facts->close_threshold=(uint32_t)(int32_t)(int16_t)(uint16_t)(p[2]|(p[3]<<8));
                    facts->close_table_available=1;
                }
            }
            /* A forced hit strikes with the unblockable attack word whatever the move says. */
            slot_move[(unsigned)g->hit_slot]=atk->vm.move;
            if(atk->ground.attack_override)slot_move[(unsigned)g->hit_slot].attack_word=atk->ground.attack_override;
            if(from_ball)slot_move[(unsigned)g->hit_slot].attack_word=0xFFFFu;   /* the stand-in's attack word (+0x64) */
            frame.slots[(unsigned)g->hit_slot]=(t3_psx_hit_slot_input_t){1,(uint8_t)aa,(uint8_t)g->zone,&slot_move[(unsigned)g->hit_slot],facts};
            s->forced_in=atk->ground.forced_hit;
            slot_attacker[(unsigned)g->hit_slot]=aa;
            s->got_hit=1;s->freeze=g->hit_freeze_in;
            s->ground.hit_cooldown=g->hit_cooldown;s->ground.was_hit_this_move=1;
        }
        if(!t3_psx_hit_apply_preview(&frame,&s->hit))return 0;
        s->last_damage=abs_damage(s->hit.slot_damage);s->hit_clean=s->hit.hit_clean;
        if(s->full){s->ground.last_damage=s->last_damage;s->ground.hit_clean=s->hit_clean;}
        if(c->practice && c->practice_counter[i&1u] && !f->ground.in_reaction && s->hit.hit_clean)s->hit.counter=1;
#if T3_PSX_FIGHTERS>2
        /* HitApply in mode 8 (combat.gd _force_score): an enemy's damage taken from the player or a forced hit, and twice
         * the extra damage, scored ten points each. */
        s->score=0;
        if(c->start_force && f->ground.is_cpu) {
            if(s->got_hit)
                for(unsigned k=0;k<2u;++k)
                    if(frame.slots[k].used && (slot_attacker[k]==0u || match->fighter[slot_attacker[k]].ground.forced_hit))
                        s->score+=(int16_t)slot_facts[k].attacker_damage;
            if(s->hit.extra_damage>0)s->score+=2*s->hit.extra_damage;
        }
#endif
        if(s->full)s->ground.hit_clean=s->hit.hit_clean;
        else s->hit_clean=s->hit.hit_clean;
        if(s->got_hit) {
            set_hit_dir(s,ATTACKER_PTR(match,slot_attacker[frame.slots[1].used?1u:0u],from_ball));
            const unsigned atk=slot_attacker[(unsigned)s->hit.best_slot];
#if T3_PSX_FIGHTERS>2
            const int no_reaction=c->start_force && ko_alt[atk];
#else
            const int no_reaction=0;
#endif
            if(!no_reaction && !select_reaction(c,s,f,ATTACKER_PTR(match,atk,from_ball),0))return 0;
        }
        s->attacker=(uint8_t)slot_attacker[s->got_hit?(unsigned)s->hit.best_slot:0u];
#if T3_PSX_FIGHTERS>2
        if(c->start_force && !c->collapse_on_ko && s->hit.health_q16==0 && s->hit.hit_clean) {
            /* Without the USA versus collapse, a KO from a standing or crouching stance is thrown into the air:
             * the in-air reaction is selected again (MoveStep's alternate KO). */
            stage_after_preview(s,f);
            const t3_move_record_t* next=s->vm.pending_valid?&s->vm.pending_move:&s->vm.move;
            if(next->stance_slot==3u || next->stance_slot==40u) {
                const __typeof__(s->hit.prior_pending_valid) valid=s->hit.prior_pending_valid;
                const __typeof__(s->hit.prior_pending_slot) slot=s->hit.prior_pending_slot;
                s->ground.in_air=1;s->hit.guarded=0;s->hit.hit_clean=1;s->ground.guard=0;
                if(!select_reaction(c,s,f,&match->fighter[s->attacker],1))return 0;
                s->hit.prior_pending_valid=valid;s->hit.prior_pending_slot=slot;
                ko_alt[i]=1;
            }
        }
#endif
    }
    /* USA VS FighterCollapse runs immediately in MoveStepAll on a clean KO,
     * after selecting the ordinary reaction. It does not wait for next tick. */
    for(unsigned i=0;i<T3_PSX_FIGHTERS;++i) {
        staged_t* s=&staged[i];
        if(c->start_force)continue; /* the alternate KO was taken in the loop above, in MoveStep's order */
        if(s->hit.health_q16==0 && s->hit.hit_clean) {
            stage_after_preview(s,&match->fighter[i]);
            stage_after_preview(&staged[s->attacker],&match->fighter[s->attacker]);
            const t3_move_record_t* next=s->vm.pending_valid?&s->vm.pending_move:&s->vm.move;
            int collapse=next->stance_slot==3u || next->stance_slot==40u ||
                         (!(next->state_word&4u) && !next->air_start);
            if(!c->collapse_on_ko)return 0; /* the alternate airborne KO is not yet ported */
            if(collapse) {
                t3_move_record_t previous=s->vm.move;
                const t3_move_start_facts_t facts={s->got_hit,0,s->freeze,
                                                   (int16_t)s->vm.clock.pose_frame};
                s->hit.collapsed=1;s->hit.prior_slot=s->vm.slot;
                s->hit.prior_pose_frame=(uint16_t)s->vm.clock.pose_frame;s->hit.prior_attack_word=s->vm.move.attack_word;
                s->vm.pending_valid=0;s->vm.clock.pose_frame=1;
                if(!t3_move_vm_queue(&s->vm,0xD66u,6u,1u,1,-1) ||
                   t3_move_vm_begin(&s->vm,facts)!=1)return 0;
                s->hit.guarded=0;s->hit.hit_clean=1;s->ground.guard=0;
                if(!t3_psx_ground_start(&s->ground,&staged[s->attacker].ground,&s->vm,&previous,
                        &c->ground_tables,0,0,facts,&s->hit.reaction,0))return 0;
                s->collapsed=1;
            }
        }
    }
    /* Publish only after both actors, including their destination rows, pass. */
    for(unsigned i=0;i<T3_PSX_FIGHTERS;++i) {
        t3_psx_fighter_t* f=&match->fighter[i];const staged_t* s=&staged[i];
        if(s->full){f->vm=s->vm;f->ground=s->ground;}
        else{f->ground.last_damage=s->last_damage;f->ground.hit_clean=s->hit_clean;}
        f->hit=s->hit;
        f->ground.forced_hit_in=s->forced_in;
        f->health_q16=s->hit.health_q16;f->got_hit=s->got_hit;f->hit_freeze_in=s->freeze;
        if(s->got_hit && s->hit.reaction.selected)f->reaction=s->hit.reaction;
        /* FightFrame clears +0xCF/+0xD3 immediately before HitApply. A hit
         * writes this frame's outcome; without one the flags stay clear. */
        f->last_guarded=s->hit.guarded;f->last_counter=s->hit.counter;
#if T3_PSX_FIGHTERS>2
        if(s->score)match->force.score=(uint32_t)((int32_t)match->force.score+s->score*10);
#endif
        if(s->got_hit){if(s->hit.guarded)++f->registered_blocks;else ++f->registered_hits;}
        if(s->got_hit)f->last_attacker=s->attacker;
        if(s->collapsed)f->last_guarded=0;
#if T3_PSX_FIGHTERS>2
        f->contact=0;
        /* HitTest's pairs run on the roles' player, target and other enemy, so each attacker meets its defenders
         * in that order ((P,T),(T,P),(P,O),(O,P),(T,O),(O,T), as in contacts()): the last that landed is kept. */
        const unsigned target=match->opponent[0]==2u?2u:1u,roles[3]={0u,target,3u-target};
        for(unsigned k=0;k<3u;++k) {
            const unsigned d=roles[k];
            if(d!=i && f->pair_gate[d].status==T3_HIT_GATE_ACCEPT && !(match->reversal_cancelled&(1u<<(i+2u)))) {
                f->contact=1;f->hit_done_for[d]=1;f->last_hit_target=(uint8_t)d;
            }
        }
        if(f->contact){f->hit_done=f->hit_done_for[T3_PSX_OPP(match,i)];f->contact_this_move=1;}
#else
        f->contact=f->hit_gate.status==T3_HIT_GATE_ACCEPT &&
            !(match->reversal_cancelled&(1u<<(i+2u)));
        if(f->contact){f->hit_done=1;f->contact_this_move=1;}
#endif
        if(s->collapsed){f->ko_collapse=1;f->hit_done=0;f->started=1;
            f->taps.condition_used=0;
            f->blend_guarded_previous=0;f->blend_in_reaction=1;}
#if T3_PSX_FIGHTERS>2
        f->whiffed=match->whiff_pairs[i]; /* decided pair by pair, as HitTest runs */
#else
        f->whiffed=(uint8_t)(f->vm.clock.pose_frame==f->vm.move.active_last && !f->contact_this_move);
#endif
    }
    match->reversal_cancelled=0;
#if defined(T3_PSX_BALL)
    match->ball_hit.pending=0;
#endif
    return 1;
}
T3_SIM_WRAP(int,t3_psx_match_apply_hits,T3_SIM_HITS,
    (t3_psx_match_t* match),
    (match))
