#!/usr/bin/env python3
"""Check direct InputCore ownership for native module input-key references.

This is a static source/build-rule contract, not UnrealBuildTool evaluation or
an Unreal/Windows linker test. It reads literal Add/AddRange dependency lists;
include-path and dynamically loaded modules do not satisfy link dependencies.
"""
from __future__ import annotations

import argparse
from dataclasses import dataclass
from datetime import datetime, timezone
import hashlib
import json
from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[2]
OUTPUT = Path(__file__).with_name('module-dependency-results.json')
DEPENDENCY_LISTS = {'PublicDependencyModuleNames', 'PrivateDependencyModuleNames'}
TOKEN = re.compile(
    r'(?P<comment>//[^\n]*|/\*.*?\*/)'
    r'|(?P<raw>(?:u8|u|U|L)?R"(?P<delimiter>[^\s()\\]{0,16})\(.*?\)(?P=delimiter)")'
    r'|(?P<verbatim>@"(?:[^"]|"")*")'
    r'|(?P<string>"(?:\\.|[^"\\])*")'
    r"|(?P<char>'(?:\\.|[^'\\])*')"
    r'|(?P<identifier>[A-Za-z_]\w*)|(?P<punctuation>[^\s])', re.S)


@dataclass(frozen=True)
class Token:
    kind: str
    value: str
    start: int


def tokenize(source: str) -> list[Token]:
    result = []
    for match in TOKEN.finditer(source):
        kind = match.lastgroup
        if kind == 'comment':
            continue
        value = match.group()
        if kind == 'string':
            # All supported module names are simple ASCII identifiers. Preserve
            # escaped contents as text; do not turn unrelated quoted code into tokens.
            value = value[1:-1]
        elif kind == 'verbatim':
            kind, value = 'string', value[2:-1].replace('""', '"')
        result.append(Token(kind, value, match.start()))
    return result


def declared_dependencies(source: str) -> set[str]:
    tokens = tokenize(source)
    dependencies: set[str] = set()
    for i, token in enumerate(tokens):
        if token.kind != 'identifier' or token.value not in DEPENDENCY_LISTS:
            continue
        if i + 3 >= len(tokens) or tokens[i+1].value != '.' or tokens[i+2].value not in {'Add', 'AddRange'} or tokens[i+3].value != '(':
            continue
        method, j, depth = tokens[i+2].value, i+4, 1
        while j < len(tokens) and depth:
            if tokens[j].kind == 'punctuation' and tokens[j].value == '(':
                depth += 1
            elif tokens[j].kind == 'punctuation' and tokens[j].value == ')':
                depth -= 1
            j += 1
        if depth:
            raise ValueError('Unterminated dependency declaration')
        args = tokens[i+4:j-1]
        if method == 'Add':
            if len(args) != 1 or args[0].kind != 'string':
                raise ValueError('Dependency Add must use a literal module name for this static checker')
            names = args
        else:
            values = [t.value for t in args]
            if values[:4] == ['new', '[', ']', '{']:
                begin = 4
            elif values[:5] == ['new', 'string', '[', ']', '{']:
                begin = 5
            else:
                raise ValueError('Dependency AddRange must use a literal new[] or new string[] initializer for this static checker')
            if not args or args[-1].value != '}':
                raise ValueError('Malformed dependency initializer')
            names, expect_name = [], True
            for entry in args[begin:-1]:
                if expect_name:
                    if entry.kind != 'string':
                        raise ValueError('Dependency initializer contains a nonliteral module name')
                    names.append(entry)
                elif entry.value != ',' or entry.kind != 'punctuation':
                    raise ValueError('Dependency initializer contains a nonliteral expression')
                expect_name = not expect_name
        for name in names:
            if not re.fullmatch(r'[A-Za-z_]\w*', name.value):
                raise ValueError('Unsupported escaped or malformed literal module name')
            dependencies.add(name.value)
    return dependencies


def input_references(source: str) -> list[dict]:
    tokens = tokenize(source)
    references = []
    for i, token in enumerate(tokens):
        remaining = tokens[i:i+4]
        values = [t.value for t in remaining]
        if token.kind == 'identifier' and token.value == 'EKeys' and len(remaining) == 4 and values[1:3] == [':', ':'] and remaining[3].kind == 'identifier':
            references.append({'line': source.count('\n', 0, token.start)+1, 'reference': 'EKeys::'+remaining[3].value})
        if token.value == '#' and len(remaining) >= 3 and remaining[1].kind == 'identifier' and remaining[1].value == 'include' and remaining[2].kind == 'string' and remaining[2].value == 'InputCoreTypes.h':
            references.append({'line': source.count('\n', 0, token.start)+1, 'reference': '#include "InputCoreTypes.h"'})
    return references


def missing_input_dependency(build_source: str, references: list[dict]) -> bool:
    return bool(references) and 'InputCore' not in declared_dependencies(build_source)


