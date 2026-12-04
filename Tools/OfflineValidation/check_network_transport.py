#!/usr/bin/env python3
"""Exercise actual transport helpers and compare real simulation payload bytes.

Optional developer-only validation. Not Unreal, networking or Windows packaging.
Requires a C++17 compiler, Python 3.9+ and system zlib development files.
"""
from __future__ import annotations
import argparse
from collections import defaultdict
from datetime import datetime, timezone
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
HERE = Path(__file__).resolve().parent
RUNTIME = ROOT / 'Plugins' / 'BackyardMMO' / 'Source' / 'BackyardMMO'
ADAPTERS = HERE / 'Adapters'
PRODUCTION = [
    'BYMSimulation.cpp', 'BYMExperience.cpp', 'BYMEconomy.cpp', 'BYMCombatRules.cpp',
    'BYMBuildingLifecycle.cpp', 'BYMBunkerRules.cpp', 'BYMInfernoMonsterRules.cpp', 'BYMYardResidents.cpp',
    'BYMBuildingAnimation.cpp', 'BYMSpriteAtlas.cpp', 'BYMWorkerMovement.cpp',
    'BYMBotLayout.cpp', 'BYMMapRoomRules.cpp', 'BYMNetworkSnapshot.cpp', 'BYMNetworkStream.cpp',
]


