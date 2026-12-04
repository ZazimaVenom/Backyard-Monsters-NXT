#!/usr/bin/env python3
"""Retain and extract the supplied post-Descent Inferno neighbour-map rules."""
from pathlib import Path
import argparse, hashlib, json, re, shutil
REFERENCES = (
 'server/src/services/maproom/inferno/createInfernoTribes.ts',
 'server/src/services/maproom/inferno/scaledInfernoTribes.ts',
 'server/src/enums/Tribes.ts', 'server/src/config/NeighbourConfig.ts',
 'server/src/controllers/base/load/modes/infernoModeAttack.ts',
 'server/src/controllers/base/load/modes/infernoModeView.ts',
 'server/src/controllers/base/load/modes/infernoModeBuild.ts',
 'server/src/services/maproom/attackPermission.ts',
 'server/src/services/maproom/neighbours/refreshNeighbours.ts',
 'server/src/services/maproom/neighbours/findNeighbours.ts',
 'server/src/services/maproom/attackHistory.ts',
 'server/src/controllers/maproom/getNeighbours.ts',
 'server/src/services/maproom/neighbours/neighbours.ts',
 'client/scripts/com/monsters/maproom_inferno/PlayerLayer.as',
 'client/scripts/com/monsters/maproom_inferno/PlayerHandler.as',
 'client/scripts/com/monsters/maproom_inferno/Obstruction.as',
 'client/scripts/com/monsters/maproom_inferno/views/MapView.as',
 'client/scripts/com/monsters/maproom_inferno/views/ListView.as',
 'client/scripts/ATTACK.as', 'client/scripts/BSTORAGE.as',
 'client/scripts/BRESOURCE.as', 'client/scripts/BFOUNDATION.as',
)
def extract(source):
 def read(p): return (source/p).read_text(encoding='utf-8-sig')
 config=read(REFERENCES[2]).split('export const INFERNO_TRIBES',1)[1]
 bands=[{'firstTemplate':int(a),'maximumLevel':int(b)} for a,b in re.findall(r'minTribeId:\s*(\d+),\s*maxLevel:\s*(\d+)',config)]
 tribes=read(REFERENCES[0]); pattern=[int(x) for x in re.search(r'levelPattern = \[([^\]]+)\]',tribes)[1].split(',')]
 neighbours={k:int(v) for k,v in re.findall(r'export const (\w+) = (\d+);',read(REFERENCES[3]))}
 slots=[[int(v) for v in pair] for pair in re.findall(r'new Rectangle\((\d+), (\d+), 160, 160\)',read('client/scripts/com/monsters/maproom_inferno/Obstruction.as'))]
 if len(bands)!=3 or len(pattern)!=7 or len(slots)!=10: raise ValueError('Original Inferno map constants changed')
 return {'schema':1,'bands':bands,'levelPattern':pattern,'respawnSeconds':3600,'respawnStrictlyAfter':True,
  'wildSlots':slots,'mapWidth':1600,'mapHeight':1200,'playerPosition':[740,200],
  'neighbourRules':neighbours,'capturable':False,'templatesFrom':'inferno-rules.json:postDescentTemplates',
  'provenance':[{'path':p,'sha256':hashlib.sha256((source/p).read_bytes()).hexdigest()} for p in REFERENCES],
  'adaptations':['Native host validates every raid, personal camp generation and resource transfer.',
   'The existing NXT one-hour configurable protection replaces the supplied server damage-dependent 36-hour policy.',
   'Existing NXT host-and-play online invasion policy is retained; concurrent engagement is blocked.',
   'Per-account RP is shared; wild camps never award PvP RP. Inferno protection and resources remain per yard.',
   'Sparse personal camp damage is retained across level-band changes to prevent regeneration by changing level.',
   'Only one idle personal camp is materialized per owner; map entries do not replicate full yards.',
   'Existing unlocked accounts register once with a fresh 30-day activity window; only actual interaction, online presence or active bot participation renews it.',
   'Actual credited Inferno loot earns experience once at battle settlement; storage overflow never grants phantom loot experience.']}
def prepare(source,plugin):
 data=extract(source); dest=plugin/'Content/Data'; (dest/'inferno-map-rules.json').write_text(json.dumps(data,indent=2)+'\n')
 for path in REFERENCES:
  target=dest/'Original/InfernoMap'/path; target.parent.mkdir(parents=True,exist_ok=True); shutil.copy2(source/path,target)
 return data
if __name__=='__main__':
 p=argparse.ArgumentParser(); p.add_argument('--source',type=Path,required=True); p.add_argument('--plugin',type=Path,default=Path(__file__).resolve().parents[1]/'Plugins/BackyardMMO')
 args=p.parse_args(); d=prepare(args.source,args.plugin); print('Prepared three original seven-camp bands and Inferno neighbour-map provenance.')
