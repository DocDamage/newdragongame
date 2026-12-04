#!/usr/bin/env python3
"""Offline reference for the proposed combat rules; never imported by Unreal.

Use this to compare authored budgets and transaction semantics. It does not model
animation cadence, hit detection, AI, UObjects, rendering, or engine save I/O.
"""
from __future__ import annotations
from copy import deepcopy
from dataclasses import dataclass
import math

ELEMENTS = {'Fire', 'Frost', 'Storm', 'Arcane', 'Venom', 'Corruption'}
STATUS = {'Bleed': (18.0, 3.0, 'Physical'), 'Burn': (20.0, 4.0, 'Fire'),
          'Venom': (24.0, 8.0, 'Venom'), 'Frost': (0.0, 4.0, 'Frost')}
OATH_GATES = {'Oath.Wreck', 'Oath.Cave', 'Oath.Keep', 'Oath.Desert', 'Oath.Volcano'}


def number(value: float, name: str, minimum: float = 0) -> float:
    if isinstance(value, bool) or not isinstance(value, (int, float)) or not math.isfinite(value) or value < minimum:
        raise ValueError(f'{name} must be a finite number >= {minimum}')
    return float(value)


def rank(value: int) -> int:
    if isinstance(value, bool) or not isinstance(value, int) or not 0 <= value <= 5:
        raise ValueError('reinforcement rank must be an integer from 0 to 5')
    return value


def attribute_scale(attribute: float) -> float:
    return 1 + min(0.5, max(0.0, (number(attribute, 'attribute') - 10) * 0.02))


def bonus_pool(other: float, wearable: float) -> float:
    return min(25.0, number(other, 'other bonus') + min(10.0, number(wearable, 'wearable bonus')))


@dataclass(frozen=True)
class Budget:
    physical: float
    elemental: float = 0.0
    element: str = 'None'
    impact: float = 0.0

    def __post_init__(self):
        for name in ('physical', 'elemental', 'impact'):
            number(getattr(self, name), name)
        if self.element not in ELEMENTS | {'None'} or (self.element == 'None' and self.elemental != 0):
            raise ValueError('elemental damage needs an explicit supported element')


def outgoing(base: Budget, *, attribute: float = 10, reinforcement: int = 0,
             coefficient: float = 1, conditional: float = 0, wearable_bonus: float = 0,
             focus: float = 0, spell: bool = False,
             impact_bonus: float = 0, wearable_impact: float = 0) -> Budget:
    """One complete action. Spell bases are explicit ability budgets, not staff melee.

    Reinforcement multiplies item damage only. Pass spell=True and reinforcement=0
    for fixed-base abilities; no staff rank or Focus is applied to status ticks.
    """
    r = rank(reinforcement)
    if spell and r:
        raise ValueError('spell budget must not inherit staff melee reinforcement')
    c = number(coefficient, 'coefficient')
    factor = attribute_scale(attribute) * (1 + 0.06 * r) * c
    factor *= 1 + bonus_pool(conditional, wearable_bonus) / 100
    if spell:
        factor *= 1 + min(25.0, number(focus, 'focus')) / 100
    else:
        number(focus, 'focus')
    impact = base.impact * c * (1 + bonus_pool(impact_bonus, wearable_impact) / 100)
    return Budget(base.physical * factor, base.elemental * factor, base.element, impact)


def split_contacts(total: Budget, weights: list[float]) -> list[Budget]:
    """Partition a full action, including posture, without paying it per contact."""
    if not weights or any(number(w, 'contact weight') <= 0 for w in weights):
        raise ValueError('contacts require positive weights')
    if not math.isclose(sum(weights), 1.0, abs_tol=1e-9):
        raise ValueError('contact weights must sum to one')
    return [Budget(total.physical*w, total.elemental*w, total.element, total.impact*w) for w in weights]


def mitigated(amount: float, rating: float) -> float:
    return number(amount, 'damage') * 100 / (100 + min(150.0, number(rating, 'rating')))


def incoming(hit: Budget, *, defense: float = 0, ward: float = 0,
             resistances: dict[str, float] | None = None,
             shield_physical: float = 0, shield_elemental: float = 0,
             guarding: bool = False, frontal: bool = False, guardable: bool = True,
             status_tick: bool = False, extra_reduction: float = 0) -> float:
    """Apply armor, one active block layer, then capped extra reduction."""
    resistances = resistances or {}
    if set(resistances) - ELEMENTS:
        raise ValueError('resistance keys must be supported elemental damage types')
    for key, value in resistances.items(): number(value, key)
    p = mitigated(hit.physical, defense)
    e = mitigated(hit.elemental, number(ward, 'ward') + resistances.get(hit.element, 0))
    sp, se = number(shield_physical, 'shield physical'), number(shield_elemental, 'shield elemental')
    if sp > 100 or se > 100: raise ValueError('block percentages must be <= 100')
    if guarding and frontal and guardable and not status_tick:
        p *= 1 - sp/100
        e *= 1 - se/100
    return (p+e) * (1-min(10.0, number(extra_reduction, 'extra reduction'))/100)


