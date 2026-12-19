#pragma once

#include "CoreMinimal.h"

/** Shared constants and data tables. Units are centimetres and seconds; +X/+Y is the ring floor, +Z is up. */
namespace EL
{
	constexpr float RingHalf = 300.f;   // ropes are at +-RingHalf
	constexpr float RoundTime = 60.f;
	constexpr float Inside = RingHalf - 38.f;

	inline FLinearColor Hex(uint32 H, float A = 1.f)
	{
		FLinearColor C(FColor((H >> 16) & 255, (H >> 8) & 255, H & 255));
		C.A = A;
		return C;
	}
	inline FColor HexS(uint32 H, uint8 A = 255) { return FColor((H >> 16) & 255, (H >> 8) & 255, H & 255, A); }
}

struct FELLook
{
	uint32 Skin, Shorts, Trim, Glove, Band, Mong, Hair, Ankle;
	bool bTattoo = false;
	/** Non-zero: the traditional kit. Rope mongkhon and prajioud, hand wraps instead of gloves,
	 *  shorts with side panels of this colour and gold lettering, and a short spiky haircut. */
	uint32 Panel = 0;
	/** A sculpted fighter model, which brings its own face, hair, kit and wraps: 0 none (the mannequin with
	 *  the gear built in code), 1 the player's (SKM_Warrior), 2 the rival's (Rival). */
	uint8 Model = 0;
};

struct FELDiff
{
	const TCHAR* Label;
	const TCHAR* Name;
	float React, Aggr, Blk, Think0, Think1, Dmg, Spd;
};

enum class EMove : uint8 { None, Jab, Cross, Kick, Teep, Knee, Elbow, KickL }; // Kick: rear (right) roundhouse, KickL: lead (left)

/** One strike. D: total time, H: time of impact, R: reach between fighter centres. */
struct FELMove
{
	EMove Id;
	float D, H, R, Dmg, Cost, Stun, Push, Lunge;
	bool bHead;
	FName Tip;
};

namespace EL
{
	const FELLook& PlayerLook();
	const FELLook& CpuLook(int32 Diff);
	const FELDiff& Diff(int32 I);
	const FELMove& Move(EMove M);
}
