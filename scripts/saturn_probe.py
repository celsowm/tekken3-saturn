#!/usr/bin/env python3
"""Run the external Ymir harness and decode the matching SH-2 diagnostics.

No emulator or retail data is bundled. A run certifies injected execution,
not CD boot. All outputs, including captures, should stay in an ignored path.
"""
import argparse
import hashlib
import json
import os
import re
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import saturn_workload

ROOT = Path(__file__).resolve().parents[1]
PREFIX = ('magic version frame_serial vblanks sim_ticks sim_steps_last_frame '
          'loop_rate_x10 frame_work_ms faces_submitted faces_flushed '
          'faces_culled faces_rejected commands_used commands_capacity '
          'late_swaps draw_waits draw_timeouts first_error').split()
PAIRS = ('pad_connected pad_held pad_pressed fighter_x fighter_z health '
         'attack attack_age guarding crouching stun').split()
TAIL = 'round wins0 wins1 round_done match_done winner timer hits blocks'.split()
WORDS = len(PREFIX) + 2 * len(PAIRS) + len(TAIL)
PSX_FIELDS = [
    ('psx_logic_active', 'I', 1), ('psx_move_slot', 'H', 2),
    ('psx_move_frame', 'H', 2), ('psx_attack_word', 'H', 2),
    ('psx_transitions', 'I', 2), ('psx_attack_segments', 'B', 2),
    ('psx_attack_decode_errors', 'I', 2), ('psx_pose_status', 'B', 2),
    ('psx_pose_frames', 'B', 2), ('psx_motion_root', 'h', 6),
    ('psx_fk_valid_slots', 'I', 2), ('psx_fk_valid_model_parts', 'I', 2),
    ('psx_ik_valid_slots', 'I', 2), ('psx_skin_preview_applied', 'B', 2),
    ('psx_hurt_zones_ready', 'B', 2), ('psx_hurt_head_local_y', 'i', 2),
    ('psx_fk_root_xx', 'h', 2), ('psx_shadow_contact_status', 'B', 2),
    ('psx_shadow_contact_zone', 'b', 2), ('psx_shadow_contact_edges', 'I', 2),
    ('psx_shadow_overlap_frames', 'I', 2), ('psx_event_status', 'B', 2),
    ('psx_extra_kind', 'B', 2), ('psx_extra_damage', 'B', 2),
    ('psx_events_fired', 'H', 2),
    ('snapshot_epoch', 'I', 1),
]
ASSET_FIELDS = [(name,'I',1) for name in (
    'model_archive_bytes','model_texture_count','model_texture_vram_bytes',
    'skin_work_ms','render_work_ms','submitted_frames')]
LIFECYCLE_FIELDS=[('psx_lifecycle_active','I',1)]+[(name,'h',2) for name in (
    'psx_pending_slot','psx_root_frame','psx_move_age','psx_freeze','psx_hold_frames')]

OWNED_FIELDS=[('psx_owned_active','I',1),('psx_health_q16','i',2),
              ('psx_world_root','i',6),('psx_anchor','i',6)]

BODY_FIELDS=[('psx_body_active','I',1),('psx_body_contacts','I',2),('psx_body_push','i',6)]

CONTACT_FIELDS=[('psx_contact_active','I',1),('psx_geometry_status','I',2),
                ('psx_contact_zone','i',2),('psx_hit_gate','I',2),('psx_contact_frames','I',2)]

COMBAT_FIELDS=[('psx_combat_active','I',1)]+[(name,kind,2) for name,kind in (
    ('psx_registered_hits','I'),('psx_registered_blocks','I'),('psx_unsupported_moves','I'),
    ('psx_damage_last_tick','i'),('psx_reaction_slot','i'),('psx_reaction_transition','i'),
    ('psx_hit_done','I'),('psx_guarded_last_tick','I'),('psx_ko_collapse','I'))]
