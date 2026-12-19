#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "Fonts/SlateFontInfo.h"
#include "ELFighter.h"
#include "ELGame.generated.h"

class AELArena;
class AELFX;
class ACameraActor;
class UAudioComponent;
class USoundBase;
class UCanvas;
class UTexture2D;
struct FCompositeFont;

enum class EGState : uint8 { Menu, Intro, Fight, RoundEnd, KO, Over, Paused };

struct FELInput
{
	float MX = 0.f, MY = 0.f;
	bool bBlock = false;
};

/** Runs the whole game: fight rules, CPU opponent, rounds, camera, audio and the Canvas UI with touch controls. */
UCLASS()
class AELGame : public AGameModeBase
{
	GENERATED_BODY()

public:
	AELGame();
	virtual void BeginPlay() override;
	virtual void Tick(float Dt) override;
	void DrawUI(UCanvas* C);

	UPROPERTY() TObjectPtr<AELFighter> P1;
	UPROPERTY() TObjectPtr<AELFighter> P2;
	UPROPERTY() TObjectPtr<AELArena> Arena;
	UPROPERTY() TObjectPtr<AELFX> FX;
	UPROPERTY() TObjectPtr<ACameraActor> Cam;
	UPROPERTY() TObjectPtr<UAudioComponent> CrowdAC;
	UPROPERTY() TObjectPtr<UAudioComponent> MusicAC;
	UPROPERTY() TArray<TObjectPtr<USoundBase>> Sounds;
	UPROPERTY() TObjectPtr<UTexture2D> TLogo; // the game's logo badge, shown on the menu
	UPROPERTY() TArray<TObjectPtr<UObject>> Keep;
	UPROPERTY() TArray<TObjectPtr<UTexture2D>> UiTex;

private:
	// ---- setup
	void LoadAssets();
	void SetCpu(int32 D);
	void PlaceFighters();
	void LoadPrefs();
	void SavePrefs();
	void PlaySfx(int32 Sound, float Vol);
	void After(float Delay, TFunction<void()> Fn);

	// ---- fight
	void StartMove(AELFighter* F, EMove M);
	bool TryAct(AELFighter* F, EAct A);
	void Resolve(AELFighter* F, AELFighter* O, const FELMove& M, float Dist, const FVector2D& U);
	void Upd(AELFighter* F, AELFighter* O, const FELInput& In, float Dt);
	void Separate();
	void Brain(AELFighter* C, AELFighter* P, float Dt);
	void CrowdFlash();

	// ---- flow
	void NewMatch();
	void StartRound();
	void EndRound();
	void DoKO(AELFighter* O, AELFighter* F);
	void Finish(bool bKO);
	void Flow(float Dt);
	bool InFight() const { return State == EGState::Fight || State == EGState::Intro || State == EGState::RoundEnd; }
	void Pause();
	void Resume();
	void ToMenu();
	void ToggleSound();
	void UpdateCamera(float Dt);

	// ---- input
	void ReadPointers();
	void HandleKeys();
	void Act(EAct A);
	void HandleFightPointers();
	void Press(int32 Id, FVector2D P);
	void Drag(int32 Id, FVector2D P);
	void Release(int32 Id);
	APlayerController* PC() const;

	// ---- UI
	struct FBtn { EAct Act; bool bBlock; FString Label; FVector2D C; float R; FLinearColor Col; };
	void LayoutButtons();
	FSlateFontInfo Font(bool bAnton, float SizeVirtual) const;
	FVector2D Measure(const FString& S, const FSlateFontInfo& F) const;
	void Fill(float X, float Y, float W, float H, const FLinearColor& Col);
	void Img(float X, float Y, float W, float H, UTexture2D* T, const FLinearColor& Col);
	void Round(float X, float Y, float W, float H, const FLinearColor& Col, float Rad = 9.f);
	/** Align: 0 left, 1 centre, 2 right. Y is the top of the text box; VAlign centres in H when H > 0. */
	void Text(const FString& S, bool bAnton, float Size, float X, float Y, float W, int32 Align, const FLinearColor& Col, float Shadow = 2.f, FLinearColor ShadowCol = FLinearColor(0, 0, 0, -1), float H = 0.f);
	float TextWrap(const FString& S, bool bAnton, float Size, float X, float Y, float W, int32 Align, const FLinearColor& Col, float LineH);
	bool Button(float X, float Y, float W, float H, const FString& Label, const FLinearColor& Bg, bool bBig = false);
	void DrawMenu();
	void DrawHelp();
	void DrawHUDBars();
	void Bar(float X, float Y, float W, float H, const AELFighter* F, bool bRight);
	void Stam(float X, float Y, float W, float H, const AELFighter* F, bool bRight);
	void Pips(float X, float Y, int32 N);
	void DrawBanner();
	void DrawResult();
	void DrawPause();
	void DrawTouch();
	void Banner(const FString& T, bool bKO = false);
	void Pop(const FString& T);

