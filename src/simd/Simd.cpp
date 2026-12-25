// This file is part of Notepad4.
// See License.txt for details about distribution and modification.
#include "Simd.h"
#include "EditorSimd.h"
#include <intrin.h>

using Scintilla::Internal::SimdLevel;

static SimdLevel DetectSimdLevel() noexcept {
	int regs[4];
	__cpuid(regs, 0);
	if (regs[0] < 7) {
		return SimdLevel::SSE2;
	}
	__cpuidex(regs, 1, 0);
	// SSE3, SSSE3, FMA, CMPXCHG16B, SSE4.1/4.2, MOVBE, POPCNT, OSXSAVE, AVX and F16C.
	constexpr unsigned avxFlags = (1u << 0) | (1u << 9) | (1u << 12) | (1u << 13)
		| (1u << 19) | (1u << 20) | (1u << 22) | (1u << 23) | (1u << 27) | (1u << 28) | (1u << 29);
	if ((regs[2] & avxFlags) != avxFlags) {
		return SimdLevel::SSE2;
	}
	const auto xcr0 = _xgetbv(0); // OSXSAVE checked above
	__cpuidex(regs, 7, 0);
	const unsigned features = regs[1];
	constexpr unsigned avx2Flags = (1u << 3) | (1u << 5) | (1u << 8); // BMI1, AVX2 and BMI2
	if ((xcr0 & 0x06) != 0x06 || (features & avx2Flags) != avx2Flags) {
		return SimdLevel::SSE2;
	}
	__cpuid(regs, 0x80000000);
	if (static_cast<unsigned>(regs[0]) < 0x80000001u) {
		return SimdLevel::SSE2;
	}
	__cpuid(regs, 0x80000001);
	if ((regs[2] & 0x21) != 0x21) { // LAHF/SAHF and LZCNT
		return SimdLevel::SSE2;
	}

	// AVX-512F, DQ, CD, BW and VL, with OS support for opmasks and full ZMM state.
	constexpr unsigned avx512Flags = (1u << 16) | (1u << 17) | (1u << 28) | (1u << 30) | (1u << 31);
	const bool avx512 = (xcr0 & 0xe6) == 0xe6 && (features & avx512Flags) == avx512Flags;
	return avx512 ? SimdLevel::AVX512 : SimdLevel::AVX2;
}

void InitSimdFunctions() noexcept {
	const SimdLevel level = DetectSimdLevel();
	Scintilla::Internal::EditorSimd::Select(level);
	if (level != SimdLevel::SSE2) {
		simdFunctions.checkUTF7 = (level == SimdLevel::AVX512) ? CheckUTF7AVX512 : CheckUTF7AVX2;
	}
}