ROUND_FIELDS=[('psx_round_flow_active','I',1)]+[(name,'i',1) for name in (
    'psx_round_state','psx_round_counter','psx_round_hold','psx_replay_mode',
    'psx_replay_record','psx_replay_play','psx_replay_mark')]+[(name,'I',1) for name in (
    'psx_replay_recorded','psx_replay_epoch')]
SCHEDULE_FIELDS=[(name,'I',1) for name in (
    'elapsed_fields_last','observed_fields','discarded_fields','scheduled_ticks')]
THROW_FIELDS=[('psx_throw_state','h',2),('psx_camera_throw_player','h',1),
              ('psx_camera_thrower','h',1),('psx_in_throw','B',2),
              ('psx_attack_pending','B',2)]

class IncompleteSnapshotError(ValueError):
    """Guest was stopped while publishing its diagnostic snapshot."""


def merge_cpu_tape(events, cpu, ai_calls):
    """Keep both pad streams unless a CPU stream actually drove player 2."""
    if events and not ai_calls:
        return events
    ticks = sorted({e[0] for e in events} | {c[0] for c in cpu} | {0})
    merged = []
    for tick in ticks:
        pad = next((e for e in reversed(events) if e[0] <= tick), [tick, 0, 0, 0, 0])
        ai = next((c for c in reversed(cpu) if c[0] <= tick), (tick, 0, 0))
        merged.append([tick, pad[1], pad[2], ai[1], ai[2]])
    return merged


def decode(raw):
    if len(raw) < WORDS * 4:
        raise ValueError('truncated diagnostics')
    values = list(struct.unpack_from('>' + 'I' * WORDS, raw))
    result = dict(zip(PREFIX, values[:len(PREFIX)]))
    if result['magic'] != 0x54334431 or result['version'] not in range(12,27):
        raise ValueError('unsupported diagnostics magic/version')
    at = len(PREFIX)
    for name in PAIRS:
        result[name] = values[at:at + 2]
        at += 2
    result.update(zip(TAIL, values[at:]))
    for name in ('fighter_x', 'fighter_z'):
        result[name] = [x if x < 0x80000000 else x - 0x100000000
                        for x in result[name]]
    for name in ('winner', 'first_error'):
        if result[name] >= 0x80000000:
            result[name] -= 0x100000000
    if not result['frame_serial']:
        raise ValueError('guest has not published a gameplay frame')
    at = WORDS * 4
    extended=PSX_FIELDS+(ASSET_FIELDS if result['version']>=13 else [])
    extended+=LIFECYCLE_FIELDS if result['version']>=14 else []
    extended+=OWNED_FIELDS if result['version']>=15 else []
    extended+=BODY_FIELDS if result['version']>=16 else []
    extended+=CONTACT_FIELDS if result['version']>=17 else []
    extended+=[('psx_gate_frames','I',2)] if result['version']>=18 else []
    extended+=COMBAT_FIELDS if result['version']>=19 else []
    extended+=ROUND_FIELDS if result['version']>=20 else []
    extended+=SCHEDULE_FIELDS if result['version']>=21 else []
    extended+=[('local_pose_cache','I',4)] if result['version']>=22 else []
    extended+=THROW_FIELDS if result['version']>=23 else []
    extended+=[('faces_skipped','I',1)] if result['version']>=24 else []
    extended+=[('vdp1_vram_free','I',1)] if result['version']>=25 else []
    extended+=[('images_at_tick_mark','I',8),('fields_at_tick_mark','I',8)] if result['version']>=26 else []
    for name, kind, count in extended:
        alignment = struct.calcsize('>' + kind)
        at = (at + alignment - 1) // alignment * alignment
        if at + alignment * count > len(raw):
            raise ValueError('truncated PSX diagnostics')
        data = list(struct.unpack_from('>' + kind * count, raw, at))
        result[name] = data[0] if count == 1 else data
        at += alignment * count
    if result['snapshot_epoch'] & 1:
        raise IncompleteSnapshotError('emulator stopped during diagnostic publication; choose a later checkpoint')
    return result


