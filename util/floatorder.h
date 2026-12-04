#ifndef LR2_FLOATORDER_H
#define LR2_FLOATORDER_H


// KeepFloatOrder(x) returns x after a round trip through memory. VC6 (no
// /Op, and "#pragma optimize("p")" does not help) regroups float sums of
// three or more terms, even across statements ("a += b; a += c;" became
// "a + (b + c)"). The physics then rounds differently from retail, and the
// one-ulp differences grow until a car drives differently (docs/wip/
// matching.md, "Handling"). Wrapping a partial sum in KeepFloatOrder pins
// retail's grouping in a draft whose code does not match yet. Other
// compilers keep the source order anyway (no -ffast-math); the volatile copy
// only costs a store there. Under VC6's 24-bit x87 precision (the game sets
// it) the store does not change the value.
inline float KeepFloatOrder(float p_value)
{
	volatile float value = p_value;
	return value;
}

#endif // LR2_FLOATORDER_H