	// ---- autotest
	void AutoTest(float Dt);
	void Shot(const FString& Name);

	// state
	int32 Diff = 1, CpuBuilt = -1, RoundNo = 1, Wins[2] = { 0, 0 };
	EGState State = EGState::Menu, PrevState = EGState::Menu;
	float StT = 0.f, Timer = 60.f, Slow = 1.f, SlowT = 0.f, Hitstop = 0.f, Cheer = 0.f, Clock = 0.f, ShakeA = 0.f, RealT = 0.f;
	TObjectPtr<AELFighter> KOBy = nullptr;
	FString ResultTitle, ResultLine;
	bool bResultLose = false, bSound = true, bShowHelp = false;
	int32 RecW = 0, RecL = 0, RecD = 0;
	float OverShowAt = 0.f;
	FELInput Inp, NoIn, AiInp;
	FVector CamPos = FVector(0.f, 520.f, 260.f), CamLook = FVector(0.f, 0.f, 110.f);
	TArray<TPair<float, TFunction<void()>>> Scheduled;

	// assets
	FELAssets FA;

	// AI
	float AiT = 0.f, AiWant = 100.f, AiStrafe = 0.f, AiBFrom = -9.f, AiBTo = -9.f, AiActAt = 0.f;
	int32 AiSeen = -1;
	EMove AiAct = EMove::None;

	// UI
	float Sc = 1.f, VW = 800.f, VH = 400.f;
	FVector2D CanvasOrg = FVector2D::ZeroVector; // canvas top-left in viewport pixels (non-zero with a display cutout)
	UPROPERTY() TObjectPtr<UFont> AntonF;
	UPROPERTY() TObjectPtr<UFont> BarlowF;
	UCanvas* Canvas = nullptr;
	UTexture2D* TWhite = nullptr; UTexture2D* TDisc = nullptr; UTexture2D* TRing = nullptr; UTexture2D* TRound = nullptr; UTexture2D* TFadeH = nullptr; UTexture2D* TFadeV = nullptr;
	FString BannerTxt, PopTxt;
	float BannerT0 = -9.f, PopT0 = -9.f;
	bool bBannerKO = false;
	TArray<FBtn> Btns;
	TMap<int32, float> BtnFlash;
	float JoyX = 0.f, JoyY = 0.f;
	int32 JoyId = -1, BlockId = -1;
	FVector2D JoyO = FVector2D::ZeroVector, JoyKnob = FVector2D::ZeroVector;
	bool bBtnBlock = false, bTouchUI = true;
	TMap<int32, FVector2D> PtrPrev;
	TArray<FVector2D> Taps; // pointer-downs this frame, virtual units

	// autotest
	FString TestDir;
	float TestT = 0.f;
	int32 TestStep = 0;
	TSet<FString> TestShots;
	bool bTestCam = false; // close-up camera for the face and body shots; hides the UI
	FVector TestCamPos = FVector::ZeroVector, TestCamLook = FVector::ZeroVector;
	void TestFocus(class AELFighter* F, bool bFace, float Yaw = 0.f);
};

UCLASS()
class AELHUD : public AHUD
{
	GENERATED_BODY()
public:
	virtual void DrawHUD() override;
};

UCLASS()
class AELPlayerController : public APlayerController
{
	GENERATED_BODY()
public:
	AELPlayerController();
	virtual void BeginPlay() override;
};
