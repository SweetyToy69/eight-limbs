#include "ELGame.h"

#include "Animation/AnimSequence.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "CanvasItem.h"
#include "Components/AudioComponent.h"
#include "ELArena.h"
#include "ELMesh.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Engine/GameViewportClient.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Fonts/CompositeFont.h"
#include "ELText.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Materials/MaterialInterface.h"
#include "Misc/CommandLine.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/Paths.h"
#include "Rendering/SlateRenderer.h"
#include "SceneView.h"
#include "Sound/SoundBase.h"
#include "Styling/CoreStyle.h"
#include "UnrealClient.h"

namespace
{
	enum ESnd { SndHitL, SndHitH, SndBlock, SndWhoosh, SndBell, SndCrowd, SndMusic };

	const FLinearColor Gold = EL::Hex(0xf4b52a), Red = EL::Hex(0xd7192f), Ink = EL::Hex(0xfff6e8), Muted = EL::Hex(0xbfae98);
	const TCHAR* PrefSection = TEXT("EightLimbs");

	template <typename T>
	T* Load(const TCHAR* Path)
	{
		T* O = LoadObject<T>(nullptr, Path);
		if (!O) UE_LOG(LogTemp, Error, TEXT("[EightLimbs] Missing asset %s"), Path);
		return O;
	}

	float Wrap(float A) { return FMath::Atan2(FMath::Sin(A), FMath::Cos(A)); }
}

// ================================================================== setup

AELGame::AELGame()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PrePhysics;
	DefaultPawnClass = nullptr;
	HUDClass = AELHUD::StaticClass();
	PlayerControllerClass = AELPlayerController::StaticClass();
}

