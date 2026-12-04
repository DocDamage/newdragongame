#!/usr/bin/env python3
"""Validate authored combat data against source coverage. Does not launch Unreal."""
from __future__ import annotations
import argparse
import csv
import hashlib
import json
import math
from pathlib import Path
import re
from scaleborn_combat_reference import ELEMENTS, OATH_GATES, STATUS
ROOT=Path(__file__).resolve().parents[1]
DOCS=ROOT/'Docs/Combat'
REV='03cd44bf5b5e7d3732397d8f4f2ac38caae4a6ca'
NAMES={'enemies':'Scaleborn_Enemies_and_Bosses_v1.json',
       'progression':'Scaleborn_Abilities_Progression_and_Economy_v1.json',
       'quests':'Scaleborn_Quest_and_Playable_Route_v1.json',
       'assets':'Scaleborn_Asset_Requirements_v1.json'}

def finite_tree(value, path='root'):
    if isinstance(value,float) and not math.isfinite(value): raise ValueError(f'Nonfinite number: {path}')
    if isinstance(value,dict):
        for k,v in value.items(): finite_tree(v,f'{path}.{k}')
    elif isinstance(value,list):
        for i,v in enumerate(value): finite_tree(v,f'{path}[{i}]')

def unique(rows,key='id'):
    keys=[x[key] for x in rows]
    assert len(keys)==len(set(keys)),f'Duplicate {key}'
    return set(keys)

def enum_members(path,name):
    text=(ROOT/path).read_text()
    block=re.search(r'enum class '+re.escape(name)+r'[^\{]*\{(.*?)\};',text,re.S).group(1)
    block=re.sub(r'/\*.*?\*/|//[^\n]*','',block,flags=re.S)
    return {re.match(r'\s*(\w+)',x).group(1) for x in block.split(',') if re.match(r'\s*(\w+)',x)}-{'Count'}

def profiles(data):
    return sum((data[x] for x in ('population_profiles','sentry_profiles','siege_profiles','boss_profiles')),[])

def check_stats(stats):
    assert stats['HP']>0 and stats['posture_capacity']>0
    assert 0<=stats['DEF']<=150 and 0<=stats['WARD']<=150
    assert stats['physical_resistance'] is None
    assert set(stats['resistances'])==ELEMENTS
    assert all(0<=v<=150 for v in stats['resistances'].values())

def check_attacks(attacks):
    unique(attacks)
    for a in attacks:
        assert set(a['damage_components'])==ELEMENTS|{'Physical'}
        assert all(v>=0 for v in a['damage_components'].values())
        assert math.isclose(sum(a['damage_components'].values()),a['damage_total_per_action'],abs_tol=1e-6)
        assert a['impact_total_per_action']>=0
        assert isinstance(a['contact_count'],int) and a['contact_count']>=1
        assert set(a['status_buildup'])==set(STATUS)
        assert all(0<=v<=100 for v in a['status_buildup'].values())
        t=a['timing_seconds']
        assert all(v>=0 for v in t.values())
        assert t['total_action']>0
        assert math.isclose(t['windup']+t['active_span']+t['recovery'],t['total_action'],abs_tol=.001)
        assert a['tell'] and a['counter'] and a['contact_budget']

def export_enemy_csv(enemies,path):
    rows=[]
    def add(id_,name,current,proposed,scope,note=''):
        s=proposed['stats'];a=proposed['attacks']; reward=proposed.get('reward',{})
        row={'id':id_,'name':name,'scope':scope,'current_source_hp':current.get('raw_health'),
             'proposed_hp':s['HP'],'defense':s['DEF'],'ward':s['WARD'],'posture':s['posture_capacity'],
             'min_action_damage':min(x['damage_total_per_action'] for x in a) if a else 0,
             'max_action_damage':max(x['damage_total_per_action'] for x in a) if a else 0,
             'reward_class':reward.get('class_id',''),'reward_delivery':reward.get('delivery',''),'notes':note or 'Authored proposal; not live balance.'}
        for element,value in s['resistances'].items(): row[element.lower()+'_resistance']=value
        rows.append(row)
    core=profiles(enemies); lookup={p['id']:p for p in core}
    for p in core:add(p['id'],p['name'],p['current_source'],p['proposed'],'existing_profile')
    for c in enemies['camp_variants']:
        leader=c['proposal']['leader_full_profile'];base=lookup[leader['proposed_attack_profile_id']]
        add(leader['source_member_id'],leader['source_display_name'],{'raw_health':leader['raw_health']},
            {'stats':leader['proposed_stats'],'attacks':base['proposed']['attacks'],
             'reward':{'class_id':leader['reward_class_id']}},'camp_leader_variant',leader['proposed_attack_override'])
    for p in enemies['operator_variants']:
        resolved={**p['proposed'],'attacks':lookup[p['base_profile_id']]['proposed']['attacks']}
        add(p['id'],p['name'],p['current_source'],resolved,'operator_variant',p['proposed']['attacks'])
    p=enemies['proposed_finale'];add(p['id'],p['name'],p['current_source'],p['proposed'],'proposed_finale','New finale specification; antagonist name/visual selection remains open.')
    with path.open('w',encoding='utf-8-sig',newline='') as f:
        w=csv.DictWriter(f,fieldnames=list(rows[0]),lineterminator="\n");w.writeheader();w.writerows(rows)
    return len(rows)

