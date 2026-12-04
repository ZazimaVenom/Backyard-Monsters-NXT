#!/usr/bin/env python3
"""Prepare source-pixel Inferno neighbour-map art and monster death metadata.

Original files are never changed. Derivatives are exact atlas crops and the
source placeholder's clipped display-list composition; no replacement art.
"""
from __future__ import annotations
import argparse
import copy
import hashlib
import json
from pathlib import Path
import zlib
from PIL import Image
from prepare_lab_presentation import _object_path
from prepare_mission_art import _Reader, _tags

MAP_ROOT='client/scripts/com/monsters/maproom_inferno/'
SOURCE_FILES=tuple(MAP_ROOT+x for x in ('PushPin.as','PlayerBase.as','ForeignBase.as','WildMonsterBase.as','MiniMap.as','PlayerLayer.as','views/MapView.as'))+(
    'client/scripts/EFFECTS.as','client/scripts/FIREBALL.as',
    'client/scripts/SPRITES.as','client/scripts/com/monsters/display/SpriteData.as',
    'client/scripts/com/monsters/monsters/creeps/inferno/Spurtz.as',
    'client/scripts/com/monsters/monsters/creeps/inferno/Sabnox.as',
    'client/scripts/com/monsters/monsters/MonsterBase.as',
    'client/scripts/com/monsters/monsters/creeps/CreepBase.as',
    'client/scripts/com/monsters/effects/particles/Particles.as',
    'client/scripts/com/monsters/effects/particles/ParticlesObject.as')
SWF='client/scripts/_assets/assets.swf'
SYMBOLS={1601,2424,2727,2770,2776,2781,2797,2,13,2716,2718,2720,2766,1285,1284,2726,2774,2796,2562,2563}
SHAPES={1,97,236,1281,1283,2717,2719,2765,2725,2771,2773,2775,2795,2558,2559,2560,2561}

def read_source_display(path: Path):
    raw=path.read_bytes();data=raw[:8]+zlib.decompress(raw[8:]) if raw[:3]==b'CWS' else raw
    if data[:3] not in (b'CWS',b'FWS'):raise ValueError('Unsupported source SWF')
    cursor=_Reader(data,8);cursor.rect();cursor.position+=4
    result={'sprites':{},'shapes':{}}
    for tag,body in _tags(data,cursor.position):
        reader=_Reader(body)
        if tag in (2,22,32,83):
            identity=reader.u16()
            if identity in SHAPES:result['shapes'][str(identity)]={'bounds':reader.rect()}
        elif tag==39:
            identity=reader.u16();declared=reader.u16()
            if identity not in SYMBOLS:continue
            display={};frames=[]
            for code,part in _tags(body,reader.position):
                value_reader=_Reader(part)
                if code in (26,70):
                    flags=value_reader.u8();flags2=value_reader.u8() if code==70 else 0
                    depth=str(value_reader.u16());value=copy.deepcopy(display.get(depth,{}))
                    if flags2&8:value['class']=value_reader.string()
                    if flags&2:value['id']=value_reader.u16()
                    if flags&4:value['matrix']=value_reader.matrix()
                    if flags&8:value['color']=value_reader.color_transform()
                    if flags&16:value['ratio']=value_reader.u16()
                    if flags&32:value['name']=value_reader.string()
                    if flags&64:value['clipDepth']=value_reader.u16()
                    display[depth]=value
                elif code==28:display.pop(str(value_reader.u16()),None)
                elif code==1:frames.append(copy.deepcopy(display))
            if len(frames)!=declared:raise ValueError('Original display frame count mismatch')
            result['sprites'][str(identity)]={'frames':frames}
    if set(map(int,result['sprites']))!=SYMBOLS or set(map(int,result['shapes']))!=SHAPES:
        raise ValueError('Original Inferno map symbols missing')
    return result

