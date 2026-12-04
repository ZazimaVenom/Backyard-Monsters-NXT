#!/usr/bin/env python3
"""Execute the production host-local event calendar across real timezone/DST boundaries."""
import hashlib
import json
import os
from pathlib import Path
import subprocess
import tempfile
from datetime import datetime, timedelta
from zoneinfo import ZoneInfo

ROOT = Path(__file__).resolve().parents[2]
HEADER = ROOT / 'Plugins/BackyardMMO/Source/BackyardMMO/Private/BYMEventCalendar.h'


def main():
    source = r'''
#include "BYMEventCalendar.h"
#include <iostream>
#include <iomanip>
#include <cstdlib>
#include <limits>
int main(int argc, char** argv) {
    if (argc != 6) return 2;
    const auto w=BYMEventCalendar::Resolve(std::strtod(argv[1],nullptr),std::atoi(argv[2])!=0,
        std::atoi(argv[3]),std::atoi(argv[4]),std::atoi(argv[5]));
    char begin[40]{},end[40]{};
    BYMEventCalendar::FormatLocal(w.Start,begin,sizeof(begin));
    BYMEventCalendar::FormatLocal(w.End,end,sizeof(end));
    std::cout<<std::fixed<<std::setprecision(3)<<w.Valid<<' '<<w.Enabled<<' '<<w.Active<<' '
      <<w.Start<<' '<<w.End<<' '<<w.NextStart<<'\n'<<begin<<'\n'<<end<<'\n';
}
'''
    count = 0
    zones = ['UTC', 'Australia/Sydney', 'America/New_York', 'Europe/London', 'Asia/Kathmandu']
    with tempfile.TemporaryDirectory(prefix='bym-event-calendar-') as directory:
        path = Path(directory)
        (path/'main.cpp').write_text(source)
        subprocess.run([os.environ.get('CXX','g++'), '-std=c++17', '-Wall', '-Wextra', '-Werror',
                        '-I'+str(HEADER.parent), str(path/'main.cpp'), '-o', str(path/'calendar')], check=True)

        def run(epoch, enabled=True, weekday=0, hour=0, days=6, zone='UTC'):
            env = dict(os.environ, TZ=zone)
            output = subprocess.check_output([str(path/'calendar'), str(epoch), str(int(enabled)),
                str(weekday), str(hour), str(days)], env=env, text=True).splitlines()
            return [float(v) for v in output[0].split()], output[1:]

        for name in zones:
            zone=ZoneInfo(name)
            for date in ['2026-01-01','2026-03-08','2026-03-29','2026-04-05','2026-10-04','2026-10-25','2026-11-01','2028-02-29','2026-12-31']:
                local=datetime.fromisoformat(date).replace(tzinfo=zone)
                for weekday,hour,days in [(0,0,6),(6,0,1),(4,14,4)]:
                    candidate=(local-timedelta(days=(local.weekday()-weekday)%7)).replace(hour=hour)
                    if candidate>local: candidate-=timedelta(days=7)
                    end=candidate+timedelta(days=days)
                    next_start=candidate+timedelta(days=7)
                    for moment in [local,candidate,end-timedelta(seconds=1),end,next_start]:
                        start=(moment-timedelta(days=(moment.weekday()-weekday)%7)).replace(hour=hour,minute=0,second=0,microsecond=0)
                        if start>moment: start-=timedelta(days=7)
                        finish=start+timedelta(days=days)
                        next_run=start+timedelta(days=7)
                        values,labels=run(moment.timestamp(),weekday=weekday,hour=hour,days=days,zone=name)
                        assert values==[1.,1.,float(start<=moment<finish),start.timestamp(),finish.timestamp(),next_run.timestamp()], (name,moment,values,start,finish)
                        assert labels==[start.strftime('%Y-%m-%d %H:%M'),finish.strftime('%Y-%m-%d %H:%M')]
                        count+=2
            values,_=run(local.timestamp(),enabled=False,zone=name)
            assert values[0:3]==[1.,0.,0.];count+=1
        for bad in [('nan',0,0,6),('inf',0,0,6),(-1,0,0,6),(4102444800,0,0,6),
                    (1796342400,-1,0,6),(1796342400,7,0,6),(1796342400,0,-1,6),
                    (1796342400,0,24,6),(1796342400,0,0,0),(1796342400,0,0,7)]:
            values,_=run(bad[0],weekday=bad[1],hour=bad[2],days=bad[3])
            assert values[0]==0 and values[2]==0;count+=1

    record={'passed':True,'assertions':count,'zones':zones,
        'scope':'Actual production C++ calendar; local civil boundaries, DST, leap dates, disabled/invalid settings. Not an Unreal build.',
        'inputs':{str(p.relative_to(ROOT)):hashlib.sha256(p.read_bytes()).hexdigest() for p in [HEADER,Path(__file__)]}}
    (Path(__file__).parent/'event-calendar-results.json').write_text(json.dumps(record,indent=2)+'\n')
    print(json.dumps(record,indent=2))

if __name__=='__main__': main()