def armor_totals(loadout: list[tuple[dict, int]]) -> dict:
    """Reject duplicate identities and overlapping integrated outfit coverage."""
    occupied, identities = set(), set()
    result = {'defense': 0.0, 'ward': 0.0, 'poise': 0.0, 'weight': 0.0,
              'resistances': {key: 0.0 for key in sorted(ELEMENTS)}}
    for item, level in loadout:
        multiplier = 1 + 0.04 * rank(level)
        identity = item.get('equipment_identity_proposal', item['id'])
        slots = set(item.get('coverage_slots_proposal', [item.get('slot', 'Unspecified')]))
        if identity in identities or slots & occupied:
            raise ValueError('duplicate equipment identity or overlapping protection')
        identities.add(identity); occupied.update(slots)
        result['weight'] += number(item['weight'], 'weight')
        if item['kind'] == 'Shield':
            if any(item.get(k, 0) for k in ('physical_defense', 'ward', 'poise')):
                raise ValueError('shield has passive protection')
            continue
        result['defense'] += number(item.get('physical_defense', 0), 'defense') * multiplier
        result['ward'] += number(item.get('ward', 0), 'ward') * multiplier
        result['poise'] += number(item.get('poise', 0), 'poise')
        for key, value in item.get('resistances', {}).items():
            if key not in ELEMENTS: raise ValueError('unknown resistance')
            result['resistances'][key] += number(value, key) * multiplier
    return result


def status_tick_budget(name: str) -> tuple[Budget, float]:
    if name not in STATUS: raise ValueError('unsupported status')
    damage, duration, element = STATUS[name]
    return (Budget(damage, impact=0) if element == 'Physical'
            else Budget(0, damage, element, 0)), duration


@dataclass
class StatusMeter:
    name: str
    buildup: float = 0.0
    last_hit: float | None = None
    last_time: float = 0.0
    blocked_until: float = 0.0

    def add(self, amount: float, time: float, reduction: float = 0) -> bool:
        """Caller enforces first-target/one-budget-per-action ownership."""
        if self.name not in STATUS: raise ValueError('unsupported status')
        time = number(time, 'time')
        amount = number(amount, 'buildup')
        reduction = min(25.0, number(reduction, 'buildup reduction'))
        if time < self.last_time: raise ValueError('status time cannot move backward')
        if self.last_hit is not None:
            decay_start = max(self.last_time, self.last_hit+3)
            self.buildup = max(0, self.buildup-max(0, time-decay_start)*20)
        self.last_time = time
        if time < self.blocked_until: return False
        addition = amount*(1-reduction/100)
        if addition == 0: return False
        self.buildup += addition
        self.last_hit = time
        if self.buildup < 100: return False
        self.buildup = 0
        self.blocked_until = time+STATUS[self.name][1]+3
        return True


def trade_amount(value: int, name: str, *, capped: bool = True) -> int:
    if isinstance(value, bool) or not isinstance(value, int) or value < 0 or (capped and value > 999):
        raise ValueError(f'{name} must be an integer in its supported wallet range')
    return value


def claim_pending_trade(snapshot: dict, receipt: str) -> tuple[dict, bool]:
    pending = snapshot.get('pending_rewards', {}).get(receipt)
    if not pending: return snapshot, False
    if receipt not in snapshot.get('reward_receipts', []):
        raise ValueError('pending reward has no committed event receipt')
    balance = trade_amount(snapshot.get('trade_credits', 0), 'trade credits')
    amount = trade_amount(pending['trade_credits'], 'pending credits', capped=False)
    credit = min(amount, 999-balance)
    if not credit: return snapshot, False
    result = deepcopy(snapshot)
    result['trade_credits'] = balance+credit
    if amount == credit: del result['pending_rewards'][receipt]
    else: result['pending_rewards'][receipt]['trade_credits'] = amount-credit
    return result, True


def apply_local_event(quest: dict, snapshot: dict, event: str, facts: dict,
                      reward_classes: dict[str, dict]) -> tuple[dict, bool]:
    """Pure transaction model: return a new snapshot or the unchanged snapshot.

    External engine event ownership, persistence and disk failures need real UE
    verification. No generated dialogue is accepted as a source of facts.
    """
    current = snapshot.get('local_states', {}).get(quest['id'], quest['initial_state'])
    candidates = [t for t in quest['transitions'] if t['from'] == current and t['event'] == event]
    if len(candidates) > 1: raise ValueError('ambiguous quest event')
    if not candidates: return snapshot, False
    t = candidates[0]
    if not all(facts.get(key) is True for key in t['requires_all']): return snapshot, False
    result = deepcopy(snapshot)
    receipt = quest['reward_receipt']
    award = t.get('award_on_entry')
    receipts = result.setdefault('reward_receipts', [])
    if award and receipt not in receipts:
        reward = reward_classes[award]  # Fail before mutating caller-owned snapshot.
        result['mastery'] = number(result.get('mastery', 0), 'mastery') + number(reward['mastery'], 'mastery reward')
        current_credits = trade_amount(result.get('trade_credits', 0), 'trade credits')
        payout = trade_amount(reward['trade_credits'], 'trade reward', capped=False)
        paid = min(payout, 999-current_credits)
        result['trade_credits'] = current_credits+paid
        if payout > paid:
            result.setdefault('pending_rewards', {})[receipt] = {'trade_credits': payout-paid}
        receipts.append(receipt)
    result.setdefault('local_states', {})[quest['id']] = t['to']
    if t['to'] in quest['outcomes']:
        result.setdefault('local_outcomes', {})[quest['id']] = t['to']
    return result, True


def finale_may_commit(*, actor: str, equipment_identity: str, state: str,
                      collected_mask: int, owned_equipment: set[str], restored: bool,
                      committed: bool, authored_action: bool) -> bool:
    """Inputs represent authoritative native claim/ownership state, not dialogue.

    DefeatedGates alone is insufficient: native fragment pickups set CollectedMask.
    The engine must validate actor identity and the committed action separately.
    """
    return (not committed and authored_action and actor == 'Dani'
            and equipment_identity == 'ShatteredOath' and state == 'AwaitingOathStrike'
            and type(collected_mask) is int and collected_mask == 0b11111
            and restored is True and 'ShatteredOath' in owned_equipment)
