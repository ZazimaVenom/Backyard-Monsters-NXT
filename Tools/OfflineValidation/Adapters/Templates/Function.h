#pragma once
#include <functional>
// Explicit portable stand-in for Unreal's non-owning synchronous callback.
// Production includes the engine Templates/Function.h and uses TFunctionRef.
template<class Signature> using TFunctionRef = std::function<Signature>;
