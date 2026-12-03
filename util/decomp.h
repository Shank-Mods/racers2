#ifndef DECOMP_H
#define DECOMP_H

#include "portable.h"

#ifndef NDEBUG
// Disable size assertions for debug builds because the sizes differ between debug and release builds.
// Assert against the retail LEGO Racers 2 executable's release layouts.
#undef ENABLE_DECOMP_ASSERTS
#endif

#if defined(ENABLE_DECOMP_ASSERTS)
#define DECOMP_STATIC_ASSERT(V)                                                                                        \
	namespace                                                                                                          \
	{                                                                                                                  \
	typedef int foo[(V) ? 1 : -1];                                                                                     \
	}
#define DECOMP_SIZE_ASSERT(T, S) DECOMP_STATIC_ASSERT(sizeof(T) == S)
#else
#define DECOMP_STATIC_ASSERT(V)
#define DECOMP_SIZE_ASSERT(T, S)
#endif

#ifndef sizeOfArray
#define sizeOfArray(arr) (sizeof(arr) / sizeof(arr[0]))
#endif

typedef unsigned char undefined;
typedef unsigned short undefined2;
typedef unsigned int undefined4;

extern undefined4 g_foldingDummyVariable;

// Use STUB when a function has not yet been matched and/or is WIP.
#define STUB(val)                                                                                                      \
	do {                                                                                                               \
		g_foldingDummyVariable = val;                                                                                  \
	} while (0)

// Use MATCHING when a function is matched, but function folding inhibits success.
#define MATCHING(val)                                                                                                  \
	do {                                                                                                               \
		g_foldingDummyVariable = val;                                                                                  \
	} while (0)

// Thiscall helpers. The tables and bridges of the rebuild are __fastcall
// functions (object, unused, arguments...): the first parameter travels in
// ECX like retail's `this`, the second stands for EDX. The helpers below call
// them the way retail called the original member functions. With 32-bit
// MSVC (LR2_MSVC_X86_TRICKS, see portable.h) they reinterpret the bridge as
// a member-function pointer, which only that compiler and ABI allow; the
// #else branch gives the portable equivalent, a plain call of the bridge
// with NULL for the unused parameter. Both do the same thing.
#if LR2_MSVC_X86_TRICKS

// Call a dispatch-table slot with thiscall semantics: the object travels in ECX
// and EDX is left untouched, as in retail virtual calls. The project's tables
// hold __fastcall bridges (object, unused EDX, ...); passing NULL for EDX emits
// an "xor edx, edx" that retail does not have. Calling the same slot as a member
// function keeps the bridge ABI (ECX object, stack arguments, callee cleanup)
// and VC6 emits "call [reg + offset]". Argument and return types are taken from
// the slot. Usage: DecompThiscall(&m_vtable->m_slot, this, args...), or
// DecompThiscallVoid(...) for slots that return void.
struct DecompThiscallTarget {};
#define DECOMP_THISCALL_OBJECT(object) ((DecompThiscallTarget*) (object))

