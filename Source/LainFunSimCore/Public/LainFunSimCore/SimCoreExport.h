#pragma once

// Unreal Build Tool automatically defines LAINFUNSIMCORE_API when compiling
// LainFunSimCore as a UE 5.7 module. For standalone CMake builds it expands empty.
#if !defined(LAINFUNSIMCORE_API)
#define LAINFUNSIMCORE_API
#endif
