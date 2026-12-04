#!/usr/bin/env python3
"""Prepare original Railgun rules, source evidence and independent turret layers.

Original media is never rewritten. Only two static, original-derived bases are
created, preventing a second frame-zero gun underneath the directional turret.
"""
from __future__ import annotations
import argparse
import hashlib
import json
from pathlib import Path
import re
import wave
import zlib
from PIL import Image, ImageOps

BUILDING_TYPE = 118
YARD_FILE = 'client/scripts/YARD_PROPS.as'
ENGLISH_FILE = 'server/public/gamestage/assets/english.json'
RAIL_FILE = 'client/scripts/BUILDING118.as'
TOWER_FILE = 'client/scripts/BTOWER.as'
SWF_FILE = 'client/scripts/_assets/assets.swf'
SOURCE_FILES = (RAIL_FILE, 'client/scripts/RAILGUNPROJECTILE_CLIP.as', 'asconfig.json')
SHARED_SOURCES = {
    YARD_FILE: 'Original/MapRoom3/' + YARD_FILE,
    ENGLISH_FILE: 'Original/Missions/' + ENGLISH_FILE,
    TOWER_FILE: 'Original/MapRoom3/' + TOWER_FILE,
    SWF_FILE: 'Original/Store/' + SWF_FILE,
    'client/scripts/BFOUNDATION.as': 'Original/MapRoom3/client/scripts/BFOUNDATION.as',
    'client/scripts/Targeting.as': 'Original/MapRoom3/client/scripts/Targeting.as',
    'client/scripts/GLOBAL.as': 'Original/Combat/GLOBAL.as',
    'client/scripts/GRID.as': 'Original/MapRoom3/client/scripts/GRID.as',
    'client/scripts/com/monsters/pathing/PATHING.as': 'Original/MapRoom3/client/scripts/com/monsters/pathing/PATHING.as',
    'client/scripts/com/monsters/monsters/MonsterBase.as': 'Original/Combat/com/monsters/monsters/MonsterBase.as',
    'client/scripts/com/monsters/baseBuffs/buffs/TowerDamageBuff.as': 'Original/MapRoom3/client/scripts/com/monsters/baseBuffs/buffs/TowerDamageBuff.as',
}


def source_path(source: Path, relative: str, shared_data: Path | None = None) -> Path:
    path = source / relative
    if not path.is_file() and shared_data is not None and relative in SHARED_SOURCES:
        path = shared_data / SHARED_SOURCES[relative]
    return path


def source_projectile(raw: bytes) -> dict:
    """Read only the source SWF symbol->sprite->shape identity; execute no Flash."""
    if len(raw) < 12 or raw[:3] not in (b'FWS', b'CWS'):
        raise ValueError('Unsupported original Railgun SWF')
    body = zlib.decompress(raw[8:]) if raw[:3] == b'CWS' else raw[8:]
    if len(body) + 8 != int.from_bytes(raw[4:8], 'little'):
        raise ValueError('Truncated original Railgun SWF')
    def tags(data: bytes, start: int):
        while start + 2 <= len(data):
            header = int.from_bytes(data[start:start+2], 'little'); start += 2
            kind, size = header >> 6, header & 63
            if size == 63:
                if start + 4 > len(data): raise ValueError('Truncated SWF length')
                size = int.from_bytes(data[start:start+4], 'little'); start += 4
            if start + size > len(data): raise ValueError('Truncated SWF tag')
            payload = data[start:start+size]; start += size
            yield kind, payload
            if kind == 0: return
        raise ValueError('Missing SWF end tag')
    start = (5 + 4 * (body[0] >> 3) + 7) // 8 + 4
    definitions, symbols = {}, {}
    for kind, payload in tags(body, start):
        if kind in (2, 22, 32, 83, 39) and len(payload) >= 2:
            definitions[int.from_bytes(payload[:2], 'little')] = (kind, payload)
        if kind in (56, 76):
            pos = 2
            for _ in range(int.from_bytes(payload[:2], 'little')):
                identity = int.from_bytes(payload[pos:pos+2], 'little'); pos += 2
                end = payload.find(b'\0', pos)
                if end < 0: raise ValueError('Malformed original SWF symbol')
                symbols[payload[pos:end].decode('utf-8')] = identity; pos = end + 1
    identity = symbols.get('RAILGUNPROJECTILE_CLIP')
    if identity is None or identity not in definitions: raise ValueError('Missing original Railgun projectile symbol')
    kind, sprite = definitions[identity]
    if kind != 39 or int.from_bytes(sprite[2:4], 'little') != 1: raise ValueError('Original Railgun projectile changed timeline')
    placements = [p for k, p in tags(sprite, 4) if k == 26]
    if len(placements) != 1 or len(placements[0]) != 7 or placements[0][0] != 6 or placements[0][5:] != b'\x02\x00':
        raise ValueError('Original Railgun projectile changed identity placement')
    shape = int.from_bytes(placements[0][3:5], 'little')
    kind, payload = definitions.get(shape, (None, b''))
    if kind != 2: raise ValueError('Original Railgun projectile is no longer the retained vector shape')
    bits = ''.join(f'{value:08b}' for value in payload[2:]); count = int(bits[:5], 2)
    bounds = []
    for index in range(4):
        value = int(bits[5 + index * count:5 + (index + 1) * count], 2)
        bounds.append((value - (1 << count) if value & (1 << (count - 1)) else value) / 20)
    if bounds != [-4.5, 4.5, -4.5, 4.5]: raise ValueError('Original Railgun projectile bounds changed')
    return {'class': 'RAILGUNPROJECTILE_CLIP', 'spriteId': identity, 'shapeId': shape,
            'frames': 1, 'identityPlacement': True, 'shapeBoundsPixels': bounds,
            'shapeTagSha256': hashlib.sha256(payload).hexdigest()}


