// Scintilla source code edit control
// See License.txt for details about distribution and modification.
#pragma once

namespace Scintilla::Internal {
enum class SimdLevel { SSE2, AVX2, AVX512 };

struct EditorSimd {
	static void Select(SimdLevel level) noexcept;
};
}