def prepare(source:Path,assets:Path,data:Path,swf_path:Path|None=None):
    trace=read_source_display(swf_path or source/SWF);inputs={};derived=[]
    def image(relative):
        p=assets/relative;raw=p.read_bytes()
        with Image.open(p) as im:size=im.size
        descriptor={'texture':relative,'pixelWidth':size[0],'pixelHeight':size[1]}
        inputs[relative]={'sha256':hashlib.sha256(raw).hexdigest(),'bytes':len(raw),**descriptor}
        return descriptor
    def output(relative,picture,recipe):
        p=assets/relative;p.parent.mkdir(parents=True,exist_ok=True);picture.save(p)
        raw=p.read_bytes();descriptor={'texture':relative,'pixelWidth':picture.width,'pixelHeight':picture.height}
        derived.append({**descriptor,'sha256':hashlib.sha256(raw).hexdigest(),'bytes':len(raw),'recipe':recipe})
        return descriptor
    background=image('ui/inferno_maproom1.jpg')
    if (background['pixelWidth'],background['pixelHeight'])!=(1600,1200):raise ValueError('Original Inferno map dimensions changed')
    pins=image('source_client/images/2777_pushpins_pushpins.png')
    if (pins['pixelWidth'],pins['pixelHeight'])!=(105,100):raise ValueError('Original pin atlas dimensions changed')
    colors={}
    with Image.open(assets/pins['texture']) as atlas:
        for row,color in enumerate(('green','yellow','orange','red')):
            colors[color]=[]
            for col in range(5):
                box=(col*21,row*25,col*21+21,row*25+25)
                colors[color].append(output(f'derived/inferno/map/pin_{color}_{col}.png',atlas.crop(box),{'source':pins['texture'],'crop':list(box)}))
    # Sprite1285: source50x50 backing, mask and faded monster at(-9.45,0).
    background_shape=image('source_client/shapes/236.png');mask=image('source_client/shapes/1281.png');monster=image('source_client/shapes/1283.png')
    placeholder=Image.new('RGBA',(50,50),(0,0,0,0))
    with Image.open(assets/background_shape['texture']) as im:
        placeholder.alpha_composite(im.convert('RGBA').resize((50,50),Image.Resampling.BICUBIC))
    with Image.open(assets/monster['texture']) as im:
        layer=im.convert('RGBA');layer.putalpha(layer.getchannel('A').point(lambda a:round(a*138/256)))
        placeholder.alpha_composite(layer,(-9,0))
    placeholder_art=output('derived/inferno/map/portrait_placeholder.png',placeholder,{'sourceSymbol':1285,'sourceLayers':[background_shape['texture'],mask['texture'],monster['texture']],
        'sourceTransforms':trace['sprites']['1285']['frames'][0],'method':'Original vector-export pixels composed to source50x50 clip; fractional source position rounded to raster pixels. Not Flash pixel-verified.'})
    source_refs={}
    for name in SOURCE_FILES:
        raw=(source/name).read_bytes();target=data/'Original/InfernoFrontierArt'/name;target.parent.mkdir(parents=True,exist_ok=True);target.write_bytes(raw)
        source_refs[name]={'file':target.relative_to(data).as_posix(),'sha256':hashlib.sha256(raw).hexdigest(),'bytes':len(raw)}
    raw=(swf_path or source/SWF).read_bytes()
    source_refs[SWF]={'file':'Original/Store/client/scripts/_assets/assets.swf','sha256':hashlib.sha256(raw).hexdigest(),'bytes':len(raw),'retained':'Shared original SWF; relevant decoded records included below.'}
    art={'schema':1,'background':background,'minimap':image('source_client/shapes/2773.png'),
         'minimapFrame':image('source_client/shapes/2775.png'),'portraitFrame':image('source_client/shapes/2717.png'),
         'portraitPlaceholder':placeholder_art,'homePortrait':placeholder_art,'nameplate':image('source_client/shapes/2719.png'),
         'wildNameplate':image('source_client/shapes/2765.png'),'pinShadow':image('source_client/images/2778_pin_shadow_pin_shadow.png'),
         'pinColors':colors,'wildPortrait':image('monsters/tribe_moloch_50.jpg'),
         'sourceShell':image('source_client/shapes/1.png'),'nail':image('source_client/shapes/2725.png'),
         'viewport':[700,385],'mapSize':[1600,1200],'sourceHomePosition':[740,200],
         'minimapPlacement':[560,8],'minimapSourceSize':[133,100],'minimapFrameOrigin':[-3.5,-3.5],
         'marker':{'portraitOrigin':[-22,14],'portraitSize':[44,44],'frameOrigin':[-22.19,13.56],'frameSize':[44.88,44.88],
                   'nameplateOrigin':[-30.99,55.52],'nameplateSize':[66.07,17.47],'pinOrigin':[-8,0],
                   'pinShadowOffsetRange':[3,6],'sourceFrameMatrix':[.8800048828125,0,0,.8800048828125,.25,58]},
         'displayTrace':trace,'sourceFiles':source_refs,'engineRenderingVerified':False,
         'adaptations':['Player identity uses original offline placeholder instead of external profile photos.',
                        'Native popup uses existing original bone frame; source old_maproom uses plain shape1.']}
    # Original burn arithmetic chooses -80,0,80,160. The negative crop is blank.
    burns=image('source_client/images/1816_bmd_burns_bmd_burns.png');burn_variants=[]
    with Image.open(assets/burns['texture']) as sheet:
        if sheet.size!=(320,40):raise ValueError('Original burn strip dimensions changed')
        for i in range(3):burn_variants.append(output(f'derived/inferno/effects/spurtz_burn_{i}.png',sheet.crop((i*80,0,(i+1)*80,40)),{'source':burns['texture'],'crop':[i*80,0,(i+1)*80,40]}))
    # ParticlesObject_CLIP2563 -> mcDot2562; preserve its three dirt poses.
    dust_sheet=Image.new('RGBA',(24,6),(0,0,0,0));dust_inputs=[]
    for shape in (2558,2559,2560,2561):dust_inputs.append(image(f'source_client/shapes/{shape}.png')['texture'])
    for frame,dirt_shape in enumerate((2559,2560,2561)):
        cell=Image.new('RGBA',(8,6),(0,0,0,0))
        for shape in (2558,dirt_shape):
            bounds=trace['shapes'][str(shape)]['bounds']
            with Image.open(assets/f'source_client/shapes/{shape}.png') as im:
                cell.alpha_composite(im.convert('RGBA'),(round(bounds[0]+3),round(bounds[2]+3)))
        dust_sheet.alpha_composite(cell,(frame*8,0))
    dust=output('derived/inferno/effects/dig_particles.png',dust_sheet,{'sourceSymbol':2563,'childSymbol':2562,'sourceLayers':dust_inputs,'method':'Original shape pixels at authored offsets rounded to raster pixels; three child frames. Flash raster parity not verified.'})
    effects={'schema':1,'balthazarShadow':{**image('monsters/flyingshadow.png'),'size':[31,20],'centerOffset':[5.5,20],'source':'CreepBase shadowMC(-21,-16); SpriteData FUBAR(26,36)-pivot(15,10) + halfsize(15.5,10)'},'digParticles':{**dust,'frameWidth':8,'frameHeight':6,'columns':3,'rows':1,'frames':3,'fps':40,'loop':True,'pivotX':5,'pivotY':5.1,'sourceScale':1,'source':'ParticlesObject_CLIP2563 -> mcDot2562; EFFECTS.Dig/Burrow'},'spurtzBurn':{'variants':burn_variants,'sourceChoiceFrames':[-1,0,1,2],'sourceSize':[80,40],
                'source':'Spurtz.deathSplat -> EFFECTS.Burn; -80 crop intentionally blank; ground mark retained locally within bounded yard cache.'},
             'magma':{'texture':image('derived/effects/original/fireball.png')['texture'],'source':'FIREBALL constructor TYPE_MAGMA',
                'sourceGlow':{'color':16748544,'alpha':1,'blurX':12,'blurY':12,'strength':6,'quality':1},
                'note':'Same original FIREBALL_CLIP pixels as ordinary fireball; native glow parity is separately documented.'},
             'sourceFiles':source_refs,'engineRenderingVerified':False}
    art['inputs']=inputs;art['derived']=derived;art['originalPixelsModified']=False
    (data/'inferno-map-art.json').write_text(json.dumps(art,indent=2)+'\n')
    (data/'inferno-monster-art.json').write_text(json.dumps(effects,indent=2)+'\n')
    # Active CREATURES.Spawn branch selects inferno/Sabnox, not Sabnoxv2.
    catalog_path=data/'catalog.json'
    if catalog_path.exists():
        catalog=json.loads(catalog_path.read_text())
        for monster in catalog.get('monsters',[]):
            if monster.get('id')=='IC5':
                monster.setdefault('presentation',{}).setdefault('hover',{})['baseOffsetPixels']=-40
            if monster.get('id')=='IC7':
                monster['projectileKey']='magma'
                monster['projectileSource']='client/scripts/com/monsters/monsters/creeps/inferno/Sabnox.as:rangedAttack TYPE_MAGMA'
        catalog_path.write_text(json.dumps(catalog,indent=2)+'\n')
    manifest_path=data/'asset-manifest.json';manifest=json.loads(manifest_path.read_text());entries={x['source']:x for x in manifest['assets']}
    for item in derived:
        relative=item['texture']
        with Image.open(assets/relative) as im:
            entries[relative]={'source':relative,'sha256':item['sha256'],'bytes':item['bytes'],'objectPath':_object_path(relative),'importable':True,'width':im.width,'height':im.height,'mode':im.mode}
    manifest['assets']=[entries[k] for k in sorted(entries)];manifest_path.write_text(json.dumps(manifest,indent=2)+'\n')
    cp=data/'conversion-report.json'
    if cp.exists():
        conversion=json.loads(cp.read_text());conversion.update(assetFiles=len(entries),importableAssets=sum(bool(x.get('importable')) for x in entries.values()),sourceBytes=sum(x['bytes'] for x in entries.values()));cp.write_text(json.dumps(conversion,indent=2))
    return art,effects

if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__);parser.add_argument('--source',type=Path,required=True);parser.add_argument('--project',type=Path,default=Path(__file__).resolve().parents[1]);args=parser.parse_args()
    plugin=args.project/'Plugins/BackyardMMO';art,effects=prepare(args.source,plugin/'SourceAssets',plugin/'Content/Data');print(f"Prepared {len(art['derived'])} original-pixel derivatives and Inferno map/effect metadata.")