def read_railgun_rules(source: Path, shared_data: Path | None = None) -> dict:
    def text(relative): return source_path(source, relative, shared_data).read_text(encoding='utf-8-sig')
    def require(relative, fragment, meaning):
        if fragment not in text(relative): raise ValueError('Original Railgun source changed: ' + meaning)
    from prepare_assets import LiteralParser
    raw = text(YARD_FILE); marker = re.search(r'_[A-Za-z_]+\s*:\s*Array\s*=\s*', raw)
    if not marker: raise ValueError('Original building literal missing')
    row = next(b for b in LiteralParser(raw[marker.end():]).value() if b['id'] == BUILDING_TYPE)
    english = json.loads(text(ENGLISH_FILE)); english = english.get('core', english)
    checks = (
        (RAIL_FILE, 'class BUILDING118 extends BTOWER', 'tower inheritance'),
        (RAIL_FILE, '_top = 15;', 'ISO muzzle offset'),
        (RAIL_FILE, '_footprint = [new Rectangle(0, 0, 70, 70)]', 'source footprint'),
        (RAIL_FILE, '_gridCost = [[new Rectangle(0, 0, 70, 70), 10], [new Rectangle(10, 10, 50, 50), 200]]', 'source movement obstacle'),
        (RAIL_FILE, 'attackFlags = Targeting.getOldStyleTargets(-1);', 'beam ground/invisible flags'),
        (RAIL_FILE, 'Math.atan2(_loc5_, _loc4_) * 57.2957795 + 30', 'source directional angle'),
        (RAIL_FILE, '_loc6_ /= 12;', 'source directional quantization'),
        (RAIL_FILE, 'new Point(35, 35)', 'Cartesian aim origin'),
        (RAIL_FILE, 'SOUNDS.Play("railgun1", !isJard ? 0.8 : 0.4);', 'source sound/gain'),
        (RAIL_FILE, '0.5 + 0.5 / maxHealth * health', 'source damage health scaling'),
        (RAIL_FILE, 'Math.cos(Math.atan2(_loc5_, _loc6_)) * 32', 'ISO segment length'),
        (RAIL_FILE, 'while (_loc7_ < 50)', 'source fifty segments'),
        (RAIL_FILE, 'Targeting.getCreepsInRange(1600, _loc4_, attackFlags)', 'separate Cartesian candidate radius'),
        (RAIL_FILE, 'this._segment.x * 50, this._segment.y * 50', 'finite 1600 ISO pixel line'),
        (RAIL_FILE, 'param4:Number = 20', 'ISO collision radius'),
        (RAIL_FILE, 'if ((_loc8_ = _loc6_ * _loc6_ - 4 * _loc5_ * _loc7_) <= 0)', 'tangent is not a hit'),
        (RAIL_FILE, 'if ((_loc10_ < 0 || _loc10_ > 1) && (_loc11_ < 0 || _loc11_ > 1))', 'finite line roots'),
        (RAIL_FILE, '_loc13_.modifyHealth(-(damage * _loc3_ * _loc2_ * _loc13_._damageMult));', 'fractional per-victim damage'),
        (RAIL_FILE, 'this._trail[_loc7_].graphics.lineStyle(1, 16777215, 1);', 'white one-pixel trail'),
        (RAIL_FILE, 'new GlowFilter(35003, 1, 5 + Math.random() * 2, 5 + Math.random() * 2, 4, 1, false, false)', 'source blue trail glow'),
        (RAIL_FILE, 'if (this._fireCount > 10)', 'source full-opacity duration'),
        (RAIL_FILE, 'if (this._fireCount > 15)', 'source disappearance tick'),
        (RAIL_FILE, '1 - (this._fireCount - 10) * 0.2', 'source fade step'),
        (TOWER_FILE, '"118": 0', 'primary target only visible ground'),
        (TOWER_FILE, 'this._priority = 1;', 'closest primary target'),
        (TOWER_FILE, 'protected var _maxTargets:int = 1;', 'one primary acquisition target'),
        (TOWER_FILE, 'this.creeps.sortOn(["dist"], Array.NUMERIC);', 'ascending acquisition distance'),
        (TOWER_FILE, 'this._fireTick = super._rate;', 'initial firing countdown'),
        (TOWER_FILE, 'this._fireTick += _rate * 2;', 'steady source shot interval'),
        (TOWER_FILE, 'this._fireTick = 30;', 'source acquisition delay'),
        (TOWER_FILE, 'if (CREEPS._creepCount > 150)', 'crowded acquisition threshold'),
        (TOWER_FILE, 'this._fireTick += CREEPS._creepCount / 15;', 'crowded acquisition delay'),
        (TOWER_FILE, '(_loc4_ = this._targetCreeps[_loc3_].creep).health > 0 && _loc4_.isTargetable && !_loc4_.invisible', 'primary admission at firing'),
        (TOWER_FILE, '_position.add(new Point(0, _footprint[0].height / 2))', 'acquisition ISO origin'),
        (TOWER_FILE, '_loc2_.add(new Point(_footprint[0].width * 0.5, _footprint[0].height * 0.5));', 'source ignored Point.add result in retention'),
        ('client/scripts/BFOUNDATION.as', 'return health < maxHealth * 0.5;', 'strict half-health damaged art'),
        ('client/scripts/BFOUNDATION.as', '_mc.addEventListener(Event.ENTER_FRAME, this.TickFast);', 'presentation uses display frames'),
        ('client/scripts/GLOBAL.as', 'SIM_STEPS_PER_MS:Number = 0.072', '72Hz combat clock'),
        ('client/scripts/Targeting.as', 'int(GLOBAL.QuickDistanceSquared(param2, _loc16_))) < _loc9_', 'strict integer candidate radius'),
        ('client/scripts/Targeting.as', '_loc14_.health > 0 && _loc14_.isTargetable', 'alive and targetable beam admission'),
        ('client/scripts/com/monsters/baseBuffs/buffs/TowerDamageBuff.as', 'InstanceManager.getInstancesByClass(BTOWER)', 'Stronghold damage inheritance'),
    )
    for entry in checks: require(*entry)
    display_hz = json.loads(text('asconfig.json'))['compilerOptions']['default-frame-rate']
    if display_hz != 40: raise ValueError('Original display frame rate changed')
    if row['type'] != 'tower' or len(row['costs']) != 8 or len(row['stats']) != 8 or row['size'] != 64:
        raise ValueError('Original Railgun identity or level count changed')
    if row['quantity'] != [0,0,0,0,0,2,3,3,3,3,3]: raise ValueError('Original Railgun quantity changed')
    levels = []
    for index, (cost, stat) in enumerate(zip(row['costs'], row['stats'])):
        if stat['rate'] != 160 or cost['r4'] != 0: raise ValueError('Original Railgun rate or Goo cost changed')
        levels.append({'level': index + 1,
            'cost': {name: cost[f'r{i}'] for i, name in enumerate(('twigs','pebbles','putty','goo'), 1)},
            'buildSeconds': cost['time'], 'requirements': cost['re'], 'hp': row['hp'][index],
            'repairSeconds': row['repairTime'][index], 'rangePixels': stat['range'], 'damage': stat['damage'],
            'rateTicks': stat['rate'], 'initialCooldownTicks': stat['rate'], 'shotCooldownTicks': stat['rate'] * 2,
            'attackIntervalSeconds': stat['rate'] * 2 / 72})
    return {'schema': 1, 'buildingType': BUILDING_TYPE, 'name': english[row['name']],
            'description': english[row['description']], 'sourceSimulationHz': 72, 'sourceDisplayHz': display_hz,
            'sourcePixelsPerNativeCell': 20, 'placementPixels': 70, 'placementCells': 4, 'sourceNominalSize': row['size'],
            'quantityByTownHall': row['quantity'], 'levels': levels,
            'combatRules': {'acquisitionTargetMode': 0, 'beamTargetMode': -1,
                'acquisitionISOOffset': [0,35], 'retainedTargetCartesianOffset': [0,0],
                'aimCartesianOffset': [35,35], 'muzzleISOOffset': [0,15],
                'reacquireTicks': 30, 'crowdedThreshold': 150, 'crowdedDivisor': 15,
                'initialCooldownTicks': 160, 'shotCooldownTicks': 320,
                'beamLengthISOPixels': 1600, 'beamSegmentISOPixels': 32, 'beamSegments': 50,
                'candidateRadiusCartesianPixels': 1600, 'hitRadiusISOPixels': 20, 'tangentHits': False,
                'damageHealthBase': .5, 'damageHealthScale': .5,
                'damageFormula': 'damage * (.5 + .5 * health / maxHealth) * damageModifiers * victimDamageMultiplier',
                'primaryTargetMustBeVisible': True, 'beamGroundInvisibleEligible': True,
                'flyingVictims': False, 'defendersExcluded': True, 'beamBlockedByBuildings': False,
                'damageUsesIntegerTruncation': False, 'receivesStrongholdTowerDamageBonus': True,
                'sourceRetentionQuirk': 'BTOWER targetInRange calls Point.add without assigning its returned point; retention measures the original anchor.',
                'sourceFiniteCircleQuirk': 'Discriminant<=0 is excluded. A hit needs at least one circle intersection root on the finite segment; a segment wholly inside a giant circle would not qualify.',
                'scope': 'Original overworld Railgun. Fortification, Tower Overdrive, Jar and Vacuum require separate unported systems; their source branches are evidence, not newly supported gameplay.'}}


