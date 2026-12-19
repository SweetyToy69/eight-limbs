#include "ELTypes.h"

namespace EL
{
	// The player: navy shorts with red side panels and gold lettering, rope headband and armbands, hand and ankle wraps.
	static const FELLook GPlayer = { 0xc4875c, 0x1b2a72, 0xe9b23a, 0xc2ad86, 0xa88a5c, 0xa88a5c, 0x120e0b, 0xc2ad86, false, 0xb3141e, 1 };
	static const FELLook GCpu[3] =
	{
		{ 0xb27b54, 0x2a63d8, 0xffffff, 0x1d4fc4, 0xffffff, 0x2a63d8, 0x1e1712, 0xf2efe8, false, 0, 2 },
		{ 0x96633f, 0x1d45b0, 0xf4b52a, 0x1d4fc4, 0xf4b52a, 0x1d45b0, 0x0f0c0a, 0x1d45b0, false, 0, 2 },
		{ 0x80522f, 0x141414, 0xf4b52a, 0x1d4fc4, 0xd7192f, 0xf4b52a, 0x4a3526, 0x141414, true, 0, 2 },
	};
	static const FELDiff GDiff[3] =
	{
		{ TEXT("Novice"),   TEXT("Lek the rookie"), .50f, .30f, .20f, .50f, 1.0f, .75f, .85f },
		{ TEXT("Fighter"),  TEXT("Kraisorn"),       .30f, .50f, .45f, .30f, .70f, 1.0f, 1.0f },
		{ TEXT("Champion"), TEXT("Iron Shin Phet"), .17f, .72f, .68f, .18f, .45f, 1.15f, 1.1f },
	};

	// Ranges are centre-to-centre distances in cm for 180 cm tall fighters.
	static const FELMove GMoves[] =
	{
		{ EMove::None,  0, 0, 0, 0, 0, 0, 0, 0, false, NAME_None },
		{ EMove::Jab,   .34f, .13f,  96.f,  4.f,  4.f, .22f,  9.f,  9.f, true,  TEXT("lg") },
		{ EMove::Cross, .42f, .17f,  98.f,  7.f,  7.f, .30f, 15.f, 13.f, true,  TEXT("rg") },
		{ EMove::Kick,  .78f, .36f, 118.f, 13.f, 15.f, .45f, 26.f,  7.f, false, TEXT("rs") },
		{ EMove::Teep,  .62f, .27f, 122.f,  5.f,  9.f, .30f, 120.f, 0.f, false, TEXT("lf") },
		{ EMove::Knee,  .58f, .26f,  76.f, 11.f, 12.f, .40f, 22.f, 18.f, false, TEXT("rk") },
		{ EMove::Elbow, .50f, .21f,  74.f, 12.f, 11.f, .42f, 18.f, 18.f, true,  TEXT("re") },
		{ EMove::KickL, .60f, .27f, 112.f,  9.f, 10.f, .34f, 18.f,  9.f, false, TEXT("ls") },
	};

	const FELLook& PlayerLook() { return GPlayer; }
	const FELLook& CpuLook(int32 D) { return GCpu[FMath::Clamp(D, 0, 2)]; }
	const FELDiff& Diff(int32 I) { return GDiff[FMath::Clamp(I, 0, 2)]; }
	const FELMove& Move(EMove M) { return GMoves[(int32)M]; }
}