// VC6 cannot return a void expression, so void slots use DecompThiscallVoid.
// Parameter types come from the slot (A*); arguments (B*) convert to them.
template <class O>
inline void DecompThiscallVoid(void(__fastcall* const* p_slot)(O, void*), void* p_object)
{
	typedef void (DecompThiscallTarget::*Method)();
	(DECOMP_THISCALL_OBJECT(p_object)->*(*(const Method*) p_slot))();
}
template <class R, class O>
inline R DecompThiscall(R(__fastcall* const* p_slot)(O, void*), void* p_object)
{
	typedef R (DecompThiscallTarget::*Method)();
	return (DECOMP_THISCALL_OBJECT(p_object)->*(*(const Method*) p_slot))();
}
template <class O, class A1, class B1>
inline void DecompThiscallVoid(void(__fastcall* const* p_slot)(O, void*, A1), void* p_object, B1 p_a1)
{
	typedef void (DecompThiscallTarget::*Method)(A1);
	(DECOMP_THISCALL_OBJECT(p_object)->*(*(const Method*) p_slot))((A1) p_a1);
}
template <class R, class O, class A1, class B1>
inline R DecompThiscall(R(__fastcall* const* p_slot)(O, void*, A1), void* p_object, B1 p_a1)
{
	typedef R (DecompThiscallTarget::*Method)(A1);
	return (DECOMP_THISCALL_OBJECT(p_object)->*(*(const Method*) p_slot))((A1) p_a1);
}
template <class O, class A1, class A2, class B1, class B2>
inline void DecompThiscallVoid(void(__fastcall* const* p_slot)(O, void*, A1, A2), void* p_object, B1 p_a1, B2 p_a2)
{
	typedef void (DecompThiscallTarget::*Method)(A1, A2);
	(DECOMP_THISCALL_OBJECT(p_object)->*(*(const Method*) p_slot))((A1) p_a1, (A2) p_a2);
}
template <class R, class O, class A1, class A2, class B1, class B2>
inline R DecompThiscall(R(__fastcall* const* p_slot)(O, void*, A1, A2), void* p_object, B1 p_a1, B2 p_a2)
{
	typedef R (DecompThiscallTarget::*Method)(A1, A2);
	return (DECOMP_THISCALL_OBJECT(p_object)->*(*(const Method*) p_slot))((A1) p_a1, (A2) p_a2);
}
template <class O, class A1, class A2, class A3, class B1, class B2, class B3>
inline void DecompThiscallVoid(
	void(__fastcall* const* p_slot)(O, void*, A1, A2, A3),
	void* p_object,
	B1 p_a1,
	B2 p_a2,
	B3 p_a3
)
{
	typedef void (DecompThiscallTarget::*Method)(A1, A2, A3);
	(DECOMP_THISCALL_OBJECT(p_object)->*(*(const Method*) p_slot))((A1) p_a1, (A2) p_a2, (A3) p_a3);
}
template <class R, class O, class A1, class A2, class A3, class B1, class B2, class B3>
inline R DecompThiscall(R(__fastcall* const* p_slot)(O, void*, A1, A2, A3), void* p_object, B1 p_a1, B2 p_a2, B3 p_a3)
{
	typedef R (DecompThiscallTarget::*Method)(A1, A2, A3);
	return (DECOMP_THISCALL_OBJECT(p_object)->*(*(const Method*) p_slot))((A1) p_a1, (A2) p_a2, (A3) p_a3);
}
template <class O, class A1, class A2, class A3, class A4, class B1, class B2, class B3, class B4>
inline void DecompThiscallVoid(
	void(__fastcall* const* p_slot)(O, void*, A1, A2, A3, A4),
	void* p_object,
	B1 p_a1,
	B2 p_a2,
	B3 p_a3,
	B4 p_a4
)
{
	typedef void (DecompThiscallTarget::*Method)(A1, A2, A3, A4);
	(DECOMP_THISCALL_OBJECT(p_object)->*(*(const Method*) p_slot))((A1) p_a1, (A2) p_a2, (A3) p_a3, (A4) p_a4);
}
template <class R, class O, class A1, class A2, class A3, class A4, class B1, class B2, class B3, class B4>
inline R DecompThiscall(
	R(__fastcall* const* p_slot)(O, void*, A1, A2, A3, A4),
	void* p_object,
	B1 p_a1,
	B2 p_a2,
	B3 p_a3,
	B4 p_a4
)
{
	typedef R (DecompThiscallTarget::*Method)(A1, A2, A3, A4);
	return (DECOMP_THISCALL_OBJECT(p_object)->*(*(const Method*) p_slot))((A1) p_a1, (A2) p_a2, (A3) p_a3, (A4) p_a4);
}

