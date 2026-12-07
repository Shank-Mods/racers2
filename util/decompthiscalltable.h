#ifndef DECOMPTHISCALLTABLE_H
#define DECOMPTHISCALLTABLE_H

#include "decomp.h"

// DecompThiscallTable (see decomp.h) for slots with four and five arguments.
// They live in their own header: adding declarations to decomp.h changes
// VC6's register choices in unrelated functions (LoadSecondaryNpcPortraits
// moved from 100% to 97.67% when these were in decomp.h).
#if LR2_MSVC_X86_TRICKS

template <class T, class R, class O, class A1, class A2, class A3, class A4, class B1, class B2, class B3, class B4>
inline R DecompThiscallTable(
	const T* p_table,
	R (__fastcall* T::*p_slot)(O, void*, A1, A2, A3, A4),
	void* p_object,
	B1 p_a1,
	B2 p_a2,
	B3 p_a3,
	B4 p_a4
)
{
	typedef R (DecompThiscallTarget::*Method)(A1, A2, A3, A4);
	return (DECOMP_THISCALL_OBJECT(p_object)->*(*(const Method*) &(p_table->*p_slot)))(
		(A1) p_a1,
		(A2) p_a2,
		(A3) p_a3,
		(A4) p_a4
	);
}
template <
	class T,
	class R,
	class O,
	class A1,
	class A2,
	class A3,
	class A4,
	class A5,
	class B1,
	class B2,
	class B3,
	class B4,
	class B5>
inline R DecompThiscallTable(
	const T* p_table,
	R (__fastcall* T::*p_slot)(O, void*, A1, A2, A3, A4, A5),
	void* p_object,
	B1 p_a1,
	B2 p_a2,
	B3 p_a3,
	B4 p_a4,
	B5 p_a5
)
{
	typedef R (DecompThiscallTarget::*Method)(A1, A2, A3, A4, A5);
	return (DECOMP_THISCALL_OBJECT(p_object)->*(*(const Method*) &(p_table->*p_slot)))(
		(A1) p_a1,
		(A2) p_a2,
		(A3) p_a3,
		(A4) p_a4,
		(A5) p_a5
	);
}

#else // !LR2_MSVC_X86_TRICKS

template <class T, class R, class O, class A1, class A2, class A3, class A4, class B1, class B2, class B3, class B4>
inline R DecompThiscallTable(
	const T* p_table,
	R (__fastcall* T::*p_slot)(O, void*, A1, A2, A3, A4),
	void* p_object,
	B1 p_a1,
	B2 p_a2,
	B3 p_a3,
	B4 p_a4
)
{
	return (p_table->*p_slot)((O) p_object, NULL, (A1) p_a1, (A2) p_a2, (A3) p_a3, (A4) p_a4);
}
template <
	class T,
	class R,
	class O,
	class A1,
	class A2,
	class A3,
	class A4,
	class A5,
	class B1,
	class B2,
	class B3,
	class B4,
	class B5>
inline R DecompThiscallTable(
	const T* p_table,
	R (__fastcall* T::*p_slot)(O, void*, A1, A2, A3, A4, A5),
	void* p_object,
	B1 p_a1,
	B2 p_a2,
	B3 p_a3,
	B4 p_a4,
	B5 p_a5
)
{
	return (p_table->*p_slot)((O) p_object, NULL, (A1) p_a1, (A2) p_a2, (A3) p_a3, (A4) p_a4, (A5) p_a5);
}

#endif // LR2_MSVC_X86_TRICKS

#endif // DECOMPTHISCALLTABLE_H
