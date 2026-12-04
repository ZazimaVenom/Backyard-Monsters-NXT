#!/usr/bin/env python3
"""Extract original MR3 Champion rules and atlas cells without executing Flash.

Rebuild from the original repository or the packaged Original/Champions sources.
Original media is read-only; only the Cage's open composite is derived.
"""
from __future__ import annotations

import argparse
import copy
import hashlib
import json
from pathlib import Path
import re
import zlib

from PIL import Image, ImageOps

CAGE = 'client/scripts/CHAMPIONCAGE.as'
BASE = 'client/scripts/com/monsters/monsters/champions/ChampionBase.as'
CHAMBER = 'client/scripts/CHAMPIONCHAMBER.as'
POPUP = 'client/scripts/CHAMPIONCAGEPOPUP.as'
YARD = 'client/scripts/YARD_PROPS.as'
SPRITES = 'client/scripts/SPRITES.as'
SWF = 'client/scripts/_assets/assets.swf'
ENGLISH = 'server/public/gamestage/assets/english.json'
SOURCE_FILES = (
    CAGE, BASE, CHAMBER, POPUP, YARD, SPRITES, ENGLISH,
    'client/scripts/CHAMPIONSELECTPOPUP.as', 'client/scripts/CHAMPIONCHAMBERPOPUP.as',
    'client/scripts/CHAMPIONNAMEPOPUP.as', 'client/scripts/STORE.as',
    'client/scripts/BUILDING9.as', 'client/scripts/BUILDINGINFO.as',
    'client/scripts/ATTACK.as', 'client/scripts/CREATURES.as',
    'client/scripts/com/monsters/monsters/champions/Fomor.as',
    'client/scripts/com/monsters/monsters/champions/Korath.as',
    'client/scripts/com/monsters/monsters/champions/Krallen.as',
    'client/scripts/com/monsters/display/SpriteData.as',
    'client/scripts/com/monsters/monsters/components/abilities/AOEEnrage.as',
    'client/scripts/com/monsters/monsters/components/abilities/Enrage.as',
    'client/scripts/com/monsters/monsters/components/modifiers/ArmorPropertyModifier.as',
    'client/scripts/com/monsters/monsters/MonsterBase.as',
    'client/scripts/com/monsters/monsters/creeps/CreepBase.as',
    'client/scripts/GIBLETS.as', 'client/scripts/GIBLET.as',
    'client/scripts/Targeting.as', 'client/scripts/FIREBALL.as',
    'client/scripts/FIREBALLS.as', 'client/scripts/GLOBAL.as', 'client/scripts/BFOUNDATION.as',
    'client/scripts/BASE.as',
    'client/scripts/com/monsters/replayableEvents/attacking/monsterMadness/MonsterMadness.as',
    'client/scripts/com/monsters/replayableEvents/looting/wotc/WrathOfTheChampion.as',
    'client/scripts/com/monsters/replayableEvents/looting/wotc/rewards/KorathRewards.as',
    'client/scripts/com/monsters/replayableEvents/looting/wotc/rewards/KorathReward.as',
    'server/src/game-data/stats/championStats.ts',
    'server/src/schemas/ChampionSchema.ts',
    'server/src/controllers/base/save/handlers/championHandler.ts',
    'server/src/services/events/monsterMadness/korathRewards.ts',
    'server/src/config/MonsterMadnessConfig.ts', 'asconfig.json',
)


def _text(source: Path, name: str) -> str:
    return (source / name).read_text(encoding='utf-8-sig')


def _pick(values, index, default=0):
    return values[min(index, len(values) - 1)] if isinstance(values, list) and values else default


def original_guardians(source: Path) -> dict:
    from prepare_assets import LiteralParser
    text = _text(source, CAGE)
    return LiteralParser(text.split('public static var _guardians:Object =', 1)[1]).value()


def _original_buildings(source: Path) -> list:
    from prepare_assets import LiteralParser
    text = _text(source, YARD)
    marker = re.search(r'_[A-Za-z_]+\s*:\s*Array\s*=\s*', text)
    if not marker:
        raise ValueError('Missing original building table')
    return LiteralParser(text[marker.end():]).value()