template <class O, class A1, class A2, class A3, class A4, class A5, class B1, class B2, class B3, class B4, class B5>
inline void DecompThiscallVoid(void(__fastcall* const* p_slot)(O, void*, A1, A2, A3, A4, A5), void* p_object, B1 p_a1, B2 p_a2, B3 p_a3, B4 p_a4, B5 p_a5)
{
	typedef void (DecompThiscallTarget::*Method)(A1, A2, A3, A4, A5);
	(DECOMP_THISCALL_OBJECT(p_object)->*(*(const Method*) p_slot))((A1) p_a1, (A2) p_a2, (A3) p_a3, (A4) p_a4, (A5) p_a5);
}
template <class R, class O, class A1, class A2, class A3, class A4, class A5, class B1, class B2, class B3, class B4, class B5>
inline R DecompThiscall(R(__fastcall* const* p_slot)(O, void*, A1, A2, A3, A4, A5), void* p_object, B1 p_a1, B2 p_a2, B3 p_a3, B4 p_a4, B5 p_a5)
{
	typedef R (DecompThiscallTarget::*Method)(A1, A2, A3, A4, A5);
	return (DECOMP_THISCALL_OBJECT(p_object)->*(*(const Method*) p_slot))((A1) p_a1, (A2) p_a2, (A3) p_a3, (A4) p_a4, (A5) p_a5);
}
template <class O, class A1, class A2, class A3, class A4, class A5, class A6, class B1, class B2, class B3, class B4, class B5, class B6>
inline void DecompThiscallVoid(void(__fastcall* const* p_slot)(O, void*, A1, A2, A3, A4, A5, A6), void* p_object, B1 p_a1, B2 p_a2, B3 p_a3, B4 p_a4, B5 p_a5, B6 p_a6)
{
	typedef void (DecompThiscallTarget::*Method)(A1, A2, A3, A4, A5, A6);
	(DECOMP_THISCALL_OBJECT(p_object)->*(*(const Method*) p_slot))((A1) p_a1, (A2) p_a2, (A3) p_a3, (A4) p_a4, (A5) p_a5, (A6) p_a6);
}
template <class R, class O, class A1, class A2, class A3, class A4, class A5, class A6, class B1, class B2, class B3, class B4, class B5, class B6>
inline R DecompThiscall(R(__fastcall* const* p_slot)(O, void*, A1, A2, A3, A4, A5, A6), void* p_object, B1 p_a1, B2 p_a2, B3 p_a3, B4 p_a4, B5 p_a5, B6 p_a6)
{
	typedef R (DecompThiscallTarget::*Method)(A1, A2, A3, A4, A5, A6);
	return (DECOMP_THISCALL_OBJECT(p_object)->*(*(const Method*) p_slot))((A1) p_a1, (A2) p_a2, (A3) p_a3, (A4) p_a4, (A5) p_a5, (A6) p_a6);
}

// The same for slots that return a value, given the table and the slot as a
// member pointer: DecompThiscallTable(m_vtable, &Dispatch::m_slot, this, ...).
// When VC6 loads the table into EAX for a call whose result also lands in
// EAX, DecompThiscall emits "add eax, offset; call [eax]"; this form keeps
// retail's "call [eax + offset]".
template <class T, class R, class O>
inline R DecompThiscallTable(const T* p_table, R(__fastcall* T::*p_slot)(O, void*), void* p_object)
{
	typedef R (DecompThiscallTarget::*Method)();
	return (DECOMP_THISCALL_OBJECT(p_object)->*(*(const Method*) &(p_table->*p_slot)))();
}
template <class T, class R, class O, class A1, class B1>
inline R DecompThiscallTable(const T* p_table, R(__fastcall* T::*p_slot)(O, void*, A1), void* p_object, B1 p_a1)
{
	typedef R (DecompThiscallTarget::*Method)(A1);
	return (DECOMP_THISCALL_OBJECT(p_object)->*(*(const Method*) &(p_table->*p_slot)))((A1) p_a1);
}
template <class T, class R, class O, class A1, class A2, class B1, class B2>
inline R DecompThiscallTable(
	const T* p_table,
	R(__fastcall* T::*p_slot)(O, void*, A1, A2),
	void* p_object,
	B1 p_a1,
	B2 p_a2
)
{
	typedef R (DecompThiscallTarget::*Method)(A1, A2);
	return (DECOMP_THISCALL_OBJECT(p_object)->*(*(const Method*) &(p_table->*p_slot)))((A1) p_a1, (A2) p_a2);
}
template <class T, class R, class O, class A1, class A2, class A3, class B1, class B2, class B3>
inline R DecompThiscallTable(
	const T* p_table,
	R(__fastcall* T::*p_slot)(O, void*, A1, A2, A3),
	void* p_object,
	B1 p_a1,
	B2 p_a2,
	B3 p_a3
)
{
	typedef R (DecompThiscallTarget::*Method)(A1, A2, A3);
	return (DECOMP_THISCALL_OBJECT(p_object)->*(*(const Method*) &(p_table->*p_slot)))((A1) p_a1, (A2) p_a2, (A3) p_a3);
}