def _object_path(relative: str) -> str:
    from prepare_lab_presentation import _object_path as object_path
    return object_path(relative)


def prepare_railgun(source: Path, assets: Path, data: Path, buildings: list[dict] | None = None,
                    shared_data: Path | None = None) -> tuple[dict, dict]:
    rules = read_railgun_rules(source, shared_data)
    def raw(relative): return source_path(source, relative, shared_data).read_bytes()
    from prepare_assets import LiteralParser
    yard = raw(YARD_FILE).decode('utf-8-sig'); marker = re.search(r'_[A-Za-z_]+\s*:\s*Array\s*=\s*', yard)
    original = next(x for x in LiteralParser(yard[marker.end():]).value() if x['id'] == BUILDING_TYPE)
    specs = original['imageData']['1']; media = {}
    def image(relative: str):
        path = assets / relative; content = path.read_bytes()
        authored = 'client/' + relative.removeprefix('source_client/') if relative.startswith('source_client/') else 'server/public/assets/' + relative
        source_media = source / authored
        if source_media.is_file() and content != source_media.read_bytes(): raise ValueError('Railgun original media mismatch: ' + relative)
        with Image.open(path) as picture: width, height = picture.size
        media[relative] = {'source': authored, 'sha256': hashlib.sha256(content).hexdigest(), 'bytes': len(content), 'width': width, 'height': height}
        return {'texture': relative, 'pixelWidth': width, 'pixelHeight': height}
    layered, derived = {}, []
    for state, suffix in (('normal',''), ('damaged','damaged')):
        parts, source_layers = [], []
        for kind in ('shadow','top'):
            spec = specs[kind + suffix]; relative = original['imageData']['baseurl'] + spec[0]; image(relative)
            with Image.open(assets / relative) as picture: part = picture.convert('RGBA')
            if kind == 'shadow':
                alpha = ImageOps.invert(part.convert('L')); part = Image.new('RGBA', part.size, (0,0,0,0)); part.putalpha(alpha)
            x, y = spec[1]; parts.append((part,x,y)); source_layers.append({'texture': relative, 'offset': [x,y], 'sha256': media[relative]['sha256']})
        left, top = min(x for _,x,_ in parts), min(y for _,_,y in parts)
        right, bottom = max(x+p.width for p,x,_ in parts), max(y+p.height for p,_,y in parts)
        base = Image.new('RGBA', (right-left,bottom-top), (0,0,0,0))
        for part,x,y in parts: base.alpha_composite(part,(x-left,y-top))
        relative = 'derived/buildings/railgun/118_base' + ('_damaged' if suffix else '') + '.png'
        target = assets / relative; target.parent.mkdir(parents=True,exist_ok=True); base.save(target)
        base_descriptor = {'texture': relative, 'pixelWidth': base.width, 'pixelHeight': base.height, 'pivotX': -left, 'pivotY': -top}
        derived.append({'texture': relative, 'sha256': hashlib.sha256(target.read_bytes()).hexdigest(), 'bytes': target.stat().st_size,
                        'sourceLayers': source_layers, 'pixelMethod': 'Unscaled original RGBA layers with grayscale multiply shadow encoded as alpha; excludes directional turret.'})
        spec = specs['anim' + suffix]; relative = original['imageData']['baseurl'] + spec[0]; dims = image(relative)
        x,y,width,height = spec[1]; frames = spec[2]
        if (dims['pixelWidth'],dims['pixelHeight'],frames) != (width * 32,height,32): raise ValueError('Original Railgun atlas dimensions changed')
        turret = {'texture': relative, 'textureWidth': dims['pixelWidth'], 'textureHeight': dims['pixelHeight'],
                  'frameWidth': width, 'frameHeight': height, 'pixelWidth': width, 'pixelHeight': height,
                  'columns': frames, 'rows': 1, 'frames': frames, 'directions': 1,
                  'pivotX': -x, 'pivotY': -y, 'mode': 'directional', 'fps': 0, 'loop': False,
                  'sourceAimFrameCount': 31, 'sourceAimFrames': list(range(31)),
                  'sourceAngleDegrees': 30, 'sourceAngleDivisor': 12,
                  'source': 'client/scripts/BUILDING118.as:TickAttack/AnimFrame; YARD_PROPS.as:118.imageData'}
        layered[state] = {'base': base_descriptor, 'turret': turret}
    symbol = source_projectile(raw(SWF_FILE)); orb = image(f"source_client/shapes/{symbol['shapeId']}.png")
    if (orb['pixelWidth'],orb['pixelHeight']) != (10,10): raise ValueError('Original Railgun orb raster size changed')
    orb.update(textureWidth=10,textureHeight=10,frameWidth=10,frameHeight=10,columns=1,rows=1,frames=1,directions=1,pivotX=4.5,pivotY=4.5,mode='static',fps=0,loop=False)
    trail = 'derived/effects/source_line.png'; trail_path = assets/trail
    with Image.open(trail_path) as picture:
        if picture.size != (1,1): raise ValueError('Existing source line is no longer1pixel')
    trail_descriptor = {'texture':trail,'textureWidth':1,'textureHeight':1,'frameWidth':1,'frameHeight':1,'pixelWidth':1,'pixelHeight':1,'columns':1,'rows':1,'frames':1,'directions':1,'pivotX':.5,'pivotY':.5,'mode':'static','fps':0,'loop':False}
    original_audio='sounds/attacksounds/sound_railgun1.mp3'; playback='sounds/attacksounds/sound_railgun1.wav'
    audio=(assets/original_audio).read_bytes(); wav=(assets/playback).read_bytes()
    if (source/'server/public/assets'/original_audio).is_file() and audio!=(source/'server/public/assets'/original_audio).read_bytes(): raise ValueError('Original Railgun sound changed')
    with wave.open(str(assets/playback),'rb') as stream:
        audio_info={'channels':stream.getnchannels(),'sampleRate':stream.getframerate(),'sampleWidth':stream.getsampwidth(),'frames':stream.getnframes()}
    sound={'sourceId':'railgun1','original':original_audio,'playback':playback,'sha256Original':hashlib.sha256(audio).hexdigest(),'sha256Playback':hashlib.sha256(wav).hexdigest(),**audio_info}
    presentation={'sound':'railgun1','soundVolume':.8,'railgunOrb':orb,'railgunTrail':trail_descriptor,
                  'sourceDisplayHz':40,'beamSegments':50,'segmentISOPixels':32,
                  'fadeStartFrame':10,'fadeEndFrame':15,'removeFrame':16,'fadePerFrame':.2,
                  'trailWidthPixels':1,'trailColor':16777215,'glowColor':35003,'glowAlpha':1,
                  'glowBlurMin':5,'glowBlurRandom':2,'glowStrength':4,'glowQuality':1,
                  'damageArtThreshold':.5,'damageArtComparison':'strictly_less'}
    menu=image('buildingbuttons/118.jpg'); silhouette=image('buildingbuttons/118.silhouette.jpg')
    destroyed={kind:image(original['imageData']['baseurl']+specs[kind][0]) for kind in ('topdestroyed','shadowdestroyed')}
    refs={}
    for relative in SOURCE_FILES:
        content=raw(relative); retained='Original/Railgun/'+relative; destination=data/retained;destination.parent.mkdir(parents=True,exist_ok=True);destination.write_bytes(content)
        refs[relative]={'file':retained,'sha256':hashlib.sha256(content).hexdigest(),'bytes':len(content)}
    for relative,retained in SHARED_SOURCES.items():
        content=raw(relative); reference=(shared_data or data)/retained
        if reference.read_bytes()!=content: raise ValueError('Shared Railgun reference mismatch: '+relative)
        refs[relative]={'file':retained,'sha256':hashlib.sha256(content).hexdigest(),'bytes':len(content),'shared':True}
    art={'schema':1,'buildingType':BUILDING_TYPE,'railgunLayers':layered,'combatPresentation':presentation,
         'projectileSymbol':symbol,'menu':menu,'silhouette':silhouette,'destroyed':destroyed,'sound':sound,
         'inputs':media,'sourceFiles':refs,'derived':derived,
         'sharedDerived':{'texture':trail,'sha256':hashlib.sha256(trail_path.read_bytes()).hexdigest()},
         'originalPixelsModified':False,'engineRenderingVerified':False,
         'missingOptionalOriginalFiles':['buildingthumbs/118.png','buildings/railguntower/top.3.destroyed.fire.png'],
         'policy':'Original source images and sounds remain byte-identical. Two independent static bases preserve original scale/offsets and exclude the separately rendered turret; no original assets are repainted.'}
    if buildings is not None:
        building=next(b for b in buildings if b['id']==BUILDING_TYPE)
        if len(building['levels'])!=len(rules['levels']): raise ValueError('Railgun catalog level mismatch')
        for native,level in zip(building['levels'],rules['levels']):
            if any(native[name]!=level['cost'][name] for name in level['cost']) or native['hp']!=level['hp'] or native['damage']!=level['damage'] or native['range']!=level['rangePixels']:
                raise ValueError('Railgun catalog cost/stats do not match original')
            native['railgunLayers']=layered
        building['combatPresentation']=presentation
    manifest_path=data/'asset-manifest.json'; manifest=json.loads(manifest_path.read_text()) if manifest_path.exists() else {'schema':1,'root':'SourceAssets','assets':[]}
    records={entry['source']:entry for entry in manifest['assets']}
    for entry in derived:
        relative=entry['texture'];path=assets/relative
        with Image.open(path) as picture:
            records[relative]={'source':relative,'sha256':entry['sha256'],'bytes':entry['bytes'],'objectPath':_object_path(relative),'importable':True,'width':picture.width,'height':picture.height,'mode':picture.mode}
    manifest['assets']=[records[key] for key in sorted(records)]
    data.mkdir(parents=True,exist_ok=True)
    manifest_path.write_text(json.dumps(manifest,indent=2)+'\n',encoding='utf-8')
    report_path = data / 'conversion-report.json'
    if report_path.exists():
        report = json.loads(report_path.read_text())
        report.update(assetFiles=len(manifest['assets']), importableAssets=sum(bool(x.get('importable')) for x in manifest['assets']), sourceBytes=sum(x['bytes'] for x in manifest['assets']))
        report_path.write_text(json.dumps(report,indent=2),encoding='utf-8')
    for name,value in [('railgun-rules.json',rules),('railgun-art.json',art)]:
        (data/name).write_text(json.dumps(value,ensure_ascii=False,indent=2)+'\n',encoding='utf-8')
    return rules,art


if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__);parser.add_argument('--source',type=Path,required=True);parser.add_argument('--project',type=Path,default=Path(__file__).resolve().parents[1]);args=parser.parse_args()
    plugin=args.project/'Plugins/BackyardMMO';data=plugin/'Content/Data';catalog_path=data/'catalog.json';catalog=json.loads(catalog_path.read_text())
    rules,art=prepare_railgun(args.source,plugin/'SourceAssets',data,catalog['buildings'])
    catalog_path.write_text(json.dumps(catalog,ensure_ascii=False,indent=2),encoding='utf-8')
    print(f"Prepared {len(rules['levels'])} original Railgun levels, {len(art['inputs'])} unchanged original images and {len(art['derived'])} independent bases")