def read_champion_rules(source: Path) -> dict:
    """The active MR3 table is the literal; setFeedProps is the non-MR3 override."""
    from prepare_assets import LiteralParser
    texts = {name: _text(source, name) for name in SOURCE_FILES}
    checks = (
        (CAGE, 'STARVETIMER:uint = 3600 * 24', 'starvation grace'),
        (CAGE, 'if (!MapRoomManager.instance.isInMapRoom3)', 'MR3 diets'),
        (CAGE, 'return _guardians["G" + param1].props.powerLevel > 0', 'ordinary champion availability'),
        (CAGE, 'override public function modifyHealth', 'Cage invulnerability'),
        (BASE, 'attackDelayProperty.value = 56;', 'ordinary attack delay'),
        (BASE, 'this.modifyHealth(int(maxHealth * 5 / this._regen) * param1);', 'integer healing ticks'),
        (BASE, 'return STORE.GetTimeCost(_loc2_, false);', 'healing has no five-minute waiver'),
        (CHAMBER, 'BASE._guardianData[_loc1_].ft -= GLOBAL.Timestamp();', 'freeze pauses hunger'),
        (CHAMBER, 'if (health < maxHealth)', 'damaged chamber blocks thaw'),
        ('client/scripts/CHAMPIONNAMEPOPUP.as', 'if (tInput.text.length > 12)', 'name length'),
        (POPUP, '_loc1_ *= 2;', 'early evolution cost multiplier'),
        ('client/scripts/com/monsters/replayableEvents/looting/wotc/WrathOfTheChampion.as',
         'return isAtHome && !MapRoomManager.instance.isInMapRoom3;', 'WoTC excludes MR3'),
    )
    for name, token, meaning in checks:
        if token not in texts[name]:
            raise ValueError('Original Champion source changed: ' + meaning)
    raw = original_guardians(source)
    english = json.loads(texts[ENGLISH]); english = english.get('core', english)
    non_mr3 = {}
    overrides = texts[CAGE].split('function setFeedProps', 1)[1].split('public function', 1)[0]
    for match in re.finditer(r'_guardians\.(G[1-4])\.props\.(feeds|bonusFeeds)\s*=\s*', overrides):
        non_mr3.setdefault(match[1], {})[match[2]] = LiteralParser(overrides[match.end():]).value()
    champions = []
    for cid in ('G1', 'G2', 'G3', 'G4', 'G5'):
        row = raw[cid]; props = row['props']; count = len(props['health'])
        levels = []
        for index in range(count):
            number = index + 1
            delay = 8 if cid == 'G3' else (72 if number <= 2 else 80) if cid == 'G4' else 56
            level = {'level': number, 'health': props['health'][index],
                     'damage': _pick(props['damage'], index), 'speed': _pick(props['speed'], index),
                     'range': _pick(props['range'], index), 'healSeconds': _pick(props['healtime'], index),
                     'feedCount': _pick(props['feedCount'], index) if index < len(props['feedCount']) else 0,
                     'feedSeconds': _pick(props['feedTime'], index),
                     'feedShiny': _pick(props['feedShiny'], index) if index < len(props['feedShiny']) else 0,
                     'feeds': copy.deepcopy(props['feeds'][index]) if index < len(props['feeds']) else {},
                     'movement': _pick(props['movement'], index, 'ground'),
                     'attack': _pick(props['attack'], index, 'melee'),
                     'buffs': _pick(props['buffs'], index), 'buffRadius': _pick(props.get('buffRadius', []), index),
                     'attackDelayTicks': delay, 'attackIntervalTicks': delay + 1,
                     'attackIntervalSeconds': (delay + 1) / 72,
                     'movementPixelsPerSecond': _pick(props['speed'], index) * 72 / 4,
                     'offsetX': _pick(props['offset_x'], index), 'offsetY': _pick(props['offset_y'], index)}
            levels.append(level)
        bonuses = []
        for index in range(3):
            bonuses.append({'level': index + 1, 'health': _pick(props['bonusHealth'], index),
                'damage': _pick(props['bonusDamage'], index), 'speed': _pick(props['bonusSpeed'], index),
                'range': _pick(props['bonusRange'], index), 'buffs': _pick(props['bonusBuffs'], index),
                'feeds': copy.deepcopy(_pick(props['bonusFeeds'], index, {})),
                'feedShiny': _pick(props['bonusFeedShiny'], index)})
        class_type = 'basic' if row['classType']['symbol'] == 'CLASS_TYPE_BASIC' else 'special'
        champion = {'id': cid, 'type': int(cid[1:]), 'name': row['name'],
            'description': english.get(row['description'], row['description']),
            'title': english.get(row['title'], row['title']), 'classType': class_type,
            'trainable': class_type == 'basic' and props['powerLevel'] > 0,
            'initialPowerLevel': props['powerLevel'], 'maxLevel': count,
            'levels': levels, 'bonusLevels': bonuses, 'selectionTexture': row.get('selectGraphic', ''),
            'sourceProps': props, 'nonMR3FeedOverrides': non_mr3.get(cid, {}),
            'acquisition': {'method': 'raise', 'resourceCost': 0, 'shinyCost': 0, 'seconds': 0}}
        if cid == 'G4':
            champion['acquisition'] = {'method': 'event_reward', 'implemented': False,
                'reason': 'Korath requires an earned Monster Madness/Wrath of the Champion reward and Inferno feeding monsters. These dependent event/campaign systems are not implemented in NXT.',
                'monsterMadnessScoreGoals': [42000000, 94500000, 160125000],
                'powerRewards': ['Korath', 'Breath of Fire', 'Fists of Doom'],
                'wrathOfTheChampionQualifiesInMR3': False}
        elif cid == 'G5':
            champion['acquisition'] = {'method': 'king_of_the_hill', 'implemented': False,
                'reason': 'Krallen is a special KOTH champion, not an ordinary Cage selection. KOTH is not implemented in NXT.',
                'sourcePopupScoreGoals': [1000000000, 1500000000, 2000000000],
                'spriteLevelSource': 'powerLevel', 'ordinaryEvolution': False}
        champions.append(champion)
    buildings = []
    for row in _original_buildings(source):
        if row['id'] not in (114, 119):
            continue
        cost = row['costs'][0]
        buildings.append({'id': row['id'], 'name': english.get(row['name'], row['name']),
            'maxLevel': len(row['costs']), 'quantityByTownHall': row['quantity'],
            'cost': {name: cost[f'r{i}'] for i, name in enumerate(('twigs', 'pebbles', 'putty', 'goo'), 1)},
            'buildSeconds': cost['time'], 'requirements': cost['re'], 'health': row['hp'][0],
            'repairSeconds': row['repairTime'][0], 'invulnerable': row['id'] == 114})
    return {'schema': 1, 'worldMode': 'MapRoom3', 'sourceSimulationHz': 72, 'sourceDisplayHz': 40,
        'constants': {'cageBuildingType': 114, 'chamberBuildingType': 119, 'juicerBuildingType': 9,
            'feedSeconds': 82800, 'starveSeconds': 86400, 'maxActiveBasicChampions': 1,
            'maxOwnedPerType': 1, 'maxFoodBonus': 3, 'renameLimit': 12, 'healTickSeconds': 5,
            'earlyFeedMultiplier': 2, 'lootModifier': 1.5, 'lootMultiplier': 2,
            'sourcePixelsPerNativeCell': 20, 'sourceMovementDivisor': 4,
            'defenseMovementMultiplier': 1.5, 'penMovementMultiplier': 0.5},
        'lifecycle': {'raise': 'Free, level 1, full health, no feeds or bonus, first feed due after 23 hours.',
            'healthyMonsterFeedsOnly': True, 'feedIsAtomic': True,
            'evolveRestoresFullHealth': True, 'earlyEvolutionCost': '2 * feedShiny * (feedCount - feeds)',
            'maxBonusHungryFeedRenewsTimer': True,
            'bonusHealthOnFeed': 'Add the new tier total bonus health, then clamp to new maximum, matching FeedGuardian.',
            'starvation': 'After nextFeedAt + 86400, lose feed progress or one level-six food bonus; evolution never decreases.',
            'nativeStarvationCatchup': 'At most one loss per observed expired deadline, then nextFeedAt = hostNow + 82800. No client-session immunity or elapsed-seconds bulk bonus penalty.',
            'feedReadyComparison': 'hostNow > nextFeedAt; equality remains fed and is eligible for freezing.',
            'healCost': 'min(ceil(int((maxHealth-health)/maxHealth*healSeconds)*20/3600), int(sqrt(int((maxHealth-health)/maxHealth*healSeconds)*0.8)))',
            'healFiveMinuteWaiver': False, 'passiveHeal': 'int(maxHealth*5/healSeconds) per 5 seconds at home',
            'freezeRequiresFullHealth': True, 'freezeRequiresFed': True,
            'freezePausesFeedClock': True, 'thawRequiresFullHealthChamber': True,
            'frozenSurviveChamberDestruction': True, 'frozenConsumeHousing': False,
            'chamberStorageLimit': 'One record per champion type; no chamber-level slot limit exists in source.',
            'recycleCageWithChampion': False, 'recycleChamberWithFrozen': False,
            'deployRequiresPositiveHealth': True, 'defeatedChampionRetreats': True,
            'release': 'Source action is permanent juicing via Monster Juicer (9); no resource payout is created for a champion.',
            'persistedSourceFields': ['t', 'hp', 'l', 'ft', 'fd', 'fb', 'pl', 'nm', 'status'],
            'statuses': {'normal': 0, 'frozen': 1, 'juiced': 2, 'destroyed': 3, 'refund': 4, 'migrated': 5}},
        'combatRules': {'sourceSimulationHz': 72, 'meleeAttackDelayTicks': 56,
            'meleeSteadyAttackTicks': 57, 'savedHealthZeroRetreats': True,
            'championLootModifier': 1.5, 'baseMonsterLootMultiplier': 0.5,
            'effectiveChampionLootMultiplier': 2,
            'fomorProjectileLootMultiplier': 1,
            'mr3StorageLootCreditFraction': 0.9,
            'championReceivedHealingProjectileFactor': 0.1,
            'lootApplication': 'Per surviving hit: G1/G2 use BFOUNDATION.Loot multiplier 2; Fomor FIREBALL passes DummyTarget and uses multiplier 1. Never award the same harvested resources again at battle settlement.',
            'nativeLootPolicy': 'Preserve the existing storage cap and victory-only InvasionLootFraction against the remaining bank; do not import the legacy under-level-20 boost or overflow policy.',
            'fomor': {'attackDelayTicks': 8, 'steadyAttackTicks': 9, 'flyingFromLevel': 3,
                'auraRadiusPixels': 250, 'auraCheckTicks': 30, 'auraExcludesOwner': True,
                'auraEligible': ['friendly_ground', 'friendly_flying', 'friendly_invisible'],
                'auraStacksWithItself': False,
                'auraBuff': 'level.buffs + bonusLevel.buffs',
                'auraMoveAndAttackSpeedFactor': '1 + 2 * auraBuff',
                'auraDamageFactor': '(1 - auraBuff) * (1 - otherArmor)',
                'supportAllySearchPixels': 1500, 'supportPreference': 'nearest wounded ally',
                'defenseSearchPixels': 800, 'projectileMaximumSpeed': 8,
                'projectileISOPixelsPerStep': 4, 'projectileSteerTicks': 5,
                'projectileHitPixels': 8, 'projectileClipFrame': 3,
                'flyingAltitudeISOPixels': 108,
                'projectileLaunch': '0.8 * (ownerGroundPosition + (0,-altitude)) + 0.2 * targetPosition'}},
        'uiLabels': {key: value for key, value in english.items()
            if key.startswith(('gcage_', 'gselect_', 'gchamber_', 'mon_gorgo', 'mon_drull', 'mon_fomor'))
            or key in ('btn_evolution', 'btn_dailyfeed', 'btn_feednow', 'btn_healchampion',
                       'btn_freeze', 'btn_thaw', 'btn_freezename', 'btn_thawname', 'btn_juiceguardian')},
        'sourceQuirks': [
            'evolveShiny and bonusFeedTime remain in sourceProps for provenance; live UI uses feedShiny*2*remaining feeds and FeedGuardian uses feedTime (23 hours).',
            'Legacy non-MR3 diets are retained separately and are not used by the active MR3 game.',
            'The old client _warnStarve flag can suppress repeat pre-level-six starvation in one loaded session; the native host must use explicit persisted deadlines rather than client-session flags.',
            'ChampionBase constructor coerces zero health to one, but saved stock/deployment checks require positive health. Native save data must preserve injured health zero until healed.',
            'Krallen has five stat levels and three power-level sprite atlases; it is not a six-level ordinary Cage champion.'
        ], 'buildings': buildings, 'champions': champions}


