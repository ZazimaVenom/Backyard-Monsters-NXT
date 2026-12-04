#!/usr/bin/env python3
"""Compile actual automation registrations and admission-test syntax with explicit substitutes.

This is a focused compiler regression, not an Unreal/UHT/UBT/Windows build.
"""
from __future__ import annotations
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
SOURCE = ROOT / 'Plugins/BackyardMMO/Source'
RUNTIME = SOURCE / 'BackyardMMO'
ADAPTERS = Path(__file__).resolve().parent / 'Adapters'
ADMISSION = RUNTIME / 'Private/Tests/BYMAccountAdmissionTests.cpp'
TOKEN = 'IMPLEMENT_SIMPLE_AUTOMATION_TEST'


def registrations(path: Path) -> list[str]:
    text = path.read_text(encoding='utf-8')
    results = []
    for match in re.finditer(r'\b' + TOKEN + r'\s*\(', text):
        depth, quoted, escaped = 1, False, False
        for i in range(match.end(), len(text)):
            c = text[i]
            if quoted:
                if escaped: escaped = False
                elif c == '\\': escaped = True
                elif c == '"': quoted = False
            elif c == '"': quoted = True
            elif c == '(': depth += 1
            elif c == ')':
                depth -= 1
                if depth == 0:
                    results.append(text[match.start():i+1])
                    break
        else:
            raise RuntimeError(f'Unterminated registration: {path}')
    return results


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--cxx', default=os.environ.get('CXX', 'g++'))
    parser.add_argument('--record', action='store_true')
    args = parser.parse_args()
    paths = sorted(SOURCE.rglob('*Tests.cpp'))
    entries = [(p, entry) for p in paths for entry in registrations(p)]
    if not entries: raise RuntimeError('No native registrations found')
    inputs = set(paths)
    inputs.update(p for p in ADAPTERS.rglob('*') if p.is_file() and '__pycache__' not in p.parts)
    inputs.update(RUNTIME / 'Public' / name for name in ['BYMSimulation.h', 'BYMSettings.h', 'BYMMapRoomRules.h'])
    inputs.add(Path(__file__).resolve())
    digests = lambda: {str(p.relative_to(ROOT)): hashlib.sha256(p.read_bytes()).hexdigest() for p in sorted(inputs)}
    initial = digests()
    admission_entries = [entry for path, entry in entries if path == ADMISSION]
    if len(admission_entries) != 4: raise RuntimeError('Expected all four admission tests')
    results = []
    with tempfile.TemporaryDirectory(prefix='bym-automation-flags-') as tmp:
        build = Path(tmp)
        settings = (RUNTIME/'Public/BYMSettings.h').read_text(encoding='utf-8')
        fields = re.findall(r'^\s*((?:FString|int32|float|bool)\s+\w+\s*=\s*[^;]+;)', settings, re.MULTILINE)
        if not fields: raise RuntimeError('Current settings defaults not found')
        (build/'BYMSettings.h').write_text('#pragma once\n#include "CoreMinimal.h"\nstruct UBYMSettings {\n' + '\n'.join(fields) + '\n};\n'
            'template<class T>T* GetMutableDefault(){static T Value;return &Value;}\n'
            'template<class T>const T* GetDefault(){return GetMutableDefault<T>();}\n', encoding='utf-8')
        command = [args.cxx, '-std=c++20', '-fsyntax-only', '-I'+str(build), '-I'+str(ADAPTERS), '-I'+str(RUNTIME/'Public'), '-I'+str(RUNTIME/'Private')]
        def check(path: Path, label: str, expected_success: bool) -> None:
            run = subprocess.run(command+[str(path)], text=True, capture_output=True)
            ok = run.returncode == 0
            if ok != expected_success or (not expected_success and 'ApplicationContextMask' not in run.stderr):
                raise RuntimeError(label + '\n' + run.stdout + run.stderr)
            results.append({'name':label, 'expected_compiler_success':expected_success, 'exit_code':run.returncode})
        combined = build/'registrations.cpp'
        combined.write_text('#include "Misc/AutomationTest.h"\n' + '\n'.join(f'namespace Registration_{i} {{\n{entry}\n}}' for i, (_,entry) in enumerate(entries)) + '\n', encoding='utf-8')
        check(combined, 'All actual runtime/editor registrations evaluate their flags', True)
        for i,entry in enumerate(admission_entries):
            if 'EAutomationTestFlags::EditorContext' not in entry: raise RuntimeError('Corrected editor context not found')
            broken = entry.replace('EAutomationTestFlags::EditorContext', 'EAutomationTestFlags::ApplicationContextMask', 1)
            path = build/f'original_bad_flag_{i}.cpp'
            path.write_text('#include "Misc/AutomationTest.h"\n'+broken+'\n', encoding='utf-8')
            check(path, f'Original invalid flag at admission registration {i+1} is rejected', False)
        check(ADMISSION, 'Complete real admission test translation unit syntax', True)
    final = digests()
    changed = [k for k,v in initial.items() if final.get(k) != v]
    if changed: raise RuntimeError('Inputs changed during check: '+', '.join(changed))
    report = {'result':'PASS','automation_registrations_compiled':len(entries),'admission_registrations_retained':len(admission_entries),
        'positive_compile_checks':2,'required_original_code_rejections':4,'checks':results,'inputs_changed_during_run':changed,'sha256':initial,
        'scope':'Actual native automation registration expressions and complete admission-test translation-unit syntax compiled with explicit Unreal API substitutes. No gameplay rerun, Unreal/UHT/UBT, Windows linking, cooking or native runtime execution.'}
    if args.record: Path(__file__).with_name('automation-registration-flags-results.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8')
    print(json.dumps({k:v for k,v in report.items() if k!='sha256'},indent=2))
    return 0

if __name__ == '__main__':
    raise SystemExit(main())