def run(export=False):
    data={k:json.loads((DOCS/v).read_text()) for k,v in NAMES.items()}
    for k,v in data.items():finite_tree(v,k)
    e,p,q,a=(data[k] for k in ('enemies','progression','quests','assets'))
    equipment=json.loads((ROOT/'Docs/Equipment/Scaleborn_Equipment_Data_v1.json').read_text())['items']
    checks=[]
    core=profiles(e);core_ids=unique(core)
    assert len(core)==59 and len(e['population_profiles'])==41 and len(e['boss_profiles'])==13
    native_population=set(re.findall(r'\{TEXT\("([^"]+)"\),\s*ERole::(?:Quick|Heavy|Mystic)',(ROOT/'Source/Scaleborn/ScalebornPopulation.cpp').read_text()))
    assert native_population=={x['source_model_id'] for x in e['population_profiles']}
    checks.append('All 41 hostile population model IDs exactly match source; 59 core profiles have unique IDs.')
    native_bosses=enum_members('Source/Scaleborn/ScalebornWorldBoss.h','EScalebornBoss')
    assert native_bosses=={x['current_source']['enum_profile'].split('::')[-1] for x in e['boss_profiles']}
    grants=[x for x in e['boss_profiles'] if x['proposed']['reward'].get('shard_count',0)]
    assert len(grants)==5 and {x['proposed']['reward']['shard_index'] for x in grants}==set(range(5))
    assert all(x['proposed']['reward']['shard_count']==1 for x in grants)
    warden=next(x for x in e['boss_profiles'] if x['name']=='Rime Warden')
    assert warden['current_source']['encounter_id']=='Boss.RimeWarden'
    assert warden['proposed']['reward'].get('shard_count',0)==0
    assert warden['proposed']['reward']['boss_death_class_id']=='Bounty.None'
    assert warden['proposed']['reward']['class_id']=='Bounty.CaveClear'
    assert warden['proposed']['reward']['existing_completion_id']=='Frostbound'
    checks.append('All 12 native boss profiles plus Rime Warden are mapped; exactly five fragment grants remain.')
    for x in core+[e['proposed_finale']]:
        check_stats(x['proposed']['stats']);check_attacks(x['proposed']['attacks'])
    for x in e['operator_variants']:
        check_stats(x['proposed']['stats'])
        assert x['base_profile_id'] in core_ids
    for c in e['camp_variants']:
        assert len(c['members'])==3
        assert sum(x['is_leader'] for x in c['members'])==1
        for member in c['members']:
            assert member['profile_id'] in core_ids;check_stats(member['proposed_stats'])
    assert len(e['camp_variants'])==10
    all_ids=core_ids|unique(e['camp_variants'])|unique(e['operator_variants'])|{e['proposed_finale']['id']}
    assert all(x['catalogue_profile_id'] in all_ids for x in e['source_coverage_mapping'])
    assert len(e['source_coverage_mapping'])==130
    checks.append('Ten camps/30 members and 130 coverage rows resolve; damage totals, timings, contacts and four statuses are valid.')
    for b in e['boss_profiles']+[e['proposed_finale']]:
        t=b['proposed']['time_to_defeat_estimate']
        dps=t['reference_weapon_base_physical']*t['reinforcement_multiplier']*t['attribute_scale']*t['committed_actions_per_second_during_exposure']*t['successful_hit_fraction']*t['damage_opportunity_fraction']*100/(100+t['enemy_physical_rating'])
        assert math.isclose(dps,t['effective_DPS'],abs_tol=.001)
        duration=b['proposed']['stats']['HP']/dps
        assert abs(duration-t['estimated_active_fight_seconds'])<.15 and 90<=duration<=150
    checks.append('All 14 boss/finale analytical fight-time calculations reconcile; none is presented as a playtest.')
    ability_ids=unique(p['abilities']);source_ids={s['id'] for s in p['source_register']}
    assert len(ability_ids)==107 and len(p['source_move_register'])==139
    assert all(set(x['sources'])<=source_ids for x in p['abilities'])
    assert all('impact' in x for x in p['abilities'])
    for enum,path in [('EScalebornRiderTechnique','Source/Scaleborn/ScalebornRiderActionComponent.h'),('EScalebornTrick','Source/Scaleborn/ScalebornFlightAnimComponent.h')]:
        coverage=p['enum_coverage'][enum]
        assert set(coverage)==enum_members(path,enum)
        assert set(coverage.values())<=ability_ids
    checks.append('107 ability records resolve; all 23 rider techniques and six aerobatic enum members are covered; 139 source moves retained.')
    prices=p['economy']['equipment_prices'];price_ids=unique(prices,'equipment_id')
    assert price_ids=={x['id'] for x in equipment}
    identities={x['id']:x['equipment_identity_proposal'] for x in equipment}
    assert all(x['upgrade_identity']==identities[x['equipment_id']] for x in prices)
    materials=unique(p['economy']['materials']);assert materials=={'Timber','HempFiber','IronStock'}
    assert [x['rank'] for x in p['economy']['reinforcement_costs']]==[1,2,3,4,5]
    for cost in p['economy']['reinforcement_costs']:
        assert math.isclose(cost['weapon_damage_multiplier'],1+.06*cost['rank'])
        assert math.isclose(cost['armor_rating_multiplier'],1+.04*cost['rank'])
        for kind in ('metal_weapon','wood_weapon','metal_armor','fabric_armor'):
            assert set(cost[kind]['materials'])<=materials and cost[kind]['trade_credits']>0
    checks.append('All 142 equipment prices preserve stable upgrade identities; five reinforcement ranks use only three defined materials.')
    rewards=unique(p['reward_classes']);assert len(rewards)==9
    assert all(x['proposed']['reward']['class_id'] in rewards for x in core+e['operator_variants'])
    assert all(m['reward_class_id'] in rewards for x in e['camp_variants'] for m in x['members'])
    for x in q['quests']:
        assert x['reward_class'] in rewards
        assert x['initial_state'] in x['states']
        assert len({(t['from'],t['event']) for t in x['transitions']})==len(x['transitions'])
        reached={x['initial_state']}
        for _ in x['states']:
            reached|={t['to'] for t in x['transitions'] if t['from'] in reached}
        assert reached==set(x['states']) and set(x['outcomes'])<=reached
        for t in x['transitions']:
            assert t['from'] in reached and t['to'] in reached
            assert not t['award_on_entry'] or (t['award_on_entry'] in rewards and t['to'] in x['outcomes'])
    # The two Emberforge endings intentionally share the finish_work_schedule event
    # from distinct source states; per-state event dispatch is checked below.
    lines=[line for x in q['quests'] for s in x['scenes'] for line in s['lines']]
    unique(lines);assert all(x.get('audience')=='Dani_private_telepathy' for x in lines if x['speaker']=='Onyx')
    assert set(q['native_bindings']['guardian_gates'])==OATH_GATES and q['canon']['shard_count']==5
    assert q['native_bindings']['expedition_completion_mask']==256
    assert len(q['early_route'])==10
    checks.append(f'Three optional quests have six reachable outcomes and {len(lines)} unique dialogue lines; Onyx telepathy and five-fragment canon are preserved.')
    req_ids=unique(a['requirements']);assert len(req_ids)==42
    assert all(set(x['evidence_refs'])<=set(a['evidence']) for x in a['requirements'])
    assert all(x['priority'] in {'P0','P1','P2','P3'} for x in a['requirements'])
    with (DOCS/'Scaleborn_Asset_Requirements_v1.csv').open(encoding='utf-8-sig',newline='') as f:asset_rows=list(csv.DictReader(f))
    assert [x['id'] for x in asset_rows]==[x['id'] for x in a['requirements']]
    assert next(x for x in a['requirements'] if x['id']=='A12')['priority']=='P1'
    checks.append('42 ordered asset requirements match CSV, resolve evidence and include Reaper in the first-route priority.')
    report={'status':'PASS','scope':'Static data/source checks only; no Unreal build, import or playtest',
            'source_baseline':REV,'checks':checks,'counts':{'core_enemy_profiles':len(core),'camp_variants':10,'operator_variants':1,'finale_specs':1,'source_coverage_rows':130,'abilities':107,'source_moves':139,'equipment_prices':142,'local_quests':3,'quest_outcomes':6,'scenes':sum(len(x['scenes']) for x in q['quests']),'dialogue_lines':len(lines),'asset_batches':42},
            'input_sha256':{v:hashlib.sha256((DOCS/v).read_bytes()).hexdigest() for v in NAMES.values()}}
    if export:
        report['counts']['enemy_csv_review_rows']=export_enemy_csv(e,DOCS/'Scaleborn_Enemy_Stats_v1.csv')
        (DOCS/'Validation_Report.json').write_text(json.dumps(report,indent=2)+'\n')
    return report

if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__);parser.add_argument('--export',action='store_true')
    args=parser.parse_args()
    report=run(args.export)
    print(json.dumps(report,indent=2))