def read_champion_lifecycle(source: Path) -> dict:
    """Source-verified local presentation timings; never a second economy clock."""
    texts = {name: _text(source, name) for name in (
        BASE, CAGE, CHAMBER, 'client/scripts/com/monsters/monsters/MonsterBase.as',
        'client/scripts/com/monsters/monsters/creeps/CreepBase.as',
        'client/scripts/BUILDING9.as', 'client/scripts/GIBLETS.as',
        'client/scripts/GIBLET.as', 'client/scripts/CHAMPIONNAMEPOPUP.as')}
    creep = texts['client/scripts/com/monsters/monsters/creeps/CreepBase.as']
    base = texts[BASE]; cage = texts[CAGE]; chamber = texts[CHAMBER]
    monster = texts['client/scripts/com/monsters/monsters/MonsterBase.as']
    juicer = texts['client/scripts/BUILDING9.as']
    def require(text: str, token: str, meaning: str):
        if token not in text:
            raise ValueError('Original Champion presentation source changed: ' + meaning)
    def number(text: str, pattern: str, meaning: str) -> float:
        found = re.search(pattern, text)
        if not found:
            raise ValueError('Original Champion presentation source changed: ' + meaning)
        return float(found[1])
    champion_move = base.split('override protected function move():void', 1)[1]
    creep_move = creep.split('override protected function move():void', 1)[1]
    require(base, '"speed") / 2;', 'Champion constructor speed divisor')
    require(creep, '"speed", param5, _friendly) / 2;', 'food constructor speed divisor')
    for body in (champion_move, creep_move):
        require(body, '_speed = moveSpeed * 0.5;', 'movement speed divisor')
    require(champion_move, 'if (_behaviour == "juice" || _behaviour == "cage" || _behaviour == "bunker" || _behaviour == "freeze") {\n                _speed *= 1.5;', 'Champion journey multiplier')
    require(creep_move, 'if (_behaviour == k_sBHVR_JUICE || _behaviour == k_sBHVR_HOUSING || _behaviour == k_sBHVR_BUNKER) {\n                _speed *= 1.5;', 'food has no Juicer travel multiplier')
    require(monster, 'this.WaypointTo(CREATURES._guardian._tmpPoint, null);', 'food target')
    require(monster, 'this._behaviour === k_sBHVR_FEED', 'food wall bypass')
    require(cage, 'new Point(-60 + Math.random() * 135, 65 + Math.random() * 50)', 'Housing spawn rectangle')
    require(cage, '_loc11_.changeModeFeed();', 'existing resident food selection')
    require(base, 'new Rectangle(GLOBAL._bChamber._mc.x, GLOBAL._bChamber._mc.y, 80, 80), this.setWaypoints, true)', 'freeze path')
    require(chamber, 'p = new Point(x, y + 80);', 'thaw spawn')
    require(base, 'new Point(_house._mc.x + 50, _house._mc.y + 60);', 'cage return doorway')
    takeoff = base.split('override public function changeModeJuice():void', 1)[1].split('override public function changeModeAttack', 1)[0]
    landing = base.split('public function tickBJuice', 1)[1].split('public function tickBFreeze', 1)[0]
    cage_landing = base.split('public function tickBCage', 1)[1].split('public function tickBRetreat', 1)[0]
    require(takeoff, '"ease": Sine.easeIn', 'release takeoff easing')
    require(landing, '"ease": Sine.easeOut', 'release landing easing')
    require(cage_landing, '"ease": Sine.easeOut', 'cage landing easing')
    food = re.search(r'GIBLETS\.Create\(_tmpPoint, ([0-9.]+), ([0-9]+), _goo / ([0-9]+), ([0-9]+)\);', creep)
    if not food:
        raise ValueError('Original Champion presentation source changed: food sacrifice particles')
    require(juicer, 'GIBLETS.Create(_spoutPoint.add(new Point(_mc.x, _mc.y)), 2, 1000, _loc2_, _spoutHeight);', 'Champion Juicer particles')
    require(juicer, 'this._blend += param1;\n            this._guardian = 1;', 'Champion release has no resource award')
    require(texts['client/scripts/GIBLET.as'], 'SOUNDS.Play("splat5");', 'giblet landing sound')
    require(juicer, 'SOUNDS.Play("juice");', 'Juicer cycle sound')
    require(base, 'SOUNDS.Play("monsterland" + (1 + int(Math.random() * 3)));', 'injured attack retreat sound')
    require(texts['client/scripts/CHAMPIONNAMEPOPUP.as'], 'SOUNDS.Play("levelup");', 'naming popup sound')
    # These methods have no direct sound in the supplied Flash source. Do not
    # turn the naming popup's generic cue into a made-up evolution jingle.
    for body, meaning in (
        (cage.split('public function SpawnGuardian', 1)[1].split('public function canSpawnGuardian', 1)[0], 'raising'),
        (base.split('public function levelSet', 1)[1].split('protected function tickBAttack', 1)[0], 'evolution'),
        (cage.split('public function FeedGuardian', 1)[1], 'feeding'),
        (chamber.split('public function FreezeGuardian', 1)[1].split('public function ThawGuardian', 1)[0], 'freezing'),
        (chamber.split('public function ThawGuardian', 1)[1].split('override public function Setup', 1)[0], 'thawing')):
        if 'SOUNDS.Play' in body:
            raise ValueError('Original Champion presentation source changed: new direct ' + meaning + ' sound')
    return {
        'schema': 1, 'sourceSimulationHz': 72,
        'economicCommit': 'immediate_host_action', 'journeysAreCosmetic': True,
        'speedPixelsPerSecondPerSourceSpeed': {'food': 72 / 4, 'championTravel': 72 / 4 * 1.5, 'championPen': 72 / 4 * .5},
        'food': {'target': 'current_champion_position', 'ignoreWalls': True,
            'preferExistingResident': True, 'missingResidentsSpawnAtHousing': True,
            'housingSpawnIsoRect': [-60, 65, 135, 50],
            'sacrifice': {'scale': float(food[1]), 'distance': int(food[2]),
                'gooDivisor': int(food[3]), 'height': int(food[4]), 'landingSound': 'splat5'},
            'paidFeedingCreatesFoodWalkers': False},
        'freeze': {'targetBuilding': 119, 'targetIsoRect': [0, 0, 80, 80],
            'ignoreWalls': True, 'removeAtArrival': True, 'directSound': None},
        'thaw': {'spawnIsoOffset': [0, 80], 'targetBuilding': 114,
            'sourceCageReturnDoorIsoOffset': [50, 60], 'ignoreWalls': True,
            'sourceThawWaypointQuirk': 'changeModeCage takes its doorway from the previous house (Chamber) before assigning the Cage; tickBCage then targets PointInCage.',
            'flyingLandingSeconds': number(cage_landing, r'TweenLite\.to\(_rasterPt, ([0-9.]+),', 'cage landing duration'),
            'flyingLandingEase': 'Sine.easeOut', 'directSound': None},
        'release': {'targetBuilding': 9, 'targetIsoRect': [0, 0, 80, 80],
            'ignoreWalls': True, 'resourcePayout': 0,
            'flyingTakeoffSeconds': number(takeoff, r'TweenLite\.to\(_rasterPt, ([0-9.]+),', 'release takeoff duration'),
            'flyingTakeoffEase': 'Sine.easeIn', 'flyingAltitudePixels': 108,
            'flyingLandingSeconds': number(landing, r'TweenLite\.to\(_rasterPt, ([0-9.]+),', 'release landing duration'),
            'flyingLandingEase': 'Sine.easeOut', 'cycleSound': 'juice',
            'gibletScale': 2, 'gibletDistance': 1000, 'gibletCapBeforeBuildingLevelMultiplier': 70,
            'gibletLandingSound': 'splat5'},
        'audio': {'raiseDirect': None, 'evolutionDirect': None, 'feedingDirect': None,
            'freezeDirect': None, 'thawDirect': None, 'namingPopup': 'levelup',
            'injuredAttackingRetreat': ['monsterland1', 'monsterland2', 'monsterland3'],
            'attackHit': 'hit4', 'attackHitVolumeRange': [.1, .2]},
        'sources': {'food': 'CHAMPIONCAGE.FeedGuardian; MonsterBase.changeModeFeed; CreepBase.tickBDeathRun',
            'freeze': 'CHAMPIONCHAMBER.FreezeGuardian; ChampionBase.changeModeFreeze/tickBFreeze',
            'thaw': 'CHAMPIONCHAMBER.ThawGuardian; ChampionBase.changeModeCage/tickBCage',
            'release': 'ChampionBase.changeModeJuice/tickBJuice; BUILDING9.BlendGuardian/TickFast/AnimFrame',
            'giblets': 'GIBLETS.Create; GIBLET.init/Arrived'}}


