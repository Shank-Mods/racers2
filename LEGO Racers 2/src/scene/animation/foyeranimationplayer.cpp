#include "math/floatround.h"
#include "memory/memoryheap.h"
#include "scene/animation/foyeranimationmaster.h"

struct FoyerAnimationFramePrefix {
	Vector3 m_position;
	Vector3 m_velocity;
};
DECOMP_SIZE_ASSERT(FoyerAnimationFramePrefix, 0x18);

inline static const FoyerAnimationFramePrefix* GetPlayerAnimationFrame(
	const FoyerAnimationMasterEntry* p_track,
	LegoS32 p_frame
)
{
	return (const FoyerAnimationFramePrefix*) (p_track->m_body + p_track->m_frameStride * p_frame);
}

static inline LegoS32 GetPlayerAnimationFrameIndex(LegoFloat p_phase)
{
	LegoS32 frame;
	LegoU16 status;
	// Retail rounds with the current x87 control word and then corrects the
	// rounded integer downward when it lies above the phase.
#if LR2_MSVC_X86_TRICKS
	// clang-format off
	__asm {
		fld p_phase
		fistp frame
		fild frame
		fcomp p_phase
		fnstsw status
	}
	// clang-format on
#else
	// Status bits as fcomp would set them: C0 (0x0100) below, C3 (0x4000)
	// equal, all of C0/C2/C3 when unordered.
	frame = RoundToNearestEvenInt(p_phase);
	status = ((double) frame > p_phase) ? 0 : 0x4100;
#endif
	if ((status & 0x4100) == 0)
	{
		--frame;
	}
	return frame;
}

static LegoBool32 PlayerAnimationEqualOrUnordered(LegoFloat p_first, LegoFloat p_second)
{
	LegoU16 status;
	// VC6 lowers a C++ less-than branch using C0 alone, accepting unordered
	// operands. Inspect C3 directly for the retail equal-or-unordered branch.
#if LR2_MSVC_X86_TRICKS
	// clang-format off
	__asm {
		fld p_first
		fcomp p_second
		fnstsw status
	}
	// clang-format on
#else
	status = (p_first < p_second || p_first > p_second) ? 0 : 0x4000;
#endif
	return (status & 0x4000) != 0;
}

static LegoBool32 CalculatePlayerAnimationAdvance(
	LegoFloat p_frameRate,
	LegoFloat p_rate,
	LegoFloat p_step,
	LegoFloat* p_advance
)
{
	const LegoFloat zero = 0.0f;
	LegoU16 status;
	// Keep the computed advance in x87 precision for the comparison, while
	// storing the float used by the subsequent phase and velocity operations.
#if LR2_MSVC_X86_TRICKS
	// clang-format off
	__asm {
		mov eax, p_advance
		fld p_frameRate
		fmul p_rate
		fmul p_step
		fst dword ptr [eax]
		fcomp zero
		fnstsw status
	}
	// clang-format on
#else
	// The stored advance is rounded to float; the zero test uses the
	// unrounded product, which only differs when the float underflows.
	*p_advance = p_frameRate * p_rate * p_step;
	double exactAdvance = (double) p_frameRate * p_rate * p_step;
	status = (exactAdvance < zero || exactAdvance > zero) ? 0 : 0x4000;
#endif
	return (status & 0x4000) == 0;
}

// STUB: LEGORACERS2 0x004f6840
FoyerAnimationPlayer::FoyerAnimationPlayer(LegoU32 p_skeletonCount)
{
	m_skeletonCount = p_skeletonCount;
	m_state = 0;
	m_track = NULL;
	m_rate = 0.0f;
	m_pose.m_phase = 0.0f;
	m_pose.m_velocity.m_x = 0.0f;
	m_pose.m_velocity.m_y = 0.0f;
	m_pose.m_velocity.m_z = 0.0f;
	MemoryHeap* heap = GetMemoryHeap();
	m_pose.m_quaternions = (Quaternion*) heap->Allocate(p_skeletonCount << 4, "Frame Quat space for animplayer");
}

// FUNCTION: LEGORACERS2 0x004f68a0
FoyerAnimationPlayer::~FoyerAnimationPlayer()
{
	MemoryHeap* heap = GetMemoryHeap();
	heap->Free(m_pose.m_quaternions);
}

// FUNCTION: LEGORACERS2 0x004f68c0
void FoyerAnimationPlayer::Bind(const FoyerAnimationMasterEntry* p_track, LegoFloat p_rate, LegoFloat p_weight)
{
	m_track = p_track;
	m_rate = p_rate;
	m_weight = p_weight;
	m_pose.m_phase = 0.0f;
	m_state = 1;
}

