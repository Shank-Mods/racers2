#ifndef LEGORACERS2_MEMORYBLOCK_H
#define LEGORACERS2_MEMORYBLOCK_H

#include "types.h"

// Retail copies and fills blocks with an inline assembly helper rather than
// the CRT: dwords with rep movsd/stosd (skipped by jecxz when there are none),
// then the remaining bytes. The helper is inlined into its callers, which
// therefore keep an EBP frame. The audio code has out-of-line copies at
// 0x00503390 (CopyAudioBytes) and 0x005033c0 (ClearAudioBytes).

#if LR2_MSVC_X86_TRICKS

#pragma warning(push)
#pragma warning(disable : 4100) // parameters used only by the assembly

inline void CopyMemoryBlock(void* p_destination, const void* p_source, int p_size)
{
	__asm {
		mov edx, p_size
		mov edi, p_destination
		mov ecx, edx
		mov esi, p_source
		shr ecx, 2
		jecxz copy_bytes
		rep movsd
	copy_bytes:
		mov ecx, edx
		and ecx, 3
		je copy_done
		rep movsb
	copy_done:
	}
}

// p_value is replicated into all four bytes of each dword.
inline void FillMemoryBlock(void* p_destination, int p_value, int p_size)
{
	__asm {
		mov edx, p_size
		mov ecx, p_value
		and ecx, 0xff
		mov eax, ecx
		shl ecx, 8
		or eax, ecx
		shl ecx, 8
		or eax, ecx
		shl ecx, 8
		or eax, ecx
		mov ecx, edx
		mov edi, p_destination
		shr ecx, 2
		jecxz fill_bytes
		rep stosd
	fill_bytes:
		mov ecx, edx
		and ecx, 3
		je fill_done
		rep stosb
	fill_done:
	}
}

// A zero-only variant that loads EAX directly (force-feedback descriptors).
inline void ZeroMemoryBlock(void* p_destination, int p_size)
{
	__asm {
		mov edx, p_size
		mov eax, 0
		mov ecx, edx
		mov edi, p_destination
		shr ecx, 2
		jecxz zero_bytes
		rep stosd
	zero_bytes:
		mov ecx, edx
		and ecx, 3
		je zero_done
		rep stosb
	zero_done:
	}
}

#pragma warning(pop)

#else // !LR2_MSVC_X86_TRICKS

#include <string.h>

// Portable: the helpers are a forward copy and a byte fill. Retail's callers
// never pass overlapping blocks, so memcpy is equivalent.
inline void CopyMemoryBlock(void* p_destination, const void* p_source, int p_size)
{
	memcpy(p_destination, p_source, (size_t) p_size);
}

// Only the low byte of p_value is used, as by memset.
inline void FillMemoryBlock(void* p_destination, int p_value, int p_size)
{
	memset(p_destination, p_value & 0xff, (size_t) p_size);
}

inline void ZeroMemoryBlock(void* p_destination, int p_size)
{
	memset(p_destination, 0, (size_t) p_size);
}

#endif // LR2_MSVC_X86_TRICKS

#endif // LEGORACERS2_MEMORYBLOCK_H
