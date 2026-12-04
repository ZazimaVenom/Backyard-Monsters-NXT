#pragma once

#include "CoreMinimal.h"

// Compiled into the module: reading the .uplugin version alone cannot identify
// a compatible older DLL left in an existing project's Binaries directory.
namespace BYMBuildInfo
{
    inline const TCHAR* Version() { return TEXT("0.3.9.2"); }
}
