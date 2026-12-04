#!/usr/bin/env python3
"""Check the reported UE5.8 Chaos preview pointer contract without an engine build.

The shared-pointer substitutes intentionally distinguish MakeShared's TSharedRef
from TSharedPtr. Their Get() return types match the engine types in the reported
failure. The actual brush declaration and complete image-attribute lambda are
compiled unchanged. Slate layout/rendering, UHT/UBT and Windows are not executed.
"""
from __future__ import annotations
import argparse
import hashlib
import json
from pathlib import Path
import re
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
SOURCE = ROOT / 'Plugins/BackyardMMO/Source/BackyardMMO/Private/BYMHUDChaos.inl'

PRELUDE = r'''
#include <algorithm>
#include <cmath>
#include <functional>
#include <iostream>
#include <memory>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
using int32 = int;
using FString = std::wstring;
#define TEXT(x) L##x
struct FVector2f { float X,Y; FVector2f(float x,float y):X(x),Y(y){} };
struct FBox2f { FVector2f Min,Max; FBox2f(FVector2f a,FVector2f b):Min(a),Max(b){} };
struct FSlateBrush {
    static inline int Live = 0;
    FBox2f UV = {{0,0},{1,1}};
    FSlateBrush(){++Live;}
    FSlateBrush(const FSlateBrush& other):UV(other.UV){++Live;}
    ~FSlateBrush(){--Live;}
    void SetUVRegion(const FBox2f& value){UV=value;}
};
template<class T> class TSharedRef {
    std::shared_ptr<T> Storage;
public:
    explicit TSharedRef(std::shared_ptr<T> value):Storage(std::move(value)){}
    T& Get() const {return *Storage;}
    T* operator->() const {return Storage.get();}
    const std::shared_ptr<T>& SharedStorage() const {return Storage;}
};
template<class T> class TSharedPtr {
    std::shared_ptr<T> Storage;
public:
    TSharedPtr(const TSharedRef<T>& value):Storage(value.SharedStorage()){}
    T* Get() const {return Storage.get();}
    T* operator->() const {return Storage.get();}
};
template<class T,class... Args> TSharedRef<T> MakeShared(Args&&... args) {
    return TSharedRef<T>(std::make_shared<T>(std::forward<Args>(args)...));
}
static_assert(std::is_same_v<decltype(std::declval<const TSharedRef<FSlateBrush>&>().Get()),FSlateBrush&>);
static_assert(std::is_same_v<decltype(std::declval<const TSharedPtr<FSlateBrush>&>().Get()),FSlateBrush*>);
static_assert(std::is_same_v<decltype(MakeShared<FSlateBrush>()),TSharedRef<FSlateBrush>>);
template<class F> using TFunction = std::function<F>;
struct SImage { struct FArguments {
    TFunction<const FSlateBrush*()> Callback;
    FArguments& Image_Lambda(TFunction<const FSlateBrush*(void)>&& value) {
        Callback=std::move(value);return *this;
    }
}; };
namespace FMath { template<class T>T Clamp(T x,T a,T b){return std::clamp(x,a,b);} }
struct FPlatformTime { static inline double Now=100; static double Seconds(){return Now;} };
struct FValue {double Number; double AsNumber() const{return Number;}};
struct FCycle {
    std::vector<std::shared_ptr<FValue>> Values;
    FCycle(std::initializer_list<double> items){for(double n:items)Values.push_back(std::make_shared<FValue>(FValue{n}));}
    bool IsEmpty() const{return Values.empty();}
    int32 Num() const{return static_cast<int32>(Values.size());}
    const std::shared_ptr<FValue>& operator[](int32 index)const{return Values.at(index);}
};
const FSlateBrush* ImageBrush(const FString&) {static const FSlateBrush Cached;return &Cached;}
'''

TESTS = r'''
int main(){int checks=0;
#define CHECK(expr) do{++checks;if(!(expr)){std::cerr<<"line "<<__LINE__<<": "<<#expr<<'\n';return 1;}}while(false)
    ImageBrush(TEXT("fixture")); const int Baseline=FSlateBrush::Live;
    {
        FPlatformTime::Now=100;auto Args=Preview(TEXT("decoy"),4,{0,1,2,3},40);
        CHECK(FSlateBrush::Live==Baseline+1);
        const FSlateBrush* First=Args.Callback();CHECK(First!=nullptr);
        CHECK(First!=ImageBrush(TEXT("fixture")));
        CHECK(First->UV.Min.X==0.f&&First->UV.Max.X==.25f);
        FPlatformTime::Now=100.04;CHECK(Args.Callback()==First);
        CHECK(First->UV.Min.X==.25f&&First->UV.Max.X==.5f);
        FPlatformTime::Now=100.09;Args.Callback();
        CHECK(First->UV.Min.X==.75f&&First->UV.Max.X==1.f);
        FPlatformTime::Now=100.125;Args.Callback();
        CHECK(First->UV.Min.X==.25f&&First->UV.Max.X==.5f);
        auto Copied=Args.Callback;Args.Callback={};
        CHECK(FSlateBrush::Live==Baseline+1);CHECK(Copied()==First);
        CHECK(ImageBrush(TEXT("fixture"))->UV.Min.X==0.f&&ImageBrush(TEXT("fixture"))->UV.Max.X==1.f);
        Copied={};CHECK(FSlateBrush::Live==Baseline);
    }
    {
        FPlatformTime::Now=200;auto Args=Preview(TEXT("jars"),4,{2,3,0,1},72);
        CHECK(Args.Callback()->UV.Min.X==.5f);
        FPlatformTime::Now=500;CHECK(Args.Callback()->UV.Min.X==.5f);
        CHECK(Args.Callback()->UV.Max.X==.75f);
    }
    CHECK(FSlateBrush::Live==Baseline);
    {
        FPlatformTime::Now=600;auto Empty=Preview(TEXT("vacuum"),4,{},40);
        CHECK(Empty.Callback()->UV.Min.X==0.f&&Empty.Callback()->UV.Max.X==.25f);
        FPlatformTime::Now=700;CHECK(Empty.Callback()->UV.Min.X==0.f);
    }
    {
        FPlatformTime::Now=800;auto Clamped=Preview(TEXT("vacuum"),4,{-4,99},10);
        CHECK(Clamped.Callback()->UV.Min.X==0.f);
        FPlatformTime::Now=800.15;CHECK(Clamped.Callback()->UV.Min.X==.75f);
        CHECK(Clamped.Callback()->UV.Max.X==1.f);
    }
    CHECK(FSlateBrush::Live==Baseline);
    std::cout<<checks<<" actual preview lambda assertions passed\n";
}
'''


