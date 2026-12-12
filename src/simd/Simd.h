// This file is part of Notepad4.
// See License.txt for details about distribution and modification.
#pragma once
#include <windows.h>

using CheckUTF7Function = const char *(const char *, DWORD) noexcept;

struct SimdFunctions {
	CheckUTF7Function *checkUTF7;
};

extern SimdFunctions simdFunctions;
void InitSimdFunctions() noexcept;

CheckUTF7Function CheckUTF7AVX2;
CheckUTF7Function CheckUTF7AVX512;