def negative_controls(editor_source: str, editor_references: list[dict]) -> list[dict]:
    if 'InputCore' not in declared_dependencies(editor_source) or not editor_references:
        raise ValueError('Negative controls require the corrected actual editor declaration and actual input references')
    missing = editor_source.replace('"InputCore"', '"Core"')
    cases = {
        'actual_editor_without_inputcore': missing,
        'line_comment_does_not_link': missing+'\n// PrivateDependencyModuleNames.Add("InputCore");\n',
        'block_comment_does_not_link': missing+'\n/* PublicDependencyModuleNames.AddRange(new[] { "InputCore" }); */\n',
        'quoted_code_does_not_link': missing+'\nconst string Fake = "PrivateDependencyModuleNames.Add(\\"InputCore\\");";\n',
        'include_path_is_not_link_dependency': missing+'\nPrivateIncludePathModuleNames.AddRange(new[] { "InputCore" });\n',
        'dynamic_module_is_not_link_dependency': missing+'\nDynamicallyLoadedModuleNames.Add("InputCore");\n',
    }
    results = []
    for name, source in cases.items():
        if not missing_input_dependency(source, editor_references):
            raise AssertionError('Negative control incorrectly accepted: '+name)
        results.append({'case': name, 'result': 'EXPECTED_REJECTION'})
    for name, declaration in (
        ('private_direct_add', 'PrivateDependencyModuleNames.Add("InputCore");'),
        ('public_literal_array', 'PublicDependencyModuleNames.AddRange(new string[] { "Core", "InputCore" });')):
        if missing_input_dependency(missing+'\n'+declaration, editor_references):
            raise AssertionError('Valid direct declaration rejected: '+name)
        results.append({'case': name, 'result': 'PASS'})
    fake_cpp = '// EKeys::Escape\n/* #include "InputCoreTypes.h" */\nconst char* A="EKeys::LeftMouseButton";\nconst char* B=R"raw(EKeys::Escape)raw";'
    if input_references(fake_cpp):
        raise AssertionError('Comments or string values became false source references')
    results.append({'case': 'ignore_commented_and_quoted_source_references', 'result': 'PASS'})
    return results


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--record', action='store_true')
    args = parser.parse_args()
    builds = sorted(ROOT.rglob('*.Build.cs'))
    builds = [p for p in builds if not {'Binaries', 'Intermediate', 'Saved'}.intersection(p.relative_to(ROOT).parts)]
    inputs = {Path(__file__).resolve()}
    module_files = {}
    for build in builds:
        files = sorted(p for p in build.parent.rglob('*') if p.is_file() and p.suffix in {'.cpp', '.h'})
        inputs.add(build)
        inputs.update(files)
        module_files[build] = files
    def hashes():
        return {p.relative_to(ROOT).as_posix(): hashlib.sha256(p.read_bytes()).hexdigest() for p in sorted(inputs)}
    before = hashes()
    modules, errors, editor_source, editor_references = [], [], None, []
    for build, sources in module_files.items():
        source = build.read_text(encoding='utf-8')
        try:
            dependencies = declared_dependencies(source)
        except ValueError as exc:
            errors.append(f'{build.relative_to(ROOT)}: {exc}')
            dependencies = set()
        references = []
        for path in sources:
            references.extend({'file': path.relative_to(ROOT).as_posix(), **r} for r in input_references(path.read_text(encoding='utf-8')))
        if references and 'InputCore' not in dependencies:
            errors.append(f'{build.relative_to(ROOT)} owns InputCore references but declares no direct InputCore link dependency')
        modules.append({'module': build.name.removesuffix('.Build.cs'), 'build_rules': build.relative_to(ROOT).as_posix(),
                        'declared_dependencies': sorted(dependencies), 'inputcore_references': references,
                        'source_files_scanned': len(sources)})
        if build.name == 'BackyardMMOEditor.Build.cs':
            editor_source, editor_references = source, references
    controls = []
    if editor_source is None:
        errors.append('Editor module was not found')
    elif not errors:
        try:
            controls = negative_controls(editor_source, editor_references)
        except (ValueError, AssertionError) as exc:
            errors.append(str(exc))
    after = hashes()
    changed = [path for path, digest in before.items() if after.get(path) != digest]
    if changed:
        errors.append('Source inputs changed during validation')
    report = {'result': 'FAIL' if errors else 'PASS', 'completed_at_utc': datetime.now(timezone.utc).isoformat(),
              'scope': 'Static direct-module dependency contract for actual native InputCore references. Literal C# dependency lists only; not configuration evaluation, UBT/UHT, an Unreal link, Windows packaging or gameplay execution.',
              'modules_checked': len(modules), 'source_files_scanned': sum(m['source_files_scanned'] for m in modules),
              'references_checked': sum(len(m['inputcore_references']) for m in modules),
              'controls': controls, 'modules': modules, 'errors': errors, 'inputs_changed_during_run': changed, 'sha256': before}
    if args.record:
        OUTPUT.write_text(json.dumps(report, indent=2)+'\n', encoding='utf-8')
    print(json.dumps({key: value for key, value in report.items() if key not in {'modules', 'sha256'}}, indent=2))
    return 1 if errors else 0


if __name__ == '__main__':
    raise SystemExit(main())