// Call a dispatch-table function directly with thiscall semantics: the object
// travels in ECX and EDX is left untouched. Retail calls such functions as
// members, while the project's tables need them as __fastcall bridges, and a
// direct call of the bridge emits an "xor edx, edx" for the unused parameter.
// VC6 resolves the constant pointer to a plain "call function". Usage:
// DecompThiscallFunction(&Function, object, args...), or
// DecompThiscallFunctionVoid(...) for functions that return void. The object
// converts implicitly to the function's first parameter type.
template <class O, class P>
inline void DecompThiscallFunctionVoid(void(__fastcall* p_function)(O, void*), P p_object)
{
	O object = p_object;
	typedef void (DecompThiscallTarget::*Method)();
	(DECOMP_THISCALL_OBJECT(object)->*(*(const Method*) &p_function))();
}
template <class R, class O, class P>
inline R DecompThiscallFunction(R(__fastcall* p_function)(O, void*), P p_object)
{
	O object = p_object;
	typedef R (DecompThiscallTarget::*Method)();
	return (DECOMP_THISCALL_OBJECT(object)->*(*(const Method*) &p_function))();
}
template <class O, class P, class A1, class B1>
inline void DecompThiscallFunctionVoid(void(__fastcall* p_function)(O, void*, A1), P p_object, B1 p_a1)
{
	O object = p_object;
	typedef void (DecompThiscallTarget::*Method)(A1);
	(DECOMP_THISCALL_OBJECT(object)->*(*(const Method*) &p_function))((A1) p_a1);
}
template <class R, class O, class P, class A1, class B1>
inline R DecompThiscallFunction(R(__fastcall* p_function)(O, void*, A1), P p_object, B1 p_a1)
{
	O object = p_object;
	typedef R (DecompThiscallTarget::*Method)(A1);
	return (DECOMP_THISCALL_OBJECT(object)->*(*(const Method*) &p_function))((A1) p_a1);
}
template <class O, class P, class A1, class A2, class B1, class B2>
inline void DecompThiscallFunctionVoid(void(__fastcall* p_function)(O, void*, A1, A2), P p_object, B1 p_a1, B2 p_a2)
{
	O object = p_object;
	typedef void (DecompThiscallTarget::*Method)(A1, A2);
	(DECOMP_THISCALL_OBJECT(object)->*(*(const Method*) &p_function))((A1) p_a1, (A2) p_a2);
}
template <class R, class O, class P, class A1, class A2, class B1, class B2>
inline R DecompThiscallFunction(R(__fastcall* p_function)(O, void*, A1, A2), P p_object, B1 p_a1, B2 p_a2)
{
	O object = p_object;
	typedef R (DecompThiscallTarget::*Method)(A1, A2);
	return (DECOMP_THISCALL_OBJECT(object)->*(*(const Method*) &p_function))((A1) p_a1, (A2) p_a2);
}
template <class O, class P, class A1, class A2, class A3, class B1, class B2, class B3>
inline void DecompThiscallFunctionVoid(void(__fastcall* p_function)(O, void*, A1, A2, A3), P p_object, B1 p_a1, B2 p_a2, B3 p_a3)
{
	O object = p_object;
	typedef void (DecompThiscallTarget::*Method)(A1, A2, A3);
	(DECOMP_THISCALL_OBJECT(object)->*(*(const Method*) &p_function))((A1) p_a1, (A2) p_a2, (A3) p_a3);
}
template <class R, class O, class P, class A1, class A2, class A3, class B1, class B2, class B3>
inline R DecompThiscallFunction(R(__fastcall* p_function)(O, void*, A1, A2, A3), P p_object, B1 p_a1, B2 p_a2, B3 p_a3)
{
	O object = p_object;
	typedef R (DecompThiscallTarget::*Method)(A1, A2, A3);
	return (DECOMP_THISCALL_OBJECT(object)->*(*(const Method*) &p_function))((A1) p_a1, (A2) p_a2, (A3) p_a3);
}
template <class O, class P, class A1, class A2, class A3, class A4, class B1, class B2, class B3, class B4>
inline void DecompThiscallFunctionVoid(void(__fastcall* p_function)(O, void*, A1, A2, A3, A4), P p_object, B1 p_a1, B2 p_a2, B3 p_a3, B4 p_a4)
{
	O object = p_object;
	typedef void (DecompThiscallTarget::*Method)(A1, A2, A3, A4);
	(DECOMP_THISCALL_OBJECT(object)->*(*(const Method*) &p_function))((A1) p_a1, (A2) p_a2, (A3) p_a3, (A4) p_a4);
}
template <class R, class O, class P, class A1, class A2, class A3, class A4, class B1, class B2, class B3, class B4>
inline R DecompThiscallFunction(R(__fastcall* p_function)(O, void*, A1, A2, A3, A4), P p_object, B1 p_a1, B2 p_a2, B3 p_a3, B4 p_a4)
{
	O object = p_object;
	typedef R (DecompThiscallTarget::*Method)(A1, A2, A3, A4);
	return (DECOMP_THISCALL_OBJECT(object)->*(*(const Method*) &p_function))((A1) p_a1, (A2) p_a2, (A3) p_a3, (A4) p_a4);
}
template <class O, class P, class A1, class A2, class A3, class A4, class A5, class B1, class B2, class B3, class B4, class B5>
inline void DecompThiscallFunctionVoid(void(__fastcall* p_function)(O, void*, A1, A2, A3, A4, A5), P p_object, B1 p_a1, B2 p_a2, B3 p_a3, B4 p_a4, B5 p_a5)
{
	O object = p_object;
	typedef void (DecompThiscallTarget::*Method)(A1, A2, A3, A4, A5);
	(DECOMP_THISCALL_OBJECT(object)->*(*(const Method*) &p_function))((A1) p_a1, (A2) p_a2, (A3) p_a3, (A4) p_a4, (A5) p_a5);
}
template <class R, class O, class P, class A1, class A2, class A3, class A4, class A5, class B1, class B2, class B3, class B4, class B5>
inline R DecompThiscallFunction(R(__fastcall* p_function)(O, void*, A1, A2, A3, A4, A5), P p_object, B1 p_a1, B2 p_a2, B3 p_a3, B4 p_a4, B5 p_a5)
{
	O object = p_object;
	typedef R (DecompThiscallTarget::*Method)(A1, A2, A3, A4, A5);
	return (DECOMP_THISCALL_OBJECT(object)->*(*(const Method*) &p_function))((A1) p_a1, (A2) p_a2, (A3) p_a3, (A4) p_a4, (A5) p_a5);
}
template <class O, class P, class A1, class A2, class A3, class A4, class A5, class A6, class B1, class B2, class B3, class B4, class B5, class B6>
inline void DecompThiscallFunctionVoid(void(__fastcall* p_function)(O, void*, A1, A2, A3, A4, A5, A6), P p_object, B1 p_a1, B2 p_a2, B3 p_a3, B4 p_a4, B5 p_a5, B6 p_a6)
{
	O object = p_object;
	typedef void (DecompThiscallTarget::*Method)(A1, A2, A3, A4, A5, A6);
	(DECOMP_THISCALL_OBJECT(object)->*(*(const Method*) &p_function))((A1) p_a1, (A2) p_a2, (A3) p_a3, (A4) p_a4, (A5) p_a5, (A6) p_a6);
}
template <class R, class O, class P, class A1, class A2, class A3, class A4, class A5, class A6, class B1, class B2, class B3, class B4, class B5, class B6>
inline R DecompThiscallFunction(R(__fastcall* p_function)(O, void*, A1, A2, A3, A4, A5, A6), P p_object, B1 p_a1, B2 p_a2, B3 p_a3, B4 p_a4, B5 p_a5, B6 p_a6)
{
	O object = p_object;
	typedef R (DecompThiscallTarget::*Method)(A1, A2, A3, A4, A5, A6);
	return (DECOMP_THISCALL_OBJECT(object)->*(*(const Method*) &p_function))((A1) p_a1, (A2) p_a2, (A3) p_a3, (A4) p_a4, (A5) p_a5, (A6) p_a6);
}

