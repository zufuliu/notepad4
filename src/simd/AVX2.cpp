// This file is part of Notepad4.
// See License.txt for details about distribution and modification.
#if !defined(__AVX2__) || defined(__AVX512F__)
#error Compile this object for AVX2.
#endif

// Compile only the dispatched methods from their original source files.
#define NP2_SIMD_VARIANT_ONLY
#include "../EditEncoding.cpp"
#include "CellBuffer.cxx"
#include "Document.cxx"