void AELGame::LoadAssets()
{
	FA.Mesh = Load<USkeletalMesh>(TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple"));
	FA.FighterMat = Load<UMaterialInterface>(TEXT("/Game/EL/M_Fighter.M_Fighter"));
	FA.Warrior = Load<USkeletalMesh>(TEXT("/Game/Fighter/SKM_Warrior.SKM_Warrior"));
	FA.Rival = Load<USkeletalMesh>(TEXT("/Game/Fighter/Rival/Rival/SkeletalMeshes/Rival.Rival"));
	FA.SolidMat = Load<UMaterialInterface>(TEXT("/Game/EL/M_Solid.M_Solid"));
	FA.Idle = Load<UAnimSequence>(TEXT("/Game/Characters/Mannequins/Anims/Unarmed/MM_Idle.MM_Idle"));
	const TCHAR* Walks[8] = { TEXT("Fwd"), TEXT("Fwd_Right"), TEXT("Right"), TEXT("Bwd_Right"), TEXT("Bwd"), TEXT("Bwd_Left"), TEXT("Left"), TEXT("Fwd_Left") };
	for (const TCHAR* W : Walks)
	{
		const FString P = FString::Printf(TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Walk/MF_Unarmed_Walk_%s.MF_Unarmed_Walk_%s"), W, W);
		FA.Walk.Add(Load<UAnimSequence>(*P));
	}
	FA.Death.Add(Load<UAnimSequence>(TEXT("/Game/Characters/Mannequins/Anims/Death/MM_Death_Front_01.MM_Death_Front_01")));
	FA.Death.Add(Load<UAnimSequence>(TEXT("/Game/Characters/Mannequins/Anims/Death/MM_Death_Front_02.MM_Death_Front_02")));
	Keep.Add(FA.Mesh); Keep.Add(FA.FighterMat); Keep.Add(FA.SolidMat); Keep.Add(FA.Idle);
	for (UAnimSequence* S : FA.Walk) Keep.Add(S);
	for (UAnimSequence* S : FA.Death) Keep.Add(S);

	const TCHAR* Snd[7] = { TEXT("S_HitLight"), TEXT("S_HitHeavy"), TEXT("S_Block"), TEXT("S_Whoosh"), TEXT("S_Bell"), TEXT("S_Crowd"), TEXT("S_Music") };
	for (const TCHAR* S : Snd)
		Sounds.Add(Load<USoundBase>(*FString::Printf(TEXT("/Game/Audio/%s.%s"), S, S)));

	TLogo = Load<UTexture2D>(TEXT("/Game/EL/T_Logo.T_Logo"));

	const FString FontDir = FPaths::ProjectContentDir() / TEXT("Fonts");
	// Canvas text only renders through a UFont object, so wrap each TTF in a transient runtime-cached UFont.
	auto MakeFont = [&](const TCHAR* Name, const TCHAR* File)
	{
		UFont* F = NewObject<UFont>(this, FName(Name), RF_Transient);
		F->FontCacheType = EFontCacheType::Runtime;
		F->LegacyFontSize = 24;
		FTypeface& TF = F->GetMutableInternalCompositeFont().DefaultTypeface;
		TF.Fonts.Reset();
		TF.AppendFont(TEXT("Regular"), FontDir / File, EFontHinting::Default, EFontLoadingPolicy::LazyLoad);
		// Thai letters come from Noto Sans Thai (Anton and Barlow have none)
		FCompositeSubFont& Thai = F->GetMutableInternalCompositeFont().SubTypefaces.AddDefaulted_GetRef();
		Thai.CharacterRanges.Add(FInt32Range(0x0E00, 0x0E80));
		Thai.Typeface.AppendFont(TEXT("Regular"), FontDir / TEXT("NotoSansThai-Regular.ttf"), EFontHinting::Default, EFontLoadingPolicy::LazyLoad);
		return F;
	};
	AntonF = MakeFont(TEXT("Anton"), TEXT("Anton.ttf"));
	BarlowF = MakeFont(TEXT("Barlow"), TEXT("Barlow.ttf"));

	TWhite = ELTex::White(); TDisc = ELTex::UiDisc(128); TRing = ELTex::UiRing(128, 4.f); TRound = ELTex::UiRound(64, 22.f);
	TFadeH = ELTex::UiFade(0x0e0907, .95f, 0.f, false); TFadeV = ELTex::UiFade(0x0e0907, 0.f, .97f, true);
	UiTex = { TWhite, TDisc, TRing, TRound, TFadeH, TFadeV };
}

void AELGame::BeginPlay()
{
	Super::BeginPlay();
	UKismetSystemLibrary::ControlScreensaver(false);
	LoadAssets();
	LoadPrefs();

	UWorld* W = GetWorld();
	FActorSpawnParameters SP;
	SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	FELArenaAssets AA;
	AA.Solid = FA.SolidMat;
	AA.Add = Load<UMaterialInterface>(TEXT("/Game/EL/M_Add.M_Add"));
	AA.Unlit = Load<UMaterialInterface>(TEXT("/Game/EL/M_Unlit.M_Unlit"));
	AA.Cube = Load<UStaticMesh>(TEXT("/Engine/BasicShapes/Cube.Cube"));
	AA.Sphere = Load<UStaticMesh>(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	Keep.Add(AA.Add); Keep.Add(AA.Unlit); Keep.Add(AA.Cube); Keep.Add(AA.Sphere);
	Arena = W->SpawnActor<AELArena>(AELArena::StaticClass(), FTransform::Identity, SP);
	Arena->Build(AA);
	FX = W->SpawnActor<AELFX>(AELFX::StaticClass(), FTransform::Identity, SP);
	FX->Build(AA.Add, AA.Sphere);

	Cam = W->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), FTransform(CamPos), SP);
	UCameraComponent* CC = Cam->GetCameraComponent();
	CC->SetFieldOfView(76.f);
	CC->bConstrainAspectRatio = false;
	CC->bOverrideAspectRatioAxisConstraint = true;
	CC->AspectRatioAxisConstraint = AspectRatio_MaintainYFOV;
	CC->SetAspectRatio(16.f / 9.f);
	FPostProcessSettings& PP = CC->PostProcessSettings;
	PP.bOverride_AutoExposureMethod = true; PP.AutoExposureMethod = AEM_Manual;
	PP.bOverride_AutoExposureApplyPhysicalCameraExposure = true; PP.AutoExposureApplyPhysicalCameraExposure = false;
	PP.bOverride_AutoExposureBias = true; PP.AutoExposureBias = 0.f;
	PP.bOverride_BloomIntensity = true; PP.BloomIntensity = .45f;
	PP.bOverride_VignetteIntensity = true; PP.VignetteIntensity = .45f;
	PP.bOverride_ColorSaturation = true; PP.ColorSaturation = FVector4(1.05f, 1.05f, 1.05f, 1.f);
	PP.bOverride_SceneFringeIntensity = true; PP.SceneFringeIntensity = 0.f;
	CC->PostProcessBlendWeight = 1.f;

	P1 = W->SpawnActor<AELFighter>(AELFighter::StaticClass(), FTransform::Identity, SP);
	P1->Init(EL::PlayerLook(), true, FA);
	SetCpu(Diff);
	PlaceFighters();

	if (Sounds[SndCrowd])
	{
		CrowdAC = UGameplayStatics::SpawnSound2D(this, Sounds[SndCrowd], .15f, 1.f, 0.f, nullptr, false, false);
	}
	if (Sounds[SndMusic])
	{
		MusicAC = UGameplayStatics::CreateSound2D(this, Sounds[SndMusic], .45f, 1.f, 0.f, nullptr, false, false);
	}

	if (APlayerController* C = PC()) C->SetViewTarget(Cam);

	FString Dir;
	if (FParse::Value(FCommandLine::Get(), TEXT("autotest="), Dir)) TestDir = Dir;
#if PLATFORM_ANDROID || PLATFORM_IOS
	bTouchUI = true;
#else
	bTouchUI = true; // the on-screen controls also work with a mouse
#endif
	UE_LOG(LogTemp, Display, TEXT("[EightLimbs] Ready"));
}

void AELGame::LoadPrefs()
{
	GConfig->GetInt(PrefSection, TEXT("Diff"), Diff, GGameUserSettingsIni);
	Diff = FMath::Clamp(Diff, 0, 2);
	int32 S = 1;
	GConfig->GetInt(PrefSection, TEXT("Sound"), S, GGameUserSettingsIni);
	bSound = S != 0;
	GConfig->GetInt(PrefSection, TEXT("W"), RecW, GGameUserSettingsIni);
	GConfig->GetInt(PrefSection, TEXT("L"), RecL, GGameUserSettingsIni);
	GConfig->GetInt(PrefSection, TEXT("D"), RecD, GGameUserSettingsIni);
	GConfig->GetInt(PrefSection, TEXT("Lang"), EL::Lang, GGameUserSettingsIni);
	if (FParse::Param(FCommandLine::Get(), TEXT("thai"))) EL::Lang = 1;
	EL::Lang = FMath::Clamp(EL::Lang, 0, 1);
}

void AELGame::SavePrefs()
{
	GConfig->SetInt(PrefSection, TEXT("Diff"), Diff, GGameUserSettingsIni);
	GConfig->SetInt(PrefSection, TEXT("Sound"), bSound ? 1 : 0, GGameUserSettingsIni);
	GConfig->SetInt(PrefSection, TEXT("W"), RecW, GGameUserSettingsIni);
	GConfig->SetInt(PrefSection, TEXT("L"), RecL, GGameUserSettingsIni);
	GConfig->SetInt(PrefSection, TEXT("D"), RecD, GGameUserSettingsIni);
	if (!FParse::Param(FCommandLine::Get(), TEXT("thai"))) // -thai (for tests) shows Thai without saving it
		GConfig->SetInt(PrefSection, TEXT("Lang"), EL::Lang, GGameUserSettingsIni);
	GConfig->Flush(false, GGameUserSettingsIni);
}

void AELGame::SetCpu(int32 D)
{
	if (CpuBuilt == D && P2) return;
	if (P2) P2->Destroy();
	FActorSpawnParameters SP;
	SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	P2 = GetWorld()->SpawnActor<AELFighter>(AELFighter::StaticClass(), FTransform::Identity, SP);
	P2->Init(EL::CpuLook(D), false, FA);
	CpuBuilt = D;
	PlaceFighters();
}

void AELGame::PlaceFighters()
{
	if (!P1 || !P2) return;
	P1->P = FVector2D(-110.f, 0.f); P2->P = FVector2D(110.f, 0.f);
	P1->Face = 0.f; P2->Face = PI;
	for (AELFighter* F : { P1.Get(), P2.Get() })
	{
		F->ResetState();
		F->Place();
	}
}

APlayerController* AELGame::PC() const { return GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr; }

void AELGame::PlaySfx(int32 S, float Vol)
{
	if (bSound && Sounds.IsValidIndex(S) && Sounds[S]) UGameplayStatics::PlaySound2D(this, Sounds[S], Vol);
}

void AELGame::After(float Delay, TFunction<void()> Fn) { Scheduled.Add(TPair<float, TFunction<void()>>(RealT + Delay, MoveTemp(Fn))); }

// ================================================================== moves

void AELGame::StartMove(AELFighter* F, EMove Id)
{
	const FELMove& M = EL::Move(Id);
	F->Mv = Id; F->MT = 0.f; F->bDone = false; F->St = FMath::Max(0.f, F->St - M.Cost); F->Thrown++;
	PlaySfx(SndWhoosh, (Id == EMove::Kick || Id == EMove::KickL || Id == EMove::Teep) ? .9f : .55f);
}

bool AELGame::TryAct(AELFighter* F, EAct A)
{
	if (F->bKO || F->Stun > 0.f || F->Mv != EMove::None) return false;
	EMove M = EMove::None;
	switch (A)
	{
	case EAct::Punch:
		F->PunchN = Clock - F->LastPunch < .7f ? F->PunchN + 1 : 0;
		M = F->PunchN % 2 == 1 ? EMove::Cross : EMove::Jab;
		F->LastPunch = Clock;
		break;
	case EAct::Kick: M = EMove::Kick; break;
	case EAct::KickL: M = EMove::KickL; break;
	case EAct::Teep: M = EMove::Teep; break;
	case EAct::Knee: M = EMove::Knee; break;
	case EAct::Elbow: M = EMove::Elbow; break;
	default: return false;
	}
	StartMove(F, M);
	return true;
}

void AELGame::Resolve(AELFighter* F, AELFighter* O, const FELMove& M, float Dist, const FVector2D& U)
{
	if (O->bKO || Dist > M.R + 4.f) return;
	const FVector Tip = F->TipLocation(M.Tip);
	if (O->bBlock && O->St > 0.f)
	{
		O->Hp = FMath::Max(1.f, O->Hp - M.Dmg * .12f);
		O->St = FMath::Max(0.f, O->St - M.Dmg * 1.3f);
		O->Knock += U * M.Push * 1.6f;
		O->HitT = .14f; O->HitKind = 2;
		FX->Burst(Tip, 8, FLinearColor(.7f, .85f, 1.f), 2.2f);
		PlaySfx(SndBlock, .8f);
		ShakeA = FMath::Max(ShakeA, 2.f);
		return;
	}
	const bool bCounter = O->Mv != EMove::None;
	const float Dmg = M.Dmg * (bCounter ? 1.35f : 1.f) * (F->St < 12.f ? .6f : 1.f) * (F->bPlayer ? 1.f : EL::Diff(Diff).Dmg) * FMath::FRandRange(.9f, 1.1f);
	O->Hp -= Dmg; O->Mv = EMove::None; O->Stun = M.Stun * (bCounter ? 1.3f : 1.f); O->HitT = .32f;
	O->HitKind = M.bHead ? 0 : 1; O->HitSide = FMath::RandBool() ? 1.f : -1.f;
	O->Knock += U * M.Push * 3.f; O->St = FMath::Max(0.f, O->St - Dmg * .4f);
	F->Combo = Clock - F->LastHit < 1.1f ? F->Combo + 1 : 1; F->LastHit = Clock; F->Best = FMath::Max(F->Best, F->Combo); F->Landed++; F->Dmg += Dmg;
	const bool bBig = M.Dmg > 9.f;
	FX->Burst(Tip, bBig ? 28 : 14, bBig ? FLinearColor(1.f, .6f, .2f) : FLinearColor(1.f, .85f, .5f), bBig ? 4.2f : 3.f);
	FX->Flash(Tip, bBig ? 1.1f : .7f);
	if (bBig)
	{
		FX->Burst(Tip, 10, FLinearColor(.7f, .85f, 1.f), 2.5f);
		for (int32 I = 0; I < 4; ++I) CrowdFlash();
	}
	PlaySfx(bBig ? SndHitH : SndHitL, bBig ? 1.f : .8f);
	ShakeA = FMath::Max(ShakeA, bBig ? 9.f : 4.f);
	Hitstop = bBig ? .085f : .045f;
	Cheer += M.Dmg / 22.f;
	if (F->bPlayer)
	{
		if (bCounter) Pop(EL::Tr(TEXT("Counter")));
		else if (F->Combo >= 3) Pop(EL::Trf(TEXT("{0} hit combo"), { F->Combo }));
	}
	if (O->Hp <= 0.f) { O->Hp = 0.f; DoKO(O, F); }
}

void AELGame::CrowdFlash()
{
	if (FX && Arena) FX->Flash(Arena->RandomSeat(), FMath::FRandRange(.5f, .9f), .12f);
}

void AELGame::Upd(AELFighter* F, AELFighter* O, const FELInput& In, float Dt)
{
	const FVector2D Start = F->P;
	const FVector2D D = O->P - F->P;
	const float Dist = FMath::Max(.1f, (float)D.Size());
	const FVector2D U = D / Dist;
	if (F->bKO)
	{
		F->KOT += Dt; F->Vel = FVector2D::ZeroVector;
		// The death clip throws the body up to ~1.2 m from where it stood: slide the fighter inward so
		// head, hands and feet stay inside the ropes and they slump against them instead of falling through.
		F->P -= F->Overhang(EL::RingHalf - 24.f) * FMath::Min(1.f, Dt * 15.f);
		return;
	}
	const float Df = Wrap(FMath::Atan2(U.Y, U.X) - F->Face);
	F->Face += Df * FMath::Min(1.f, Dt * 14.f);
	F->Stun = FMath::Max(0.f, F->Stun - Dt);
	F->HitT = FMath::Max(0.f, F->HitT - Dt);
	if (F->Mv != EMove::None)
	{
		const FELMove& M = EL::Move(F->Mv);
		F->MT += Dt;
		if (F->MT < M.H && Dist > 58.f) F->P += U * (M.Lunge * Dt / M.H);
		if (!F->bDone && F->MT >= M.H) { F->bDone = true; Resolve(F, O, M, Dist, U); }
		if (F->MT >= M.D) F->Mv = EMove::None;
	}
	if (F->Mv == EMove::None && F->Stun <= 0.f && F->Buf != EAct::None && Clock - F->BufT < .35f && State == EGState::Fight)
	{
		const EAct A = F->Buf;
		F->Buf = EAct::None;
		TryAct(F, A);
	}
	F->bBlock = In.bBlock && F->Mv == EMove::None && F->Stun <= 0.f && !F->bWin;
	if (F->Mv == EMove::None) F->St = FMath::Min(100.f, F->St + Dt * (F->bBlock ? 6.f : 13.f));
	if (F->Mv == EMove::None && F->Stun <= 0.f && State == EGState::Fight)
	{
		const float BS = (F->bBlock ? 75.f : 155.f) * (F->bPlayer ? 1.f : EL::Diff(Diff).Spd);
		float FX2 = In.MX;
		const float SY = In.MY;
		if (FX2 > 0.f && Dist < 62.f) FX2 = 0.f;
		const FVector2D Perp(U.Y, -U.X); // +MY steps away from the camera
		F->P += (U * FX2 + Perp * SY) * BS * Dt;
	}
	F->P += F->Knock * Dt;
	F->Knock *= FMath::Exp(-Dt * 6.f);
	const float L = EL::Inside;
	F->P.X = FMath::Clamp(F->P.X, -L, L);
	F->P.Y = FMath::Clamp(F->P.Y, -L, L);
	if (Dt > 0.f)
	{
		const FVector2D V = (F->P - Start) / Dt;
		F->Vel += (V - F->Vel) * FMath::Min(1.f, Dt * 12.f);
	}
}

void AELGame::Separate()
{
	FVector2D D = P2->P - P1->P;
	float L = (float)D.Size();
	const float Min = 62.f; // Manny's chest + guard depth: closer than this and the bodies intersect
	if (L < Min)
	{
		if (L < 1e-3f) { D = FVector2D(1.f, 0.f); L = 1.f; }
		const float P = (Min - L) * .5f;
		P1->P -= D / L * P;
		P2->P += D / L * P;
	}
	const float In = EL::Inside;
	for (AELFighter* F : { P1.Get(), P2.Get() })
	{
		F->P.X = FMath::Clamp(F->P.X, -In, In);
		F->P.Y = FMath::Clamp(F->P.Y, -In, In);
	}
}

// ================================================================== CPU

void AELGame::Brain(AELFighter* C, AELFighter* P, float Dt)
{
	const FELDiff& D = EL::Diff(Diff);
	const float Dist = (float)(P->P - C->P).Size();
	if (P->Mv != EMove::None && P->MT < .1f && AiSeen != P->Thrown)
	{
		AiSeen = P->Thrown;
		if (FMath::FRand() < D.Blk) { AiBFrom = Clock + D.React * .6f; AiBTo = AiBFrom + .5f; }
		else if (C->Mv == EMove::None && FMath::FRand() < D.Aggr * .35f) { AiAct = Dist < 80.f ? EMove::Knee : EMove::Jab; AiActAt = Clock + D.React; }
	}
	AiInp.bBlock = Clock >= AiBFrom && Clock < AiBTo;
	AiT -= Dt;
	if (AiT <= 0.f)
	{
		AiT = FMath::FRandRange(D.Think0, D.Think1);
		const bool bLow = C->St < 25.f;
		AiWant = bLow ? 170.f : (FMath::FRand() < .5f ? 78.f : 102.f);
		AiStrafe = FMath::FRand() < .5f ? 0.f : (FMath::FRand() < .5f ? -.7f : .7f);
		if (!bLow && AiAct == EMove::None && FMath::FRand() < D.Aggr)
		{
			TArray<EMove> O;
			if (Dist < 80.f) O = { EMove::Knee, EMove::Elbow, EMove::Jab, EMove::Cross, EMove::Knee };
			else if (Dist < 102.f) O = { EMove::Jab, EMove::Cross, EMove::Kick, EMove::Jab, EMove::KickL, EMove::Teep, EMove::Cross };
			else if (Dist < 124.f) O = { EMove::Kick, EMove::Teep };
			if (O.Num()) { AiAct = O[FMath::RandRange(0, O.Num() - 1)]; AiActAt = Clock + .05f; }
		}
		if (P->Stun > 0.f && Dist < 105.f && AiAct == EMove::None && FMath::FRand() < D.Aggr + .2f) { AiAct = Dist < 80.f ? EMove::Elbow : EMove::Cross; AiActAt = Clock; }
	}
	if (AiAct != EMove::None && Clock >= AiActAt && !AiInp.bBlock)
	{
		if (C->Mv == EMove::None && C->Stun <= 0.f)
		{
			const EMove A = AiAct;
			AiAct = EMove::None;
			StartMove(C, A);
			if (A == EMove::Jab && FMath::FRand() < D.Aggr) { AiAct = EMove::Cross; AiActAt = Clock + .3f; }
			else if (A == EMove::Cross && FMath::FRand() < D.Aggr * .6f) { AiAct = Dist < 85.f ? EMove::Knee : EMove::Kick; AiActAt = Clock + .38f; }
		}
		else if (Clock - AiActAt > .8f) AiAct = EMove::None;
	}
	const float DD = Dist - AiWant;
	AiInp.MX = AiInp.bBlock ? 0.f : FMath::Abs(DD) > 10.f ? FMath::Sign(DD) * FMath::Min(1.f, FMath::Abs(DD) / 40.f) : 0.f;
	AiInp.MY = AiStrafe;
}

// ================================================================== flow

void AELGame::NewMatch()
{
	SetCpu(Diff);
	RoundNo = 1; Wins[0] = Wins[1] = 0;
	for (AELFighter* F : { P1.Get(), P2.Get() })
	{
		F->Hp = F->Lag = 100.f; F->Landed = F->Thrown = F->Best = 0; F->Dmg = 0.f; F->Combo = 0;
	}
	bShowHelp = false;
	StartRound();
}

void AELGame::StartRound()
{
	PlaceFighters();
	if (RoundNo > 1)
		for (AELFighter* F : { P1.Get(), P2.Get() }) { F->Hp = FMath::Min(100.f, F->Hp + 25.f); F->Lag = F->Hp; }
	Timer = EL::RoundTime; State = EGState::Intro; StT = 0.f;
	Banner(EL::Trf(TEXT("Round {0}"), { RoundNo }));
	if (MusicAC)
	{
		// the rock track drives a little harder each round, without changing key noticeably
		MusicAC->SetPitchMultiplier(1.f + (RoundNo - 1) * .03f);
		MusicAC->SetVolumeMultiplier(bSound ? .45f : 0.f);
		if (!MusicAC->IsPlaying()) MusicAC->Play();
		MusicAC->SetPaused(false);
	}
}

void AELGame::EndRound()
{
	State = EGState::RoundEnd; StT = 0.f;
	const float D = P1->Hp - P2->Hp;
	if (FMath::Abs(D) < 1.f) Banner(EL::Tr(TEXT("Even round")));
	else if (D > 0.f) { Wins[0]++; Banner(EL::Tr(TEXT("Your round"))); }
	else { Wins[1]++; Banner(EL::Tr(TEXT("Blue round"))); }
	PlaySfx(SndBell, 1.f);
}

void AELGame::DoKO(AELFighter* O, AELFighter* F)
{
	State = EGState::KO; StT = 0.f; O->bKO = true; O->KOT = 0.f; O->KOAnim = FMath::RandRange(0, 1); O->Mv = EMove::None;
	KOBy = F; Slow = .3f; SlowT = 1.1f; Cheer = 3.f;
	Banner(EL::Tr(TEXT("KO!")), true);
	for (int32 I = 0; I < 3; ++I) After(I * .32f, [this]() { PlaySfx(SndBell, 1.f); });
	for (int32 I = 0; I < 10; ++I) After(I * .09f, [this]() { CrowdFlash(); });
}

void AELGame::Finish(bool bKO)
{
	State = EGState::Over; StT = 0.f;
	if (MusicAC) MusicAC->Stop();
	int32 Win;
	if (bKO) Win = KOBy == P1 ? 1 : -1;
	else
	{
		Win = FMath::Sign(Wins[0] - Wins[1]);
		if (Win == 0) Win = (int32)FMath::Sign(FMath::RoundToFloat(P1->Dmg - P2->Dmg));
	}
	if (Win > 0) P1->bWin = true; else if (Win < 0) P2->bWin = true;
	if (Win > 0) RecW++; else if (Win < 0) RecL++; else RecD++;
	SavePrefs();
	ResultTitle = EL::Tr(Win > 0 ? TEXT("You win") : Win < 0 ? TEXT("You lose") : TEXT("Draw"));
	bResultLose = Win < 0;
	ResultLine = bKO
		? EL::Trf(Win > 0 ? TEXT("Knockout in round {0} against {1}.") : TEXT("Knocked out in round {0} against {1}."), { RoundNo, EL::Tr(EL::Diff(Diff).Name) })
		: EL::Trf(TEXT("Decision after {0} rounds, rounds won {1} to {2}."), { RoundNo, Wins[0], Wins[1] });
	OverShowAt = Clock + 1.4f;
}

void AELGame::Flow(float Dt)
{
	if (State == EGState::Intro)
	{
		if (StT > 1.3f && StT - Dt <= 1.3f) { Banner(EL::Tr(TEXT("Fight!"))); PlaySfx(SndBell, 1.f); }
		if (StT > 1.6f) State = EGState::Fight;
	}
	else if (State == EGState::Fight)
	{
		Timer -= Dt;
		if (Timer <= 0.f) { Timer = 0.f; EndRound(); }
	}
	else if (State == EGState::RoundEnd && StT > 2.6f)
	{
		if (RoundNo >= 3 || Wins[0] >= 2 || Wins[1] >= 2) Finish(false);
		else { RoundNo++; StartRound(); }
	}
	else if (State == EGState::KO && StT > 3.4f) Finish(true);
}

void AELGame::Pause()
{
	if (State == EGState::Paused || !InFight()) return;
	PrevState = State; State = EGState::Paused;
	if (MusicAC) MusicAC->SetPaused(true);
}

void AELGame::Resume()
{
	if (State != EGState::Paused) return;
	State = PrevState;
	if (MusicAC) MusicAC->SetPaused(false);
}

void AELGame::ToMenu()
{
	State = EGState::Menu;
	if (MusicAC) MusicAC->Stop();
	PlaceFighters();
	for (AELFighter* F : { P1.Get(), P2.Get() }) { F->Hp = F->Lag = 100.f; }
}

void AELGame::ToggleSound()
{
	bSound = !bSound;
	if (MusicAC) MusicAC->SetVolumeMultiplier(bSound ? .45f : 0.f);
	SavePrefs();
}

// ================================================================== loop

void AELGame::Tick(float RawDt)
{
	Super::Tick(RawDt);
	if (!P1 || !P2) return;
	const float Dt = FMath::Min(.05f, RawDt);
	RealT += Dt;
	for (int32 I = Scheduled.Num() - 1; I >= 0; --I)
		if (RealT >= Scheduled[I].Key)
		{
			TFunction<void()> Fn = MoveTemp(Scheduled[I].Value);
			Scheduled.RemoveAt(I);
			Fn();
		}

	ReadPointers();
	HandleKeys();
	if (!TestDir.IsEmpty()) AutoTest(Dt);

	if (State == EGState::Paused)
	{
		P1->UpdatePose(Clock, 0.f, 0.f, P2); P2->UpdatePose(Clock, 0.f, 0.f, P1);
		UpdateCamera(Dt);
		return;
	}
	Clock += Dt; StT += Dt;
	if (SlowT > 0.f) { SlowT -= Dt; if (SlowT <= 0.f) Slow = 1.f; }
	float G = Dt * Slow;
	if (Hitstop > 0.f) { Hitstop -= Dt; G = 0.f; }
	Flow(Dt);
	HandleFightPointers();

	P1->bMenuPose = P2->bMenuPose = State == EGState::Menu;
	if (State == EGState::Fight)
	{
		float MX = 0.f, MY = 0.f;
		if (APlayerController* C = PC())
		{
			if (C->IsInputKeyDown(EKeys::D) || C->IsInputKeyDown(EKeys::Right)) MX += 1.f;
			if (C->IsInputKeyDown(EKeys::A) || C->IsInputKeyDown(EKeys::Left)) MX -= 1.f;
			if (C->IsInputKeyDown(EKeys::W) || C->IsInputKeyDown(EKeys::Up)) MY += 1.f;
			if (C->IsInputKeyDown(EKeys::S) || C->IsInputKeyDown(EKeys::Down)) MY -= 1.f;
			Inp.bBlock = C->IsInputKeyDown(EKeys::SpaceBar) || C->IsInputKeyDown(EKeys::LeftShift) || bBtnBlock;
		}
		else Inp.bBlock = bBtnBlock;
		if (TestDir.IsEmpty())
		{
			Inp.MX = FMath::Clamp(MX + JoyX, -1.f, 1.f);
			Inp.MY = FMath::Clamp(MY + JoyY, -1.f, 1.f);
		}
		Brain(P2, P1, G);
		Upd(P1, P2, Inp, G);
		Upd(P2, P1, AiInp, G);
		Separate();
	}
	else if (State != EGState::Menu)
	{
		Upd(P1, P2, NoIn, G); Upd(P2, P1, NoIn, G); Separate();
	}
	else
	{
		const float A = FMath::Atan2(P2->P.Y - P1->P.Y, P2->P.X - P1->P.X);
		P1->Face = A; P2->Face = A + PI;
		P1->Vel = P2->Vel = FVector2D::ZeroVector;
	}
	const float Rate = G > 0.f ? Slow : 0.f;
	for (AELFighter* F : { P1.Get(), P2.Get() })
	{
		F->Place();
		const float Wet = State == EGState::Menu ? .15f
			: FMath::Min(1.f, .15f + (RoundNo - 1) * .2f + (1.f - F->Hp / 100.f) * .4f + (EL::RoundTime - Timer) / EL::RoundTime * .15f);
		F->SetWet(Wet);
	}
	P1->UpdatePose(Clock, G > 0.f ? G : Dt * .2f, Rate, P2);
	P2->UpdatePose(Clock, G > 0.f ? G : Dt * .2f, Rate, P1);

	Cheer *= FMath::Exp(-Dt * .7f);
	if (CrowdAC) CrowdAC->SetVolumeMultiplier(bSound ? .15f + FMath::Min(.55f, Cheer * .35f) : 0.f);
	Arena->UpdateCrowd(Cheer, Clock);
	if (State == EGState::Over && FMath::FRand() < Dt * 3.f) CrowdFlash();
	for (AELFighter* F : { P1.Get(), P2.Get() })
	{
		if (F->Lag > F->Hp) F->Lag = FMath::Max(F->Hp, F->Lag - Dt * 28.f); else F->Lag = F->Hp;
	}
	UpdateCamera(Dt);
}

void AELGame::UpdateCamera(float Dt)
{
	if (bTestCam)
	{
		Cam->SetActorLocationAndRotation(TestCamPos, (TestCamLook - TestCamPos).Rotation());
		return;
	}
	FVector TP, TL;
	bool bPortrait = false;
	if (GEngine && GEngine->GameViewport)
	{
		FVector2D S;
		GEngine->GameViewport->GetViewportSize(S);
		bPortrait = S.Y > S.X;
	}
	if (State == EGState::Menu || State == EGState::Over)
	{
		const float A = Clock * .12f, R = State == EGState::Over ? 330.f : 540.f;
		const AELFighter* C = State == EGState::Over ? (P1->bWin ? P1.Get() : P2->bWin ? P2.Get() : nullptr) : nullptr;
		const FVector2D Ctr = C ? C->P : FVector2D::ZeroVector;
		TP = FVector(Ctr.X + FMath::Sin(A) * R, Ctr.Y + FMath::Cos(A) * R, State == EGState::Over ? 175.f : 255.f);
		TL = FVector(Ctr.X, Ctr.Y, State == EGState::Over ? 125.f : 100.f);
	}
	else
	{
		const FVector2D Mid = (P1->P + P2->P) * .5f;
		FVector2D D = P2->P - P1->P;
		const float DL = FMath::Max(1.f, (float)D.Size());
		D /= DL;
		const FVector2D Side(-D.Y, D.X); // camera side: puts the player on the left of the screen
		float Dist = (bPortrait ? 420.f : 215.f) + DL * (bPortrait ? 1.4f : .95f);
		if (State == EGState::KO) Dist *= .85f;
		const float Lim = EL::RingHalf + 160.f;
		TP = FVector(FMath::Clamp(Mid.X + Side.X * Dist, -Lim, Lim), FMath::Clamp(Mid.Y + Side.Y * Dist, -Lim, Lim), bPortrait ? 230.f : 185.f);
		TL = FVector(Mid.X, Mid.Y, 108.f);
	}
	CamPos = FMath::Lerp(CamPos, TP, 1.f - FMath::Exp(-Dt * 3.5f));
	CamLook = FMath::Lerp(CamLook, TL, 1.f - FMath::Exp(-Dt * 6.f));
	FVector Pos = CamPos;
	if (ShakeA > .2f)
	{
		Pos += FVector(FMath::FRandRange(-1.f, 1.f), FMath::FRandRange(-1.f, 1.f), FMath::FRandRange(-1.f, 1.f)) * ShakeA;
		ShakeA *= FMath::Exp(-Dt * 14.f);
	}
	Cam->SetActorLocationAndRotation(Pos, (CamLook - Pos).Rotation());
	if (Arena) Arena->UpdateRopes(Pos);
}

// ================================================================== input

void AELGame::ReadPointers()
{
	Taps.Reset();
	APlayerController* C = PC();
	if (!C) return;
	TMap<int32, FVector2D> Cur;
	for (int32 I = 0; I < 10; ++I)
	{
		float X = 0.f, Y = 0.f;
		bool bDown = false;
		C->GetInputTouchState((ETouchIndex::Type)I, X, Y, bDown);
		const FVector2D V = (FVector2D(X, Y) - CanvasOrg) / Sc;
		if (bDown) Cur.Add(I, V);
	}
#if !(PLATFORM_ANDROID || PLATFORM_IOS)
	float MX, MY;
	if (C->IsInputKeyDown(EKeys::LeftMouseButton) && C->GetMousePosition(MX, MY)) Cur.Add(99, (FVector2D(MX, MY) - CanvasOrg) / Sc);
#endif
	for (const TPair<int32, FVector2D>& P : Cur)
		if (!PtrPrev.Contains(P.Key))
		{
			Taps.Add(P.Value);
			Press(P.Key, P.Value);
		}
		else Drag(P.Key, P.Value);
	for (const TPair<int32, FVector2D>& P : PtrPrev)
		if (!Cur.Contains(P.Key)) Release(P.Key);
	PtrPrev = MoveTemp(Cur);
}

void AELGame::Act(EAct A)
{
	if (State != EGState::Fight) return;
	P1->Buf = A;
	P1->BufT = Clock;
}

void AELGame::HandleKeys()
{
	APlayerController* C = PC();
	if (!C) return;
	if (C->WasInputKeyJustPressed(EKeys::J)) Act(EAct::Punch);
	if (C->WasInputKeyJustPressed(EKeys::H)) Act(EAct::KickL);
	if (C->WasInputKeyJustPressed(EKeys::K)) Act(EAct::Kick);
	if (C->WasInputKeyJustPressed(EKeys::L)) Act(EAct::Teep);
	if (C->WasInputKeyJustPressed(EKeys::U)) Act(EAct::Knee);
	if (C->WasInputKeyJustPressed(EKeys::I)) Act(EAct::Elbow);
	if (C->WasInputKeyJustPressed(EKeys::P)) { if (State == EGState::Paused) Resume(); else Pause(); }
	if (C->WasInputKeyJustPressed(EKeys::Escape) || C->WasInputKeyJustPressed(EKeys::Android_Back))
	{
		if (State == EGState::Paused) Resume();
		else if (InFight()) Pause();
		else if (State == EGState::Over) ToMenu();
		else if (State == EGState::Menu)
		{
			if (bShowHelp) bShowHelp = false;
			else UKismetSystemLibrary::QuitGame(this, C, EQuitPreference::Quit, false);
		}
	}
}

void AELGame::LayoutButtons()
{
	Btns.Reset();
	const float Right = VW - 14.f, C3 = Right - 40.f, C2 = C3 - 90.f, C1 = C2 - 88.f, C0 = C1 - 88.f, Row2 = VH - 14.f - 40.f, Row1 = Row2 - 86.f;
	Btns.Add({ EAct::Elbow, false, TEXT("Elbow"), FVector2D(C0, Row1), 31.f, FLinearColor(.47f, .08f, .16f, .78f) });
	Btns.Add({ EAct::Knee, false, TEXT("Knee"), FVector2D(C1, Row1), 31.f, FLinearColor(.47f, .08f, .16f, .78f) });
	Btns.Add({ EAct::Teep, false, TEXT("Teep"), FVector2D(C2, Row1), 31.f, FLinearColor(.75f, .35f, .12f, .75f) });
	Btns.Add({ EAct::None, true, TEXT("Block"), FVector2D(C1, Row2), 31.f, FLinearColor(.16f, .39f, .85f, .75f) });
	Btns.Add({ EAct::Punch, false, TEXT("Punch"), FVector2D(C2, Row2), 40.f, FLinearColor(.84f, .1f, .18f, .8f) });
	Btns.Add({ EAct::KickL, false, TEXT("Lead Kick"), FVector2D(C3, Row1), 31.f, FLinearColor(.84f, .54f, .07f, .78f) });
	Btns.Add({ EAct::Kick, false, TEXT("Rear Kick"), FVector2D(C3, Row2), 40.f, FLinearColor(.84f, .54f, .07f, .82f) });
}

void AELGame::HandleFightPointers()
{
	if (State != EGState::Fight) { JoyId = -1; JoyX = JoyY = 0.f; bBtnBlock = false; BlockId = -1; }
}

void AELGame::Press(int32 Id, FVector2D P)
{
	if (State != EGState::Fight || P.Y < VH * .3f) return; // the top strip belongs to the HUD
	LayoutButtons();
	for (const FBtn& B : Btns)
		if (FVector2D::Distance(P, B.C) <= B.R + 8.f)
		{
			if (B.bBlock) { bBtnBlock = true; BlockId = Id; }
			else { Act(B.Act); BtnFlash.Add((int32)B.Act, Clock); }
			return;
		}
	if (JoyId < 0 && P.X < VW * .48f) { JoyId = Id; JoyO = P; JoyKnob = FVector2D::ZeroVector; JoyX = JoyY = 0.f; }
}

void AELGame::Drag(int32 Id, FVector2D P)
{
	if (Id != JoyId) return;
	const float JR = 52.f;
	FVector2D D = P - JoyO;
	if (D.Size() > JR) D = D.GetSafeNormal() * JR;
	JoyKnob = D;
	JoyX = D.X / JR; JoyY = -D.Y / JR;
	if (FMath::Abs(JoyX) < .18f) JoyX = 0.f;
	if (FMath::Abs(JoyY) < .25f) JoyY = 0.f;
}

void AELGame::Release(int32 Id)
{
	if (Id == JoyId) { JoyId = -1; JoyX = JoyY = 0.f; JoyKnob = FVector2D::ZeroVector; }
	if (Id == BlockId) { bBtnBlock = false; BlockId = -1; }
}

// ================================================================== UI

FSlateFontInfo AELGame::Font(bool bAnton, float Size) const
{
	// Slate sizes are points at 96 dpi: pixels * 0.75
	// Round to whole points so the glyph atlas is not flooded with fractional sizes.
	return FSlateFontInfo(bAnton ? AntonF.Get() : BarlowF.Get(), FMath::Max(6, FMath::RoundToInt(Size * Sc * .75f)));
}

FVector2D AELGame::Measure(const FString& S, const FSlateFontInfo& F) const
{
	if (!FSlateApplication::IsInitialized()) return FVector2D(S.Len() * F.Size * .6f, F.Size * 1.33f);
	return FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(S, F);
}

void AELGame::Fill(float X, float Y, float W, float H, const FLinearColor& Col) { Img(X, Y, W, H, TWhite, Col); }

void AELGame::Img(float X, float Y, float W, float H, UTexture2D* T, const FLinearColor& Col)
{
	if (!Canvas || !T) return;
	FCanvasTileItem It(FVector2D(X * Sc, Y * Sc), T->GetResource(), FVector2D(W * Sc, H * Sc), Col);
	It.BlendMode = SE_BLEND_Translucent;
	Canvas->DrawItem(It);
}

void AELGame::Round(float X, float Y, float W, float H, const FLinearColor& Col, float Rad)
{
	if (!Canvas) return;
	Rad = FMath::Min(Rad, FMath::Min(W, H) * .5f);
	const float R = Rad * Sc, X0 = X * Sc, Y0 = Y * Sc, W0 = W * Sc, H0 = H * Sc;
	auto Tile = [&](float PX, float PY, float SX, float SY, float U0, float V0, float U1, float V1)
	{
		if (SX <= 0.f || SY <= 0.f) return;
		FCanvasTileItem It(FVector2D(PX, PY), TRound->GetResource(), FVector2D(SX, SY), FVector2D(U0, V0), FVector2D(U1, V1), Col);
		It.BlendMode = SE_BLEND_Translucent;
		Canvas->DrawItem(It);
	};
	const float C = .34375f; // corner = 22 px of the 64 px texture
	Tile(X0, Y0, R, R, 0, 0, C, C);
	Tile(X0 + W0 - R, Y0, R, R, 1 - C, 0, 1, C);
	Tile(X0, Y0 + H0 - R, R, R, 0, 1 - C, C, 1);
	Tile(X0 + W0 - R, Y0 + H0 - R, R, R, 1 - C, 1 - C, 1, 1);
	Tile(X0 + R, Y0, W0 - 2 * R, R, C, 0, 1 - C, C);
	Tile(X0 + R, Y0 + H0 - R, W0 - 2 * R, R, C, 1 - C, 1 - C, 1);
	Tile(X0, Y0 + R, W0, H0 - 2 * R, 0, C, 1, 1 - C);
}

void AELGame::Text(const FString& S, bool bAnton, float Size, float X, float Y, float W, int32 Align, const FLinearColor& Col, float Shadow, FLinearColor ShadowCol, float H)
{
	if (!Canvas || S.IsEmpty()) return;
	const FSlateFontInfo F = Font(bAnton, Size);
	const FVector2D Sz = Measure(S, F);
	float PX = X * Sc;
	if (Align == 1) PX += (W * Sc - Sz.X) * .5f;
	else if (Align == 2) PX += W * Sc - Sz.X;
	float PY = Y * Sc;
	if (H > 0.f) PY += (H * Sc - Sz.Y) * .5f;
	FCanvasTextItem It(FVector2D(PX, PY), FText::FromString(S), F, Col);
	It.BlendMode = SE_BLEND_Translucent;
	if (Shadow > 0.f)
	{
		if (ShadowCol.A < 0.f) ShadowCol = FLinearColor(0.f, 0.f, 0.f, .75f * Col.A);
		It.EnableShadow(ShadowCol, FVector2D(0.f, Shadow * Sc));
	}
	Canvas->DrawItem(It);
}

float AELGame::TextWrap(const FString& S, bool bAnton, float Size, float X, float Y, float W, int32 Align, const FLinearColor& Col, float LineH)
{
	TArray<FString> Parts;
	S.ParseIntoArray(Parts, TEXT(" "));
	const FSlateFontInfo F = Font(bAnton, Size);
	// Thai writes words together, so a run wider than the line is broken between letters: never before
	// a vowel or tone mark written above or below, and never after a vowel written before its consonant
	auto Mark = [](TCHAR C) { return C == 0x0E31 || (C >= 0x0E34 && C <= 0x0E3A) || (C >= 0x0E47 && C <= 0x0E4E); };
	auto Lead = [](TCHAR C) { return C >= 0x0E40 && C <= 0x0E44; };
	TArray<FString> Words;
	for (const FString& P : Parts)
	{
		FString Rest = P;
		while (Rest.Len() > 1 && Measure(Rest, F).X > W * Sc)
		{
			int32 Cut = 0;
			for (int32 I = 1; I < Rest.Len(); ++I)
			{
				if (Mark(Rest[I]) || Lead(Rest[I - 1])) continue;
				if (Measure(Rest.Left(I), F).X > W * Sc) break;
				Cut = I;
			}
			if (Cut <= 0) break;
			Words.Add(Rest.Left(Cut));
			Rest.RightChopInline(Cut);
		}
		Words.Add(Rest);
	}
	FString Line;
	for (const FString& Wd : Words)
	{
		const FString Try = Line.IsEmpty() ? Wd : Line + TEXT(" ") + Wd;
		if (!Line.IsEmpty() && Measure(Try, F).X > W * Sc)
		{
			Text(Line, bAnton, Size, X, Y, W, Align, Col, 1.f);
			Y += LineH;
			Line = Wd;
		}
		else Line = Try;
	}
	if (!Line.IsEmpty()) { Text(Line, bAnton, Size, X, Y, W, Align, Col, 1.f); Y += LineH; }
	return Y;
}

bool AELGame::Button(float X, float Y, float W, float H, const FString& Label, const FLinearColor& Bg, bool bBig)
{
	bool bHit = false;
	for (int32 I = 0; I < Taps.Num(); ++I)
		if (Taps[I].X >= X && Taps[I].X <= X + W && Taps[I].Y >= Y && Taps[I].Y <= Y + H)
		{
			bHit = true;
			Taps.RemoveAt(I);
			break;
		}
	Round(X, Y, W, H, bHit ? FMath::Lerp(Bg, FLinearColor::White, .3f) : Bg, 9.f);
	Text(Label, bBig, bBig ? 26.f : 15.f, X, Y, W, 1, FLinearColor::White, 1.f, FLinearColor(0, 0, 0, -1), H);
	return bHit;
}

void AELGame::Banner(const FString& T, bool bKO) { BannerTxt = T; BannerT0 = Clock; bBannerKO = bKO; }
void AELGame::Pop(const FString& T) { PopTxt = T; PopT0 = Clock; }

void AELGame::DrawUI(UCanvas* C)
{
	Canvas = C;
	if (bTestCam) return; // clean close-ups in the autotest
	// On phones with a camera cutout the engine shrinks the canvas to the safe area and shifts it with a
	// transform; touches arrive in full-viewport pixels, so remember where the canvas really starts.
	// Same arithmetic as UCanvas::ApplySafeZoneTransform, which translates the canvas by (OrgXPad, OrgYPad).
	CanvasOrg = FVector2D::ZeroVector;
	if (C->SizeX < C->UnsafeSizeX || C->SizeY < C->UnsafeSizeY)
	{
		const int32 ViewX = C->SceneView ? C->SceneView->UnscaledViewRect.Min.X : 0;
		const int32 ViewY = C->SceneView ? C->SceneView->UnscaledViewRect.Min.Y : 0;
		const int32 AbsX = (int32)C->OrgX + ViewX, AbsY = (int32)C->OrgY + ViewY;
		CanvasOrg = FVector2D(AbsX >= C->SafeZonePadX ? 0 : C->SafeZonePadX - AbsX, AbsY >= C->SafeZonePadY ? 0 : C->SafeZonePadY - AbsY);
	}
	Sc = C->SizeY / 400.f;
	VH = 400.f;
	VW = C->SizeX / Sc;
	switch (State)
	{
	case EGState::Menu: DrawMenu(); break;
	case EGState::Over: if (Clock >= OverShowAt) DrawResult(); break;
	case EGState::Paused: DrawHUDBars(); DrawPause(); break;
	default:
		DrawHUDBars();
		if (bTouchUI && State == EGState::Fight) DrawTouch();
		break;
	}
	DrawBanner();
	Canvas = nullptr;
}

void AELGame::DrawMenu()
{
	const bool bPort = VW < VH;
	if (bPort) Img(0, VH * .25f, VW, VH * .75f, TFadeV, FLinearColor::White);
	else Img(0, 0, FMath::Min(VW * .72f, 640.f), VH, TFadeH, FLinearColor::White);
	const float X = 24.f, PW = FMath::Min(420.f, VW - X - 24.f);
	float Y = bPort ? VH * .3f : 18.f;
	// the logo badge sits to the left of the tag line and title
	const float LX = TLogo ? X + 76.f : X;
	if (TLogo)
	{
		Img(X + 2.f, Y + 8.f, 64.f, 64.f, TRound, FLinearColor(0.f, 0.f, 0.f, .35f));
		Img(X, Y + 4.f, 64.f, 64.f, TLogo, FLinearColor::White);
	}
	Text(EL::Tr(TEXT("Fight night at the stadium")), false, 15.f, LX, Y, PW, 0, EL::Hex(0xff7565), 1.f); Y += 22.f;
	Text(TEXT("Eight Limbs"), true, 58.f, LX, Y - 6.f, PW, 0, Gold, 4.f, EL::Hex(0x5a0810)); Y += 70.f;
	Y = TextWrap(EL::Tr(TEXT("3D Muay Thai. Punch, kick, knee and elbow your way through three rounds against the blue corner.")), false, 14.5f, X, Y, PW, 0, EL::Hex(0xeadcc8), 19.f) + 12.f;
	Text(EL::Tr(TEXT("Opponent")), false, 13.f, X, Y, PW, 0, Muted, 0.f); Y += 18.f;
	const float BW = (PW - 12.f) / 3.f;
	for (int32 I = 0; I < 3; ++I)
	{
		const bool bOn = I == Diff;
		if (Button(X + I * (BW + 6.f), Y, BW, 42.f, EL::Tr(EL::Diff(I).Label), bOn ? FLinearColor(.95f, .7f, .16f, .55f) : FLinearColor(1.f, 1.f, 1.f, .12f)))
		{
			Diff = I; SavePrefs(); SetCpu(Diff);
		}
	}
	Y += 50.f;
	if (Button(X, Y, PW, 54.f, EL::Tr(TEXT("Fight")), Red, true)) NewMatch();
	Y += 62.f;
	if (Button(X, Y, 130.f, 40.f, EL::Tr(bSound ? TEXT("Sound: on") : TEXT("Sound: off")), FLinearColor(0.f, 0.f, 0.f, .45f))) ToggleSound();
	if (Button(X + 138.f, Y, 140.f, 40.f, EL::Tr(bShowHelp ? TEXT("Close help") : TEXT("How to fight")), FLinearColor(0.f, 0.f, 0.f, .45f))) bShowHelp = !bShowHelp;
	// language setting: English | Thai, each name written in its own language
	const float LW = (PW - 286.f - 4.f) / 2.f;
	for (int32 I = 0; I < 2; ++I)
	{
		const FString Name = I == 0 ? FString(TEXT("English")) : FString(TEXT("\u0E44\u0E17\u0E22"));
		if (Button(X + 286.f + I * (LW + 4.f), Y, LW, 40.f, Name, EL::Lang == I ? FLinearColor(.95f, .7f, .16f, .55f) : FLinearColor(0.f, 0.f, 0.f, .45f)) && EL::Lang != I)
		{
			EL::Lang = I; SavePrefs(); SetCpu(Diff); // the rival's name is shown in the new language
		}
	}
	Y += 48.f;
	const int32 N = RecW + RecL + RecD;
	const FString Rec = N <= 0 ? EL::Tr(TEXT("Best played with your phone held sideways."))
		: RecD > 0 ? EL::Trf(TEXT("Your record: {0} won, {1} lost, {2} drawn."), { RecW, RecL, RecD })
		: EL::Trf(TEXT("Your record: {0} won, {1} lost."), { RecW, RecL });
	Text(Rec, false, 13.f, X, Y, PW, 0, Muted, 0.f);
	if (bShowHelp) DrawHelp();
}

void AELGame::DrawHelp()
{
	const float W = FMath::Min(430.f, VW - 40.f), H = 326.f;
	// right half of the screen where it fits (wide phones), else as far right as it goes (16:9)
	float X = FMath::Min(FMath::Max(VW * .5f + 10.f, VW - W - 20.f), VW - W - 12.f), Y = (VH - H) / 2.f;
	if (VW < VH) { X = (VW - W) / 2.f; Y = 20.f; }
	Round(X, Y, W, H, FLinearColor(.11f, .075f, .06f, .96f), 12.f);
	const TCHAR* Rows[7][2] =
	{
		{ TEXT("Joystick"), TEXT("Right steps in, left steps back, up and down circle around") },
		{ TEXT("Punch"), TEXT("Tap for jab, tap again for the cross") },
		{ TEXT("Kicks"), TEXT("Lead: fast kick with the front leg. Rear: slow, heavy roundhouse with the back leg") },
		{ TEXT("Teep"), TEXT("Push kick that shoves them away") },
		{ TEXT("Knee, Elbow"), TEXT("Close range, big damage") },
		{ TEXT("Block"), TEXT("Hold to guard; costs stamina") },
		{ TEXT("Keyboard"), TEXT("A D move, W S circle, J punch, H K lead/rear kick, L teep, U knee, I elbow, Space block, P pause") },
	};
	float YY = Y + 16.f;
	for (int32 I = 0; I < 7; ++I)
	{
		Text(EL::Tr(Rows[I][0]), true, 16.f, X + 16.f, YY, 96.f, 0, Ink, 0.f);
		const float End = TextWrap(EL::Tr(Rows[I][1]), false, 14.f, X + 114.f, YY + 2.f, W - 130.f, 0, EL::Hex(0xeadcc8), 17.f);
		YY = FMath::Max(YY + 30.f, End + 8.f);
	}
	TextWrap(EL::Tr(TEXT("Hitting them while they throw is a counter for extra damage. Strikes are weak when your blue stamina bar is empty.")), false, 13.f, X + 16.f, YY + 2.f, W - 32.f, 0, Muted, 17.f);
}

void AELGame::DrawHUDBars()
{
	const float Top = 8.f, L = 14.f, R = VW - 14.f, Mid = VW / 2.f, BW = Mid - 58.f - L;
	const FString CpuName = EL::Tr(EL::Diff(Diff).Name);
	const FString You = EL::Tr(TEXT("You"));
	Text(You, true, 17.f, L, Top, BW, 0, Ink);
	Pips(L + Measure(You, Font(true, 17.f)).X / Sc + 10.f, Top + 7.f, Wins[0]);
	Text(CpuName, true, 17.f, R - BW, Top, BW, 2, Ink);
	Pips(R - Measure(CpuName, Font(true, 17.f)).X / Sc - 10.f - 24.f, Top + 7.f, Wins[1]);
	Bar(L, Top + 27.f, BW, 14.f, P1, false);
	Bar(R - BW, Top + 27.f, BW, 14.f, P2, true);
	Stam(L, Top + 46.f, BW * .78f, 5.f, P1, false);
	Stam(R - BW * .78f, Top + 46.f, BW * .78f, 5.f, P2, true);
	const bool bHot = Timer < 10.f && State == EGState::Fight;
	Text(FString::FromInt(FMath::CeilToInt(Timer)), true, 38.f, Mid - 50.f, Top - 4.f, 100.f, 1, bHot ? EL::Hex(0xff5a4a) : Ink, 2.f);
	Text(EL::Trf(TEXT("Round {0} of 3"), { RoundNo }), false, 13.f, Mid - 70.f, Top + 42.f, 140.f, 1, EL::Hex(0xffd98a), 1.f);
	if (State != EGState::Paused && Button(Mid - 22.f, Top + 62.f, 44.f, 32.f, TEXT("II"), FLinearColor(0.f, 0.f, 0.f, .45f))) Pause();
}

void AELGame::Pips(float X, float Y, int32 N)
{
	for (int32 I = 0; I < 2; ++I)
		Img(X + I * 14.f, Y, 10.f, 10.f, I < N ? TDisc : TRing, I < N ? Gold : FLinearColor::White);
}

void AELGame::Bar(float X, float Y, float W, float H, const AELFighter* F, bool bRight)
{
	Fill(X - 2.f, Y - 2.f, W + 4.f, H + 4.f, FLinearColor(1.f, 1.f, 1.f, .9f));
	Fill(X, Y, W, H, FLinearColor(0.f, 0.f, 0.f, .75f));
	const float LW = W * F->Lag / 100.f, HW = W * FMath::Max(0.f, F->Hp) / 100.f;
	Fill(bRight ? X + W - LW : X, Y, LW, H, FLinearColor::White);
	const bool bLow = F->Hp < 30.f;
	const float HX = bRight ? X + W - HW : X;
	Fill(HX, Y, HW, H, bLow ? EL::Hex(0xe2352b) : EL::Hex(0xf5a623));
	Fill(HX, Y, HW, H * .45f, bLow ? FLinearColor(1.f, .55f, .5f, .6f) : FLinearColor(1.f, .9f, .5f, .7f));
}

void AELGame::Stam(float X, float Y, float W, float H, const AELFighter* F, bool bRight)
{
	Fill(X, Y, W, H, FLinearColor(0.f, 0.f, 0.f, .6f));
	const float SW = W * F->St / 100.f;
	Fill(bRight ? X + W - SW : X, Y, SW, H, F->St < 12.f ? EL::Hex(0x8a6b62) : EL::Hex(0x59d1ff));
}

void AELGame::DrawBanner()
{
	const float BT = Clock - BannerT0;
	if (BT >= 0.f && BT < 1.4f && !BannerTxt.IsEmpty())
	{
		const float U = BT / 1.4f;
		float K, A;
		if (U < .14f) { const float Q = U / .14f; K = FMath::Lerp(1.7f, 1.f, Q); A = Q; }
		else if (U < .78f) { K = FMath::Lerp(1.f, 1.04f, (U - .14f) / .64f); A = 1.f; }
		else { const float Q = (U - .78f) / .22f; K = FMath::Lerp(1.04f, 1.08f, Q); A = 1.f - Q; }
		FLinearColor C = bBannerKO ? EL::Hex(0xff3b3b) : Gold; C.A = A;
		FLinearColor S = bBannerKO ? EL::Hex(0x3a0006) : EL::Hex(0x6b0a14); S.A = A;
		const float Size = 110.f * K;
		Text(BannerTxt, true, Size, 0.f, 0.f, VW, 1, C, 6.f, S, VH);
	}
	const float PT = Clock - PopT0;
	if (PT >= 0.f && PT < .9f && !PopTxt.IsEmpty())
	{
		const float U = PT / .9f;
		const float A = U < .2f ? U / .2f : U > .75f ? 1.f - (U - .75f) / .25f : 1.f;
		const float DY = U < .2f ? (1.f - U / .2f) * 14.f : U > .75f ? -(U - .75f) / .25f * 16.f : 0.f;
		FLinearColor C = FLinearColor::White; C.A = A;
		FLinearColor S = Red; S.A = A;
		Text(PopTxt, true, 36.f, 0.f, VH * .26f + DY - 20.f, VW, 1, C, 3.f, S, 40.f);
	}
}

void AELGame::DrawResult()
{
	const float W = FMath::Min(440.f, VW - 32.f), H = 290.f, X = (VW - W) / 2.f, Y = (VH - H) / 2.f;
	Fill(0.f, 0.f, VW, VH, FLinearColor(.055f, .035f, .03f, .55f));
	Round(X, Y, W, H, FLinearColor(.11f, .075f, .06f, .95f), 12.f);
	Text(ResultTitle, true, 52.f, X, Y + 10.f, W, 1, bResultLose ? EL::Hex(0xff6a5a) : Gold, 3.f);
	TextWrap(ResultLine, false, 14.5f, X + 16.f, Y + 80.f, W - 32.f, 1, EL::Hex(0xeadcc8), 18.f);
	const float SW = (W - 48.f) / 3.f;
	const FString Vals[3] = { FString::Printf(TEXT("%d/%d"), P1->Landed, P1->Thrown), FString::FromInt(P1->Best), FString::FromInt(FMath::RoundToInt(P1->Dmg)) };
	const TCHAR* Labs[3] = { TEXT("Strikes landed"), TEXT("Best combo"), TEXT("Damage dealt") };
	for (int32 I = 0; I < 3; ++I)
	{
		const float RX = X + 16.f + I * (SW + 8.f), RY = Y + 112.f;
		Round(RX, RY, SW, 62.f, FLinearColor(1.f, 1.f, 1.f, .07f), 9.f);
		Text(Vals[I], true, 26.f, RX, RY + 4.f, SW, 1, FLinearColor::White, 0.f);
		Text(EL::Tr(Labs[I]), false, 12.5f, RX, RY + 40.f, SW, 1, Muted, 0.f);
	}
	if (Button(X + 16.f, Y + 186.f, W - 32.f, 50.f, EL::Tr(TEXT("Rematch")), Red, true)) NewMatch();
	if (Button(X + W / 2.f - 80.f, Y + 242.f, 160.f, 38.f, EL::Tr(TEXT("Change opponent")), FLinearColor(0.f, 0.f, 0.f, .45f))) ToMenu();
}

void AELGame::DrawPause()
{
	const float W = FMath::Min(360.f, VW - 32.f), H = 200.f, X = (VW - W) / 2.f, Y = (VH - H) / 2.f;
	Fill(0.f, 0.f, VW, VH, FLinearColor(.055f, .035f, .03f, .55f));
	Round(X, Y, W, H, FLinearColor(.11f, .075f, .06f, .95f), 12.f);
	Text(EL::Tr(TEXT("Paused")), true, 52.f, X, Y + 8.f, W, 1, Gold, 3.f);
	if (Button(X + 20.f, Y + 80.f, W - 40.f, 50.f, EL::Tr(TEXT("Resume")), Red, true)) Resume();
	if (Button(X + 20.f, Y + 142.f, (W - 48.f) / 2.f, 40.f, EL::Tr(bSound ? TEXT("Sound: on") : TEXT("Sound: off")), FLinearColor(0.f, 0.f, 0.f, .45f))) ToggleSound();
	if (Button(X + 28.f + (W - 48.f) / 2.f, Y + 142.f, (W - 48.f) / 2.f, 40.f, EL::Tr(TEXT("Quit fight")), FLinearColor(0.f, 0.f, 0.f, .45f))) ToMenu();
}

void AELGame::DrawTouch()
{
	LayoutButtons();
	const FVector2D Home(30.f + 64.f, VH - 26.f - 64.f);
	const FVector2D JC = JoyId >= 0 ? JoyO : Home;
	Img(JC.X - 64.f, JC.Y - 64.f, 128.f, 128.f, TDisc, FLinearColor(0.f, 0.f, 0.f, .28f));
	Img(JC.X - 64.f, JC.Y - 64.f, 128.f, 128.f, TRing, JoyId >= 0 ? FLinearColor(.96f, .7f, .16f, .85f) : FLinearColor(1.f, 1.f, 1.f, .35f));
	const FVector2D KC = JC + (JoyId >= 0 ? JoyKnob : FVector2D::ZeroVector);
	Img(KC.X - 29.f, KC.Y - 29.f, 58.f, 58.f, TDisc, FLinearColor(1.f, .96f, .91f, .88f));
	for (const FBtn& B : Btns)
	{
		const float* T = BtnFlash.Find((int32)B.Act);
		const bool bOn = (B.bBlock && bBtnBlock) || (!B.bBlock && T && Clock - *T < .12f);
		const float R = B.R * (bOn ? .94f : 1.f);
		const FLinearColor Col = bOn ? FMath::Lerp(B.Col, FLinearColor::White, .3f) : B.Col;
		Img(B.C.X - R, B.C.Y - R + 4.f, R * 2.f, R * 2.f, TDisc, FLinearColor(0.f, 0.f, 0.f, .35f));
		Img(B.C.X - R, B.C.Y - R, R * 2.f, R * 2.f, TDisc, Col);
		Img(B.C.X - R, B.C.Y - R, R * 2.f, R * 2.f, TRing, FLinearColor(1.f, 1.f, 1.f, .55f));
		Text(EL::Tr(*B.Label), true, B.R > 35.f ? 18.f : 14.f, B.C.X - R, B.C.Y - R, R * 2.f, 1, FLinearColor::White, 1.f, FLinearColor(0, 0, 0, -1), R * 2.f);
	}
}

// ================================================================== autotest

void AELGame::Shot(const FString& Name)
{
	if (TestShots.Contains(Name)) return;
	TestShots.Add(Name);
	FScreenshotRequest::RequestScreenshot(TestDir / (Name + TEXT(".png")), true, false);
	UE_LOG(LogTemp, Display, TEXT("[EightLimbs] shot %s  P1 hp %.0f  P2 hp %.0f  dist %.0f"), *Name, P1->Hp, P2->Hp, (P2->P - P1->P).Size());
}

void AELGame::TestFocus(AELFighter* F, bool bFace, float Yaw)
{
	bTestCam = true;
	// arms up (the victory pose) so the gloves do not hide the face
	P1->bWin = F == P1 && bFace;
	P2->bWin = F == P2 && bFace;
	const FVector2D F2 = F->Forward().GetRotated(Yaw);
	const FVector Fwd(F2.X, F2.Y, 0.f), Right(-F2.Y, F2.X, 0.f);
	if (bFace)
	{
		const FVector H = F->HeadLocation();
		TestCamPos = H + Fwd * 50.f + Right * 16.f + FVector(0.f, 0.f, 2.f);
		TestCamLook = H + Fwd * 8.f + FVector(0.f, 0.f, 1.f);
	}
	else
	{
		const FVector C = F->ChestLocation();
		TestCamPos = C + Fwd * 230.f + Right * 95.f + FVector(0.f, 0.f, 5.f);
		TestCamLook = C - FVector(0.f, 0.f, 30.f);
	}
}

void AELGame::AutoTest(float Dt)
{
	TestT += Dt;
	auto ShotAtImpact = [&](EMove M, const TCHAR* Name)
	{
		if (P1->Mv == M && P1->MT >= EL::Move(M).H * .95f) Shot(Name);
	};
	switch (TestStep)
	{
	case 0:
		// menu, then close-ups of both faces and a full-length look at the CPU fighter
		if (TestT < 3.f) bShowHelp = TestT > 2.f && TestT < 2.8f;
		if (TestT > 2.5f) Shot(TEXT("01a-help"));
		if (TestT > 3.f) Shot(TEXT("01-menu"));
		if (TestT > 3.3f && TestT < 4.9f) TestFocus(P2, true);
		if (TestT > 4.6f) Shot(TEXT("01b-face-cpu"));
		if (TestT > 4.9f && TestT < 6.5f) TestFocus(P1, true);
		if (TestT > 6.2f) Shot(TEXT("01c-face-player"));
		if (TestT > 6.5f) TestFocus(P2, false);
		if (TestT > 7.8f) Shot(TEXT("01d-body"));
		// the player's kit from the front, the side and the back
		if (TestT > 8.1f && TestT < 9.6f) TestFocus(P1, false, 20.f);
		if (TestT > 9.3f) Shot(TEXT("01e-player-front"));
		if (TestT > 9.6f && TestT < 11.1f) TestFocus(P1, false, 100.f);
		if (TestT > 10.8f) Shot(TEXT("01f-player-side"));
		if (TestT > 11.1f && TestT < 12.6f) TestFocus(P1, false, 200.f);
		if (TestT > 12.3f) Shot(TEXT("01g-player-back"));
		if (TestT > 12.6f && TestT < 14.1f) TestFocus(P1, true, 35.f);
		if (TestT > 13.8f) Shot(TEXT("01h-player-head"));
		if (TestT > 14.1f) { bTestCam = false; P1->bWin = P2->bWin = false; TestStep++; TestT = 0.f; }
		break;
	case 1:
		if (TestT > .5f) { Diff = 2; SetCpu(Diff); NewMatch(); TestStep++; TestT = 0.f; }
		break;
	case 2:
		if (TestT > .5f) { Shot(TEXT("02-round")); TestStep++; TestT = 0.f; }
		break;
	default:
	{
		if (State != EGState::Fight && State != EGState::KO && State != EGState::Over) break;
		const float Dist = (float)(P2->P - P1->P).Size();
		// scripted player: close the distance and work through every strike
		static const EAct Seq[] = { EAct::Punch, EAct::Punch, EAct::Kick, EAct::Elbow, EAct::Knee, EAct::Teep, EAct::KickL, EAct::Punch, EAct::Punch, EAct::Kick, EAct::Elbow };
		Inp.MX = Dist > 88.f ? 1.f : 0.f;
		Inp.MY = 0.f;
		const int32 K = TestStep - 3;
		if (K < (int32)UE_ARRAY_COUNT(Seq) || !TestShots.Contains(TEXT("09-block")))
		{
			// keep the CPU passive for the whole scripted sequence
			P2->Stun = FMath::Max(P2->Stun, .3f);
			AiAct = EMove::None;
		}
		if (State == EGState::Fight && K < (int32)UE_ARRAY_COUNT(Seq) && TestT > 1.1f && P1->Mv == EMove::None && Dist < 105.f)
		{
			P2->Stun = .6f; // hold the CPU still so each strike can be photographed
			const EAct A = Seq[K];
			if (A == EAct::Elbow || A == EAct::Knee) { if (Dist > 72.f) { Inp.MX = 1.f; break; } }
			P1->Buf = A; P1->BufT = Clock;
			TestStep++; TestT = 0.f;
		}
		ShotAtImpact(EMove::Jab, TEXT("03-jab"));
		ShotAtImpact(EMove::Cross, TEXT("04-cross"));
		ShotAtImpact(EMove::Kick, TEXT("05-kick"));
		ShotAtImpact(EMove::Elbow, TEXT("06-elbow"));
		ShotAtImpact(EMove::Knee, TEXT("07-knee"));
		ShotAtImpact(EMove::Teep, TEXT("08-teep"));
		ShotAtImpact(EMove::KickL, TEXT("08b-left-kick"));
		if (K >= (int32)UE_ARRAY_COUNT(Seq) && State == EGState::Fight)
		{
			if (!TestShots.Contains(TEXT("09-block")))
			{
				Inp.bBlock = true; bBtnBlock = true;
				if (TestT > .6f) { Shot(TEXT("09-block")); bBtnBlock = false; P2->Hp = 1.f; P2->Stun = 1.f; TestT = 0.f; }
			}
			else if (P1->Mv == EMove::None && TestT > .4f) { P1->Buf = EAct::Kick; P1->BufT = Clock; TestT = 0.f; }
		}
		if (State == EGState::KO && P2->KOT > 1.4f) Shot(TEXT("10-ko"));
		if (State == EGState::Over && Clock > OverShowAt + .6f) Shot(TEXT("11-result"));
		if (State == EGState::Over && Clock > OverShowAt + 1.5f)
		{
			UE_LOG(LogTemp, Display, TEXT("[EightLimbs] autotest done"));
			FPlatformMisc::RequestExit(false);
		}
		break;
	}
	}
	if (TestT > 40.f) { UE_LOG(LogTemp, Error, TEXT("[EightLimbs] autotest stuck at step %d"), TestStep); FPlatformMisc::RequestExit(false); }
}

// ================================================================== HUD / controller

void AELHUD::DrawHUD()
{
	Super::DrawHUD();
	if (AELGame* G = GetWorld()->GetAuthGameMode<AELGame>()) G->DrawUI(Canvas);
}

AELPlayerController::AELPlayerController()
{
	bShowMouseCursor = !(PLATFORM_ANDROID || PLATFORM_IOS);
	bEnableClickEvents = false;
	bEnableTouchEvents = false;
}

void AELPlayerController::BeginPlay()
{
	Super::BeginPlay();
	FInputModeGameAndUI Mode;
	Mode.SetHideCursorDuringCapture(false);
	Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	SetInputMode(Mode);
}