def symbols(elf, nm):
    output = subprocess.check_output([nm, '-S', '--defined-only', str(elf)], text=True)
    result = {}
    for line in output.splitlines():
        parts = line.split()
        if len(parts) == 4:
            result[parts[3]] = (int(parts[0], 16), int(parts[1], 16))
        elif len(parts) == 3:
            result[parts[2]] = (int(parts[0], 16), 0)
    return result


def decode_panic(raw):
    # The record grew from 44 to 80 bytes when sat_panic_info_t gained the
    # last-refusal origin; the prefix is unchanged and enough to identify it.
    if len(raw)<44:raise ValueError('truncated native panic record')
    magic,code,line,filename=struct.unpack('>Iii32s',raw[:44])
    if magic!=0x50414E43:return None
    return dict(code=code,line=line,file=filename.split(b'\0',1)[0].decode('utf-8',errors='replace'))

def disc_provenance(disc):
    result = {'disc_sha256': hashlib.sha256(disc.read_bytes()).hexdigest()}
    if disc.suffix.lower() == '.cue':
        files = re.findall(r'^\s*FILE\s+"([^"]+)"\s+BINARY\s*$', disc.read_text(), re.IGNORECASE | re.MULTILINE)
        if not files:raise ValueError('CUE has no quoted binary files')
        result['disc_files_sha256'] = {name:hashlib.sha256((disc.parent/name).read_bytes()).hexdigest() for name in files}
    return result