def extract(source: str) -> tuple[str, str]:
    begin = source.index('TSharedRef<SWidget> ChaosWeaponPreview(')
    end = source.index('TSharedRef<SWidget> ChaosDialog()', begin)
    method = source[begin:end]
    declaration = re.search(r'^\s*const [^\n]+Brush=MakeShared<FSlateBrush>\(\*ImageBrush\(Texture\)\);', method, re.M)
    if not declaration:
        raise RuntimeError('Cannot locate the actual preview brush declaration.')
    start = method.index('.Image_Lambda(') + len('.Image_Lambda(')
    opening = method.index('{', start)
    depth, closing = 1, opening + 1
    while depth and closing < len(method):
        if method[closing] == '{': depth += 1
        if method[closing] == '}': depth -= 1
        closing += 1
    if depth: raise RuntimeError('Unbalanced preview lambda.')
    return declaration[0].strip(), method[start:closing]


def run(cxx: str) -> dict:
    paths = [SOURCE, Path(__file__).resolve()]
    before = {str(p.relative_to(ROOT)): hashlib.sha256(p.read_bytes()).hexdigest() for p in paths}
    declaration, callback = extract(SOURCE.read_text())
    def program(decl: str, body: str) -> str:
        return PRELUDE + '\nSImage::FArguments Preview(const FString& Type,int32 Columns,FCycle Cycle,double Hz){\n' \
            + 'const FString Texture=TEXT("fixture");const double Started=FPlatformTime::Seconds();\n' \
            + decl + '\nSImage::FArguments Args;Args.Image_Lambda(' + body + ');return Args;}\n' + TESTS
    compiler = subprocess.run([cxx,'--version'],text=True,capture_output=True,check=True).stdout.splitlines()[0]
    with tempfile.TemporaryDirectory(prefix='bym-0361-preview-contract-') as temp:
        folder=Path(temp); positive=folder/'positive.cpp'; binary=folder/'preview'
        positive.write_text(program(declaration,callback))
        command=[cxx,'-std=c++20','-Wall','-Wextra','-Werror',str(positive),'-o',str(binary)]
        built=subprocess.run(command,text=True,capture_output=True)
        if built.returncode:raise RuntimeError('Corrected actual preview lambda did not compile:\n'+built.stderr)
        executed=subprocess.run([str(binary)],text=True,capture_output=True,check=True)
        assertions=int(re.search(r'(\d+) actual preview',executed.stdout)[1])
        original_decl=declaration.replace('const TSharedPtr<FSlateBrush> Brush','const auto Brush')
        original_callback=callback.replace(' -> const FSlateBrush*','')
        if (original_decl,original_callback)==(declaration,callback):raise RuntimeError('Original-code negative control did not change the declaration.')
        negative=folder/'original.cpp';negative.write_text(program(original_decl,original_callback))
        rejected=subprocess.run([cxx,'-std=c++20','-fsyntax-only',str(negative)],text=True,capture_output=True)
        if rejected.returncode==0 or 'Image_Lambda' not in rejected.stderr:
            raise RuntimeError('The reported MakeShared/Get/SImage mismatch was not rejected.')
        after={str(p.relative_to(ROOT)):hashlib.sha256(p.read_bytes()).hexdigest() for p in paths}
        changed=[p for p in before if before[p]!=after[p]]
        return {'result':'FAIL' if changed else 'PASS','compiler':compiler,'assertions':assertions,
            'scope':__doc__,'original_code_negative_controls':1,
            'negative_diagnostic':rejected.stderr,'output':executed.stdout,
            'inputs_changed_during_run':changed,'sha256':before}


def main() -> int:
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--cxx',default='g++');parser.add_argument('--record',action='store_true')
    args=parser.parse_args();report=run(args.cxx)
    if args.record:
        Path(__file__).with_name('compile-fix-0361-ui-results.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps({k:v for k,v in report.items() if k not in ('sha256','negative_diagnostic')},indent=2))
    return 0 if report['result']=='PASS' else 1


if __name__=='__main__':raise SystemExit(main())
