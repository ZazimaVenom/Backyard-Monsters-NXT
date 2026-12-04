#!/usr/bin/env python3
"""Check the reported UE5.8 checked-format contracts using the actual expressions.

This compiles strict C++20 substitutes, not Unreal or MSVC. Runtime-controlled
format pointers cannot construct the literal-array-only checked format argument.
"""
from pathlib import Path
import argparse, hashlib, json, re, subprocess, tempfile

ROOT = Path(__file__).resolve().parents[2]
PRIVATE = ROOT / 'Plugins/BackyardMMO/Source/BackyardMMO/Private'
ECONOMY = PRIVATE / 'BYMSimulationEconomy.inl'
CHAOS = PRIVATE / 'BYMSimulationChaosEconomy.inl'

PRELUDE = r'''
#include <cassert>
#include <cstdio>
#include <string>
#include <type_traits>
#define TEXT(x) x
using int32 = int;
template<class... Args> struct CheckedFormat {
    const char* Value;
    template<size_t N> consteval CheckedFormat(const char (&Format)[N]) : Value(Format) {}
};
struct FString {
    std::string Value;
    FString(const char* Text) : Value(Text) {}
    const char* operator*() const { return Value.c_str(); }
    template<class... Args> static FString Printf(CheckedFormat<std::type_identity_t<Args>...> Format, Args... Values) {
        char Buffer[256]; std::snprintf(Buffer, sizeof(Buffer), Format.Value, Values...); return FString(Buffer);
    }
};
struct FYard { bool bInferno; };
struct FDefinition { FString Name; };
struct FJob { int32 TargetLevel; FString Type; };
int32 ChaosLevel(const FYard&, const FString&) { return 4; }
'''

def run(cxx):
    paths = (Path(__file__).resolve(), ECONOMY, CHAOS)
    hashes = {str(p.relative_to(ROOT)): hashlib.sha256(p.read_bytes()).hexdigest() for p in paths}
    product = re.search(r'const FString ProductCode\s*=\s*(FString::Printf\([^;]+);', ECONOMY.read_text()).group(1)
    message = re.search(r'ReportActivity\(Y,\s*(FString::Printf\([\s\S]*?\)),\s*TEXT\("research completions"\)\);', CHAOS.read_text()).group(1)
    body = '''
FString Product(bool Inferno, int32 Resource, int32 Size) { FYard Y{Inferno}; return PRODUCT; }
FString Message(bool bResearch, int32 Level, const char* Name) {
    FYard Y{false}; FDefinition Definition{FString(Name)}; const FDefinition* D=&Definition;
    FJob J{Level,FString("decoy")}; return MESSAGE;
}
int main() {
    int Assertions=0;
    for(bool Inferno : {false,true}) for(int Resource=0;Resource<4;++Resource) for(int Size=1;Size<=3;++Size) {
        const auto Expected=std::string("BR")+std::to_string(Resource+1)+std::to_string(Size)+(Inferno?"I":"");
        assert(Product(Inferno,Resource,Size).Value==Expected); ++Assertions;
    }
    for(const char* Name : {"Marilyn Monstroe","Candy Jars","Loot-O-Tron 5000"}) {
        assert(Message(true,7,Name).Value==std::string("Chaos research completed: ")+Name+" level 7."); ++Assertions;
        assert(Message(false,7,Name).Value==std::string("Chaos weapon ready: ")+Name+" level 4."); ++Assertions;
    }
    std::printf("%d actual format-expression checks passed\\n",Assertions);
}
'''.replace('PRODUCT', product).replace('MESSAGE', message)
    old_product = 'FString::Printf(Y.bInferno ? TEXT("BR%d%dI") : TEXT("BR%d%d"), Resource + 1, Size)'
    old_message = 'FString::Printf(bResearch ? TEXT("Chaos research completed: %s level %d.") : TEXT("Chaos weapon ready: %s level %d."), *D->Name, bResearch ? J.TargetLevel : ChaosLevel(Y, J.Type))'
    with tempfile.TemporaryDirectory(prefix='bym-0361-format-') as temporary:
        directory = Path(temporary)
        for name, code, should_pass in (
            ('actual_fixed_expressions', PRELUDE+body, True),
            ('reject_original_store_format', PRELUDE+body.replace(product, old_product), False),
            ('reject_original_chaos_format', PRELUDE+body.replace(message, old_message), False),
        ):
            source=directory/(name+'.cpp'); source.write_text(code); binary=directory/name
            result=subprocess.run([cxx,'-std=c++20','-Wall','-Wextra','-Werror',str(source),'-o',str(binary)],text=True,capture_output=True)
            if (result.returncode==0)!=should_pass:
                raise RuntimeError(name+' violated its compile expectation:\n'+result.stderr)
            if should_pass:
                output=subprocess.run([str(binary)],text=True,capture_output=True,check=True).stdout
            elif 'CheckedFormat' not in result.stderr:
                raise RuntimeError('Negative control failed for an unrelated reason: '+result.stderr)
    # Inventory remaining calls so the same pointer-decay pattern is not left elsewhere.
    scanned=0; nonliteral=[]
    for path in (ROOT/'Plugins/BackyardMMO/Source').rglob('*'):
        if path.suffix not in ('.h','.cpp','.inl'): continue
        source=path.read_text()
        for match in re.finditer(r'\bFString::Printf\s*\(\s*',source):
            scanned+=1
            if not source[match.end():].startswith('TEXT('):
                nonliteral.append(str(path.relative_to(ROOT))+':'+str(source.count('\n',0,match.start())+1))
    if nonliteral: raise RuntimeError('Review nonliteral Printf arguments: '+', '.join(nonliteral))
    changed=[str(p.relative_to(ROOT)) for p in paths if hashlib.sha256(p.read_bytes()).hexdigest()!=hashes[str(p.relative_to(ROOT))]]
    if changed: raise RuntimeError('Inputs changed during validation: '+str(changed))
    return {'result':'PASS','assertions':30,'required_compiler_rejections':2,'printf_calls_checked':scanned,
            'output':output,'sha256':hashes,'scope':__doc__}

if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__); parser.add_argument('--cxx',default='g++'); parser.add_argument('--record',action='store_true')
    args=parser.parse_args(); result=run(args.cxx)
    if args.record: Path(__file__).with_name('compile-fix-0361-format-results.json').write_text(json.dumps(result,indent=2)+'\n')
    print(json.dumps({k:v for k,v in result.items() if k!='sha256'},indent=2))