def inputs() -> set[Path]:
    result = {Path(__file__).resolve(), HERE / 'NetworkBenchmark.cpp', RUNTIME / 'Private/Tests/BYMNetworkSnapshotTests.cpp', RUNTIME / 'Public/BYMSettings.h'}
    result.update(RUNTIME / 'Private' / name for name in PRODUCTION)
    result.update((RUNTIME / 'Private').glob('BYMSimulation*.inl'))
    result.add(RUNTIME / 'Private/BYMExperienceThresholds.inl')
    pending = list(result)
    while pending:
        source = pending.pop()
        for include in re.findall(r'^\s*#include\s+"([^"]+)"', source.read_text(encoding='utf-8'), re.MULTILINE):
            for parent in (source.parent, RUNTIME / 'Public', RUNTIME / 'Private/Tests', ADAPTERS):
                candidate = (parent / include).resolve()
                if candidate.is_file():
                    if candidate not in result:
                        result.add(candidate); pending.append(candidate)
                    break
    result.update(path for path in ADAPTERS.rglob('*') if path.is_file() and '__pycache__' not in path.parts)
    result.update(ROOT / 'Plugins/BackyardMMO/Content/Data' / name for name in ('catalog.json', 'missions-rules.json', 'inferno-missions-rules.json', 'chaos-missions-rules.json', 'creature-carnage-rules.json', 'experience.json', 'store-rules.json', 'maproom-rules.json', 'maproom-world.json', 'lab-rules.json', 'catapult-rules.json', 'traps-rules.json', 'railgun-rules.json', 'champions-rules.json', 'champions-art.json', 'chaos-rules.json', 'inferno-rules.json', 'inferno-map-rules.json'))
    return result


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--cxx', default=os.environ.get('CXX', 'g++'))
    parser.add_argument('--record', action='store_true')
    args = parser.parse_args()
    files = inputs()
    def hashes():
        return {str(path.relative_to(ROOT)): hashlib.sha256(path.read_bytes()).hexdigest() for path in sorted(files)}
    before = hashes()
    with tempfile.TemporaryDirectory(prefix='bym-network-benchmark-') as temporary:
        build = Path(temporary)
        fields = re.findall(r'^\s*((?:FString|int32|float|bool)\s+\w+\s*=\s*[^;]+;)', (RUNTIME / 'Public/BYMSettings.h').read_text(), re.MULTILINE)
        if not fields: raise RuntimeError('Could not extract the real project settings defaults')
        (build / 'BYMSettings.h').write_text('#pragma once\n#include "CoreMinimal.h"\nstruct UBYMSettings {\n' + '\n'.join(fields) + '\n};\ntemplate<class T>T* GetMutableDefault(){static T Value;return &Value;}\ntemplate<class T>const T* GetDefault(){return GetMutableDefault<T>();}\n')
        # This benchmark advances through an original 23h30m purchased boost
        # and a host-local event deadline. Keep the shared adapter unchanged. The build
        # directory precedes ADAPTERS for every compiled translation unit.
        (build / 'Misc').mkdir()
        (build / 'Misc/DateTime.h').write_text('''#pragma once
#include "CoreMinimal.h"
struct FDateTime {
    static int64& OfflineUnixTimestamp(){static int64 Value=1806278400;return Value;}
    static FDateTime UtcNow(){return {};}
    int64 ToUnixTimestamp()const{return OfflineUnixTimestamp();}
};
''')
        version = subprocess.run([args.cxx, '--version'], text=True, capture_output=True, check=True).stdout.splitlines()[0]
        flags = ['-std=c++17', '-O1', '-Wall', '-Wextra', '-Wshadow', '-Werror', '-Wno-unused-parameter', '-Wno-misleading-indentation']
        if 'clang' not in version.lower(): flags += ['-Wno-dangling-reference', '-Wno-error=range-loop-construct']
        executable = build / 'benchmark'
        command = [args.cxx, *flags, '-I' + str(build), '-I' + str(ADAPTERS), '-I' + str(RUNTIME / 'Public'), '-I' + str(RUNTIME / 'Private/Tests'), str(HERE / 'NetworkBenchmark.cpp')]
        command += [str(RUNTIME / 'Private' / name) for name in PRODUCTION] + ['-lz', '-o', str(executable)]
        print('Compiling actual codec, stream, native tests and host simulation with explicit offline adapters...', flush=True)
        compiled = subprocess.run(command)
        if compiled.returncode: return compiled.returncode
        frames = build / 'frames.jsonl'
        env = os.environ.copy(); env['BYM_OFFLINE_CONTENT'] = str(ROOT / 'Plugins/BackyardMMO/Content')
        executed = subprocess.run([str(executable), str(frames)], env=env, text=True, capture_output=True)
        print(executed.stdout, end='', flush=True)
        if executed.returncode:
            print(executed.stderr, end='', flush=True); return executed.returncode
        native = re.search(r'NETWORK_TESTS (\d+) (\d+) (\d+)', executed.stdout)
        if not native or int(native[3]): raise RuntimeError('Native network tests did not complete successfully')
        traps = re.search(r'TRAP_NETWORK_SCENARIO (\d+) (\d+) (\d+) ([\d.]+) (\d+)', executed.stdout)
        if not traps or int(traps[1]) != 301 or int(traps[2]) <= 0 or int(traps[3]) != 1 or float(traps[4]) <= 0 or int(traps[5]) != 1:
            raise RuntimeError('Actual trap privacy/detonation scenario did not complete successfully')
        railgun = re.search(r'RAILGUN_NETWORK_SCENARIO (\d+) (\d+) (\d+) ([\d.]+) (\d+) (\d+) (\d+) (\d+)', executed.stdout)
        if not railgun or int(railgun[1]) != 301 or int(railgun[2]) <= 0 or int(railgun[3]) < 2 or float(railgun[4]) <= 0 or int(railgun[5]) != int(railgun[2]) or int(railgun[6]) < 1 or int(railgun[7]) < 1 or int(railgun[8]) > 128:
            raise RuntimeError('Actual Railgun combat/cooldown/reload scenario did not complete successfully')
        champions = re.search(r'CHAMPION_NETWORK_SCENARIO (\d+) (\d+) (\d+) ([\d.]+) (\d+) (\d+) (\d+) (\d+) (\d+)', executed.stdout)
        if (not champions or int(champions[1]) != 301 or int(champions[2]) <= 1 or int(champions[3]) <= 0
                or float(champions[4]) <= 0 or int(champions[5]) <= 0 or int(champions[6]) <= 0
                or not 0 < int(champions[7]) <= 64 or int(champions[8]) > 128 or int(champions[9]) != 302):
            raise RuntimeError('Actual Fomor aura/projectile/health/reload/privacy scenario did not complete successfully')
        lifecycle = re.search(r'CHAMPION_LIFECYCLE_NETWORK_SCENARIO (\d+) (\d+) (\d+) (\d+) (\d+) (\d+)', executed.stdout)
        if (not lifecycle or int(lifecycle[1]) != 31 or int(lifecycle[2]) != 4 or int(lifecycle[3]) != 31
                or int(lifecycle[4]) < 96 or int(lifecycle[5]) <= 0 or int(lifecycle[6]) != 4):
            raise RuntimeError('Actual champion lifecycle compact notification/privacy/duplicate scenario did not complete successfully')
        warfare = re.search(r'STORE_WARFARE_NETWORK_SCENARIO (\d+) (\d+) (\d+) (\d+) (\d+) (\d+) (\d+) ([\d.]+) ([\d.]+) ([\d.]+) ([\d.]+) (\d+)', executed.stdout)
        if (not warfare or int(warfare[1]) != 31 or int(warfare[2]) != 301
                or int(warfare[3]) != 9 or int(warfare[4]) != 9 or int(warfare[5]) < 664
                or int(warfare[6]) != 3 or int(warfare[7]) != 5
                or abs(float(warfare[8]) - 1.5) >= .02 or abs(float(warfare[9]) - .7) >= .02
                or abs(float(warfare[10]) - 1.25) >= .02 or float(warfare[11]) <= 0 or int(warfare[12]) > 128):
            raise RuntimeError('Actual Store purchase, privacy, paired combat, reload and expiry scenario failed')
        inferno_map = re.search(r'INFERNO_MAP_NETWORK_SCENARIO (\d+) (\d+) (\d+) (\d+) (\d+) (\d+) (\d+) (\d+) (\d+)', executed.stdout)
        if (not inferno_map or [int(inferno_map[i]) for i in (1, 2, 3, 4, 6, 7, 9)] != [5, 31, 7, 9, 5, 5, 0]
                or int(inferno_map[5]) < 46 or int(inferno_map[8]) <= 0):
            raise RuntimeError('Actual Inferno map response, compressed roundtrip and closed-map privacy scenario failed')
        quest_recycle = re.search(r'QUEST_RECYCLE_NETWORK_SCENARIO (\d+) (\d+) (\d+) (\d+) (\d+) (\d+) (\d+) (\d+)', executed.stdout)
        if (not quest_recycle or [int(quest_recycle[i]) for i in (1, 2, 3, 4, 6, 7, 8)] != [62, 2, 2, 4, 2, 6, 62]
                or int(quest_recycle[5]) < 100):
            raise RuntimeError('Actual separate-realm quests, recycling, privacy and reload scenario failed')
        chaos_quests = re.search(r'CHAOS_MISSION_NETWORK_SCENARIO (\d+) (\d+) (\d+) (\d+) (\d+) (\d+) (\d+) (\d+) (\d+) (\d+)', executed.stdout)
        if (not chaos_quests or [int(chaos_quests[i]) for i in (1, 2, 3, 4, 5, 6, 7, 8, 10)] != [31, 2, 2, 1, 2, 2, 2, 1, 31]
                or int(chaos_quests[9]) < 62):
            raise RuntimeError('Actual Chaos research, original weapon gifts, full-Factory rejection, deployment and reload scenario failed')
        calendar_events = re.search(r'CALENDAR_EVENT_NETWORK_SCENARIO (\d+) (\d+) (\d+) (\d+) (\d+) (\d+) (\d+) (\d+) (\d+) (\d+)', executed.stdout)
        if (not calendar_events or [int(calendar_events[i]) for i in (1, 2, 3, 4, 5, 6, 8, 9, 10)] != [31, 301, 2, 1, 1, 1, 5, 332, 3]
                or int(calendar_events[7]) < 996):
            raise RuntimeError('Actual owner-private event scouting, invasion, deployment, reconnect and host-clock expiry scenario failed')
        grouped = defaultdict(list)
        verified = 0
        for line in frames.read_text().splitlines():
            frame = json.loads(line)
            original, reconstructed = json.loads(frame.pop('before')), json.loads(frame.pop('after'))
            if original != reconstructed: raise RuntimeError('A reconstructed real gameplay snapshot differs: ' + frame['case'])
            verified += 1; grouped[frame['case']].append(frame)
        report_cases = []
        for name, samples in grouped.items():
            old = sum(row['old_json_utf8_bytes'] for row in samples)
            encoded = sum(row['encoded_bytes'] for row in samples)
            recurring_old = sum(row['old_json_utf8_bytes'] for row in samples[1:])
            recurring_new = sum(row['encoded_bytes'] for row in samples[1:])
            report_cases.append({
                'case': name, 'frames': len(samples), 'duration_seconds': 60,
                'old_full_json_utf8_bytes': old,
                'compressed_full_only_bytes': sum(row['compressed_full_bytes'] for row in samples),
                'compressed_delta_bytes': encoded,
                'reduction_percent': round((1 - encoded / old) * 100, 3),
                'first_frame_old_bytes': samples[0]['old_json_utf8_bytes'],
                'first_frame_new_bytes': samples[0]['encoded_bytes'],
                'recurring_old_bytes': recurring_old, 'recurring_new_bytes': recurring_new,
                'recurring_reduction_percent': round((1 - recurring_new / recurring_old) * 100, 3),
                'delta_frames': sum(row['delta'] for row in samples),
                'suppressed_frames': sum(not row['has_update'] for row in samples),
                'maximum_encoded_frame_bytes': max(row['encoded_bytes'] for row in samples),
            })
        lifecycle_actual = next(case for case in report_cases if case['case'] == 'champion_lifecycle_host_commands_60s')
        lifecycle_control = next(case for case in report_cases if case['case'] == 'champion_lifecycle_same_snapshots_without_notices_60s')
        lifecycle_overhead = lifecycle_actual['compressed_delta_bytes'] - lifecycle_control['compressed_delta_bytes']
        if lifecycle_overhead < 0 or lifecycle_overhead >= 8192:
            raise RuntimeError('Four compact lifecycle notices exceeded the declared incremental encoded-byte regression budget')
        warfare_actual = next(case for case in report_cases if case['case'] == 'store_boosted_invasion_and_live_expiry_60s_at_5hz')
        warfare_control = next(case for case in report_cases if case['case'] == 'store_same_battle_without_boost_metadata_60s_at_5hz')
        warfare_overhead = warfare_actual['compressed_delta_bytes'] - warfare_control['compressed_delta_bytes']
        if warfare_overhead < 0 or warfare_overhead >= 16384:
            raise RuntimeError('Store view metadata exceeded the 16 KiB incremental encoded-byte regression budget')
        new_private_metadata = {}
        for realm, actual_name, control_name in (
            ('surface', 'surface_quests_recycling_host_actions_60s', 'surface_same_snapshots_without_recycle_metadata_60s'),
            ('inferno', 'inferno_quests_recycling_host_actions_60s', 'inferno_same_snapshots_without_quest_recycle_metadata_60s'),
        ):
            actual = next(case for case in report_cases if case['case'] == actual_name)
            control = next(case for case in report_cases if case['case'] == control_name)
            overhead = actual['compressed_delta_bytes'] - control['compressed_delta_bytes']
            if overhead < 0 or overhead >= 32768:
                raise RuntimeError(realm + ' quest/recycle metadata exceeded the 32 KiB incremental application payload budget')
            new_private_metadata[realm] = {
                'actual_encoded_bytes': actual['compressed_delta_bytes'],
                'same_snapshot_control_bytes': control['compressed_delta_bytes'],
                'incremental_encoded_metadata_bytes': overhead,
                'frames': actual['frames'],
            }
        event_quest_metadata = {}
        for label, actual_name, control_name in (
            ('chaos_quests', 'chaos_quest_actual_research_gifts_deploy_60s', 'chaos_same_snapshots_without_nine_quest_entries_60s'),
            ('event_idle', 'calendar_event_private_summary_idle_60s', 'calendar_same_idle_snapshots_without_event_summary_60s'),
            ('event_battle', 'calendar_event_battle_reconnect_and_live_expiry_60s_at_5hz', 'calendar_same_battle_snapshots_without_event_summary_60s_at_5hz'),
        ):
            actual = next(case for case in report_cases if case['case'] == actual_name)
            control = next(case for case in report_cases if case['case'] == control_name)
            overhead = actual['compressed_delta_bytes'] - control['compressed_delta_bytes']
            if overhead < 0 or overhead >= 32768:
                raise RuntimeError(label + ' metadata exceeded the 32 KiB incremental application payload budget')
            event_quest_metadata[label] = {
                'actual_encoded_bytes': actual['compressed_delta_bytes'],
                'same_snapshot_control_bytes': control['compressed_delta_bytes'],
                'incremental_encoded_metadata_bytes': overhead,
                'frames': actual['frames'],
            }
        if len(report_cases) != 28 or verified != 3542:
            raise RuntimeError('Expected all 22 retained cases plus six real Chaos/event/control cases, with 3542 reconstructed snapshots')
        after = hashes()
        changed = [name for name, digest in before.items() if after.get(name) != digest]
        if changed: raise RuntimeError('Validation inputs changed during run: ' + ', '.join(changed))
        report = {
            'result': 'PASS', 'completed_at_utc': datetime.now(timezone.utc).isoformat(), 'compiler': version,
            'native_network_test_bodies': int(native[1]), 'native_network_assertions': int(native[2]), 'failures': 0,
            'real_snapshots_independently_compared': verified, 'cases': report_cases,
            'trap_scenario': {'frames': int(traps[1]), 'duration_seconds': 60, 'snapshots_per_second': 5,
                              'first_blast_sample': int(traps[2]), 'unique_authoritative_blast_events': int(traps[3]),
                              'actual_host_damage': float(traps[4]), 'maximum_public_blast_history': int(traps[5]),
                              'preblast_privacy_checked': True, 'remaining_intact_trap_stays_private': True,
                              'private_trigger_clocks_or_per_particle_payload': False},
            'railgun_scenario': {'frames': int(railgun[1]), 'duration_seconds': 60, 'snapshots_per_second': 5,
                                 'first_shot_sample': int(railgun[2]), 'unique_authoritative_shots': int(railgun[3]),
                                 'actual_host_health_lost': float(railgun[4]), 'midcooldown_reload_sample': int(railgun[5]),
                                 'new_shots_after_reload': int(railgun[6]), 'maximum_beams_in_event_tail': int(railgun[7]),
                                 'maximum_total_events': int(railgun[8]), 'public_integer_aim_observed': True,
                                 'fresh_shot_not_replayed_on_reload': True, 'duplicate_generic_tower_fire': False,
                                 'private_clock_or_per_particle_payload': False},
            'champion_scenario': {'frames': int(champions[1]), 'duration_seconds': 60, 'snapshots_per_second': 5,
                                  'unique_authoritative_projectile_launches': int(champions[2]),
                                  'samples_with_actual_ally_aura': int(champions[3]), 'actual_champion_health_lost': float(champions[4]),
                                  'midbattle_reload_sample': int(champions[5]), 'new_launches_after_reload': int(champions[6]),
                                  'maximum_inflight_projectiles': int(champions[7]), 'maximum_total_events': int(champions[8]),
                                  'rival_frozen_privacy_checks': int(champions[9]), 'actual_host_raise_and_paid_evolution': True,
                                  'health_and_inflight_projectiles_preserved_on_reload': True,
                                  'one_shot_launch_events_replayed_on_reload': False,
                                  'static_champion_art_descriptions_or_private_source_clocks': False},
            'champion_lifecycle_scenario': {
                'frames': int(lifecycle[1]), 'duration_seconds': 60, 'snapshot_interval_seconds': 2,
                'successful_authoritative_actions': int(lifecycle[2]), 'actions': ['feed', 'freeze', 'thaw', 'release'],
                'unchanged_snapshot_duplicate_suppressions': int(lifecycle[3]),
                'privacy_and_restart_expiry_checks': int(lifecycle[4]), 'immutable_event_comparisons': int(lifecycle[5]),
                'maximum_active_notices': int(lifecycle[6]),
                'encoded_bytes_with_notices': lifecycle_actual['compressed_delta_bytes'],
                'encoded_bytes_without_notices_control': lifecycle_control['compressed_delta_bytes'],
                'incremental_encoded_bytes_for_four_notices': lifecycle_overhead,
                'control_scope': 'Identical actual owner snapshots with only champions.presentationEvents removed; same codec and clock.',
                'food_charged_once_immediately': True, 'release_commits_before_visual_arrival': True,
                'events_persisted_or_per_frame_positions_transmitted': False,
                'setup': 'Completed Cage, Chamber and Juicer fixtures plus trained food stock; construction/training prices are not measured. Raise, feed, freeze, thaw, release, invasion and retreat use actual host commands.'},
            'store_warfare_scenario': {
                'owner_frames': int(warfare[1]), 'battle_frames': int(warfare[2]),
                'owner_snapshot_interval_seconds': 2, 'battle_snapshots_per_second': 5,
                'successful_actual_host_purchases': int(warfare[3]),
                'player_products': ['PRO1', 'PRO2', 'PRO3', 'MOD', 'MDOD', 'MSOD', 'TOD', 'BST'],
                'rival_products': ['TOD'], 'exact_debits_and_replay_rejections': int(warfare[4]),
                'privacy_and_static_metadata_checks': int(warfare[5]), 'save_reload_checks': int(warfare[6]),
                'postbattle_original_duration_expiry_checks': int(warfare[7]),
                'matched_host_speed_ratio': float(warfare[8]),
                'matched_host_incoming_damage_ratio': float(warfare[9]),
                'matched_host_outgoing_damage_ratio': float(warfare[10]),
                'actual_host_troop_health_lost': float(warfare[11]), 'maximum_battle_event_tail': int(warfare[12]),
                'live_monster_dust_expiry_during_battle': True,
                'expiry_setup': 'Advance the network-only explicit adapter wall clock and actual server time to 20 seconds before the purchased MOD deadline; no duration or purchased expiry is shortened.',
                'protection_removed_on_first_accepted_hostile_action': True,
                'scouted_worker_boost_uses_yard_owner': True,
                'static_store_artwork_or_private_per_troop_timers_sent': False,
                'encoded_bytes_with_boost_view': warfare_actual['compressed_delta_bytes'],
                'encoded_bytes_without_boost_view_control': warfare_control['compressed_delta_bytes'],
                'incremental_encoded_boost_metadata_bytes': warfare_overhead,
                'control_scope': 'Exact same real battle snapshots with only the eight new Store products, three owner status groups, worker tools timer and public combat flags removed; same codec and clock.',
                'paired_combat_control_scope': 'Same actual saved battle with one owner boost expiry cleared per independent host control; compares first movement, incoming damage and outgoing damage.',
                'setup': 'Completed source-data Store, Cannon Tower, Town Hall and trained Crabatron stock are fixture data; construction and training are not measured. All nine Shiny purchases, invasion, deployment and retreat execute actual host commands.'},
            'inferno_map_scenario': {
                'map_frames': int(inferno_map[1]), 'idle_frames': int(inferno_map[2]),
                'map_refresh_interval_seconds': 15, 'idle_snapshot_interval_seconds': 2,
                'personal_camps_per_response': int(inferno_map[3]), 'total_entries_per_response': int(inferno_map[4]),
                'owner_privacy_checks': int(inferno_map[5]), 'exact_compressed_full_roundtrips': int(inferno_map[6]),
                'same_clock_normal_snapshots_unchanged_after_map_request': int(inferno_map[7]),
                'full_only_compressed_map_response_bytes': int(inferno_map[8]),
                'incremental_idle_map_payload_bytes': int(inferno_map[9]),
                'other_owner_materialized_private_camp_excluded': True,
                'ordinary_snapshots_include_full_map': False,
                'independent_map_and_snapshot_codec_baselines': True,
                'closed_map_control': 'Identical actual owner snapshot with absent infernoMap field removed; byte-identical encoded payload and codec flags.',
                'setup': 'Shared TwoOwners fixture seeds completed Descent and two actual Inferno yards. One rival camp is materialized through a real scout. Both maps, five owner map refreshes and 31 subsequent ordinary snapshots use actual simulation commands/state. No unlock construction, Slate visibility, RPC scheduler or sockets are executed.'},
            'quest_recycling_scenario': {
                'owner_frames': int(quest_recycle[1]), 'frames_per_realm': 31,
                'duration_seconds': 60, 'snapshot_interval_seconds': 2,
                'actual_quest_claims': int(quest_recycle[2]), 'actual_completed_recycles': int(quest_recycle[3]),
                'immediate_replay_rejections': int(quest_recycle[4]),
                'private_realm_static_data_and_closed_map_checks': int(quest_recycle[5]),
                'realm_reload_checks': int(quest_recycle[6]),
                'wrong_owner_or_realm_rejections_without_gameplay_mutation': int(quest_recycle[7]),
                'unchanged_snapshot_suppressions': int(quest_recycle[8]),
                'save_reload_replay_rejections': 4,
                'exact_quoted_refund_per_resource_verified': True,
                'original_compound_quest_inferno_reward': {'bones': 2000, 'coal': 2000, 'sulfur': 2000, 'magma': 2000, 'experience': 160},
                'cross_realm_wallet_and_xp_isolation_verified': True,
                'private_refund_or_loss_quotes_visible_to_rivals': False,
                'static_quest_text_or_art_sent': False,
                'payload_controls': new_private_metadata,
                'control_scope': 'Identical actual owner snapshots with only yard building.recycle removed, plus home.missions removed for Inferno. Same codec, timestamps and host actions. This measures added private metadata, not complete old-version equivalence.',
                'setup': 'TwoOwners fixture seeds completed Descent, source completed structures and resource stock. Surface C18 and Inferno ICR3 claims and two completed Flinger recycling actions execute real host commands. Original unlock, construction and UI interactions are not measured. No sockets or client rendering are executed.',
            },
            'chaos_weapon_quests_scenario': {
                'owner_frames': int(chaos_quests[1]), 'duration_seconds': 60, 'snapshot_interval_seconds': 2,
                'actual_paid_research_commands': int(chaos_quests[2]),
                'actual_free_weapon_claims': int(chaos_quests[3]),
                'full_factory_rejections_without_mutation': int(chaos_quests[4]),
                'immediate_duplicate_claim_rejections': int(chaos_quests[5]),
                'gift_identity_reload_checks': int(chaos_quests[6]),
                'postreload_duplicate_claim_rejections': int(chaos_quests[7]),
                'actual_gifted_weapon_deployments': int(chaos_quests[8]),
                'owner_privacy_and_static_metadata_checks': int(chaos_quests[9]),
                'unchanged_snapshot_duplicate_suppressions': int(chaos_quests[10]),
                'gift_deployment_replay_rejected': True,
                'exact_zero_resource_shiny_and_experience_cost_verified': True,
                'payload_control': event_quest_metadata['chaos_quests'],
                'control_scope': 'Identical actual owner snapshots with only nine SW4-SW12 private mission entries removed. Host actions, timestamps and all other data stay identical; not complete old-version equivalence.',
                'setup': 'The shared Chaos fixture seeds completed source structures, unlocked Inferno and currency. Original C13/C14/C16 prerequisite claims, Decoy/Vacuum paid research, two weapon gifts, invasion, gifted Decoy launch and retreat use actual host commands. Construction, unlock progression, all nine individual reward tiers, Slate rendering and sockets are not executed by this network case.',
            },
            'calendar_event_scenario': {
                'owner_idle_frames': int(calendar_events[1]), 'battle_frames': int(calendar_events[2]),
                'owner_snapshot_interval_seconds': 2, 'battle_snapshots_per_second': 5,
                'actual_private_scout_commands': int(calendar_events[3]),
                'actual_event_invasion_commands': int(calendar_events[4]),
                'actual_monster_deployment_commands': int(calendar_events[5]),
                'active_battle_save_reload_checks': int(calendar_events[6]),
                'owner_privacy_and_static_metadata_checks': int(calendar_events[7]),
                'wrong_owner_duplicate_or_expired_command_rejections': int(calendar_events[8]),
                'unchanged_snapshot_duplicate_suppressions': int(calendar_events[9]),
                'live_expiry_checks': int(calendar_events[10]),
                'pvp_rp_unchanged': True, 'event_progress_or_reward_awarded_on_expiry': False,
                'other_owner_private_yard_identity_visible': False,
                'static_event_art_layouts_or_whole_private_camp_states_in_recurring_summary': False,
                'payload_controls': {key: event_quest_metadata[key] for key in ('event_idle', 'event_battle')},
                'control_scope': 'Identical actual owner idle and active-battle snapshots with only the owner event summary removed. Same host actions, calendar times and codec; measures incremental event metadata only.',
                'setup': 'Fixture seeds completed TH2 and Map Room and twenty Pokeys for two accounts. Host calendar selects a real local weekly window, then the explicit adapter clock starts near its unmodified deadline. Both accounts scout using real commands, one invades, reloads the live battle, deploys ten Pokeys, and crosses the real host-clock expiry. This scenario checks expiry, isolation and transport; it does not complete ten yards, award Vorg, render Slate or open sockets.',
            },
            'scope': 'Actual production simulation JSON and actual encoding/reconstruction helpers using explicit offline Unreal adapters. UTF-8 application payload bytes only; excludes Unreal RPC/packet headers, ACKs, retransmission and other traffic. Not socket bandwidth, a native Unreal build, or a capacity test.',
            'compression': 'System zlib level 1 adapter for Unreal FCompression NAME_Zlib / COMPRESS_BiasSpeed; runtime has no extra zlib dependency beyond Unreal Core.',
            'unicode_scope': 'Portable TCHAR strings are UTF-8 bytes; native tests include Unicode but engine UTF-16 conversion is not executed here.',
            'fixture_scope': 'Real starter yards, actual production and hatchery commands, a real ten-monster invasion with retained army reserves, source-data MR3 map responses, and HCC production alongside 200 Juicer journeys/arrival payouts with bounded public actors, and real mission claim/replay with private dynamic state and local-only presentation metadata. Also includes all ten level-three Lab powers deployed through host commands against a mixed powered Bunker garrison, actual projectile state/events, and private-research isolation. Also includes three paid, overlapping Catapult salvos reconstructed from compact seeds, actual Putty status and no per-particle or static-art payload. Trap coverage seeds two completed original-cost traps (costs deducted from fixture resources; construction is not measured), then uses actual invade/deploy/tick commands for a deployment-edge Booby Trap explosion and a distant Heavy Trap that remains armed/private for sixty seconds. The unique real blast, actual damage, compact persistent history, consumption, preblast identity/coordinate/clock concealment and remaining-trap privacy are checked; no maximum-history stress or full72Hzmovement claim. Railgun coverage seeds one completed original-cost L1 Railgun (source costs deducted; construction is not measured), deploys two durable Crabatron attackers through actual host commands, and reloads immediately after the first actual beam. It verifies saved cooldown prevents an immediate repeated shot, later shots resume, HP really decreases, source integer aiming is present, no generic tower shot duplicates Railgun fire, and private clocks/target state or per-particle effects are absent. Source movement remains the existing bounded host simulation; this is not a maximum-effects or 100-client capacity test. Champion coverage seeds source-cost Cage and Chamber construction (prices deducted; construction is not measured), raises a G3 Fomor and pays for two evolutions using actual host quotes, then deploys it beside ordinary allies. Its actual aura, compact in-flight fireballs, tower-inflicted champion HP loss, unique individual identity and midflight save/reload are checked for 301 frames. A rival Gorgo is raised, named and frozen through host commands; its identity/name and private Chamber state never appear in attacker snapshots. Static champion artwork/descriptions, authoritative damage/cadence and per-particle effects stay out of the wire payload. A separate lifecycle case raises Gorgo through the host, waits the real feeding deadline, then feeds, freezes, thaws and releases through authoritative quotes. Thirty-one owner snapshots over sixty seconds retain four immutable compact notices; exact same snapshots without that field form the incremental payload control. Duplicate suppression, food debit once, immediate release, owner/scouting/other-owner/ladder/battle isolation, expiry and nonpersistent restart are checked. Store coverage adds actual purchases of all eight new products plus a rival Tower Overdrive, exact wallet debits, replay rejection, private/static metadata isolation, owner and midbattle reloads, real original-duration expiry, and paired authoritative combat controls for x1.5 movement, x0.7 incoming damage and x1.25 outgoing damage. A same-snapshot control measures only incremental boost view metadata. No socket-level host metadata or UI enrichment included.',
            'inputs_changed_during_run': [], 'sha256': before,
        }
        if args.record:
            (HERE / 'network-transport-results.json').write_text(json.dumps(report, indent=2) + '\n')
            (HERE / 'network-transport-run.txt').write_text('Offline adapters only; not Unreal/socket execution.\n' + executed.stdout)
        print(json.dumps({key: value for key, value in report.items() if key != 'sha256'}, indent=2), flush=True)
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
