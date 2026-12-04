#!/usr/bin/env python3
"""Reproduce UE's global Chaos namespace against the actual test translation units.

Uses the portable Unreal service adapters only for unrelated dependencies. The
real C++ compiler performs name lookup; this is not an Unreal/MSVC build.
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
HERE = Path(__file__).resolve().parent
RUNTIME = ROOT / 'Plugins/BackyardMMO/Source/BackyardMMO'
TESTS = RUNTIME / 'Private/Tests'
ADAPTERS = HERE / 'Adapters'
FIXTURE = TESTS / 'BYMChaosTestFixture.h'
ECONOMY = TESTS / 'BYMChaosEconomyTests.cpp'
SETTINGS = RUNTIME / 'Public/BYMSettings.h'


def run(cxx: str) -> dict:
    def uses_fixture(source: Path, seen: set[Path]) -> bool:
        if source == FIXTURE:
            return True
        if source in seen:
            return False
        seen.add(source)
        for include in re.findall(r'^\s*#\s*include\s+"([^"]+)"', source.read_text(), re.MULTILINE):
            for directory in (source.parent, RUNTIME / 'Public', TESTS, ADAPTERS):
                candidate = directory / include
                if candidate.is_file():
                    if uses_fixture(candidate, seen):
                        return True
                    break
        return False
    consumers = sorted(p for p in TESTS.glob('*.cpp') if uses_fixture(p, set()))
    # Keep every original consumer and also compile newly added direct or
    # indirect users (such as the Inferno map shared fixture).
    required = {"BYMChaosEconomyTests.cpp", "BYMInfernoProgressionTests.cpp"}
    assert len(consumers) >= 6 and required <= {p.name for p in consumers}
    inputs = {Path(__file__).resolve(), SETTINGS, FIXTURE, *consumers}
    pending = list(inputs)
    while pending:
        source = pending.pop()
        for include in re.findall(r'^\s*#\s*include\s+"([^"]+)"', source.read_text(), re.MULTILINE):
            for directory in (source.parent, RUNTIME / 'Public', TESTS, ADAPTERS):
                candidate = directory / include
                if candidate.is_file():
                    if candidate not in inputs:
                        inputs.add(candidate)
                        pending.append(candidate)
                    break
    inputs.update(p for p in ADAPTERS.rglob('*.h'))
    def hashes():
        return {str(p.relative_to(ROOT)): hashlib.sha256(p.read_bytes()).hexdigest() for p in sorted(inputs)}
    before = hashes()
    fixture = FIXTURE.read_text()
    economy = ECONOMY.read_text()
    assert 'inline FObject ChaosView(' in fixture
    assert not re.search(r'\bChaos\s*\(', fixture + economy), 'Unqualified helper collision returned.'
    fields = re.findall(r'^\s*((?:FString|int32|float|bool)\s+\w+\s*=\s*[^;]+;)', SETTINGS.read_text(), re.MULTILINE)
    assert fields, 'Current project settings could not be read.'
    with tempfile.TemporaryDirectory(prefix='bym-chaos-name-contract-') as temporary:
        build = Path(temporary)
        (build / 'BYMSettings.h').write_text('#pragma once\n#include "CoreMinimal.h"\nstruct UBYMSettings {\n'
            + '\n'.join(fields) + '\n};\ntemplate<class T>T* GetMutableDefault(){static T Value;return &Value;}\n'
            + 'template<class T>const T* GetDefault(){return GetMutableDefault<T>();}\n')
        flags = [cxx, '-std=c++20', '-fsyntax-only', '-I' + str(build), '-I' + str(ADAPTERS), '-I' + str(RUNTIME / 'Public')]
        for consumer in consumers:
            probe = build / ('probe_' + consumer.name)
            probe.write_text('namespace Chaos {}\n#include "' + consumer.as_posix() + '"\n')
            result = subprocess.run([*flags, str(probe)], capture_output=True, text=True)
            if result.returncode:
                raise RuntimeError(consumer.name + ' did not compile with the engine namespace:\n' + result.stderr[-7000:])

        # Recreate the reported source failure using only the original helper
        # spelling, retaining every function/test body and the same compiler.
        negative = build / 'negative'
        negative.mkdir()
        (negative / FIXTURE.name).write_text(re.sub(r'\bChaosView\b', 'Chaos', fixture))
        (negative / ECONOMY.name).write_text(re.sub(r'\bChaosView\b', 'Chaos', economy))
        probe = negative / 'probe.cpp'
        probe.write_text('namespace Chaos {}\n#include "' + ECONOMY.name + '"\n')
        result = subprocess.run([*flags, str(probe)], capture_output=True, text=True)
        if result.returncode == 0 or not re.search(r'(?:Chaos[^\n]*ambiguous|ambiguous[^\n]*Chaos)', result.stderr):
            raise RuntimeError('Original Chaos helper did not reproduce the namespace collision:\n' + result.stderr[-5000:])
    changed = [name for name, value in before.items() if hashes().get(name) != value]
    return {
        'result': 'FAIL' if changed else 'PASS',
        'positive_translation_units': len(consumers),
        'actual_sources': [str(p.relative_to(ROOT)) for p in consumers],
        'required_original_failure_controls': 1,
        'compiler': subprocess.run([cxx, '--version'], capture_output=True, text=True, check=True).stdout.splitlines()[0],
        'scope': 'All actual shared-fixture test translation units with global namespace Chaos and portable Unreal dependency adapters; original helper spelling must fail real compiler name lookup. Not an Unreal/UHT/UBT/MSVC build.',
        'inputs_changed_during_run': changed,
        'sha256': before,
    }


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--cxx', default=os.environ.get('CXX', 'g++'))
    parser.add_argument('--record', action='store_true')
    args = parser.parse_args()
    report = run(args.cxx)
    if args.record:
        (HERE / 'compile-fix-0.3.6.1-names-results.json').write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps({k: v for k, v in report.items() if k != 'sha256'}, indent=2))
    raise SystemExit(0 if report['result'] == 'PASS' else 1)