#else // !LR2_MSVC_X86_TRICKS

#include <stddef.h>

// Portable versions: the same calls written as plain calls of the bridge,
// with NULL for the unused second parameter. Standard C++; any compiler.
template <class O>
inline void DecompThiscallVoid(void(__fastcall* const* p_slot)(O, void*), void* p_object)
{
	(*p_slot)((O) p_object, NULL);
}
template <class R, class O>
inline R DecompThiscall(R(__fastcall* const* p_slot)(O, void*), void* p_object)
{
	return (*p_slot)((O) p_object, NULL);
}
template <class O, class A1, class B1>
inline void DecompThiscallVoid(void(__fastcall* const* p_slot)(O, void*, A1), void* p_object, B1 p_a1)
{
	(*p_slot)((O) p_object, NULL, (A1) p_a1);
}
template <class R, class O, class A1, class B1>
inline R DecompThiscall(R(__fastcall* const* p_slot)(O, void*, A1), void* p_object, B1 p_a1)
{
	return (*p_slot)((O) p_object, NULL, (A1) p_a1);
}
template <class O, class A1, class A2, class B1, class B2>
inline void DecompThiscallVoid(void(__fastcall* const* p_slot)(O, void*, A1, A2), void* p_object, B1 p_a1, B2 p_a2)
{
	(*p_slot)((O) p_object, NULL, (A1) p_a1, (A2) p_a2);
}
template <class R, class O, class A1, class A2, class B1, class B2>
inline R DecompThiscall(R(__fastcall* const* p_slot)(O, void*, A1, A2), void* p_object, B1 p_a1, B2 p_a2)
{
	return (*p_slot)((O) p_object, NULL, (A1) p_a1, (A2) p_a2);
}
template <class O, class A1, class A2, class A3, class B1, class B2, class B3>
inline void DecompThiscallVoid(void(__fastcall* const* p_slot)(O, void*, A1, A2, A3), void* p_object, B1 p_a1, B2 p_a2, B3 p_a3)
{
	(*p_slot)((O) p_object, NULL, (A1) p_a1, (A2) p_a2, (A3) p_a3);
}
template <class R, class O, class A1, class A2, class A3, class B1, class B2, class B3>
inline R DecompThiscall(R(__fastcall* const* p_slot)(O, void*, A1, A2, A3), void* p_object, B1 p_a1, B2 p_a2, B3 p_a3)
{
	return (*p_slot)((O) p_object, NULL, (A1) p_a1, (A2) p_a2, (A3) p_a3);
}
template <class O, class A1, class A2, class A3, class A4, class B1, class B2, class B3, class B4>
inline void DecompThiscallVoid(void(__fastcall* const* p_slot)(O, void*, A1, A2, A3, A4), void* p_object, B1 p_a1, B2 p_a2, B3 p_a3, B4 p_a4)
{
	(*p_slot)((O) p_object, NULL, (A1) p_a1, (A2) p_a2, (A3) p_a3, (A4) p_a4);
}
template <class R, class O, class A1, class A2, class A3, class A4, class B1, class B2, class B3, class B4>
inline R DecompThiscall(R(__fastcall* const* p_slot)(O, void*, A1, A2, A3, A4), void* p_object, B1 p_a1, B2 p_a2, B3 p_a3, B4 p_a4)
{
	return (*p_slot)((O) p_object, NULL, (A1) p_a1, (A2) p_a2, (A3) p_a3, (A4) p_a4);
}
template <class O, class A1, class A2, class A3, class A4, class A5, class B1, class B2, class B3, class B4, class B5>
inline void DecompThiscallVoid(void(__fastcall* const* p_slot)(O, void*, A1, A2, A3, A4, A5), void* p_object, B1 p_a1, B2 p_a2, B3 p_a3, B4 p_a4, B5 p_a5)
{
	(*p_slot)((O) p_object, NULL, (A1) p_a1, (A2) p_a2, (A3) p_a3, (A4) p_a4, (A5) p_a5);
}
template <class R, class O, class A1, class A2, class A3, class A4, class A5, class B1, class B2, class B3, class B4, class B5>
inline R DecompThiscall(R(__fastcall* const* p_slot)(O, void*, A1, A2, A3, A4, A5), void* p_object, B1 p_a1, B2 p_a2, B3 p_a3, B4 p_a4, B5 p_a5)
{
	return (*p_slot)((O) p_object, NULL, (A1) p_a1, (A2) p_a2, (A3) p_a3, (A4) p_a4, (A5) p_a5);
}
template <class O, class A1, class A2, class A3, class A4, class A5, class A6, class B1, class B2, class B3, class B4, class B5, class B6>
inline void DecompThiscallVoid(void(__fastcall* const* p_slot)(O, void*, A1, A2, A3, A4, A5, A6), void* p_object, B1 p_a1, B2 p_a2, B3 p_a3, B4 p_a4, B5 p_a5, B6 p_a6)
{
	(*p_slot)((O) p_object, NULL, (A1) p_a1, (A2) p_a2, (A3) p_a3, (A4) p_a4, (A5) p_a5, (A6) p_a6);
}
template <class R, class O, class A1, class A2, class A3, class A4, class A5, class A6, class B1, class B2, class B3, class B4, class B5, class B6>
inline R DecompThiscall(R(__fastcall* const* p_slot)(O, void*, A1, A2, A3, A4, A5, A6), void* p_object, B1 p_a1, B2 p_a2, B3 p_a3, B4 p_a4, B5 p_a5, B6 p_a6)
{
	return (*p_slot)((O) p_object, NULL, (A1) p_a1, (A2) p_a2, (A3) p_a3, (A4) p_a4, (A5) p_a5, (A6) p_a6);
}
template <class T, class R, class O>
inline R DecompThiscallTable(const T* p_table, R(__fastcall* T::*p_slot)(O, void*), void* p_object)
{
	return (p_table->*p_slot)((O) p_object, NULL);
}
template <class T, class R, class O, class A1, class B1>
inline R DecompThiscallTable(const T* p_table, R(__fastcall* T::*p_slot)(O, void*, A1), void* p_object, B1 p_a1)
{
	return (p_table->*p_slot)((O) p_object, NULL, (A1) p_a1);
}
template <class T, class R, class O, class A1, class A2, class B1, class B2>
inline R DecompThiscallTable(const T* p_table, R(__fastcall* T::*p_slot)(O, void*, A1, A2), void* p_object, B1 p_a1, B2 p_a2)
{
	return (p_table->*p_slot)((O) p_object, NULL, (A1) p_a1, (A2) p_a2);
}
template <class T, class R, class O, class A1, class A2, class A3, class B1, class B2, class B3>
inline R DecompThiscallTable(const T* p_table, R(__fastcall* T::*p_slot)(O, void*, A1, A2, A3), void* p_object, B1 p_a1, B2 p_a2, B3 p_a3)
{
	return (p_table->*p_slot)((O) p_object, NULL, (A1) p_a1, (A2) p_a2, (A3) p_a3);
}
template <class O, class P>
inline void DecompThiscallFunctionVoid(void(__fastcall* p_function)(O, void*), P p_object)
{
	O object = p_object;
	p_function(object, NULL);
}
template <class R, class O, class P>
inline R DecompThiscallFunction(R(__fastcall* p_function)(O, void*), P p_object)
{
	O object = p_object;
	return p_function(object, NULL);
}
template <class O, class P, class A1, class B1>
inline void DecompThiscallFunctionVoid(void(__fastcall* p_function)(O, void*, A1), P p_object, B1 p_a1)
{
	O object = p_object;
	p_function(object, NULL, (A1) p_a1);
}
template <class R, class O, class P, class A1, class B1>
inline R DecompThiscallFunction(R(__fastcall* p_function)(O, void*, A1), P p_object, B1 p_a1)
{
	O object = p_object;
	return p_function(object, NULL, (A1) p_a1);
}
template <class O, class P, class A1, class A2, class B1, class B2>
inline void DecompThiscallFunctionVoid(void(__fastcall* p_function)(O, void*, A1, A2), P p_object, B1 p_a1, B2 p_a2)
{
	O object = p_object;
	p_function(object, NULL, (A1) p_a1, (A2) p_a2);
}
template <class R, class O, class P, class A1, class A2, class B1, class B2>
inline R DecompThiscallFunction(R(__fastcall* p_function)(O, void*, A1, A2), P p_object, B1 p_a1, B2 p_a2)
{
	O object = p_object;
	return p_function(object, NULL, (A1) p_a1, (A2) p_a2);
}
template <class O, class P, class A1, class A2, class A3, class B1, class B2, class B3>
inline void DecompThiscallFunctionVoid(void(__fastcall* p_function)(O, void*, A1, A2, A3), P p_object, B1 p_a1, B2 p_a2, B3 p_a3)
{
	O object = p_object;
	p_function(object, NULL, (A1) p_a1, (A2) p_a2, (A3) p_a3);
}
template <class R, class O, class P, class A1, class A2, class A3, class B1, class B2, class B3>
inline R DecompThiscallFunction(R(__fastcall* p_function)(O, void*, A1, A2, A3), P p_object, B1 p_a1, B2 p_a2, B3 p_a3)
{
	O object = p_object;
	return p_function(object, NULL, (A1) p_a1, (A2) p_a2, (A3) p_a3);
}
template <class O, class P, class A1, class A2, class A3, class A4, class B1, class B2, class B3, class B4>
inline void DecompThiscallFunctionVoid(void(__fastcall* p_function)(O, void*, A1, A2, A3, A4), P p_object, B1 p_a1, B2 p_a2, B3 p_a3, B4 p_a4)
{
	O object = p_object;
	p_function(object, NULL, (A1) p_a1, (A2) p_a2, (A3) p_a3, (A4) p_a4);
}
template <class R, class O, class P, class A1, class A2, class A3, class A4, class B1, class B2, class B3, class B4>
inline R DecompThiscallFunction(R(__fastcall* p_function)(O, void*, A1, A2, A3, A4), P p_object, B1 p_a1, B2 p_a2, B3 p_a3, B4 p_a4)
{
	O object = p_object;
	return p_function(object, NULL, (A1) p_a1, (A2) p_a2, (A3) p_a3, (A4) p_a4);
}
template <class O, class P, class A1, class A2, class A3, class A4, class A5, class B1, class B2, class B3, class B4, class B5>
inline void DecompThiscallFunctionVoid(void(__fastcall* p_function)(O, void*, A1, A2, A3, A4, A5), P p_object, B1 p_a1, B2 p_a2, B3 p_a3, B4 p_a4, B5 p_a5)
{
	O object = p_object;
	p_function(object, NULL, (A1) p_a1, (A2) p_a2, (A3) p_a3, (A4) p_a4, (A5) p_a5);
}
template <class R, class O, class P, class A1, class A2, class A3, class A4, class A5, class B1, class B2, class B3, class B4, class B5>
inline R DecompThiscallFunction(R(__fastcall* p_function)(O, void*, A1, A2, A3, A4, A5), P p_object, B1 p_a1, B2 p_a2, B3 p_a3, B4 p_a4, B5 p_a5)
{
	O object = p_object;
	return p_function(object, NULL, (A1) p_a1, (A2) p_a2, (A3) p_a3, (A4) p_a4, (A5) p_a5);
}
template <class O, class P, class A1, class A2, class A3, class A4, class A5, class A6, class B1, class B2, class B3, class B4, class B5, class B6>
inline void DecompThiscallFunctionVoid(void(__fastcall* p_function)(O, void*, A1, A2, A3, A4, A5, A6), P p_object, B1 p_a1, B2 p_a2, B3 p_a3, B4 p_a4, B5 p_a5, B6 p_a6)
{
	O object = p_object;
	p_function(object, NULL, (A1) p_a1, (A2) p_a2, (A3) p_a3, (A4) p_a4, (A5) p_a5, (A6) p_a6);
}
template <class R, class O, class P, class A1, class A2, class A3, class A4, class A5, class A6, class B1, class B2, class B3, class B4, class B5, class B6>
inline R DecompThiscallFunction(R(__fastcall* p_function)(O, void*, A1, A2, A3, A4, A5, A6), P p_object, B1 p_a1, B2 p_a2, B3 p_a3, B4 p_a4, B5 p_a5, B6 p_a6)
{
	O object = p_object;
	return p_function(object, NULL, (A1) p_a1, (A2) p_a2, (A3) p_a3, (A4) p_a4, (A5) p_a5, (A6) p_a6);
}

#endif // LR2_MSVC_X86_TRICKS

#endif // DECOMP_H