def fomor_projectile_trace(raw: bytes) -> dict:
    """Resolve the actual third FIREBALL_CLIP pose, including its placement."""
    from prepare_mission_art import _Reader, _tags
    if len(raw) < 12 or raw[:3] not in (b'CWS', b'FWS'):
        raise ValueError('Unsupported original Champion SWF')
    body = raw[:8] + zlib.decompress(raw[8:]) if raw[:3] == b'CWS' else raw
    if len(body) != int.from_bytes(body[4:8], 'little'):
        raise ValueError('Truncated original Champion SWF')
    cursor = _Reader(body, 8); cursor.rect(); cursor.position += 4
    symbols, definitions = {}, {}
    for code, chunk in _tags(body, cursor.position):
        reader = _Reader(chunk)
        if code in (2, 22, 32, 83, 39):
            definitions[reader.u16()] = (code, chunk)
        elif code == 76:
            for _ in range(reader.u16()):
                identity = reader.u16(); symbols[reader.string()] = identity
    sprite = symbols.get('FIREBALL_CLIP'); code, chunk = definitions[sprite]
    if code != 39 or int.from_bytes(chunk[2:4], 'little') != 3:
        raise ValueError('Original Fomor projectile timeline changed')
    display, frames = {}, []
    for code, item in _tags(chunk, 4):
        reader = _Reader(item)
        if code == 26:
            flags = reader.u8(); depth = reader.u16(); entry = display.get(depth, {}).copy()
            if flags & 2: entry['shape'] = reader.u16()
            if flags & 4: entry['matrix'] = reader.matrix()
            if flags & 8: entry['colorTransform'] = reader.color_transform()
            display[depth] = entry
        elif code == 28:
            display.pop(reader.u16(), None)
        elif code == 1:
            frames.append(copy.deepcopy(display))
        elif code in (4, 5, 70, 94):
            raise ValueError('Original Fomor projectile placement encoding changed')
    expected = {'shape': 2549, 'matrix': [1, 0, 0, 1, 0, 0]}
    if len(frames) != 3 or frames[2] != {1: expected}:
        raise ValueError('Original Fomor projectile is no longer the original third pose')
    code, shape = definitions[2549]; reader = _Reader(shape); reader.u16(); bounds = reader.rect()
    if code != 2 or bounds != [-4.5, 4.5, -4.5, 4.5]:
        raise ValueError('Original Fomor projectile bounds changed')
    return {'symbol': 'FIREBALL_CLIP', 'spriteId': sprite, 'frame': 3, 'shapeId': 2549,
        'boundsPixels': bounds, 'matrix': expected['matrix'], 'shapeSha256': hashlib.sha256(shape).hexdigest()}


