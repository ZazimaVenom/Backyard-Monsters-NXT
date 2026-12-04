#pragma once
#include "CoreMinimal.h"
// Deterministic substitute RNG; this harness validates helper algorithms,
// not engine RNG output or Unreal API compatibility.
struct FRandomStream{
 std::mt19937 State{0};
 FRandomStream()=default;
 explicit FRandomStream(int32 seed){Initialize(seed);}
 void Initialize(int32 seed){State.seed(uint32(seed));}
 int32 RandRange(int32 lo,int32 hi){return std::uniform_int_distribution<int32>(lo,hi)(State);}
 float FRand(){return FRandRange(0.f,1.f);}
 float FRandRange(float lo,float hi){return std::uniform_real_distribution<float>(lo,hi)(State);}
};