// STUB: LEGORACERS2 0x004f68f0
void FoyerAnimationPlayer::Update(LegoFloat p_step, LegoU32 p_updateQuaternions)
{
	LegoFloat frameCount = m_track->m_frameCountFloat;
	LegoFloat advance;
	if (!CalculatePlayerAnimationAdvance(m_track->m_frameRate, m_rate, p_step, &advance)) {
		return;
	}
	LegoFloat phase = m_pose.m_phase + advance;
	// The original negative-wrap branch also accepts an unordered comparison.
	while (!(phase >= 0.0f)) {
		phase += frameCount;
	}
	while (phase >= frameCount) {
		phase -= frameCount;
	}
	m_pose.m_phase = phase;
	if (PlayerAnimationEqualOrUnordered(m_weight, 0.0f)) {
		return;
	}

	LegoS32 frameIndex = GetPlayerAnimationFrameIndex(phase);
	LegoS32 nextFrameIndex = frameIndex + 1;
	LegoFloat firstWeight = 1.0f - (phase - (LegoFloat) frameIndex);
	if (nextFrameIndex >= m_track->m_frameCount) {
		nextFrameIndex = 0;
	}
	const FoyerAnimationFramePrefix* firstFrame = GetPlayerAnimationFrame(m_track, frameIndex);
	if (nextFrameIndex == frameIndex) {
		if (!(m_track->m_flags & 1)) {
			m_pose.m_position = firstFrame->m_position;
			m_pose.m_velocity.m_x = 0.0f;
			m_pose.m_velocity.m_y = 0.0f;
			m_pose.m_velocity.m_z = 0.0f;
		}
		else {
			m_pose.m_position.m_x = 0.0f;
			m_pose.m_position.m_y = 0.0f;
			m_pose.m_position.m_z = 0.0f;
			m_pose.m_velocity = firstFrame->m_velocity;
			m_pose.m_velocity.m_x *= m_rate;
			m_pose.m_velocity.m_y *= m_rate;
			m_pose.m_velocity.m_z *= m_rate;
		}
		if (p_updateQuaternions != 0) {
			const Quaternion* source = (const Quaternion*) (firstFrame + 1);
			for (LegoS32 i = 0; i < (LegoS32) m_skeletonCount; ++i) {
				m_pose.m_quaternions[i] = source[i];
			}
		}
		return;
	}

	const FoyerAnimationFramePrefix* nextFrame = GetPlayerAnimationFrame(m_track, nextFrameIndex);
	if ((m_track->m_flags & 1) != 0) {
		// Integration starts at the phase already advanced above. This second
		// interval is the retail sequence, including its handling of reverse rates.
		LegoFloat endPhase = phase + advance;
		m_pose.m_position.m_x = 0.0f;
		m_pose.m_position.m_y = 0.0f;
		m_pose.m_position.m_z = 0.0f;
		Vector3 integrated = {0.0f, 0.0f, 0.0f};
		while (phase < endPhase) {
			LegoFloat segment = endPhase - phase;
			if (segment > 1.0f) {
				segment = 1.0f;
			}
			LegoS32 integrationFrame = GetPlayerAnimationFrameIndex(phase);
			LegoFloat untilNextFrame = ((LegoFloat) integrationFrame + 1.0f) - phase;
			if (segment > untilNextFrame) {
				segment = untilNextFrame;
			}
			const Vector3* velocity = &GetPlayerAnimationFrame(m_track, integrationFrame)->m_velocity;
			integrated.m_x += segment * velocity->m_x;
			integrated.m_y += segment * velocity->m_y;
			integrated.m_z += segment * velocity->m_z;
			phase += segment;
			if (phase >= frameCount) {
				phase -= frameCount;
				endPhase -= frameCount;
			}
		}
		LegoFloat velocityScale = m_rate / advance;
		m_pose.m_velocity.m_x = velocityScale * integrated.m_x;
		m_pose.m_velocity.m_y = integrated.m_y * velocityScale;
		m_pose.m_velocity.m_z = integrated.m_z * velocityScale;
	}
	else {
		LegoFloat firstY = firstWeight * firstFrame->m_position.m_y;
		LegoFloat firstZ = firstWeight * firstFrame->m_position.m_z;
		LegoFloat nextWeight = 1.0f - firstWeight;
		m_pose.m_position.m_x = nextWeight * nextFrame->m_position.m_x + firstWeight * firstFrame->m_position.m_x;
		m_pose.m_position.m_y = nextWeight * nextFrame->m_position.m_y + firstY;
		m_pose.m_position.m_z = nextWeight * nextFrame->m_position.m_z + firstZ;
		m_pose.m_velocity.m_x = 0.0f;
		m_pose.m_velocity.m_y = 0.0f;
		m_pose.m_velocity.m_z = 0.0f;
	}

	if (p_updateQuaternions == 0) {
		return;
	}
	const Quaternion* firstQuaternions = (const Quaternion*) (firstFrame + 1);
	const Quaternion* nextQuaternions = (const Quaternion*) (nextFrame + 1);
	// These comparisons mirror the x87 equality bit, which is also set for
	// unordered values in the two direct-copy branches.
	if (PlayerAnimationEqualOrUnordered(firstWeight, 1.0f)) {
		LegoS32 i = 0;
		while (i < (LegoS32) m_skeletonCount) {
			m_pose.m_quaternions[i] = firstQuaternions[i];
			++i;
		}
	}
	else if (PlayerAnimationEqualOrUnordered(firstWeight, 0.0f)) {
		LegoS32 j = 0;
		while (j < (LegoS32) m_skeletonCount) {
			m_pose.m_quaternions[j] = nextQuaternions[j];
			j += 1;
		}
	}
	else {
		for (LegoS32 k = 0; k < (LegoS32) m_skeletonCount; ++k) {
			m_pose.m_quaternions[k].Interpolate(&firstQuaternions[k], &nextQuaternions[k], firstWeight);
		}
	}
}

// Retail: mov dword ptr [ecx + 0x14], 0 ; ret
// FUNCTION: LEGORACERS2 0x004f6dc0
void __fastcall FUN_004f6dc0(void* p_this, void*)
{
	*(LegoU32*) ((LegoU8*) p_this + 0x14) = 0;
}