def _animation_rows(cid: str, level: int, rows: int) -> dict:
    if cid in ('G1', 'G2'):
        walk, attack, idle = list(range(1, 8)), list(range(8, 15 if level < 4 else 16)), [0]
    elif cid == 'G3':
        walk = list(range(1, 8 if level == 1 else 9 if level == 2 else 7)); attack = walk; idle = [0]
    elif cid == 'G4':
        start = 8 if level <= 2 else 9 if level == 3 else 10
        walk, attack, idle = list(range(start)), list(range(start, 17 if level <= 2 else 19 if level == 3 else 20)), [0]
    else:
        walk, attack, idle = list(range(10)), list(range(10, 16)), list(range(10))
    result = {}
    for state, sequence in (('idle', idle), ('walk', walk), ('attack', attack)):
        valid = [min(value, rows - 1) for value in sequence]
        result[state] = {'rows': valid, 'fps': 9 if len(valid) > 1 else 0, 'loop': True}
        if valid != sequence:
            result[state].update(sourceRows=sequence, sourceQuirk='Source Korath level 3 requests row 18 from an 18-row atlas; hold the last valid row 17 without reading adjacent or missing pixels.')
    if cid == 'G4' and level >= 5:
        result['stomp'] = {'rows': list(range(20, 30)), 'fps': 9, 'loop': False}
    return result


