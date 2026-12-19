#include "SimpleEngine/Core/HAL/CpuInfo.h"
#include "SimpleEngine/Utility/Debug.h"


#if SE_ARCH_X86_FAMILY
#include "cpuinfo_x86.h"
#elif SE_ARCH_ARM64
#include "cpuinfo_arm.h"
#endif


namespace
{
#if SE_ARCH_X86_FAMILY
cpu_features::X86Features GetFeatures()
{
    static const cpu_features::X86Info info = cpu_features::GetX86Info();
    return info.features;
}
#elif SE_ARCH_ARM64
cpu_features::ArmFeatures GetFeatures()
{
    static const cpu_features::ArmInfo info = cpu_features::GetArmInfo();
    return info.features;
}
#endif
} // namespace

namespace se::cpu_info
{
#if SE_ARCH_X86_FAMILY
bool HasSSE()     { return CPU_FEATURES_COMPILED_X86_SSE    || GetFeatures().sse;    }
bool HasSSE2()    { return CPU_FEATURES_COMPILED_X86_SSE2   || GetFeatures().sse2;   }
bool HasSSE3()    { return CPU_FEATURES_COMPILED_X86_SSE3   || GetFeatures().sse3;   }
bool HasSSSE3()   { return CPU_FEATURES_COMPILED_X86_SSSE3  || GetFeatures().ssse3;  }
bool HasSSE4_1()  { return CPU_FEATURES_COMPILED_X86_SSE4_1 || GetFeatures().sse4_1; }
bool HasSSE4_2()  { return CPU_FEATURES_COMPILED_X86_SSE4_2 || GetFeatures().sse4_2; }
bool HasAVX()     { return CPU_FEATURES_COMPILED_X86_AVX    || GetFeatures().avx;    }
bool HasAVX2()    { return CPU_FEATURES_COMPILED_X86_AVX2   || GetFeatures().avx2;   }
bool HasFMA3()    { return GetFeatures().fma3;                                       }
bool HasFMA4()    { return GetFeatures().fma4;                                       }
bool HasAVX512F() { return GetFeatures().avx512f;                                    }
bool HasNEON()    { return false;                                                    }

#elif SE_ARCH_ARM64
bool HasSSE()     { return false;                                                    }
bool HasSSE2()    { return false;                                                    }
bool HasSSE3()    { return false;                                                    }
bool HasSSSE3()   { return false;                                                    }
bool HasSSE4_1()  { return false;                                                    }
bool HasSSE4_2()  { return false;                                                    }
bool HasAVX()     { return false;                                                    }
bool HasAVX2()    { return false;                                                    }
bool HasFMA3()    { return false;                                                    }
bool HasFMA4()    { return false;                                                    }
bool HasAVX512F() { return false;                                                    }
bool HasNEON()    { return CPU_FEATURES_COMPILED_ANY_ARM_NEON || GetFeatures().neon; }
#endif

void ValidateSimdSupport()
{
    struct SimdRequirement
    {
        bool required;
        bool supported;
        const char* name;
    };

    const SimdRequirement requirements[] = {
        { .required = SE_SIMD_SSE2,   .supported = HasSSE2(),   .name = "SSE2"   },
        { .required = SE_SIMD_SSE4_1, .supported = HasSSE4_1(), .name = "SSE4.1" },
        { .required = SE_SIMD_AVX,    .supported = HasAVX(),    .name = "AVX"    },
        { .required = SE_SIMD_AVX2,   .supported = HasAVX2(),   .name = "AVX2"   },
        { .required = SE_SIMD_FMA,    .supported = HasFMA3(),   .name = "FMA3"   },
        { .required = SE_SIMD_NEON,   .supported = HasNEON(),   .name = "NEON"   },
    };

    for (const auto& [required, supported, name] : requirements)
    {
        if (required && !supported)
        {
            SE_FATAL_ERROR(
                "CPU does not support required SIMD instruction set: {}. "
                "This binary was compiled with SE_SIMD_LEVEL that requires it. "
                "Use a lower SE_SIMD_LEVEL or run on a compatible CPU.",
                name
            );
        }
    }
}
} // namespace se::cpu_info
