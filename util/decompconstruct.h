#ifndef DECOMPCONSTRUCT_H
#define DECOMPCONSTRUCT_H

#include "portable.h"

#include <new>

// Run a base class's constructor on an object whose own constructor is still
// modelled as an ordinary function (its class is not a complete C++ class
// yet, so it cannot name the base in a member initialiser list). Retail
// compiled these as real constructors: the base constructor is called
// directly, with no null test. Microsoft's compiler accepts an explicit
// constructor call, which emits exactly that; every other compiler uses
// placement new, which does the same thing after a null test of the object.
// Usage: DECOMP_CONSTRUCT(this, FoyerModelRenderObject, (type, template));
// Convert the caller into a real constructor when its class is recovered.
#if LR2_MSVC_X86_TRICKS && !defined(__clang__)
#define DECOMP_CONSTRUCT(p_object, Class, p_arguments) (((Class*) (p_object))->Class::Class p_arguments)
#else
#define DECOMP_CONSTRUCT(p_object, Class, p_arguments) ((void) new ((void*) (p_object)) Class p_arguments)
#endif

#endif // DECOMPCONSTRUCT_H