def prepare_champion_art(source: Path, assets: Path, data: Path, rules: dict, buildings: list | None) -> dict:
    """Unmodified 16-facing-column source atlases; source bounds and pivots."""
    text = _text(source, SPRITES); inputs = {}; champions = []; derived = []
    def record(relative):
        path = assets / relative; content = path.read_bytes()
        authored = 'client/' + relative.removeprefix('source_client/') if relative.startswith('source_client/') else 'server/public/assets/' + relative
        original = source / authored
        if original.exists() and original.read_bytes() != content:
            raise ValueError('Original Champion media was changed: ' + relative)
        with Image.open(path) as img:
            width, height = img.size
        inputs[relative] = {'texture': relative, 'source': authored, 'sha256': hashlib.sha256(content).hexdigest(),
            'bytes': len(content), 'width': width, 'height': height}
        return width, height
    for champion in rules['champions']:
        cid = champion['id']; levels = []
        pattern = r'_sprites\.' + cid + r'_(\d+)\s*=\s*new SpriteData\("([^"]+)",\s*([\d.]+),\s*([\d.]+),'
        for match in re.finditer(pattern, text):
            level = int(match[1]); texture = match[2]; fw, fh = int(float(match[3])), int(float(match[4]))
            width, height = record(texture)
            if width != fw * 16 or height % fh:
                raise ValueError('Original Champion atlas no longer has complete cells: ' + texture)
            row = champion['levels'][level - 1]; rows = height // fh
            sprite = {'texture': texture, 'frameWidth': fw, 'frameHeight': fh,
                'textureWidth': width, 'textureHeight': height, 'columns': 16, 'rows': rows,
                'frames': 16 * rows, 'directions': 16, 'layout': 'facing_columns_state_rows',
                'sourceFacingOffsetDegrees': -45, 'pivotX': -row['offsetX'], 'pivotY': -row['offsetY'],
                'fps': 9, 'sourceSimulationHz': 72, 'sourceFrameDivisor': 8,
                'animations': _animation_rows(cid, level, rows)}
            presentation = {'level': level, 'texture': texture, 'sprite': sprite}
            for field, path in (('portraitTexture', f'monsters/{cid}_L{level}-250.png'),
                                ('evolutionTexture', f'monsters/{cid}_L{level}-150.png'),
                                ('nextEvolutionTexture', f'monsters/{cid}_L{level + 1}-150G.png'),
                                ('stockTexture', f'monsters/{cid}_L{level}-small.png')):
                if (assets / path).is_file():
                    record(path); presentation[field] = path
            levels.append(presentation)
        champion_art = {'id': cid, 'levels': levels,
            'spriteLevelSource': 'powerLevel' if cid == 'G5' else 'level',
            'selectionTexture': champion['selectionTexture']}
        if champion['selectionTexture'] and (assets / champion['selectionTexture']).exists():
            record(champion['selectionTexture'])
        champions.append(champion_art)
    if sum(len(champ['levels']) for champ in champions) != 27:
        raise ValueError('Expected all 27 original Champion atlases')
    original = next(row for row in _original_buildings(source) if row['id'] == 114)
    specs = original['imageData']['1']; parts = []; source_layers = []
    for kind in ('shadowopen', 'topopen'):
        spec = specs[kind]; texture = original['imageData']['baseurl'] + spec[0]; record(texture)
        with Image.open(assets / texture) as img:
            part = img.convert('RGBA')
        if kind.startswith('shadow'):
            alpha = ImageOps.invert(part.convert('L')); part = Image.new('RGBA', part.size, (0, 0, 0, 0)); part.putalpha(alpha)
        x, y = spec[1]; parts.append((part, x, y)); source_layers.append({'texture': texture, 'offset': [x, y]})
    left = min(x for _, x, _ in parts); top = min(y for _, _, y in parts)
    right = max(x + part.width for part, x, _ in parts); bottom = max(y + part.height for part, _, y in parts)
    composite = Image.new('RGBA', (right - left, bottom - top), (0, 0, 0, 0))
    for part, x, y in parts:
        composite.alpha_composite(part, (x - left, y - top))
    relative = 'derived/buildings/champions/114_L1_open.png'; target = assets / relative
    target.parent.mkdir(parents=True, exist_ok=True); composite.save(target)
    opened = {'texture': relative, 'pixelWidth': composite.width, 'pixelHeight': composite.height, 'pivotX': -left, 'pivotY': -top}
    derived.append({**opened, 'sha256': hashlib.sha256(target.read_bytes()).hexdigest(),
        'bytes': target.stat().st_size, 'sourceLayers': source_layers,
        'method': 'Original unscaled RGBA topopen and original multiply shadow converted to black alpha.'})
    if buildings is not None:
        cage = next(row for row in buildings if row['id'] == 114)
        cage['levels'][0]['championCageComposites'] = {'closed': copy.deepcopy(cage['levels'][0]['composite']), 'open': opened}
    swf_path = source / SWF
    if not swf_path.is_file():
        swf_path = data / 'Original/Store' / SWF
    swf = swf_path.read_bytes(); trace = fomor_projectile_trace(swf)
    texture = 'source_client/shapes/2549.png'; width, height = record(texture)
    projectile = {'texture': texture, 'frameWidth': width, 'frameHeight': height,
        'textureWidth': width, 'textureHeight': height, 'pivotX': 4.5, 'pivotY': 4.5,
        'sourceScale': 1, 'columns': 1, 'rows': 1, 'frames': 1, 'fps': 0, 'loop': False,
        'source': SWF + ':FIREBALL_CLIP frame 3', 'sourceFrame': 3, 'sourceShape': 2549,
        'speedPixelsPerTick': 4, 'maximumSpeedProperty': 8, 'sourceSimulationHz': 72,
        'animationMode': 'translated_source_pose', 'glow': None}
    return {'schema': 1, 'source': 'SPRITES.as:GetSprite; ChampionBase.getNextSprite; CHAMPIONCAGE._guardians',
        'champions': champions, 'inputs': list(inputs.values()), 'derived': derived,
        'lifecycle': read_champion_lifecycle(source),
        'effects': {'fomorProjectile': projectile,
            'fomorEnrage': {'source': 'Enrage.as:Enrage', 'appliesTo': 'recipient sprite',
                'rgb': 16724735, 'alpha': 0.6, 'blurX': 8, 'blurY': 8, 'strength': 4, 'quality': 3}},
        'projectileSymbol': trace,
        'sharedSourceFiles': [{'source': SWF, 'retained': 'Original/Store/' + SWF,
            'sha256': hashlib.sha256(swf).hexdigest(), 'bytes': len(swf)}],
        'originalPixelsModified': False, 'customDepthOnRenderedComponents': True,
        'textureImport': {'compression': 'TC_Default', 'sRGB': True, 'normalMapDetection': False}}