def run(args):
    build, out = args.build.resolve(), args.out.resolve()
    workload = saturn_workload.inspect(build)
    workload_profile = getattr(args, 'workload', 'diagnostic')
    saturn_workload.validate(workload, workload_profile)
    if workload_profile in saturn_workload.RELEASE_PROFILES and (args.profile or getattr(args, 'debug_profile', False)):
        raise ValueError(workload_profile + ' cadence excludes intrusive CPU profiling; use diagnostic')
    out.mkdir(parents=True, exist_ok=True)
    elf = args.elf or build / 'tekken3_saturn.elf'
    binary = build / 'tekken3_saturn.app.bin'
    syms = symbols(elf, args.nm)
    address, size = syms['_g_t3_diagnostics']
    start = syms['_start'][0]
    probe = args.probe or args.libsaturn / 'harness/build-macos/probe'
    disc = (getattr(args, 'disc', None) or build / 'disc/tekken3_saturn.iso').resolve()
    command = [str(probe.resolve()), '--iso', str(disc),
               '--bin', str(binary), '--bios', str(args.bios.resolve()),
               '--boot-frames', '90', '--frames', str(args.frames),
               '--out', str(out / 'ymir.json'),
               '--dump-mem', f'{address:#x}:{size}:{out / "diagnostics.bin"}',
               '--screenshot', f'{args.frames - 1}:{out / "screen.png"}',
               '--port-device', '1:pad', '--port-device', f'2:{args.port2}']
    if getattr(args,'backup_ram',None):
        # A persistent internal Backup RAM image (Ymir formats a missing one), shared by consecutive runs.
        command.extend(['--backup-ram',str(args.backup_ram.resolve())])
    for vram_range in getattr(args,'dump_vdp2_vram',[]):
        command.extend(['--dump-vram',vram_range])
    for field in getattr(args,'screenshot_frame',[]):
        if not 0<=field<args.frames:raise ValueError('screenshot frame must be inside the program run')
        command.extend(['--screenshot',f'{field}:{out / ("frame-"+str(field)+".png")}'])
    if getattr(args,'capture_inputs',False):
        for name,filename in [('_g_t3_input_tape_count','input-count.bin'),
                              ('_g_t3_input_tape_overflow','input-overflow.bin'),
                              ('_g_t3_input_tape','input-tape.bin')]:
            if name not in syms:
                if '_g_t3_cpu_tape' in syms:continue  # Slave simulation: only the CPU tape records
                raise ValueError('input recording requires a T3_CAPTURE_INPUT_TAPE=ON build')
            location,length=syms[name]
            command.extend(['--dump-mem',f'{location:#x}:{length}:{out / filename}'])
        for name,filename in [('_g_t3_cpu_tape_count','cpu-count.bin'),('_g_t3_cpu_tape_overflow','cpu-overflow.bin'),
                              ('_g_t3_cpu_tape','cpu-tape.bin')]:
            if name in syms:
                location,length=syms[name]
                command.extend(['--dump-mem',f'{location:#x}:{length}:{out / filename}'])
    if args.device_script:
        command.extend(['--device-script', str(args.device_script.resolve())])
    if getattr(args,'capture_audio',False):
        command.extend(['--dump-audio',str(out/'audio.s16le')])
    if getattr(args,'wram_low_fill',None) is not None:
        if not 0<=args.wram_low_fill<=255:raise ValueError('Low WRAM fill must be a byte')
        command.extend(['--wram-low-fill',str(args.wram_low_fill)])
    if getattr(args,'sh2_cache',None) is not None:
        command.extend(['--sh2-cache',args.sh2_cache])
    if getattr(args,'video_crop',None) and not getattr(args,'video_observations',False):
        raise ValueError('--video-crop requires --video-observations')
    if getattr(args,'video_observations',False):
        command.extend(['--video-observations',str(out/'video.csv')])
        if getattr(args,'video_crop',None):command.extend(['--video-crop',args.video_crop])
    if getattr(args,'debug_profile',False):
        command.extend(['--debug-profile',str(out/'debug'),
                        '--trace-from',str(args.trace_from),
                        '--trace-frames',str(args.trace_frames),
                        '--trace-capacity',str(args.trace_capacity)])
        for name in args.snapshot_symbol:
            symbol=name if name in syms else '_'+name
            if symbol not in syms:raise ValueError('missing snapshot symbol: '+name)
            command.extend(['--snapshot-pc',hex(syms[symbol][0])])
    dump_requests=list(getattr(args,'symbol_dumps',[]))
    if workload['configuration'].get('T3_OVERLAP_VDP1') in ('ON','1','TRUE'):
        dump_requests.append(('_g_t3_vdp1_overlap_frames','vdp1-overlap-frames.bin'))
    if workload['configuration'].get('T3_DIRECT_FACE_SPANS') in ('ON','1','TRUE'):
        dump_requests.append(('_g_t3_geometry_pairs','geometry-pairs.bin'))
        dump_requests.append(('_g_t3_cold_peak','cold-peak.bin'))
    if workload['configuration'].get('T3_FUSED_ACTOR_PREPARATION') in ('ON','1','TRUE'):
        dump_requests.append(('_g_t3_fused_actor_frames','fused-actor-frames.bin'))
    if workload['configuration'].get('T3_BRANCH_INPUT_FILTER') in ('ON','1','TRUE'):
        dump_requests.extend(('_g_t3_'+name,name.replace('_','-')+'.bin') for name in (
            'branch_filter_ready','branch_filter_used','branch_filter_words'))
    if int(workload['configuration'].get('T3_WORLD_POSE_CACHE_ENTRIES','0'))>0:
        dump_requests.extend(('_g_t3_'+name,name.replace('_','-')+'.bin') for name in (
            'world_cache_hits','world_cache_misses'))
    if workload['configuration'].get('T3_SHARE_ACTOR_RESOURCES') in ('ON','1','TRUE'):
        dump_requests.append(('_g_t3_shared_actor_resources','shared-actor-resources.bin'))
    if workload['configuration'].get('T3_ASSET_TOPOLOGY') in ('ON','1','TRUE'):
        dump_requests.append(('_g_t3_asset_topology_ready','asset-topology-ready.bin'))
    if workload['configuration'].get('T3_SLAVE_SIMULATION') in ('ON','1','TRUE'):
        for suffix in ('frames','jobs','ticks','pose_tick','pose_lag','max_wait_ms'):
            dump_requests.append(('_g_t3_slave_sim_'+suffix,'slave-simulation-'+suffix+'.bin'))
        dump_requests.append(('_g_t3_simulation_stack','simulation-stack.bin'))
    if workload['configuration'].get('T3_LOCAL_PSX_AI_TABLES'):
        dump_requests.extend(('_g_t3_ai_'+n,'ai-'+n.replace('_','-')+'.bin') for n in ('calls','ticks','max_ticks','reads','conditions','pad_hash'))
    if workload['configuration'].get('T3_LOCAL_SFX'):
        dump_requests.extend(('_g_t3_sfx_'+n,'sfx-'+n.replace('_','-')+'.bin') for n in (
            'played','play_frc','play_max_frc','update_frc','ko_voices','ram_used','ram_capacity','ram_high_water',
            'resident_sounds','voice_steals','failed_plays'))
        dump_requests.extend(('_g_t3_event_'+n,'event-'+n.replace('_','-')+'.bin') for n in (
            'overflow','hits','blocks','swings','sounds','popped'))
        dump_requests.extend(('_g_t3_sfx_'+n,'sfx-'+n.replace('_','-')+'.bin') for n in (
            'unmapped','unmapped_count','unmapped_seen','shared_plays','voice_plays'))
    if workload['configuration'].get('T3_COMPACT_CAMERA_SKIN') in ('ON','1','TRUE'):
        dump_requests.extend([('_g_t3_camera_skin_frames','camera-skin-frames.bin'),
                              ('_g_t3_camera_skin_fallbacks','camera-skin-fallbacks.bin')])
    if workload['configuration'].get('T3_COMPILED_RENDERER') in ('ON','1','TRUE'):
        dump_requests.extend([('_g_t3_compiled_skin_frames','compiled-skin-frames.bin'),
                              ('_g_t3_compiled_skin_fallbacks','compiled-skin-fallbacks.bin')])
    if workload['configuration'].get('T3_VERIFY_COMPILED_RENDERER') in ('ON','1','TRUE'):
        dump_requests.append(('_g_t3_compiled_skin_verified','compiled-skin-verified.bin'))
    if workload['configuration'].get('T3_NATIVE_COMMANDS') in ('ON','1','TRUE'):
        dump_requests.extend([('_g_t3_native_command_frames','native-command-frames.bin'),
                              ('_g_t3_cached_stage_faces','cached-stage-faces.bin')])
    if workload['configuration'].get('T3_VDP2_FLOOR') in ('ON','1','TRUE'):
        dump_requests.extend(('_g_t3_'+name,name.replace('_','-')+'.bin') for name in (
            'vdp2_floor_prepared','vdp2_floor_presented','vdp2_floor_updates'))
    if '_g_sat_last_panic' in syms:
        dump_requests.append(('_g_sat_last_panic','native-panic.bin'))
    for i,name in enumerate(getattr(args,'dump_symbol',[])):
        symbol=name if name in syms else '_'+name
        dump_requests.append((symbol,'symbol-'+str(i)+'.bin'))
    dump_manifest={}
    for symbol,filename in dump_requests:
        # Fighter packs have no KO fallback: the voices come from the combat events.
        if symbol=='_g_t3_sfx_ko_voices' and symbol not in syms:continue
        if symbol not in syms:
            if getattr(args,'allow_missing_dumps',False):
                print('skipping missing dump symbol: '+symbol,file=sys.stderr)   # stdout is the JSON report
                continue
            raise ValueError('missing dump symbol: '+symbol)
        location,length=syms[symbol]
        if not length:raise ValueError('dump symbol has no size: '+symbol)
        command.extend(['--dump-mem',f'{location:#x}:{length}:{out / filename}'])
        dump_manifest[symbol]=dict(file=filename,address=location,bytes=length,byte_order='big')
    for i,span in enumerate(getattr(args,'dump_range',[])):
        address,length=(int(part,0) for part in span.split(':'))
        command.extend(['--dump-mem',f'{address:#x}:{length}:{out / f"range-{i}.bin"}'])
    if getattr(args,'dump_vdp1',False):
        # End-of-run VDP1 VRAM (command banks, textures, Gouraud) and the raw
        # display framebuffer, for scripts/compare_vdp1_vram.py and byte diffs.
        command.extend(['--dump-mem',f'0x05c00000:{512*1024}:{out / "vdp1-vram.bin"}',
                        '--dump-fb',str(out/'vdp1-fb.bin')])
    if dump_requests:
        shutil.copyfile(build/'CMakeCache.txt',out/'capture.CMakeCache.txt')
    if args.profile or getattr(args,'debug_profile',False):
        # Preserve symbols beside sampled PCs before a later rebuild moves them.
        # These private ELF/map artifacts must remain outside Git.
        shutil.copyfile(elf,out/'profile.elf')
        map_path=elf.with_suffix('.elf.map')
        if map_path.exists():shutil.copyfile(map_path,out/'profile.map')
        shutil.copyfile(build/'CMakeCache.txt',out/'profile.CMakeCache.txt')
        if args.profile:
            for kind in ('pc', 'cycles', 'instructions', 'transfers'):
                command.extend(['--profile-' + kind, str(out / (kind + '.csv'))])
    with (out / 'probe.log').open('w') as log:
        subprocess.run(command, stdout=log, stderr=subprocess.STDOUT, check=True,
                       timeout=args.timeout)
    report = json.loads((out / 'ymir.json').read_text())
    if dump_manifest:(out/'symbol-dumps.json').write_text(json.dumps(dump_manifest,indent=2)+'\n')
    if (out/'native-panic.bin').exists():
        panic=decode_panic((out/'native-panic.bin').read_bytes())
        if panic:
            (out/'native-panic.json').write_text(json.dumps(panic,indent=2)+'\n')
            raise ValueError(f'native guest panic: {panic}')
    boot = report['boot']
    if not boot.get('injected') or not start <= boot['pc_after_run'] < start + binary.stat().st_size:
        raise ValueError('probe did not finish executing inside application')
    state = decode((out / 'diagnostics.bin').read_bytes())
    saturn_workload.validate(workload, workload_profile, state)
    optimizations={}
    for name in ('vdp1_overlap_frames','camera_skin_frames','camera_skin_fallbacks','geometry_pairs',
                 'fused_actor_frames',
                 'branch_filter_ready','branch_filter_used','branch_filter_words',
                 'world_cache_hits','world_cache_misses',
                 'shared_actor_resources',
                 'asset_topology_ready',
                 'slave_sim_frames','slave_sim_jobs','slave_sim_ticks',
                 'slave_sim_pose_tick','slave_sim_pose_lag','slave_sim_max_wait_ms',
                 'compiled_skin_frames','compiled_skin_fallbacks','compiled_skin_verified',
                 'native_command_frames','cached_stage_faces',
                 'vdp2_floor_prepared','vdp2_floor_presented','vdp2_floor_updates','sfx_played','sfx_play_frc','sfx_play_max_frc','sfx_update_frc','sfx_ko_voices','sfx_ram_used','sfx_ram_capacity','sfx_ram_high_water','sfx_resident_sounds','sfx_voice_steals','sfx_failed_plays','event_overflow','event_hits','event_blocks','event_swings','event_sounds','event_popped','sfx_unmapped','sfx_unmapped_count','ai_calls','ai_ticks','ai_max_ticks','ai_reads','ai_conditions','ai_pad_hash'):
        entry=dump_manifest.get('_g_t3_'+name)
        if entry:optimizations[name]=struct.unpack('>I',(out/entry['file']).read_bytes())[0]
    for name in ('shared_plays','voice_plays'):
        entry=dump_manifest.get('_g_t3_sfx_'+name)
        if entry:
            raw=(out/entry['file']).read_bytes()
            optimizations['sfx_'+name]=list(struct.unpack('>%dI'%(len(raw)//4),raw))
    seen=dump_manifest.get('_g_t3_sfx_unmapped_seen')
    if seen:
        raw=(out/seen['file']).read_bytes()
        count=min(16,optimizations.get('sfx_unmapped_count',0))
        optimizations['sfx_unmapped_seen']=[
            '%d:%d:%04X'%(w>>24,(w>>16)&255,w&0xFFFF) for w in struct.unpack('>%dI'%count,raw[:4*count])]
    if '_g_t3_simulation_stack' in dump_manifest:
        stack=(out/'simulation-stack.bin').read_bytes()
        if len(stack)!=saturn_workload.SLAVE_STACK_BYTES or any(b!=0xA5 for b in stack[:256]):
            raise ValueError('simulation stack guard damaged')
        first=next((i for i,b in enumerate(stack) if b!=0xA5),len(stack))
        optimizations['slave_sim_stack_used']=len(stack)-first
    saturn_workload.validate_optimizations(workload,workload_profile,optimizations)
    if state['first_error'] or state['draw_timeouts'] or state['commands_used'] > state['commands_capacity']:
        raise ValueError(f'guest rendering failed: {state}')
    if getattr(args,'capture_inputs',False):
        master=all((out/n).is_file() for n in ('input-count.bin','input-overflow.bin','input-tape.bin'))
        count=struct.unpack('>I',(out/'input-count.bin').read_bytes())[0] if master else 0
        overflow=struct.unpack('>I',(out/'input-overflow.bin').read_bytes())[0] if master else 0
        cpu_tape=(out/'cpu-count.bin').is_file()
        if overflow or count>512 or (count<1 and not cpu_tape):raise ValueError('input trace is empty or overflowed')
        raw=(out/'input-tape.bin').read_bytes() if master else b''
        events=[list(struct.unpack_from('>5I',raw,i*20)) for i in range(count)]
        if (out/'cpu-count.bin').is_file():
            # Merge the CPU's P2 input (a Slave-side tape) into a pad replay of the same fight.
            # A CPU tape also exists in two-pad fights, where it contains only
            # zeros. Do not replace the captured second pad in that case.
            cpu_count=struct.unpack('>I',(out/'cpu-count.bin').read_bytes())[0]
            if struct.unpack('>I',(out/'cpu-overflow.bin').read_bytes())[0]:raise ValueError('CPU input trace overflowed')
            cpu_raw=(out/'cpu-tape.bin').read_bytes()
            cpu=[struct.unpack_from('>3H',cpu_raw,i*6) for i in range(cpu_count)]
            events=merge_cpu_tape(events,cpu,optimizations.get('ai_calls',0))
        (out/'input-tape.json').write_text(json.dumps(dict(events=events,
            final_tick=state['sim_ticks'],scope='Captured relative simulation inputs; no guest state injection'),indent=2)+'\n')
    provenance = {}
    for name, path in [('app', binary), ('iso', build / 'disc/tekken3_saturn.iso'),
                       ('probe', probe), ('bios', args.bios)]:
        provenance[name + '_sha256'] = hashlib.sha256(path.read_bytes()).hexdigest()
    provenance.update(disc_provenance(disc))
    for name, path in [('project', ROOT), ('libsaturn', args.libsaturn),
                       ('research', ROOT / 'third_party/Tekken3Remake')]:
        revision = subprocess.run(['git', '-C', str(path), 'describe', '--always', '--dirty'],
                                  capture_output=True, text=True)
        provenance[name + '_revision'] = revision.stdout.strip() if revision.returncode == 0 else None
    result = dict(emulator_frames=args.frames, cd_boot_validated=False,
                  elf_sha256=hashlib.sha256(elf.read_bytes()).hexdigest(),
                  diagnostics_address=address, provenance=provenance, command=command, state=state,
                  workload_profile=workload_profile, workload=workload,optimizations=optimizations)
    (out / 'observation.json').write_text(json.dumps(result, indent=2) + '\n')
    if getattr(args,'debug_profile',False):
        import analyze_saturn_profile
        analysis=analyze_saturn_profile.analyze(out/'debug',out/'profile.elf',args.nm)
        (out/'profile-summary.json').write_text(json.dumps(analysis,indent=2)+'\n')
        if args.snapshot_symbol:
            analyze_saturn_profile.disassemble_snapshots(out/'debug',
                Path(args.nm).with_name('sh2eb-elf-objdump'))
    return result


def parser():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--build', type=Path, default=ROOT / 'build/saturn')
    p.add_argument('--disc', type=Path, help='alternate ISO or mixed-mode CUE from this build')
    p.add_argument('--workload', choices=saturn_workload.PROFILES, default='diagnostic',
                   help='release profiles refuse procedural, frozen or instrumented timing builds')
    p.add_argument('--libsaturn', type=Path, default=ROOT.parent / 'lib-saturn')
    p.add_argument('--probe', type=Path)
    p.add_argument('--bios', type=Path, default=os.environ.get('LIBSATURN_BIOS'),
                   required=not os.environ.get('LIBSATURN_BIOS'))
    p.add_argument('--nm', default=shutil.which('sh2eb-elf-nm') or
                   str(ROOT.parent / 'saturn-tools/bin/sh2eb-elf-nm'))
    p.add_argument('--out', type=Path, default=ROOT / 'assets/imported/saturn-probe')
    p.add_argument('--frames', type=int, default=180)
    p.add_argument('--timeout', type=int, default=120)
    p.add_argument('--port2', choices=('pad', 'none'), default='pad')
    p.add_argument('--device-script', type=Path)
    p.add_argument('--backup-ram', type=Path,
                   help='internal Backup RAM image kept across runs (created formatted when missing)')
    p.add_argument('--capture-inputs',action='store_true',help='dump an explicitly instrumented input recording build')
    p.add_argument('--capture-audio',action='store_true',help='capture Ymir SCSP output as private stereo s16le audio')
    p.add_argument('--profile', action='store_true', help='capture PC, cycle, instruction and transfer profiles')
    p.add_argument('--wram-low-fill',type=lambda s:int(s,0),help='injected boot with Low WRAM initialized to this byte')
    p.add_argument('--sh2-cache',choices=('on','off'),help='explicit Ymir cache emulation; separate from guest CCR')
    p.add_argument('--video-observations',action='store_true',help='record exact composited RGB changes per field; requires updated external harness')
    p.add_argument('--video-crop',help='X:Y:WIDTH:HEIGHT region for video observations, excluding HUD if desired')
    p.add_argument('--screenshot-frame',action='append',type=int,default=[],help='retain an additional screenshot at this program field')
    p.add_argument('--debug-profile',action='store_true',help='bounded per-CPU execution costs, events and registers')
    p.add_argument('--trace-from',type=int,default=0)
    p.add_argument('--trace-frames',type=int,default=30)
    p.add_argument('--trace-capacity',type=int,default=262144)
    p.add_argument('--snapshot-symbol',action='append',default=[],help='resolve an exact PC checkpoint from this ELF')
    p.add_argument('--elf',type=Path,help='the program whose symbols the dumps read (default: the versus program, tekken3_saturn.elf)')
    p.add_argument('--dump-symbol',action='append',default=[],help='dump a variable using this ELF; write a byte-order/address manifest')
    p.add_argument('--allow-missing-dumps',action='store_true',
                   help='skip dump symbols this ELF lacks (a profile-only run of a build without the diagnostics)')
    p.add_argument('--dump-vdp2-vram',action='append',default=[],help='VDP2 word offset:word count in the Ymir JSON')
    p.add_argument('--dump-range',action='append',default=[],help='ADDRESS:BYTES of guest memory, written to range-N.bin')
    p.add_argument('--dump-vdp1',action='store_true',help='write vdp1-vram.bin (512 KiB VRAM) and vdp1-fb.bin (display framebuffer)')
    return p


if __name__ == '__main__':
    options = parser().parse_args()
    if options.frames < 1:
        raise SystemExit('--frames must be positive')
    print(json.dumps(run(options), indent=2))
