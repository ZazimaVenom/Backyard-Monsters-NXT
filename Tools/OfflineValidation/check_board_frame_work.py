#!/usr/bin/env python3
"""Exercise actual Board sprite methods with instrumented non-Unreal components.

The counters measure game-side calls, not time in Unreal or GPU rendering.
"""
import argparse
from pathlib import Path
import subprocess
import tempfile
from check_champion_presentation import PRELUDE, CLASS, TESTS, BOARD, HEADER, ART, CATALOG, RUNTIME, ADAPTERS
from check_lab_presentation import member

COUNTERS = r'''
struct FCountedSprites : TMap<FString, FBYMSpriteVisual>
{
    int Removes=0;
    mutable int KeyCopies=0;
    int Remove(const FString& Key)
    {
        ++Removes;
        return TMap<FString, FBYMSpriteVisual>::Remove(Key);
    }
    void GetKeys(TArray<FString>& Keys) const
    {
        KeyCopies+=Num();
        TMap<FString, FBYMSpriteVisual>::GetKeys(Keys);
    }
};
'''

CHECKS = r'''
#define REQUIRE(X) do { if(!(X)) { std::cerr<<"failed " #X "\n"; return 1; } } while(false)
int main(int argc,char** argv)
{
    ABYMBoard Board;
    Load(Board,ReadFile(argv[1]),ReadFile(argv[2]));
    const auto Key=[](int I){return FString::Printf(TEXT("m_%03d"),I);};
    const auto Draw=[&](int I, double X){
        Board.PutMonsterSprite(Key(I),TEXT("C1"),FVector2D(X,10),FVector2D(1,0),TEXT("walk"),true,false);
    };
    for(int I=0;I<200;++I)Draw(I,10.);
    REQUIRE(Board.Sprites.Num()==200);
    REQUIRE(Board.Sprites.FindChecked(Key(0)).bAtlasReady);
    ScaleWrites=PriorityWrites=UVWrites=0;
    for(int Frame=1;Frame<=60;++Frame)
    {
        Board.AnimationClock=Frame/60.f;
        Board.ClearHover();
        Board.PresentChampionAuras();
        for(auto& Pair:Board.Sprites)Board.UpdateSpriteFrame(Pair.Value,false);
        if(Frame%12==0)for(int I=0;I<200;++I)Draw(I,10.);
    }
    std::cout<<"200 unchanged C1 units, 60 board samples, 5 repeated pushes\n"
             <<"sprite removal calls="<<Board.Sprites.Removes
             <<" copied keys="<<Board.Sprites.KeyCopies
             <<" UV writes="<<UVWrites<<" scale writes="<<ScaleWrites
             <<" sort writes="<<PriorityWrites<<"\n";
    REQUIRE(!Board.Sprites.Removes&&!Board.Sprites.KeyCopies&&!UVWrites&&!ScaleWrites&&!PriorityWrites);
    // An incoming movement sample must not briefly switch back to idle.
    Draw(0,11.);
    auto& Unit=Board.Sprites.FindChecked(Key(0));
    REQUIRE(Unit.DisplayedState==TEXT("walk"));
    const float Started=Unit.AnimationStartedAt;
    Board.AnimationClock+=.21f;
    Board.UpdateSpriteFrame(Unit,false);
    REQUIRE(Unit.DisplayedState==TEXT("walk"));
    Draw(0,12.);
    REQUIRE(Unit.AnimationStartedAt==Started);
    Board.AnimationClock+=.3f;
    Board.UpdateSpriteFrame(Unit,false);
    REQUIRE(Unit.DisplayedState==TEXT("idle"));
    // A new facing must still update the material.
    const int Before=UVWrites;
    Unit.LogicalFacing=FVector2D(-1,0);
    Board.UpdateSpriteFrame(Unit,false);
    REQUIRE(UVWrites>Before);
    // Budget and cleanup must work after first ignoring every unit.
    for(auto& Pair:Board.Sprites)Pair.Value.StoreCombatMask=1;
    Board.PresentChampionAuras();
    REQUIRE(Board.Sprites.Num()==264);
    for(auto& Pair:Board.Sprites)Pair.Value.StoreCombatMask=0;
    Board.PresentChampionAuras();
    REQUIRE(Board.Sprites.Num()==200);
    const int After=Board.Sprites.Removes;
    Board.PresentChampionAuras();
    REQUIRE(Board.Sprites.Removes==After);
    std::cout<<"PASS sampled gait, timeout, facing, aura budget and cleanup.\n";
}
'''


def run(cxx, board=BOARD, header=HEADER):
    source=board.read_text()
    declarations='\n'.join(member(header.read_text(),'struct '+name)+';' for name in (
        'FBYMSpriteVisual','FBYMChampionResidentVisual','FBYMChampionJourneyVisual',
        'FBYMChampionJuiceVisual','FBYMResidentVisual','FBYMJuicerActivityVisual',
        'FBYMRailgunBeamVisual','FBYMCombatEffect'))
    prelude='int ScaleWrites=0,PriorityWrites=0,UVWrites=0;\n'+PRELUDE
    prelude=prelude.replace('Size=FVector2D(s.X*100','++ScaleWrites;Size=FVector2D(s.X*100')
    prelude=prelude.replace('SortPriority=p;', '++PriorityWrites;SortPriority=p;')
    prelude=prelude.replace('Params.Add(k,v);','if(FString(k)==TEXT("UVOffset"))++UVWrites;Params.Add(k,v);')
    assert all('++'+key in prelude for key in ['ScaleWrites','PriorityWrites','UVWrites'])
    actors=CLASS.replace('TMap<FString,FBYMSpriteVisual>Sprites;',
                         'FCountedSprites Sprites;bool bCatapultPreview=false;void ClearHover();')
    methods='\n'.join(member(source,sig) for sig in (
        '    int32 SpriteSortPriority(','    double Number(','    FString String(',
        '    TSharedPtr<FJsonObject> Object(','    bool Boolean(', 'FVector ABYMBoard::GridToLocal(',
        'void ABYMBoard::PutSprite(','void ABYMBoard::SetAtlas(','bool ABYMBoard::TryConfigureAtlas(',
        'void ABYMBoard::SetAnimation(','void ABYMBoard::UpdateSpriteFrame(',
        'void ABYMBoard::PutMonsterSprite(','void ABYMBoard::PresentChampionAuras(',
        'void ABYMBoard::ReleaseSprite(','void ABYMBoard::ClearHover('))
    with tempfile.TemporaryDirectory(prefix='bym-frame-work-') as folder:
        d=Path(folder)
        (d/'check.cpp').write_text(prelude+declarations+COUNTERS+actors+methods+TESTS.split('FObject Champion(')[0]+CHECKS)
        subprocess.run([cxx,'-std=c++17','-O1','-Wshadow','-Werror','-DWITH_EDITOR=1',
                        '-I'+str(ADAPTERS),'-I'+str(RUNTIME/'Public'),str(d/'check.cpp'),
                        str(RUNTIME/'Private/BYMSpriteAtlas.cpp'),str(RUNTIME/'Private/BYMBuildingAnimation.cpp'),
                        '-o',str(d/'check')],check=True)
        subprocess.run([str(d/'check'),str(ART),str(CATALOG)],check=True)


if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--cxx',default='g++')
    run(parser.parse_args().cxx)