def prepare_champions(source: Path, assets: Path, data: Path, buildings: list | None = None) -> tuple[dict, dict]:
    from prepare_assets import object_path
    rules = read_champion_rules(source)
    art = prepare_champion_art(source, assets, data, rules, buildings)
    retained = data / 'Original/Champions'; evidence = []
    for name in SOURCE_FILES:
        content = (source / name).read_bytes(); target = retained / name
        if target.resolve() != (source / name).resolve():
            target.parent.mkdir(parents=True, exist_ok=True); target.write_bytes(content)
        evidence.append({'source': name, 'retained': 'Original/Champions/' + name,
            'sha256': hashlib.sha256(content).hexdigest(), 'bytes': len(content)})
    rules['sourceFiles'] = evidence
    if buildings is not None:
        for building in buildings:
            if building['id'] in (114, 119):
                building['championRulesFile'] = 'champions-rules.json'
                building['championRole'] = 'cage' if building['id'] == 114 else 'chamber'
    for name, value in (('champions-rules.json', rules), ('champions-art.json', art)):
        (data / name).write_text(json.dumps(value, indent=2, ensure_ascii=False) + '\n', encoding='utf-8')
    manifest_path = data / 'asset-manifest.json'
    if manifest_path.exists():
        manifest = json.loads(manifest_path.read_text()); entries = {row['source']: row for row in manifest['assets']}
        for row in art['derived']:
            entries[row['texture']] = {'source': row['texture'], 'sha256': row['sha256'], 'bytes': row['bytes'],
                'objectPath': object_path(row['texture']), 'importable': True,
                'width': row['pixelWidth'], 'height': row['pixelHeight'], 'mode': 'RGBA'}
        manifest['assets'] = [entries[key] for key in sorted(entries)]
        manifest_path.write_text(json.dumps(manifest, indent=2) + '\n', encoding='utf-8')
        report_path = data / 'conversion-report.json'
        if report_path.exists():
            report = json.loads(report_path.read_text())
            report.update(assetFiles=len(entries), importableAssets=sum(bool(row.get('importable')) for row in entries.values()),
                sourceBytes=sum(row['bytes'] for row in entries.values()))
            report_path.write_text(json.dumps(report, indent=2) + '\n', encoding='utf-8')
    return rules, art


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--source', type=Path)
    parser.add_argument('--project', type=Path, default=Path(__file__).resolve().parents[1])
    args = parser.parse_args(); plugin = args.project / 'Plugins/BackyardMMO'; data = plugin / 'Content/Data'
    source = args.source or data / 'Original/Champions'
    catalog_path = data / 'catalog.json'; catalog = json.loads(catalog_path.read_text())
    rules, art = prepare_champions(source, plugin / 'SourceAssets', data, catalog['buildings'])
    catalog_path.write_text(json.dumps(catalog, indent=2, ensure_ascii=False), encoding='utf-8')
    print(f"Prepared {len(rules['champions'])} Champion definitions, 27 unchanged original atlases and one open Cage composite")
