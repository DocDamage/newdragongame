#!/usr/bin/env python3
"""Contract tests for offline proposed design; these are not Unreal playtests."""
import json
from pathlib import Path
import unittest
from scaleborn_combat_reference import (
    Budget, StatusMeter, OATH_GATES, apply_local_event, armor_totals, attribute_scale,
    claim_pending_trade, finale_may_commit, incoming, outgoing, split_contacts, status_tick_budget,
)
ROOT=Path(__file__).resolve().parents[1]
ITEMS={x['id']:x for x in json.loads((ROOT/'Docs/Equipment/Scaleborn_Equipment_Data_v1.json').read_text())['items']}
QUESTS=json.loads((ROOT/'Docs/Combat/Scaleborn_Quest_and_Playable_Route_v1.json').read_text())['quests']

class CombatReferenceTests(unittest.TestCase):
    def test_two_contacts_share_full_damage_and_impact(self):
        action=outgoing(Budget(24,impact=14),attribute=20,reinforcement=5)
        parts=split_contacts(action,[0.45,0.55])
        self.assertAlmostEqual(sum(x.physical for x in parts),37.44)
        self.assertAlmostEqual(sum(x.impact for x in parts),14)
        with self.assertRaises(ValueError): split_contacts(action,[1,1])

    def test_focus_is_separate_from_conditional_pool(self):
        spell=outgoing(Budget(0,32,'Arcane',12),spell=True,focus=50,conditional=30,wearable_bonus=20)
        self.assertAlmostEqual(spell.elemental,50)
        self.assertEqual(spell.impact,12)
        with self.assertRaises(ValueError): outgoing(Budget(0,32,'Arcane'),spell=True,reinforcement=5)

    def test_exactly_one_active_frontal_block(self):
        hit=Budget(100)
        args=dict(defense=100,shield_physical=80,guarding=True,frontal=True)
        self.assertAlmostEqual(incoming(hit,**args),10)
        self.assertAlmostEqual(incoming(hit,**{**args,'frontal':False}),50)
        self.assertAlmostEqual(incoming(hit,**{**args,'guarding':False}),50)
        self.assertAlmostEqual(incoming(hit,**{**args,'guardable':False}),50)

    def test_elemental_rating_and_reduction_caps(self):
        self.assertAlmostEqual(incoming(Budget(0,100,'Fire'),ward=100,resistances={'Fire':100},extra_reduction=50),36)

    def test_integrated_outfit_rejects_overlapping_piece(self):
        plate=ITEMS['PlateArmor']
        limb=next(x for x in ITEMS.values() if x.get('slot')=='Hands')
        with self.assertRaises(ValueError): armor_totals([(plate,0),(limb,0)])
        stats=armor_totals([(plate,5),(ITEMS['KnightShield'],0)])
        self.assertAlmostEqual(stats['defense'],57.6)
        self.assertEqual(stats['poise'],23)

    def test_cape_colors_cannot_duplicate_identity(self):
        with self.assertRaises(ValueError): armor_totals([(ITEMS['Crimson'],0),(ITEMS['Pine'],0)])
        self.assertEqual(armor_totals([(ITEMS['Crimson'],0)]),armor_totals([(ITEMS['Pine'],0)]))

    def test_status_budget_is_fixed_and_bypasses_shield(self):
        tick,seconds=status_tick_budget('Burn')
        self.assertEqual(seconds,4)
        self.assertAlmostEqual(incoming(tick,ward=100,shield_elemental=100,guarding=True,frontal=True,status_tick=True),10)
        for invalid in ('Storm','Corruption','Fire'):
            with self.assertRaises(ValueError): status_tick_budget(invalid)

    def test_status_proc_decay_and_lockout(self):
        meter=StatusMeter('Burn')
        self.assertFalse(meter.add(60,0))
        self.assertFalse(meter.add(20,4))  # 60 - 20 decay + 20.
        self.assertTrue(meter.add(40,4))
        self.assertFalse(meter.add(100,10.9))
        self.assertTrue(meter.add(100,11))
        self.assertEqual(meter.buildup,0)

    def test_zero_buildup_cannot_extend_decay_delay(self):
        meter=StatusMeter('Burn')
        meter.add(60,0)
        for time in (2,4,6,8): self.assertFalse(meter.add(0,time))
        self.assertEqual(meter.buildup,0)
        self.assertEqual(meter.last_hit,0)

    def test_reward_overflow_is_durable_and_redeemed_once(self):
        q=QUESTS[0]
        state={'local_states':{q['id']:'PublicTruth'},'trade_credits':998}
        result,changed=apply_local_event(q,state,'finish_supper_scene',{'scene.supper.finished':True},{'Bounty.LocalTask':{'mastery':24,'trade_credits':2}})
        self.assertTrue(changed);self.assertEqual(result['trade_credits'],999)
        self.assertEqual(result['pending_rewards'][q['reward_receipt']]['trade_credits'],1)
        loaded=json.loads(json.dumps(result))
        full,changed=claim_pending_trade(loaded,q['reward_receipt'])
        self.assertFalse(changed);self.assertEqual(full['trade_credits'],999)
        loaded['trade_credits']-=2
        paid,changed=claim_pending_trade(loaded,q['reward_receipt'])
        self.assertTrue(changed);self.assertEqual(paid['trade_credits'],998)
        again,changed=claim_pending_trade(json.loads(json.dumps(paid)),q['reward_receipt'])
        self.assertFalse(changed);self.assertEqual(again['trade_credits'],998)
        self.assertEqual(len(again['reward_receipts']),1)

    def test_nonfinite_and_invalid_rank_fail(self):
        with self.assertRaises(ValueError): Budget(float('nan'))
        with self.assertRaises(ValueError): outgoing(Budget(10),reinforcement=6)
        with self.assertRaises(ValueError): outgoing(Budget(10),reinforcement=True)
        self.assertEqual(attribute_scale(1000),1.5)
        self.assertEqual(attribute_scale(1),1)

    def test_shattered_oath_damage_relationship(self):
        totals={k:outgoing(Budget(ITEMS[k]['physical'],ITEMS[k]['elemental'],ITEMS[k]['element']),attribute=35,reinforcement=5) for k in ('ShatteredOath','CosmicSword','Void_Seer_Greatsword')}
        values={k:v.physical+v.elemental for k,v in totals.items()}
        self.assertAlmostEqual(values['ShatteredOath'],93.6)
        self.assertLess(values['ShatteredOath'],values['CosmicSword'])
        self.assertLess(values['ShatteredOath'],values['Void_Seer_Greatsword'])

    def test_local_reward_is_atomic_and_once_across_reload(self):
        q=QUESTS[0]
        initial={'local_states':{q['id']:'PublicTruth'},'mastery':10,'trade_credits':2,'native_shards':['Oath.Wreck']}
        unchanged,changed=apply_local_event(q,initial,'finish_supper_scene',{}, {'Bounty.LocalTask':{'mastery':24,'trade_credits':2}})
        self.assertFalse(changed);self.assertIs(unchanged,initial)
        with self.assertRaises(KeyError): apply_local_event(q,initial,'finish_supper_scene',{'scene.supper.finished':True},{})
        self.assertEqual(initial['mastery'],10)
        saved,changed=apply_local_event(q,initial,'finish_supper_scene',{'scene.supper.finished':True},{'Bounty.LocalTask':{'mastery':24,'trade_credits':2}})
        self.assertTrue(changed)
        reloaded=json.loads(json.dumps(saved))
        again,changed=apply_local_event(q,reloaded,'finish_supper_scene',{'scene.supper.finished':True},{'Bounty.LocalTask':{'mastery':24,'trade_credits':2}})
        self.assertFalse(changed);self.assertEqual(again['mastery'],34)
        self.assertEqual(again['trade_credits'],4)
        self.assertEqual(again['native_shards'],['Oath.Wreck'])
        self.assertEqual(len(again['reward_receipts']),1)

    def test_all_six_quest_outcomes_are_reachable_and_terminal(self):
        for q in QUESTS:
            todo=[q['initial_state']];seen=set(todo)
            while todo:
                a=todo.pop()
                for t in q['transitions']:
                    if t['from']==a and t['to'] not in seen:
                        seen.add(t['to']);todo.append(t['to'])
            self.assertEqual(seen,set(q['states']))
            for terminal in q['outcomes']:
                self.assertFalse(any(t['from']==terminal for t in q['transitions']))

    def test_only_authored_dani_oath_action_commits_finale(self):
        args=dict(actor='Dani',equipment_identity='ShatteredOath',state='AwaitingOathStrike',collected_mask=31,owned_equipment={'ShatteredOath'},restored=True,committed=False,authored_action=True)
        self.assertTrue(finale_may_commit(**args))
        for changed in ({'actor':'Onyx'},{'authored_action':False},{'equipment_identity':'CosmicSword'}, {'committed':True},{'collected_mask':0},{'collected_mask':15},{'collected_mask':63},{'owned_equipment':set()},{'restored':False}):
            self.assertFalse(finale_may_commit(**{**args,**changed}))

if __name__=='__main__': unittest.main(verbosity=2)
