// ThirdPersonCppCharacter.cpp
#include "ThirdPersonCppCharacter.h"
#include "SoccerContactUC761.h"
#include "SoccerChargeUC7612.h"
#include "SoccerRunningContactUC7613.h"
#include "SoccerContactUC76131.h"
#include "SoccerShotUC7614.h"
#include "SoccerShotGateUC7616.h"
#include "SoccerContactUC7617.h"
#if WITH_EDITOR && WITH_EDITORONLY_DATA
#include "SoccerInverseUC763.h"
#include "SoccerShotAuditUC7615.h"
#endif
#include "SoccerReverseShotUC7611.h"
#include "SoccerShotPoseUC685.h"
#if WITH_EDITOR && WITH_EDITORONLY_DATA
#include "SoccerStrideProbeUC755.h"
#include "SoccerPhaseUC742.h"
#include "SoccerPreKickUC741.h"
#include "SoccerLastStepUC74.h"
#endif
#include "SoccerTraceBridge83.h"
#include "Rondo/SoccerRondoGameMode.h"
#include "HeadMountedDisplayFunctionLibrary.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/InputComponent.h"
#include "InputCoreTypes.h"
#include "Components/PrimitiveComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Controller.h"
#include "GameFramework/SpringArmComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "CollisionQueryParams.h"
#include "SoccerBall.h"
#include "SoccerContactGeometryUC3.h"
#include "SoccerField.h"
#include "SoccerFieldDimensions.h"
#include "DrawDebugHelpers.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "TimerManager.h"
#include "Animation/AnimInstance.h"
#if WITH_EDITOR && WITH_EDITORONLY_DATA
#include "Curves/CurveFloat.h"
#endif
#include "Animation/AnimMontage.h"
#include "AnimNotify_SoccerTurnContact34.h"
#include "SoccerTurnPhysics341.h"
#include "SoccerTurnMovement34310534.h"
#include "SoccerAutoPassRecovery34310536.h"
#include "SoccerAutoPassApproach34310537.h"
#include "SoccerAutoPassLaunch34310538.h"
#include "SoccerTurnGeometry3421.h"
#include "SoccerTurnApproachPlanner343101.h"
#include "SoccerTurnApproachCapture343105.h"
#include "SoccerLocomotionContact34223Component.h"

#include "SoccerAICharacter.h"
#include "SoccerMatchManager.h"
#include "SoccerTacklePredictionShared.h"
#include "Training/Exercises/MovementControl/SoccerTrainingMovementGameMode6B.h"
#include "EngineUtils.h"
#include "SoccerDebugManager.h"
#include "SoccerPlayerProfile.h"
#include "GameHUD.h"
// Training 6F: runtime comparison of editable Blueprint values in match/training.
#include "UObject/UnrealType.h"
#include "Misc/Paths.h"
#include "Misc/FileHelper.h"
#include "HAL/FileManager.h"
#include "CoreGlobals.h"
#include "HAL/ConsoleManager.h"
#include "HAL/PlatformTime.h"
#include "GameFramework/GameModeBase.h"


namespace
{
#if WITH_EDITOR && WITH_EDITORONLY_DATA
    TAutoConsoleVariable<int32> CVarMarginsUC687851(TEXT("Soccer.UC687851.Audit"),1,
        TEXT("Editor only. Replay Running shot reserves from six to zero cm."));
    TAutoConsoleVariable<int32> CVarWindowAuditUC68784(TEXT("Soccer.UC68784.Audit"),1,
        TEXT("Editor only. Compare predicted Running contact windows with actual launch timing."));
    TAutoConsoleVariable<int32> CVarLegAuditUC68783(TEXT("Soccer.UC68783.Audit"),1,
        TEXT("Editor only. Compare selected and opposite foot before charged shots."));
    TAutoConsoleVariable<int32> CVarClockAuditUC6877(TEXT("Soccer.UC6877.Audit"),1,
        TEXT("Compare age and montage cursor on Running and lateral Stand shots in editor."));
    TAutoConsoleVariable<int32> CVarFrontAuditUC6876(TEXT("Soccer.UC6876.Audit"),1,
        TEXT("Editor only. Compare frontal Stand pose by age, cursor and prior forecast."));
    TAutoConsoleVariable<int32> CVarFootAuditUC6874(TEXT("Soccer.UC6874.Audit"),1,
        TEXT("Editor only. Track the kicking foot separately and verify next-step estimates."));
    TAutoConsoleVariable<int32> CVarWindowUC6872(TEXT("Soccer.UC6872.Audit"),1,
        TEXT("Editor only. Audit contact reserves and shot event order. Requires UC683."));
    TAutoConsoleVariable<int32> CVarShotChainUC68711(TEXT("Soccer.UC68711.Audit"),1,
        TEXT("Editor only. Compare frozen local bone blends with UC684/685 on human shots."));
    TAutoConsoleVariable<int32> CVarTimingAuditUC686(TEXT("Soccer.UC686.Audit"),1,
        TEXT("Trace final-step shot forecasts and estimated legacy outcomes in editor."));
    TAutoConsoleVariable<int32> CVarLeadAuditUC6871(TEXT("Soccer.UC6871.Audit"),1,
        TEXT("Editor only. Compare stable early shot windows against conventional contact. Requires UC687."));
    TAutoConsoleVariable<int32> CVarLeadAuditUC687(TEXT("Soccer.UC687.Audit"),1,
        TEXT("Editor only. Evaluate earlier running shot starts without changing play. Requires UC683/684/685."));
    TAutoConsoleVariable<int32> CVarPoseAuditUC685(TEXT("Soccer.UC685.Audit"),1,
        TEXT("Compare calibrated feet with raw poses in UC683/684 traces. Editor only."));
    TAutoConsoleVariable<int32> CVarSteerAuditUC6842(TEXT("Soccer.UC6842.Audit"),1,
        TEXT("Trace human ground shot steering in editor."));
    TAutoConsoleVariable<int32> CVarPoseClock93(TEXT("Soccer.UC68793.Audit"),1,
        TEXT("Editor-only comparison of pre-contact feet with same-frame post tick poses."));
    TAutoConsoleVariable<int32> CVarApproachUC6879(TEXT("Soccer.UC6879.Audit"),1,
        TEXT("Editor trace: last 150 ms of human approach and hypothetical earlier montage starts."));
    TAutoConsoleVariable<int32> CVarBlendAuditUC684(TEXT("Soccer.UC684.Audit"),1,
        TEXT("Editor shot blend and safety margin comparison. Requires active trace and UC683."));
    TAutoConsoleVariable<int32> CVarShotAuditUC683(TEXT("Soccer.UC683.Audit"),1,
        TEXT("Human charged shot anticipation forecasts in editor traces. No gameplay effect."));
#endif
    TAutoConsoleVariable<int32> CVarSteerUC6842(TEXT("Soccer.UC6842.Enabled"),1,
        TEXT("Follow a rolling ball during a rear shot turn. 0 restores UC6.8.4."));
    TAutoConsoleVariable<int32> CVarIndependentUC687811(TEXT("Soccer.UC687811.Enabled"),1,
        TEXT("Allow a lateral reach check after safety margins reject both-feet-far waits."));
    TAutoConsoleVariable<int32> CVarTravelUC68781(TEXT("Soccer.UC68781.Enabled"),1,
        TEXT("Bound lateral wait by projected XY travel. Zero restores UC6.8.7.8."));
    TAutoConsoleVariable<int32> CVarSideReachUC6878(TEXT("Soccer.UC6878.Enabled"),1,
        TEXT("One-step lateral reach for rolling human Running Side shots."));
    TAutoConsoleVariable<int32> CVarStandClockUC68782(TEXT("Soccer.UC68782.Enabled"),1,
        TEXT("Use montage time for Stand Side pose lookups. Zero restores UC6.8.7.8.1.1."));
    TAutoConsoleVariable<int32> CVarStandTimingUC6877(TEXT("Soccer.UC6877.Enabled"),1,
        TEXT("Selective kicking foot timing on human Stand shots. Zero restores UC6.8.7.6."));
    TAutoConsoleVariable<int32> CVarSafeSideUC687853(TEXT("Soccer.UC687853.Enabled"),1,
        TEXT("Recheck the projected normal impact zone before a one-step lateral wait."));
    TAutoConsoleVariable<int32> CVarStrideUC68792(TEXT("Soccer.UC68792.Enabled"),1,
        TEXT("Filter early running shots by foot separation and local stride. Zero restores UC68791."));
    // Positive lag means that the striking foot trails the support foot.
    // A calibrated profile already includes blend-in. Add only a bounded
    // residual for a trailing stride, not a second blend of the entire pose.
    struct FStrideRisk92
    {
        float LagAtBlend=0.f;
        float Adjusted=0.f;
        bool Reject=false;
    };

    FStrideRisk92 EvaluateStride92(float Lead92,float Blend92,float Base92,
        float GapDiff92,float Lag92,float LagRate92,bool History92)
    {
        FStrideRisk92 R92;
        const float Horizon92=FMath::Min(Lead92,.020f);
        const float Delta92=History92?FMath::Clamp(LagRate92*Horizon92,-20.f,20.f):0.f;
        R92.LagAtBlend=Lag92+Delta92;
        const float Remaining92=1.f-FMath::Clamp(Lead92/FMath::Max(.001f,Blend92),0.f,1.f);
        const float Residual92=.5f*Remaining92*FMath::Max(0.f,R92.LagAtBlend);
        R92.Adjusted=Base92+Residual92;
        R92.Reject=(GapDiff92>=50.f && Lag92>=40.f) ||
            (History92 && GapDiff92>=25.f && Lag92>=25.f && R92.Adjusted>20.f);
        return R92;
    }
    TAutoConsoleVariable<int32> CVarEarlyUC68791(TEXT("Soccer.UC68791.Enabled"),1,
        TEXT("Start a running shot montage early without advancing physical contact."));
    TAutoConsoleVariable<int32> CVarWaitLegUC687861(TEXT("Soccer.UC687861.Enabled"),1,
        TEXT("Allow a same-side foot within 25 cm only when waiting is unsafe. Zero restores UC68786."));
    TAutoConsoleVariable<int32> CVarOutsideUC68786(TEXT("Soccer.UC68786.Enabled"),1,
        TEXT("Allow a closer same-side foot on immediate human passes within 45 degrees."));
    bool ReadShotGapUC682(USkeletalMeshComponent*,const ASoccerBall*,float&,float (&)[2],FVector* = nullptr,FVector* = nullptr);

    // Use live contact only when a normal wait is unnecessary or speed forbids it.
    // Keep the original foot when it may still reach a better pose during a wait.
    bool PreferOutsideUC68786(float Angle86,float Speed86,float CrossGap86,float SameGap86)
    {
        return FMath::IsFinite(Angle86) && FMath::Abs(Angle86)>0.f && FMath::Abs(Angle86)<=45.f &&
            FMath::IsFinite(Speed86) && Speed86>=0.f && FMath::IsFinite(CrossGap86) &&
            FMath::IsFinite(SameGap86) && SameGap86>=-16.f && CrossGap86>=30.f &&
            SameGap86<=(Speed86>=500.f?16.f:10.f);
    }
    // Additional candidates only. The original close-contact rule runs first.
    bool CandidateUC687861(float Angle861,float Speed861,float Cross861,float Same861)
    {
        return FMath::IsFinite(Angle861) && FMath::Abs(Angle861)>0.f && FMath::Abs(Angle861)<=45.f &&
            FMath::IsFinite(Speed861) && Speed861>=1.f &&
            FMath::IsFinite(Cross861) && FMath::IsFinite(Same861) &&
            Same861>10.f && Same861<=25.f && Cross861-Same861>=30.f;
    }
    TAutoConsoleVariable<int32> CVarLateralUC687852(TEXT("Soccer.UC687852.Enabled"),1,
        TEXT("Selective 3 cm lateral wait margin for slow Running Side shots. Zero restores UC6.8.7.8.5.1."));
    TAutoConsoleVariable<int32> CVarPredictUC68785(TEXT("Soccer.UC68785.Enabled"),1,
        TEXT("Selective Running wait with live foot checks. Zero restores UC6.8.7.8.4 timing."));
    TAutoConsoleVariable<int32> CVarFootTimingUC6875(TEXT("Soccer.UC6875.Enabled"),1,
        TEXT("Use the designated kicking foot for selective running shot timing."));
    TAutoConsoleVariable<int32> CVarReserveUC6873(TEXT("Soccer.UC6873.Enabled"),1,
        TEXT("Selective 4/2 cm next-frame reserve on calibrated human running shots. 0 restores UC6.8.7.2."));
    TAutoConsoleVariable<int32> CVarShotTimingUC686(TEXT("Soccer.UC686.Enabled"),1,
        TEXT("Shorten the last human shot wait step if high-confidence separation increases. 0 restores UC6.8.5."));
    bool EnabledUC7616(int32 Mode16);
    TAutoConsoleVariable<int32> CVarContactUC7617(TEXT("Soccer.UC7617.Enabled"),1,
        TEXT("Human contact, sweep and retry corrections. Zero restores UC7.6.1.6."));
    bool EnabledUC7617(int32 Mode17)
    {
        return EnabledUC7616(Mode17) && CVarContactUC7617.GetValueOnGameThread()!=0;
    }
    TAutoConsoleVariable<int32> CVarShotGateUC7616(TEXT("Soccer.UC7616.Enabled"),1,
        TEXT("Check the human shot before a running or recovery swing in mode 3. 0 restores UC7.6.1.5."));
    TAutoConsoleVariable<int32> CVarShotWaitUC682(TEXT("Soccer.UC682.Enabled"),1,
        TEXT("Adaptive contact for immediate human charged shot montages. 0 restores immediate dispatch."));
#if WITH_EDITOR && WITH_EDITORONLY_DATA
    TAutoConsoleVariable<int32> CVarHumanPredictionUC61(TEXT("Soccer.UC61.Enabled"),1,
        TEXT("1: human open-play autopass uniform frame position prediction; 0: UC6 continuous planning."));
    TAutoConsoleVariable<int32> CVarHumanAuditUC61(TEXT("Soccer.UC61.Audit"),1,
        TEXT("1: detailed human plan/contact export diagnostics; 0: keep only UC6 diagnostics."));
    TAutoConsoleVariable<int32> CVarHumanPoseUC62(TEXT("Soccer.UC62.Enabled"),1,
        TEXT("1: authored contact-window feet for human Running autopasses with UC61; 0: UC61 static marker feet."));
    TAutoConsoleVariable<int32> CVarHumanAuditUC62(TEXT("Soccer.UC62.Audit"),1,
        TEXT("1: UC62 pose comparison and ball horizon diagnostics during UC61 audit; 0: disable additional diagnostics."));
    TAutoConsoleVariable<int32> CVarHumanCollisionAuditUC63(TEXT("Soccer.UC63.Audit"),1,
        TEXT("1: export human native hits, movement blocks and diagnostic capsule sweeps; 0: off. Never affects gameplay."));
#endif

	// Limit additional rolling touch speed by the remaining target distance.
	// For dv/dt=-damping*v the asymptotic rolling travel is v/damping.
	// This is a conservative selection model, not a collision or arrival guarantee.
	float ChainedRollingInput34391(float BaseInput, float MaxInput, float PlayerSpeed,
		float Scale, float Damping, float Distance, float ArrivalRadius)
	{
		if (Scale <= .01f || Damping < .1f || Distance <= 0.f || MaxInput <= 0.f) return 0.f;
		const float Allowance = FMath::Clamp(ArrivalRadius * .5f, 0.f, 60.f);
		const float RangeCap = Damping * (Distance + Allowance) / Scale;
		const float CarryInput = (PlayerSpeed + FMath::Max(100.f, PlayerSpeed * .12f)) / Scale;
		const float ArrivalInput = Damping * FMath::Max(0.f, Distance - Allowance) / Scale;
		return FMath::Clamp(FMath::Max(FMath::Max(BaseInput, CarryInput), ArrivalInput), 0.f, FMath::Min(MaxInput, RangeCap));
	}

	const TCHAR* GetHumanPossessionDebugControlStateName(
		ESoccerPlayerControlState ControlState
	)
	{
		switch (ControlState)
		{
		case ESoccerPlayerControlState::Manual:
			return TEXT("Manual");
		case ESoccerPlayerControlState::ChasingBall:
			return TEXT("ChasingBall");
		case ESoccerPlayerControlState::PossessingBall:
			return TEXT("PossessingBall");
		case ESoccerPlayerControlState::DribbleTurning:
			return TEXT("DribbleTurning");
		case ESoccerPlayerControlState::Kicking:
			return TEXT("Kicking");
		default:
			return TEXT("Unknown");
		}
	}
}

AThirdPersonCppCharacter::AThirdPersonCppCharacter()
{
    LocomotionContact34223 = CreateDefaultSubobject<USoccerLocomotionContact34223Component>(TEXT("LocomotionContact34223"));
	SelectedMovementSpeed = JogSpeed;
	GetCharacterMovement()->MaxWalkSpeed = SelectedMovementSpeed;

	PrimaryActorTick.bCanEverTick = true;
	// set our turn rates for input
	BaseTurnRate = 45.f;

	// Don't rotate when the controller rotates. Let that just affect the camera.
	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;

	// Configure character movement
	GetCharacterMovement()->bOrientRotationToMovement = true; // Character moves in the direction of input...	
	GetCharacterMovement()->RotationRate = FRotator(0.0f, 540.0f, 0.0f); // ...at this rotation rate
	GetCharacterMovement()->JumpZVelocity = 600.f;
	GetCharacterMovement()->AirControl = 0.2f;

	GetCharacterMovement()->BrakingDecelerationWalking = 350.0f; ///////////////////////////////////// *** *** ***
	GetCharacterMovement()->GroundFriction = 4.0f;

	// Create a camera boom (pulls in towards the player if there is a collision)
	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(RootComponent);
	CameraBoom->TargetArmLength = 300.0f; // The camera follows at this distance behind the character
	// Sube la cï¿½mara.
	CameraBoom->SocketOffset = FVector(0.0f, 0.0f, 200.0f);

	// Baja el target/pivote de la cï¿½mara.
	CameraBoom->TargetOffset = FVector(0.0f, 0.0f, -80.0f);

	CameraBoom->bUsePawnControlRotation = true; // Rotate the arm based on the controller

	// Create a follow camera
	FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
	FollowCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName); // Attach the camera to the end of the boom and let the boom adjust to match the controller orientation
	FollowCamera->bUsePawnControlRotation = false; // Camera does not rotate relative to arm

	// Note: The skeletal mesh and anim blueprint references on the Mesh component (inherited from Character) 
	// are set in the derived blueprint asset named MyCharacter (to avoid direct content references in C++)

	PossessionIndicator = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PossessionIndicator"));
	PossessionIndicator->SetupAttachment(RootComponent);

	PossessionIndicator->SetRelativeLocation(FVector(0.0f, 0.0f, PossessionIndicatorHeight));

	// Esta rotaciï¿½n depende del mesh que uses.
	// Si usï¿½s un Cone de Unreal y apunta hacia arriba, esto lo da vuelta para que apunte hacia abajo.
	PossessionIndicator->SetRelativeRotation(FRotator(180.0f, 0.0f, 0.0f));

	PossessionIndicator->SetRelativeScale3D(PossessionIndicatorBaseScale);

	PossessionIndicator->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	PossessionIndicator->SetCollisionProfileName(TEXT("NoCollision"));
	PossessionIndicator->SetGenerateOverlapEvents(false);
	PossessionIndicator->SetHiddenInGame(true);
	PossessionIndicator->SetVisibility(false);
	PossessionIndicator->CastShadow = false;
}

//////////////////////////////////////////////////////////////////////////
// Input

void AThirdPersonCppCharacter::SetupPlayerInputComponent(class UInputComponent* PlayerInputComponent)
{
	// Set up gameplay key bindings
	check(PlayerInputComponent);
	PlayerInputComponent->BindAction(
		"Jump",
		IE_Pressed,
		this,
		&AThirdPersonCppCharacter::HandleHumanRunningJump
	);

	PlayerInputComponent->BindAxis("MoveForward", this, &AThirdPersonCppCharacter::MoveForward);
	PlayerInputComponent->BindAxis("MoveRight", this, &AThirdPersonCppCharacter::MoveRight);

	PlayerInputComponent->BindAction("SelectWalkSpeed", IE_Pressed, this, &AThirdPersonCppCharacter::SelectWalkSpeed);
	PlayerInputComponent->BindAction("SelectJogSpeed", IE_Pressed, this, &AThirdPersonCppCharacter::SelectJogSpeed);
	PlayerInputComponent->BindAction("SelectRunSpeed", IE_Pressed, this, &AThirdPersonCppCharacter::SelectRunSpeed);
	PlayerInputComponent->BindAction("SelectFastRunSpeed", IE_Pressed, this, &AThirdPersonCppCharacter::SelectFastRunSpeed);

	// We have 2 versions of the rotation bindings to handle different kinds of devices differently
	// "turn" handles devices that provide an absolute delta, such as a mouse.
	// "turnrate" is for devices that we choose to treat as a rate of change, such as an analog joystick
	PlayerInputComponent->BindAxis("Turn", this, &AThirdPersonCppCharacter::TurnCameraWithAcceleration);
	PlayerInputComponent->BindAxis("TurnRate", this, &AThirdPersonCppCharacter::TurnAtRate);
	PlayerInputComponent->BindAxis("LookUp", this, &AThirdPersonCppCharacter::MoveAimCursorVertical);
	PlayerInputComponent->BindAction("CameraRightSide", IE_Pressed, this, &AThirdPersonCppCharacter::SetCameraRightSide);
	PlayerInputComponent->BindAction("CameraRightSide", IE_Released, this, &AThirdPersonCppCharacter::ResetCameraBehind);

	PlayerInputComponent->BindAction("CameraFront", IE_Pressed, this, &AThirdPersonCppCharacter::SetCameraFront);
	PlayerInputComponent->BindAction("CameraFront", IE_Released, this, &AThirdPersonCppCharacter::ResetCameraBehind);

	PlayerInputComponent->BindAction("CameraLeftSide", IE_Pressed, this, &AThirdPersonCppCharacter::SetCameraLeftSide);
	PlayerInputComponent->BindAction("CameraLeftSide", IE_Released, this, &AThirdPersonCppCharacter::ResetCameraBehind);

	// handle touch devices
	PlayerInputComponent->BindTouch(IE_Pressed, this, &AThirdPersonCppCharacter::TouchStarted);
	PlayerInputComponent->BindTouch(IE_Released, this, &AThirdPersonCppCharacter::TouchStopped);

	// VR headset functionality
	PlayerInputComponent->BindAction("ResetVR", IE_Pressed, this, &AThirdPersonCppCharacter::OnResetVR);
	PlayerInputComponent->BindAction("StartBallControl", IE_Pressed, this, &AThirdPersonCppCharacter::StartBallControl);
	PlayerInputComponent->BindAction("Tackle", IE_Pressed, this, &AThirdPersonCppCharacter::HandleTackleInput);
	// Direct debug binding: no Project Settings Action Mapping is required.
	PlayerInputComponent->BindKey(EKeys::NumPadSix, IE_Pressed, this, &AThirdPersonCppCharacter::DebugStartOpponentPenalty);
	PlayerInputComponent->BindKey(EKeys::NumPadSeven, IE_Pressed, this, &AThirdPersonCppCharacter::DebugStartPlayerTeamPenalty);
	// F6: write live editor/Blueprint properties and movement samples to Saved/DribbleDiagnostics.
	PlayerInputComponent->BindKey(EKeys::F6, IE_Pressed, this, &AThirdPersonCppCharacter::ToggleDribbleComparison6F);

	// Stage 9N: the substitution debug keys (NumPad 0-5) were retired.
	// Human substitutions now use the N menu and the rival coach evaluates
	// substitutions automatically during the match.

	// Stage 12B: one dedicated toggle is available on keyboard and gamepad.
	// When the menu is open, UIOnly input means the widget owns the same keys
	// and closes itself; gameplay never receives menu-navigation buttons.
	FInputKeyBinding& FormationMenuKeyboardBinding = PlayerInputComponent->BindKey(
		EKeys::M,
		IE_Pressed,
		this,
		&AThirdPersonCppCharacter::ToggleFormationMenu
	);
	FormationMenuKeyboardBinding.bExecuteWhenPaused = true;

	FInputKeyBinding& FormationMenuGamepadBinding = PlayerInputComponent->BindKey(
		EKeys::Gamepad_Special_Right,
		IE_Pressed,
		this,
		&AThirdPersonCppCharacter::ToggleFormationMenu
	);
	FormationMenuGamepadBinding.bExecuteWhenPaused = true;

	// Stage 16C: compact four-preset selector. It uses a different dedicated
	// toggle from the full coach menu so both surfaces remain predictable.
	FInputKeyBinding& QuickTacticsKeyboardBinding = PlayerInputComponent->BindKey(
		EKeys::Tab,
		IE_Pressed,
		this,
		&AThirdPersonCppCharacter::ToggleQuickTacticsMenu
	);
	QuickTacticsKeyboardBinding.bExecuteWhenPaused = true;

	FInputKeyBinding& QuickTacticsGamepadBinding = PlayerInputComponent->BindKey(
		EKeys::Gamepad_Special_Left,
		IE_Pressed,
		this,
		&AThirdPersonCppCharacter::ToggleQuickTacticsMenu
	);
	QuickTacticsGamepadBinding.bExecuteWhenPaused = true;

	FInputKeyBinding& SubstitutionMenuKeyboardBinding = PlayerInputComponent->BindKey(
		EKeys::N,
		IE_Pressed,
		this,
		&AThirdPersonCppCharacter::ToggleSubstitutionMenu
	);
	SubstitutionMenuKeyboardBinding.bExecuteWhenPaused = true;
    // 5M: Escape/P and left-stick press open pause without stealing the
    // existing Start-button formation menu or Tab quick tactics.
    for (const FKey& PauseKey5M : {EKeys::Escape, EKeys::P, EKeys::Gamepad_LeftThumbstick})
    {
        FInputKeyBinding& PauseBinding5M = PlayerInputComponent->BindKey(
            PauseKey5M, IE_Pressed, this, PauseKey5M == EKeys::P
                ? &AThirdPersonCppCharacter::HandlePauseKeyP9
                : &AThirdPersonCppCharacter::ToggleMatchPause5M);
        PauseBinding5M.bExecuteWhenPaused = true;
    }
	PlayerInputComponent->BindAction("KickToTargetFollow", IE_Pressed, this, &AThirdPersonCppCharacter::HandleLeftClickTarget);
	PlayerInputComponent->BindAction("KickToTargetRelease", IE_Pressed, this, &AThirdPersonCppCharacter::StartChargedKickRelease);
	PlayerInputComponent->BindAction("KickToTargetRelease", IE_Released, this, &AThirdPersonCppCharacter::FinishChargedKickRelease);

	PlayerInputComponent->BindAction(
		"RequestNormalPass",
		IE_Pressed,
		this,
		&AThirdPersonCppCharacter::RequestNormalPassFromTeammate
	);

	PlayerInputComponent->BindAction(
		"RequestAerialPass",
		IE_Pressed,
		this,
		&AThirdPersonCppCharacter::RequestAerialPassFromTeammate
	);
}


void AThirdPersonCppCharacter::HandlePauseKeyP9()
{
    if (auto* Rondo = ASoccerRondoGameMode::Find(this))
    {
        Rondo->ReturnToMainMenu9();
        return;
    }
    ToggleMatchPause5M();
}

void AThirdPersonCppCharacter::ToggleMatchPause5M()
{
    APlayerController* PC5M = Cast<APlayerController>(GetController());
    if (PC5M)
    {
        if (AGameHUD* HUD5M = Cast<AGameHUD>(PC5M->GetHUD()))
            HUD5M->TogglePauseMenu5M();
    }
}

void AThirdPersonCppCharacter::ToggleFormationMenu()
{
	APlayerController* PlayerController = Cast<APlayerController>(Controller);
	if (PlayerController == nullptr)
	{
		return;
	}

	AGameHUD* GameHUD = Cast<AGameHUD>(PlayerController->GetHUD());
	if (GameHUD == nullptr)
	{
		return;
	}

	GameHUD->ToggleFormationMenu();
}

void AThirdPersonCppCharacter::ToggleQuickTacticsMenu()
{
	APlayerController* PlayerController = Cast<APlayerController>(Controller);
	if (PlayerController == nullptr)
	{
		return;
	}

	AGameHUD* GameHUD = Cast<AGameHUD>(PlayerController->GetHUD());
	if (GameHUD == nullptr)
	{
		return;
	}

	GameHUD->ToggleQuickTacticsMenu();
}

void AThirdPersonCppCharacter::ToggleSubstitutionMenu()
{
	APlayerController* PlayerController = Cast<APlayerController>(GetController());
	if (PlayerController == nullptr)
	{
		return;
	}
	AGameHUD* GameHUD = Cast<AGameHUD>(PlayerController->GetHUD());
	if (GameHUD != nullptr)
	{
		GameHUD->ToggleSubstitutionMenu();
	}
}

void AThirdPersonCppCharacter::DebugStartOpponentPenalty()
{
	UWorld* World = GetWorld();
	if (World == nullptr)
	{
		return;
	}

	for (TActorIterator<ASoccerMatchManager> It(World); It; ++It)
	{
		ASoccerMatchManager* SoccerMatchManager = *It;
		if (!IsValid(SoccerMatchManager))
		{
			continue;
		}

		SoccerMatchManager->DebugStartPenaltyKickForTeam(ESoccerTeam::OpponentTeam);
		return;
	}

	ASoccerDebugManager::Message(
		this,
		ESoccerDebugCategory::Restarts,
		TEXT("NUMPAD 6 PENAL TEST: no se encontro SoccerMatchManager"),
		FColor::Red
	);
}


void AThirdPersonCppCharacter::DebugStartPlayerTeamPenalty()
{
	UWorld* World = GetWorld();
	if (World == nullptr)
	{
		return;
	}

	for (TActorIterator<ASoccerMatchManager> It(World); It; ++It)
	{
		ASoccerMatchManager* SoccerMatchManager = *It;
		if (!IsValid(SoccerMatchManager))
		{
			continue;
		}

		SoccerMatchManager->DebugStartPenaltyKickForTeam(ESoccerTeam::PlayerTeam);
		return;
	}

	ASoccerDebugManager::Message(
		this,
		ESoccerDebugCategory::Restarts,
		TEXT("NUMPAD 7 PENAL TEST: no se encontro SoccerMatchManager"),
		FColor::Red
	);
}

void AThirdPersonCppCharacter::DebugCyclePlayerTeamOutgoingSubstitute()
{
	if (!IsValid(MatchManager))
	{
		FindMatchManager();
	}
	if (IsValid(MatchManager))
	{
		MatchManager->DebugCyclePlayerTeamOutgoingSubstitute();
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("[SubstitutionDebug] NUMPAD 1: SoccerMatchManager not found."));
	}
}

void AThirdPersonCppCharacter::DebugCyclePlayerTeamIncomingSubstitute()
{
	if (!IsValid(MatchManager))
	{
		FindMatchManager();
	}
	if (IsValid(MatchManager))
	{
		MatchManager->DebugCyclePlayerTeamIncomingSubstitute();
	}
}

void AThirdPersonCppCharacter::DebugConfirmPlayerTeamSubstitution()
{
	if (!IsValid(MatchManager))
	{
		FindMatchManager();
	}
	if (IsValid(MatchManager))
	{
		MatchManager->DebugConfirmPlayerTeamSubstitution();
	}
}

void AThirdPersonCppCharacter::DebugCancelPlayerTeamSubstitution()
{
	if (!IsValid(MatchManager))
	{
		FindMatchManager();
	}
	if (IsValid(MatchManager))
	{
		MatchManager->DebugCancelPlayerTeamSubstitution();
	}
}

void AThirdPersonCppCharacter::DebugRequestOpponentTeamSubstitution()
{
	if (!IsValid(MatchManager))
	{
		FindMatchManager();
	}
	if (IsValid(MatchManager))
	{
		MatchManager->DebugRequestAutomaticSubstitution(ESoccerTeam::OpponentTeam);
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("[SubstitutionDebug] NUMPAD 5: SoccerMatchManager not found."));
	}
}

void AThirdPersonCppCharacter::DebugForceOpponentCoachSubstitutionDecision()
{
	if (!IsValid(MatchManager))
	{
		FindMatchManager();
	}
	if (IsValid(MatchManager))
	{
		MatchManager->DebugForceOpponentCoachSubstitutionDecision();
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("[CoachSubstitutionEvaluation] NUMPAD 0: SoccerMatchManager not found."));
	}
}


void AThirdPersonCppCharacter::OnResetVR()
{
	// If ThirdPersonCpp is added to a project via 'Add Feature' in the Unreal Editor the dependency on HeadMountedDisplay in ThirdPersonCpp.Build.cs is not automatically propagated
	// and a linker error will result.
	// You will need to either:
	//		Add "HeadMountedDisplay" to [YourProject].Build.cs PublicDependencyModuleNames in order to build successfully (appropriate if supporting VR).
	// or:
	//		Comment or delete the call to ResetOrientationAndPosition below (appropriate if not supporting VR)
	UHeadMountedDisplayFunctionLibrary::ResetOrientationAndPosition();
}

void AThirdPersonCppCharacter::TouchStarted(ETouchIndex::Type FingerIndex, FVector Location)
{
		Jump();
}

void AThirdPersonCppCharacter::TouchStopped(ETouchIndex::Type FingerIndex, FVector Location)
{
		StopJumping();
}

void AThirdPersonCppCharacter::TurnAtRate(float Rate)
{
	// calculate delta for this frame from the rate information
	AddControllerYawInput(Rate * BaseTurnRate * GetWorld()->GetDeltaSeconds());
}

void AThirdPersonCppCharacter::MoveForward(float Value)
{
	if (IsTackleActive() || IsTackleFallReactionActive() || IsAerialActionLocked())
	{
		return;
	}

	if (
		IsValid(MatchManager) &&
		MatchManager->IsHumanThrowInMovementLocked(this)
	)
	{
		return;
	}

	LastMoveForwardInputValue = Value;
	UpdateChaseCancelIgnoreAfterInputChanged();

	if (FMath::IsNearlyZero(Value))
	{
		return;
	}

	if (Controller == nullptr)
	{
		return;
	}

	if (
		SoccerControlState == ESoccerPlayerControlState::Kicking ||
		SoccerControlState == ESoccerPlayerControlState::DribbleTurning
		)
	{
		return;
	}

	if (SoccerControlState == ESoccerPlayerControlState::ChasingBall ||
		(SoccerControlState == ESoccerPlayerControlState::Manual && HasRondoReleasedKick10()))
	{
		if (ShouldMovementInputCancelChase())
		{
			CancelBallChaseByManualInput();
		}
		else
		{
			return;
		}
	}

	if (
		SoccerControlState != ESoccerPlayerControlState::Manual &&
		SoccerControlState != ESoccerPlayerControlState::PossessingBall
		)
	{
		return;
	}

	FVector Direction;

	if (bCameraQuickViewActive)
	{
		Direction = GetActorForwardVector();
	}
	else
	{
		const FRotator Rotation = Controller->GetControlRotation();
		const FRotator YawRotation(0.0f, Rotation.Yaw, 0.0f);
		Direction = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::X);
	}

	if (SoccerControlState == ESoccerPlayerControlState::PossessingBall)
	{
		RegisterDribbleInput(Direction, Value);
		return;
	}

	AddMovementInput(Direction, Value);
}

void AThirdPersonCppCharacter::MoveRight(float Value)
{
	if (IsTackleActive() || IsTackleFallReactionActive() || IsAerialActionLocked())
	{
		return;
	}

	if (
		IsValid(MatchManager) &&
		MatchManager->IsHumanThrowInMovementLocked(this)
	)
	{
		return;
	}

	LastMoveRightInputValue = Value;
	UpdateChaseCancelIgnoreAfterInputChanged();

	if (FMath::IsNearlyZero(Value))
	{
		return;
	}

	if (Controller == nullptr)
	{
		return;
	}

	if (
		SoccerControlState == ESoccerPlayerControlState::Kicking ||
		SoccerControlState == ESoccerPlayerControlState::DribbleTurning
		)
	{
		return;
	}

	if (SoccerControlState == ESoccerPlayerControlState::ChasingBall ||
		(SoccerControlState == ESoccerPlayerControlState::Manual && HasRondoReleasedKick10()))
	{
		if (ShouldMovementInputCancelChase())
		{
			CancelBallChaseByManualInput();
		}
		else
		{
			return;
		}
	}

	if (
		SoccerControlState != ESoccerPlayerControlState::Manual &&
		SoccerControlState != ESoccerPlayerControlState::PossessingBall
		)
	{
		return;
	}

	const FRotator Rotation = Controller->GetControlRotation();
	const FRotator YawRotation(0.0f, Rotation.Yaw, 0.0f);
	const FVector Direction = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::Y);

	if (SoccerControlState == ESoccerPlayerControlState::PossessingBall)
	{
		RegisterDribbleInput(Direction, Value);
		return;
	}

	AddMovementInput(Direction, Value);
}

void AThirdPersonCppCharacter::RegisterDribbleInput(const FVector& Direction, float Value)
{
	if (FMath::IsNearlyZero(Value))
	{
		return;
	}

	FVector FlatDirection = Direction;
	FlatDirection.Z = 0.0f;
	FlatDirection = FlatDirection.GetSafeNormal();

	if (FlatDirection.IsNearlyZero())
	{
		return;
	}

	PendingDribbleInputDirection += FlatDirection * Value;
}

void AThirdPersonCppCharacter::AddScore(int32 Amount)
{
	Score += Amount;

	UE_LOG(LogTemp, Warning, TEXT("Player score: %d"), Score);

	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(
			-1,
			2.0f,
			FColor::Yellow,
			FString::Printf(TEXT("Puntaje total: %d"), Score)
		);
	}
}

int32 AThirdPersonCppCharacter::GetScore() const
{
	return Score;
}

bool AThirdPersonCppCharacter::IsPossessingBall() const
{
	return SoccerControlState == ESoccerPlayerControlState::PossessingBall;
}

bool AThirdPersonCppCharacter::HasHumanLogicalBallControl() const
{
	return
		SoccerControlState == ESoccerPlayerControlState::PossessingBall ||
		bHumanPhysicalActionRetainsLogicalPossession;
}

bool AThirdPersonCppCharacter::IsChasingBall() const
{
	return SoccerControlState == ESoccerPlayerControlState::ChasingBall;
}

bool AThirdPersonCppCharacter::IsKicking() const
{
	return SoccerControlState == ESoccerPlayerControlState::Kicking;
}

bool AThirdPersonCppCharacter::HasActiveHumanBallClaim() const
{
	if (!bHumanBallClaimActive)
	{
		return false;
	}

	return
		SoccerControlState == ESoccerPlayerControlState::ChasingBall ||
		SoccerControlState == ESoccerPlayerControlState::Kicking ||
		SoccerControlState == ESoccerPlayerControlState::DribbleTurning ||
		bIsHumanStealAttemptActive;
}

bool AThirdPersonCppCharacter::IsHumanJumpHeaderRequestActive() const
{
	return bHumanJumpHeaderRequestActive;
}

bool AThirdPersonCppCharacter::GetHumanJumpHeaderHUDStatus(
	FString& OutText,
	FLinearColor& OutColor
) const
{
	OutText.Reset();
	OutColor = FLinearColor::White;

	if (!bHumanJumpHeaderRequestActive)
	{
		return false;
	}

	if (!bHumanStandingHeaderFallback6AO1 && HeaderJumpKickMontage == nullptr)
	{
		OutText = TEXT("CABEZAZO: FALTA HEADER JUMP KICK MONTAGE");
		OutColor = FLinearColor(1.0f, 0.20f, 0.15f, 1.0f);
		return true;
	}

	if (!bHumanStandingHeaderFallback6AO1 && JumpHeaderKickContactTrackCurveTable == nullptr)
	{
		OutText = TEXT("CABEZAZO: FALTA CURVE TABLE DE SALTO");
		OutColor = FLinearColor(1.0f, 0.20f, 0.15f, 1.0f);
		return true;
	}

	if (GetMesh() == nullptr || GetMesh()->GetAnimInstance() == nullptr)
	{
		OutText = TEXT("CABEZAZO: FALTA ANIM INSTANCE");
		OutColor = FLinearColor(1.0f, 0.20f, 0.15f, 1.0f);
		return true;
	}

	switch (GetAerialActionPhase())
	{
	case ESoccerAerialActionPhase::Approaching:
		OutText = TEXT("CABEZAZO: YENDO AL PUNTO");
		OutColor = FLinearColor(1.0f, 0.72f, 0.15f, 1.0f);
		break;

	case ESoccerAerialActionPhase::WaitingToStart:
		OutText = bHumanStandingHeaderFallback6AO1 ? TEXT("CABEZAZO: ESPERANDO CONTACTO") : TEXT("CABEZAZO: ESPERANDO SALTO");
		OutColor = FLinearColor(1.0f, 0.88f, 0.25f, 1.0f);
		break;

	case ESoccerAerialActionPhase::Playing:
		OutText = TEXT("CABEZAZO: EN EJECUCION");
		OutColor = FLinearColor(0.30f, 1.0f, 0.35f, 1.0f);
		break;

	case ESoccerAerialActionPhase::None:
	default:
	{
		OutText = TEXT("CABEZAZO: BUSCANDO SOLUCION");
		OutColor = FLinearColor(0.35f, 0.80f, 1.0f, 1.0f);

		const UWorld* World = GetWorld();
		if (World != nullptr && HumanJumpHeaderRequestStartWorldTime >= 0.0f)
		{
			const float Remaining = FMath::Max(
				0.0f,
				HumanJumpHeaderPlanSearchTimeout -
					(World->GetTimeSeconds() - HumanJumpHeaderRequestStartWorldTime)
			);
			OutText += FString::Printf(TEXT("  %.1f s"), Remaining);
		}
		break;
	}
	}

	return true;
}

void AThirdPersonCppCharacter::NotifyHit(UPrimitiveComponent* SelfCompUC63,AActor* OtherActorUC63,
    UPrimitiveComponent* OtherCompUC63,bool bSelfMovedUC63,FVector HitLocationUC63,
    FVector HitNormalUC63,FVector NormalImpulseUC63,const FHitResult& HitUC63)
{
    if (Early91.Instance!=INDEX_NONE && FMath::Abs(HitNormalUC63.Z)<.75f) bEarlyBlocked91=true;
#if WITH_EDITOR && WITH_EDITORONLY_DATA
    RecordHumanCollisionUC63(false,SelfCompUC63,OtherActorUC63,OtherCompUC63,bSelfMovedUC63,
        HitLocationUC63,HitNormalUC63,NormalImpulseUC63,HitUC63);
#endif
    Super::NotifyHit(SelfCompUC63,OtherActorUC63,OtherCompUC63,bSelfMovedUC63,
        HitLocationUC63,HitNormalUC63,NormalImpulseUC63,HitUC63);
}

void AThirdPersonCppCharacter::MoveBlockedBy(const FHitResult& ImpactUC63)
{
    if (Early91.Instance!=INDEX_NONE && FMath::Abs(ImpactUC63.Normal.Z)<.75f) bEarlyBlocked91=true;
#if WITH_EDITOR && WITH_EDITORONLY_DATA
    // The CMC impact callback does not identify the self component or
    // provide a normal impulse. Keep those values explicitly unknown.
    RecordHumanCollisionUC63(true,nullptr,ImpactUC63.GetActor(),ImpactUC63.GetComponent(),true,
        ImpactUC63.ImpactPoint,ImpactUC63.Normal,FVector::ZeroVector,ImpactUC63);
#endif
    Super::MoveBlockedBy(ImpactUC63);
}

namespace SoccerCadenceUC72
{
    static TAutoConsoleVariable<int32> Enabled72(TEXT("Soccer.UC72.Enabled"),1,
        TEXT("Scale human locomotion cadence only. Zero restores the UC7.1 rate."));
    static TAutoConsoleVariable<float> Strength72(TEXT("Soccer.UC72.Strength"),1.f,
        TEXT("Fraction of the extra cadence, clamped to 0..1. Does not scale movement."));

    // Physical horizontal speed, not the selected speed limit or Blend Space grid.
    static float Target72(float Speed72,float Mix72)
    {
        if (!FMath::IsFinite(Speed72) || !FMath::IsFinite(Mix72) || Speed72<=0.f) return 1.f;
        static const float Anchors72[]={0.f,216.f,420.f,720.f,960.f};
        static const float Extra72[]={0.f,.08f,.15f,.12f,.18f};
        int32 End72=1;
        while (End72<4 && Speed72>Anchors72[End72]) ++End72;
        const float Lo72=Anchors72[End72-1];
        const float T72=FMath::Clamp((Speed72-Lo72)/(Anchors72[End72]-Lo72),0.f,1.f);
        const float Alpha72=T72*T72*(3.f-2.f*T72);
        const float Delta72=Extra72[End72-1]+(Extra72[End72]-Extra72[End72-1])*Alpha72;
        return FMath::Min(1.18f,1.f+FMath::Clamp(Mix72,0.f,1.f)*Delta72);
    }

    static float Smooth72(float Previous72,float Goal72,float Dt72)
    {
        if (!FMath::IsFinite(Previous72) || !FMath::IsFinite(Goal72) ||
            !FMath::IsFinite(Dt72) || Dt72<0.f) return 1.f;
        const float Weight72=1.f-FMath::Exp(-12.f*FMath::Min(Dt72,.1f));
        const float Value72=Previous72+(Goal72-Previous72)*Weight72;
        return FMath::Clamp(FMath::Abs(Value72-Goal72)<.0005f?Goal72:Value72,1.f,1.18f);
    }
}

namespace SoccerDriveConfig75
{
    TAutoConsoleVariable<int32> Mode(TEXT("Soccer.UC75.Mode"),0,
        TEXT("0 natural, 1 fixed test, 2 editor automatic running shots, 3 editor UC76 step sequence."));
    TAutoConsoleVariable<float> Percent(TEXT("Soccer.UC75.Percent"),5.f,
        TEXT("Fixed shortening percent, clamped to 0..50 in mode 1 only."));
    TAutoConsoleVariable<int32> Sync(TEXT("Soccer.UC75.Sync"),1,
        TEXT("1 match cadence to stride, 0 spatial test only."));
}

void AThirdPersonCppCharacter::UpdateCadenceUC72(float Dt72)
{
    // Called once per tick, including the tackle and aerial early returns.
    // The AnimBP reads the resulting scalar on its EventGraph only.
    const UCharacterMovementComponent* Move72=GetCharacterMovement();
    UAnimInstance* Anim72=GetMesh()?GetMesh()->GetAnimInstance():nullptr;
    int32 Why72=0;
    if (!SoccerCadenceUC72::Enabled72.GetValueOnGameThread()) Why72=1;
    else if (!IsPlayerControlled() || !IsValid(Anim72) || !IsValid(Move72)) Why72=2;
    else if (!Move72->IsMovingOnGround() || IsPlayingRootMotion()) Why72=3;
    else if (bHumanTurnPhysicsActive341 || ShouldForceDribbleTurnLocomotion() ||
        SoccerControlState==ESoccerPlayerControlState::DribbleTurning) Why72=4;
    else if (IsKicking() || bIsChargingKickRelease || bIsHumanStealAttemptActive ||
        IsTackleActive() || IsTackleFallReactionActive() || IsAerialActionQueuedOrPlaying() ||
        IsAerialActionLocked() || IsAerialActionApproaching() || IsAerialActionWaitingToStart()) Why72=5;
    else if (Anim72->IsAnyMontagePlaying() || Anim72->GetCurrentActiveMontage()) Why72=6;
    const float Mix72=SoccerCadenceUC72::Strength72.GetValueOnGameThread();
    const float Speed72=GetVelocity().Size2D();
    if (Why72==0 && (!FMath::IsFinite(Mix72) || Mix72<=0.f || !FMath::IsFinite(Speed72) ||
        Speed72<1.f)) Why72=7;
    const float Goal72=Why72==0?SoccerCadenceUC72::Target72(Speed72,Mix72):1.f;
    // Never carry a locomotion multiplier across a montage, tackle or disable.
    const int32 Mode75=SoccerDriveConfig75::Mode.GetValueOnGameThread();
    bool Active75=false;
#if WITH_EDITOR && WITH_EDITORONLY_DATA
    if (Mode75==2 && Stride75.Until>=0.f && IsValid(ControlledBall) && GetWorld())
    {
        Active75=PendingKickMode==ESoccerPendingKickMode::KickAndRelease &&
            OrderUC741==Stride75.Order && ControlledBall->GetUniqueID()==Stride75.Ball &&
            ControlledBall->GetTrajectoryRevision()==Stride75.Revision &&
            FMath::Abs(PendingKickTarget.X-Stride75.TargetX)<=1.f &&
            FMath::Abs(PendingKickTarget.Y-Stride75.TargetY)<=1.f &&
            GetWorld()->GetTimeSeconds()<=Stride75.Until;
    }
#endif
    Stride75.Base=Why72==0?SoccerCadenceUC72::Smooth72(Stride75.Base,Goal72,Dt72):1.f;
    Stride75.Tick(Mode75,SoccerDriveConfig75::Percent.GetValueOnGameThread(),
        SoccerDriveConfig75::Sync.GetValueOnGameThread()!=0,Why72==0 && Speed72>=190.f,Dt72,Active75);
#if WITH_EDITOR && WITH_EDITORONLY_DATA
    auto& Seq76=Sequence76;
    if (Seq76.Running())
    {
        const FVector Vel76=GetVelocity();
        int32 End76=0;
        if (Mode75!=3 || !Stride75.Connected || !SoccerDriveConfig75::Sync.GetValueOnGameThread()) End76=1;
        else if (Why72!=0 || PendingKickMode!=ESoccerPendingKickMode::KickAndRelease) End76=2;
        else if (OrderUC741!=Seq76.Order || !IsValid(ControlledBall) ||
            ControlledBall->GetUniqueID()!=Seq76.Ball || ControlledBall->GetTrajectoryRevision()!=Seq76.Revision ||
            PendingKickTarget.ContainsNaN() || FMath::Abs(PendingKickTarget.X-Seq76.AimX)>1.f ||
            FMath::Abs(PendingKickTarget.Y-Seq76.AimY)>1.f) End76=3;
        else if (Speed72<930.f || Speed72>985.f ||
            Vel76.X*Seq76.AxisX+Vel76.Y*Seq76.AxisY<.985f*Speed72) End76=4;
        else if (!(Dt72>0.f && Dt72<=.080f)) End76=5;
        else
        {
            Stride75.Goal=.01f*Seq76.Plan->CutPercent(Seq76.Index);
            Stride75.Extra=Seq76.Advance(Dt72);
            Stride75.Amount=1.f-1.f/Stride75.Extra;
            if (!Seq76.Running()) End76=6;
        }
        if (End76)
        {
            SOCCER_TRACE_EVENT83(this,0,INDEX_NONE,TEXT("HUMAN_UC76_END"),
                FString::Printf(TEXT("order=%u src=%u reason=%d why=%d completed=%d elapsedMs=%.3f speed=%.2f"),
                Seq76.Order,Seq76.Source,End76,Why72,Seq76.Index,1000.f*Seq76.Elapsed,Speed72));
            Seq76.Index=Seq76.Plan->Count;
        }
    }
#endif
    HumanCadenceUC72=Stride75.Base*Stride75.Extra;
#if WITH_EDITOR && WITH_EDITORONLY_DATA
    CadenceReasonUC72=Why72;
    CadenceTargetUC72=Goal72*Stride75.Extra;
#endif
}

void AThirdPersonCppCharacter::Tick(float DeltaTime)
{
    ReleaseSteeringUC6842();
    UC12DriveCap=-1.f;
	Super::Tick(DeltaTime);
#if WITH_EDITOR && WITH_EDITORONLY_DATA
    UpdateHumanHistoryUC6(DeltaTime);
    UpdateHumanCollisionFrameUC63();
    ReportPostNotifyPose34310538524();
#endif
    if (LocomotionContact34223 && LocomotionContact34223->bLogLocomotionContact34223)
    {
        ASoccerBall* Ball34223 = ControlledBall;
        if (!IsValid(Ball34223))
        {
            if (auto* Rondo34223 = ASoccerRondoGameMode::Find(this)) Ball34223 = Rondo34223->GetBall();
            else if (IsValid(MatchManager)) Ball34223 = MatchManager->GetSoccerBall();
        }
        LocomotionContact34223->SetObservedBall34223(IsValid(Ball34223) ? Ball34223 : nullptr);
    }
#if WITH_EDITOR && WITH_EDITORONLY_DATA
    if (bLogHumanTurnGeometry3421 && !bHumanTurnGeometryReported3421 &&
        IsLocallyControlled() && Cast<APlayerController>(GetController()))
    {
        bHumanTurnGeometryReported3421 = true;
        UAnimMontage* Montages3421[] = {
            NormalRunDribbleTurnLeft45To90Montage, NormalRunDribbleTurnRight45To90Montage,
            NormalRunDribbleTurnLeftOver90Montage, NormalRunDribbleTurnRightOver90Montage,
            StrongRunDribbleTurnLeft45To90Montage, StrongRunDribbleTurnRight45To90Montage,
            StrongRunDribbleTurnLeftOver90Montage, StrongRunDribbleTurnRightOver90Montage
        };
        int32 Valid3421 = 0;
        UE_LOG(LogTemp, Display, TEXT("[TurnGeo3421] BEGIN actor=%s"), *GetName());
        for (int32 Index3421 = 0; Index3421 < UE_ARRAY_COUNT(Montages3421); ++Index3421)
            if (SoccerTurnGeometry3421::ReportMontage(this, GetMesh(), Montages3421[Index3421], Index3421+1))
                ++Valid3421;
        UE_LOG(LogTemp, Display, TEXT("[TurnGeo3421] REPORT valid=%d total=8"), Valid3421);
    }
#endif
    if (bHumanTurnNotifyMode34 && SoccerControlState != ESoccerPlayerControlState::DribbleTurning)
        AbortHumanTurnContact34();
	if ((bFreeShotPlanValid6AO5 || bFreeShotPrepared6AO5 || FreeShotDetourPhase6AO5 != 0) &&
		(SoccerControlState != ESoccerPlayerControlState::ChasingBall ||
		 PendingKickMode != ESoccerPendingKickMode::KickAndRelease ||
		 bIsChargingKickRelease || IsTackleActive() || IsTackleFallReactionActive() ||
		 IsAerialActionQueuedOrPlaying() || bIsHumanStealAttemptActive))
	{
		ResetFreeShotPlan6AO5();
	}
	bFreeChargedShotFastRun6AO3 = false;
	UpdateDribbleComparison6F(DeltaTime);

	// Restarts and goalkeeper hand possession are authoritative. Clear any
	// direct ball action immediately, before assisted aerial/chase logic has a
	// chance to update. This also makes the cleanup resilient to a restriction
	// that begins after the user's click was already pressed.
	if (!IsHumanBallActionAllowedNow())
	{
		// After a legal human set-piece impact the no-retouch rule becomes active
		// immediately. Preserve only the already-completed kick montage; new ball
		// actions remain blocked until another player touches the ball.
		const bool bPreserveCompletedRestartKickAnimation =
			SoccerControlState == ESoccerPlayerControlState::Kicking &&
			bActiveKickHasImpactedBall &&
			bActiveKickWasHumanRestartExecution;

		if (!bPreserveCompletedRestartKickAnimation)
		{
			ClearBallActionsForMatchRestriction();
		}
	}

	/*
	 * ASoccerCharacterBase updates/cancels the predictive aerial plan in its
	 * Tick. Observe the result before processing human locomotion so a lost
	 * jump-header solution cannot leave a stale target or charge armed.
	 */
	LogHumanAerialPhase6AO1();
	UpdateRondoReleasedKick10();
	UpdateHumanJumpHeaderRequestLifecycle(DeltaTime);
	UpdateAutoPassRecovery34392();
	if (AutoPassPreparation34310532.IsActive())
	{
		const TCHAR* Failure=TEXT("STATE");
		if (!CanPrepareTurn343102(&Failure))
		{
			if (bLogDynamicTurnPreparation343103)
				UE_LOG(LogTemp,Display,TEXT("[HumanPrep343103] STATE id=%u why=%s"),AutoPassPreparation34310532.GetId(),Failure);
			CancelTurnPreparation343102(TEXT("STATE"));
		}
	}
	if (PreBrakeTime34310 >= 0.f && (!bUsePreBrakeTurn34310 ||
		SoccerControlState != ESoccerPlayerControlState::ChasingBall ||
		PendingKickMode != ESoccerPendingKickMode::KickAndFollow || !bIsAutoPassFollowActive ||
		!IsValid(ControlledBall) || PreBrakeBall34310.Get() != ControlledBall ||
		PreBrakeRevision34310 != ControlledBall->GetTrajectoryRevision() ||
		PreBrakeSequence34310 != ChainedAutoPassSequence3439 ||
		FVector::DistSquared2D(PreBrakeTarget34310, PendingKickTarget) > 1.f ||
		IsTackleActive() || IsTackleFallReactionActive() || IsAerialActionQueuedOrPlaying() ||
		!HasActiveHumanBallClaim() || !GetWorld() || GetWorld()->GetTimeSeconds() - PreBrakeTime34310 > .25f))
		ResetPreBrakeTurn34310();

    if (SoccerControlState!=ESoccerPlayerControlState::Kicking || IsTackleActive() ||
        IsTackleFallReactionActive() || IsAerialActionLocked() || IsAerialActionApproaching() ||
        IsAerialActionWaitingToStart() || bIsHumanStealAttemptActive)
        UC42CarryBall.Reset();
	if (IsTackleActive() || IsTackleFallReactionActive())
	{
        SoccerTurnMovement34310534::RestoreRotation(*this,bUC4RotationOwned,
            bUC4OldOrient,bUC4OldDesired,bUC4OldControllerYaw);
		PendingDribbleInputDirection = FVector::ZeroVector;
		UpdatePlayerEnergy(DeltaTime);
		UpdateCameraQuickView(DeltaTime);
		UpdatePossessionIndicator();

		UpdateCadenceUC72(DeltaTime);
		SetSoccerAnimationState(
			false,
			false,
			false,
			GetPlayerEnergyPercent(),
			false,
			0.0f
		);
		return;
	}

	if (IsAerialActionLocked())
	{
        SoccerTurnMovement34310534::RestoreRotation(*this,bUC4RotationOwned,
            bUC4OldOrient,bUC4OldDesired,bUC4OldControllerYaw);
		PendingDribbleInputDirection = FVector::ZeroVector;
		UpdatePlayerEnergy(DeltaTime);
		UpdateCameraQuickView(DeltaTime);
		UpdatePossessionIndicator();

		UpdateCadenceUC72(DeltaTime);
		SetSoccerAnimationState(
			false,
			false,
			false,
			GetPlayerEnergyPercent(),
			false,
			0.0f
		);
		return;
	}

	// Si estï¿½ activo el intento de robo humano, este sistema toma control
	// del movimiento hacia la pelota del bot rival.
	if (IsAerialActionApproaching())
	{
		MoveTowardAerialPreparation();
	}
	else if (IsAerialActionWaitingToStart())
	{
		if (UCharacterMovementComponent* Movement = GetCharacterMovement())
		{
			Movement->StopMovementImmediately();
		}
	}
	else if (bIsHumanStealAttemptActive)
	{
		UpdateHumanStealAttempt();
	}
	else if (SoccerControlState == ESoccerPlayerControlState::ChasingBall)
	{
		MoveTowardBall();
	}
	else if (SoccerControlState == ESoccerPlayerControlState::PossessingBall)
	{
		UpdatePhysicalDribbleControl();
	}
	else if (SoccerControlState == ESoccerPlayerControlState::DribbleTurning)
	{
		// The montage follows the live ball. Physical contact is validated at
		// the authored impact instant; the ball is never pinned to the player.
	}
	else if (SoccerControlState == ESoccerPlayerControlState::Kicking)
	{
		// Open-play kicks no longer drag the ball through the montage. Restarts
		// remain stationary because their state owns the legal restart position.
        UpdateUC42KickCarry();
	}

	UpdateStrongRunDribbleTurnActorRotation(DeltaTime);
	UpdateNormalRunDribbleTurnActorRotation(DeltaTime);

	UpdateStrongRunDribbleTurnMovement(DeltaTime);
	UpdateNormalRunDribbleTurnMovement(DeltaTime);

    if (Early91.Instance!=INDEX_NONE && (CheckedFrame91!=GFrameCounter || !ValidLeadUC68791()))
        EndLeadUC68791(TEXT("CHASE_END"));
	UpdateControlledReceptionCarry();

	UpdatePlayerEnergy(DeltaTime);

	UpdateCameraQuickView(DeltaTime);

	UpdatePossessionIndicator();
	
	UpdateCadenceUC72(DeltaTime);
	SetSoccerAnimationState(
		IsPossessingBall(),
		IsChasingBall(),
		IsKicking(),
		GetPlayerEnergyPercent(),
		ShouldForceDribbleTurnLocomotion(),
		GetForcedDribbleTurnLocomotionSpeed()
	);
}

void AThirdPersonCppCharacter::UpdatePossessionIndicator()
{
	UpdateHumanPossessionDebugSnapshot();

	if (PossessionIndicator == nullptr)
	{
		return;
	}

	const bool bShouldShowIndicator = HasHumanLogicalBallControl();

	PossessionIndicator->SetHiddenInGame(!bShouldShowIndicator);
	PossessionIndicator->SetVisibility(bShouldShowIndicator, true);

	if (!bShouldShowIndicator)
	{
		return;
	}

	const float CurrentTime =
		GetWorld() != nullptr
		? GetWorld()->GetTimeSeconds()
		: 0.0f;

	const float Pulse =
		1.0f
		+ FMath::Sin(CurrentTime * PossessionIndicatorPulseSpeed * 2.0f * PI)
		* PossessionIndicatorPulseAmount;

	const float BobOffset =
		FMath::Sin(CurrentTime * PossessionIndicatorBobSpeed * 2.0f * PI)
		* PossessionIndicatorBobHeight;

	PossessionIndicator->SetRelativeLocation(
		FVector(
			0.0f,
			0.0f,
			PossessionIndicatorHeight + BobOffset
		)
	);

	PossessionIndicator->SetRelativeScale3D(
		PossessionIndicatorBaseScale * Pulse
	);
}

void AThirdPersonCppCharacter::UpdateHumanPossessionDebugSnapshot()
{
	if (!bDebugHumanPossession)
	{
		bHumanPossessionDebugSnapshotInitialized = false;
		bHumanPossessionDebugLastManagerOwnedByHuman = false;
		bHumanPossessionDebugLastIndicatorExpected = false;
		return;
	}

	ASoccerCharacterBase* ManagerOwner =
		IsValid(MatchManager)
		? MatchManager->GetPossessingCharacter()
		: nullptr;
	const bool bManagerOwnedByHuman = ManagerOwner == this;
	const bool bIndicatorExpected = HasHumanLogicalBallControl();

	if (!bHumanPossessionDebugSnapshotInitialized)
	{
		bHumanPossessionDebugSnapshotInitialized = true;
		HumanPossessionDebugLastControlState = SoccerControlState;
		bHumanPossessionDebugLastManagerOwnedByHuman = bManagerOwnedByHuman;
		bHumanPossessionDebugLastIndicatorExpected = bIndicatorExpected;
		LogHumanPossessionDebugEvent(TEXT("SNAPSHOT"), TEXT("DebugEnabled"));
		return;
	}

	const bool bStateChanged =
		HumanPossessionDebugLastControlState != SoccerControlState;
	const bool bManagerOwnershipChanged =
		bHumanPossessionDebugLastManagerOwnedByHuman != bManagerOwnedByHuman;
	const bool bIndicatorChanged =
		bHumanPossessionDebugLastIndicatorExpected != bIndicatorExpected;

	if (bStateChanged || bManagerOwnershipChanged || bIndicatorChanged)
	{
		FString Reason;
		if (bStateChanged)
		{
			Reason = FString::Printf(
				TEXT("ControlState:%s->%s"),
				GetHumanPossessionDebugControlStateName(
					HumanPossessionDebugLastControlState
				),
				GetHumanPossessionDebugControlStateName(SoccerControlState)
			);
		}
		if (bManagerOwnershipChanged)
		{
			const FString ManagerTransition = FString::Printf(
				TEXT("ManagerOwnership:%s->%s"),
				bHumanPossessionDebugLastManagerOwnedByHuman
					? TEXT("YES")
					: TEXT("NO"),
				bManagerOwnedByHuman ? TEXT("YES") : TEXT("NO")
			);
			if (!Reason.IsEmpty())
			{
				Reason += TEXT("+");
			}
			Reason += ManagerTransition;
		}
		if (bIndicatorChanged)
		{
			const FString IndicatorTransition = FString::Printf(
				TEXT("Indicator:%s->%s"),
				bHumanPossessionDebugLastIndicatorExpected
					? TEXT("ON")
					: TEXT("OFF"),
				bIndicatorExpected ? TEXT("ON") : TEXT("OFF")
			);
			if (!Reason.IsEmpty())
			{
				Reason += TEXT("+");
			}
			Reason += IndicatorTransition;
		}

		LogHumanPossessionDebugEvent(TEXT("SNAPSHOT"), *Reason);
	}

	HumanPossessionDebugLastControlState = SoccerControlState;
	bHumanPossessionDebugLastManagerOwnedByHuman = bManagerOwnedByHuman;
	bHumanPossessionDebugLastIndicatorExpected = bIndicatorExpected;
}

void AThirdPersonCppCharacter::LogHumanPossessionDebugEvent(
	const TCHAR* Event,
	const TCHAR* Reason,
	const FVector& ReferenceDirection
)
{
	if (!bDebugHumanPossession)
	{
		return;
	}

	const TCHAR* StateName =
		GetHumanPossessionDebugControlStateName(SoccerControlState);

	ASoccerCharacterBase* ManagerOwner =
		IsValid(MatchManager)
		? MatchManager->GetPossessingCharacter()
		: nullptr;
	const bool bManagerOwnedByHuman = ManagerOwner == this;
	FString ManagerOwnerName = TEXT("NO_MANAGER");
	if (IsValid(MatchManager))
	{
		if (!IsValid(ManagerOwner))
		{
			ManagerOwnerName = TEXT("None");
		}
		else if (ManagerOwner == this)
		{
			ManagerOwnerName = TEXT("Human");
		}
		else
		{
			ManagerOwnerName = GetNameSafe(ManagerOwner);
		}
	}

	FVector SafeReferenceDirection = ReferenceDirection;
	SafeReferenceDirection.Z = 0.0f;
	SafeReferenceDirection = SafeReferenceDirection.GetSafeNormal();
	if (
		SafeReferenceDirection.IsNearlyZero() &&
		bHumanDribbleRepositionPreparedTouch
	)
	{
		SafeReferenceDirection = HumanDribbleRepositionPreparedDirection;
		SafeReferenceDirection.Z = 0.0f;
		SafeReferenceDirection = SafeReferenceDirection.GetSafeNormal();
	}
	if (SafeReferenceDirection.IsNearlyZero() && bHasDesiredDribbleDirection)
	{
		SafeReferenceDirection = DesiredDribbleDirection;
		SafeReferenceDirection.Z = 0.0f;
		SafeReferenceDirection = SafeReferenceDirection.GetSafeNormal();
	}
	if (SafeReferenceDirection.IsNearlyZero())
	{
		SafeReferenceDirection = CurrentDribbleDirection;
		SafeReferenceDirection.Z = 0.0f;
		SafeReferenceDirection = SafeReferenceDirection.GetSafeNormal();
	}
	if (SafeReferenceDirection.IsNearlyZero())
	{
		SafeReferenceDirection = GetActorForwardVector();
		SafeReferenceDirection.Z = 0.0f;
		SafeReferenceDirection = SafeReferenceDirection.GetSafeNormal();
	}

	const bool bHasBall = IsValid(ControlledBall);
	float HorizontalDistance = -1.0f;
	float BallHeightFromGround = -1.0f;
	float BallSpeed2D = -1.0f;
	float BallVerticalSpeed = 0.0f;
	float ForwardDistance = 0.0f;
	float LateralDistance = 0.0f;
	float DistanceToTouchPoint = -1.0f;
	float BallTravelSinceLastTouch = -1.0f;
	bool bFootContact = false;
	bool bPlayableHeight = false;
	bool bDirectionalContact = false;
	FString BallName = TEXT("None");

	if (bHasBall)
	{
		BallName = GetNameSafe(ControlledBall);
		FVector ToBall = ControlledBall->GetActorLocation() - GetActorLocation();
		ToBall.Z = 0.0f;
		HorizontalDistance = ToBall.Size();

		float CharacterGroundZ = GetActorLocation().Z - 96.0f;
		if (const UCapsuleComponent* CharacterCapsule = GetCapsuleComponent())
		{
			CharacterGroundZ =
				GetActorLocation().Z -
				CharacterCapsule->GetScaledCapsuleHalfHeight();
		}
		BallHeightFromGround =
			ControlledBall->GetActorLocation().Z - CharacterGroundZ;

		const FVector BallPhysicsVelocity =
			ControlledBall->GetBallPhysicsVelocity();
		BallSpeed2D = BallPhysicsVelocity.Size2D();
		BallVerticalSpeed = BallPhysicsVelocity.Z;

		const FVector ReferenceRight = FVector::CrossProduct(
			FVector::UpVector,
			SafeReferenceDirection
		).GetSafeNormal();
		ForwardDistance = FVector::DotProduct(ToBall, SafeReferenceDirection);
		LateralDistance = FMath::Abs(FVector::DotProduct(ToBall, ReferenceRight));

		FVector TouchPointDirection = ToBall.GetSafeNormal();
		if (TouchPointDirection.IsNearlyZero())
		{
			TouchPointDirection = SafeReferenceDirection;
		}
		const FVector TouchPoint =
			GetActorLocation() +
			TouchPointDirection * DribbleForwardExtraOffset;
		DistanceToTouchPoint = FVector::Dist2D(
			TouchPoint,
			ControlledBall->GetActorLocation()
		);
		BallTravelSinceLastTouch = FVector::Dist2D(
			ControlledBall->GetActorLocation(),
			LastDribbleTouchBallLocation
		);

		bFootContact = IsBallWithinHumanFootPhysicalContact(ControlledBall);
		bPlayableHeight = IsBallAtPlayablePossessionHeight(ControlledBall);
		bDirectionalContact = IsBallWithinHumanDribbleTurnContact(
			ControlledBall,
			SafeReferenceDirection
		);
	}

	const float PhysicalPossessionDistance = FMath::Min(
		FMath::Max(1.0f, DribbleMaxPossessionDistance),
		FMath::Max(1.0f, HumanPhysicalPossessionMaxDistance)
	);
	const float PlayableMaximumHeight = FMath::Min(
		FMath::Max(10.0f, BallPossessionMaxHeight),
		FMath::Max(10.0f, HumanFootContactMaximumHeight)
	);
	const float MaximumDirectionalLateralDistance = FMath::Min(
		FMath::Max(1.0f, HumanDribbleTurnContactMaxLateralOffset),
		FMath::Max(1.0f, GetHumanFootImpactMaxDistance3432())
	);
	const float CurrentTime = GetWorld() != nullptr
		? GetWorld()->GetTimeSeconds()
		: 0.0f;
	const float TimeSinceLastTouch = CurrentTime - LastDribbleTouchTime;
	const bool bCooldownReady =
		TimeSinceLastTouch >= DribbleTouchCooldown;
	const bool bTouchPointReady =
		DistanceToTouchPoint >= 0.0f &&
		DistanceToTouchPoint <= DribbleTouchDistance;
	const bool bIndicatorExpected = HasHumanLogicalBallControl();

	++HumanPossessionDebugEventSequence;
	UE_LOG(
		LogTemp,
		Warning,
		TEXT("[HumanPossessionDebug] seq=%d event=%s reason=%s state=%s indicatorExpected=%s actionReservation=%s managerOwner=%s managerOwnsHuman=%s ball=%s dist=%.1f possessionMax=%.1f footContact=%s footMax=%.1f height=%.1f footHeight=[%.1f,%.1f] playableHeight=%s playableRange=[-20.0,%.1f] forward=%.1f lateral=%.1f directionalContact=%s rearTolerance=%.1f lateralMax=%.1f playerSpeed=%.1f ballSpeed=%.1f ballVz=%.1f touchPointReady=%s touchPointDist=%.1f touchRadius=%.1f cooldownReady=%s canTouch=%s sinceTouch=%.3f maxWait=%.3f travel=%.1f rearm=%.1f stuckLimit=%.1f reposition=%s prepared=%s"),
		HumanPossessionDebugEventSequence,
		Event != nullptr ? Event : TEXT("Unknown"),
		Reason != nullptr ? Reason : TEXT("Unspecified"),
		StateName,
		bIndicatorExpected ? TEXT("ON") : TEXT("OFF"),
		bHumanPhysicalActionRetainsLogicalPossession ? TEXT("YES") : TEXT("NO"),
		*ManagerOwnerName,
		bManagerOwnedByHuman ? TEXT("YES") : TEXT("NO"),
		*BallName,
		HorizontalDistance,
		PhysicalPossessionDistance,
		bFootContact ? TEXT("YES") : TEXT("NO"),
		GetHumanFootImpactMaxDistance3432(),
		BallHeightFromGround,
		HumanFootContactMinimumHeight,
		HumanFootContactMaximumHeight,
		bPlayableHeight ? TEXT("YES") : TEXT("NO"),
		PlayableMaximumHeight,
		ForwardDistance,
		LateralDistance,
		bDirectionalContact ? TEXT("YES") : TEXT("NO"),
		HumanDribbleTurnContactRearTolerance,
		MaximumDirectionalLateralDistance,
		GetVelocity().Size2D(),
		BallSpeed2D,
		BallVerticalSpeed,
		bTouchPointReady ? TEXT("YES") : TEXT("NO"),
		DistanceToTouchPoint,
		DribbleTouchDistance,
		bCooldownReady ? TEXT("YES") : TEXT("NO"),
		bCanDribbleTouch ? TEXT("YES") : TEXT("NO"),
		TimeSinceLastTouch,
		DribbleMaxTouchWaitTime,
		BallTravelSinceLastTouch,
		DribbleRearmDistance,
		DribbleStuckBallSpeed,
		bHumanDribbleRepositioningBehindBall ? TEXT("YES") : TEXT("NO"),
		bHumanDribbleRepositionPreparedTouch ? TEXT("YES") : TEXT("NO")
	);
}

AActor* AThirdPersonCppCharacter::SpawnTargetMarker(
	TSubclassOf<AActor> MarkerClass,
	const FVector& TargetLocation
)
{
	if (GetWorld() == nullptr || MarkerClass == nullptr)
	{
		return nullptr;
	}

	FVector MarkerLocation = TargetLocation;
	MarkerLocation.Z += KickTargetMarkerGroundOffset;

	FActorSpawnParameters SpawnParams;
	SpawnParams.Owner = this;
	SpawnParams.Instigator = GetInstigator();
	SpawnParams.SpawnCollisionHandlingOverride =
		ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	AActor* SpawnedMarker = GetWorld()->SpawnActor<AActor>(
		MarkerClass,
		MarkerLocation,
		FRotator::ZeroRotator,
		SpawnParams
	);

	DisableMarkerCollision(SpawnedMarker);

	return SpawnedMarker;
}

void AThirdPersonCppCharacter::ShowAutoPassTargetMarker(const FVector& TargetLocation)
{
	if (AutoPassTargetCrossMarkerClass == nullptr)
	{
		if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(
				-1,
				2.0f,
				FColor::Red,
				TEXT("AutoPassTargetCrossMarkerClass es nullptr. Asignar BP azul en el Blueprint del personaje.")
			);
		}

		return;
	}

	HideAutoPassTargetMarker();

	ActiveAutoPassTargetMarker =
		SpawnTargetMarker(AutoPassTargetCrossMarkerClass, TargetLocation);

	if (ActiveAutoPassTargetMarker == nullptr)
	{
		return;
	}

	GetWorldTimerManager().SetTimer(
		AutoPassTargetMarkerTimerHandle,
		this,
		&AThirdPersonCppCharacter::HideAutoPassTargetMarker,
		KickTargetMarkerLifeTime,
		false
	);
}

void AThirdPersonCppCharacter::HideAutoPassTargetMarker()
{
	GetWorldTimerManager().ClearTimer(AutoPassTargetMarkerTimerHandle);

	if (ActiveAutoPassTargetMarker != nullptr)
	{
		ActiveAutoPassTargetMarker->Destroy();
		ActiveAutoPassTargetMarker = nullptr;
	}
}

void AThirdPersonCppCharacter::ShowReleaseTargetMarker(const FVector& TargetLocation)
{
	if (ReleaseTargetCrossMarkerClass == nullptr)
	{
		if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(
				-1,
				2.0f,
				FColor::Red,
				TEXT("ReleaseTargetCrossMarkerClass es nullptr. Asignar BP verde en el Blueprint del personaje.")
			);
		}

		return;
	}

	HideReleaseTargetMarker();

	ActiveReleaseTargetMarker =
		SpawnTargetMarker(ReleaseTargetCrossMarkerClass, TargetLocation);

	if (ActiveReleaseTargetMarker == nullptr)
	{
		return;
	}

	// A released Rondo shot owns its marker until contact or its deadline.
	if (HasRondoReleasedKick10())
	{
		ActiveReleaseTargetMarker->SetLifeSpan(0.f);
		return;
	}
	GetWorldTimerManager().SetTimer(
		ReleaseTargetMarkerTimerHandle,
		this,
		&AThirdPersonCppCharacter::HideReleaseTargetMarker,
		KickTargetMarkerLifeTime,
		false
	);
}

void AThirdPersonCppCharacter::HideReleaseTargetMarker()
{
	GetWorldTimerManager().ClearTimer(ReleaseTargetMarkerTimerHandle);

	if (ActiveReleaseTargetMarker != nullptr)
	{
		ActiveReleaseTargetMarker->Destroy();
		ActiveReleaseTargetMarker = nullptr;
	}
}

void AThirdPersonCppCharacter::DisableMarkerCollision(AActor* MarkerActor) const
{
	if (MarkerActor == nullptr)
	{
		return;
	}

	MarkerActor->SetActorEnableCollision(false);

	TArray<UPrimitiveComponent*> PrimitiveComponents;
	MarkerActor->GetComponents<UPrimitiveComponent>(PrimitiveComponents);

	for (UPrimitiveComponent* PrimitiveComponent : PrimitiveComponents)
	{
		if (PrimitiveComponent == nullptr)
		{
			continue;
		}

		PrimitiveComponent->SetCollisionProfileName(TEXT("NoCollision"));
		PrimitiveComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		PrimitiveComponent->SetCollisionResponseToAllChannels(ECR_Ignore);
		PrimitiveComponent->SetGenerateOverlapEvents(false);
	}
}

void AThirdPersonCppCharacter::SetSelectedMovementSpeed(float NewSpeed, const FString& SpeedLabel)
{
	SelectedMovementSpeed = NewSpeed;

	if (
		SoccerControlState == ESoccerPlayerControlState::Manual ||
		SoccerControlState == ESoccerPlayerControlState::PossessingBall ||
		SoccerControlState == ESoccerPlayerControlState::ChasingBall
		)
	{
		UpdateEnergyAdjustedMovementSpeed();
	}

	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(
			-1,
			1.5f,
			FColor::Yellow,
			FString::Printf(TEXT("Velocidad seleccionada: %s"), *SpeedLabel)
		);
	}

	UE_LOG(LogTemp, Warning, TEXT("Selected movement speed: %s - %.2f"), *SpeedLabel, NewSpeed);
}

void AThirdPersonCppCharacter::SelectWalkSpeed()
{
	SetSelectedMovementSpeed(WalkSpeed, TEXT("Caminar"));
}

void AThirdPersonCppCharacter::SelectJogSpeed()
{
	SetSelectedMovementSpeed(JogSpeed, TEXT("Trotar"));
}

void AThirdPersonCppCharacter::SelectRunSpeed()
{
	SetSelectedMovementSpeed(RunSpeed, TEXT("Correr"));
}

void AThirdPersonCppCharacter::SelectFastRunSpeed()
{
	SetSelectedMovementSpeed(FastRunSpeed, TEXT("Correr fuerte"));
}

void AThirdPersonCppCharacter::ApplyPlayerProfilePhysicalTuning()
{
	if (!bPlayerProfilePhysicalBaselineCaptured)
	{
		PlayerProfileBaselineWalkSpeed = WalkSpeed;
		PlayerProfileBaselineJogSpeed = JogSpeed;
		PlayerProfileBaselineRunSpeed = RunSpeed;
		PlayerProfileBaselineFastRunSpeed = FastRunSpeed;
		PlayerProfileBaselineFastRunMinimumSpeed = FastRunMinimumSpeed;
		bPlayerProfilePhysicalBaselineCaptured = true;
	}

	const float PaceMultiplier = GetPlayerProfilePaceSpeedMultiplier();

	WalkSpeed = PlayerProfileBaselineWalkSpeed * PaceMultiplier;
	JogSpeed = PlayerProfileBaselineJogSpeed * PaceMultiplier;
	RunSpeed = PlayerProfileBaselineRunSpeed * PaceMultiplier;
	FastRunSpeed = PlayerProfileBaselineFastRunSpeed * PaceMultiplier;
	FastRunMinimumSpeed =
		PlayerProfileBaselineFastRunMinimumSpeed * PaceMultiplier;

	SelectedMovementSpeed = JogSpeed;

	if (UCharacterMovementComponent* ProfileCharacterMovement = GetCharacterMovement())
	{
		ProfileCharacterMovement->MaxWalkSpeed = SelectedMovementSpeed;
	}

	if (HasPlayerProfile())
	{
		UE_LOG(
			LogTemp,
			Display,
			TEXT("[PlayerProfile] Human %s applied: Pace=%d Acceleration=%d Stamina=%d Recovery=%d Strength=%d Agility=%d Balance=%d BallControl=%d Dribbling=%d Pass=%d ShotAcc=%d ShotPower=%d Tackling=%d Aerial=%d Composure=%d OffBall=%d Decision=%d DefReaction=%d Anticipation=%d DefPosition=%d Marking=%d GKReflex=%d GKPosition=%d GKHandling=%d GKDiving=%d GKDistribution=%d, FastRun=%.1f, MaxAcceleration=%.1f."),
			*GetPlayerProfileId().ToString(),
			GetPlayerProfile()->Attributes.Physical.Pace,
			GetPlayerProfile()->Attributes.Physical.Acceleration,
			GetPlayerProfile()->Attributes.Physical.Stamina,
			GetPlayerProfile()->Attributes.Physical.StaminaRecovery,
			GetPlayerProfile()->Attributes.Physical.Strength,
			GetPlayerProfile()->Attributes.Physical.Agility,
			GetPlayerProfile()->Attributes.Physical.Balance,
			GetPlayerProfile()->Attributes.Technical.BallControl,
			GetPlayerProfile()->Attributes.Technical.Dribbling,
			GetPlayerProfile()->Attributes.Technical.PassingAccuracy,
			GetPlayerProfile()->Attributes.Technical.ShootingAccuracy,
			GetPlayerProfile()->Attributes.Technical.ShotPower,
			GetPlayerProfile()->Attributes.Technical.Tackling,
			GetPlayerProfile()->Attributes.Technical.AerialAbility,
			GetPlayerProfile()->Attributes.Tactical.Composure,
			GetPlayerProfile()->Attributes.Tactical.OffBallPositioning,
			GetPlayerProfile()->Attributes.Tactical.DecisionMaking,
			GetPlayerProfile()->Attributes.Tactical.DefensiveReaction,
			GetPlayerProfile()->Attributes.Tactical.Anticipation,
			GetPlayerProfile()->Attributes.Tactical.DefensivePositioning,
			GetPlayerProfile()->Attributes.Tactical.Marking,
			GetPlayerProfile()->Attributes.Goalkeeper.Reflexes,
			GetPlayerProfile()->Attributes.Goalkeeper.Positioning,
			GetPlayerProfile()->Attributes.Goalkeeper.Handling,
			GetPlayerProfile()->Attributes.Goalkeeper.Diving,
			GetPlayerProfile()->Attributes.Goalkeeper.Distribution,
			FastRunSpeed,
			GetCharacterMovement() != nullptr ? GetCharacterMovement()->MaxAcceleration : 0.0f
		);
	}
}

void AThirdPersonCppCharacter::OnPlayerProfileChangedForMatch()
{
	ApplyPlayerProfilePhysicalTuning();
}

float AThirdPersonCppCharacter::GetPlayerEnergyPercent() const
{
	if (MaxPlayerEnergy <= 0.0f)
	{
		return 0.0f;
	}

	return FMath::Clamp(PlayerEnergy / MaxPlayerEnergy, 0.0f, 1.0f);
}

void AThirdPersonCppCharacter::ResetRuntimeStateForIncomingSubstitute()
{
	ReleaseBallForMatchRestart(false);
	PlayerEnergy = FMath::Max(0.0f, MaxPlayerEnergy);
	Super::ResetRuntimeStateForIncomingSubstitute();
	UpdateEnergyAdjustedMovementSpeed();
}

bool AThirdPersonCppCharacter::IsSelectedMovementSpeed(float Speed) const
{
	return FMath::IsNearlyEqual(SelectedMovementSpeed, Speed, 0.1f);
}

float AThirdPersonCppCharacter::GetEnergyAdjustedFastRunSpeed() const
{
	const float SafeMaxEnergy = FMath::Max(1.0f, MaxPlayerEnergy);

	const float FullSpeedEnergy =
		FMath::Clamp(FastRunFullSpeedEnergy, 0.0f, SafeMaxEnergy);

	const float MinimumSpeedEnergy =
		FMath::Clamp(FastRunMinimumSpeedEnergy, 0.0f, FullSpeedEnergy);

	if (PlayerEnergy >= FullSpeedEnergy)
	{
		return FastRunSpeed;
	}

	if (PlayerEnergy <= MinimumSpeedEnergy)
	{
		return FastRunMinimumSpeed;
	}

	const float EnergyRange =
		FMath::Max(0.01f, FullSpeedEnergy - MinimumSpeedEnergy);

	const float Alpha =
		(PlayerEnergy - MinimumSpeedEnergy) / EnergyRange;

	return FMath::Lerp(
		FastRunMinimumSpeed,
		FastRunSpeed,
		Alpha
	);
}

void AThirdPersonCppCharacter::UpdateEnergyAdjustedMovementSpeed()
{
	if (GetCharacterMovement() == nullptr)
	{
		return;
	}

	// Throw-in return/setup movement is scripted by the match manager. Do not
	// overwrite the temporary speed while that controlled movement is active.
	if (bHumanThrowInScriptedMovementActive)
	{
		return;
	}

	if (
		SoccerControlState != ESoccerPlayerControlState::Manual &&
		SoccerControlState != ESoccerPlayerControlState::PossessingBall &&
		SoccerControlState != ESoccerPlayerControlState::ChasingBall
		)
	{
		return;
	}

	float NewMaxWalkSpeed = SelectedMovementSpeed;

	if (IsSelectedMovementSpeed(FastRunSpeed))
	{
		NewMaxWalkSpeed = GetEnergyAdjustedFastRunSpeed();
	}

	if (SoccerControlState == ESoccerPlayerControlState::ChasingBall &&
		PendingKickMode == ESoccerPendingKickMode::KickAndRelease && bFreeChargedShotFastRun6AO3)
	{
		NewMaxWalkSpeed = GetEnergyAdjustedFastRunSpeed();
	}
    if (bUC11LongReverse && PendingKickMode==ESoccerPendingKickMode::KickAndFollow &&
        SoccerControlState==ESoccerPlayerControlState::ChasingBall && UC12DriveCap>=0.f)
        NewMaxWalkSpeed=FMath::Min(NewMaxWalkSpeed,UC12DriveCap);
    if (ShotSteerUC6842.bBorrowed && bFreeChargedShotFastRun6AO3)
        NewMaxWalkSpeed=FMath::Min(NewMaxWalkSpeed,ShotSteerUC6842.Cap);
	GetCharacterMovement()->MaxWalkSpeed = NewMaxWalkSpeed;
}

void AThirdPersonCppCharacter::UpdatePlayerEnergy(float DeltaTime)
{
	if (DeltaTime <= 0.0f || MaxPlayerEnergy <= 0.0f)
	{
		return;
	}

	const bool bIsMoving =
		GetVelocity().Size2D() > EnergyMovingSpeedThreshold;

	float EnergyChangePerSecond = IdleEnergyRecoveryPerSecond;

	if (bIsMoving)
	{
		if (IsSelectedMovementSpeed(FastRunSpeed) || bFreeChargedShotFastRun6AO3)
		{
			EnergyChangePerSecond = -FastRunEnergyDrainPerSecond;
		}
		else if (IsSelectedMovementSpeed(RunSpeed))
		{
			EnergyChangePerSecond = -RunEnergyDrainPerSecond;
		}
		else if (IsSelectedMovementSpeed(JogSpeed))
		{
			EnergyChangePerSecond = JogEnergyRecoveryPerSecond;
		}
		else if (IsSelectedMovementSpeed(WalkSpeed))
		{
			EnergyChangePerSecond = WalkEnergyRecoveryPerSecond;
		}
	}
	else
	{
		EnergyChangePerSecond = IdleEnergyRecoveryPerSecond;
	}

	if (EnergyChangePerSecond < 0.0f)
	{
		EnergyChangePerSecond *= GetPlayerProfileStaminaDrainMultiplier();
	}
	else if (EnergyChangePerSecond > 0.0f)
	{
		EnergyChangePerSecond *= GetPlayerProfileStaminaRecoveryMultiplier();
	}

	PlayerEnergy = FMath::Clamp(
		PlayerEnergy + EnergyChangePerSecond * DeltaTime,
		0.0f,
		MaxPlayerEnergy
	);

	UpdateEnergyAdjustedMovementSpeed();
}

void AThirdPersonCppCharacter::BeginPlay()
{
#if WITH_EDITOR && WITH_EDITORONLY_DATA
    if (!PostHandleUC684.IsValid())
        PostHandleUC684=FWorldDelegates::OnWorldPostActorTick.AddUObject(this,&AThirdPersonCppCharacter::PostShotUC684);
#endif
	Super::BeginPlay();
	if (bHumanAerialCalibrationLog6AO1)
	{
		FName HeadBone, ChestLowerBone, ChestUpperBone;
		FString BoneFailure;
		const bool bBonesOK = ResolveAerialContactBoneNames(HeadBone, ChestLowerBone, ChestUpperBone, &BoneFailure);
		UE_LOG(LogTemp, Display, TEXT("[HumanAerial6AO1] ASSETS actor=%s chest=%s jump=%s block=%s tracks=%d/%d/%d animInstance=%d bones=%d reason=%s"),
			*GetName(), *GetNameSafe(HeaderChestMontage), *GetNameSafe(HeaderJumpKickMontage), *GetNameSafe(HeaderJumpBlockMontage),
			StandingAerialControlContactTrackCurveTable != nullptr, JumpHeaderKickContactTrackCurveTable != nullptr,
			JumpHeaderBlockContactTrackCurveTable != nullptr, GetMesh() && GetMesh()->GetAnimInstance(), bBonesOK, *BoneFailure);
	}

	ApplyPlayerProfilePhysicalTuning();

	for (TActorIterator<ASoccerBall> It(GetWorld()); It; ++It)
	{
		ControlledBall = *It;
		break;
	}

	APlayerController* PlayerController = Cast<APlayerController>(Controller);

	if (PlayerController)
	{
		PlayerController->bShowMouseCursor = false;
		PlayerController->bEnableClickEvents = true;
		PlayerController->bEnableMouseOverEvents = false;

		FInputModeGameOnly InputMode;
		PlayerController->SetInputMode(InputMode);
	}
}

bool AThirdPersonCppCharacter::ResolveAerialActiveHeaderTarget(
    FVector& OutTargetLocation
) const
{
    // A montage can begin on press. Aim must remain live until release/contact.
    if (bHumanJumpHeaderRequestActive && bIsChargingKickRelease &&
        GetMouseFieldLocation(OutTargetLocation))
    {
        return true;
    }

    if (
        PendingKickMode != ESoccerPendingKickMode::None &&
        !PendingKickTarget.IsNearlyZero()
    )
    {
        OutTargetLocation = PendingKickTarget;
        return true;
    }

    return Super::ResolveAerialActiveHeaderTarget(
        OutTargetLocation
    );
}

bool AThirdPersonCppCharacter::ResolveAerialStandingHeaderRedirectTarget(
    FVector& OutTargetLocation
) const
{
    // A montage can begin on press. Aim must remain live until release/contact.
    if (bHumanJumpHeaderRequestActive && bIsChargingKickRelease &&
        GetMouseFieldLocation(OutTargetLocation))
    {
        return true;
    }

    if (
        PendingKickMode != ESoccerPendingKickMode::None &&
        !PendingKickTarget.IsNearlyZero()
    )
    {
        OutTargetLocation = PendingKickTarget;
        return true;
    }

    return Super::ResolveAerialStandingHeaderRedirectTarget(
        OutTargetLocation
    );
}

float AThirdPersonCppCharacter::ResolveAerialActiveHeaderSpeedOverride() const
{
    float RequestedHorizontalSpeed = PendingKickHorizontalSpeedOverride;

    /*
     * The montage may need to start while the right button is still held.
     * Use the live charge value so starting early does not freeze the header
     * at the minimum power. Releasing the button stores the final value.
     */
    if (bHumanJumpHeaderRequestActive && bIsChargingKickRelease)
    {
        const float ChargePercent = GetCurrentKickChargePercent();
        RequestedHorizontalSpeed = FMath::Lerp(
            KickChargeMinHorizontalSpeed,
            KickChargeMaxHorizontalSpeed,
            ChargePercent
        );
    }

    if (
        !bHasPendingKickHorizontalSpeedOverride ||
        RequestedHorizontalSpeed <= 0.0f
    )
    {
        return Super::ResolveAerialActiveHeaderSpeedOverride();
    }

    const float MinimumSpeed =
        FMath::Max(0.0f, ChargedHeaderMinimumSpeed);

    const float MaximumSpeed =
        FMath::Max(MinimumSpeed, ChargedHeaderMaximumSpeed);

    return FMath::Clamp(
        RequestedHorizontalSpeed *
            FMath::Max(0.0f, ChargedHeaderSpeedMultiplier),
        MinimumSpeed,
        MaximumSpeed
    );
}

void AThirdPersonCppCharacter::OnAerialBallContactResolved(
    const FSoccerAerialContactResult& ContactResult
)
{
    Super::OnAerialBallContactResolved(ContactResult);
    bHumanAerialContactSeen6AO1 = ContactResult.bContactResolved;
    if (bHumanAerialCalibrationLog6AO1)
        UE_LOG(LogTemp, Display, TEXT("[HumanAerial6AO1] CONTACT action=%d surface=%d resolved=%d accepted=%d time=%.3f quality=%.3f velocity=%s"),
            int32(ContactResult.ActionType), int32(ContactResult.ContactSurface), ContactResult.bContactResolved,
            ContactResult.bTouchAcceptedByRules, ContactResult.MontagePosition, ContactResult.ContactQuality, *ContactResult.OutgoingBallVelocity.ToCompactString());
    bInitialClickControlledReceptionPending = false;
    bHumanStandingHeaderFallback6AO1 = false;

    if (HasRondoReleasedKick10() && ContactResult.bContactResolved)
    {
        RondoReleasedKickDeadline10 = -1.f;
        UE_LOG(LogTemp,Display,TEXT("[Rondo10] SHOT CONTACT aerial accepted=%d"),ContactResult.bTouchAcceptedByRules?1:0);
    }
    const ESoccerPendingKickMode CompletedKickMode =
        PendingKickMode;
    const FVector CompletedKickTarget =
        PendingKickTarget;
    if (bHumanAerialCalibrationLog6AO1 && ContactResult.bContactResolved &&
        ContactResult.bTouchAcceptedByRules && CompletedKickMode == ESoccerPendingKickMode::KickAndRelease &&
        (ContactResult.ActionType == ESoccerAerialActionType::JumpHeaderKick ||
         ContactResult.ContactSurface == ESoccerAerialContactSurface::Head))
    {
        FVector Aim = CompletedKickTarget;
        if (ContactResult.ActionType == ESoccerAerialActionType::JumpHeaderKick)
            ResolveAerialActiveHeaderTarget(Aim);
        else
            ResolveAerialStandingHeaderRedirectTarget(Aim);
        const FVector Desired = (Aim - ContactResult.ContactLocation).GetSafeNormal2D();
        const FVector Out = ContactResult.OutgoingBallVelocity.GetSafeNormal2D();
        const FVector Facing = GetActorForwardVector().GetSafeNormal2D();
        const float AimAngle = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(Facing, Desired), -1.f, 1.f)));
        const float AimError = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(Desired, Out), -1.f, 1.f)));
        UE_LOG(LogTemp, Display, TEXT("[HumanHeader6AO3] AIM target=%s facing=%s outgoing=%s aimBodyDeg=%.1f errorDeg=%.1f quality=%.3f pressure=%.3f requestedHeaderSpeed=%.1f actualXY=%.1f"),
            *Aim.ToCompactString(), *Facing.ToCompactString(), *Out.ToCompactString(), AimAngle, AimError,
            ContactResult.ContactQuality, ContactResult.OpponentPressure, ResolveAerialActiveHeaderSpeedOverride(), ContactResult.OutgoingBallVelocity.Size2D());
        // Forecast the first pitch exit after the accepted physical contact.
        // In matches the opposing goal follows the current half/team; the
        // standalone pass exercise always attacks the positive pitch axis.
        if (IsValid(ControlledBall) && GetWorld())
        {
            const ASoccerField* Field6AO4 = nullptr;
            for (TActorIterator<ASoccerField> It(GetWorld()); It; ++It)
            {
                Field6AO4 = *It;
                break;
            }
            if (IsValid(Field6AO4))
            {
                float GoalSign6AO4 = 1.0f;
                if (IsValid(MatchManager))
                {
                    const ESoccerTeam OtherTeam6AO4 = GetTeam() == ESoccerTeam::PlayerTeam
                        ? ESoccerTeam::OpponentTeam : ESoccerTeam::PlayerTeam;
                    GoalSign6AO4 = Field6AO4->WorldToPitchLocal(
                        MatchManager->GetOwnGoalCenterLocation(OtherTeam6AO4)).X >= 0.0f ? 1.0f : -1.0f;
                }
                TArray<FSoccerBallTrajectorySample> Flight6AO4;
                if (ControlledBall->BuildPredictedTrajectory(6.0f, 0.025f, Flight6AO4) && Flight6AO4.Num() > 1)
                {
                    const float Radius6AO4 = ControlledBall->GetBallRadiusCm();
                    const float Plane6AO4 = SoccerFieldDimensions::HalfPitchLengthCm + Radius6AO4;
                    const float SidePlane6AO4 = SoccerFieldDimensions::HalfPitchWidthCm + Radius6AO4;
                    float MaxProgress6AO4 = -TNumericLimits<float>::Max();
                    bool bExit6AO4 = false;
                    for (int32 I6AO4 = 1; I6AO4 < Flight6AO4.Num(); ++I6AO4)
                    {
                        const FVector A6AO4 = Field6AO4->WorldToPitchLocal(Flight6AO4[I6AO4 - 1].Location);
                        const FVector B6AO4 = Field6AO4->WorldToPitchLocal(Flight6AO4[I6AO4].Location);
                        MaxProgress6AO4 = FMath::Max(MaxProgress6AO4, GoalSign6AO4 * B6AO4.X);
                        // First boundary crossing, interpolated in pitch coordinates.
                        float ExitAlpha6AO4 = 2.0f;
                        int32 ExitKind6AO4 = 0; // 1 opposing goal line, 2 own goal line, 3 sideline
                        for (int32 Boundary6AO4 = 0; Boundary6AO4 < 4; ++Boundary6AO4)
                        {
                            const bool bLong6AO4 = Boundary6AO4 < 2;
                            const float Sign6AO4 = Boundary6AO4 % 2 == 0 ? 1.0f : -1.0f;
                            const float Limit6AO4 = bLong6AO4 ? Plane6AO4 : SidePlane6AO4;
                            const float AAxis6AO4 = Sign6AO4 * (bLong6AO4 ? A6AO4.X : A6AO4.Y);
                            const float BAxis6AO4 = Sign6AO4 * (bLong6AO4 ? B6AO4.X : B6AO4.Y);
                            if (AAxis6AO4 < Limit6AO4 && BAxis6AO4 >= Limit6AO4)
                            {
                                const float Alpha6AO4 = (Limit6AO4 - AAxis6AO4) / (BAxis6AO4 - AAxis6AO4);
                                if (Alpha6AO4 < ExitAlpha6AO4)
                                {
                                    ExitAlpha6AO4 = Alpha6AO4;
                                    ExitKind6AO4 = !bLong6AO4 ? 3 : Sign6AO4 == GoalSign6AO4 ? 1 : 2;
                                }
                            }
                        }
                        if (ExitKind6AO4 == 0) continue;
                        const FVector Cross6AO4 = FMath::Lerp(A6AO4, B6AO4, ExitAlpha6AO4);
                        const bool bWide6AO4 = FMath::Abs(Cross6AO4.Y) > SoccerFieldDimensions::GoalHalfWidthCm - Radius6AO4;
                        const bool bHigh6AO4 = Cross6AO4.Z > SoccerFieldDimensions::GoalHeightCm - Radius6AO4;
                        const TCHAR* Result6AO4 = ExitKind6AO4 == 3 ? TEXT("SIDELINE") : ExitKind6AO4 == 2 ? TEXT("OWN_END") :
                            bWide6AO4 && bHigh6AO4 ? TEXT("WIDE_AND_HIGH") : bWide6AO4 ? TEXT("WIDE") : bHigh6AO4 ? TEXT("HIGH") :
                            Cross6AO4.Z < -Radius6AO4 ? TEXT("BELOW_FIELD") : TEXT("ON_TARGET");
                        UE_LOG(LogTemp, Display, TEXT("[HumanHeader6AO4] GOAL FORECAST result=%s local=%s t=%.3f goalSign=%.0f"),
                            Result6AO4, *Cross6AO4.ToCompactString(), FMath::Lerp(Flight6AO4[I6AO4 - 1].TimeFromNow, Flight6AO4[I6AO4].TimeFromNow, ExitAlpha6AO4), GoalSign6AO4);
                        bExit6AO4 = true;
                        break;
                    }
                    if (!bExit6AO4)
                    {
                        UE_LOG(LogTemp, Display, TEXT("[HumanHeader6AO4] GOAL FORECAST result=NO_EXIT maxProgress=%.1f remaining=%.1f lastTime=%.3f"),
                            MaxProgress6AO4, Plane6AO4 - MaxProgress6AO4, Flight6AO4.Last().TimeFromNow);
                    }
                }
                else
                {
                    UE_LOG(LogTemp, Display, TEXT("[HumanHeader6AO4] GOAL FORECAST unavailable"));
                }
            }
        }
    }

    bHumanJumpHeaderRequestActive = false;
    bHumanJumpHeaderMontageStarted = false;

    PendingKickMode = ESoccerPendingKickMode::None;
    PendingKickTarget = FVector::ZeroVector;
    bHasPendingKickHorizontalSpeedOverride = false;
    PendingKickHorizontalSpeedOverride = 0.0f;
    bIsChargingKickRelease = false;

    HideAutoPassTargetMarker();
    HideReleaseTargetMarker();

    if (!ContactResult.bTouchAcceptedByRules)
    {
        EnterManualControl();
        return;
    }

    // 6AO: count physical aerial contacts, not button presses. Standing head
    // redirects also count as shots when the charged release intent was set.
    if (ContactResult.bContactResolved)
    {
        if (ASoccerTrainingMovementGameMode6B* Training6AO = GetWorld()
            ? Cast<ASoccerTrainingMovementGameMode6B>(GetWorld()->GetAuthGameMode()) : nullptr)
        {
            if (Training6AO->IsAerialPassLesson6AO())
            {
                const bool bJump6AO = ContactResult.ActionType == ESoccerAerialActionType::JumpHeaderKick;
                const bool bHead6AO = bJump6AO || ContactResult.ContactSurface == ESoccerAerialContactSurface::Head;
                const bool bChest6AO = ContactResult.ActionType == ESoccerAerialActionType::StandingControl && ContactResult.ContactSurface == ESoccerAerialContactSurface::Chest;
                if (bHead6AO || bChest6AO)
                    Training6AO->RegisterAerialPassContact6AO(bHead6AO,
                        bHead6AO && CompletedKickMode == ESoccerPendingKickMode::KickAndRelease, bJump6AO);
            }
        }
    }

    // A charged header is a true shot only if the animation touched the ball.
    if (ContactResult.bContactResolved &&
        CompletedKickMode == ESoccerPendingKickMode::KickAndRelease &&
        (ContactResult.ActionType == ESoccerAerialActionType::JumpHeaderKick ||
         (ContactResult.ActionType == ESoccerAerialActionType::StandingControl &&
          ContactResult.ContactSurface == ESoccerAerialContactSurface::Head)))
    {
        if (ASoccerTrainingMovementGameMode6B* GroundPassTraining = GetWorld()
            ? Cast<ASoccerTrainingMovementGameMode6B>(GetWorld()->GetAuthGameMode()) : nullptr)
        {
            if (!GroundPassTraining->IsAerialPassLesson6AO()) GroundPassTraining->RegisterGroundPassHumanKick6AN(true);
        }
        if (!IsValid(MatchManager))
        {
            FindMatchManager();
        }
        if (IsValid(MatchManager))
        {
            MatchManager->RegisterShot5E(this);
        }
    }

    if (
        ContactResult.ActionType ==
            ESoccerAerialActionType::JumpHeaderKick
    )
    {
        if (
            CompletedKickMode ==
                ESoccerPendingKickMode::KickAndFollow &&
            !CompletedKickTarget.IsNearlyZero()
        )
        {
            StartAutoPassFollow(CompletedKickTarget);
        }
        else
        {
            EnterManualControl();
        }

        return;
    }

    if (
        ContactResult.ActionType ==
            ESoccerAerialActionType::StandingControl &&
        ContactResult.ContactSurface ==
            ESoccerAerialContactSurface::Head &&
        CompletedKickMode != ESoccerPendingKickMode::None
    )
    {
        if (
            CompletedKickMode ==
                ESoccerPendingKickMode::KickAndFollow
        )
        {
            FVector FollowTarget = CompletedKickTarget;
            const FSoccerAerialInterceptionPlan& CompletedPlan =
                GetQueuedAerialPlan();

            if ((!bUseAutoPassDestination34393 || CompletedKickTarget.IsNearlyZero()) &&
                !CompletedPlan.PredictedRecoveryLocation.IsNearlyZero())
            {
                FollowTarget = CompletedPlan.PredictedRecoveryLocation;
            }

            if (!FollowTarget.IsNearlyZero())
            {
                StartAutoPassFollow(FollowTarget);
            }
            else
            {
                EnterChasingBall();
            }
        }
        else
        {
            EnterManualControl();
        }

        return;
    }

    // A chest control, automatic standing header or defensive block leaves
    // the ball free. Continue by chasing the second ball.
    EnterChasingBall();
}

void AThirdPersonCppCharacter::EnterManualControl()
{
    UC42CarryBall.Reset();
	ResetAutoPassRecovery34392(TEXT("MANUAL"));
	if (bAutoPassCarry34392) CancelReceptionCarryForAction34392(TEXT("MANUAL"));
    AbortHumanTurnContact34();
	ResetFreeShotPlan6AO5();
	bFreeChargedShotFastRun6AO3 = false;
	if (
		SoccerControlState == ESoccerPlayerControlState::PossessingBall ||
		SoccerControlState == ESoccerPlayerControlState::DribbleTurning ||
		SoccerControlState == ESoccerPlayerControlState::Kicking
	)
	{
		LogHumanPossessionDebugEvent(
			TEXT("STATE_EXIT"),
			TEXT("EnterManualControlCalled"),
			DesiredDribbleDirection
		);
	}

	if (IsAerialActionApproaching() || IsAerialActionWaitingToStart())
	{
		CancelAerialAction();
	}

	if (bHumanJumpHeaderRequestActive)
	{
		ClearHumanJumpHeaderRequest(true, true);
	}

	ClearAutoPassFollowState();
	ClearBallPursuitTarget();
	ClearHumanBallClaim();
	ClearHumanDribbleRepositionState();
	bInitialClickControlledReceptionPending = false;
	bHumanPhysicalActionRetainsLogicalPossession = false;

	SoccerControlState = ESoccerPlayerControlState::Manual;
	GetCharacterMovement()->MaxWalkSpeed = SelectedMovementSpeed;
}

void AThirdPersonCppCharacter::EnterChasingBall()
{
    UC42CarryBall.Reset();
    AbortHumanTurnContact34();
	ResetFreeShotPlan6AO5();
	bFreeChargedShotFastRun6AO3 = false;
	if (
		SoccerControlState == ESoccerPlayerControlState::PossessingBall ||
		SoccerControlState == ESoccerPlayerControlState::DribbleTurning ||
		SoccerControlState == ESoccerPlayerControlState::Kicking
	)
	{
		LogHumanPossessionDebugEvent(
			TEXT("STATE_EXIT"),
			TEXT("EnterChasingBallCalled"),
			DesiredDribbleDirection
		);
	}

	ClearHumanDribbleRepositionState();
	bHumanPhysicalActionRetainsLogicalPossession = false;

	if (SoccerControlState != ESoccerPlayerControlState::ChasingBall)
	{
		ClearBallPursuitTarget();
	}

	SoccerControlState = ESoccerPlayerControlState::ChasingBall;
	GetCharacterMovement()->MaxWalkSpeed = SelectedMovementSpeed;
}

void AThirdPersonCppCharacter::ActivateHumanBallClaim()
{
	bHumanBallClaimActive = true;
}

void AThirdPersonCppCharacter::ClearHumanBallClaim()
{
	bHumanBallClaimActive = false;
}

void AThirdPersonCppCharacter::StartBallControl()
{
	if (IsTackleActive() || IsTackleFallReactionActive())
	{
		return;
	}

	if (!IsHumanBallActionAllowedNow())
	{
		ClearBallActionsForMatchRestriction();
		return;
	}

	if (IsAerialActionLocked())
	{
		return;
	}

	if (ControlledBall == nullptr)
	{
		if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(
				-1,
				1.5f,
				FColor::Red,
				TEXT("No se encontro SoccerBall en el nivel")
			);
		}

		return;
	}

	ClearHumanJumpHeaderRequest(true, true);
	PendingKickMode = ESoccerPendingKickMode::None;
	bInitialClickControlledReceptionPending = true;
	HumanAerialNextRetry6AO1 = -1.f;
	EnterChasingBall();

	/*
	 * Auto-control means receiving the ball, not attacking it. Try the
	 * standing chest/head control first; Automatic remains a physical
	 * fallback for a ball that can only be intercepted with a jump block.
	 */
	if (!TryStartHumanAerialApproach(
		ESoccerAerialActionIntent::Control
	))
	{
		TryStartHumanAerialApproach(
			ESoccerAerialActionIntent::Automatic
		);
	}

	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(
			-1,
			1.5f,
			FColor::Yellow,
			TEXT("Auto-control: yendo hacia la pelota")
		);
	}
}

void AThirdPersonCppCharacter::ReplaceGroundShotUC76132()
{
    if (!bIsChargingKickRelease || PendingKickMode!=ESoccerPendingKickMode::KickAndRelease ||
        !IsValid(ControlledBall) || !bHasPendingKickHorizontalSpeedOverride) return;
    const bool Restart76132=IsValid(MatchManager) && (MatchManager->IsPenaltyKickRestartActive() ||
        MatchManager->CanHumanFootRestartTakerExecuteNow(this));
    if (!SoccerShotUC7614::Replace(Stride75.Mode,bIsChargingKickRelease,
        SoccerControlState==ESoccerPlayerControlState::ChasingBall,true,
        IsBallAtPlayablePossessionHeight(ControlledBall),
        bHumanJumpHeaderRequestActive || IsAerialActionQueuedOrPlaying() ||
        IsAerialActionLocked() || ShouldArmHumanJumpHeaderFromCurrentBall(),
        bIsHumanStealAttemptActive,Restart76132,bIsAutoPassFollowActive)) return;

    // Preserve the pursuit and the current press clock. Only release owns the next aim.
    if (Early91.Instance!=INDEX_NONE) EndLeadUC68791(TEXT("RECHARGE76132"));
    ResetFreeShotPlan6AO5();
    ClearHumanDribbleRepositionState();
    PendingKickMode=ESoccerPendingKickMode::None;
    PendingKickTarget=FVector::ZeroVector;
    bHasPendingKickHorizontalSpeedOverride=false;
    PendingKickHorizontalSpeedOverride=0.f;
    bFreeChargedShotFastRun6AO3=false;
    HideReleaseTargetMarker();
    bInitialClickControlledReceptionPending=true;
    ActivateHumanBallClaim();
#if WITH_EDITOR && WITH_EDITORONLY_DATA
    SOCCER_TRACE_EVENT83(this,0,INDEX_NONE,TEXT("HUMAN_UC76132_REPLACE"),
        FString::Printf(TEXT("chargeId=%u order=%u distance=%.2f speed=%.2f radius=%.2f"),
        Charge7612,OrderUC741,FVector::Dist2D(GetActorLocation(),ControlledBall->GetActorLocation()),
        GetVelocity().Size2D(),BallPossessionDistance));
#endif
}

void AThirdPersonCppCharacter::MoveTowardBall()
{
	if (ControlledBall == nullptr)
	{
		EnterManualControl();
		return;
	}

	if (!IsValid(MatchManager))
	{
		FindMatchManager();
	}

	// No continua la persecucion automatica hacia una pelota asegurada por un
	// arquero. La proteccion tambien se aplica al humano del mismo equipo, para
	// que no pueda sacar la pelota de las manos de su propio arquero.
	if (
		IsValid(MatchManager) &&
		!MatchManager->CanCharacterTouchBallNow(this)
		)
	{
		EnterManualControl();
		return;
	}

	// A requested pass can be armed while the teammate is still preparing it.
	// Never turn that anticipation into a ground kick against the teammate.
	if (HasPendingHumanAerialPass6AO1())
	{
		ResetFreeShotPlan6AO5();
		if (UCharacterMovementComponent* Movement = GetCharacterMovement())
			Movement->StopMovementImmediately();
		return;
	}
	RetryHumanAerialReception6AO1();
	if (IsAerialActionQueuedOrPlaying()) return;

	if (HasRondoReleasedKick10() && GetWorld()->GetTimeSeconds() >= RondoNextStealRetry10)
	{
		if (auto* Opponent = GetOpponentPossessingAICharacter())
		{
			bIsHumanStealAttemptActive = true;
			HumanStealTargetAICharacter = Opponent;
			HumanStealAttemptStartTime = GetWorld()->GetTimeSeconds();
			ClearBallPursuitTarget();
			UE_LOG(LogTemp,Display,TEXT("[Rondo10] SHOT RETARGET carrier=%s"),*GetNameSafe(Opponent));
			UpdateHumanStealAttempt();
			return;
		}
	}

	FVector ToBall = ControlledBall->GetActorLocation() - GetActorLocation();
	ToBall.Z = 0.0f;

	const float DistanceToBall = ToBall.Size();

	FVector PursuitLocation = ControlledBall->GetActorLocation();
	ResolveStableBallPursuitTarget(
		ControlledBall,
		PursuitLocation
	);

	PursuitLocation.Z = GetActorLocation().Z;

	FVector ToPursuitTarget = PursuitLocation - GetActorLocation();
	ToPursuitTarget.Z = 0.0f;

	const float CurrentTime = GetWorld()->GetTimeSeconds();

	bool bCanPossessBall =
		CurrentTime - LastKickTime >= RepossessDelayAfterKick;
	if (HasRondoReleasedKick10())
		if (auto* Rondo = ASoccerRondoGameMode::Find(this))
			bCanPossessBall = bCanPossessBall && Rondo->CanHumanClaim(this);

    // A formerly airborne ball may have become playable since the press.
    ReplaceGroundShotUC76132();
    if (StopStaleShotUC7616()) return;
	const bool bHasPendingKick =
		PendingKickMode != ESoccerPendingKickMode::None;

    if (UpdateLateralAutoPass3431053853()) return;
    if (UpdateUC11ReversePreparation()) return;
    if (bUseUC41AgilePreparation && PendingKickMode==ESoccerPendingKickMode::KickAndFollow &&
        IsUC11ReverseOrder(PendingKickTarget) && bLateralUsed3431053853)
        bCanPossessBall=IsUC41FinalCooldownReady(); // only pending final kick, not a possession claim
	if (UpdateTurnPreparation343102()) return;
    if (bCanPossessBall && DistanceToBall>GetHumanFootImpactMaxDistance3432() &&
        TryPlanFirstReverseAutoPass34310538521(false)) return;

	// Free charged shots approach a strike point, not the center of the ball.
	// Keep aerial plans, set pieces, steals and ordinary autopasses unchanged.
	if (PendingKickMode == ESoccerPendingKickMode::KickAndRelease &&
		bHasPendingKickHorizontalSpeedOverride && !bIsChargingKickRelease &&
		!bIsHumanStealAttemptActive && IsBallAtPlayablePossessionHeight(ControlledBall) &&
		!HasPendingHumanAerialPass6AO1() &&
		!(IsValid(MatchManager) && MatchManager->CanHumanFootRestartTakerExecuteNow(this)))
	{
		if (bHumanJumpHeaderRequestActive) ClearHumanJumpHeaderRequest(false, false);
		MoveTowardFreeChargedShot6AO2(PursuitLocation, bCanPossessBall);
		return;
	}

	if (bFreeShotPlanValid6AO5 || bFreeShotPrepared6AO5 || FreeShotDetourPhase6AO5 != 0) ResetFreeShotPlan6AO5();

	// HumanTurn34.2.3.2: do not execute the immediate self-pass here.
	// The active setup below owns the frame; the common contact gate later
	// calls ExecutePendingKick, which gives a strong turn first refusal.

	// A strong change of direction requested while chasing may need a physical
	// setup behind the live ball before its montage can start. Keep that setup
	// authoritative: normal pursuit and kick execution must not overtake it.
	if (
		bHasPendingKick &&
		(
			bHumanDribbleRepositioningBehindBall ||
			bHumanDribbleRepositionPreparedTouch
		)
	)
	{
		const float PendingKickSetupMaximumDistance = FMath::Max(
			FMath::Max(FMath::Max(1.0f, HumanPhysicalPossessionMaxDistance), HumanFootContactMaxDistance),
			FMath::Max(1.0f, HumanDribbleRepositionBehindDistance) +
				FMath::Max(1.0f, HumanDribbleRepositionSetupAcceptanceRadius) +
				1.0f
		);

		if (
			DistanceToBall > PendingKickSetupMaximumDistance ||
			!IsBallAtPlayablePossessionHeight(ControlledBall)
		)
		{
			ClearHumanDribbleRepositionState();
		}
		else
		{
			FVector DesiredKickDirection =
				PendingKickTarget - ControlledBall->GetActorLocation();
			DesiredKickDirection.Z = 0.0f;
			DesiredKickDirection = DesiredKickDirection.GetSafeNormal();

			FVector StoredSetupDirection =
				bHumanDribbleRepositioningBehindBall
				? HumanDribbleRepositionDirection
				: HumanDribbleRepositionPreparedDirection;
			StoredSetupDirection.Z = 0.0f;
			StoredSetupDirection = StoredSetupDirection.GetSafeNormal();

			const float DirectionDot = FMath::Clamp(
				FVector::DotProduct(
					StoredSetupDirection,
					DesiredKickDirection
				),
				-1.0f,
				1.0f
			);
			const float DirectionChangeDegrees = FMath::RadiansToDegrees(
				FMath::Acos(DirectionDot)
			);

			if (
				DesiredKickDirection.IsNearlyZero() ||
				StoredSetupDirection.IsNearlyZero()
			)
			{
				ClearHumanDribbleRepositionState();
			}
			else if (
				DirectionChangeDegrees > FMath::Clamp(
					HumanDribbleRepositionDirectionResetAngleDegrees,
					1.0f,
					180.0f
				)
			)
			{
				StartHumanDribbleReposition(
					DesiredKickDirection,
					ControlledBall->GetActorLocation(),
					TEXT("PendingKickDirectionChangedDuringReposition")
				);
			}

			if (UpdateHumanDribbleRepositionMovement(
				ControlledBall->GetActorLocation(),
				PendingKickSetupMaximumDistance
			))
			{
				return;
			}

			if (bHumanDribbleRepositionPreparedTouch)
			{
				if (!IsBallWithinHumanFootPhysicalContact(ControlledBall))
				{
					// A prepared direction is not a foot impact. Close the live gap
					// without erasing the order or bypassing the preparation.
					AddMovementInput(ToBall.GetSafeNormal(), 1.0f);
				}
				else if (bCanPossessBall)
				{
					ExecutePendingKick();
				}
				else if (UCharacterMovementComponent* Movement = GetCharacterMovement())
				{
					Movement->StopMovementImmediately();
				}

				return;
			}
		}
	}
	else if (
		!bHasPendingKick &&
		(
			bHumanDribbleRepositioningBehindBall ||
			bHumanDribbleRepositionPreparedTouch
		)
	)
	{
		ClearHumanDribbleRepositionState();
	}

	if (bIsAutoPassFollowActive && !bHasPendingKick)
	{
		UpdateAutoPassFollowTargetState();
		if (!bIsAutoPassFollowActive || PendingKickMode != ESoccerPendingKickMode::None) return;

		const bool bHasAutoPassFootContact =
			IsBallWithinHumanFootPhysicalContact(ControlledBall);

		// Intermediate contacts continue the auto-pass physically. Possession is
		// reserved for the terminal phase and still requires real foot contact.
		if (
			bAutoPassRedirectFinished &&
			bCanPossessBall &&
			IsAutoPassTouchCooldownReady3433() &&
			bHasAutoPassFootContact
		)
		{
			CollectAutoPassBallWithoutCollision();
			return;
		}

		bool bRedirectApplied3433 = false;
		if (!bAutoPassRedirectFinished)
		{
			bRedirectApplied3433 = RedirectAutoPassBallTowardTargetIfNeeded(DistanceToBall);
			if (!bIsAutoPassFollowActive || PendingKickMode != ESoccerPendingKickMode::None) return;
		}
		else if (bHasAutoPassFootContact && !IsAutoPassTouchCooldownReady3433())
		{
			LogAutoPassCooldownWait3433();
		}

		FVector AutoPassMoveDirection = FVector::ZeroVector;

		if (bAutoPassRedirectFinished)
		{
			// Once redirection is over, close the remaining gap to the real ball.
			// A predictive pursuit point can otherwise stop the player short.
			AutoPassMoveDirection = ToBall.GetSafeNormal();
		}
		else if (bHasAutoPassFootContact &&
			(bRedirectApplied3433 || (!bUseAutoPassDestination34393 &&
			(!IsAutoPassTouchCooldownReady3433() || !bRequireAutoPassRedirectGeometry3433))))
		{
			// After an intermediate touch, keep running toward the requested mark.
			// This avoids turning back toward a stale predictive pursuit point.
			FVector ToAutoPassTarget =
				AutoPassTargetLocation - GetActorLocation();
			ToAutoPassTarget.Z = 0.0f;
			AutoPassMoveDirection = ToAutoPassTarget.GetSafeNormal();

			if (AutoPassMoveDirection.IsNearlyZero())
			{
				AutoPassMoveDirection = ToPursuitTarget.GetSafeNormal();
			}
		}
		else
		{
			// No authorized touch yet: keep pursuing the ball, not the mark.
			AutoPassMoveDirection = ToPursuitTarget.GetSafeNormal();
			if (AutoPassMoveDirection.IsNearlyZero()) AutoPassMoveDirection = ToBall.GetSafeNormal();
		}

		const bool bNeedFollowContact34393 = IsAutoPassTouchCooldownReady3433() &&
			(!bUseAutoPassDestination34393 || bAutoPassRedirectFinished || Destination34310535.bNeedsCorrection);
		if (ApplyChainedAutoPassApproach3439(AutoPassMoveDirection, false, bNeedFollowContact34393))
			return;

		if (!AutoPassMoveDirection.IsNearlyZero())
		{
			AddMovementInput(AutoPassMoveDirection, 1.0f);

			FRotator TargetRotation = AutoPassMoveDirection.Rotation();
			TargetRotation.Pitch = 0.0f;
			TargetRotation.Roll = 0.0f;

			if (bUseChainedAutoPassApproach3439 && GetCharacterMovement() &&
				GetCharacterMovement()->IsMovingOnGround() && IsBallAtPlayablePossessionHeight(ControlledBall))
			{
				if (!GetCharacterMovement()->bOrientRotationToMovement)
				{
					const float Yaw = GetActorRotation().Yaw;
					const float Step = FMath::Clamp(GetCharacterMovement()->RotationRate.Yaw, 0.f, 540.f) *
						FMath::Clamp(GetWorld()->GetDeltaSeconds(), 0.f, .10f);
					TargetRotation.Yaw = Yaw + FMath::Clamp(FMath::FindDeltaAngleDegrees(Yaw, TargetRotation.Yaw), -Step, Step);
					SetActorRotation(TargetRotation);
				}
			}
			else SetActorRotation(TargetRotation);
		}

		return;
	}

	const bool bRestart3432 = IsValid(MatchManager) && MatchManager->CanHumanFootRestartTakerExecuteNow(this);
	const bool bOpenAuto3432 = bImmediatePassKickImpact6AO55 && !bRestart3432 && !bIsHumanStealAttemptActive &&
		PendingKickMode == ESoccerPendingKickMode::KickAndFollow;
	const float RequiredDistanceToBall = bOpenAuto3432
		? FMath::Max(KickExecutionDistance, GetHumanFootImpactMaxDistance3432())
		: (bHasPendingKick ? KickExecutionDistance : BallPossessionDistance);
	const bool bWithinContact3432 = bRestart3432 || IsBallWithinHumanFootPhysicalContact(ControlledBall);

	if (DistanceToBall <= RequiredDistanceToBall && bCanPossessBall && bWithinContact3432)
	{
        // A provisional target from the aerial search or an earlier order is
        // not permission to strike. Use the existing real-contact possession path.
        const bool bHeld7612=SoccerChargeUC7612::Hold(Stride75.Mode,bIsChargingKickRelease,
            PendingKickMode==ESoccerPendingKickMode::KickAndRelease,bRestart3432);
        const bool bControl7612=bHeld7612 && SoccerChargeUC7612::Control(bHeld7612,
            bHumanJumpHeaderRequestActive,IsAerialActionQueuedOrPlaying(),bIsHumanStealAttemptActive,
            IsBallAtPlayablePossessionHeight(ControlledBall));
        if (!bHasPendingKick || bControl7612)
        {
            const bool bShouldApplyInitialClickReception =
                bInitialClickControlledReceptionPending && !bControl7612;
#if WITH_EDITOR && WITH_EDITORONLY_DATA
            if (bControl7612 && !bLoggedHold7612)
            {
                bLoggedHold7612=true;
                SOCCER_TRACE_EVENT83(this,0,INDEX_NONE,TEXT("HUMAN_UC7612_HOLD"),
                    FString::Printf(TEXT("chargeId=%u order=%u route=CONTROL charge=%.4f distance=%.2f"),
                    Charge7612,OrderUC741,GetCurrentKickChargePercent(),DistanceToBall));
            }
#endif

			PossessBall();

			if (
				bShouldApplyInitialClickReception &&
				IsPossessingBall()
			)
			{
				bInitialClickControlledReceptionPending = false;
				StartControlledReceptionCarry(
					InitialReceptionCarryDuration,
					InitialReceptionCarryStartSpeedMultiplier,
					InitialReceptionCarryMinSpeed,
					InitialReceptionSoftTouchSpeed,
					TEXT("InitialClickControlledReception")
				);
#if WITH_EDITOR && WITH_EDITORONLY_DATA
                if (Stride75.Mode==3 && bIsChargingKickRelease)
                    SOCCER_TRACE_EVENT83(this,0,INDEX_NONE,TEXT("HUMAN_UC76132_RECEIVE"),
                        FString::Printf(TEXT("chargeId=%u distance=%.2f incoming=%.2f carry=%.2f active=%d"),
                        Charge7612,DistanceToBall,GetVelocity().Size2D(),ControlledReceptionCarryStartSpeed,
                        int(bIsControlledReceptionCarrying)));
#endif
			}
		}
		else if (IsBallAtPlayablePossessionHeight(ControlledBall) && !(bHumanJumpHeaderRequestActive && bIsChargingKickRelease))
		{
			if (bHumanJumpHeaderRequestActive) ClearHumanJumpHeaderRequest(false, false);
			ExecutePendingKick();
		}

		return;
	}

	FVector DirectionToPursuitTarget =
		(!bWithinContact3432 && DistanceToBall <= FMath::Max(RequiredDistanceToBall, GetHumanFootImpactMaxDistance3432()))
		? ToBall.GetSafeNormal() : ToPursuitTarget.GetSafeNormal();

	// A consecutive self-pass retains the follow context. The closing-speed
	// guard takes precedence only when a speed/recovery correction is needed.
	if (bIsAutoPassFollowActive && PendingKickMode == ESoccerPendingKickMode::KickAndFollow &&
		!bRestart3432 && !bIsHumanStealAttemptActive && !bHumanDribbleRepositioningBehindBall &&
		!bHumanDribbleRepositionPreparedTouch && !bHumanJumpHeaderRequestActive &&
		ApplyChainedAutoPassApproach3439(DirectionToPursuitTarget, true, bCanPossessBall))
		return;

	// Only ordinary open-play pending self-pass pursuit may request assistance.
	// Start outside the impact radius, leaving active setups and aerial plans alone.
	bool bSteered3435 = false;
	float InputScale3437 = 1.f;
	if (bOpenAuto3432 && bCanPossessBall && !bWithinContact3432 && DistanceToBall <= 350.f &&
		!bHumanDribbleRepositioningBehindBall && !bHumanDribbleRepositionPreparedTouch &&
		!bHumanJumpHeaderRequestActive && !IsAerialActionQueuedOrPlaying() && IsValid(LocomotionContact34223) &&
		GetCharacterMovement() && GetCharacterMovement()->IsMovingOnGround() &&
		IsBallAtPlayablePossessionHeight(ControlledBall))
	{
		FVector Planned; uint32 PlanId = 0;
		bSteered3435 = LocomotionContact34223->RequestDirectAutoPassSteering3435(
			ControlledBall, PendingKickTarget, DirectionToPursuitTarget, Planned, PlanId, InputScale3437);
		if (bSteered3435) DirectionToPursuitTarget = Planned;
	}
	AddMovementInput(DirectionToPursuitTarget, bSteered3435 ? InputScale3437 : 1.f);

	if (!DirectionToPursuitTarget.IsNearlyZero())
	{
		FRotator TargetRotation = DirectionToPursuitTarget.Rotation();
		TargetRotation.Pitch = 0.0f;
		TargetRotation.Roll = 0.0f;

		const bool bChainedYaw3439 = bUseChainedAutoPassApproach3439 && bIsAutoPassFollowActive &&
			PendingKickMode == ESoccerPendingKickMode::KickAndFollow && !bRestart3432 && !bIsHumanStealAttemptActive &&
			!bHumanJumpHeaderRequestActive && GetCharacterMovement() && GetCharacterMovement()->IsMovingOnGround() &&
			IsBallAtPlayablePossessionHeight(ControlledBall);
		if (!bSteered3435 && bChainedYaw3439 && GetCharacterMovement()->bOrientRotationToMovement)
			return; // CharacterMovement owns the bounded rotation.
		if (bSteered3435 || bChainedYaw3439)
		{
			const float Yaw = GetActorRotation().Yaw;
			const float MaxYaw = FMath::Abs(GetCharacterMovement()->RotationRate.Yaw) *
				FMath::Clamp(GetWorld()->GetDeltaSeconds(), 0.f, .05f);
			TargetRotation.Yaw = Yaw + FMath::Clamp(FMath::FindDeltaAngleDegrees(Yaw, TargetRotation.Yaw), -MaxYaw, MaxYaw);
		}
		SetActorRotation(TargetRotation);
	}
}

bool AThirdPersonCppCharacter::ShouldDeferPassiveBallBodyContact6AO2(const ASoccerBall* Ball) const
{
    if (!IsValid(Ball) || Ball != ControlledBall || !HasActiveHumanBallClaim() ||
        IsTackleActive() || IsTackleFallReactionActive() || IsAerialActionQueuedOrPlaying() ||
        !IsBallWithinHumanFootPhysicalContact(Ball)) return false;

    const bool bApproach = SoccerControlState == ESoccerPlayerControlState::ChasingBall &&
        PendingKickMode == ESoccerPendingKickMode::KickAndRelease && bHasPendingKickHorizontalSpeedOverride &&
        !bIsChargingKickRelease && !bIsHumanStealAttemptActive;
    const bool bStrike = SoccerControlState == ESoccerPlayerControlState::Kicking &&
        ActiveKickMode == ESoccerPendingKickMode::KickAndRelease && bActiveKickUsesChargedTrajectory &&
        !bActiveKickHasImpactedBall && !bActiveKickWasHumanRestartExecution;
    // A forward/side self-pass shares the same narrow passive-contact exception.
    // The actual kick still requires live foot contact and the normal rules.
    if (SoccerControlState == ESoccerPlayerControlState::ChasingBall &&
        !bIsHumanStealAttemptActive && !HasPendingHumanAerialPass6AO1() &&
        CanExecuteImmediateAutoPass6AO55() && GetWorld() && GetWorld()->GetTimeSeconds() - LastKickTime >= RepossessDelayAfterKick)
        return true;
    if (!bApproach && !bStrike) return false;

    // Only the low ball in the actual strike zone belongs to the intentional
    // foot-contact logic. Other players and all other body contacts stay live.
    const FVector Target = bStrike ? ActiveKickTarget : PendingKickTarget;
    return IsChargedKickBallPositionAligned(Ball->GetActorLocation(), Target);
}

void AThirdPersonCppCharacter::ResetFreeShotPlan6AO5(bool bResetAttempt)
{
    if (bResetAttempt)
    {
        ReleaseSteeringUC6842();
        ShotSteerUC6842 = FShotSteerUC6842();
    }
	bFreeShotPlanValid6AO5 = false;
	bFreeShotPrepared6AO5 = false;
	bFreeShotCommit6AO5 = false;
	FreeShotMontage6AO5 = nullptr;
	FreeShotNextCheck6AO5 = -1.f;
	FreeShotNextPlan6AO5 = -1.f;
	if (bResetAttempt)
	{
		FreeShotSide6AO5 = 0;
		FreeShotDetourPhase6AO5 = 0;
		FreeShotPlans6AO5 = 0;
		FreeShotStops6AO5 = 0;
	}
}

bool AThirdPersonCppCharacter::PredictFreeShotBall6AO5(float Seconds, FVector& OutLocation) const
{
	if (!IsValid(ControlledBall)) return false;
	if (Seconds <= 0.f)
	{
		OutLocation = ControlledBall->GetActorLocation();
		return true;
	}
	TArray<FSoccerBallTrajectorySample> Samples;
	if (!ControlledBall->BuildPredictedTrajectory(FMath::Max(0.04f, Seconds), 0.04f, Samples)) return false;
	for (int32 Index = 1; Index < Samples.Num(); ++Index)
	{
		const FSoccerBallTrajectorySample& Next = Samples[Index];
		if (Next.bTrajectoryTerminated) return false;
		if (Next.TimeFromNow + KINDA_SMALL_NUMBER >= Seconds)
		{
			const FSoccerBallTrajectorySample& Prev = Samples[Index - 1];
			const float Alpha = FMath::Clamp((Seconds - Prev.TimeFromNow) /
				FMath::Max(KINDA_SMALL_NUMBER, Next.TimeFromNow - Prev.TimeFromNow), 0.f, 1.f);
			OutLocation = FMath::Lerp(Prev.Location, Next.Location, Alpha);
			return true;
		}
	}
	return false;
}

float AThirdPersonCppCharacter::ResolveKickImpactDelay6AO5(float AuthoredDelay, float AuthoredLength, float PlayRate) const
{
	if (AuthoredDelay <= 0.f) return 0.f;
	const float Rate = FMath::Max(1.f, PlayRate);
	return FMath::Clamp(AuthoredDelay / Rate,
		FMath::Max(0.01f, HumanKickMontageMinimumPhysicalImpactDelay),
		FMath::Max(0.05f, AuthoredLength / Rate - 0.05f));
}

bool AThirdPersonCppCharacter::BuildFreeShotPlan6AO5(float Now)
{
	const UCharacterMovementComponent* Movement = GetCharacterMovement();
	const UCapsuleComponent* Capsule = GetCapsuleComponent();
	if (!Movement || !Capsule || !IsValid(ControlledBall)) return false;
	TArray<FSoccerBallTrajectorySample> Samples;
	if (!ControlledBall->BuildPredictedTrajectory(2.5f, 0.05f, Samples)) return false;
	const FVector Player = GetActorLocation();
	const float GroundZ = Player.Z - Capsule->GetScaledCapsuleHalfHeight();
	const float Reach = FMath::Max(1.f, FMath::Min(GetHumanFootImpactMaxDistance3432(), ChargedKickAlignedMaxDistance));
	const float StandOff = FMath::Min(Reach * 0.80f, FMath::Max(1.f, HumanDribbleRepositionBehindDistance));
	const float Speed = FMath::Max(1.f, GetEnergyAdjustedFastRunSpeed());
	const float Enter = FMath::Max(2.f, FreeShotPreparationEnterCm6AO5);
	for (const FSoccerBallTrajectorySample& Sample : Samples)
	{
		if (Sample.bTrajectoryTerminated) break;
		const float Height = Sample.Location.Z - GroundZ;
		if (Height < HumanFootContactMinimumHeight || Height > HumanFootContactMaximumHeight) continue;
		FVector Facing = (PendingKickTarget - Sample.Location).GetSafeNormal2D();
		if (Facing.IsNearlyZero()) Facing = GetActorForwardVector().GetSafeNormal2D();
		if (Facing.IsNearlyZero()) continue;
		const float Reserve = FMath::Max(ChargedKickPredictionSafetyMargin, 14.f + FMath::Min(8.f, Sample.Velocity.Size2D() * 0.04f));
		// Select a pose INSIDE the conservative zone rather than rejecting all
		// moving-ball samples when the configured stand-off is near max reach.
		const float PlannedStandOff = FMath::Min(StandOff, FMath::Max(1.f, Reach - Reserve - 4.f));
		// Use the existing charged-kick contact envelope, not a single ideal point.
		// Prefer the current pose, then the closest safe pose approached directly.
		const FVector Right = FVector::CrossProduct(FVector::UpVector, Facing).GetSafeNormal();
		const FVector FromBall = Player - Sample.Location;
		const float LateralLimit = FMath::Max(1.f,
			FMath::Min(ChargedKickAlignedMaxLateralOffset, FMath::Max(1.f, Reach - Reserve)) - Reserve);
		const float MinForward = PlannedStandOff * 0.50f;
		const float Lateral = FMath::Clamp(FVector::DotProduct(FromBall, Right),
			-FMath::Min(LateralLimit, PlannedStandOff * 0.80f), FMath::Min(LateralLimit, PlannedStandOff * 0.80f));
		const float MaxForward = FMath::Sqrt(FMath::Max(0.f, FMath::Square(PlannedStandOff) - FMath::Square(Lateral)));
		const float Forward = FMath::Clamp(FVector::DotProduct(FromBall, -Facing),
			FMath::Min(MinForward, MaxForward), MaxForward);
		FVector Pose = Sample.Location - Facing * Forward + Right * Lateral;
		Pose.Z = Player.Z;
		const bool bCurrentPoseValid = IsFreeShotContactAtPose6AO5(Sample.Location, Player, PendingKickTarget, Reserve);
		if (bCurrentPoseValid)
		{
			Pose = Player;
		}
		float UnusedSpeed = TargetKickHorizontalSpeed;
		UAnimMontage* Montage = SelectKickMontageForPose6AO5(PendingKickTarget, Sample.Location, Facing, false, UnusedSpeed);
		// A charged first-time shot should have an authored contact time even at
		// short range. Leave ordinary short passes / possession kicks unchanged.
		if (!Montage)
		{
			Montage = StandLeftLegPassMontage ? StandLeftLegPassMontage : StandRightLegPassMontage;
		}
		// The planned free strike uses authored timing, not a speed-up that
		// depends on transient running velocity. Both planning and execution use it.
		float Delay = 0.f;
		if (Montage)
		{
			const float Length = FMath::Max(0.05f, Montage->GetPlayLength());
			Delay = ResolveKickImpactDelay6AO5(GetKickImpactDelayForMontage(Montage, Length), Length, 1.f);
		}
		const FVector ToPose = Pose - Player;
		const float Distance = ToPose.Size2D();
		const FVector Direction = ToPose.GetSafeNormal2D();
		const float InitialSpeed = FMath::Clamp(FVector::DotProduct(GetVelocity(), Direction), 0.f, Speed);
		const float Accel = FMath::Max(1.f, Movement->MaxAcceleration);
		const float AccelTime = (Speed - InitialSpeed) / Accel;
		const float AccelDistance = (InitialSpeed + Speed) * 0.5f * AccelTime;
		const float TravelDistance = FMath::Max(0.f, Distance - Enter);
		float TravelTime = TravelDistance <= AccelDistance
			? (FMath::Sqrt(InitialSpeed * InitialSpeed + 2.f * Accel * TravelDistance) - InitialSpeed) / Accel
			: AccelTime + (TravelDistance - AccelDistance) / Speed;
		const float StartYaw = Distance > Enter ? Direction.Rotation().Yaw : GetActorRotation().Yaw;
		const float TurnTime = FMath::Abs(FMath::FindDeltaAngleDegrees(StartYaw, Facing.Rotation().Yaw)) /
			FMath::Max(90.f, FMath::Abs(Movement->RotationRate.Yaw));
		TravelTime += TurnTime + 0.10f;
		if (Sample.TimeFromNow + 0.025f < TravelTime + Delay) continue;
		if (!IsFreeShotContactAtPose6AO5(Sample.Location, Pose, PendingKickTarget, Reserve)) continue;
		FreeShotPose6AO5 = Pose;
		FreeShotFacing6AO5 = Facing;
		FreeShotContact6AO5 = Sample.Location;
		FreeShotAim6AO5 = PendingKickTarget;
		FreeShotImpactTime6AO5 = Now + Sample.TimeFromNow;
		FreeShotDelay6AO5 = Delay;
		FreeShotMontage6AO5 = Montage;
		FreeShotBallRevision6AO5 = ControlledBall->GetTrajectoryRevision();
		FreeShotNextCheck6AO5 = Now + FMath::Max(0.05f, FreeShotRecheckSeconds6AO5);
		bFreeShotPlanValid6AO5 = true;
		++FreeShotPlans6AO5;
		if (bHumanAerialCalibrationLog6AO1)
		{
			UE_LOG(LogTemp, Display, TEXT("[HumanShot6AO52] PLAN n=%d mode=%s pose=%s impact=%s eta=%.3f delay=%.3f montage=%s"),
				FreeShotPlans6AO5, bCurrentPoseValid ? TEXT("CURRENT") : TEXT("DIRECT"), *Pose.ToCompactString(), *Sample.Location.ToCompactString(), Sample.TimeFromNow, Delay, *GetNameSafe(Montage));
		}
		return true;
	}
	return false;
}

bool AThirdPersonCppCharacter::CanExecuteImmediateAutoPass6AO55() const
{
	if (!bImmediatePassKickImpact6AO55 ||
		PendingKickMode != ESoccerPendingKickMode::KickAndFollow ||
		!IsValid(ControlledBall) || !IsBallWithinHumanFootPhysicalContact(ControlledBall))
	{
		return false;
	}
	const FVector Aim = (PendingKickTarget - ControlledBall->GetActorLocation()).GetSafeNormal2D();
	const FVector Forward = GetActorForwardVector().GetSafeNormal2D();
	return Aim.IsNearlyZero() || FVector::DotProduct(Forward, Aim) >= 0.f;
}

namespace
{
    bool RearBallUC7611(int32 Mode7611,float Local7611,float Tolerance7611)
    {
        return Mode7611==3 && SoccerReverseShotUC7611::Behind(Local7611,Tolerance7611);
    }
}

bool AThirdPersonCppCharacter::CanExecuteImmediateChargedFootShot6AO54() const
{
	if (!IsValid(ControlledBall) || !IsBallWithinHumanFootPhysicalContact(ControlledBall) ||
		!IsChargedKickBallPositionAligned(ControlledBall->GetActorLocation(), PendingKickTarget))
	{
		return false;
	}
	const FVector Aim = (PendingKickTarget - ControlledBall->GetActorLocation()).GetSafeNormal2D();
	const FVector Forward = GetActorForwardVector().GetSafeNormal2D();
    // Aim-relative alignment alone can still place the ball behind the back.
    if (!Aim.IsNearlyZero() && RearBallUC7611(Stride75.Mode,
        FVector::DotProduct(Forward,ControlledBall->GetActorLocation()-GetActorLocation()),
        ChargedKickAlignedRearTolerance)) return false;
	return Aim.IsNearlyZero() || FVector::DotProduct(Forward, Aim) >= 0.f;
}

namespace
{
    bool SamplePathUC683(const TArray<FSoccerBallTrajectorySample>& Path683,float T683,FVector& Out683)
    {
        for (const auto& P683:Path683)
        {
            if (P683.bHitObstacle || P683.bTrajectoryTerminated) return false;
            if (P683.TimeFromNow+.0001f>=T683) break;
        }
        return SoccerTurnPlanner3422::SampleBall(Path683,T683,Out683);
    }

    bool CompatibleUC6877(UAnimMontage* Clip685,float Duration685,float Rate685)
    {
        if (!Clip685 || !FMath::IsNearlyEqual(Duration685,.1f,.0001f) ||
            !FMath::IsNearlyEqual(Clip685->BlendIn.GetBlendTime(),.1f,.0001f) ||
            static_cast<int32>(Clip685->BlendIn.GetBlendOption())!=0 ||
            !FMath::IsNearlyEqual(Rate685,1.f,.0001f)) return false;
        return true;
    }

    const SoccerShotPoseUC685::FProfile* FrontProfileUC6877(UAnimMontage* Clip77,float Blend77,float Rate77)
    {
        if (!CompatibleUC6877(Clip77,Blend77,Rate77) ||
            !FMath::IsNearlyEqual(Clip77->GetPlayLength(),.522449f,.001f)) return nullptr;
        return SoccerShotPoseUC685::FindFrontUC6876(Clip77->GetFName());
    }

    const SoccerShotPoseUC685::FProfile* ProfileUC685(UAnimMontage* Clip685,float Duration685,float Rate685)
    {
        if (!CompatibleUC6877(Clip685,Duration685,Rate685)) return nullptr;
        return SoccerShotPoseUC685::Find(Clip685->GetFName());
    }

    bool UsesStandClockUC68782(const UAnimMontage* Clip82,const UAnimMontage* Left82,const UAnimMontage* Right82)
    {
        return Clip82 && (Clip82==Left82 || Clip82==Right82) &&
            CVarStandTimingUC6877.GetValueOnGameThread()!=0 && CVarStandClockUC68782.GetValueOnGameThread()!=0;
    }

    // Stand Side POST poses can lead world age by one frame (28-46 ms).
    // Reject an implausible cursor. Never shift the ball or the waiting budget.
    float StandLookupUC68782(float Age82,float Cursor82,float Rate82,float Step82)
    {
        if (!FMath::IsFinite(Age82) || Age82<0.f || !FMath::IsFinite(Cursor82) || Cursor82<0.f ||
            Cursor82<Age82-.005f || Cursor82>Age82+.050f ||
            !FMath::IsNearlyEqual(Rate82,1.f,.0001f) || !FMath::IsFinite(Step82) || Step82<=0.f)
            return -1.f;
        return Cursor82+Rate82*Step82;
    }

    // UC6.8.6 uses a single frame of ball motion. The shooter has already
    // stopped at montage start. Never authorize contact or add delay here.
    struct FFinalStepUC686
    {
        float Gap=-999.f;
        bool bAdvance=false;
    };

    FFinalStepUC686 EvaluateFinalStepUC686(const SoccerShotPoseUC685::FEstimate& Pose686,
        const FTransform& Transform686,const FVector& Next686,float Radius686,float LiveGap686)
    {
        FFinalStepUC686 Result686;
        if (!Pose686.IsHigh() || Next686.ContainsNaN() || Radius686<=0.f) return Result686;
        const FVector* F686=Pose686.Feet;
        const float Left686=SoccerTurnPlanner3422::SegmentDistance(Next686,
            Transform686.TransformPosition(F686[0]),Transform686.TransformPosition(F686[1]));
        const float Right686=SoccerTurnPlanner3422::SegmentDistance(Next686,
            Transform686.TransformPosition(F686[2]),Transform686.TransformPosition(F686[3]));
        if (!FMath::IsFinite(Left686) || !FMath::IsFinite(Right686)) return Result686;
        Result686.Gap=FMath::Min(Left686,Right686)-Radius686;
        Result686.bAdvance=FMath::IsFinite(Result686.Gap) && Result686.Gap>=LiveGap686+3.f;
        return Result686;
    }
}

#if WITH_EDITOR && WITH_EDITORONLY_DATA
namespace
{
    struct FChoiceUC683
    {
        float Start=-1.f, Hit=-1.f, Left=0.f, Right=0.f;
        FVector Player=FVector::ZeroVector, Ball=FVector::ZeroVector;
        UAnimMontage* Montage=nullptr;
        int32 Tested=0;

        // Prefer the earliest close approach. Otherwise keep the smallest gap.
        static bool Prefer(float OldHit,float OldGap,float HitTime,float Gap)
        {
            if (OldHit<0.f) return true;
            if ((Gap<=10.f)!=(OldGap<=10.f)) return Gap<=10.f;
            if (Gap<=10.f && HitTime!=OldHit) return HitTime<OldHit;
            if (Gap!=OldGap) return Gap<OldGap;
            return HitTime<OldHit;
        }
    };


}

namespace
{
    bool ShouldWaitUC682(float,float,float,float);

    bool LeadAuditUC687()
    {
        return CVarLeadAuditUC687.GetValueOnGameThread()!=0 && CVarPoseAuditUC685.GetValueOnGameThread()!=0 &&
            CVarBlendAuditUC684.GetValueOnGameThread()!=0 && CVarShotAuditUC683.GetValueOnGameThread()!=0 &&
            SoccerTraceBridge83::Active();
    }

    float PoseGapUC687(const FVector* Feet687,const FTransform& X687,const FVector& Center687,float Radius687)
    {
        return FMath::Min(SoccerTurnPlanner3422::SegmentDistance(Center687,
            X687.TransformPosition(Feet687[0]),X687.TransformPosition(Feet687[1])),
            SoccerTurnPlanner3422::SegmentDistance(Center687,
            X687.TransformPosition(Feet687[2]),X687.TransformPosition(Feet687[3])))-Radius687;
    }

    bool LiveAuditUC684()
    {
        return CVarBlendAuditUC684.GetValueOnGameThread()!=0 && CVarShotAuditUC683.GetValueOnGameThread()!=0 &&
            SoccerTraceBridge83::Active();
    }

    float WeightUC684(UAnimMontage* M684,float Elapsed684,float Duration684)
    {
        if (Duration684<=KINDA_SMALL_NUMBER) return 1.f;
        const float Alpha684=FMath::Clamp(Elapsed684/Duration684,0.f,1.f);
        return FMath::Clamp(FAlphaBlend::AlphaToBlendOption(Alpha684,M684->BlendIn.GetBlendOption(),
            M684->BlendIn.GetCustomCurve()),0.f,1.f);
    }

    FVector MixPointUC684(const FVector& Base684,const FVector& Drift684,const FVector& Raw684,
        float Horizon684,float W684)
    {
        const FVector Offset684=(Drift684*FMath::Clamp(Horizon684,0.f,.04f)).GetClampedToMaxSize(20.f);
        return FMath::Lerp(Base684+Offset684,Raw684,FMath::Clamp(W684,0.f,1.f));
    }
}

void AThirdPersonCppCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    WatchShotUC6872(false);
    if (PostHandleUC684.IsValid())
    {
        FWorldDelegates::OnWorldPostActorTick.Remove(PostHandleUC684);
        PostHandleUC684.Reset();
    }
    Super::EndPlay(EndPlayReason);
}

bool AThirdPersonCppCharacter::CaptureFeetUC684(FFeetUC684& Out684) const
{
    USkeletalMeshComponent* M684=GetMesh();
    if (!GetWorld() || !IsValid(M684)) return false;
    const FTransform X684=GetActorTransform();
    static const FName Main684[4]={FName(TEXT("LeftFoot")),FName(TEXT("LeftToeBase")),FName(TEXT("RightFoot")),FName(TEXT("RightToeBase"))};
    static const FName Alt684[4]={FName(TEXT("foot_l")),FName(TEXT("ball_l")),FName(TEXT("foot_r")),FName(TEXT("ball_r"))};
    for (int32 I684=0;I684<4;++I684)
    {
        const FName Bone684=M684->GetBoneIndex(Main684[I684])!=INDEX_NONE?Main684[I684]:Alt684[I684];
        if (M684->GetBoneIndex(Bone684)==INDEX_NONE) return false;
        Out684.P[I684]=X684.InverseTransformPosition(M684->GetBoneLocation(Bone684));
        if (Out684.P[I684].ContainsNaN()) return false;
    }
    if (FVector::DistSquared(Out684.P[0],Out684.P[1])<.01f || FVector::DistSquared(Out684.P[2],Out684.P[3])<.01f)
        return false;
    Out684.Time=GetWorld()->GetTimeSeconds();
    return true;
}

AThirdPersonCppCharacter::FFeetUC684 AThirdPersonCppCharacter::FootDriftUC684() const
{
    FFeetUC684 V684;
    const float Dt684=LastFeetUC684.Time-PrevFeetUC684.Time;
    if (PrevFeetUC684.Time<0.f || Dt684<.001f || Dt684>.1f || !GetWorld() ||
        GetWorld()->GetTimeSeconds()-LastFeetUC684.Time>.1f) return V684;
    V684.Time=Dt684;
    for (int32 I684=0;I684<4;++I684)
        V684.P[I684]=(LastFeetUC684.P[I684]-PrevFeetUC684.P[I684])/Dt684;
    return V684;
}

// Editor-only observer. Freeze both endpoints of the spatial comparison
// before the launch. Never refresh bones or change the montage clock.
void AThirdPersonCppCharacter::SamplePose93(UAnimMontage* Clip93,const TCHAR* Phase93,uint32 Attempt93,uint32 Order93)
{
    if (!CVarPoseClock93.GetValueOnGameThread() || !SoccerTraceBridge83::Active() ||
        !GetWorld() || !IsValid(ControlledBall) || !IsValid(Clip93) || !GetMesh()) return;
    auto* Anim93=GetMesh()->GetAnimInstance();
    auto* Inst93=Anim93?Anim93->GetActiveInstanceForMontage(Clip93):nullptr;
    if (!Inst93) return;
    FComparison93 Q93;
    auto& S93=Q93.Before;
    if (!CaptureFeetUC684(S93.Feet)) return;
    S93.Frame=GFrameCounter;
    S93.Id=Inst93->GetInstanceID();
    S93.Cursor=Anim93->Montage_GetPosition(Clip93);
    if (!FMath::IsFinite(S93.Cursor) || S93.Cursor<0.f) return;
    Q93.Clip=Clip93;
    Q93.Body=GetActorTransform();
    Q93.Center=ControlledBall->GetActorLocation();
    Q93.Radius=ControlledBall->GetBallRadiusCm();
    Q93.Step=GetWorld()->GetDeltaSeconds();
    Q93.Phase=Phase93;
    Q93.Attempt=Attempt93;
    Q93.Order=Order93;
    Q93.Method=TEXT("NONE");
    Q93.Estimate=S93.Feet;
    const bool Left93=Clip93==RunningLeftLegPassMontage || Clip93==RunningLeftLegSidePassMontage ||
        Clip93==StandLeftLegPassMontage || Clip93==StandLeftLegSidePassMontage || Clip93==StrikeLeftLegForwardJogMontage;
    const bool Right93=Clip93==RunningRightLegPassMontage || Clip93==RunningRightLegSidePassMontage ||
        Clip93==StandRightLegPassMontage || Clip93==StandRightLegSidePassMontage || Clip93==StrikeRightLegForwardJogMontage;
    if (Left93!=Right93) Q93.Leg=Left93?0:1;
    const bool Front93=Clip93==StandLeftLegPassMontage || Clip93==StandRightLegPassMontage;
    const float Rate93=Inst93->GetPlayRate()*Clip93->RateScale;
    const auto* Profile93=Front93?FrontProfileUC6877(Clip93,Inst93->GetBlendTime(),Rate93):
        ProfileUC685(Clip93,Inst93->GetBlendTime(),Rate93);
    const bool Prev93=Last93.Id==S93.Id && Last93.Frame+1==S93.Frame;
    if (Prev93) Q93.Previous=Last93.Cursor;
    const float Lead93=S93.Cursor-Q93.Previous;
    const auto Reliable93=[Front93](const SoccerShotPoseUC685::FEstimate& P93)
    {
        return Front93?(P93.bValid && P93.Count>=6 && P93.Spread<=2.f):P93.IsHigh();
    };
    const auto Now93=SoccerShotPoseUC685::Predict(Profile93,S93.Cursor);
    const auto Old93=SoccerShotPoseUC685::Predict(Profile93,Q93.Previous);
    const float PriorStep93=Last93.Cursor-Older93.Cursor;
    bool Stale93=Prev93;
    for (int32 B93=0;B93<4 && Stale93;++B93)
        Stale93=FVector::Dist(S93.Feet.P[B93],Last93.Feet.P[B93])<=.1f;
    if (Prev93 && !Stale93) Q93.Method=TEXT("UPDATED");
    if (Stale93 && Lead93>.0001f && Lead93<=.060f)
    {
        const bool Delta93=Reliable93(Now93) && Reliable93(Old93);
        const bool Motion93=Older93.Id==S93.Id && Older93.Frame+1==Last93.Frame &&
            PriorStep93>.001f && PriorStep93<=.060f && Lead93<=1.5f*PriorStep93;
        if (Reliable93(Now93) || Motion93)
        {
            Q93.Method=Delta93?TEXT("DELTA"):Reliable93(Now93)?TEXT("PROFILE"):TEXT("VELOCITY");
            for (int32 J93=0;J93<4;++J93)
            {
                const FVector& Raw93=S93.Feet.P[J93];
                const FVector Shift93=Delta93?Now93.Feet[J93]-Old93.Feet[J93]:
                    Reliable93(Now93)?Now93.Feet[J93]-Raw93:
                    (Last93.Feet.P[J93]-Older93.Feet.P[J93])*(Lead93/PriorStep93);
                Q93.Estimate.P[J93]=Raw93+Shift93.GetClampedToMaxSize(60.f);
            }
        }
    }
    Pending93.Add(Q93);
}

void AThirdPersonCppCharacter::ComparePose93()
{
    if (!CVarPoseClock93.GetValueOnGameThread() || !SoccerTraceBridge83::Active())
    {
        Pending93.Reset();
        Last93=FPoseClock93();
        Older93=FPoseClock93();
        return;
    }
    if (!Pending93.Num() && Early91.Instance==INDEX_NONE && !WindowUC6872.Attempt) return;
    FPoseClock93 Post93;
    Post93.Frame=GFrameCounter;
    auto* Anim93=GetMesh()?GetMesh()->GetAnimInstance():nullptr;
    UAnimMontage* Active93=Anim93?Anim93->GetCurrentActiveMontage():nullptr;
    auto* Inst93=Active93?Anim93->GetActiveInstanceForMontage(Active93):nullptr;
    if (Inst93 && CaptureFeetUC684(Post93.Feet))
    {
        Post93.Id=Inst93->GetInstanceID();
        Post93.Cursor=Anim93->Montage_GetPosition(Active93);
    }
    for (const FComparison93& Q93:Pending93)
    {
        const auto& S93=Q93.Before;
        const bool Same93=S93.Frame==Post93.Frame && Post93.Id==S93.Id &&
            Q93.Clip.IsValid() && Q93.Clip.Get()==Active93;
        const bool Clock93=Same93 && FMath::Abs(Post93.Cursor-S93.Cursor)<=.001f;
        const bool Pred93=Q93.Method!=TEXT("NONE") && Q93.Method!=TEXT("UPDATED");
        const auto Gap93=[&](const FFeetUC684& Feet93,int32 J93)
        {
            return SoccerTurnPlanner3422::SegmentDistance(Q93.Center,
                Q93.Body.TransformPosition(Feet93.P[J93]),Q93.Body.TransformPosition(Feet93.P[J93+1]))-Q93.Radius;
        };
        for (int32 L93=0;L93<2;++L93)
        {
            const int32 J93=2*L93;
            const float Raw93=Gap93(S93.Feet,J93);
            const float Est93=Pred93?Gap93(Q93.Estimate,J93):-999.f;
            const float Ref93=Same93?Gap93(Post93.Feet,J93):-999.f;
            const auto BoneErr93=[&](const FFeetUC684& X93)
            {
                return .5f*(FVector::Dist(X93.P[J93],Post93.Feet.P[J93])+
                    FVector::Dist(X93.P[J93+1],Post93.Feet.P[J93+1]));
            };
            SOCCER_TRACE_EVENT83(this,0,S93.Id,TEXT("HUMAN_UC68793_COMPARE"),
                FString::Printf(TEXT("attempt=%u order=%u phase=%s src=%llu clip=%s leg=%d chosen=%d method=%s dt=%.6f prevS=%.6f cursorS=%.6f postS=%.6f same=%d clockOK=%d raw=%.3f est=%.3f ref=%.3f rawErr=%.3f estErr=%.3f rawBone=%.3f estBone=%.3f"),
                Q93.Attempt,Q93.Order,*Q93.Phase,static_cast<unsigned long long>(S93.Frame),
                *GetNameSafe(Q93.Clip.Get()),L93,Q93.Leg,*Q93.Method,Q93.Step,Q93.Previous,S93.Cursor,
                Post93.Cursor,int32(Same93),int32(Clock93),Raw93,Est93,Ref93,
                Clock93?FMath::Abs(Raw93-Ref93):-1.f,Clock93 && Pred93?FMath::Abs(Est93-Ref93):-1.f,
                Clock93?BoneErr93(S93.Feet):-1.f,Clock93 && Pred93?BoneErr93(Q93.Estimate):-1.f));
        }
    }
    Pending93.Reset();
    Older93=Last93;
    Last93=Post93;
}

namespace
{
    TAutoConsoleVariable<int32> CVarStrideAuditUC7(TEXT("Soccer.UC7.Audit"),1,
        TEXT("Observe the human rig, gait and immediate shots during active editor traces."));
    TAutoConsoleVariable<float> CVarStrideHzUC7(TEXT("Soccer.UC7.Hz"),30.f,
        TEXT("Target gait samples per game second (10-60). Shot probes run every frame."));
}

namespace
{
    TAutoConsoleVariable<int32> CVarStrideAuditUC71(TEXT("Soccer.UC71.Audit"),1,
        TEXT("UC7.1 editor diagnostics only. Requires UC7.Audit and an active trace."));

    // Read reflected properties only. Blueprint recompile may replace the class.
    float ReadFloatUC71(const UStruct* Type71,const void* Data71,FName Key71)
    {
        if (!Type71 || !Data71) return -1.f;
        const FFloatProperty* Float71=FindFProperty<FFloatProperty>(Type71,Key71);
        if (!Float71) return -1.f;
        const float Value71=Float71->GetPropertyValue_InContainer(Data71);
        return FMath::IsFinite(Value71)?Value71:-1.f;
    }

    FString ReadBlendUC71(UAnimInstance* Anim71,float& OutBlend71,float& OutRate72,float& OutClock73)
    {
        OutRate72=-1.f;
        OutClock73=-1.f;
        float Best72=0.f;
        OutBlend71=-1.f;
        if (!IsValid(Anim71)) return TEXT("bp=-1 blend=-1 nodes=0");
        UClass* Type71=Anim71->GetClass();
        const float BP71=ReadFloatUC71(Type71,Anim71,TEXT("Speed"));
        OutBlend71=ReadFloatUC71(Type71,Anim71,TEXT("LocomotionBlendSpeed"));
        FString Detail71;
        int32 Count71=0;
        static const FName Player71(TEXT("AnimNode_BlendSpacePlayer"));
        for (TFieldIterator<FStructProperty> It71(Type71);It71;++It71)
        {
            FStructProperty* Field71=*It71;
            if (!Field71->Struct || Field71->Struct->GetFName()!=Player71) continue;
            const void* Address71=Field71->ContainerPtrToValuePtr<void>(Anim71);
            const float X71=ReadFloatUC71(Field71->Struct,Address71,TEXT("X"));
            const float Rate71=ReadFloatUC71(Field71->Struct,Address71,TEXT("PlayRate"));
            const float Clock71=ReadFloatUC71(Field71->Struct,Address71,TEXT("InternalTimeAccumulator"));
            const float Weight71=ReadFloatUC71(Field71->Struct,Address71,TEXT("BlendWeight"));
            if (Weight71>Best72 && Rate71>=0.f)
            {
                Best72=Weight71;
                OutRate72=Rate71;
                OutClock73=Clock71;
            }
            Detail71+=FString::Printf(TEXT(" node%d=%.2f/%.3f/%.5f/%.4f"),Count71,X71,Rate71,Clock71,Weight71);
            ++Count71;
        }
        // Nominal weights from the verified UC7 Speed grid, NOT live sequence weights.
        // Values at each grid point in Idle/Walk/Jog/Run/Fast sample-index space.
        if (OutBlend71>=0.f)
        {
            static const float Grid71[11]={0.f,100.f/180.f,1.f+20.f/170.f,1.f+120.f/170.f,
                2.2f,2.6f,3.f,3.f+100.f/150.f,4.f,4.f,4.f};
            const float Cell71=FMath::Clamp(OutBlend71*.01f,0.f,10.f);
            const int32 K71=FMath::Min(9,FMath::FloorToInt(Cell71));
            const float Fraction71=Cell71-float(K71);
            float Weights71[5]={};
            for (int32 U71=0;U71<2;++U71)
            {
                const float Sample71=Grid71[K71+U71];
                const int32 Index71=FMath::Min(3,FMath::FloorToInt(Sample71));
                const float Alpha71=Sample71-float(Index71);
                const float W71=U71?Fraction71:1.f-Fraction71;
                Weights71[Index71]+=W71*(1.f-Alpha71);
                Weights71[Index71+1]+=W71*Alpha71;
            }
            Detail71+=FString::Printf(TEXT(" gridEst=%.3f/%.3f/%.3f/%.3f/%.3f"),
                Weights71[0],Weights71[1],Weights71[2],Weights71[3],Weights71[4]);
        }
        return FString::Printf(TEXT("bp=%.2f blend=%.2f nodes=%d%s"),BP71,OutBlend71,Count71,*Detail71);
    }
}

namespace
{
    TAutoConsoleVariable<int32> CVarProbeUC755(TEXT("Soccer.UC755.Audit"),1,TEXT("Passive table lookup at observed landings during capture."));
    TAutoConsoleVariable<int32> CVarCalibrationUC753(TEXT("Soccer.UC753.Audit"),1,TEXT("Passive foot placement and timing during an active trace."));
    TAutoConsoleVariable<int32> CVarChoiceUC743(TEXT("Soccer.UC743.Audit"),1,TEXT("Passive protected stride choice. Requires UC742."));
    TAutoConsoleVariable<int32> CVarPhaseUC742(TEXT("Soccer.UC742.Audit"),1,TEXT("Passive stride phase alternatives. Requires UC741."));
    TAutoConsoleVariable<int32> CVarPreKickUC741(TEXT("Soccer.UC741.Audit"),1,TEXT("Pre-kick observations, requires active human trace."));
    TAutoConsoleVariable<int32> CVarLastStepUC74(TEXT("Soccer.UC74.Audit"),1,TEXT("Passive human step planning. Requires UC731."));
    TAutoConsoleVariable<int32> CVarStepAuditUC731(TEXT("Soccer.UC731.Audit"),1, TEXT("Passive dynamic step audit. Requires UC73."));
    TAutoConsoleVariable<int32> CVarStepAuditUC73(TEXT("Soccer.UC73.Audit"),1,
        TEXT("Passive next two footfalls. Requires UC7, UC71 and active trace."));
}

void AThirdPersonCppCharacter::TraceStepUC73(const SoccerStrideAuditUC71::FSample& In73,
    const SoccerStrideAuditUC71::FResult& Step73,float Clock73,float Rate73,int32 Match73)
{
    if (!CVarStepAuditUC73.GetValueOnGameThread())
    {
        ChoiceUC743=SoccerStrideChoiceUC743::FTracker();
        if (StepAuditUC731.Prev.Id) StepAuditUC731=SoccerStepAuditUC731::FTracker();
        if (StepTrackerUC73.Prev.Id) StepTrackerUC73=SoccerStepPredictionUC73::FTracker();
        return;
    }
    SoccerStepPredictionUC73::FInput I73;
    I73.Id=StrideTraceUC7.Sample;
    I73.Pose=In73;
    I73.Land=Step73.Land;
    I73.Phase=Clock73;
    I73.Rate=Rate73;
    I73.Mask=Step73.Mask|(Match73==1?0u:32768u);
    const FVector Move73=GetVelocity();
    I73.Velocity={Move73.X,Move73.Y,0.f};
    ASoccerBall* Ball73=IsValid(ControlledBall)?ControlledBall:nullptr;
    if (!Ball73 && IsValid(MatchManager)) Ball73=MatchManager->GetSoccerBall();
    if (IsValid(Ball73))
    {
        const FVector Pos73=Ball73->GetActorLocation();
        const FVector Vel73=Ball73->GetBallPhysicsVelocity();
        if (!Pos73.ContainsNaN() && !Vel73.ContainsNaN())
        {
            I73.BallId=Ball73->GetUniqueID();
            I73.Revision=Ball73->GetTrajectoryRevision();
            I73.Ball={Pos73.X,Pos73.Y,Pos73.Z};
            I73.BallVelocity={Vel73.X,Vel73.Y,Vel73.Z};
        }
    }
    if (CVarStepAuditUC731.GetValueOnGameThread())
    {
        float Scale731=0.f,Damping731=0.f,Stop731=0.f;
        if (I73.BallId && Ball73->GetRollingDribbleModel34391(Scale731,Damping731))
            Stop731=Ball73->GetRollingStopSpeed34393();
        else Damping731=-1.f;
        if (CVarProbeUC755.GetValueOnGameThread() && CVarCalibrationUC753.GetValueOnGameThread() &&
            (SoccerTraceBridge83::Active() || Stride75.Mode==3) && CalibrationUC753.LandId==I73.Id && I73.Id &&
            !bIsChargingKickRelease && !PendingKickTarget.ContainsNaN() && !PendingKickTarget.IsNearlyZero() &&
            (PendingKickMode==ESoccerPendingKickMode::KickAndRelease ||
             PendingKickMode==ESoccerPendingKickMode::KickAndFollow))
        {
            namespace Probe755=SoccerStrideProbeUC755;
            const int32 Intent755=PendingKickMode==ESoccerPendingKickMode::KickAndRelease?1:2;
            const int32 Leg755=CalibrationUC753.LandLeg;
            const float Offset755=69.3f; // provisional for non-frontal shots and self passes
            auto E755=Probe755::Predict(I73,Leg755,Damping731,Stop731,Offset755);
            int32 Wanted755=-1;
            UAnimMontage* Clip755=nullptr;
            if (E755.Status==Probe755::Ready)
            {
                const FVector At755(E755.Ball.X,E755.Ball.Y,E755.Ball.Z);
                const FVector Direction755(E755.Axis.X,E755.Axis.Y,0.f);
                float Unused755=0.f;
                Clip755=SelectKickMontageForPose6AO5(PendingKickTarget,At755,Direction755,true,Unused755);
                Wanted755=LegUC741(Clip755);
                Probe755::Choose(E755,Leg755,Wanted755);
            }
            const bool Ref755=Intent755==1 && (Clip755 && (Clip755==RunningLeftLegPassMontage ||
                Clip755==RunningRightLegPassMontage)) && Probe755::Base::XY(I73.BallVelocity,Probe755::Point{})<=1.f;
            SOCCER_TRACE_EVENT83(this,0,INDEX_NONE,TEXT("HUMAN_UC755_QUERY"),
                FString::Printf(TEXT("order=%u src=%u ballId=%u rev=%d intent=%d land=%d speed=%.2f status=%d mask=%u phase=%.5f ref=%d offset=%.2f need=%.3f side=%.3f etaMs=%.3f axis=%.5f/%.5f body=%.2f/%.2f ball=%.2f/%.2f target=%.2f/%.2f clip=%s want=%d options=%u compatible=%u pick=%d"),
                OrderUC741,I73.Id,I73.BallId,I73.Revision,Intent755,Leg755,In73.Speed,int(E755.Status),
                I73.Mask,I73.Phase,int(Ref755),Offset755,E755.Need,E755.Side,1000.f*E755.Seconds,
                E755.Axis.X,E755.Axis.Y,E755.Body.X,E755.Body.Y,E755.Ball.X,E755.Ball.Y,
                PendingKickTarget.X,PendingKickTarget.Y,*GetNameSafe(Clip755),Wanted755,E755.Available,E755.Compatible,E755.Pick));
            for (int32 J755=0;J755<Probe755::Table::MaxSteps;++J755)
            {
                const auto* P755=E755.Options[J755];
                if (!P755) continue;
                SOCCER_TRACE_EVENT83(this,0,INDEX_NONE,TEXT("HUMAN_UC755_OPTION"),
                    FString::Printf(TEXT("order=%u src=%u steps=%d support=%d kick=%d selected=%d cuts=%.1f/%.1f/%.1f/%.1f distance=%.3f error=%.3f ms=%.3f"),
                    OrderUC741,I73.Id,J755+1,P755->FinalSupport(Leg755),P755->ExpectedKicker(Leg755),
                    int(E755.Pick==J755+1),P755->CutPercent(0),P755->CutPercent(1),P755->CutPercent(2),
                    P755->CutPercent(3),P755->DistanceCm(),P755->DistanceCm()-E755.Need,P755->DurationMs()));
            }
            auto& Run76=Sequence76;
            if (Stride75.Mode==3 && Intent755==1 && Stride75.Connected && !CadenceReasonUC72 &&
                SoccerDriveConfig75::Sync.GetValueOnGameThread() && IsValid(ControlledBall) &&
                E755.Pick>=2 && Run76.Begin(E755.Options[E755.Pick-1],OrderUC741,I73.Id,Leg755,Wanted755,E755.Side))
            {
                InitialPhase761=I73.Phase;
                Run76.Ball=I73.BallId; Run76.Revision=I73.Revision;
                Run76.AimX=PendingKickTarget.X; Run76.AimY=PendingKickTarget.Y;
                Run76.AxisX=E755.Axis.X; Run76.AxisY=E755.Axis.Y;
                Run76.X=In73.Body.X; Run76.Y=In73.Body.Y; Run76.Start=In73.Time;
                SOCCER_TRACE_EVENT83(this,0,INDEX_NONE,TEXT("HUMAN_UC76_START"),
                    FString::Printf(TEXT("order=%u src=%u steps=%d initial=%d want=%d phase=%.5f side=%.2f durationMs=%.2f"),
                    Run76.Order,Run76.Source,E755.Pick,Leg755,Wanted755,I73.Phase,E755.Side,Run76.Plan->DurationMs()));
            }
            if (E755.Available)
            {
                auto& O755=ObservationsUC755[CursorUC755++%8u];
                O755.Source=I73.Id; O755.Order=OrderUC741; O755.BallId=I73.BallId;
                O755.Revision=I73.Revision; O755.Intent=Intent755; O755.Time=In73.Time;
                O755.AimX=PendingKickTarget.X; O755.AimY=PendingKickTarget.Y;
                O755.Body=E755.Body; O755.Ball=E755.Ball; O755.Axis=E755.Axis;
                O755.Pick=E755.Pick;
                const auto* Pick755=E755.Pick?E755.Options[E755.Pick-1]:nullptr;
                O755.Expected=Pick755?Pick755->ExpectedKicker(Leg755):-1;
                O755.Duration=Pick755?Pick755->DurationMs()*.001f:E755.Seconds;
                if (Pick755) O755.Body=Probe755::Base::Project(In73.Body,E755.Axis,Pick755->DistanceCm());
            }
        }
        PlanUC741(I73,Damping731,Stop731);
        StepAuditUC731.Push(I73,Damping731,Stop731,[this,Ball73,Damping731,Stop731](const SoccerStepAuditUC731::FShot& Shot731,
            int Status731,const SoccerStepAuditUC731::Input& Before731,const SoccerStepAuditUC731::Input& Now731)
        {
            const auto& L731=Shot731.Linear;
            const auto& D731=Shot731.Dynamic;
            if (CVarLastStepUC74.GetValueOnGameThread() && SoccerLastStepUC74::Near(Shot731))
            {
                const int32 Intent74=PendingKickMode==ESoccerPendingKickMode::KickAndRelease?1:
                    (PendingKickMode==ESoccerPendingKickMode::KickAndFollow?2:0);
                if (!Status731)
                {
                    SoccerLastStepUC74::FContext Context74;
                    Context74.Intent=Intent74;
                    Context74.Radius=IsValid(Ball73)?Ball73->GetBallRadiusCm():0.f;
                    Context74.Damping=Damping731;
                    Context74.Stop=Stop731;
                    if (Intent74 && !PendingKickTarget.IsNearlyZero() && !PendingKickTarget.ContainsNaN())
                    {
                        Context74.Target={PendingKickTarget.X,PendingKickTarget.Y,PendingKickTarget.Z};
                        const float Rad74=D731.Yaw*.01745329252f;
                        const FVector Forward74(std::cos(Rad74),std::sin(Rad74),0.f);
                        const FVector Ball74(D731.Ball.X,D731.Ball.Y,D731.Ball.Z);
                        float Dummy74=0.f;
                        UAnimMontage* Clip74=SelectKickMontageForPose6AO5(PendingKickTarget,Ball74,
                            Forward74,D731.Speed>=RunningKickMinSpeed,Dummy74);
                        if (IsValid(Clip74))
                        {
                            const bool Left74=Clip74==RunningLeftLegPassMontage || Clip74==RunningLeftLegSidePassMontage ||
                                Clip74==StandLeftLegPassMontage || Clip74==StandLeftLegSidePassMontage || Clip74==StrikeLeftLegForwardJogMontage;
                            const bool Right74=Clip74==RunningRightLegPassMontage || Clip74==RunningRightLegSidePassMontage ||
                                Clip74==StandRightLegPassMontage || Clip74==StandRightLegSidePassMontage || Clip74==StrikeRightLegForwardJogMontage;
                            if (Left74!=Right74) Context74.Selected=Left74?0:1;
                        }
                    }
                    else Context74.Intent=0;
                    const auto P74=SoccerLastStepUC74::Plan(Shot731,Now731,Context74);
                    SOCCER_TRACE_EVENT83(this,0,INDEX_NONE,TEXT("HUMAN_UC74_PLAN"),
                        FString::Printf(TEXT("src=%u leg=%d bin=%d kick=%d intent=%d selected=%d angle=%.2f steps=%d flags=%u confidence=%d radius=%.2f want=%.2f/%.2f need=%.2f side=%.2f closing=%.2f length=%.2f cut=%.2f scale=%.5f rate=%.5f advanceMs=%.2f residual=%.2f sideAfter=%.2f adjusted=%.2f/%.2f target=%.2f/%.2f"),
                        D731.Source,D731.Leg,Shot731.Bin,1-D731.Leg,Context74.Intent,Context74.Selected,P74.Angle,
                        P74.Steps,P74.Flags,P74.Confidence,Context74.Radius,P74.Desired.X,P74.Desired.Y,P74.Need,P74.Side,
                        P74.Closing,P74.Length,P74.Cut,P74.Scale,P74.Rate,P74.Advance*1000.f,P74.Residual,P74.SideAfter,
                        P74.Adjusted.X,P74.Adjusted.Y,Context74.Target.X,Context74.Target.Y));
                }
                else
                {
                    SoccerStepPredictionUC73::FScore Score74;
                    Score74.Plan=D731;
                    if (Status731==1) SoccerStepPredictionUC73::Compare(Score74,Before731,Now731);
                    const bool Valid74=Score74.Status==1 && !Shot731.Changed && Score74.Ball>=0.f;
                    float Along74=0.f,Side74=0.f;
                    if (Valid74)
                    {
                        const int32 Toe74=2*D731.Leg+1;
                        const auto Actual74=SoccerStepPredictionUC73::Mix(Before731.Pose.Bones[Toe74],Now731.Pose.Bones[Toe74],Score74.Fraction);
                        const auto Center74=SoccerStepPredictionUC73::Mix(Before731.Ball,Now731.Ball,Score74.Fraction);
                        const auto Error74=SoccerLastStepUC74::Diff(SoccerLastStepUC74::Diff(Actual74,Center74),
                            SoccerLastStepUC74::Diff(D731.Toe,D731.Ball));
                        const float Rad74=D731.Yaw*.01745329252f;
                        Along74=SoccerLastStepUC74::Forward(Error74,std::cos(Rad74),std::sin(Rad74));
                        Side74=SoccerLastStepUC74::Right(Error74,std::cos(Rad74),std::sin(Rad74));
                    }
                    SOCCER_TRACE_EVENT83(this,0,INDEX_NONE,TEXT("HUMAN_UC74_RESULT"),
                        FString::Printf(TEXT("src=%u leg=%d bin=%d sample=%u status=%d valid=%d intentNow=%d errAlong=%.2f errSide=%.2f targetNow=%.2f/%.2f"),
                        D731.Source,D731.Leg,Shot731.Bin,Now731.Id,Status731==1?Score74.Status:Status731,
                        int(Valid74),Intent74,Along74,Side74,PendingKickTarget.X,PendingKickTarget.Y));
                }
            }
            if (!Status731)
            {
                const float Gap731=L731.BallId?SoccerStepPredictionUC73::XY(D731.Toe,D731.Ball):-1.f;
                SOCCER_TRACE_EVENT83(this,0,INDEX_NONE,TEXT("HUMAN_UC731_PLAN"),
                    FString::Printf(TEXT("src=%u leg=%d bin=%d etaMs=%.2f mask=%u speed=%.1f endSpeed=%.1f yaw=%.1f endYaw=%.1f period=%.4f rev=%d roll=%d gap=%.2f toe=%.2f/%.2f ball=%.2f/%.2f"),
                    L731.Source,L731.Leg,Shot731.Bin,L731.Eta*1000.f,Shot731.Flags,L731.Speed,D731.Speed,
                    L731.Yaw,D731.Yaw,L731.Period,L731.Revision,int(Shot731.Ground),Gap731,D731.Toe.X,D731.Toe.Y,D731.Ball.X,D731.Ball.Y));
                return;
            }
            SoccerStepPredictionUC73::FScore A731,B731;
            A731.Plan=L731;
            B731.Plan=D731;
            if (Status731==1)
            {
                if (Shot731.Changed) A731.Plan.BallId=B731.Plan.BallId=0;
                SoccerStepPredictionUC73::Compare(A731,Before731,Now731);
                SoccerStepPredictionUC73::Compare(B731,Before731,Now731);
                Status731=B731.Status;
            }
            const float Lead731=Status731==1?1000.f*L731.Eta+B731.ErrorMs:-1.f;
            SOCCER_TRACE_EVENT83(this,0,INDEX_NONE,TEXT("HUMAN_UC731_RESULT"),
                FString::Printf(TEXT("src=%u leg=%d bin=%d sample=%u status=%d mask=%u leadMs=%.2f errMs=%.2f root0=%.2f root1=%.2f toe0=%.2f toe1=%.2f along=%.2f across=%.2f changed=%d ball0=%.2f ball1=%.2f gap=%.2f gapZ=%.2f"),
                L731.Source,L731.Leg,Shot731.Bin,Now731.Id,Status731,Shot731.Flags,Lead731,B731.ErrorMs,
                A731.Root,B731.Root,A731.Toe,B731.Toe,B731.Along,B731.Across,int(Shot731.Changed),A731.Ball,B731.Ball,B731.Gap,B731.GapZ));
        });
    }
    else if (StepAuditUC731.Prev.Id) StepAuditUC731=SoccerStepAuditUC731::FTracker();
    const auto Batch73=StepTrackerUC73.Push(I73);
    for (int32 N73=0;N73<Batch73.Count;++N73)
    {
        const auto& E73=Batch73.Scores[N73];
        const auto& Plan73=E73.Plan;
        SOCCER_TRACE_EVENT83(this,0,INDEX_NONE,TEXT("HUMAN_UC73_RESULT"),
            FString::Printf(TEXT("src=%u h=%d sample=%u status=%d mask=%u expected=%d observed=%d speed=%.2f etaMs=%.2f errMs=%.3f interp=%.4f rootXY=%.3f pelvisXY=%.3f ankleXY=%.3f toeXY=%.3f along=%.3f across=%.3f ballXY=%.2f actualGapXY=%.2f gapZ=%.2f"),
            Plan73.Source,Plan73.Horizon,I73.Id,E73.Status,Batch73.Mask,Plan73.Leg,I73.Land,
            Plan73.Speed,Plan73.Eta*1000.f,E73.ErrorMs,E73.Fraction,E73.Root,E73.Hip,E73.Ankle,
            E73.Toe,E73.Along,E73.Across,E73.Ball,E73.Gap,E73.GapZ));
    }
    for (int32 N73=0;N73<Batch73.NewCount;++N73)
    {
        const auto& Plan73=Batch73.Issued[N73];
        const float Gap73=Plan73.BallId?SoccerStepPredictionUC73::XY(Plan73.Toe,Plan73.Ball):-1.f;
        SOCCER_TRACE_EVENT83(this,0,INDEX_NONE,TEXT("HUMAN_UC73_PLAN"),
            FString::Printf(TEXT("src=%u h=%d landed=%d expect=%d freeLeg=%d low=%u speed=%.2f yaw=%.2f phase=%.6f rate=%.4f cycle=%.6f etaMs=%.2f root=%.2f/%.2f pelvis=%.2f/%.2f/%.2f ankle=%.2f/%.2f/%.2f toe=%.2f/%.2f/%.2f ballId=%u rev=%d ball=%.2f/%.2f/%.2f gapXY=%.2f"),
            Plan73.Source,Plan73.Horizon,I73.Land,Plan73.Leg,1-Plan73.Leg,Step73.Low,Plan73.Speed,
            Plan73.Yaw,Plan73.Phase,Rate73,Plan73.Period,Plan73.Eta*1000.f,Plan73.Root.X,Plan73.Root.Y,
            Plan73.Hip.X,Plan73.Hip.Y,Plan73.Hip.Z,Plan73.Ankle.X,Plan73.Ankle.Y,Plan73.Ankle.Z,
            Plan73.Toe.X,Plan73.Toe.Y,Plan73.Toe.Z,Plan73.BallId,Plan73.Revision,Plan73.Ball.X,
            Plan73.Ball.Y,Plan73.Ball.Z,Gap73));
    }
    if (I73.Land>=0 && !Batch73.NewCount)
    {
        SOCCER_TRACE_EVENT83(this,0,INDEX_NONE,TEXT("HUMAN_UC73_SKIP"),
            FString::Printf(TEXT("sample=%u landed=%d mask=%u phase=%.6f rate=%.4f"),
                I73.Id,I73.Land,Batch73.Mask,I73.Phase,I73.Rate));
    }
}

int32 AThirdPersonCppCharacter::LegUC741(UAnimMontage* Clip741) const
{
    if (!IsValid(Clip741)) return -1;
    const bool L741=Clip741==RunningLeftLegPassMontage || Clip741==RunningLeftLegSidePassMontage ||
        Clip741==StandLeftLegPassMontage || Clip741==StandLeftLegSidePassMontage || Clip741==StrikeLeftLegForwardJogMontage;
    const bool R741=Clip741==RunningRightLegPassMontage || Clip741==RunningRightLegSidePassMontage ||
        Clip741==StandRightLegPassMontage || Clip741==StandRightLegSidePassMontage || Clip741==StrikeRightLegForwardJogMontage;
    return L741==R741?-1:(L741?0:1);
}

namespace
{
    struct FFootMeasureUC753
    {
        float T,X,Y,Z,Gap,Scale;
    };
    // Closest point on ankle-to-toe segment relative to ball center, actor axes.
    // Report interior overlap separately to avoid reversing direction inside.
    FFootMeasureUC753 MeasureFootUC753(const FVector& A,const FVector& B,const FVector& Center,float Radius)
    {
        const FVector D=B-A;
        const FVector R=A-Center;
        const float Len2=D.X*D.X+D.Y*D.Y+D.Z*D.Z;
        const float T=Len2>0.f?FMath::Clamp(-(R.X*D.X+R.Y*D.Y+R.Z*D.Z)/Len2,0.f,1.f):0.f;
        const float X=R.X+D.X*T,Y=R.Y+D.Y*T,Z=R.Z+D.Z*T;
        const float Dist=FMath::Sqrt(X*X+Y*Y+Z*Z);
        return {T,X,Y,Z,Dist-Radius,Dist>Radius?(Dist-Radius)/Dist:0.f};
    }
}

void AThirdPersonCppCharacter::TraceBoundaryUC741(int32 Stage741,UAnimMontage* Clip741,const FVector& Aim741,float Delay741)
{
    if (!CVarPreKickUC741.GetValueOnGameThread() || !SoccerTraceBridge83::Active() || !IsValid(ControlledBall)) return;
    FFeetUC684 Feet741;
    const bool Valid741=CaptureFeetUC684(Feet741);
    const FVector Center741=ControlledBall->GetActorLocation();
    const FVector Local741=GetActorTransform().InverseTransformPosition(Center741);
    const FVector Body741=GetActorLocation();
    if (CVarPhaseUC742.GetValueOnGameThread() && IsValid(GetMesh()))
    {
        float X742=-1.f,Rate742=-1.f,Clock742=-1.f;
        ReadBlendUC71(GetMesh()->GetAnimInstance(),X742,Rate742,Clock742);
        SOCCER_TRACE_EVENT83(this,0,INDEX_NONE,TEXT("HUMAN_UC742_CLOCK"),
            FString::Printf(TEXT("order=%u sample=%u stage=%d rev=%d phase=%.6f blend=%.2f rate=%.4f"),
            Stage741==4?ActiveOrderUC741:OrderUC741,StrideTraceUC7.Sample,Stage741,
            ControlledBall->GetTrajectoryRevision(),Clock742,X742,Rate742));
    }
    const auto& P741=Feet741.P;
    if (CVarChoiceUC743.GetValueOnGameThread())
    {
        const float Radius743=ControlledBall->GetBallRadiusCm();
        const float L743=Valid741?SoccerTurnPlanner3422::SegmentDistance(Local741,P741[0],P741[1])-Radius743:999.f;
        const float R743=Valid741?SoccerTurnPlanner3422::SegmentDistance(Local741,P741[2],P741[3])-Radius743:999.f;
        const int32 Near743=Valid741?SoccerStrideChoiceUC743::Nearest(L743,R743,3.f,15.f):-1;
        SOCCER_TRACE_EVENT83(this,0,INDEX_NONE,TEXT("HUMAN_UC743_FOOT"),
            FString::Printf(TEXT("order=%u sample=%u stage=%d rev=%d valid=%d nearLeg=%d gapL=%.2f gapR=%.2f"),
            Stage741==4?ActiveOrderUC741:OrderUC741,StrideTraceUC7.Sample,Stage741,
            ControlledBall->GetTrajectoryRevision(),int(Valid741),Near743,L743,R743));
        ChoiceUC743=SoccerStrideChoiceUC743::FTracker();
    }
    SOCCER_TRACE_EVENT83(this,0,INDEX_NONE,TEXT("HUMAN_UC741_BOUNDARY"),
        FString::Printf(TEXT("order=%u sample=%u stage=%d ballId=%u rev=%d clip=%s kick=%d delayMs=%.2f valid=%d aim=%.2f/%.2f body=%.2f/%.2f/%.2f yaw=%.3f ball=%.2f/%.2f/%.2f local=%.2f/%.2f/%.2f ankleL=%.2f/%.2f/%.2f toeL=%.2f/%.2f/%.2f ankleR=%.2f/%.2f/%.2f toeR=%.2f/%.2f/%.2f"),
        Stage741==4?ActiveOrderUC741:OrderUC741,StrideTraceUC7.Sample,Stage741,ControlledBall->GetUniqueID(),ControlledBall->GetTrajectoryRevision(),
        *GetNameSafe(Clip741),LegUC741(Clip741),Delay741*1000.f,int(Valid741),Aim741.X,Aim741.Y,
        Body741.X,Body741.Y,Body741.Z,GetActorRotation().Yaw,Center741.X,Center741.Y,Center741.Z,Local741.X,Local741.Y,Local741.Z,
        P741[0].X,P741[0].Y,P741[0].Z,P741[1].X,P741[1].Y,P741[1].Z,
        P741[2].X,P741[2].Y,P741[2].Z,P741[3].X,P741[3].Y,P741[3].Z));
    if (CVarCalibrationUC753.GetValueOnGameThread())
    {
        auto& Cal753=CalibrationUC753;
        const float Now753=GetWorld()->GetTimeSeconds();
        const uint32 Order753=Stage741==4?ActiveOrderUC741:OrderUC741;
        const uint32 Ball753=ControlledBall->GetUniqueID();
        const int32 Kick753=LegUC741(Clip741);
        if (Stage741==2 || Stage741==3)
        {
            Cal753.StartOrder=Order753;
            Cal753.StartBall=Ball753;
            Cal753.StartTime=Now753;
            Cal753.Delay=Delay741;
            Cal753.StartStage=Stage741;
            Cal753.StartLeg=Kick753;
        }
        const float Age753=Now753-Cal753.StartTime;
        const bool Pair753=Stage741==4 && Cal753.StartTime>=0.f && Cal753.StartOrder==Order753 &&
            Cal753.StartBall==Ball753 && Age753>=0.f && Age753<=2.f &&
            (Cal753.StartLeg<0 || Kick753<0 || Cal753.StartLeg==Kick753);
        const float Since753=Now753-Cal753.LandTime;
        const bool Known753=Cal753.LandTime>=0.f && Since753>=0.f && Since753<=1.f &&
            Now753-Cal753.Previous<=.080f;
        const auto& Seq761=Sequence76;
        if (Seq761.Plan && Seq761.Order==Order753 && Seq761.Ball==Ball753 &&
            Stage741>=2 && Stage741<=5 && Now753>=Seq761.Start && Now753-Seq761.Start<=1.5f)
        {
            float Blend761=-1.f,Rate761=-1.f,Phase761=-1.f;
            if (IsValid(GetMesh())) ReadBlendUC71(GetMesh()->GetAnimInstance(),Blend761,Rate761,Phase761);
            const float Forward761=(Body741.X-Seq761.X)*Seq761.AxisX+(Body741.Y-Seq761.Y)*Seq761.AxisY;
            const bool Seen761=Known753 && Cal753.LandTime>=Seq761.Start && Cal753.LandLeg>=0;
            SOCCER_TRACE_EVENT83(this,0,INDEX_NONE,TEXT("HUMAN_UC761_SUPPORT"),
                FString::Printf(TEXT("order=%u src=%u stage=%d sample=%u steps=%d planned=%d needed=%d observed=%d landId=%u ageMs=%.2f remaining=%.2f dtMs=%.2f phase0=%.5f phase=%.5f phaseErr=%.5f localF=%.2f localR=%.2f behind=%d"),
                Order753,Seq761.Source,Stage741,StrideTraceUC7.Sample,int(Seq761.Plan->Count),
                Seq761.Plan->FinalSupport(Seq761.Leg),Kick753>=0?1-Kick753:-1,Seen761?Cal753.LandLeg:-1,
                Seen761?Cal753.LandId:0u,Seen761?Since753*1000.f:-1.f,Seq761.Plan->DistanceCm()-Forward761,
                (Now753-Seq761.Start)*1000.f-Seq761.Plan->DurationMs(),InitialPhase761,Phase761,
                SoccerContactUC761::PhaseError(InitialPhase761,Phase761,Seq761.Plan->Count),
                Local741.X,Local741.Y,int(Local741.X<0.f)));
        }
        const FVector V753=GetVelocity();
        const FVector BallV753=ControlledBall->GetBallPhysicsVelocity();
        const float Radius753=ControlledBall->GetBallRadiusCm();
        const float Base753=GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
        SOCCER_TRACE_EVENT83(this,0,INDEX_NONE,TEXT("HUMAN_UC753_TIMING"),
            FString::Printf(TEXT("order=%u sample=%u stage=%d ballId=%u rev=%d kick=%d landId=%u landLeg=%d landMs=%.3f paired=%d startStage=%d elapsedMs=%.3f timingValid=%d lateMs=%.3f vel=%.2f/%.2f/%.2f ballVel=%.2f/%.2f/%.2f radius=%.3f half=%.3f"),
            Order753,StrideTraceUC7.Sample,Stage741,Ball753,ControlledBall->GetTrajectoryRevision(),Kick753,
            Known753?Cal753.LandId:0u,Known753?Cal753.LandLeg:-1,Known753?Since753*1000.f:-1.f,
            int(Pair753),Pair753?Cal753.StartStage:0,Pair753?1000.f*Age753:-1.f,
            int(Pair753 && Cal753.StartStage==2),Pair753 && Cal753.StartStage==2?1000.f*(Age753-Cal753.Delay):0.f,
            V753.X,V753.Y,V753.Z,BallV753.X,BallV753.Y,BallV753.Z,Radius753,Base753));
        if (Stage741>=4) Cal753.StartTime=-1.f;
        if (Valid741 && Radius753>0.f)
        {
            for (int32 J753=0;J753<2;++J753)
            {
                const FVector& Ankle753=P741[2*J753];
                const FVector& Toe753=P741[2*J753+1];
                const auto M753=MeasureFootUC753(Ankle753,Toe753,Local741,Radius753);
                SOCCER_TRACE_EVENT83(this,0,INDEX_NONE,TEXT("HUMAN_UC753_FOOT"),
                    FString::Printf(TEXT("order=%u sample=%u stage=%d rev=%d leg=%d kick=%d t=%.4f gap=%.3f rel=%.3f/%.3f/%.3f sep=%.3f/%.3f/%.3f toe=%.3f/%.3f/%.3f zA=%.3f zT=%.3f"),
                    Order753,StrideTraceUC7.Sample,Stage741,ControlledBall->GetTrajectoryRevision(),J753,Kick753,
                    M753.T,M753.Gap,M753.X,M753.Y,M753.Z,M753.X*M753.Scale,M753.Y*M753.Scale,M753.Z*M753.Scale,
                    Toe753.X-Local741.X,Toe753.Y-Local741.Y,Toe753.Z-Local741.Z,Ankle753.Z+Base753,Toe753.Z+Base753));
            }
        }
        if (Stage741==4 || Stage741==5)
        {
            Cal753.Frame=GFrameCounter;
            Cal753.ImpactOrder=Order753;
            Cal753.ImpactStage=Stage741;
            Cal753.ImpactLeg=Kick753;
            Cal753.ImpactRev=ControlledBall->GetTrajectoryRevision();
            Cal753.Radius=Radius753;
            Cal753.ImpactTime=Now753;
            Cal753.Center=Center741;
        }
    }
    // Compare at commitment, before the capsule stops and ball revision changes.
    // Later stage 4 is correlated via UC753_TIMING, never counted twice.
    if (CVarProbeUC755.GetValueOnGameThread() && (Stage741==2 || Stage741==3 || Stage741==5))
    {
        namespace Probe755=SoccerStrideProbeUC755;
        const int32 Actual755=LegUC741(Clip741);
        const int32 Intent755=PendingKickMode==ESoccerPendingKickMode::KickAndRelease?1:
            (PendingKickMode==ESoccerPendingKickMode::KickAndFollow?2:0);
        const Probe755::Point Body755{Body741.X,Body741.Y,Body741.Z};
        const Probe755::Point Ball755{Center741.X,Center741.Y,Center741.Z};
        int32 Matched755=0;
        for (auto& O755:ObservationsUC755)
        {
            if (!O755.Source) continue;
            const float Age755=GetWorld()->GetTimeSeconds()-O755.Time;
            unsigned Flags755=0;
            if (Age755<0.f || Age755>1.25f) Flags755|=1u;
            if (O755.Order!=OrderUC741 || O755.Intent!=Intent755) Flags755|=2u;
            if (O755.BallId!=ControlledBall->GetUniqueID() || O755.Revision!=ControlledBall->GetTrajectoryRevision()) Flags755|=4u;
            if (FMath::Abs(O755.AimX-Aim741.X)>1.f || FMath::Abs(O755.AimY-Aim741.Y)>1.f) Flags755|=8u;
            if (!Flags755) ++Matched755;
            SOCCER_TRACE_EVENT83(this,0,INDEX_NONE,TEXT("HUMAN_UC755_COMPARE"),
                FString::Printf(TEXT("order=%u srcOrder=%u src=%u stage=%d flags=%u pick=%d expected=%d actual=%d dtMs=%.3f bodyF=%.3f bodyR=%.3f ballF=%.3f ballR=%.3f"),
                OrderUC741,O755.Order,O755.Source,Stage741,Flags755,O755.Pick,O755.Expected,Actual755,
                (Age755-O755.Duration)*1000.f,Probe755::Along(Body755,O755.Body,O755.Axis),
                Probe755::Across(Body755,O755.Body,O755.Axis),Probe755::Along(Ball755,O755.Ball,O755.Axis),
                Probe755::Across(Ball755,O755.Ball,O755.Axis)));
            O755.Source=0;
        }
        SOCCER_TRACE_EVENT83(this,0,INDEX_NONE,TEXT("HUMAN_UC755_RESULT"),
            FString::Printf(TEXT("order=%u sample=%u stage=%d intent=%d actual=%d matched=%d"),
            OrderUC741,StrideTraceUC7.Sample,Stage741,Intent755,Actual755,Matched755));
    }
}

void AThirdPersonCppCharacter::PlanUC741(const SoccerStepPredictionUC73::FInput& I741,float Damping741,float Stop741)
{
    namespace Pre741=SoccerPreKickUC741;
    if (!CVarPreKickUC741.GetValueOnGameThread() || !IsValid(ControlledBall) || !I741.BallId ||
        I741.BallId!=ControlledBall->GetUniqueID() || PendingKickTarget.ContainsNaN() || PendingKickTarget.IsNearlyZero() ||
        (I741.Pose.Mask&(2u|4u|8u|16u)) || (I741.Mask&512u) || I741.Pose.Speed<190.f ||
        I741.Pose.Speed>985.f || Pre741::Base::XY(I741.Pose.Body,I741.Ball)>650.f) return;
    const bool Shot741=PendingKickMode==ESoccerPendingKickMode::KickAndRelease;
    if (!Shot741 && PendingKickMode!=ESoccerPendingKickMode::KickAndFollow) return;
    const auto& A741=StepAuditUC731.Prev;
    const float P741=Pre741::Period(I741,A741);
    if (P741<=0.f) return;
    const float Reach741=GetHumanFootImpactMaxDistance3432();
    const float Radius741=ControlledBall->GetBallRadiusCm();
    const bool Immediate741=Shot741?(bImmediateChargedFootShot6AO54 && !bIsChargingKickRelease &&
        bHasPendingKickHorizontalSpeedOverride):bImmediatePassKickImpact6AO55;
    // Earliest geometric opportunity. No calls to rule registration, montage
    // execution or mutable trajectory builders. Search in 10 ms increments.
    for (int N741=0;N741<=45;++N741)
    {
        const float T741=.01f*N741;
        auto F741=Pre741::Audit::Forecast(I741,A741,P741,N741?T741:.0001f,0,0,Damping741,Stop741);
        auto& Q741=F741.Dynamic;
        if (!N741) {Q741.Ball=I741.Ball;Q741.Root=I741.Pose.Body;Q741.Yaw=I741.Pose.Yaw;}
        const float H741=Q741.Ball.Z-I741.Pose.Floor;
        if (H741<HumanFootContactMinimumHeight || H741>HumanFootContactMaximumHeight ||
            Pre741::Base::XY(Q741.Root,Q741.Ball)>Reach741) continue;
        const FVector B741(Q741.Ball.X,Q741.Ball.Y,Q741.Ball.Z);
        const FVector From741(Q741.Root.X,Q741.Root.Y,Q741.Root.Z);
        const float Rad741=Q741.Yaw*.01745329252f;
        const FVector Face741(std::cos(Rad741),std::sin(Rad741),0.f);
        const FVector Aim741=(PendingKickTarget-B741).GetSafeNormal2D();
        if (Aim741.IsNearlyZero() || FVector::DotProduct(Aim741,Face741)<0.f ||
            (Shot741 && !IsFreeShotContactAtPose6AO5(B741,From741,PendingKickTarget,0.f))) continue;
        float Dummy741=0.f;
        UAnimMontage* Clip741=SelectKickMontageForPose6AO5(PendingKickTarget,B741,Face741,
            Q741.Speed>=RunningKickMinSpeed,Dummy741);
        const int32 Kick741=LegUC741(Clip741);
        float Delay741=0.f,Rate741=1.f;
        if (IsValid(Clip741) && !Immediate741)
        {
            const float Len741=Clip741->GetPlayLength();
            const float Raw741=GetKickImpactDelayForMontage(Clip741,Len741);
            Rate741=BuildHumanKickMontagePhysicalPlayRate(ControlledBall,Raw741,false);
            Delay741=ResolveKickImpactDelay6AO5(Raw741,Len741,Rate741);
        }
        const bool Front741=Clip741 && (Clip741==StandLeftLegPassMontage || Clip741==StandRightLegPassMontage);
        const auto* Profile741=!IsValid(Clip741)?nullptr:(Front741?
            FrontProfileUC6877(Clip741,Clip741->BlendIn.GetBlendTime(),Clip741->RateScale*Rate741):
            ProfileUC685(Clip741,Clip741->BlendIn.GetBlendTime(),Clip741->RateScale*Rate741));
        const bool Side741=Clip741 && (Clip741==RunningLeftLegSidePassMontage || Clip741==RunningRightLegSidePassMontage);
        const bool Run741=Clip741 && (Side741 || Clip741==RunningLeftLegPassMontage || Clip741==RunningRightLegPassMontage);
        float Early741=0.f;
        if (Shot741 && Immediate741 && Run741 && Kick741>=0 && CVarEarlyUC68791.GetValueOnGameThread())
        {
            // Conservative bound for an optional UC6 early start, not a commitment.
            for (int J741=Side741?55:90;J741>=(Side741?20:45);J741-=5)
            {
                const float Lead741=.001f*J741;
                if (Lead741>T741) continue;
                const auto Pose741=SoccerShotPoseUC685::Predict(Profile741,Lead741);
                if (!Pose741.IsHigh()) continue;
                FTransform Transform741=GetActorTransform();
                Transform741.SetLocation(From741);
                Transform741.SetRotation(FRotator(0.f,Q741.Yaw,0.f).Quaternion());
                const FVector* Pair741=Pose741.Feet+2*Kick741;
                if (SoccerTurnPlanner3422::SegmentDistance(B741,Transform741.TransformPosition(Pair741[0]),
                    Transform741.TransformPosition(Pair741[1]))<=Radius741+10.f) {Early741=Lead741;break;}
            }
        }
        const float Start741=FMath::Max(0.f,T741-Delay741-Early741);
        if (CVarPhaseUC742.GetValueOnGameThread())
        {
            // Evaluate every option at the same predicted start, before the
            // montage. Keep the hit estimate and UC741 results independent.
            auto At742=Pre741::Audit::Forecast(I741,A741,P741,Start741>0.f?Start741:.0001f,
                0,0,Damping741,Stop741).Dynamic;
            if (Start741<=0.f)
            {
                At742.Root=I741.Pose.Body; At742.Yaw=I741.Pose.Yaw;
                At742.Ball=I741.Ball; At742.Speed=I741.Pose.Speed;
            }
            const auto Delta742=Pre741::Last::Diff(At742.Ball,At742.Root);
            const float Radians742=At742.Yaw*.01745329252f;
            const float C742=std::cos(Radians742),S742=std::sin(Radians742);
            const Pre741::Point Local742={Pre741::Last::Forward(Delta742,C742,S742),
                Pre741::Last::Right(Delta742,C742,S742),At742.Ball.Z-I741.Pose.Floor};
            const auto Set742=SoccerPhaseUC742::Compare(I741.Phase,P741,At742.Speed,Start741,
                Local742,Radius741,I741.Mask,F741.Ground);
            const int32 Pick742=Kick741>=0 && !Set742.Flags && Set742.Gain[Kick741]>=3.f?
                Set742.Best[Kick741]:0;
            if (CVarChoiceUC743.GetValueOnGameThread())
            {
                // The optional UC6 lead remains a separate scenario. Project
                // the body AND ball again at the ordinary start when needed.
                const float Normal743=FMath::Max(0.f,T741-Delay741);
                const auto At743=Early741>0.f?Pre741::Audit::Forecast(I741,A741,P741,Normal743,
                    0,0,Damping741,Stop741).Dynamic:At742;
                const auto Delta743=Pre741::Last::Diff(At743.Ball,At743.Root);
                const float Rad743=At743.Yaw*.01745329252f;
                const float C743=std::cos(Rad743),S743=std::sin(Rad743);
                const Pre741::Point Local743={Pre741::Last::Forward(Delta743,C743,S743),
                    Pre741::Last::Right(Delta743,C743,S743),At743.Ball.Z-I741.Pose.Floor};
                const auto Set743=Early741>0.f?SoccerPhaseUC742::Compare(I741.Phase,P741,At743.Speed,Normal743,
                    Local743,Radius741,I741.Mask,F741.Ground):Set742;
                const auto& Base743=Set743.Options[0];
                const bool Direct743=!Shot741 && !Clip741;
                const int32 Guess743=Direct743?SoccerStrideChoiceUC743::Nearest(
                    Base743.GapCm[0],Base743.GapCm[1],8.f,45.f):-1;
                const int32 Leg743=Direct743?Guess743:Kick741;
                auto D743=SoccerStrideChoiceUC743::Evaluate(Set743,Leg743);
                const auto Alt743=SoccerStrideChoiceUC743::Evaluate(Set742,Leg743);
                const float Side743=Aim741.Y*C743-Aim741.X*S743;
                const float Ahead743=Aim741.X*C743+Aim741.Y*S743;
                if (Direct743 && (Ahead743<0.f || (std::fabs(Side743)>Ahead743 &&
                    Leg743==(Side743<0.f?0:1)))) D743.Flags|=512u;
                SoccerStrideChoiceUC743::FKey K743;
                K743.Order=OrderUC741; K743.Sample=I741.Id; K743.Ball=I741.BallId;
                K743.Rev=I741.Revision; K743.Intent=Shot741?1:2;
                K743.X=PendingKickTarget.X; K743.Y=PendingKickTarget.Y;
                K743.Time=I741.Pose.Time; K743.Start=K743.Time+Normal743;
                const int32 Stable743=ChoiceUC743.Push(K743,D743);
                // Primary reason for retaining natural cadence; flags and bitsets
                // retain simultaneous exclusions. No effect on the selector.
                const int32 Reason743=Stable743?0:Leg743<0?1:D743.Flags?2:
                    D743.Raw?3:!(D743.Safe&30u)?4:5;
                if (Shot741 && Run741 && Stable743>0 && Leg743>=0 && Normal743>=.09f &&
                    Stride75.ReadyToArm(OrderUC741,I741.Revision,PendingKickTarget.X,PendingKickTarget.Y))
                {
                    // Recheck the actual capped option. Eligibility of a larger
                    // option does not guarantee safety of the smaller one.
                    const int32 Pick75=Stable743>2?2:Stable743;
                    const unsigned Bit75=1u<<Pick75;
                    if ((D743.Safe&Bit75) && D743.Gain[Pick75]>=3.f &&
                        (Early741<=0.f || !(Alt743.Lost&Bit75)))
                    {
                        Stride75.Arm(I741.BallId,OrderUC741,I741.Revision,PendingKickTarget.X,
                            PendingKickTarget.Y,K743.Start,Pick75);
                        SOCCER_TRACE_EVENT83(this,0,INDEX_NONE,TEXT("HUMAN_UC75_ARM"),
                            FString::Printf(TEXT("order=%u src=%u rev=%d kick=%d pick=%d ms=%.2f gain=%.2f"),
                            OrderUC741,I741.Id,I741.Revision,Leg743,Pick75,Normal743*1000.f,D743.Gain[Pick75]));
                    }
                }
                const auto& O743=Set743.Options[Stable743];
                SOCCER_TRACE_EVENT83(this,0,INDEX_NONE,TEXT("HUMAN_UC743_CHOICE"),
                    FString::Printf(TEXT("order=%u src=%u rev=%d intent=%d direct=%d leg=%d notify=%u normalMs=%.2f altMs=%.2f flags=%u safe=%u lost=%u raw=%d stable=%d reason=%d best10=%d best15=%d altRaw=%d altFlags=%u old=%d phase=%.6f chosenPhase=%.6f low=%d chosenLow=%d gapL=%.2f gapR=%.2f chosenL=%.2f chosenR=%.2f gains=%.2f/%.2f/%.2f/%.2f/%.2f/%.2f"),
                    OrderUC741,I741.Id,I741.Revision,K743.Intent,int(Direct743),Leg743,I741.Pose.Notify,
                    Normal743*1000.f,Early741>0.f?Start741*1000.f:-1.f,D743.Flags,D743.Safe,D743.Lost,
                    D743.Raw,Stable743,Reason743,D743.Best,D743.Ceiling,Early741>0.f?Alt743.Raw:-1,Alt743.Flags,
                    Pick742,Base743.Phase,O743.Phase,Base743.Low,O743.Low,Base743.GapCm[0],Base743.GapCm[1],
                    O743.GapCm[0],O743.GapCm[1],D743.Gain[1],D743.Gain[2],D743.Gain[3],D743.Gain[4],D743.Gain[5],D743.Gain[6]));
            }
            SOCCER_TRACE_EVENT83(this,0,INDEX_NONE,TEXT("HUMAN_UC742_PHASE"),
                FString::Printf(TEXT("order=%u src=%u rev=%d kick=%d flags=%u startMs=%.2f phase=%.6f period=%.6f speed=%.2f yaw=%.2f origin=%.2f/%.2f/%.2f local=%.2f/%.2f/%.2f radius=%.2f bestL=%d bestR=%d gainL=%.2f gainR=%.2f pick=%d"),
                OrderUC741,I741.Id,I741.Revision,Kick741,Set742.Flags,Start741*1000.f,I741.Phase,P741,
                At742.Speed,At742.Yaw,At742.Root.X,At742.Root.Y,I741.Pose.Floor,Local742.X,Local742.Y,Local742.Z,
                Radius741,Set742.Best[0],Set742.Best[1],Set742.Gain[0],Set742.Gain[1],Pick742));
            if (!(Set742.Flags&128u))
            {
                for (int32 J742=0;J742<7;++J742)
                {
                    const auto& O742=Set742.Options[J742];
                    const auto& B742=O742.Pose.Feet;
                    SOCCER_TRACE_EVENT83(this,0,INDEX_NONE,TEXT("HUMAN_UC742_OPTION"),
                        FString::Printf(TEXT("order=%u src=%u opt=%d scale=%.3f rate=%.5f phase=%.6f low=%d gapL=%.2f gapR=%.2f costL=%.2f costR=%.2f ankleL=%.2f/%.2f/%.2f toeL=%.2f/%.2f/%.2f ankleR=%.2f/%.2f/%.2f toeR=%.2f/%.2f/%.2f"),
                        OrderUC741,I741.Id,J742,O742.Scale,O742.Rate,O742.Phase,O742.Low,
                        O742.GapCm[0],O742.GapCm[1],O742.Cost[0],O742.Cost[1],
                        B742[0].X,B742[0].Y,B742[0].Z,B742[1].X,B742[1].Y,B742[1].Z,
                        B742[2].X,B742[2].Y,B742[2].Z,B742[3].X,B742[3].Y,B742[3].Z));
                }
            }
        }
        const auto W741=Pre741::Before(I741.Phase,I741.Pose.Speed,P741,Start741);
        const float Age741=(Delay741+Early741)*Rate741;
        const auto Ref741=SoccerShotPoseUC685::Predict(Profile741,Age741>0.f?Age741:.035f);
        const bool Cal741=Kick741>=0 && Ref741.IsHigh();
        Pre741::FFit Fit741;
        Pre741::Point Toe741,Offset741;
        if (W741.Leg>=0)
        {
            const auto Foot741=Pre741::Audit::Forecast(I741,A741,P741,W741.Landing,W741.Leg,0,Damping741,Stop741);
            Toe741=Foot741.Dynamic.Toe;
            if (Cal741 && Kick741!=W741.Leg)
            {
                const FVector Delta741=Ref741.Feet[2*W741.Leg+1]-Ref741.Feet[2*Kick741+1];
                Offset741={Delta741.X,Delta741.Y,0.f};
                Fit741=Pre741::Fit(Foot741.Dynamic,Q741.Ball,Offset741,Radius741,Aim741.X,Aim741.Y);
            }
        }
        const bool FitValid741=W741.Leg>=0 && Cal741 && Kick741!=W741.Leg && F741.Ground && Radius741>0.f;
        SOCCER_TRACE_EVENT83(this,0,INDEX_NONE,TEXT("HUMAN_UC741_PLAN"),
            FString::Printf(TEXT("order=%u src=%u ballId=%u rev=%d intent=%d mask=%u roll=%d clip=%s kick=%d hitMs=%.2f startMs=%.2f earlyMs=%.2f delayMs=%.2f steps=%d leg=%d landMs=%.2f spareMs=%.2f nextMs=%.2f aim=%.2f/%.2f bodyHit=%.2f/%.2f ballHit=%.2f/%.2f toe=%.2f/%.2f profile=%d refMs=%.2f proxy=%d offset=%.2f/%.2f fit=%d flags=%u along=%.2f side=%.2f cut=%.2f rate=%.5f residual=%.2f"),
            OrderUC741,I741.Id,I741.BallId,I741.Revision,Shot741?1:2,I741.Mask,int(F741.Ground),*GetNameSafe(Clip741),
            Kick741,T741*1000.f,Start741*1000.f,Early741*1000.f,Delay741*1000.f,W741.Count,W741.Leg,
            W741.Landing*1000.f,W741.Spare*1000.f,W741.Next*1000.f,PendingKickTarget.X,PendingKickTarget.Y,
            Q741.Root.X,Q741.Root.Y,Q741.Ball.X,Q741.Ball.Y,Toe741.X,Toe741.Y,int(Cal741),Age741>0.f?Age741*1000.f:35.f,
            int(Age741<=0.f),Offset741.X,Offset741.Y,int(FitValid741),Fit741.Flags,Fit741.Along,Fit741.Side,
            Fit741.Cut,Fit741.Rate,Fit741.Residual));
        return;
    }
    SOCCER_TRACE_EVENT83(this,0,INDEX_NONE,TEXT("HUMAN_UC741_NO_WINDOW"),
        FString::Printf(TEXT("order=%u src=%u rev=%d intent=%d"),OrderUC741,I741.Id,I741.Revision,Shot741?1:2));
}

void AThirdPersonCppCharacter::TraceStrideUC71(const FVector* Bones71,float GroundZ71,
    int32 Left71,int32 Right71,bool bAction71)
{
    if (!CVarStrideAuditUC71.GetValueOnGameThread())
    {
        CadenceReportedUC72=-1;
        CadenceCheckStartUC72=-1.f;
        ChoiceUC743=SoccerStrideChoiceUC743::FTracker();
        if (StepAuditUC731.Prev.Id) StepAuditUC731=SoccerStepAuditUC731::FTracker();
        if (StepTrackerUC73.Prev.Id) StepTrackerUC73=SoccerStepPredictionUC73::FTracker();
        if (TrackerUC71.Ready) TrackerUC71=SoccerStrideAuditUC71::FTracker();
        return;
    }
    const auto Point71=[](const FVector& V71)
    {
        return SoccerStrideAuditUC71::FPoint{V71.X,V71.Y,V71.Z};
    };
    SoccerStrideAuditUC71::FSample S71;
    S71.Time=GetWorld()->GetTimeSeconds();
    S71.Speed=GetVelocity().Size2D();
    S71.Yaw=GetActorRotation().Yaw;
    S71.Floor=GroundZ71;
    S71.Body=Point71(GetActorLocation());
    S71.Pelvis=Point71(Bones71[0]);
    S71.Notify=(Left71==0?1u:0u)|(Right71==0?2u:0u);
    for (int32 J71=0;J71<4;++J71) S71.Bones[J71]=Point71(Bones71[J71<2?J71+3:J71+5]);
    const bool Forced71=ShouldForceDribbleTurnLocomotion() || GetSoccerShouldForceDribbleTurnLocomotion();
    float Blend71=-1.f;
    UAnimInstance* Anim72=GetMesh()->GetAnimInstance();
    float Actual72=-1.f;
    float Clock73=-1.f;
    FString BP71=ReadBlendUC71(Anim72,Blend71,Actual72,Clock73);
    if (S71.Speed<100.f) S71.Mask|=2u;
    if (!GetCharacterMovement()->IsMovingOnGround() || IsPlayingRootMotion()) S71.Mask|=4u;
    if (bAction71 || IsKicking() || bHumanTurnPhysicsActive341 || IsTackleFallReactionActive()) S71.Mask|=8u;
    if (Forced71) S71.Mask|=16u;
    if (S71.Time<=BlockedUntilUC71) S71.Mask|=32u;
    if (Blend71>=0.f && FMath::Abs(Blend71-S71.Speed)>25.f) S71.Mask|=2048u;
    const float Graph72=IsValid(Anim72)?
        ReadFloatUC71(Anim72->GetClass(),Anim72,TEXT("UC72Rate")):-1.f;
    const float Requested72=GetSoccerLocomotionRateUC72();
    const bool Stable72=CadenceReasonUC72==0 && Requested72>1.02f &&
        FMath::Abs(Requested72-CadenceTargetUC72)<.004f && S71.Mask==0;
    const int32 Match72=!Stable72?-1:
        (Actual72>0.f && FMath::Abs(Actual72-Requested72)<.01f?1:0);
    BP71+=FString::Printf(TEXT(" uc72=%d goal72=%.4f req72=%.4f bp72=%.4f actual72=%.4f ok72=%d"),
        CadenceReasonUC72,CadenceTargetUC72,Requested72,Graph72,Actual72,Match72);
    if (Match72<0)
    {
        CadenceCheckStartUC72=-1.f;
    }
    else
    {
        if (CadenceCheckStartUC72<0.f || CadenceCheckLastUC72!=Match72 ||
            S71.Time-CadenceSampleTimeUC72>.1f)
            CadenceCheckStartUC72=S71.Time;
        CadenceCheckLastUC72=Match72;
        CadenceSampleTimeUC72=S71.Time;
        if (S71.Time-CadenceCheckStartUC72>=.4f && CadenceReportedUC72!=Match72)
        {
            CadenceReportedUC72=Match72;
            UE_LOG(LogTemp,Display,TEXT("[UC72] %s requested=%.3f UC72Rate=%.3f node=%.3f"),
                Match72?TEXT("RATE_OK"):TEXT("CHECK_ANIMBP"),Requested72,Graph72,Actual72);
        }
    }
    const uint32 Id71=StrideTraceUC7.Sample;
    if (CVarCalibrationUC753.GetValueOnGameThread() && (SoccerTraceBridge83::Active() || Stride75.Mode==3))
    {
        auto& Cal753=CalibrationUC753;
        const float Dt753=S71.Time-Cal753.Previous;
        const bool Continuous753=Cal753.Previous>=0.f && Dt753>0.f && Dt753<=.080f;
        if (!Continuous753 || (S71.Mask&4u))
        {
            Cal753.LandLeg=-1;
            Cal753.LandTime=-1.f;
            Cal753.LandId=0;
            Cal753.Flat=0;
        }
        // Accept deceleration and turns. Keep action samples separate from run-up.
        uint32 Flat753=0;
        for (int32 J753=0;J753<2;++J753)
        {
            const uint32 Bit753=1u<<J753;
            const float Ankle753=S71.Bones[J753*2].Z-GroundZ71;
            const float Toe753=S71.Bones[J753*2+1].Z-GroundZ71;
            const bool Low753=(Cal753.Flat&Bit753)?(Toe753<=4.f && Ankle753<=15.f):
                (Toe753<=.5f && Ankle753<=12.f);
            if (Low753 && Toe753>=-6.f && Ankle753>=2.f) Flat753|=Bit753;
        }
        const uint32 New753=Flat753&~Cal753.Flat;
        Cal753.Previous=S71.Time;
        Cal753.Flat=Flat753;
        if (Continuous753 && !(S71.Mask&4u) && New753)
        {
            const int32 Leg753=New753==1u?0:(New753==2u?1:-1);
            const bool Run753=(S71.Mask&(8u|16u))==0;
            if (Run753)
            {
                Cal753.LandLeg=Leg753;
                Cal753.LandTime=S71.Time;
                Cal753.LandId=Id71;
                const auto& Run76=Sequence76;
                if (Run76.Running() && Run76.Order==OrderUC741)
                {
                    SOCCER_TRACE_EVENT83(this,0,INDEX_NONE,TEXT("HUMAN_UC76_LAND"),
                        FString::Printf(TEXT("order=%u src=%u sample=%u leg=%d completed=%d elapsedMs=%.3f forward=%.2f phase=%.5f"),
                        Run76.Order,Run76.Source,Id71,Leg753,Run76.Index,1000.f*(S71.Time-Run76.Start),
                        (S71.Body.X-Run76.X)*Run76.AxisX+(S71.Body.Y-Run76.Y)*Run76.AxisY,Clock73));
                }
            }
            SOCCER_TRACE_EVENT83(this,0,INDEX_NONE,TEXT("HUMAN_UC753_LAND"),
                FString::Printf(TEXT("sample=%u order=%u leg=%d run=%d flat=%u notify=%u mask=%u dtMs=%.2f speed=%.2f phase=%.6f floor=%.2f"),
                Id71,OrderUC741,Leg753,int(Run753),Flat753,S71.Notify,S71.Mask,Dt753*1000.f,S71.Speed,Clock73,GroundZ71));
        }
    }
    const auto R71=TrackerUC71.Push(S71,Id71);
    TraceStepUC73(S71,R71,Clock73,Actual72,Match72);
    SOCCER_TRACE_EVENT83(this,0,INDEX_NONE,TEXT("HUMAN_UC71_SAMPLE"),
        FString::Printf(TEXT("sample=%u mask=%u dt=%.5f dx=%.2f dy=%.2f yawD=%.2f forced=%d nt=%u low=%u flat=%u %s aL=%.1f/%.1f/%.1f/%.1f tL=%.1f/%.1f/%.1f/%.1f aR=%.1f/%.1f/%.1f/%.1f tR=%.1f/%.1f/%.1f/%.1f"),
        Id71,R71.Mask,R71.Dt,R71.Forward,R71.Lateral,R71.Turn,int32(Forced71),S71.Notify,R71.Low,R71.Flat,*BP71,
        R71.X[0],R71.Y[0],R71.Z[0],R71.Rel[0],R71.X[1],R71.Y[1],R71.Z[1],R71.Rel[1],
        R71.X[2],R71.Y[2],R71.Z[2],R71.Rel[2],R71.X[3],R71.Y[3],R71.Z[3],R71.Rel[3]));
    if (R71.Land>=0)
    {
        const bool Regular71=R71.Step>=.14f && R71.Step<=.85f && R71.Cycle>0.f &&
            FMath::Abs(R71.Cycle-2.f*R71.Step)<.25f*R71.Cycle;
        SOCCER_TRACE_EVENT83(this,0,INDEX_NONE,TEXT("HUMAN_UC71_STEP"),
            FString::Printf(TEXT("sample=%u leg=%d speed=%.2f step=%.5f cm=%.2f hz=%.3f cycle=%.5f swing=%.5f regular=%d"),
            Id71,R71.Land,S71.Speed,R71.Step,R71.Length,R71.Step>0.f?1.f/R71.Step:-1.f,
            R71.Cycle,R71.Swing,int32(Regular71)));
    }
    for (int32 Leg71=0;Leg71<2;++Leg71)
    {
        const auto& W71=R71.Closed[Leg71];
        if (!W71.Active) continue;
        const float Ratio71=W71.Factor();
        const bool Candidate71=Ratio71>0.f && W71.Dual==0 && W71.Count>=3 &&
            FMath::Abs(W71.Side)<.2f*W71.Travel+1.f && W71.End-W71.Start<.8f;
        SOCCER_TRACE_EVENT83(this,0,INDEX_NONE,TEXT("HUMAN_UC71_SUPPORT"),
            FString::Printf(TEXT("first=%u last=%u leg=%d speed=%.2f sec=%.5f count=%d seen=%d dual=%d travel=%.2f ankle=%.2f toe=%.2f lateral=%.2f path=%.2f flatN=%d flatSec=%.5f flatTravel=%.2f flatSlip=%.2f factorEst=%.4f candidate=%d"),
            W71.First,Id71-1,Leg71,S71.Speed,W71.End-W71.Start,W71.Count,W71.Seen,W71.Dual,
            W71.Travel,W71.Ankle,W71.Toe,W71.Side,W71.Path,W71.Flat,W71.FlatTime,W71.FlatTravel,
            W71.FlatToe,Ratio71,int32(Candidate71)));
    }
}

void AThirdPersonCppCharacter::TracePostUC7()
{
    auto& S7=StrideTraceUC7;
    auto& Q7=FlightProbeUC7;
    USkeletalMeshComponent* M7=GetMesh();
    if (!CVarStrideAuditUC7.GetValueOnGameThread() || (!SoccerTraceBridge83::Active() && Stride75.Mode!=2 && Stride75.Mode!=3) ||
        !IsValid(M7) || !IsValid(GetCapsuleComponent()) || !IsValid(GetCharacterMovement()))
    {
        CadenceReportedUC72=-1;
        CadenceCheckStartUC72=-1.f;
        ChoiceUC743=SoccerStrideChoiceUC743::FTracker();
        if (StepAuditUC731.Prev.Id) StepAuditUC731=SoccerStepAuditUC731::FTracker();
        if (StepTrackerUC73.Prev.Id) StepTrackerUC73=SoccerStepPredictionUC73::FTracker();
        if (TrackerUC71.Ready) TrackerUC71=SoccerStrideAuditUC71::FTracker();
        BlockedUntilUC71=-1.f;
        for (auto& O755:ObservationsUC755) O755.Source=0;
        CursorUC755=0;
        CalibrationUC753=FCalibrationUC753();
        if (S7.Last>=0.f) S7=FStrideTraceUC7();
        Q7.Attempt=0;
        return;
    }
    const float Now7=GetWorld()->GetTimeSeconds();
    const FVector Here7=GetActorLocation();
    const float Yaw7=GetActorRotation().Yaw;
    const float Floor7=Here7.Z-GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
    UAnimInstance* Anim7=M7->GetAnimInstance();
    UAnimMontage* Clip7=Anim7?Anim7->GetCurrentActiveMontage():nullptr;
    const FTransform Body7=GetActorTransform();

    // Independent of gait sampling. Keep pre-impulse ball velocity, observe the
    // actual post-kick body. This is a geometric proxy, not a physics replay.
    if (Q7.Attempt)
    {
        const uint64 N7=GFrameCounter-Q7.Frame;
        const float Age7=Now7-Q7.Start;
        if (N7<=2 && Age7>=0.f && Age7<=.25f)
        {
            const FVector Ball7=Q7.Center+Q7.Velocity*Age7;
            const float Height7=Ball7.Z-Floor7;
            const bool HighOK7=Height7>=HumanFootContactMinimumHeight && Height7<=HumanFootContactMaximumHeight;
            const bool Plain7=IsChargedKickBallPositionAligned(Ball7,Q7.Aim);
            const bool Safe7=IsChargedKickBallPositionAligned(Ball7,Q7.Aim,ChargedKickPredictionSafetyMargin);
            auto* I7=Anim7 && Q7.Clip.IsValid()?Anim7->GetActiveInstanceForMontage(Q7.Clip.Get()):nullptr;
            const bool Same7=I7 && I7->GetInstanceID()==Q7.Instance && Clip7==Q7.Clip.Get();
            FFeetUC684 P7;
            const bool Valid7=CaptureFeetUC684(P7);
            float Gap7[2]={-999.f,-999.f};
            if (Valid7)
                for (int32 J7=0;J7<2;++J7)
                    Gap7[J7]=SoccerTurnPlanner3422::SegmentDistance(Ball7,
                        Body7.TransformPosition(P7.P[2*J7]),Body7.TransformPosition(P7.P[2*J7+1]))-Q7.Radius;
            float Other7=-1.f;
            for (TActorIterator<ACharacter> It7(GetWorld());It7;++It7)
            {
                if (*It7==this || !IsValid(*It7) || !It7->GetActorEnableCollision()) continue;
                const float D7=FVector::Dist2D(It7->GetActorLocation(),Ball7);
                if (Other7<0.f || D7<Other7) Other7=D7;
            }
            SOCCER_TRACE_EVENT83(this,0,Q7.Instance,TEXT("HUMAN_UC7_IMMEDIATE"),
                FString::Printf(TEXT("attempt=%u n=%d ms=%.3f same=%d pose=%d left=%.2f right=%.2f height=%.2f heightOK=%d aligned=%d marginOK=%d otherXY=%.2f bodyXY=%.2f dyaw=%.2f projected=%s"),
                Q7.Attempt,int32(N7),Age7*1000.f,int32(Same7),int32(Valid7),Gap7[0],Gap7[1],Height7,
                int32(HighOK7),int32(Plain7),int32(Safe7),Other7,FVector::Dist2D(Here7,Q7.Body),
                FMath::FindDeltaAngleDegrees(Q7.Yaw,Yaw7),*Ball7.ToString()));
        }
        if (N7>=2 || Age7<0.f || Age7>.25f) Q7.Attempt=0;
    }

    // Re-read the cached pose against the original world-space ball. Do not
    // sample the launched ball or force a pose refresh during the simulation.
    auto& Check753=CalibrationUC753;
    if (Check753.ImpactStage)
    {
        const uint64 Frames753=GFrameCounter-Check753.Frame;
        FFeetUC684 Late753;
        if (Frames753<=1 && Check753.Radius>0.f && CaptureFeetUC684(Late753))
        {
            const FVector Local753=GetActorTransform().InverseTransformPosition(Check753.Center);
            for (int32 J753=0;J753<2;++J753)
            {
                const auto P753=MeasureFootUC753(Late753.P[2*J753],Late753.P[2*J753+1],Local753,Check753.Radius);
                SOCCER_TRACE_EVENT83(this,0,INDEX_NONE,TEXT("HUMAN_UC753_POST"),
                    FString::Printf(TEXT("order=%u stage=%d rev=%d leg=%d kick=%d frames=%d ms=%.3f gap=%.3f rel=%.3f/%.3f/%.3f yaw=%.3f"),
                    Check753.ImpactOrder,Check753.ImpactStage,Check753.ImpactRev,J753,Check753.ImpactLeg,
                    int(Frames753),1000.f*(Now7-Check753.ImpactTime),P753.Gap,P753.X,P753.Y,P753.Z,Yaw7));
            }
        }
        Check753.ImpactStage=0;
    }
    if (Now7==S7.Last) return;
    const bool Rig7=S7.RigTime<0.f || Now7<S7.RigTime || Now7-S7.RigTime>=10.f;
    if (Rig7)
    {
        S7.RigTime=Now7;
        S7.Next=Now7;
        static const FName Names7[9]={TEXT("Hips"),TEXT("LeftUpLeg"),TEXT("LeftLeg"),TEXT("LeftFoot"),TEXT("LeftToeBase"),
            TEXT("RightUpLeg"),TEXT("RightLeg"),TEXT("RightFoot"),TEXT("RightToeBase")};
        static const FName Alt7[9]={TEXT("pelvis"),TEXT("thigh_l"),TEXT("calf_l"),TEXT("foot_l"),TEXT("ball_l"),
            TEXT("thigh_r"),TEXT("calf_r"),TEXT("foot_r"),TEXT("ball_r")};
        int32 Missing7=0,Direct7=0;
        FString Map7;
        for (int32 B7=0;B7<9;++B7)
        {
            const FName Name7=M7->GetBoneIndex(Names7[B7])!=INDEX_NONE?Names7[B7]:Alt7[B7];
            S7.Bones[B7]=Name7;
            const bool Found7=M7->GetBoneIndex(Name7)!=INDEX_NONE;
            if (!Found7) Missing7|=1<<B7;
            const FName Parent7=Found7?M7->GetParentBone(Name7):NAME_None;
            if (B7 && Found7 && Parent7==S7.Bones[B7==5?0:B7-1]) Direct7|=1<<B7;
            Map7+=FString::Printf(TEXT(" b%d=%s/%s"),B7,Found7?*Name7.ToString():TEXT("MISSING"),*Parent7.ToString());
        }
        S7.RigOK=Missing7==0;
        SOCCER_TRACE_EVENT83(this,0,INDEX_NONE,TEXT("HUMAN_UC7_RIG"),
            FString::Printf(TEXT("anim=%s missing=%d direct=%d scale=%s%s"),*GetNameSafe(Anim7),
            Missing7,Direct7,*M7->GetComponentScale().ToString(),*Map7));
    }
    if (Now7<S7.Next) return;
    const float Interval7=Stride75.Mode==3?1.f/60.f:1.f/FMath::Clamp(CVarStrideHzUC7.GetValueOnGameThread(),10.f,60.f);
    S7.Next=(S7.Next+Interval7>Now7?S7.Next:Now7)+Interval7;
    const float Dt7=S7.Last>=0.f?Now7-S7.Last:0.f;
    if (!S7.RigOK) { S7.Last=Now7; return; }
    const FVector V7=GetVelocity();
    if (!Rig7 && V7.Size2D()<1.f && !Clip7 && !bIsChargingKickRelease && !WindowUC6872.Attempt) return;
    FVector Point7[9];
    FString Pose7;
    for (int32 B7=0;B7<9;++B7)
    {
        Point7[B7]=M7->GetBoneLocation(S7.Bones[B7]);
        if (Point7[B7].ContainsNaN()) return;
        const FVector Local7=Body7.InverseTransformPositionNoScale(Point7[B7]);
        Pose7+=FString::Printf(TEXT(" p%d=%.2f/%.2f/%.2f"),B7,Local7.X,Local7.Y,Point7[B7].Z-Floor7);
    }
    if (Rig7)
    {
        for (int32 H7=1;H7<=5;H7+=4)
        {
            const float Upper7=FVector::Dist(Point7[H7],Point7[H7+1]);
            const float Lower7=FVector::Dist(Point7[H7+1],Point7[H7+2]);
            const float Shoe7=FVector::Dist(Point7[H7+2],Point7[H7+3]);
            SOCCER_TRACE_EVENT83(this,0,INDEX_NONE,TEXT("HUMAN_UC7_LEG"),
                FString::Printf(TEXT("leg=%d upper=%.2f lower=%.2f footToe=%.2f reach=%.2f"),
                H7==1?0:1,Upper7,Lower7,Shoe7,Upper7+Lower7));
        }
    }
    int32 L7=-1,R7=-1;
    if (IsValid(LocomotionContact34223)) LocomotionContact34223->ReadWindowEvidence34223(L7,R7);
    float Charge7=0.f;
    const bool Charging7=GetKickChargePercent(Charge7);
    const int32 Ground7=GetCharacterMovement()->IsMovingOnGround()?1:0;
    const int32 Root7=IsPlayingRootMotion()?1:0;
    S7.Last=Now7;
    ++S7.Sample;
    if (Stride75.Mode!=0 || Rig7)
    {
        SOCCER_TRACE_EVENT83(this,0,INDEX_NONE,TEXT("HUMAN_UC75_DRIVE"),
            FString::Printf(TEXT("sample=%u mode=%d node=%d why=%d speed=%.2f goal=%.4f cut=%.4f base=%.5f extra=%.5f rate=%.5f order=%u active=%d"),
            S7.Sample,Stride75.Mode,int(Stride75.Connected),CadenceReasonUC72,V7.Size2D(),Stride75.Goal,
            Stride75.Amount,Stride75.Base,Stride75.Extra,HumanCadenceUC72,OrderUC741,int(Stride75.Until>=0.f || Sequence76.Running() || (Stride75.Mode==3 && Stride75.Amount>0.f))));
    }
    if (Stride75.Mode==1 && SoccerTraceBridge83::Active())
    {
        static const FName UpperNames752[6]={TEXT("LeftArm"),TEXT("LeftForeArm"),TEXT("LeftHand"),
            TEXT("RightArm"),TEXT("RightForeArm"),TEXT("RightHand")};
        FString Arms752;
        int32 Valid752=0;
        for (int32 J752=0;J752<6;++J752)
        {
            const FName Bone752=UpperNames752[J752];
            if (M7->GetBoneIndex(Bone752)==INDEX_NONE) continue;
            const FVector W752=M7->GetBoneLocation(Bone752);
            if (W752.ContainsNaN()) continue;
            const FVector P752=Body7.InverseTransformPositionNoScale(W752);
            Valid752|=1<<J752;
            Arms752+=FString::Printf(TEXT(" a%d=%.2f/%.2f/%.2f"),J752,P752.X,P752.Y,W752.Z-Floor7);
        }
        SOCCER_TRACE_EVENT83(this,0,INDEX_NONE,TEXT("HUMAN_UC752_BODY"),
            FString::Printf(TEXT("sample=%u valid=%d cut=%.5f goal=%.5f%s"),
                S7.Sample,Valid752,Stride75.Amount,Stride75.Goal,*Arms752));
    }
    TraceStrideUC71(Point7,Floor7,L7,R7,Clip7!=nullptr || Charging7 || WindowUC6872.Attempt!=0);
    SOCCER_TRACE_EVENT83(this,0,INDEX_NONE,TEXT("HUMAN_UC7_GAIT"),
        FString::Printf(TEXT("sample=%u dt=%.5f pos=%.2f/%.2f/%.2f yaw=%.2f v=%.2f/%.2f speed=%.2f max=%.2f ground=%d root=%d clip=%s ageL=%d ageR=%d charging=%d charge=%.3f attempt=%u%s"),
        S7.Sample,Dt7,Here7.X,Here7.Y,Floor7,Yaw7,V7.X,V7.Y,V7.Size2D(),GetCharacterMovement()->MaxWalkSpeed,
        Ground7,Root7,*GetNameSafe(Clip7),L7,R7,int32(Charging7),Charge7,WindowUC6872.Attempt,*Pose7));
}

void AThirdPersonCppCharacter::BeginContact7612(UAnimMontage* Clip7612,const TCHAR* Reason7612,float Lead7612)
{
    Contact7612=FContactUC7612();
    if (!SoccerTraceBridge83::Active() || !IsValid(ControlledBall) || !GetWorld() ||
        !IsValid(Clip7612) || !GetMesh()) return;
    UAnimInstance* Anim7612=GetMesh()->GetAnimInstance();
    auto* Inst7612=Anim7612?Anim7612->GetActiveInstanceForMontage(Clip7612):nullptr;
    if (!Inst7612) return;
    auto& C7612=Contact7612;
    C7612.Clip=Clip7612;
    C7612.Ball=ControlledBall;
    C7612.Id=++Serial7612;
    C7612.Order=OrderUC741;
    C7612.Charge=Charge7612;
    C7612.Instance=Inst7612->GetInstanceID();
    C7612.Leg=LegUC741(Clip7612);
    C7612.Start=GetWorld()->GetTimeSeconds()-Lead7612;
    C7612.Radius=ControlledBall->GetBallRadiusCm();
    C7612.Speed=ControlledBall->GetBallPhysicsVelocity().Size2D();
    C7612.Flat=CalibrationUC753.Flat;
    SOCCER_TRACE_EVENT83(this,0,C7612.Instance,TEXT("HUMAN_UC7612_BEGIN"),
        FString::Printf(TEXT("id=%u chargeId=%u order=%u reason=%s clip=%s leg=%d charging=%d ballSpeed=%.3f stationary=%d leadMs=%.2f lastLand=%d flat=%u"),
        C7612.Id,C7612.Charge,C7612.Order,Reason7612,*GetNameSafe(Clip7612),C7612.Leg,
        int(bIsChargingKickRelease),C7612.Speed,int(C7612.Speed<=1.f),Lead7612*1000.f,CalibrationUC753.LandLeg,C7612.Flat));
}

void AThirdPersonCppCharacter::ObserveContact7612()
{
    auto& C7612=Contact7612;
    if (!C7612.Id) return;
    const float Now7612=GetWorld()->GetTimeSeconds();
    const float Age7612=Now7612-C7612.Start;
    const float After7612=C7612.Hit>=0.f?Now7612-C7612.Hit:-1.f;
    UAnimInstance* Anim7612=GetMesh()?GetMesh()->GetAnimInstance():nullptr;
    UAnimMontage* Clip7612=C7612.Clip.Get();
    auto* Inst7612=Anim7612 && Clip7612?Anim7612->GetActiveInstanceForMontage(Clip7612):nullptr;
    ASoccerBall* Ball7612=C7612.Ball.Get();
    if (!SoccerTraceBridge83::Active() || !Inst7612 || Inst7612->GetInstanceID()!=C7612.Instance ||
        !SoccerChargeUC7612::InWindow(Age7612,After7612) || !Ball7612 || !GetCapsuleComponent() ||
        (C7612.Hit<0.f && ControlledBall!=Ball7612))
    {
        C7612.Id=0;
        return;
    }
    FFeetUC684 Pose7612;
    if (!CaptureFeetUC684(Pose7612)) return;
    const FTransform Body7612=GetActorTransform();
    const FVector Live7612=Ball7612->GetActorLocation();
    // After launch, also measure against a hypothetical continuation of the incoming ball.
    const FVector Ref7612=C7612.Hit<0.f?Live7612:C7612.Point+C7612.Incoming*After7612;
    const float Floor7612=GetActorLocation().Z-GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
    uint32 Flat7612=0;
    for (int32 J7612=0;J7612<2;++J7612)
    {
        const FVector A7612=Body7612.TransformPosition(Pose7612.P[2*J7612]);
        const FVector B7612=Body7612.TransformPosition(Pose7612.P[2*J7612+1]);
        const float Real7612=SoccerTurnPlanner3422::SegmentDistance(Live7612,A7612,B7612)-C7612.Radius;
        const float Estimated7612=SoccerTurnPlanner3422::SegmentDistance(Ref7612,A7612,B7612)-C7612.Radius;
        const uint32 Bit7612=1u<<J7612;
        const bool Was7612=(C7612.Flat&Bit7612)!=0;
        const bool Low7612=SoccerChargeUC7612::Low(A7612.Z-Floor7612,B7612.Z-Floor7612,Was7612);
        if (Low7612) Flat7612|=Bit7612;
        SOCCER_TRACE_EVENT83(this,0,C7612.Instance,TEXT("HUMAN_UC7612_POSE"),
            FString::Printf(TEXT("id=%u order=%u leg=%d kick=%d ageMs=%.3f afterMs=%.3f cursor=%.5f weight=%.4f liveGap=%.3f refGap=%.3f ankleZ=%.3f toeZ=%.3f low=%d land=%d"),
            C7612.Id,C7612.Order,J7612,C7612.Leg,Age7612*1000.f,C7612.Hit>=0.f?After7612*1000.f:-1.f,
            Anim7612->Montage_GetPosition(Clip7612),Inst7612->GetWeight(),Real7612,Estimated7612,
            A7612.Z-Floor7612,B7612.Z-Floor7612,int(Low7612),int(Low7612 && !Was7612)));
    }
    C7612.Flat=Flat7612;
}

void AThirdPersonCppCharacter::PostShotUC684(UWorld* World684,ELevelTick,float)
{
    if (!World684 || World684!=GetWorld()) return;
    ComparePose93();
    TraceStrideClock92(true);
    TracePostUC7();
    ObserveContact7612();
    ObserveShotUC7615();
    if (WindowUC6872.Attempt)
    {
        MarkShotUC6872(TEXT("POST"),WindowUC6872.Closed?TEXT("CLOSED"):TEXT("ACTIVE"));
        if (WindowUC6872.Closed || !WindowUC6872.Ball.IsValid() ||
            World684->GetTimeSeconds()-WindowUC6872.Start>.25f)
        {
            WatchShotUC6872(false);
            WindowUC6872=FWindowUC6872();
        }
    }
    if (!LiveAuditUC684() || !CVarApproachUC6879.GetValueOnGameThread() ||
        !IsValid(ControlledBall) || ApproachBallUC6879.Get()!=ControlledBall)
    {
        ApproachUC6879.Reset();
        ApproachBallUC6879.Reset();
    }
    if (!LiveAuditUC684())
    {
        if (BlendUC684.Attempt) BlendUC684=FBlendUC684();
        PrevFeetUC684.Time=LastFeetUC684.Time=-1.f;
        return;
    }
    if (BlendUC684.Attempt) ObserveBlendUC684(false);
    FFeetUC684 Fresh684;
    if (CaptureFeetUC684(Fresh684) && Fresh684.Time>LastFeetUC684.Time)
    {
        PrevFeetUC684=LastFeetUC684;
        LastFeetUC684=Fresh684;
        if (CVarApproachUC6879.GetValueOnGameThread() && IsValid(ControlledBall))
            RecordApproachUC6879(Fresh684);
    }
}

namespace { bool TraceWindowUC6872(); }
void AThirdPersonCppCharacter::BeginBlendUC684(UAnimMontage* Clip684)
{
    BlendUC684=FBlendUC684();
    if (!LiveAuditUC684() || !Clip684 || !GetMesh() || !IsValid(ControlledBall)) return;
    UAnimInstance* Anim684=GetMesh()->GetAnimInstance();
    FAnimMontageInstance* Inst684=Anim684?Anim684->GetActiveInstanceForMontage(Clip684):nullptr;
    auto& B684=BlendUC684;
    B684.Base=StartPoseUC684;
    if (!Inst684 || B684.Base.Time!=ShotAuditUC683.Arm)
    {
        SOCCER_TRACE_EVENT83(this,0,INDEX_NONE,TEXT("HUMAN_UC684_SKIP"),
            FString::Printf(TEXT("attempt=%u reason=%s"),ShotAuditUC683.Attempt,Inst684?TEXT("BONES"):TEXT("INSTANCE")));
        return;
    }
    B684.Attempt=ShotAuditUC683.Attempt;
    B684.Start=ShotAuditUC683.Arm;
    B684.Instance=Inst684->GetInstanceID();
    B684.Clip=Clip684;
    B684.Ball=ControlledBall;
    B684.Aim=ActiveKickTarget;
    B684.Radius=ControlledBall->GetBallRadiusCm();
    B684.Duration=Inst684->GetBlendTime();
    const int32 Replays687=LeadAuditUC687()?(CVarLeadAuditUC6871.GetValueOnGameThread()?2:1):0;
    for (int32 Index687=0;Index687<Replays687;++Index687)
    {
        auto& R687=Index687?B684.Replay6871:B684.Replay687;
        R687.Lead=Index687?ShotAuditUC683.First6871:ShotAuditUC683.First687;
        if (!R687.Lead.Scan) continue;
        R687.Age=B684.Start-R687.Lead.Start;
        R687.ArmTransform=GetActorTransform();
        R687.ArmBall=ControlledBall->GetActorLocation();
        R687.bDone=R687.Age<.015f || R687.Age>.130f || R687.Lead.Clip.Get()!=Clip684 ||
            R687.Lead.Serial!=ControlledBall->GetTargetKickLaunchSerial() ||
            R687.Lead.Charged!=ControlledBall->GetChargedLaunchCountUC6861() ||
            !ProfileUC685(Clip684,B684.Duration,Inst684->GetPlayRate()*Clip684->RateScale);
    }
    B684.Drift=FootDriftUC684();
    if (ShotAuditUC683.Forecasts.Num()) B684.Path=ShotAuditUC683.Forecasts.Last().Path;
    const FVector* P684=B684.Base.P;
    const FVector* V684=B684.Drift.P;
    const float Lead684=P684[0].X-P684[2].X;
    const TCHAR* Stride684=FMath::Abs(Lead684)<5.f?TEXT("LEVEL"):(Lead684>0.f?TEXT("LEFT_FORWARD"):TEXT("RIGHT_FORWARD"));
    if (CVarShotChainUC68711.GetValueOnGameThread())
    {
        const float Rate68711=Inst684->GetPlayRate()*Clip684->RateScale;
        const TCHAR* Failure68711=SoccerTurnGeometry3421::BuildShotUC68711(this,GetMesh(),Clip684,
            Rate68711,B684.Duration,B684.Chain68711);
        if (!Failure68711)
        {
            for (int32 K68711=0;K68711<4;++K68711)
                if (FVector::Dist(B684.Chain68711[K68711],P684[K68711])>.5f)
                    Failure68711=TEXT("START_MISMATCH");
        }
        if (Failure68711) B684.Chain68711.Reset();
        SOCCER_TRACE_EVENT83(this,0,B684.Instance,TEXT("HUMAN_UC68711_BEGIN"),
            FString::Printf(TEXT("attempt=%u clip=%s status=%s samples=%d blendS=%.4f rate=%.4f stride=%s leadCm=%.2f relativeV=%.2f history=%d"),
            B684.Attempt,*GetNameSafe(Clip684),Failure68711?Failure68711:TEXT("OK"),
            B684.Chain68711.Num()/4,B684.Duration,Rate68711,Stride684,Lead684,V684[0].X-V684[2].X,
            int32(B684.Drift.Time>0.f)));
    }
    SOCCER_TRACE_EVENT83(this,0,B684.Instance,TEXT("HUMAN_UC684_BEGIN"),
        FString::Printf(TEXT("attempt=%u clip=%s authoredS=%.6f runtimeS=%.6f curveId=%d custom=%s rate=%.4f initialWeight=%.4f stride=%s leadCm=%.3f historyDt=%.6f radius=%.3f"),
        B684.Attempt,*GetNameSafe(Clip684),Clip684->BlendIn.GetBlendTime(),B684.Duration,
        static_cast<int32>(Clip684->BlendIn.GetBlendOption()),*GetNameSafe(Clip684->BlendIn.GetCustomCurve()),
        Inst684->GetPlayRate()*Clip684->RateScale,Inst684->GetWeight(),Stride684,Lead684,B684.Drift.Time,B684.Radius));
    SOCCER_TRACE_EVENT83(this,0,B684.Instance,TEXT("HUMAN_UC684_BASE"),
        FString::Printf(TEXT("attempt=%u footL=%s toeL=%s footR=%s toeR=%s velL=%s velR=%s"),
        B684.Attempt,*P684[0].ToString(),*P684[1].ToString(),*P684[2].ToString(),*P684[3].ToString(),
        *V684[0].ToString(),*V684[2].ToString()));
}

void AThirdPersonCppCharacter::ObserveBlendUC684(bool bContact684)
{
    auto& B684=BlendUC684;
    if (!B684.Attempt || !GetWorld() || !LiveAuditUC684()) return;
    const float Age684=GetWorld()->GetTimeSeconds()-B684.Start;
    if (!bContact684 && B684.Last==Age684) return;
    UAnimMontage* Clip684=B684.Clip.Get();
    UAnimInstance* Anim684=GetMesh()?GetMesh()->GetAnimInstance():nullptr;
    FAnimMontageInstance* Inst684=Clip684 && Anim684?Anim684->GetActiveInstanceForMontage(Clip684):nullptr;
    FFeetUC684 Seen684;
    if (Age684<0.f || Age684>FMath::Clamp(B684.Duration+.060f,.18f,.50f) ||
        !Inst684 || Inst684->GetInstanceID()!=B684.Instance || !B684.Ball.IsValid() || !CaptureFeetUC684(Seen684))
    {
        SOCCER_TRACE_EVENT83(this,0,B684.Instance,TEXT("HUMAN_UC684_END"),
            FString::Printf(TEXT("attempt=%u lastS=%.6f ageS=%.6f pendingMask=%d"),B684.Attempt,B684.Last,Age684,B684.Mask));
        B684=FBlendUC684();
        return;
    }
    if (!bContact684)
    {
        B684.Last=Age684;
        TrialUC684(Age684,Seen684);
    }
    if (B684.Replay687.Lead.Scan && !B684.Replay687.bDone && LeadAuditUC687())
        ReplayLeadUC687(Age684,Seen684,bContact684,false);
    if (B684.Replay6871.Lead.Scan && !B684.Replay6871.bDone && LeadAuditUC687() &&
        CVarLeadAuditUC6871.GetValueOnGameThread())
        ReplayLeadUC687(Age684,Seen684,bContact684,true);
    const float Cursor684=Anim684->Montage_GetPosition(Clip684);
    const float ActualW684=Inst684->GetWeight();
    const float PredW684=WeightUC684(Clip684,Age684,B684.Duration);
    const FTransform X684=GetActorTransform();
    FVector Center684=FVector::ZeroVector;
    const bool bCenter684=bContact684 || SamplePathUC683(B684.Path,Age684,Center684);
    if (bContact684) Center684=B684.Ball->GetActorLocation();
    FVector Raw684[4];
    const bool bRaw684=SoccerTurnGeometry3421::SampleContactLocal(this,GetMesh(),Clip684,Cursor684,Raw684);
    const bool bAudit685=CVarPoseAuditUC685.GetValueOnGameThread()!=0;
    const auto Forecast685=bAudit685?SoccerShotPoseUC685::Predict(
        ProfileUC685(Clip684,B684.Duration,Inst684->GetPlayRate()*Clip684->RateScale),Age684):
        SoccerShotPoseUC685::FEstimate();
    // Keep the experimental clock independent of the live shot timers.
    const float Rate76=Inst684->GetPlayRate()*Clip684->RateScale;
    const bool bFront76=Clip684==StandLeftLegPassMontage || Clip684==StandRightLegPassMontage;
    const bool bLeft77=Clip684==StandLeftLegPassMontage || Clip684==StandLeftLegSidePassMontage ||
        Clip684==RunningLeftLegPassMontage || Clip684==RunningLeftLegSidePassMontage;
    const bool bRight77=Clip684==StandRightLegPassMontage || Clip684==StandRightLegSidePassMontage ||
        Clip684==RunningRightLegPassMontage || Clip684==RunningRightLegSidePassMontage;
    const bool bCompare77=bLeft77!=bRight77 && FMath::IsFinite(Cursor684) && Cursor684>=0.f &&
        (bFront76?CVarFrontAuditUC6876.GetValueOnGameThread():CVarClockAuditUC6877.GetValueOnGameThread());
    const auto* Front76=!bCompare77?nullptr:(bFront76?
        FrontProfileUC6877(Clip684,B684.Duration,Rate76):ProfileUC685(Clip684,B684.Duration,Rate76));
    const float Prior76=B684.ExpectedCursor76;
    if (!bContact684)
    {
        const float Step76=GetWorld()->GetDeltaSeconds();
        B684.ExpectedCursor76=Front76 && Step76>0.f?Cursor684+Rate76*Step76:-1.f;
    }
    for (int32 Side684=0;Side684<2;++Side684)
    {
        const int32 J684=Side684*2;
        const auto Gap684=[&](const FVector* Feet684)
        {
            return bCenter684?SoccerTurnPlanner3422::SegmentDistance(Center684,X684.TransformPosition(Feet684[0]),
                X684.TransformPosition(Feet684[1]))-B684.Radius:-999.f;
        };
        const auto Error684=[&](const FVector* Feet684)
        {
            return .5f*(FVector::Dist(Feet684[0],Seen684.P[J684])+FVector::Dist(Feet684[1],Seen684.P[J684+1]));
        };
        if (Front76 && Side684==(bLeft77?0:1))
        {
            const auto ByCursor76=SoccerShotPoseUC685::Predict(Front76,Cursor684);
            const auto ByAge76=SoccerShotPoseUC685::Predict(Front76,Age684);
            // PRE_LAUNCH can occur in the same frame. Only POST consumes a forecast.
            const auto ByStep76=SoccerShotPoseUC685::Predict(Front76,bContact684?-1.f:Prior76);
            SOCCER_TRACE_EVENT83(this,0,B684.Instance,(bFront76?TEXT("HUMAN_UC6876_FRONT"):TEXT("HUMAN_UC6877_CLOCK")),
                FString::Printf(TEXT("attempt=%u phase=%s clip=%s side=%s ageS=%.6f cursorS=%.6f offsetMs=%.3f quality=%s n=%d cursorErr=%.3f ageErr=%.3f expectedS=%.6f stepErr=%.3f centerOK=%d seenGap=%.3f cursorGap=%.3f"),
                B684.Attempt,bContact684?TEXT("PRE_LAUNCH"):TEXT("POST"),*GetNameSafe(Clip684),
                Side684?TEXT("R"):TEXT("L"),Age684,Cursor684,(Cursor684-Age684)*1000.f,
                ByCursor76.Status,ByCursor76.Count,ByCursor76.bValid?Error684(ByCursor76.Feet+J684):-1.f,
                ByAge76.bValid?Error684(ByAge76.Feet+J684):-1.f,bContact684?-1.f:Prior76,
                ByStep76.bValid?Error684(ByStep76.Feet+J684):-1.f,int32(bCenter684),
                Gap684(Seen684.P+J684),ByCursor76.bValid?Gap684(ByCursor76.Feet+J684):-999.f));
        }
        FVector Mix684[2],Measured684[2];
        if (bRaw684)
        {
            for (int32 I684=0;I684<2;++I684)
            {
                const int32 K684=J684+I684;
                Mix684[I684]=MixPointUC684(B684.Base.P[K684],B684.Drift.P[K684],Raw684[K684],Age684,PredW684);
                Measured684[I684]=MixPointUC684(B684.Base.P[K684],B684.Drift.P[K684],Raw684[K684],Age684,ActualW684);
            }
        }
        if (B684.Chain68711.Num() && CVarShotChainUC68711.GetValueOnGameThread())
        {
            FVector Pair68711[2];
            if (SoccerTurnGeometry3421::ReadShotUC68711(B684.Chain68711,Age684,J684,Pair68711))
            {
                const FVector* Old68711=Forecast685.bValid?Forecast685.Feet+J684:
                    (Age684==0.f?B684.Base.P+J684:(bRaw684?Raw684+J684:nullptr));
                const TCHAR* Kind68711=Forecast685.bValid?TEXT("CAL"):
                    (Age684==0.f?TEXT("BASE"):(bRaw684?TEXT("RAW"):TEXT("NONE")));
                // Retrospective only. Isolate clock skew using the observed playback cursor.
                if (TraceWindowUC6872() && (bContact684 || Age684<=.12001f))
                {
                    const float Rate72=Inst684->GetPlayRate()*Clip684->RateScale;
                    const float Clock72=Rate72>KINDA_SMALL_NUMBER?Cursor684/Rate72:-1.f;
                    FVector Pair72[2];
                    const bool bPair72=SoccerTurnGeometry3421::ReadShotUC68711(
                        B684.Chain68711,Clock72,J684,Pair72);
                    const auto Cal72=SoccerShotPoseUC685::Predict(
                        ProfileUC685(Clip684,B684.Duration,Rate72),Clock72);
                    SOCCER_TRACE_EVENT83(this,0,B684.Instance,TEXT("HUMAN_UC6872_CLOCK"),
                        FString::Printf(TEXT("attempt=%u phase=%s side=%s ageS=%.6f clockS=%.6f chainAge=%.3f chainClock=%.3f calAge=%.3f calClock=%.3f seenGap=%.3f chainClockGap=%.3f calClockGap=%.3f"),
                        B684.Attempt,bContact684?TEXT("PRE_LAUNCH"):TEXT("POST"),Side684?TEXT("R"):TEXT("L"),
                        Age684,Clock72,Error684(Pair68711),bPair72?Error684(Pair72):-1.f,
                        Forecast685.bValid?Error684(Forecast685.Feet+J684):-1.f,
                        Cal72.bValid?Error684(Cal72.Feet+J684):-1.f,Gap684(Seen684.P+J684),
                        bPair72?Gap684(Pair72):-999.f,Cal72.bValid?Gap684(Cal72.Feet+J684):-999.f));
                }
                SOCCER_TRACE_EVENT83(this,0,B684.Instance,TEXT("HUMAN_UC68711_FOOT"),
                    FString::Printf(TEXT("attempt=%u phase=%s side=%s ageS=%.6f cursorS=%.6f weight=%.4f old=%s oldErr=%.3f mixErr=%.3f chainErr=%.3f centerOK=%d seenGap=%.3f oldGap=%.3f chainGap=%.3f foot=%s toe=%s"),
                    B684.Attempt,bContact684?TEXT("PRE_LAUNCH"):TEXT("POST"),Side684?TEXT("R"):TEXT("L"),
                    Age684,Cursor684,ActualW684,Kind68711,Old68711?Error684(Old68711):-1.f,
                    bRaw684?Error684(Mix684):-1.f,Error684(Pair68711),int32(bCenter684),
                    Gap684(Seen684.P+J684),Old68711?Gap684(Old68711):-999.f,Gap684(Pair68711),
                    *Pair68711[0].ToString(),*Pair68711[1].ToString()));
            }
        }
        if (bAudit685)
        {
            // No post-tick sample represents the cached pose at time zero.
            const FVector* Feet685=Forecast685.bValid?Forecast685.Feet+J684:
                (Age684==0.f?B684.Base.P+J684:(bRaw684?Raw684+J684:nullptr));
            const TCHAR* Source685=Forecast685.bValid?TEXT("CAL"):
                (Age684==0.f?TEXT("BASE"):(bRaw684?TEXT("RAW"):TEXT("NONE")));
            SOCCER_TRACE_EVENT83(this,0,B684.Instance,TEXT("HUMAN_UC685_FOOT"),
                FString::Printf(TEXT("attempt=%u phase=%s side=%s ageS=%.6f clip=%s source=%s quality=%s n=%d spread=%.3f centerOK=%d seenGap=%.3f predGap=%.3f predErr=%.3f foot=%s toe=%s"),
                B684.Attempt,bContact684?TEXT("PRE_LAUNCH"):TEXT("POST"),Side684?TEXT("R"):TEXT("L"),Age684,
                *GetNameSafe(Clip684),Source685,Forecast685.Status,Forecast685.Count,Forecast685.Spread,
                int32(bCenter684),Gap684(Seen684.P+J684),Feet685?Gap684(Feet685):-999.f,Feet685?Error684(Feet685):-1.f,
                Feet685?*Feet685[0].ToString():TEXT("NA"),Feet685?*Feet685[1].ToString():TEXT("NA")));
        }
        SOCCER_TRACE_EVENT83(this,0,B684.Instance,TEXT("HUMAN_UC684_FOOT"),
            FString::Printf(TEXT("attempt=%u phase=%s side=%s ageS=%.6f cursorS=%.6f predW=%.5f actualW=%.5f centerOK=%d rawOK=%d seenGap=%.3f rawGap=%.3f mixGap=%.3f rawErr=%.3f mixErr=%.3f measuredWErr=%.3f seen=%s toe=%s mix=%s mixToe=%s"),
            B684.Attempt,bContact684?TEXT("PRE_LAUNCH"):TEXT("POST"),Side684?TEXT("R"):TEXT("L"),Age684,
            Cursor684,PredW684,ActualW684,bCenter684?1:0,bRaw684?1:0,Gap684(Seen684.P+J684),
            bRaw684?Gap684(Raw684+J684):-999.f,bRaw684?Gap684(Mix684):-999.f,bRaw684?Error684(Raw684+J684):-1.f,
            bRaw684?Error684(Mix684):-1.f,bRaw684?Error684(Measured684):-1.f,*Seen684.P[J684].ToString(),
            *Seen684.P[J684+1].ToString(),bRaw684?*Mix684[0].ToString():TEXT("NA"),bRaw684?*Mix684[1].ToString():TEXT("NA")));
    }
}

void AThirdPersonCppCharacter::MarginsUC684(float Gap684,float Speed684,float Age684,float Step684,bool bWait684)
{
    const auto& B684=BlendUC684;
    if (!LiveAuditUC684() || !B684.Attempt || B684.Attempt!=ShotAuditUC683.Attempt ||
        !IsValid(ControlledBall) || ControlledBall!=B684.Ball.Get() || !GetCapsuleComponent()) return;
    const FVector Here684=ControlledBall->GetActorLocation();
    const FVector Next684=Here684+ControlledBall->GetBallPhysicsVelocity()*Step684;
    const float Ground684=GetActorLocation().Z-GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
    const float Z684=Next684.Z-Ground684;
    const bool bGate684=ShouldWaitUC682(Gap684,Speed684,Age684,Step684) &&
        Z684>=HumanFootContactMinimumHeight && Z684<=HumanFootContactMaximumHeight &&
        IsBallWithinHumanFootPhysicalContact(ControlledBall) && IsChargedKickBallPositionAligned(Here684,ActiveKickTarget);
    const auto WouldWait684=[&](float Margin684)
    {
        return bGate684 && (Speed684<1.f || IsChargedKickBallPositionAligned(Next684,ActiveKickTarget,Margin684));
    };
    if (!bWait684 && bGate684 && !WouldWait684(ChargedKickPredictionSafetyMargin))
    {
        BlendUC684.Decision=Age684;
        BlendUC684.DecisionGap=Gap684;
        for (int32 I684=0;I684<4;++I684)
            if (WouldWait684(6.f-2.f*I684)) BlendUC684.Mask|=1<<I684;
    }
    FVector Forecast684;
    const bool bPath684=SamplePathUC683(B684.Path,Age684+Step684,Forecast684);
    const bool bInside684=bPath684 && Forecast684.Z-Ground684>=HumanFootContactMinimumHeight &&
        Forecast684.Z-Ground684<=HumanFootContactMaximumHeight &&
        IsFreeShotContactAtPose6AO5(Forecast684,GetActorLocation(),B684.Aim,0.f);
    SOCCER_TRACE_EVENT83(this,0,B684.Instance,TEXT("HUMAN_UC684_MARGIN"),
        FString::Printf(TEXT("attempt=%u ageS=%.6f stepS=%.6f gap=%.3f speed=%.3f live=%d configured=%.3f replay=%d wait6=%d wait4=%d wait2=%d wait0=%d pathOK=%d pathInside=%d next=%s forecast=%s"),
        B684.Attempt,Age684,Step684,Gap684,Speed684,bWait684?1:0,ChargedKickPredictionSafetyMargin,
        WouldWait684(ChargedKickPredictionSafetyMargin)?1:0,WouldWait684(6.f)?1:0,WouldWait684(4.f)?1:0,
        WouldWait684(2.f)?1:0,WouldWait684(0.f)?1:0,bPath684?1:0,bInside684?1:0,*Next684.ToString(),
        bPath684?*Forecast684.ToString():TEXT("NA")));
}

void AThirdPersonCppCharacter::TrialUC684(float Age684,const FFeetUC684& Seen684)
{
    auto& B684=BlendUC684;
    if (!B684.Mask || Age684<=B684.Decision || !GetCapsuleComponent()) return;
    const float Step684=GetWorld()->GetDeltaSeconds();
    const float Ground684=GetActorLocation().Z-GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
    FVector At684=FVector::ZeroVector, Next684=FVector::ZeroVector;
    const auto InHeight684=[&](const FVector& P684)
    {
        const float Z684=P684.Z-Ground684;
        return Z684>=HumanFootContactMinimumHeight && Z684<=HumanFootContactMaximumHeight;
    };
    const bool bPath684=SamplePathUC683(B684.Path,Age684,At684);
    const bool bNext684=SamplePathUC683(B684.Path,Age684+Step684,Next684);
    const bool bInside684=bPath684 && InHeight684(At684) &&
        IsFreeShotContactAtPose6AO5(At684,GetActorLocation(),B684.Aim,0.f);
    const FTransform X684=GetActorTransform();
    const FVector* P684=Seen684.P;
    const float Gap684=bPath684?FMath::Min(
        SoccerTurnPlanner3422::SegmentDistance(At684,X684.TransformPosition(P684[0]),X684.TransformPosition(P684[1])),
        SoccerTurnPlanner3422::SegmentDistance(At684,X684.TransformPosition(P684[2]),X684.TransformPosition(P684[3])))-B684.Radius:-999.f;
    const float Speed684=bNext684 && bPath684 && Step684>0.f?FVector::Dist2D(At684,Next684)/Step684:-1.f;
    // Bit 4 follows the previous waiting policy on the no-kick path after an early shot.
    for (int32 I684=0;I684<5;++I684)
    {
        const int32 Bit684=1<<I684;
        if (!(B684.Mask & Bit684)) continue;
        const float Margin684=I684==4?ChargedKickPredictionSafetyMargin:6.f-2.f*I684;
        const TCHAR* Why684=nullptr;
        if (!bPath684) Why684=TEXT("NO_PATH");
        else if (Age684>.1201f) Why684=TEXT("LATE_FRAME");
        else if (!bInside684) Why684=TEXT("OUTSIDE");
        else if (Gap684<=10.f) Why684=TEXT("NEAR");
        else if (Age684+Step684>.12001f) Why684=TEXT("BUDGET");
        else if (!bNext684 || Step684<=0.f) Why684=TEXT("NO_NEXT");
        else if (Speed684>=500.f || !InHeight684(Next684) ||
            (Speed684>=1.f && !IsFreeShotContactAtPose6AO5(Next684,GetActorLocation(),B684.Aim,Margin684)))
            Why684=TEXT("EXIT_RISK");
        if (!Why684) continue;
        if (I684==4)
        {
            const bool bComparable686=bInside684 && bPath684 && Age684<=.1201f && (bNext684 ||
                Gap684<=10.f || Age684+Step684>.12001f) && Step684>0.f;
            SOCCER_TRACE_EVENT83(this,0,B684.Instance,TEXT("HUMAN_UC686_TRIAL"),
                FString::Printf(TEXT("attempt=%u reason=%s decisionS=%.6f legacyS=%.6f liveGap=%.3f legacyGap=%.3f comparable=%d gainCm=%.3f"),
                B684.Attempt,Why684,B684.Decision,Age684,B684.DecisionGap,Gap684,int32(bComparable686),
                bComparable686?Gap684-B684.DecisionGap:-999.f));
            B684.Mask &= ~Bit684;
            continue;
        }
        SOCCER_TRACE_EVENT83(this,0,B684.Instance,TEXT("HUMAN_UC684_TRIAL"),
            FString::Printf(TEXT("attempt=%u margin=%.1f reason=%s decisionS=%.6f ageS=%.6f initialGap=%.3f predictedGap=%.3f inside=%d"),
            B684.Attempt,Margin684,Why684,B684.Decision,Age684,B684.DecisionGap,Gap684,bInside684?1:0));
        B684.Mask &= ~Bit684;
    }
}

// Independent shadow decision. Never schedule playback or alter the ball.
void AThirdPersonCppCharacter::ScanLeadUC6871(const FShotForecastUC683& F,const FVector& AimTarget,
    const FVector& Facing,const FFeetUC684& Feet,const FFeetUC684& Drift,float Ground,float Radius)
{
    auto& Audit=ShotAuditUC683;
    if (Audit.First6871.Scan) return;
    float DummySpeed=0.f;
    UAnimMontage* Clip=SelectKickMontageForPose6AO5(AimTarget,ControlledBall->GetActorLocation(),Facing,true,DummySpeed);
    const auto* Profile=IsValid(Clip)?ProfileUC685(Clip,Clip->BlendIn.GetBlendTime(),Clip->RateScale):nullptr;
    const float Step=GetWorld()->GetDeltaSeconds();
    const auto Safe=[&](const FVector& At,const FVector& Body)
    {
        const float Height=At.Z-Ground;
        return Height>=HumanFootContactMinimumHeight && Height<=HumanFootContactMaximumHeight &&
            FVector::DotProduct(Facing,(AimTarget-At).GetSafeNormal2D())>=0.f &&
            IsFreeShotContactAtPose6AO5(At,Body,AimTarget,ChargedKickPredictionSafetyMargin);
    };
    struct FSample6871
    {
        FVector Body=FVector::ZeroVector, At=FVector::ZeroVector;
        float Gap=-999.f;
        bool High=false;
    };
    FSample6871 Samples[27];
    FTransform X=GetActorTransform();
    // Indices 3..26 span the calibrated range. Never extrapolate beyond it.
    for (int32 I=3;Profile && I<=26;++I)
    {
        auto& S=Samples[I];
        const float T=I*.005f;
        if (!SamplePathUC683(F.Path,T,S.At)) break;
        S.Body=F.Player+F.Velocity*T;
        if (!Safe(S.At,S.Body)) continue;
        const auto Pose=SoccerShotPoseUC685::Predict(Profile,T);
        if (!Pose.IsHigh()) continue;
        X.SetLocation(S.Body);
        S.Gap=PoseGapUC687(Pose.Feet,X,S.At,Radius);
        S.High=FMath::IsFinite(S.Gap);
    }
    int32 Near=0,Stable=0,Unknown=0,GoodBase=0,LowGain=0,Best=0,BestClose=0,BestHigh=0;
    float BestBase=-999.f;
    bool BestRisk=false;
    for (int32 I=4;I<=24;++I)
    {
        const auto& S=Samples[I];
        if (!S.High || S.Gap>10.f) continue;
        ++Near;
        int32 High=0,Close=0;
        bool Before=false,After=false;
        for (int32 J=I-3;J<=I+3;++J)
        {
            if (J<3 || J>26 || !Samples[J].High) continue;
            ++High;
            if (Samples[J].Gap>10.f) continue;
            ++Close;
            Before|=J<I;
            After|=J>I;
        }
        if (High<5 || Close<4 || !Before || !After) continue;
        ++Stable;
        const float T=I*.005f;
        X.SetLocation(S.Body);
        FVector Local[4];
        for (int32 K=0;K<4;++K)
            Local[K]=MixPointUC684(Feet.P[K],Drift.P[K],Feet.P[K],T,0.f);
        float BaseGap=PoseGapUC687(Local,X,S.At,Radius);
        // Approximate a conventional start here, stopped, with the same montage.
        float UnusedSpeed=0.f;
        if (!FMath::IsFinite(BaseGap) || !(Step>=.00375f && Step<=.12f) ||
            SelectKickMontageForPose6AO5(AimTarget,S.At,Facing,true,UnusedSpeed)!=Clip)
        { ++Unknown; continue; }
        bool Risk=false,Known=true;
        FVector LastBall=S.At;
        for (int32 Frame=1;Frame<=32 && BaseGap>10.f;++Frame)
        {
            const float Age=Step*Frame;
            if (Age>.12001f) break;
            FVector Next;
            if (!SamplePathUC683(F.Path,T+Age,Next)) { Known=false; break; }
            const float Speed=FVector::Dist2D(LastBall,Next)/Step;
            if (!ShouldWaitUC682(BaseGap,Speed,Age-Step,Step) || !Safe(Next,S.Body))
            { Risk=Frame==1; break; }
            LastBall=Next;
            if (Age<.01499f) continue;
            const auto Pose=SoccerShotPoseUC685::Predict(Profile,Age);
            if (!Pose.bValid) { Known=false; continue; }
            const float LaterGap=PoseGapUC687(Pose.Feet,X,Next,Radius);
            if (!FMath::IsFinite(LaterGap)) { Known=false; break; }
            BaseGap=FMath::Min(BaseGap,LaterGap);
        }
        if (BaseGap<=10.f) { ++GoodBase; continue; }
        if (!Known) { ++Unknown; continue; }
        if (BaseGap-FMath::Max(0.f,S.Gap)<5.f) { ++LowGain; continue; }
        // Prefer immediate risk, then wider support, then the earliest center.
        if (Best && BestRisk && !Risk) continue;
        if (Best && Risk==BestRisk && Close<=BestClose) continue;
        Best=I; BestRisk=Risk; BestClose=Close; BestHigh=High; BestBase=BaseGap;
    }
    const auto& Pick=Samples[Best];
    if (Best)
    {
        auto& L=Audit.First6871;
        L.Scan=F.Id; L.Serial=F.Serial; L.Charged=ControlledBall->GetChargedLaunchCountUC6861();
        L.Clip=Clip; L.Start=F.Time; L.Hit=Best*.005f; L.Gap=Pick.Gap;
        L.Player=Pick.Body; L.Ball=Pick.At; L.Forward=Facing;
    }
    SOCCER_TRACE_EVENT83(this,0,INDEX_NONE,TEXT("HUMAN_UC6871_SCAN"),
        FString::Printf(TEXT("attempt=%u scan=%u clip=%s profile=%d near=%d stable=%d unknown=%d goodBase=%d lowGain=%d selected=%d hit=%.4f gap=%.2f high=%d close=%d base=%.2f gain=%.2f risk=%d step=%.4f"),
        Audit.Attempt,F.Id,*GetNameSafe(Clip),int32(Profile!=nullptr),Near,Stable,Unknown,GoodBase,LowGain,
        int32(Best!=0),Best*.005f,Pick.Gap,BestHigh,BestClose,BestBase,
        Best?BestBase-FMath::Max(0.f,Pick.Gap):-999.f,int32(BestRisk),Step));
}

// Compare the first proposal with the actual arrival, before the original montage starts.
// Distinguish timing error from trajectory error at the observed arrival time.
void AThirdPersonCppCharacter::VerifyLeadUC687(float Now687,UAnimMontage* Clip687,bool bFine6871)
{
    const auto& A687=ShotAuditUC683;
    const auto& L687=bFine6871?A687.First6871:A687.First687;
    if (!L687.Scan)
    {
        SOCCER_TRACE_EVENT83(this,0,INDEX_NONE,(bFine6871?TEXT("HUMAN_UC6871_ARM"):TEXT("HUMAN_UC687_ARM")),
            FString::Printf(TEXT("attempt=%u scan=0 actual=%s"),A687.Attempt,*GetNameSafe(Clip687)));
        return;
    }
    const float Age687=Now687-L687.Start;
    const FVector Here687=GetActorLocation(), Ball687=ControlledBall->GetActorLocation();
    const bool bSame687=L687.Serial==ControlledBall->GetTargetKickLaunchSerial() &&
        L687.Charged==ControlledBall->GetChargedLaunchCountUC6861();
    float RunError687=-1.f, PathError687=-1.f;
    for (const auto& F687:A687.Forecasts)
    {
        if (F687.Id!=L687.Scan || Age687<0.f || Age687>.2401f) continue;
        RunError687=FVector::Dist2D(Here687,F687.Player+F687.Velocity*Age687);
        FVector At687;
        if (bSame687 && SamplePathUC683(F687.Path,Age687,At687))
            PathError687=FVector::Dist(Ball687,At687);
        break;
    }
    const auto* Profile687=ProfileUC685(Clip687,Clip687->BlendIn.GetBlendTime(),Clip687->RateScale);
    const auto Pose687=SoccerShotPoseUC685::Predict(Profile687,Age687);
    const bool bComparable687=bSame687 && L687.Clip.Get()==Clip687 && Pose687.bValid;
    const float Gap687=bComparable687?PoseGapUC687(Pose687.Feet,GetActorTransform(),Ball687,
        ControlledBall->GetBallRadiusCm()):-999.f;
    const float Facing687=FVector::DotProduct(L687.Forward,GetActorForwardVector().GetSafeNormal2D());
    SOCCER_TRACE_EVENT83(this,0,INDEX_NONE,(bFine6871?TEXT("HUMAN_UC6871_ARM"):TEXT("HUMAN_UC687_ARM")),
        FString::Printf(TEXT("attempt=%u scan=%u actual=%s sameClip=%d unchanged=%d leadS=%.6f timingErrorS=%.6f runErrXY=%.3f pathErr=%.3f hitPlayerErrXY=%.3f hitBallErr=%.3f facingDot=%.4f plannedGap=%.3f armGap=%.3f quality=%s comparable=%d"),
        A687.Attempt,L687.Scan,*GetNameSafe(Clip687),int32(L687.Clip.Get()==Clip687),int32(bSame687),
        Age687,Age687-L687.Hit,RunError687,PathError687,FVector::Dist2D(Here687,L687.Player),
        FVector::Dist(Ball687,L687.Ball),Facing687,L687.Gap,Gap687,Pose687.Status,int32(bComparable687)));
}

// Reproject the same montage's observed local feet onto the actual arrival transform.
// This is a counterfactual estimate. Earlier playback could change the running pose.
void AThirdPersonCppCharacter::ReplayLeadUC687(float Age687,const FFeetUC684& Seen687,bool bContact687,bool bFine6871)
{
    auto& B687=BlendUC684;
    auto& R687=bFine6871?B687.Replay6871:B687.Replay687;
    if (bContact687)
    {
        R687.Actual=PoseGapUC687(Seen687.P,GetActorTransform(),B687.Ball->GetActorLocation(),B687.Radius);
    }
    else if (R687.Replay==-999.f && Age687>=0.f)
    {
        if (Age687<R687.Age)
        {
            R687.Previous=Seen687;
            R687.PrevAge=Age687;
            return;
        }
        const float Span687=Age687-R687.PrevAge;
        const bool bExact687=FMath::Abs(Age687-R687.Age)<=.0001f;
        if (!bExact687 && (R687.PrevAge<0.f || Span687<=0.f || Span687>.055f))
        {
            R687.bDone=true;
            SOCCER_TRACE_EVENT83(this,0,B687.Instance,(bFine6871?TEXT("HUMAN_UC6871_SKIP"):TEXT("HUMAN_UC687_SKIP")),
                FString::Printf(TEXT("attempt=%u scan=%u reason=NO_BRACKET prevS=%.6f postS=%.6f"),
                B687.Attempt,R687.Lead.Scan,R687.PrevAge,Age687));
            return;
        }
        const float Alpha687=bExact687?1.f:(R687.Age-R687.PrevAge)/Span687;
        FVector Local687[4];
        for (int32 N687=0;N687<4;++N687)
            Local687[N687]=FMath::Lerp(R687.Previous.P[N687],Seen687.P[N687],Alpha687);
        R687.Replay=PoseGapUC687(Local687,R687.ArmTransform,R687.ArmBall,B687.Radius);
        SOCCER_TRACE_EVENT83(this,0,B687.Instance,(bFine6871?TEXT("HUMAN_UC6871_POSE"):TEXT("HUMAN_UC687_POSE")),
            FString::Printf(TEXT("attempt=%u scan=%u leadS=%.6f prevS=%.6f postS=%.6f alpha=%.4f estimatedGap=%.3f"),
            B687.Attempt,R687.Lead.Scan,R687.Age,R687.PrevAge,Age687,Alpha687,R687.Replay));
    }
    if (R687.Replay==-999.f || R687.Actual==-999.f) return;
    R687.bDone=true;
    SOCCER_TRACE_EVENT83(this,0,B687.Instance,(bFine6871?TEXT("HUMAN_UC6871_COMPARE"):TEXT("HUMAN_UC687_COMPARE")),
        FString::Printf(TEXT("attempt=%u scan=%u clip=%s leadS=%.6f plannedGap=%.3f estimatedGap=%.3f actualGap=%.3f gainCm=%.3f estimatedClose=%d actualClose=%d"),
        B687.Attempt,R687.Lead.Scan,*GetNameSafe(B687.Clip.Get()),R687.Age,R687.Lead.Gap,R687.Replay,
        R687.Actual,R687.Actual-R687.Replay,int32(R687.Replay<=10.f),int32(R687.Actual<=10.f)));
}

namespace
{
    bool TraceWindowUC6872()
    {
        return CVarWindowUC6872.GetValueOnGameThread()!=0 &&
            CVarShotAuditUC683.GetValueOnGameThread()!=0 && SoccerTraceBridge83::Active();
    }
}

// Observe actual root changes. No animation queries or physics reads in transform callbacks.
void AThirdPersonCppCharacter::WatchShotUC6872(bool bAttach)
{
    for (int32 I72=0;I72<2;++I72)
    {
        USceneComponent* Old72=WatchUC6872[I72].Get();
        USceneComponent* New72=bAttach?(I72==0?GetRootComponent():ControlledBall->GetRootComponent()):nullptr;
        if (New72 && Old72==New72 && HandlesUC6872[I72].IsValid()) continue;
        if (Old72 && HandlesUC6872[I72].IsValid()) Old72->TransformUpdated.Remove(HandlesUC6872[I72]);
        HandlesUC6872[I72].Reset();
        WatchUC6872[I72]=New72;
        if (!New72) continue;
        const TWeakObjectPtr<AThirdPersonCppCharacter> Weak72(this);
        HandlesUC6872[I72]=New72->TransformUpdated.AddLambda(
            [Weak72,I72](USceneComponent* Node72,EUpdateTransformFlags,ETeleportType)
            {
                if (!IsInGameThread()) return;
                auto* Human72=Weak72.Get();
                if (!Human72 || !Node72 || !Human72->GetWorld()) return;
                auto& W72=Human72->WindowUC6872;
                if (!W72.Attempt || W72.Closed || !W72.Ball.IsValid() ||
                    Human72->GetWorld()->GetTimeSeconds()-W72.Start>.25f || !TraceWindowUC6872()) return;
                const uint32 Order72=++W72.Order;
                SOCCER_TRACE_EVENT83(Human72,0,INDEX_NONE,TEXT("HUMAN_UC6872_MOVE"),
                    FString::Printf(TEXT("attempt=%u order=%u body=%s pos=%s yaw=%.3f"),
                    W72.Attempt,Order72,I72?TEXT("BALL"):TEXT("PLAYER"),
                    *Node72->GetComponentLocation().ToString(),Node72->GetComponentRotation().Yaw));
            });
    }
}

// Signed clearances are for the configured reserve. Test alternative reserves
// with the game's own predicate, including its lateral clamp and stationary exception.
void AThirdPersonCppCharacter::GeometryUC6872(const FVector& Player72,const FVector& Ball72,
    const FVector& Velocity72,const FVector& Target72,float Step72,uint32 Scan72,int32 Lead72,bool bReady72)
{
    const float Half72=GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
    const float Limit72=GetHumanFootImpactMaxDistance3432();
    const float Reserve72=FMath::Max(0.f,ChargedKickPredictionSafetyMargin);
    const float R72=FMath::Max(1.f,FMath::Min(Limit72,ChargedKickAlignedMaxDistance)-Reserve72);
    const float Back72=FMath::Max(0.f,ChargedKickAlignedRearTolerance-Reserve72);
    const float Side72=FMath::Max(1.f,FMath::Min(ChargedKickAlignedMaxLateralOffset,R72)-Reserve72);
    const auto HeightOK72=[&](const FVector& P72)
    {
        const float H72=P72.Z-Player72.Z+Half72;
        return H72>=HumanFootContactMinimumHeight && H72<=HumanFootContactMaximumHeight;
    };
    const auto Axis72=[&](const FVector& P72)
    {
        const FVector D72=(Target72-P72).GetSafeNormal2D();
        return D72.IsNearlyZero()?GetActorForwardVector().GetSafeNormal2D():D72;
    };
    const FVector Aim72=Axis72(Ball72);
    const FVector Delta72=Ball72-Player72;
    const float F72=FVector::DotProduct(Delta72,Aim72);
    const float L72=FVector::DotProduct(Delta72,FVector::CrossProduct(FVector::UpVector,Aim72));
    const bool Physical72=SoccerTurnPhysics341::WithinEnvelope(Delta72.Size2D(),Delta72.Z+Half72,
        Limit72,HumanFootContactMinimumHeight,HumanFootContactMaximumHeight);
    const bool Aligned72=IsFreeShotContactAtPose6AO5(Ball72,Player72,Target72,0.f);
    const bool Still72=Velocity72.Size2D()<1.f;
    const FVector Next72=Ball72+Velocity72*Step72;
    const FVector NextDelta72=Next72-Player72;
    const FVector NextAim72=Axis72(Next72);
    const float NF72=FVector::DotProduct(NextDelta72,NextAim72);
    const float NL72=FVector::DotProduct(NextDelta72,FVector::CrossProduct(FVector::UpVector,NextAim72));
    const auto Allows72=[&](const FVector& P72,float M72)
    {
        return HeightOK72(P72) && (Still72 || IsFreeShotContactAtPose6AO5(P72,Player72,Target72,M72));
    };
    int32 Mask72=0;
    for (int32 I72=0;I72<5;++I72)
        if (Physical72 && Aligned72 && Allows72(Next72,2.f*I72)) Mask72|=1<<I72;
    // Time until first unsafe future sample after stopping, not a physical
    // collision prediction. -1 outside at arrival, 125 beyond the 120 ms grid.
    int32 Exit72=-1;
    if (Physical72 && Aligned72)
    {
        Exit72=125;
        for (int32 T72=5;T72<=120;T72+=5)
            if (!Allows72(Ball72+Velocity72*(T72*.001f),Reserve72)) { Exit72=T72; break; }
    }
    const bool NextOK72=Allows72(Next72,Reserve72);
    const TCHAR* Risk72=!Physical72?TEXT("PHYSICAL"):!Aligned72?TEXT("ALIGN"):
        Velocity72.Size2D()>=500.f?TEXT("FAST"):!HeightOK72(Next72)?TEXT("HEIGHT"):
        !NextOK72?TEXT("CONTACT_RISK"):TEXT("OPEN");
    const auto& W72=WindowUC6872;
    SOCCER_TRACE_EVENT83(this,0,INDEX_NONE,TEXT("HUMAN_UC6872_WINDOW"),
        FString::Printf(TEXT("attempt=%u order=%u scan=%u leadMs=%d ready=%d risk=%s step=%.6f speed=%.2f angle=%.2f f=%.2f l=%.2f z=%.2f nf=%.2f nl=%.2f nz=%.2f reserve=%.2f radial=%.2f rear=%.2f side=%.2f front=%.2f nextRadial=%.2f nextRear=%.2f nextSide=%.2f nextFront=%.2f nextOK=%d mask=%d exitMs=%d"),
        Scan72?ShotAuditUC683.Attempt:W72.Attempt,Scan72?0u:W72.Order,Scan72,Lead72,int32(bReady72),
        Risk72,Step72,Velocity72.Size2D(),FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(
        FVector::DotProduct(GetActorForwardVector().GetSafeNormal2D(),Aim72),-1.f,1.f))),
        F72,L72,Delta72.Z+Half72,NF72,NL72,NextDelta72.Z+Half72,Reserve72,
        R72-Delta72.Size2D(),F72+Back72,Side72-FMath::Abs(L72),R72-F72,
        R72-NextDelta72.Size2D(),NF72+Back72,Side72-FMath::Abs(NL72),R72-NF72,
        int32(NextOK72),Mask72,Exit72));
}

void AThirdPersonCppCharacter::ForecastShotUC6872(const FShotForecastUC683& Scan72,bool bReady72)
{
    const FVector Initial72=ControlledBall->GetActorLocation();
    const FVector Relative72=ControlledBall->GetBallPhysicsVelocity()-Scan72.Velocity;
    const float Step72=GetWorld()->GetDeltaSeconds();
    int32 Valid72=0, Near72=0;
    for (int32 I72=0;I72<5;++I72)
    {
        const int32 Ms72=40+20*I72;
        const float T72=Ms72*.001f;
        FVector At72,After72;
        if (!SamplePathUC683(Scan72.Path,T72,At72) ||
            !SamplePathUC683(Scan72.Path,T72+.02f,After72)) break;
        Valid72|=1<<I72;
        const FVector Body72=Scan72.Player+Scan72.Velocity*T72;
        if (FVector::Dist2D(Body72,At72)>GetHumanFootImpactMaxDistance3432()+20.f) continue;
        Near72|=1<<I72;
        GeometryUC6872(Body72,At72,(After72-At72)/.02f,ShotAuditUC683.Target,Step72,Scan72.Id,Ms72,bReady72);
    }
    SOCCER_TRACE_EVENT83(this,0,INDEX_NONE,TEXT("HUMAN_UC6872_SCAN"),
        FString::Printf(TEXT("attempt=%u scan=%u ready=%d valid=%d near=%d relXY=%.2f closing=%.2f playerV=%s ballV=%s"),
        ShotAuditUC683.Attempt,Scan72.Id,int32(bReady72),Valid72,Near72,Relative72.Size2D(),
        FVector::DotProduct(Relative72,(Scan72.Player-Initial72).GetSafeNormal2D()),
        *Scan72.Velocity.ToString(),*ControlledBall->GetBallPhysicsVelocity().ToString()));
}

void AThirdPersonCppCharacter::MarkShotUC6872(const TCHAR* Phase72,const TCHAR* Reason72,float Gap72)
{
    auto& W72=WindowUC6872;
    if (!W72.Attempt || !TraceWindowUC6872() || !GetWorld() || !GetCapsuleComponent() ||
        !W72.Ball.IsValid() || W72.Ball.Get()!=ControlledBall) return;
    const float Age72=GetWorld()->GetTimeSeconds()-W72.Start;
    if (Age72<0.f || Age72>.25f) return;
    UAnimInstance* Anim72=GetMesh()?GetMesh()->GetAnimInstance():nullptr;
    UAnimMontage* Clip72=W72.Clip.Get();
    auto* Inst72=Anim72 && Clip72?Anim72->GetActiveInstanceForMontage(Clip72):nullptr;
    const float Cursor72=Inst72?Anim72->Montage_GetPosition(Clip72):-1.f;
    const FVector Body72=GetActorLocation();
    const FVector At72=ControlledBall->GetActorLocation();
    const FVector V72=ControlledBall->GetBallPhysicsVelocity();
    const FVector Rel72=V72-GetVelocity();
    const float Step72=GetWorld()->GetDeltaSeconds();
    FFeetUC684 Feet72;
    const bool bFeet72=CaptureFeetUC684(Feet72);
    const float Seen72=bFeet72?PoseGapUC687(Feet72.P,GetActorTransform(),At72,
        ControlledBall->GetBallRadiusCm()):-999.f;
    if (CVarStrideAuditUC7.GetValueOnGameThread() && Inst72 && Cursor72>=0.f && Cursor72<=.0001f &&
        FCString::Strcmp(Phase72,TEXT("PRE_LAUNCH"))==0)
    {
        auto& Probe7=FlightProbeUC7;
        Probe7.Attempt=W72.Attempt;
        Probe7.Frame=GFrameCounter;
        Probe7.Start=GetWorld()->GetTimeSeconds();
        Probe7.Clip=Clip72;
        Probe7.Instance=Inst72->GetInstanceID();
        Probe7.Radius=ControlledBall->GetBallRadiusCm();
        Probe7.Center=At72;
        Probe7.Velocity=V72;
        Probe7.Aim=W72.Aim;
        Probe7.Body=Body72;
        Probe7.Yaw=GetActorRotation().Yaw;
    }
    const uint32 Order72=++W72.Order;
    SOCCER_TRACE_EVENT83(this,0,Inst72?Inst72->GetInstanceID():INDEX_NONE,TEXT("HUMAN_UC6872_STEP"),
        FString::Printf(TEXT("attempt=%u order=%u phase=%s reason=%s ageS=%.6f cursorS=%.6f offsetMs=%.3f weight=%.4f gateGap=%.3f seenGap=%.3f player=%s yaw=%.2f ball=%s ballV=%s relXY=%.2f closing=%.2f launches=%u"),
        W72.Attempt,Order72,Phase72,Reason72,Age72,Cursor72,Inst72?(Cursor72-Age72)*1000.f:-999.f,
        Inst72?Inst72->GetWeight():-1.f,Gap72,Seen72,*Body72.ToString(),GetActorRotation().Yaw,
        *At72.ToString(),*V72.ToString(),Rel72.Size2D(),FVector::DotProduct(Rel72,(Body72-At72).GetSafeNormal2D()),
        ControlledBall->GetChargedLaunchCountUC6861()));
    // UC6.8.7.4. Compare only pre-impulse observations from the same attempt.
    const bool bPoll74=FCString::Strcmp(Phase72,TEXT("POLL"))==0;
    const bool bGate74=FCString::Strcmp(Phase72,TEXT("GATE"))==0;
    const bool bLaunch74=FCString::Strcmp(Phase72,TEXT("PRE_LAUNCH"))==0;
    const bool bFinish74=FCString::Strcmp(Phase72,TEXT("FINISH"))==0;
    if (!W72.Closed && (bGate74 || bPoll74 || bLaunch74 || bFinish74))
        SamplePose93(Clip72,Phase72,W72.Attempt,Order72);
    if (!W72.Closed && CVarFootAuditUC6874.GetValueOnGameThread() &&
        (bGate74 || bPoll74 || bLaunch74 || bFinish74) && Clip72 && bFeet72)
    {
        const bool bLeft74=Clip72==StandLeftLegPassMontage || Clip72==StandLeftLegSidePassMontage ||
            Clip72==RunningLeftLegPassMontage || Clip72==RunningLeftLegSidePassMontage;
        const bool bRight74=Clip72==StandRightLegPassMontage || Clip72==StandRightLegSidePassMontage ||
            Clip72==RunningRightLegPassMontage || Clip72==RunningRightLegSidePassMontage;
        if (bLeft74!=bRight74)
        {
            const int32 Index74=bLeft74?0:2;
            const int32 Id74=Inst72?Inst72->GetInstanceID():INDEX_NONE;
            const FTransform BodyX74=GetActorTransform();
            const float Radius74=ControlledBall->GetBallRadiusCm();
            const auto Gap74=[&](const FVector* Pair74,const FVector& Center74)
            {
                return SoccerTurnPlanner3422::SegmentDistance(Center74,
                    BodyX74.TransformPosition(Pair74[0]),BodyX74.TransformPosition(Pair74[1]))-Radius74;
            };
            const float Kick74=Gap74(Feet72.P+Index74,At72);
            const float Other74=Gap74(Feet72.P+(2-Index74),At72);
            // A risk fallback has its own decision event. Do not log a second
            // rejection for the same evaluation or while consuming its step.
            const bool bRiskTrace7811=CVarIndependentUC687811.GetValueOnGameThread()!=0 &&
                CVarFootTimingUC6875.GetValueOnGameThread()!=0 &&
                (!FCString::Strcmp(Reason72,TEXT("CONTACT_RISK")) ||
                 !FCString::Strcmp(Reason72,TEXT("EXIT_RISK")) ||
                 !FCString::Strcmp(Reason72,TEXT("UC6878_WAIT")) ||
                 !FCString::Strcmp(Reason72,TEXT("UC6878_STEP")) ||
                 !FCString::Strcmp(Reason72,TEXT("UC6878_RECHECK")));
            if (!bRiskTrace7811 && (bGate74 || bPoll74) && Other74>10.f &&
                (Clip72==RunningLeftLegSidePassMontage || Clip72==RunningRightLegSidePassMontage))
                SOCCER_TRACE_EVENT83(this,0,Id74,TEXT("HUMAN_UC68781_DECISION"),
                    FString::Printf(TEXT("attempt=%u phase=%s clip=%s result=0 reason=SUPPORT_GAP ageS=%.6f stepS=%.6f speed=%.3f travel=%.3f kick=%.3f support=%.3f nextKick=-999"),
                    W72.Attempt,Phase72,*GetNameSafe(Clip72),Age72,Step72,V72.Size2D(),V72.Size2D()*Step72,Kick74,Other74));
            auto& Prev74=W72.Prediction74;
            if (Prev74.Order && Id74==Prev74.Instance && Age72>Prev74.Age)
            {
                SOCCER_TRACE_EVENT83(this,0,Id74,TEXT("HUMAN_UC6874_CHECK"),
                    FString::Printf(TEXT("attempt=%u from=%u to=%u dtMs=%.3f timingErrorMs=%.3f ballError=%.3f kick=%.3f chainError=%.3f calError=%.3f"),
                    W72.Attempt,Prev74.Order,Order72,1000.f*(Age72-Prev74.Age),
                    1000.f*(Age72-Prev74.Age-Prev74.Step),FVector::Dist(Prev74.Center,At72),Kick74,
                    Prev74.Chain!=-999.f?Prev74.Chain-Kick74:-999.f,Prev74.Cal!=-999.f?Prev74.Cal-Kick74:-999.f));
            }
            // Replace same-frame waits. A terminal decision cannot yield a future observation.
            Prev74=FFootPredictionUC6874();
            const bool bWait74=FCString::Strcmp(Reason72,TEXT("WAIT"))==0 ||
                FCString::Strcmp(Reason72,TEXT("UC68785_WAIT"))==0 ||
                FCString::Strcmp(Reason72,TEXT("UC6873_WAIT"))==0 ||
                FCString::Strcmp(Reason72,TEXT("UC6875_WAIT"))==0 ||
                FCString::Strcmp(Reason72,TEXT("UC6878_WAIT"))==0;
            const float Future74=Age72+Step72;
            const FVector Next74=At72+V72*Step72;
            const TCHAR* Quality74=TEXT("NONE");
            if ((bGate74 || bPoll74) && Inst72 && Step72>0.f && Future74<=.13001f && !Next74.ContainsNaN())
            {
                const auto& Blend74=BlendUC684;
                FVector Bones74[2];
                if (Blend74.Attempt==W72.Attempt && Blend74.Instance==Id74 &&
                    Blend74.Clip.Get()==Clip72 && Blend74.Ball.Get()==ControlledBall &&
                    SoccerTurnGeometry3421::ReadShotUC68711(Blend74.Chain68711,Future74,Index74,Bones74))
                    Prev74.Chain=Gap74(Bones74,Next74);
                const bool bFront77=Clip72==StandLeftLegPassMontage || Clip72==StandRightLegPassMontage;
                const float Rate77=Inst72->GetPlayRate()*Clip72->RateScale;
                const auto* Profile77=bFront77?FrontProfileUC6877(Clip72,Inst72->GetBlendTime(),Rate77):
                    ProfileUC685(Clip72,Inst72->GetBlendTime(),Rate77);
                const bool bSideClock82=UsesStandClockUC68782(Clip72,StandLeftLegSidePassMontage,StandRightLegSidePassMontage);
                const float Lookup82=bSideClock82?StandLookupUC68782(Age72,Cursor72,Rate77,Step72):
                    (bFront77?Cursor72+Rate77*Step72:Future74);
                const auto Pose74=SoccerShotPoseUC685::Predict(Profile77,Lookup82);
                if (bSideClock82)
                {
                    SOCCER_TRACE_EVENT83(this,0,Id74,TEXT("HUMAN_UC68782_CLOCK"),
                        FString::Printf(TEXT("attempt=%u order=%u phase=%s clip=%s reason=%s ageS=%.6f cursorS=%.6f offsetMs=%.3f stepS=%.6f lookupS=%.6f quality=%s high=%d"),
                        W72.Attempt,Order72,Phase72,*GetNameSafe(Clip72),Reason72,Age72,Cursor72,
                        (Cursor72-Age72)*1000.f,Step72,Lookup82,Pose74.Status,int32(Pose74.IsHigh())));
                }
                Quality74=Pose74.Status;
                if (Pose74.bValid) Prev74.Cal=Gap74(Pose74.Feet+Index74,Next74);
                if (bWait74)
                {
                    Prev74.Order=Order72;
                    Prev74.Instance=Id74;
                    Prev74.Age=Age72;
                    Prev74.Step=Step72;
                    Prev74.Center=Next74;
                }
            }
            SOCCER_TRACE_EVENT83(this,0,Id74,TEXT("HUMAN_UC6874_FOOT"),
                FString::Printf(TEXT("attempt=%u order=%u clip=%s phase=%s reason=%s ageS=%.6f foot=%s kick=%.3f support=%.3f supportOnly=%d stepS=%.6f chain=%.3f cal=%.3f quality=%s"),
                W72.Attempt,Order72,*GetNameSafe(Clip72),Phase72,Reason72,Age72,bLeft74?TEXT("L"):TEXT("R"),
                Kick74,Other74,int32(Other74<=10.f && Kick74>10.f),Step72,Prev74.Chain,Prev74.Cal,Quality74));
        }
    }
    // POST observes the pose between timer polls. Keep the pending forecast
    // until the next decision in this same, still-open montage instance.
    else if (W72.Closed || FCString::Strcmp(Phase72,TEXT("POST"))!=0 ||
        !Inst72 || Inst72->GetInstanceID()!=W72.Prediction74.Instance ||
        !CVarFootAuditUC6874.GetValueOnGameThread())
        W72.Prediction74=FFootPredictionUC6874();
    if (!W72.Closed)
        GeometryUC6872(Body72,At72,V72,W72.Aim,Step72,0,0,true);
}

// Editor only, pre-play. Never change the live shot or ask the animation to advance.
namespace
{
    struct FContactWindowUC68784
    {
        int32 FirstFoot=-1, FirstSafe=-1, LastSafe=-1, FirstRisk=-1;
        float Predicted=-999.f;
        const TCHAR* Risk=TEXT("NONE");
        void Block(int32 Ms,const TCHAR* Why)
        {
            if (FirstRisk<0) { FirstRisk=Ms; Risk=Why; }
        }
        void Observe(int32 Ms,float Gap,bool bHigh,bool bEligible)
        {
            const bool bClose=bHigh && FMath::IsFinite(Gap) && Gap!=-999.f && Gap<=10.f;
            if (bClose && FirstFoot<0) FirstFoot=Ms;
            if (!bClose || !bEligible || FirstRisk>=0) return;
            if (FirstSafe<0) { FirstSafe=Ms; Predicted=Gap; LastSafe=Ms; }
            else if (Ms==LastSafe+5) LastSafe=Ms;
        }
    };
}

void AThirdPersonCppCharacter::AuditWindowUC68784(const FShotForecastUC683& Scan84,
    UAnimMontage* Clip84,float PlayRate84,bool bPath84,const FVector& Target84)
{
    const bool bLeft84=Clip84==RunningLeftLegPassMontage || Clip84==RunningLeftLegSidePassMontage;
    const bool bRight84=Clip84==RunningRightLegPassMontage || Clip84==RunningRightLegSidePassMontage;
    if (bLeft84==bRight84) return;
    auto& Audit84=ShotAuditUC683;
    Audit84.Scan84=Scan84.Id;
    Audit84.Leg84=bLeft84?0:1;
    const int32 J84=2*Audit84.Leg84;
    const FTransform Body84=GetActorTransform();
    const FVector Start84=ControlledBall->GetActorLocation();
    const float Radius84=ControlledBall->GetBallRadiusCm();
    const float Ground84=Scan84.Player.Z-GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
    const float Rate84=PlayRate84*Clip84->RateScale;
    const auto* Profile84=ProfileUC685(Clip84,Clip84->BlendIn.GetBlendTime(),Rate84);
    const auto Gap84=[&](const FVector* P84,const FVector& B84)
    {
        return SoccerTurnPlanner3422::SegmentDistance(B84,Body84.TransformPosition(P84[0]),
            Body84.TransformPosition(P84[1]))-Radius84;
    };
    FFeetUC684 Live84;
    const bool bLive84=CaptureFeetUC684(Live84);
    const float Initial84=bLive84?Gap84(Live84.P+J84,Start84):-999.f;
    const bool bKnown84=bLive84 && FMath::IsFinite(Initial84) && Initial84!=-999.f;
    const bool bNow84=bKnown84 && Initial84<=10.f;
    struct FNearby84 { FVector At,V; FString Name; bool bOpponent; };
    TArray<FNearby84> Others84;
    for (TActorIterator<ASoccerCharacterBase> It84(GetWorld());It84;++It84)
    {
        ASoccerCharacterBase* P84=*It84;
        if (!IsValid(P84) || P84==this || P84->IsHidden()) continue;
        const int32 Added84=Others84.AddDefaulted();
        FNearby84& Other84=Others84[Added84];
        Other84.At=P84->GetActorLocation();
        Other84.V=P84->GetVelocity();
        Other84.Name=GetNameSafe(P84);
        Other84.bOpponent=P84->GetTeam()!=GetTeam();
    }
    FContactWindowUC68784 Window84;
    FVector Previous84=Start84;
    const FVector Forward84=GetActorForwardVector().GetSafeNormal2D();
    const float Reach84=GetHumanFootImpactMaxDistance3432();
    int32 Samples84=0;
    // Check the whole approach, including the two intervals before the first pose knot.
    for (int32 Ms84=0;Ms84<=120;Ms84+=5)
    {
        const float T84=float(Ms84)/1000.f;
        FVector Ball84=Start84;
        if (Ms84 && (!bPath84 || !SamplePathUC683(Scan84.Path,T84,Ball84) || Ball84.ContainsNaN()))
        { Window84.Block(Ms84,TEXT("PATH")); break; }
        const FVector V84=Ms84?(Ball84-Previous84)*200.f:ControlledBall->GetBallPhysicsVelocity();
        Previous84=Ball84;
        const float Height84=Ball84.Z-Ground84;
        const FVector Aim84=(Target84-Ball84).GetSafeNormal2D();
        const float Dot84=FVector::DotProduct(Forward84,Aim84);
        const float Angle84=FMath::RadiansToDegrees(FMath::Atan2(FVector::CrossProduct(Forward84,Aim84).Z,Dot84));
        const bool bZone84=IsFreeShotContactAtPose6AO5(Ball84,Scan84.Player,Target84,0.f);
        const bool bReserve84=IsFreeShotContactAtPose6AO5(Ball84,Scan84.Player,Target84,ChargedKickPredictionSafetyMargin);
        float Nearest84=-1.f;
        const FNearby84* Near84=nullptr;
        for (const auto& Other84:Others84)
        {
            const float Dist84=FVector::Dist2D(Other84.At+Other84.V*T84,Ball84);
            if (!Near84 || Dist84<Nearest84) { Nearest84=Dist84; Near84=&Other84; }
        }
        if (Height84<HumanFootContactMinimumHeight || Height84>HumanFootContactMaximumHeight)
            Window84.Block(Ms84,TEXT("HEIGHT"));
        else if (Aim84.IsNearlyZero() || Dot84<0.f) Window84.Block(Ms84,TEXT("FACING"));
        else if (!bZone84) Window84.Block(Ms84,TEXT("ZONE"));
        else if (Near84 && Nearest84<=Reach84) Window84.Block(Ms84,TEXT("PLAYER"));
        if ((Ms84==5 || Ms84==10) && Window84.FirstRisk!=Ms84) continue;
        const auto Pose84=SoccerShotPoseUC685::Predict(Profile84,T84*Rate84);
        const bool bValid84=Ms84?(Pose84.bValid && T84*Rate84<Clip84->GetPlayLength()):bKnown84;
        const FVector* Feet84=Ms84?Pose84.Feet:Live84.P;
        const float Kick84=bValid84?Gap84(Feet84+J84,Ball84):-999.f;
        const float Support84=bValid84?Gap84(Feet84+2-J84,Ball84):-999.f;
        const bool bHigh84=bValid84 && (!Ms84 || Pose84.IsHigh());
        const float Gain84=bKnown84 && bValid84?FMath::Max(0.f,Initial84)-FMath::Max(0.f,Kick84):-999.f;
        if (Ms84) Window84.Observe(Ms84,Kick84,bHigh84,bKnown84 && !bNow84 && Gain84>0.f);
        ++Samples84;
        SOCCER_TRACE_EVENT83(this,0,INDEX_NONE,TEXT("HUMAN_UC68784_SAMPLE"),
            FString::Printf(TEXT("attempt=%u scan=%u ms=%d kick=%.3f support=%.3f gain=%.3f quality=%s n=%d spread=%.3f angle=%.2f height=%.2f travel=%.2f speed=%.2f vx=%.2f vy=%.2f vz=%.2f zone=%d reserve=%d near=%s dist=%.2f opponent=%d risk=%s"),
            Audit84.Attempt,Scan84.Id,Ms84,Kick84,Support84,Gain84,
            !Ms84?(bLive84?TEXT("LIVE"):TEXT("NO_FEET")):bValid84?Pose84.Status:TEXT("INVALID"),
            Pose84.Count,Pose84.Spread,Angle84,Height84,FVector::Dist2D(Ball84,Start84),V84.Size2D(),
            V84.X,V84.Y,V84.Z,int32(bZone84),int32(bReserve84),Near84?*Near84->Name:TEXT("None"),
            Nearest84,Near84?int32(Near84->bOpponent):-1,Window84.Risk));
    }
    Audit84.PickMs84=bNow84?0:Window84.FirstSafe;
    Audit84.PickGap84=bNow84?Initial84:Window84.Predicted;
    const TCHAR* Result84=!bKnown84?TEXT("NO_FEET"):bNow84?TEXT("NEAR_NOW"):
        !Profile84?TEXT("NO_PROFILE"):Window84.FirstSafe>=0?TEXT("CANDIDATE"):
        Window84.FirstRisk>=0?TEXT("BLOCKED"):TEXT("NO_CLOSE");
    SOCCER_TRACE_EVENT83(this,0,INDEX_NONE,TEXT("HUMAN_UC68784_WINDOW"),
        FString::Printf(TEXT("attempt=%u scan=%u clip=%s leg=%d result=%s initial=%.3f firstFootMs=%d pickMs=%d endMs=%d predicted=%.3f firstRiskMs=%d risk=%s reach=%.2f samples=%d tickMs=%.3f"),
        Audit84.Attempt,Scan84.Id,*GetNameSafe(Clip84),Audit84.Leg84,Result84,Initial84,Window84.FirstFoot,
        Audit84.PickMs84,Window84.LastSafe,Audit84.PickGap84,Window84.FirstRisk,Window84.Risk,
        Reach84,Samples84,GetWorld()->GetDeltaSeconds()*1000.f));
}

void AThirdPersonCppCharacter::RecordApproachUC6879(const FFeetUC684& Feet79)
{
    ApproachBallUC6879=ControlledBall;
    int32 Drop79=0;
    while (Drop79<ApproachUC6879.Num() &&
        (Feet79.Time-ApproachUC6879[Drop79].Feet.Time>.15001f || ApproachUC6879.Num()-Drop79>=96))
        ++Drop79;
    if (Drop79) ApproachUC6879.RemoveAt(0,Drop79,false);
    FApproachUC6879 S79;
    S79.Feet=Feet79;
    S79.Body=GetActorTransform();
    S79.Velocity=GetVelocity();
    S79.Center=ControlledBall->GetActorLocation();
    S79.BallVelocity=ControlledBall->GetBallPhysicsVelocity();
    S79.Serial=ControlledBall->GetTargetKickLaunchSerial();
    S79.Charged=ControlledBall->GetChargedLaunchCountUC6861();
    S79.Revision=ControlledBall->GetTrajectoryRevision();
    S79.Frame=GFrameCounter;
    ApproachUC6879.Add(S79);
}

// Replay at the actual arm time. Hold the start orientation and compare a
// stop with half/full observed displacement. Never apply a pose or move an actor.
void AThirdPersonCppCharacter::AuditApproachUC6879(UAnimMontage* Clip79,int32 Family79,
    int32 Leg79,float Rate79,const FVector& Target79)
{
    const float Now79=GetWorld()->GetTimeSeconds();
    const FVector At79=ControlledBall->GetActorLocation();
    const FVector Body79=GetActorLocation();
    const float Radius79=ControlledBall->GetBallRadiusCm();
    const float Blend79=Clip79->BlendIn.GetBlendTime();
    const auto* Profile79=Family79==4?nullptr:(Family79==2?
        FrontProfileUC6877(Clip79,Blend79,Rate79):ProfileUC685(Clip79,Blend79,Rate79));
    const uint32 Id79=ShotAuditUC683.Attempt;
    int32 Rows79=0,Trusted79=0;
    float Span79=0.f;
    FFeetUC684 Armed79;
    const bool bLive79=CaptureFeetUC684(Armed79);
    for (int32 I79=0;I79<ApproachUC6879.Num();++I79)
    {
        const FApproachUC6879& S79=ApproachUC6879[I79];
        const float Lead79=Now79-S79.Feet.Time;
        if (ApproachBallUC6879.Get()!=ControlledBall || Lead79<=0.f || Lead79>.15001f) continue;
        ++Rows79;
        Span79=FMath::Max(Span79,Lead79);
        const bool bSame79=S79.Serial==ControlledBall->GetTargetKickLaunchSerial() &&
            S79.Charged==ControlledBall->GetChargedLaunchCountUC6861();
        const FVector From79=S79.Body.GetLocation();
        const FVector Travel79=Body79-From79;
        const FVector Local79=S79.Body.InverseTransformPosition(S79.Center);
        const auto Gap79=[&](const FVector* Bones79,const FVector& Ball79,const FVector& Delta79)
        {
            return SoccerTurnPlanner3422::SegmentDistance(Ball79,
                S79.Body.TransformPosition(Bones79[0])+Delta79,
                S79.Body.TransformPosition(Bones79[1])+Delta79)-Radius79;
        };
        const float L79=Gap79(S79.Feet.P,S79.Center,FVector::ZeroVector);
        const float R79=Gap79(S79.Feet.P+2,S79.Center,FVector::ZeroVector);
        const FVector Drift79=S79.Center+S79.BallVelocity*Lead79;
        SOCCER_TRACE_EVENT83(this,0,INDEX_NONE,TEXT("HUMAN_UC6879_APPROACH"),
            FString::Printf(TEXT("attempt=%u src=%llu leadMs=%.3f same=%d rev=%d pos=%s yaw=%.2f vel=%s ball=%s bv=%s local=%s L=%.3f R=%.3f footL=%s toeL=%s footR=%s toeR=%s travel=%s playerErr=%.2f ballErr=%.2f"),
            Id79,static_cast<unsigned long long>(S79.Frame),Lead79*1000.f,int32(bSame79),S79.Revision,
            *From79.ToString(),S79.Body.Rotator().Yaw,*S79.Velocity.ToString(),*S79.Center.ToString(),
            *S79.BallVelocity.ToString(),*Local79.ToString(),L79,R79,*S79.Feet.P[0].ToString(),
            *S79.Feet.P[1].ToString(),*S79.Feet.P[2].ToString(),*S79.Feet.P[3].ToString(),
            *Travel79.ToString(),FVector::Dist2D(From79+S79.Velocity*Lead79,Body79),FVector::Dist2D(Drift79,At79)));
        // Short local gait extrapolation. Use actual arm transform to isolate
        // bone prediction error from heading and movement errors.
        if (bSame79 && bLive79 && I79>0 && Lead79<=.05001f)
        {
            const auto& Prev79=ApproachUC6879[I79-1];
            const float Dt79=S79.Feet.Time-Prev79.Feet.Time;
            if (Prev79.Frame+1==S79.Frame && Dt79>.001f && Dt79<=.060f &&
                Now79-Prev79.Feet.Time<=.15001f && Prev79.Serial==S79.Serial && Prev79.Charged==S79.Charged)
            {
                FVector Pred79[4];
                float Err79[2]={};
                for (int32 B79=0;B79<4;++B79)
                {
                    const FVector LocalPred79=S79.Feet.P[B79]+(S79.Feet.P[B79]-Prev79.Feet.P[B79])*(Lead79/Dt79);
                    Err79[B79/2]=FMath::Max(Err79[B79/2],FVector::Dist(LocalPred79,Armed79.P[B79]));
                    Pred79[B79]=GetActorTransform().TransformPosition(LocalPred79);
                }
                SOCCER_TRACE_EVENT83(this,0,INDEX_NONE,TEXT("HUMAN_UC6879_GAIT"),
                    FString::Printf(TEXT("attempt=%u src=%llu leadMs=%.3f dt=%.6f predL=%s toeL=%s predR=%s toeR=%s errL=%.3f errR=%.3f"),
                    Id79,static_cast<unsigned long long>(S79.Frame),Lead79*1000.f,Dt79,*Pred79[0].ToString(),
                    *Pred79[1].ToString(),*Pred79[2].ToString(),*Pred79[3].ToString(),Err79[0],Err79[1]));
            }
        }
        if (!bSame79 || !Profile79 || !(Rate79>0.f)) continue;
        const auto Pose79=SoccerShotPoseUC685::Predict(Profile79,Lead79*Rate79);
        if (!Pose79.bValid) continue;
        const bool bHigh79=Family79==2?(Pose79.Count>=6 && Pose79.Spread<=2.f):Pose79.IsHigh();
        if (bHigh79) ++Trusted79;
        // First sampled displacement along the actual path chord giving a
        // gap <=10 cm AND normal geometric alignment. -1 means none found.
        float Need79=-1.f;
        int32 Mask79=0;
        float G79[3][2]={};
        for (int32 J79=0;J79<=20;++J79)
        {
            const FVector D79=Travel79*(float(J79)/20.f);
            const bool bZone79=IsFreeShotContactAtPose6AO5(At79,From79+D79,Target79,0.f);
            const float Kick79=Gap79(Pose79.Feet+2*Leg79,At79,D79);
            if (Need79<0.f && bZone79 && Kick79<=10.f) Need79=D79.Size2D();
            if (J79%10!=0) continue;
            const int32 K79=J79/10;
            if (bZone79) Mask79|=1<<K79;
            G79[K79][Leg79]=Kick79;
            G79[K79][1-Leg79]=Gap79(Pose79.Feet+2*(1-Leg79),At79,D79);
        }
        SOCCER_TRACE_EVENT83(this,0,INDEX_NONE,TEXT("HUMAN_UC6879_EARLY"),
            FString::Printf(TEXT("attempt=%u src=%llu leadMs=%.3f high=%d n=%d spread=%.3f zoneMask=%d needXY=%.3f stopL=%.3f stopR=%.3f halfL=%.3f halfR=%.3f fullL=%.3f fullR=%.3f"),
            Id79,static_cast<unsigned long long>(S79.Frame),Lead79*1000.f,int32(bHigh79),Pose79.Count,
            Pose79.Spread,Mask79,Need79,G79[0][0],G79[0][1],G79[1][0],G79[1][1],G79[2][0],G79[2][1]));
    }
    SOCCER_TRACE_EVENT83(this,0,INDEX_NONE,TEXT("HUMAN_UC6879_ARM"),
        FString::Printf(TEXT("attempt=%u clip=%s leg=%d samples=%d spanMs=%.3f trusted=%d rev=%d pos=%s ball=%s target=%s"),
        Id79,*GetNameSafe(Clip79),Leg79,Rows79,Span79*1000.f,Trusted79,ControlledBall->GetTrajectoryRevision(),
        *Body79.ToString(),*At79.ToString(),*Target79.ToString()));
}

// Editor-only snapshot before PlayAnimMontage. The two clips share the same
// stopped body, ball trajectory and play rate. Never feed this back into selection.
void AThirdPersonCppCharacter::AuditLegsUC68783(const FShotForecastUC683& Scan83,
    UAnimMontage* Selected83,float PlayRate83,bool bPath83,const FVector& AimTarget83)
{
    UAnimMontage* Pairs83[][2]={
        {StandLeftLegSidePassMontage,StandRightLegSidePassMontage},
        {RunningLeftLegSidePassMontage,RunningRightLegSidePassMontage},
        {StandLeftLegPassMontage,StandRightLegPassMontage},
        {RunningLeftLegPassMontage,RunningRightLegPassMontage},
        {StrikeLeftLegForwardJogMontage,StrikeRightLegForwardJogMontage}
    };
    int32 Family83=INDEX_NONE,Chosen83=INDEX_NONE;
    for (int32 I83=0;I83<5;++I83)
        for (int32 J83=0;J83<2;++J83)
            if (Selected83 && Pairs83[I83][J83]==Selected83)
            {
                if (Family83!=INDEX_NONE) return; // Ambiguous Blueprint bindings.
                Family83=I83;
                Chosen83=J83;
            }
    if (Family83==INDEX_NONE) return;
    if (CVarApproachUC6879.GetValueOnGameThread() && LiveAuditUC684())
        AuditApproachUC6879(Selected83,Family83,Chosen83,PlayRate83*Selected83->RateScale,AimTarget83);
    const uint32 Attempt83=ShotAuditUC683.Attempt;
    const FVector Ball83=ControlledBall->GetActorLocation();
    const float Radius83=ControlledBall->GetBallRadiusCm();
    const FTransform Body83=GetActorTransform();
    const FVector Aim83=(AimTarget83-Ball83).GetSafeNormal2D();
    const FVector Face83=GetActorForwardVector().GetSafeNormal2D();
    const float Angle83=Aim83.IsNearlyZero()?-999.f:FMath::RadiansToDegrees(FMath::Atan2(
        FVector::CrossProduct(Face83,Aim83).Z,FVector::DotProduct(Face83,Aim83)));
    FFeetUC684 Live83;
    const bool bLive83=CaptureFeetUC684(Live83);
    const auto Gap83=[&](const FVector* Points83,const FVector& Center83)
    {
        return SoccerTurnPlanner3422::SegmentDistance(Center83,Body83.TransformPosition(Points83[0]),
            Body83.TransformPosition(Points83[1]))-Radius83;
    };
    // Angle eligibility only. A same-side montage need not use the outside of the boot.
    const int32 Outside85=FMath::Abs(Angle83)<=45.f && Angle83!=0.f?(Angle83<0.f?0:1):INDEX_NONE;
    SOCCER_TRACE_EVENT83(this,0,INDEX_NONE,TEXT("HUMAN_UC68783_PAIR"),
        FString::Printf(TEXT("attempt=%u scan=%u selected=%s other=%s foot=%s angleDeg=%.2f outsideLeg=%d rate=%.4f path=%d ballLocal=%s liveL=%.3f liveR=%.3f"),
        Attempt83,Scan83.Id,*GetNameSafe(Selected83),*GetNameSafe(Pairs83[Family83][1-Chosen83]),
        Chosen83?TEXT("R"):TEXT("L"),Angle83,Outside85,PlayRate83,int32(bPath83),*Body83.InverseTransformPosition(Ball83).ToString(),
        bLive83?Gap83(Live83.P,Ball83):-999.f,bLive83?Gap83(Live83.P+2,Ball83):-999.f));

    for (int32 Leg83=0;Leg83<2;++Leg83)
    {
        UAnimMontage* Clip83=Pairs83[Family83][Leg83];
        const bool bClip83=IsValid(Clip83);
        const float Rate83=bClip83?PlayRate83*Clip83->RateScale:0.f;
        const float Blend83=bClip83?Clip83->BlendIn.GetBlendTime():0.f;
        const bool bFront83=Family83==2;
        const auto* Profile83=!bClip83 || Family83==4?nullptr:(bFront83?
            FrontProfileUC6877(Clip83,Blend83,Rate83):ProfileUC685(Clip83,Blend83,Rate83));
        int32 BestMs83=-1,FirstMs83=-1,Valid83=0,Trusted83=0,Count83=0;
        float BestGap83=-999.f,Support83=-999.f,Spread83=-1.f,Shift83=-1.f;
        bool bTrustedBest83=false,bGeometry83=false;
        const TCHAR* Status83=!bClip83?TEXT("NO_CLIP"):!Profile83?TEXT("NO_PROFILE"):
            !bPath83?TEXT("NO_PATH"):TEXT("NO_SAMPLE");
        // 0 ms is the measured common pose in PAIR. Calibrated knots begin at 15 ms.
        for (int32 Ms83=15;Profile83 && bPath83 && Ms83<=120;Ms83+=5)
        {
            const float T83=float(Ms83)/1000.f;
            FVector Center83;
            if (T83*Rate83>=Clip83->GetPlayLength() ||
                !SamplePathUC683(Scan83.Path,T83,Center83) || Center83.ContainsNaN()) break;
            const auto Pose83=SoccerShotPoseUC685::Predict(Profile83,T83*Rate83);
            if (!Pose83.bValid) continue;
            const bool bTrusted83=bFront83?(Pose83.Count>=6 && Pose83.Spread<=2.f):Pose83.IsHigh();
            const FVector* Kick83=Pose83.Feet+2*Leg83;
            const FVector* Other83=Pose83.Feet+2*(1-Leg83);
            const float K83=Gap83(Kick83,Center83),S83=Gap83(Other83,Center83);
            if (!FMath::IsFinite(K83) || !FMath::IsFinite(S83)) continue;
            ++Valid83;
            if (bTrusted83) ++Trusted83;
            const float Height83=Center83.Z-Scan83.Player.Z+GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
            const bool bOK83=Height83>=HumanFootContactMinimumHeight && Height83<=HumanFootContactMaximumHeight &&
                IsFreeShotContactAtPose6AO5(Center83,Scan83.Player,AimTarget83,0.f);
            if (FirstMs83<0 && bOK83 && bTrusted83 && K83<=10.f) FirstMs83=Ms83;
            if (Ms83%20==0)
            {
                SOCCER_TRACE_EVENT83(this,0,INDEX_NONE,TEXT("HUMAN_UC68783_POSE"),
                    FString::Printf(TEXT("attempt=%u scan=%u leg=%d ms=%d ball=%s left=%s toeL=%s right=%s toeR=%s kick=%.3f support=%.3f trusted=%d geometry=%d"),
                    Attempt83,Scan83.Id,Leg83,Ms83,*Center83.ToString(),
                    *Body83.TransformPosition(Pose83.Feet[0]).ToString(),*Body83.TransformPosition(Pose83.Feet[1]).ToString(),
                    *Body83.TransformPosition(Pose83.Feet[2]).ToString(),*Body83.TransformPosition(Pose83.Feet[3]).ToString(),
                    K83,S83,int32(bTrusted83),int32(bOK83)));
            }
            // First intersection wins. Deeper penetration is not better.
            if (BestMs83>=0 && FMath::Max(0.f,K83)>=FMath::Max(0.f,BestGap83)) continue;
            BestMs83=Ms83; BestGap83=K83; Support83=S83;
            Count83=Pose83.Count; Spread83=Pose83.Spread; Status83=Pose83.Status;
            bTrustedBest83=bTrusted83; bGeometry83=bOK83;
            // Horizontal translation to touch with this nearest segment point,
            // keeping height and orientation fixed. Not a movement order.
            const FVector A83=Body83.TransformPosition(Kick83[0]);
            const FVector D83=Body83.TransformPosition(Kick83[1])-A83;
            const float U83=FMath::Clamp(FVector::DotProduct(Center83-A83,D83)/
                FMath::Max(D83.SizeSquared(),.000001f),0.f,1.f);
            const FVector Offset83=Center83-(A83+D83*U83);
            const float Reach83=Radius83*Radius83-Offset83.Z*Offset83.Z;
            Shift83=Reach83<0.f?-1.f:FMath::Max(0.f,Offset83.Size2D()-FMath::Sqrt(Reach83));
        }
        SOCCER_TRACE_EVENT83(this,0,INDEX_NONE,TEXT("HUMAN_UC68783_BEST"),
            FString::Printf(TEXT("attempt=%u scan=%u clip=%s leg=%d selected=%d valid=%d reliable=%d bestMs=%d gap=%.3f support=%.3f first10Ms=%d shiftXY=%.3f quality=%s trusted=%d n=%d spread=%.3f geometry=%d"),
            Attempt83,Scan83.Id,*GetNameSafe(Clip83),Leg83,int32(Leg83==Chosen83),Valid83,Trusted83,
            BestMs83,BestGap83,Support83,FirstMs83,Shift83,Status83,int32(bTrustedBest83),Count83,Spread83,int32(bGeometry83)));
    }
}

namespace
{
    TAutoConsoleVariable<int32> CVarPoseUC763(TEXT("Soccer.UC763.Mode"),0,
        TEXT("Stationary shot inverse geometry in editor. 0 off, 1 trace, 2 trace and ghost."));
    TAutoConsoleVariable<int32> CVarGhostUC763(TEXT("Soccer.UC763.Profile"),0,
        TEXT("Ghost only. 0 automatic, 1/2 running pass L/R, 3/4 side L/R, 5/6 strike L/R."));
}

// Stage 0 = approach, 1 = committed animation, 2 = immediately before impulse.
// No change to movement, timers, possession, animation or ball state.
void AThirdPersonCppCharacter::PreviewInverseUC763(int32 Stage763,UAnimMontage* Clip763,const FVector& Aim763)
{
    const int32 Mode763=CVarPoseUC763.GetValueOnGameThread();
    if (Mode763<=0 || !GetWorld() || !IsValid(ControlledBall) || !GetCapsuleComponent()) return;
    const bool Trace763=SoccerTraceBridge83::Active();
    if (!Trace763 && Mode763<2) return;
    const FVector Body763=GetActorLocation();
    const FVector Ball763=ControlledBall->GetActorLocation();
    const float Radius763=ControlledBall->GetBallRadiusCm();
    const float Half763=GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
    const float Height763=Ball763.Z-Body763.Z+Half763;
    const float Speed763=ControlledBall->GetBallPhysicsVelocity().Size();
    if (!SoccerInverseUC763::Stationary(Speed763,Height763,Radius763) ||
        Ball763.ContainsNaN() || Body763.ContainsNaN() || Aim763.ContainsNaN())
    {
        if (Stage763==2 && Trace763 && InverseId763==Contact7612.Id && InverseId763!=0)
            SOCCER_TRACE_EVENT83(this,0,Contact7612.Instance,TEXT("HUMAN_UC763_MOVED"),
                FString::Printf(TEXT("id=%u chargeId=%u speed=%.2f height=%.2f"),
                    Contact7612.Id,Contact7612.Charge,Speed763,Height763));
        return;
    }
    const float Now763=GetWorld()->GetTimeSeconds();
    if (Stage763==0)
    {
        if (LastCharge763==Charge7612 && Now763>=LastScan763 && Now763-LastScan763<.08f) return;
        LastScan763=Now763;
        LastCharge763=Charge7612;
        float Unused763=0.f;
        Clip763=SelectKickMontageForPose6AO5(Aim763,Ball763,GetActorForwardVector(),
            GetVelocity().Size2D()>=RunningKickMinSpeed,Unused763);
    }
    UAnimMontage* const Clips763[]={RunningLeftLegPassMontage,RunningRightLegPassMontage,
        RunningLeftLegSidePassMontage,RunningRightLegSidePassMontage,
        StrikeLeftLegForwardJogMontage,StrikeRightLegForwardJogMontage};
    int32 Selected763=INDEX_NONE;
    for (int32 I763=0;I763<6;++I763)
        if (IsValid(Clip763) && Clip763==Clips763[I763])
        {
            if (Selected763!=INDEX_NONE) return;
            Selected763=I763;
        }
    const int32 Forced763=CVarGhostUC763.GetValueOnGameThread();
    const int32 Draw763=Forced763>=1 && Forced763<=6?Forced763-1:Selected763;
    const uint32 Id763=Stage763>0 && Contact7612.Clip.Get()==Clip763 &&
        Contact7612.Ball.Get()==ControlledBall?Contact7612.Id:0u;
    const uint32 Charge763=Id763?Contact7612.Charge:Charge7612;
    const int32 Instance763=Id763?Contact7612.Instance:INDEX_NONE;
    if (Stage763==1)
    {
        InverseId763=Id763;
        InverseBall763=Ball763;
    }
    const float Yaw763=GetActorRotation().Yaw;
    const float Ground763=Ball763.Z-Radius763;
    const TCHAR* Phase763=Stage763==0?TEXT("APPROACH"):Stage763==1?TEXT("COMMIT"):TEXT("IMPACT");
    for (int32 I763=0;I763<6;++I763)
    {
        if (Stage763!=1 && I763!=Selected763 && !(Mode763>=2 && I763==Draw763)) continue;
        const auto& P763=SoccerInverseUC763::Profiles[I763];
        SoccerInverseUC763::FSolution S763{};
        if (!SoccerInverseUC763::Solve(I763,{Ball763.X,Ball763.Y},{Aim763.X,Aim763.Y},
            {Body763.X,Body763.Y},Yaw763,S763)) return;
        const bool Match763=IsValid(Clips763[I763]) &&
            Clips763[I763]->GetName().Equals(ANSI_TO_TCHAR(P763.Asset),ESearchCase::IgnoreCase);
        const FVector Center763(S763.Center.X,S763.Center.Y,Ground763+Half763);
        const FVector Foot763(S763.Foot.X,S763.Foot.Y,Ground763+P763.FootZ);
        const FVector Support763(S763.Support.X,S763.Support.Y,Ground763+P763.SupportZ);
        const FVector Face763=FRotator(0.f,S763.Yaw,0.f).Vector();
        const FVector Exit763=FRotator(0.f,S763.ExitYaw,0.f).Vector();
        if (Trace763)
        {
            SOCCER_TRACE_EVENT83(this,0,Instance763,TEXT("HUMAN_UC763_POSE"),
                FString::Printf(TEXT("phase=%s id=%u chargeId=%u profile=%d selected=%d match=%d clip=%s center=%.2f/%.2f yaw=%.2f turn=%.2f travel=%.2f exit=%.2f foot=%.2f/%.2f support=%.2f/%.2f ball=%.2f/%.2f ms=%d"),
                Phase763,Id763,Charge763,I763+1,int(I763==Selected763),int(Match763),*GetNameSafe(Clip763),
                S763.Center.X,S763.Center.Y,S763.Yaw,S763.Turn,S763.Travel,S763.ExitYaw,
                Foot763.X,Foot763.Y,Support763.X,Support763.Y,Ball763.X,Ball763.Y,P763.ContactMs));
            if (Stage763==2 && I763==Selected763 && Id763 && Id763==InverseId763)
            {
                FFeetUC684 Feet763;
                const bool Has763=CaptureFeetUC684(Feet763);
                const auto Error763=[&](int32 Leg763,const FVector& Ideal763)->float
                {
                    if (!Has763) return -1.f;
                    const FVector Local763=(Feet763.P[Leg763*2]+Feet763.P[Leg763*2+1])*.5f;
                    return FVector::Dist(GetActorTransform().TransformPosition(Local763),Ideal763);
                };
                UAnimInstance* Anim763=GetMesh()?GetMesh()->GetAnimInstance():nullptr;
                auto* Inst763=Anim763?Anim763->GetActiveInstanceForMontage(Clip763):nullptr;
                const float Cursor763=Inst763 && Inst763->GetInstanceID()==Instance763?
                    Anim763->Montage_GetPosition(Clip763)*1000.f:-1.f;
                SOCCER_TRACE_EVENT83(this,0,Instance763,TEXT("HUMAN_UC763_ERROR"),
                    FString::Printf(TEXT("id=%u chargeId=%u profile=%d match=%d centerCm=%.2f yawDeg=%.2f footCm=%.2f supportCm=%.2f cursorMs=%.2f targetMs=%d inWindow=%d driftCm=%.2f"),
                    Id763,Charge763,I763+1,int(Match763),S763.Travel,S763.Turn,Error763(I763%2,Foot763),
                    Error763(1-I763%2,Support763),Cursor763,P763.ContactMs,
                    int(Cursor763>=P763.BeginMs && Cursor763<=P763.EndMs),FVector::Dist(Ball763,InverseBall763)));
            }
        }
        if (Mode763<2 || Stage763==2 || I763!=Draw763 || !Match763) continue;
        const float Life763=Stage763==0?.085f:.85f;
        const FColor Cyan763(0,225,255);
        DrawDebugCapsule(GetWorld(),Center763,Half763,GetCapsuleComponent()->GetScaledCapsuleRadius(),
            FQuat::Identity,Cyan763,false,Life763,0,1.3f);
        const FVector Base763(Center763.X,Center763.Y,Ground763+5.f);
        DrawDebugDirectionalArrow(GetWorld(),Base763,Base763+Face763*85.f,16.f,Cyan763,false,Life763,0,2.f);
        DrawDebugSphere(GetWorld(),Support763,5.f,10,FColor::Green,false,Life763,0,1.6f);
        DrawDebugSphere(GetWorld(),Foot763,5.f,10,FColor(255,135,0),false,Life763,0,1.6f);
        DrawDebugDirectionalArrow(GetWorld(),Foot763,Foot763+Exit763*100.f,18.f,
            FColor(255,135,0),false,Life763,0,2.5f);
    }
}

namespace
{
    TAutoConsoleVariable<int32> CVarAuditUC7615(TEXT("Soccer.UC7615.Audit"),1,
        TEXT("Editor trace only. 0 off, 1 contact forecasts and measured foot positions."));
}

void AThirdPersonCppCharacter::AuditShotUC7615(const FVector& Target15,UAnimMontage* Selected15,
    bool Direct15,const FShotForecastUC683* Approach15)
{
    if (!SoccerTraceBridge83::Active() || !CVarAuditUC7615.GetValueOnGameThread() ||
        !GetWorld() || !GetMesh() || !GetCapsuleComponent() || !IsValid(ControlledBall)) return;
    const float Now15=GetWorld()->GetTimeSeconds();
    const FVector Here15=ControlledBall->GetActorLocation();
    const FVector Body15=GetActorLocation();
    const FVector Face15=GetActorForwardVector().GetSafeNormal2D();
    const FVector Aim15=(Target15-Here15).GetSafeNormal2D();
    const float Angle15=FMath::RadiansToDegrees(FMath::Atan2(FVector::CrossProduct(Face15,Aim15).Z,
        FVector::DotProduct(Face15,Aim15)));
    auto& Record15=ContactAudit7615;
    if (Approach15)
    {
        if (FVector::Dist2D(Here15,Body15)>230.f || (Record15.ScanCharge==Charge7612 &&
            Now15>=Record15.ScanTime && Now15-Record15.ScanTime<.050f)) return;
        Record15.ScanCharge=Charge7612;
        Record15.ScanTime=Now15;
    }
    const uint32 Id15=++Record15.Sequence;
    const float Radius15=ControlledBall->GetBallRadiusCm();
    const FVector Velocity15=(Approach15 || Direct15)?GetVelocity():FVector::ZeroVector;
    const TCHAR* Route15=Approach15?TEXT("APPROACH"):(Direct15?TEXT("DIRECT"):TEXT("MONTAGE"));
    const float Speed15=ControlledBall->GetBallPhysicsVelocity().Size2D();
    const int32 Revision15=ControlledBall->GetTrajectoryRevision();
    if (!Approach15)
    {
        const bool Repeat15=Record15.Id && Record15.Charge==Charge7612 &&
            Record15.Ball.Get()==ControlledBall && Now15>=Record15.Time;
        ASoccerCharacterBase* Touch15=IsValid(MatchManager)?MatchManager->GetLastTouchCharacter():nullptr;
        const uint32 TouchId15=IsValid(Touch15)?Touch15->GetUniqueID():0u;
        const int32 Rival15=IsValid(Touch15)?int32(Touch15->GetTeam()!=GetTeam()):-1;
        SOCCER_TRACE_EVENT83(this,0,INDEX_NONE,TEXT("HUMAN_UC7615_CONTEXT"),
            FString::Printf(TEXT("id=%u chargeId=%u previous=%u retry=%d dtMs=%.2f touch=%s rival=%d changed=%d revision=%d serial=%u"),
            Id15,Charge7612,Repeat15?Record15.Id:0u,int(bRetriedRunning7613),
            Repeat15?(Now15-Record15.Time)*1000.f:-1.f,*GetNameSafe(Touch15),Rival15,
            Repeat15?int(Record15.Touch!=TouchId15):-1,Revision15,ControlledBall->GetTargetKickLaunchSerial()));
        Record15.Id=Id15;
        Record15.Charge=Charge7612;
        Record15.Time=Now15;
        Record15.Touch=TouchId15;
        Record15.Ball=ControlledBall;
        Record15.Start=Here15;
        Record15.Clip.Reset();
        Record15.Instance=INDEX_NONE;
        Record15.Path.Reset();
        if (!ControlledBall->BuildDiagnosticTrajectory34224(.20f,.01f,Record15.Path))
            Record15.Path.Reset();
    }
    const auto& Path15=Approach15?Approach15->Path:Record15.Path;
    const FTransform X15=GetActorTransform();
    FFeetUC684 Live15;
    const bool HasLive15=CaptureFeetUC684(Live15);
    const FFeetUC684 Drift15=FootDriftUC684();
    const auto Gap15=[&](const FVector* P15,const FVector& Relative15)
    {
        return SoccerTurnPlanner3422::SegmentDistance(Relative15,X15.TransformPosition(P15[0]),
            X15.TransformPosition(P15[1]))-Radius15;
    };
    SOCCER_TRACE_EVENT83(this,0,INDEX_NONE,TEXT("HUMAN_UC7615_SCAN"),
        FString::Printf(TEXT("id=%u chargeId=%u order=%u route=%s clip=%s angle=%.2f speed=%.2f bodySpeed=%.2f path=%d left=%.2f right=%.2f"),
        Id15,Charge7612,OrderUC741,Route15,*GetNameSafe(Selected15),Angle15,Speed15,Velocity15.Size2D(),
        Path15.Num(),HasLive15?Gap15(Live15.P,Here15):-999.f,HasLive15?Gap15(Live15.P+2,Here15):-999.f));
    // Precompute each ball point once. The approach model keeps horizontal
    // velocity and yaw. A committed montage uses the stopped body.
    FVector Centers15[19];
    bool Geometry15[19]={};
    int32 Last15=0;
    for (int32 I15=0;I15<=18;++I15)
    {
        FVector Ball15=Here15;
        const float T15=.01f*I15;
        if (I15 && (Path15.Num()==0 || !SamplePathUC683(Path15,T15,Ball15) || Ball15.ContainsNaN())) break;
        const FVector Move15(Velocity15.X*T15,Velocity15.Y*T15,0.f);
        Centers15[I15]=Ball15-Move15;
        const float Z15=Ball15.Z-Body15.Z+GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
        Geometry15[I15]=Z15>=HumanFootContactMinimumHeight && Z15<=HumanFootContactMaximumHeight &&
            FVector::DotProduct(Face15,Centers15[I15]-Body15)>=-ChargedKickAlignedRearTolerance &&
            IsFreeShotContactAtPose6AO5(Ball15,Body15+Move15,Target15,0.f);
        Last15=I15;
    }
    UAnimMontage* Clips15[][2]={
        {StandLeftLegPassMontage,StandRightLegPassMontage},
        {StandLeftLegSidePassMontage,StandRightLegSidePassMontage},
        {RunningLeftLegPassMontage,RunningRightLegPassMontage},
        {RunningLeftLegSidePassMontage,RunningRightLegSidePassMontage},
        {StrikeLeftLegForwardJogMontage,StrikeRightLegForwardJogMontage}};
    const bool Run15=Approach15?Velocity15.Size2D()>=RunningKickMinSpeed:
        (Selected15 && (Selected15==RunningLeftLegPassMontage || Selected15==RunningRightLegPassMontage ||
          Selected15==RunningLeftLegSidePassMontage || (Selected15==RunningRightLegSidePassMontage) ||
          ((Selected15==StrikeLeftLegForwardJogMontage || Selected15==StrikeRightLegForwardJogMontage) &&
           GetVelocity().Size2D()>=RunningKickMinSpeed)));
    for (int32 Family15=0;Family15<5;++Family15)
    for (int32 Leg15=0;Leg15<2;++Leg15)
    {
        UAnimMontage* Clip15=Clips15[Family15][Leg15];
        const bool Pick15=Selected15 && Clip15==Selected15;
        if (!Pick15 && (Family15==4?(Approach15 || !(Selected15 &&
            (Selected15==StrikeLeftLegForwardJogMontage || Selected15==StrikeRightLegForwardJogMontage))):
            ((Family15>=2)!=Run15))) continue;
        const bool Valid15=IsValid(Clip15) && LegUC741(Clip15)==Leg15;
        const float Rate15=Valid15?Clip15->RateScale:0.f;
        const float Blend15=Valid15?Clip15->BlendIn.GetBlendTime():0.f;
        const auto* Profile15=!Valid15 || Family15==4?nullptr:(Family15==0?
            FrontProfileUC6877(Clip15,Blend15,Rate15):ProfileUC685(Clip15,Blend15,Rate15));
        SoccerShotAuditUC7615::Window Best15,Zero15;
        for (int32 Age15=20;Valid15 && Rate15>0.f && Age15<=120;Age15+=10)
        {
            const float Sec15=.001f*Age15;
            if (Sec15*Rate15>=Clip15->GetPlayLength()) break;
            FVector Feet15[4];
            int32 Quality15=0;
            if (Profile15)
            {
                const auto Pose15=SoccerShotPoseUC685::Predict(Profile15,Sec15*Rate15);
                if (!Pose15.bValid) continue;
                Quality15=(Family15==0?(Pose15.Count>=6 && Pose15.Spread<=2.f):Pose15.IsHigh())?3:2;
                for (int32 J15=0;J15<4;++J15) Feet15[J15]=Pose15.Feet[J15];
            }
            else
            {
                // Raw fallback only at commit. Never classify it as calibrated.
                if (Approach15 || !HasLive15 || Age15%20 || Clip15->HasRootMotion()) continue;
                FVector Raw15[4];
                if (!SoccerTurnGeometry3421::SampleContactLocal(this,GetMesh(),Clip15,Sec15*Rate15,Raw15)) continue;
                const float W15=WeightUC684(Clip15,Sec15,Blend15);
                for (int32 J15=0;J15<4;++J15)
                    Feet15[J15]=MixPointUC684(Live15.P[J15],Drift15.P[J15],Raw15[J15],Sec15,W15);
                Quality15=1;
            }
            for (int32 Index15=0;Index15<=Last15;++Index15)
            {
                const int32 Hit15=Index15*10,Start15=Hit15-Age15;
                if (Start15<(Approach15?0:-120) || Start15>(Approach15?100:60)) continue;
                const float K15=Gap15(Feet15+2*Leg15,Centers15[Index15]);
                const float S15=Gap15(Feet15+2*(1-Leg15),Centers15[Index15]);
                Best15.Add(Hit15,Start15,K15,S15,Quality15,Geometry15[Index15]);
                if (Start15==0) Zero15.Add(Hit15,0,K15,S15,Quality15,Geometry15[Index15]);
            }
        }
        SOCCER_TRACE_EVENT83(this,0,INDEX_NONE,TEXT("HUMAN_UC7615_OPTION"),
            FString::Printf(TEXT("id=%u family=%d leg=%d clip=%s selected=%d samples=%d eligible=%d q=%d startMs=%d hitMs=%d gap=%.3f support=%.3f contact=%d nowHitMs=%d nowGap=%.3f nowQ=%d"),
            Id15,Family15,Leg15,*GetNameSafe(Clip15),int(Pick15),Best15.Samples,Best15.Eligible,
            Best15.Quality,Best15.Start,Best15.Hit,Best15.Gap,Best15.Support,int(Best15.Contact()),
            Zero15.Hit,Zero15.Gap,Zero15.Quality));
    }
}

void AThirdPersonCppCharacter::BindShotUC7615(UAnimMontage* Played15)
{
    auto& R15=ContactAudit7615;
    if (!R15.Id || !SoccerTraceBridge83::Active() || !IsValid(Played15) || !GetWorld() ||
        R15.Charge!=Charge7612 || R15.Time!=GetWorld()->GetTimeSeconds() || !GetMesh()) return;
    UAnimInstance* Anim15=GetMesh()->GetAnimInstance();
    auto* Inst15=Anim15?Anim15->GetActiveInstanceForMontage(Played15):nullptr;
    if (!Inst15) return;
    R15.Clip=Played15;
    R15.Instance=Inst15->GetInstanceID();
    SOCCER_TRACE_EVENT83(this,0,R15.Instance,TEXT("HUMAN_UC7615_BIND"),
        FString::Printf(TEXT("id=%u chargeId=%u clip=%s cursor=%.4f"),R15.Id,R15.Charge,*GetNameSafe(Played15),
            Anim15->Montage_GetPosition(Played15)));
}

void AThirdPersonCppCharacter::ObserveShotUC7615()
{
    auto& R15=ContactAudit7615;
    if (R15.Instance==INDEX_NONE) return;
    const float Age15=GetWorld()->GetTimeSeconds()-R15.Time;
    UAnimMontage* Clip15=R15.Clip.Get();
    UAnimInstance* Anim15=GetMesh()?GetMesh()->GetAnimInstance():nullptr;
    auto* Inst15=Anim15 && Clip15?Anim15->GetActiveInstanceForMontage(Clip15):nullptr;
    ASoccerBall* B15=R15.Ball.Get();
    const int32 Leg15=LegUC741(Clip15);
    if (!B15 || !Inst15 || Inst15->GetInstanceID()!=R15.Instance || Leg15<0 || Age15<0.f || Age15>.18f ||
        !SoccerTraceBridge83::Active() || !CVarAuditUC7615.GetValueOnGameThread())
    {
        R15.Instance=INDEX_NONE;
        return;
    }
    FFeetUC684 Points15;
    if (!CaptureFeetUC684(Points15)) return;
    const FTransform Body15=GetActorTransform();
    const FVector A15=Body15.TransformPosition(Points15.P[2*Leg15]);
    const FVector T15=Body15.TransformPosition(Points15.P[2*Leg15+1]);
    FVector Ref15=R15.Start;
    const bool Known15=Age15==0.f || (R15.Path.Num()>0 && SamplePathUC683(R15.Path,Age15,Ref15));
    const float Live15=SoccerTurnPlanner3422::SegmentDistance(B15->GetActorLocation(),A15,T15)-B15->GetBallRadiusCm();
    const float Gap15=Known15?SoccerTurnPlanner3422::SegmentDistance(Ref15,A15,T15)-B15->GetBallRadiusCm():-999.f;
    SOCCER_TRACE_EVENT83(this,0,R15.Instance,TEXT("HUMAN_UC7615_OBS"),
        FString::Printf(TEXT("id=%u leg=%d ageMs=%.2f cursor=%.4f weight=%.3f liveGap=%.3f refValid=%d refGap=%.3f"),
        R15.Id,Leg15,Age15*1000.f,Anim15->Montage_GetPosition(Clip15),Inst15->GetWeight(),Live15,int(Known15),Gap15));
}

void AThirdPersonCppCharacter::ScanShotUC683(const FVector& Target683,UAnimMontage* Actual683,bool bArm683,bool bReady683,float ArmRate83)
{
    auto& A683=ShotAuditUC683;
    if (!CVarShotAuditUC683.GetValueOnGameThread() || !SoccerTraceBridge83::Active() ||
        !GetWorld() || !IsValid(ControlledBall) || !GetMesh() || !GetCapsuleComponent())
    {
        A683=FShotAuditUC683();
        return;
    }
    const float Now683=GetWorld()->GetTimeSeconds();
    if (A683.Ball.Get()!=ControlledBall || A683.Arm>=0.f || Now683<A683.Last ||
        Now683-A683.Last>.30f || !A683.Target.Equals(Target683,.5f))
    {
        A683=FShotAuditUC683();
        A683.Ball=ControlledBall;
        A683.Target=Target683;
        A683.Attempt=++ShotSeqUC683;
    }
    if (!bArm683 && Now683-A683.Last<.030f) return;
    A683.Last=Now683;
    if (bArm683)
    {
        A683.Arm=Now683;
        A683.Montage=Actual683;
        if (Actual683 && LeadAuditUC687())
        {
            VerifyLeadUC687(Now683,Actual683,false);
            if (CVarLeadAuditUC6871.GetValueOnGameThread()) VerifyLeadUC687(Now683,Actual683,true);
        }
        if (TraceWindowUC6872())
        {
            WindowUC6872=FWindowUC6872();
            WindowUC6872.Ball=ControlledBall;
            WindowUC6872.Clip=Actual683;
            WindowUC6872.Aim=Target683;
            WindowUC6872.Attempt=A683.Attempt;
            WindowUC6872.Start=Now683;
            WatchShotUC6872(true);
            MarkShotUC6872(TEXT("ARM"),TEXT("BEFORE_PLAY"));
        }
        CheckShotUC683(false);
    }
    for (int32 I683=A683.Forecasts.Num()-1;I683>=0;--I683)
        if (Now683-A683.Forecasts[I683].Time>.2401f) A683.Forecasts.RemoveAtSwap(I683,1,false);
    FShotForecastUC683 F683;
    F683.Id=++ScanSeqUC683;
    F683.Time=Now683;
    F683.Serial=ControlledBall->GetTargetKickLaunchSerial();
    F683.Player=GetActorLocation();
    F683.Velocity=bArm683?FVector::ZeroVector:GetVelocity();
    F683.Velocity.Z=0.f;
    const FVector Forward683=GetActorForwardVector().GetSafeNormal2D();
    const float Radius683=ControlledBall->GetBallRadiusCm();
    const float Ground683=F683.Player.Z-GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
    const bool bPath683=ControlledBall->BuildDiagnosticTrajectory34224(.26f,.02f,F683.Path);
    if (!bArm683 && bPath683 && UsePowerVisualUC7614())
        AuditShotUC7615(Target683,nullptr,false,&F683);
    if (bArm683 && IsValid(Actual683) && CVarWindowAuditUC68784.GetValueOnGameThread())
        AuditWindowUC68784(F683,Actual683,ArmRate83,bPath683,Target683);
    if (bArm683 && IsValid(Actual683) && CVarLegAuditUC68783.GetValueOnGameThread())
        AuditLegsUC68783(F683,Actual683,ArmRate83,bPath683,Target683);
    const double Wall683=FPlatformTime::Seconds();
    const bool bPredict685=CVarPoseAuditUC685.GetValueOnGameThread()!=0 &&
        CVarBlendAuditUC684.GetValueOnGameThread()!=0;
    struct FChoice685 : FChoiceUC683
    {
        int32 Calibrated=0, Count=0;
        float Spread=-1.f;
        const TCHAR* Quality=TEXT("NONE");
        bool bUsed=false;
    };
    // A real early start must be eligible now, not after a hypothetical delay.
    const bool bScan687=!bArm683 && LeadAuditUC687() && bReady683 &&
        F683.Velocity.Size2D()>=RunningKickMinSpeed && !CanExecuteImmediateChargedFootShot6AO54();
    FChoice685 Lead687;
    FChoice685 Choices685[2];
    FChoiceUC683 Mixed684[2];
    FFeetUC684 Base684;
    const bool bMix684=CVarBlendAuditUC684.GetValueOnGameThread()!=0 && CaptureFeetUC684(Base684);
    if (bArm683) StartPoseUC684=Base684;
    const FFeetUC684 Drift684=FootDriftUC684();
    FChoiceUC683 Choices683[2];
    struct FPose683
    {
        UAnimMontage* Clip=nullptr;
        SoccerShotPoseUC685::FEstimate Predicted[6];
        FVector Local[6][4];
        bool Valid[6]={};
    };
    TArray<FPose683> Cache683;
    int32 Count683=0,Missing683=0,Rejected683=0;
    // 0..120 ms until montage start, then 20..120 ms of the authored animation.
    // Current kick selection uses rate 1 for immediate charged shots.
    for (int32 S683=0;bPath683 && S683<=(bArm683?0:6);++S683)
    {
        const float Start683=S683*.02f;
        FVector AtStart683;
        if (!SamplePathUC683(F683.Path,Start683,AtStart683)) break;
        float DummySpeed683=0.f;
        UAnimMontage* Clip683=bArm683?Actual683:SelectKickMontageForPose6AO5(Target683,AtStart683,
            Forward683,F683.Velocity.Size2D()>=RunningKickMinSpeed,DummySpeed683);
        if (!IsValid(Clip683) || Clip683->RateScale<=0.f) continue;
        int32 C683=Cache683.IndexOfByPredicate([Clip683](const FPose683& E683){return E683.Clip==Clip683;});
        if (C683==INDEX_NONE)
        {
            C683=Cache683.AddDefaulted();
            auto& E683=Cache683[C683];
            const auto* Profile685=bPredict685?ProfileUC685(Clip683,Clip683->BlendIn.GetBlendTime(),Clip683->RateScale):nullptr;
            E683.Clip=Clip683;
            for (int32 J683=0;J683<6;++J683)
            {
                if (bPredict685) E683.Predicted[J683]=SoccerShotPoseUC685::Predict(Profile685,(J683+1)*.02f);
                const float Cursor683=(J683+1)*.02f*Clip683->RateScale;
                E683.Valid[J683]=Cursor683<Clip683->GetPlayLength() &&
                    SoccerTurnGeometry3421::SampleContactLocal(this,GetMesh(),Clip683,Cursor683,E683.Local[J683]);
                if (!E683.Valid[J683]) ++Missing683;
            }
        }
        const auto& Pose683=Cache683[C683];
        for (int32 J683=0;J683<6;++J683)
        {
            if (!Pose683.Valid[J683]) continue;
            const float Hit683=(S683+J683+1)*.02f;
            FVector Ball683;
            if (!SamplePathUC683(F683.Path,Hit683,Ball683)) break;
            ++Count683;
            const float Height683=Ball683.Z-Ground683;
            const FVector Aim683=(Target683-Ball683).GetSafeNormal2D();
            if (Height683<HumanFootContactMinimumHeight || Height683>HumanFootContactMaximumHeight ||
                FVector::DotProduct(Forward683,Aim683)<0.f) continue;
            for (int32 Model683=0;Model683<(bArm683?1:2);++Model683)
            {
                // STOP mirrors the current stop at montage start. RUN is hypothetical.
                const FVector Player683=F683.Player+F683.Velocity*(Model683?Hit683:Start683);
                if (!IsFreeShotContactAtPose6AO5(Ball683,Player683,Target683,0.f))
                { ++Rejected683; continue; }
                FTransform X683=GetActorTransform();
                X683.SetLocation(Player683);
                const FVector* P683=Pose683.Local[J683];
                const float L683=SoccerTurnPlanner3422::SegmentDistance(Ball683,
                    X683.TransformPosition(P683[0]),X683.TransformPosition(P683[1]))-Radius683;
                const float R683=SoccerTurnPlanner3422::SegmentDistance(Ball683,
                    X683.TransformPosition(P683[2]),X683.TransformPosition(P683[3]))-Radius683;
                if (!FMath::IsFinite(L683) || !FMath::IsFinite(R683)) continue;
                if (bMix684)
                {
                    const float Weight684=WeightUC684(Clip683,Hit683-Start683,Clip683->BlendIn.GetBlendTime());
                    FVector V684[4];
                    for (int32 N684=0;N684<4;++N684)
                        V684[N684]=X683.TransformPosition(MixPointUC684(Base684.P[N684],Drift684.P[N684],
                            P683[N684],Hit683,Weight684));
                    const float L684=SoccerTurnPlanner3422::SegmentDistance(Ball683,V684[0],V684[1])-Radius683;
                    const float R684=SoccerTurnPlanner3422::SegmentDistance(Ball683,V684[2],V684[3])-Radius683;
                    auto& B684=Mixed684[Model683];
                    ++B684.Tested;
                    if (FChoiceUC683::Prefer(B684.Hit,FMath::Min(B684.Left,B684.Right),Hit683,FMath::Min(L684,R684)))
                    {
                        B684.Start=Start683; B684.Hit=Hit683; B684.Ball=Ball683; B684.Player=Player683;
                        B684.Montage=Clip683; B684.Left=L684; B684.Right=R684;
                    }
                }
                if (bPredict685)
                {
                    const auto& Pose685=Pose683.Predicted[J683];
                    auto& Best685=Choices685[Model683];
                    ++Best685.Tested;
                    float Left685=L683, Right685=R683;
                    if (Pose685.bValid)
                    {
                        ++Best685.Calibrated;
                        const FVector* Feet685=Pose685.Feet;
                        Left685=SoccerTurnPlanner3422::SegmentDistance(Ball683,X683.TransformPosition(Feet685[0]),
                            X683.TransformPosition(Feet685[1]))-Radius683;
                        Right685=SoccerTurnPlanner3422::SegmentDistance(Ball683,X683.TransformPosition(Feet685[2]),
                            X683.TransformPosition(Feet685[3]))-Radius683;
                    }
                    if (bScan687 && S683==0 && Model683==1 && Pose685.IsHigh() &&
                        FMath::IsFinite(Left685) && FMath::IsFinite(Right685) &&
                        IsFreeShotContactAtPose6AO5(Ball683,Player683,Target683,ChargedKickPredictionSafetyMargin))
                    {
                        ++Lead687.Tested;
                        if (FChoiceUC683::Prefer(Lead687.Hit,FMath::Min(Lead687.Left,Lead687.Right),
                            Hit683,FMath::Min(Left685,Right685)))
                        {
                            Lead687.Hit=Hit683; Lead687.Player=Player683; Lead687.Ball=Ball683;
                            Lead687.Montage=Clip683; Lead687.Left=Left685; Lead687.Right=Right685;
                            Lead687.Count=Pose685.Count; Lead687.Spread=Pose685.Spread;
                        }
                    }
                    if (FChoiceUC683::Prefer(Best685.Hit,FMath::Min(Best685.Left,Best685.Right),Hit683,FMath::Min(Left685,Right685)))
                    {
                        Best685.Start=Start683; Best685.Hit=Hit683; Best685.Player=Player683; Best685.Ball=Ball683;
                        Best685.Montage=Clip683; Best685.Left=Left685; Best685.Right=Right685;
                        Best685.bUsed=Pose685.bValid; Best685.Count=Pose685.Count;
                        Best685.Spread=Pose685.Spread; Best685.Quality=Pose685.Status;
                    }
                }
                auto& Pick683=Choices683[Model683];
                ++Pick683.Tested;
                if (!FChoiceUC683::Prefer(Pick683.Hit,FMath::Min(Pick683.Left,Pick683.Right),Hit683,FMath::Min(L683,R683))) continue;
                Pick683.Start=Start683;
                Pick683.Hit=Hit683;
                Pick683.Ball=Ball683;
                Pick683.Player=Player683;
                Pick683.Montage=Clip683;
                Pick683.Left=L683;
                Pick683.Right=R683;
            }
        }
    }
    SOCCER_TRACE_EVENT83(this,0,INDEX_NONE,TEXT("HUMAN_UC683_SCAN"),
        FString::Printf(TEXT("attempt=%u scan=%u phase=%s ready=%d timeS=%.6f player=%s vel=%s ball=%s ballVel=%s target=%s path=%d clips=%d missing=%d pairs=%d rejected=%d poseMs=%.4f"),
        A683.Attempt,F683.Id,bArm683?TEXT("ARM"):TEXT("CHASE"),bReady683?1:0,Now683,*F683.Player.ToString(),
        *F683.Velocity.ToString(),*ControlledBall->GetActorLocation().ToString(),*ControlledBall->GetBallPhysicsVelocity().ToString(),
        *Target683.ToString(),bPath683?1:0,Cache683.Num(),Missing683,Count683,Rejected683,(FPlatformTime::Seconds()-Wall683)*1000.0));
    for (int32 K683=0;K683<(bArm683?1:2);++K683)
    {
        const auto& Pick683=Choices683[K683];
        if (Pick683.Hit<0.f) continue;
        const TCHAR* Foot683=FMath::Abs(Pick683.Left-Pick683.Right)<1.f?TEXT("TIE"):(Pick683.Left<Pick683.Right?TEXT("L"):TEXT("R"));
        SOCCER_TRACE_EVENT83(this,0,INDEX_NONE,TEXT("HUMAN_UC683_PICK"),
            FString::Printf(TEXT("attempt=%u scan=%u model=%s tested=%d startS=%.4f hitS=%.4f clip=%s foot=%s left=%.3f right=%.3f player=%s ball=%s close=%d"),
            A683.Attempt,F683.Id,K683?TEXT("RUN"):TEXT("STOP"),Pick683.Tested,Pick683.Start,Pick683.Hit,
            *GetNameSafe(Pick683.Montage),Foot683,Pick683.Left,Pick683.Right,*Pick683.Player.ToString(),*Pick683.Ball.ToString(),
            FMath::Min(Pick683.Left,Pick683.Right)<=10.f?1:0));
    }
    for (int32 K685=0;bPredict685 && K685<(bArm683?1:2);++K685)
    {
        const auto& Best685=Choices685[K685];
        if (Best685.Hit<0.f) continue;
        SOCCER_TRACE_EVENT83(this,0,INDEX_NONE,TEXT("HUMAN_UC685_PICK"),
            FString::Printf(TEXT("attempt=%u scan=%u phase=%s model=%s tested=%d calibrated=%d startS=%.4f hitS=%.4f clip=%s source=%s quality=%s n=%d spread=%.3f left=%.3f right=%.3f close=%d player=%s ball=%s"),
            A683.Attempt,F683.Id,bArm683?TEXT("ARM"):TEXT("CHASE"),K685?TEXT("RUN"):TEXT("STOP"),
            Best685.Tested,Best685.Calibrated,Best685.Start,Best685.Hit,*GetNameSafe(Best685.Montage),
            Best685.bUsed?TEXT("CAL"):TEXT("RAW"),Best685.Quality,Best685.Count,Best685.Spread,
            Best685.Left,Best685.Right,int32(FMath::Min(Best685.Left,Best685.Right)<=10.f),
            *Best685.Player.ToString(),*Best685.Ball.ToString()));
    }
    for (int32 K684=0;K684<2;++K684)
    {
        const auto& B684=Mixed684[K684];
        if (B684.Hit<0.f) continue;
        SOCCER_TRACE_EVENT83(this,0,INDEX_NONE,TEXT("HUMAN_UC684_PICK"),
            FString::Printf(TEXT("attempt=%u scan=%u model=%s tested=%d startS=%.4f hitS=%.4f clip=%s drift=%d alpha=%.4f left=%.3f right=%.3f close=%d player=%s ball=%s"),
            A683.Attempt,F683.Id,K684?TEXT("RUN"):TEXT("STOP"),B684.Tested,B684.Start,B684.Hit,*GetNameSafe(B684.Montage),
            Drift684.Time>=0.f?1:0,WeightUC684(B684.Montage,B684.Hit-B684.Start,B684.Montage->BlendIn.GetBlendTime()),
            B684.Left,B684.Right,FMath::Min(B684.Left,B684.Right)<=10.f?1:0,*B684.Player.ToString(),*B684.Ball.ToString()));
    }
    if (bScan687)
    {
        const float Gap687=Lead687.Tested?FMath::Min(Lead687.Left,Lead687.Right):-999.f;
        const bool bClose687=Lead687.Tested && Gap687<=10.f;
        const bool bFirst687=bClose687 && !A683.First687.Scan;
        if (bFirst687)
        {
            auto& L687=A683.First687;
            L687.Scan=F683.Id; L687.Serial=F683.Serial; L687.Charged=ControlledBall->GetChargedLaunchCountUC6861();
            L687.Clip=Lead687.Montage; L687.Start=Now683; L687.Hit=Lead687.Hit; L687.Gap=Gap687;
            L687.Player=Lead687.Player; L687.Ball=Lead687.Ball; L687.Forward=Forward683;
        }
        const TCHAR* State687=!bPath683?TEXT("NO_PATH"):!Lead687.Tested?TEXT("NO_SAFE_HIGH"):
            !bClose687?TEXT("FAR"):bFirst687?TEXT("FIRST"):TEXT("REPEAT");
        SOCCER_TRACE_EVENT83(this,0,INDEX_NONE,TEXT("HUMAN_UC687_SCAN"),
            FString::Printf(TEXT("attempt=%u scan=%u state=%s tested=%d leadS=%.4f clip=%s gap=%.3f left=%.3f right=%.3f n=%d spread=%.3f margin=%.2f speed=%.2f player=%s ball=%s"),
            A683.Attempt,F683.Id,State687,Lead687.Tested,Lead687.Hit,*GetNameSafe(Lead687.Montage),Gap687,
            Lead687.Tested?Lead687.Left:-999.f,Lead687.Tested?Lead687.Right:-999.f,Lead687.Count,Lead687.Spread,
            ChargedKickPredictionSafetyMargin,F683.Velocity.Size2D(),*Lead687.Player.ToString(),*Lead687.Ball.ToString()));
    }
    if (bScan687 && bPath683 && bMix684 && CVarLeadAuditUC6871.GetValueOnGameThread())
        ScanLeadUC6871(F683,Target683,Forward683,Base684,Drift684,Ground683,Radius683);
    if (!bArm683 && bPath683 && TraceWindowUC6872())
        ForecastShotUC6872(F683,bReady683);
    A683.Forecasts.Add(MoveTemp(F683));
}

void AThirdPersonCppCharacter::CheckShotUC683(bool bImpact683)
{
    auto& A683=ShotAuditUC683;
    if (!CVarShotAuditUC683.GetValueOnGameThread() || !SoccerTraceBridge83::Active() ||
        !GetWorld() || !IsValid(ControlledBall) || A683.Ball.Get()!=ControlledBall || A683.Arm<0.f) return;
    const float Now683=GetWorld()->GetTimeSeconds();
    const FVector Here683=GetActorLocation();
    const FVector Ball683=ControlledBall->GetActorLocation();
    UAnimMontage* Clip683=A683.Montage.Get();
    UAnimInstance* Anim683=GetMesh()?GetMesh()->GetAnimInstance():nullptr;
    const FAnimMontageInstance* Inst683=bImpact683 && Anim683 && Clip683?
        Anim683->GetActiveInstanceForMontage(Clip683):nullptr;
    const float Cursor683=Inst683?Anim683->Montage_GetPosition(Clip683):-1.f;
    if (bImpact683 && A683.Leg84>=0 && CVarWindowAuditUC68784.GetValueOnGameThread())
    {
        FFeetUC684 AtImpact84;
        const bool bRead84=CaptureFeetUC684(AtImpact84);
        const FTransform Body84=GetActorTransform();
        const auto ReadGap84=[&](int32 Index84)
        {
            return bRead84?SoccerTurnPlanner3422::SegmentDistance(Ball683,
                Body84.TransformPosition(AtImpact84.P[Index84]),
                Body84.TransformPosition(AtImpact84.P[Index84+1]))-ControlledBall->GetBallRadiusCm():-999.f;
        };
        const float Kick84=ReadGap84(2*A683.Leg84);
        const float Elapsed84=(Now683-A683.Arm)*1000.f;
        const bool bPick84=A683.PickMs84>=0;
        SOCCER_TRACE_EVENT83(this,0,Inst683?Inst683->GetInstanceID():INDEX_NONE,TEXT("HUMAN_UC68784_COMPARE"),
            FString::Printf(TEXT("attempt=%u scan=%u leg=%d actualMs=%.3f cursorS=%.6f kick=%.3f support=%.3f pickMs=%d predicted=%.3f extraMs=%.3f potentialCm=%.3f"),
            A683.Attempt,A683.Scan84,A683.Leg84,Elapsed84,Cursor683,Kick84,ReadGap84(2-2*A683.Leg84),
            A683.PickMs84,A683.PickGap84,bPick84?float(A683.PickMs84)-Elapsed84:-999.f,
            bPick84 && bRead84?FMath::Max(0.f,Kick84)-FMath::Max(0.f,A683.PickGap84):-999.f));
    }
    FVector Local683[4];
    float Left683=-999.f,Right683=-999.f;
    if (Cursor683>=0.f && SoccerTurnGeometry3421::SampleContactLocal(this,GetMesh(),Clip683,Cursor683,Local683))
    {
        const FTransform X683=GetActorTransform();
        Left683=SoccerTurnPlanner3422::SegmentDistance(Ball683,X683.TransformPosition(Local683[0]),
            X683.TransformPosition(Local683[1]))-ControlledBall->GetBallRadiusCm();
        Right683=SoccerTurnPlanner3422::SegmentDistance(Ball683,X683.TransformPosition(Local683[2]),
            X683.TransformPosition(Local683[3]))-ControlledBall->GetBallRadiusCm();
    }
    SOCCER_TRACE_EVENT83(this,0,Inst683?Inst683->GetInstanceID():INDEX_NONE,TEXT("HUMAN_UC683_ACTUAL"),
        FString::Printf(TEXT("attempt=%u phase=%s nowS=%.6f sinceArmS=%.6f clip=%s cursorS=%.6f weight=%.4f rawL=%.3f rawR=%.3f player=%s ball=%s"),
        A683.Attempt,bImpact683?TEXT("PRE_LAUNCH"):TEXT("ARM"),Now683,Now683-A683.Arm,*GetNameSafe(Clip683),
        Cursor683,Inst683?Inst683->GetWeight():-1.f,Left683,Right683,*Here683.ToString(),*Ball683.ToString()));
    for (const auto& F683:A683.Forecasts)
    {
        const float Age683=Now683-F683.Time;
        if (Age683<0.f || Age683>.2401f) continue;
        const FVector Stop683=F683.Player+F683.Velocity*(A683.Arm-F683.Time);
        const FVector Run683=F683.Player+F683.Velocity*Age683;
        FVector Pred683=FVector::ZeroVector;
        const bool bSame683=F683.Serial==ControlledBall->GetTargetKickLaunchSerial();
        const bool bValid683=bSame683 && SamplePathUC683(F683.Path,Age683,Pred683);
        if (!bImpact683 && TraceWindowUC6872() && Age683>=.03f && Age683<=.13001f)
        {
            const int32 Ms72=FMath::Clamp(FMath::RoundToInt(Age683*50.f),2,6)*20;
            SOCCER_TRACE_EVENT83(this,0,INDEX_NONE,TEXT("HUMAN_UC6872_MATCH"),
                FString::Printf(TEXT("attempt=%u scan=%u leadMs=%d actualMs=%.3f errorMs=%.3f valid=%d"),
                A683.Attempt,F683.Id,Ms72,Age683*1000.f,Age683*1000.f-Ms72,int32(bValid683)));
        }
        SOCCER_TRACE_EVENT83(this,0,INDEX_NONE,TEXT("HUMAN_UC683_VERIFY"),
            FString::Printf(TEXT("attempt=%u scan=%u phase=%s ageS=%.6f leadToArmS=%.6f sameSerial=%d ballValid=%d ballErrXY=%.3f ballErrZ=%.3f stopErrXY=%.3f runErrXY=%.3f"),
            A683.Attempt,F683.Id,bImpact683?TEXT("PRE_LAUNCH"):TEXT("ARM"),Age683,A683.Arm-F683.Time,
            bSame683?1:0,bValid683?1:0,bValid683?FVector::Dist2D(Pred683,Ball683):-1.f,
            bValid683?FMath::Abs(Pred683.Z-Ball683.Z):-1.f,FVector::Dist2D(Stop683,Here683),FVector::Dist2D(Run683,Here683)));
    }
    if (bImpact683) A683=FShotAuditUC683();
}

#endif
namespace
{
    bool EnabledUC7616(int32 Mode16)
    {
        return Mode16==3 && CVarShotGateUC7616.GetValueOnGameThread()!=0 &&
            CVarShotWaitUC682.GetValueOnGameThread()!=0;
    }
}

void AThirdPersonCppCharacter::RememberShotUC7616()
{
    if (Gate7616.Ball.IsValid()) return;
    Gate7616.Ball=ControlledBall;
    Gate7616.Serial=ControlledBall->GetTargetKickLaunchSerial();
    ASoccerCharacterBase* Last16=IsValid(MatchManager)?MatchManager->GetLastTouchCharacter():nullptr;
    Gate7616.Last=IsValid(Last16)?Last16->GetUniqueID():0u;
}

bool AThirdPersonCppCharacter::StopStaleShotUC7616()
{
    if (Gate7616.Adjust<0.f && Gate7616.Retry<0.f) return false;
    if (!EnabledUC7616(Stride75.Mode) || bIsChargingKickRelease || !GetWorld() ||
        PendingKickMode!=ESoccerPendingKickMode::KickAndRelease || !bHasPendingKickHorizontalSpeedOverride ||
        bHumanJumpHeaderRequestActive || IsAerialActionQueuedOrPlaying() || bIsHumanStealAttemptActive ||
        (IsValid(MatchManager) && (MatchManager->CanHumanFootRestartTakerExecuteNow(this) ||
            MatchManager->IsPenaltyKickRestartActive())))
    {
        Gate7616=FShotGate7616();
        return false;
    }
    const float Now16=GetWorld()->GetTimeSeconds();
    ASoccerCharacterBase* Owner16=IsValid(MatchManager)?MatchManager->GetPossessingCharacter():nullptr;
    ASoccerCharacterBase* Last16=IsValid(MatchManager)?MatchManager->GetLastTouchCharacter():nullptr;
    const TCHAR* Why16=nullptr;
    if (!IsValid(ControlledBall) || Gate7616.Ball.Get()!=ControlledBall) Why16=TEXT("BALL");
    else if (IsValid(Owner16) && Owner16!=this) Why16=TEXT("OWNER");
    else if (IsValid(Last16) && Last16!=this && Last16->GetUniqueID()!=Gate7616.Last) Why16=TEXT("TOUCH");
    else if (Gate7616.Serial!=ControlledBall->GetTargetKickLaunchSerial()) Why16=TEXT("LAUNCH");
    else if (SoccerShotGateUC7616::Expired(Now16,Gate7616.Adjust,Gate7616.Retry)) Why16=TEXT("TIME");
    if (!Why16) return false;
#if WITH_EDITOR && WITH_EDITORONLY_DATA
    SOCCER_TRACE_EVENT83(this,0,INDEX_NONE,TEXT("HUMAN_UC7616_END"),
        FString::Printf(TEXT("chargeId=%u order=%u reason=%s retry=%d"),Charge7612,OrderUC741,Why16,int(bRetriedRunning7613)));
#endif
    // Cancel only our pending request. Never change a third party's ball.
    Gate7616=FShotGate7616();
    PendingKickMode=ESoccerPendingKickMode::None;
    PendingKickTarget=FVector::ZeroVector;
    bHasPendingKickHorizontalSpeedOverride=false;
    PendingKickHorizontalSpeedOverride=0.f;
    HideReleaseTargetMarker();
    if (Early91.Instance!=INDEX_NONE) EndLeadUC68791(TEXT("STALE7616"));
    if (SoccerControlState==ESoccerPlayerControlState::ChasingBall) EnterManualControl();
    return true;
}

bool AThirdPersonCppCharacter::PrepareShotUC7616(UAnimMontage*& Clip16)
{
    if (!IsValid(Clip16) || !IsValid(ControlledBall) || !GetMesh() || !GetCapsuleComponent() ||
        !GetWorld() || !GetCharacterMovement() || !GetCharacterMovement()->IsMovingOnGround() ||
        IsPlayingRootMotion() || Early91.Instance!=INDEX_NONE || Clip16->HasRootMotion()) return false;
    UAnimMontage* const Pairs16[][2]={
        {RunningLeftLegPassMontage,RunningRightLegPassMontage},
        {RunningLeftLegSidePassMontage,RunningRightLegSidePassMontage},
        {StandLeftLegPassMontage,StandRightLegPassMontage},
        {StandLeftLegSidePassMontage,StandRightLegSidePassMontage}};
    int32 Group16=INDEX_NONE,Leg16=INDEX_NONE;
    for (int32 G16=0;G16<4;++G16)
    for (int32 J16=0;J16<2;++J16)
        if (Pairs16[G16][J16]==Clip16)
        {
            if (Group16!=INDEX_NONE) return false;
            Group16=G16;
            Leg16=J16;
        }
    if (Group16==INDEX_NONE || (Group16>=2 && !bRetriedRunning7613 &&
        SetupUntil76131<0.f && Gate7616.Adjust<0.f)) return false;

    RememberShotUC7616();
    float Near16=0.f,Live16[2]={};
    if (!ReadShotGapUC682(GetMesh(),ControlledBall,Near16,Live16) ||
        !FMath::IsFinite(Live16[Leg16]) || Live16[Leg16]<=10.f) return false;

    // Evaluate only a start NOW. A negative offset in the audit cannot
    // be executed by a live player. Stop the forecast at the first obstacle.
    TArray<FSoccerBallTrajectorySample> Path16;
    if (!ControlledBall->BuildDiagnosticTrajectory34224(.14f,.01f,Path16) || Path16.Num()<2) return false;
    const FVector Body16=GetActorLocation();
    const FVector Face16=GetActorForwardVector().GetSafeNormal2D();
    const FVector Ball16=ControlledBall->GetActorLocation();
    const FVector Aim16=(PendingKickTarget-Ball16).GetSafeNormal2D();
    const FTransform X16=GetActorTransform();
    const float Radius16=ControlledBall->GetBallRadiusCm();
    const float Floor16=Body16.Z-GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
    const float Normal16=FMath::Min(GetHumanFootImpactMaxDistance3432(),ChargedKickAlignedMaxDistance);
    if (Aim16.IsNearlyZero() || Radius16<=0.f || Normal16<1.f) return false;
    SoccerShotGateUC7616::FFoot Feet16[2];
    const bool FrontStand16=Group16==2;
    const auto Profile16=[&](UAnimMontage* M16)->const SoccerShotPoseUC685::FProfile*
    {
        if (!IsValid(M16) || M16->GetSkeleton()!=Clip16->GetSkeleton() || M16->HasRootMotion()) return nullptr;
        const float Blend16=M16->BlendIn.GetBlendTime();
        return FrontStand16?FrontProfileUC6877(M16,Blend16,M16->RateScale):ProfileUC685(M16,Blend16,M16->RateScale);
    };
    const auto* Left16=Profile16(Pairs16[Group16][0]);
    const auto* Right16=Profile16(Pairs16[Group16][1]);
    if (!(Leg16?Right16:Left16)) return false;

    int32 Samples16[2]={},Valid16=0;
    bool Leaving16=false;
    const FVector V16=ControlledBall->GetBallPhysicsVelocity();
    if (V16.ContainsNaN()) return false;
    FVector At16=Ball16;
    for (int32 Ms16=20;Ms16<=120;Ms16+=10)
    {
        const float T16=float(Ms16)*.001f;
        FVector Center16;
        if (!SamplePathUC683(Path16,T16,Center16) || Center16.ContainsNaN()) break;
        ++Valid16;
        if (Ms16==60) At16=Center16;
        const float Z16=Center16.Z-Floor16;
        const FVector Offset16=Center16-Body16;
        const FVector Dir16=(PendingKickTarget-Center16).GetSafeNormal2D();
        const bool BodyOK16=Z16>=HumanFootContactMinimumHeight && Z16<=HumanFootContactMaximumHeight &&
            FVector::DotProduct(Face16,Offset16)>=-ChargedKickAlignedRearTolerance;
        const bool Geometry16=BodyOK16 && IsFreeShotContactAtPose6AO5(Center16,Body16,PendingKickTarget,0.f);
        if (Ms16==20 && !Geometry16 && V16.Size2D()>=200.f &&
            Offset16.Size2D()>FVector::Dist2D(Body16,Ball16)+1.f) Leaving16=true;
        for (int32 K16=0;K16<2;++K16)
        {
            const auto* P16=K16?Right16:Left16;
            if (!P16) continue;
            const float Age16=T16*Pairs16[Group16][K16]->RateScale;
            if (Age16>=Pairs16[Group16][K16]->GetPlayLength()) continue;
            const auto Pose16=SoccerShotPoseUC685::Predict(P16,Age16);
            if (!Pose16.bValid) continue;
            const FVector* Bones16=Pose16.Feet+2*K16;
            const float Gap16=SoccerTurnPlanner3422::SegmentDistance(Center16,
                X16.TransformPosition(Bones16[0]),X16.TransformPosition(Bones16[1]))-Radius16;
            if (!FMath::IsFinite(Gap16)) continue;
            ++Samples16[K16];
            const bool Side17=Group16==1 && EnabledUC7617(Stride75.Mode) && BodyOK16 &&
                !Dir16.IsNearlyZero() && SoccerContactUC7617::Lateral(Gap16,Offset16.Size2D(),
                    FVector::DotProduct(Face16,Offset16),FVector::DotProduct(Dir16,Offset16),
                    FVector::CrossProduct(Dir16,Offset16).Z,Normal16,ChargedKickAlignedMaxLateralOffset);
            if (!Geometry16 && !Side17 && !(BodyOK16 && !Dir16.IsNearlyZero() &&
                SoccerContactUC76131::ExtendedReach(Gap16,Offset16.Size2D(),
                    FVector::DotProduct(Offset16,Dir16),FVector::CrossProduct(Dir16,Offset16).Z,
                    ChargedKickAlignedMaxDistance,GetHumanFootImpactMaxDistance3432(),
                    ChargedKickAlignedMaxLateralOffset,ChargedKickAlignedRearTolerance))) continue;
            auto& F16=Feet16[K16];
            const bool High16=FrontStand16?(Pose16.Count>=6 && Pose16.Spread<=2.f):Pose16.IsHigh();
            if (!F16.Quality || Gap16<F16.Gap)
            {
                F16.Gap=Gap16;
                F16.Quality=High16?3:2;
            }
        }
    }
    for (int32 J16=0;J16<2;++J16)
    {
        Feet16[J16].Live=Live16[J16];
        Feet16[J16].Covered=Valid16>=8 && Samples16[J16]>=5;
    }
    const auto& Chosen16=Feet16[Leg16];
    const auto& Other16=Feet16[1-Leg16];
    UAnimMontage* Alternative16=Pairs16[Group16][1-Leg16];
    const bool Allow16=IsValid(Alternative16) && Alternative16!=Clip16 &&
        FMath::IsFinite(Other16.Live) && Other16.Live>=-Radius16;
    using EShotDecision16=SoccerShotGateUC7616::EChoice;
    EShotDecision16 Pick16=SoccerShotGateUC7616::Choose(Chosen16,Other16,Allow16,Leaving16);
    if (EnabledUC7617(Stride75.Mode) && Pick16!=EShotDecision16::Switch &&
        SoccerContactUC7617::Adjust(V16.Size2D()<=50.f,RepeatedShotUC7617(Clip16),
            Chosen16.Covered,Chosen16.Quality,Chosen16.Gap,Chosen16.Live))
        Pick16=EShotDecision16::Adjust;
#if WITH_EDITOR && WITH_EDITORONLY_DATA
    SOCCER_TRACE_EVENT83(this,0,INDEX_NONE,TEXT("HUMAN_UC7616_GATE"),
        FString::Printf(TEXT("chargeId=%u order=%u clip=%s leg=%d live=%.2f gap=%.2f q=%d altGap=%.2f altQ=%d samples=%d leaving=%d retry=%d decision=%s"),
        Charge7612,OrderUC741,*GetNameSafe(Clip16),Leg16,Chosen16.Live,Chosen16.Quality?Chosen16.Gap:-999.f,
        Chosen16.Quality,Other16.Quality?Other16.Gap:-999.f,Other16.Quality,Valid16,int(Leaving16),
        int(bRetriedRunning7613),Pick16==EShotDecision16::Switch?TEXT("SWITCH"):
        Pick16==EShotDecision16::Adjust?TEXT("ADJUST"):TEXT("KEEP")));
#endif
    if (Pick16==EShotDecision16::Switch) Clip16=Alternative16;
    if (Pick16!=EShotDecision16::Adjust) return false;

    return AdjustShotUC7617(At16);
}

bool AThirdPersonCppCharacter::RepeatedShotUC7617(UAnimMontage* Clip17) const
{
    if (!bRetriedRunning7613 || !Clip17 || !IsValid(ControlledBall) || Gate7616.Retry<0.f) return false;
    return SoccerContactUC7617::Repeat(Gate7616.Clip17.Get()==Clip17,
        FVector::Dist(ControlledBall->GetActorLocation()-GetActorLocation(),Gate7616.Offset17),
        FMath::FindDeltaAngleDegrees(Gate7616.Yaw17,GetActorRotation().Yaw),
        (ControlledBall->GetBallPhysicsVelocity()-Gate7616.Velocity17).Size());
}

bool AThirdPersonCppCharacter::AdjustShotUC7617(const FVector& At16)
{
    const FVector Body16=GetActorLocation();
    const FVector Face16=GetActorForwardVector().GetSafeNormal2D();
    const FVector Ball16=ControlledBall->GetActorLocation();
    const FVector Aim16=(PendingKickTarget-Ball16).GetSafeNormal2D();
    const FVector V16=ControlledBall->GetBallPhysicsVelocity();
    const float Normal16=FMath::Min(GetHumanFootImpactMaxDistance3432(),ChargedKickAlignedMaxDistance);
    if (Gate7616.Adjust<0.f) Gate7616.Adjust=GetWorld()->GetTimeSeconds();
    if (SoccerControlState!=ESoccerPlayerControlState::ChasingBall)
    {
        EnterChasingBall();
        ActivateHumanBallClaim();
    }
    // Small correction behind the projected ball, using the standard
    // one-update movement cap and orientation restoration from UC6842.
    UCharacterMovementComponent* M16=GetCharacterMovement();
    auto& Steering16=ShotSteerUC6842;
    const bool Slow17=EnabledUC7617(Stride75.Mode) && V16.Size2D()<=50.f;
    const FVector Axis16=Slow17 && (Ball16-Body16).Size2D()>56.f ?
        (Ball16-Body16).GetSafeNormal2D() : (Face16+Aim16).GetSafeNormal2D();
    FVector Error16=At16-Body16-Axis16*FMath::Min(52.f,Normal16*.78f);
    Error16.Z=0.f;
    FVector Wanted16=(Error16*9.f).GetClampedToMaxSize(210.f);
    if (V16.Size2D()>200.f && FVector::DotProduct(V16.GetSafeNormal2D(),(Ball16-Body16).GetSafeNormal2D())>.2f)
        Wanted16+=FVector(V16.X,V16.Y,0.f).GetClampedToMaxSize(600.f);
    ConsumeMovementInputVector();
    if (!Steering16.bBorrowed)
    {
        Steering16.bOrient=M16->bOrientRotationToMovement;
        Steering16.bDesired=M16->bUseControllerDesiredRotation;
        Steering16.PreviousMax=M16->MaxWalkSpeed;
        Steering16.bBorrowed=true;
    }
    M16->bOrientRotationToMovement=false;
    M16->bUseControllerDesiredRotation=false;
    Steering16.Cap=FMath::Min(M16->MaxWalkSpeed,Wanted16.Size2D());
    M16->MaxWalkSpeed=Steering16.Cap;
    if (Steering16.Cap>3.f) AddMovementInput(Wanted16.GetSafeNormal2D(),1.f);
    return true;
}

void AThirdPersonCppCharacter::ArmShotRetryUC7616()
{
    bRetriedRunning7613=true;
    if (EnabledUC7616(Stride75.Mode) && Gate7616.Ball.IsValid() && GetWorld())
    {
        Gate7616.Adjust=-1.f;
        Gate7616.Retry=GetWorld()->GetTimeSeconds();
    }
}

// CharacterMovement may rotate toward acceleration during the next movement update.
// Borrow its rotation flags for that update only, including on interrupted chases.
void AThirdPersonCppCharacter::ReleaseSteeringUC6842()
{
    auto& S = ShotSteerUC6842;
    if (!S.bBorrowed) return;
    if (UCharacterMovementComponent* M = GetCharacterMovement())
    {
        M->bOrientRotationToMovement = S.bOrient;
        M->bUseControllerDesiredRotation = S.bDesired;
        if (FMath::IsNearlyEqual(M->MaxWalkSpeed, S.Cap)) M->MaxWalkSpeed = S.PreviousMax;
    }
    S.bBorrowed = false;
}

bool AThirdPersonCppCharacter::SteerRearShotUC6842(const FVector& Aim6842, bool bFoot6842,
    bool bAligned6842, bool bCanKick6842, bool bReady6842)
{
    auto& S = ShotSteerUC6842;
    UCharacterMovementComponent* M = GetCharacterMovement();
    const float Now = GetWorld()->GetTimeSeconds();
    const bool bEnabled6842 = CVarSteerUC6842.GetValueOnGameThread() != 0;
    if (S.Ball.Get()!=ControlledBall || !S.Target.Equals(PendingKickTarget,0.5f) ||
        Now<S.Last || Now-S.Last>0.15f || S.bEnabled!=bEnabled6842)
    {
        ReleaseSteeringUC6842();
        S = FShotSteerUC6842();
        S.Ball = ControlledBall;
        S.Target = PendingKickTarget;
        S.bEnabled = bEnabled6842;
    }
    S.Last = Now;
    const FVector Delta = GetActorLocation()-ControlledBall->GetActorLocation();
    const FVector Across = FVector::CrossProduct(FVector::UpVector,Aim6842);
    const float Ahead6842 = FVector::DotProduct(Delta,Aim6842);
    const float Side6842 = FVector::DotProduct(Delta,Across);
    const float Range6842 = Delta.Size2D();
    const float Reach6842 = FMath::Max(1.f,FMath::Min(GetHumanFootImpactMaxDistance3432(),ChargedKickAlignedMaxDistance));
    const float Width6842 = FMath::Clamp(ChargedKickAlignedMaxLateralOffset,1.f,Reach6842);
    const float Rear6842 = FMath::Max(0.f,ChargedKickAlignedRearTolerance);
    const float Height6842 = GetCapsuleComponent()->GetScaledCapsuleHalfHeight()-Delta.Z;
    const bool bHeight6842 = Height6842>=HumanFootContactMinimumHeight && Height6842<=HumanFootContactMaximumHeight;
    FVector BV = ControlledBall->GetBallPhysicsVelocity();
    BV.Z = 0.f;
    const float Yaw6842 = GetActorRotation().Yaw;
    const float Error6842 = FMath::FindDeltaAngleDegrees(Yaw6842,Aim6842.Rotation().Yaw);
    const bool bRear6842 = FVector::DotProduct(GetActorForwardVector().GetSafeNormal2D(),Aim6842)<0.f;
    const bool bWas6842 = S.bActive;
    const bool bNear6842 = bHeight6842 && Range6842<=Reach6842+12.f &&
        Ahead6842<=Rear6842+13.f && FMath::Abs(Side6842)<=Width6842+10.f;
    const bool bAllowed6842 = bEnabled6842 && !bReady6842 && bCanKick6842 && bNear6842 &&
        M->IsMovingOnGround() && !IsPlayingRootMotion() && !bUseControllerRotationYaw;
    const bool bExpired6842 = bWas6842 && Now-S.Start>=0.42f;
    if (bAllowed6842 && !bWas6842 && bFoot6842 && bAligned6842 && bRear6842 &&
        BV.Size2D()>5.f && Now>=S.Retry)
    {
        S.Start = Now;
        // Hold this choice until leaving the tracking state, including across +/-180.
        S.Sign = Stride75.Mode==3?SoccerReverseShotUC7611::Direction(Error6842,-Ahead6842,-Side6842):
            (Error6842<0.f ? -1.f : 1.f);
        S.bActive = true;
    }
    if (!bAllowed6842 || bExpired6842)
    {
        S.bActive = false;
        if (bExpired6842) S.Retry = Now+0.2f;
    }
    FVector Wanted6842 = FVector::ZeroVector;
    bool bKick6842 = false;
    if (S.bActive)
    {
        ConsumeMovementInputVector();
        const float Local7611=-FVector::DotProduct(GetActorForwardVector().GetSafeNormal2D(),Delta);
        const bool bBehind7611=RearBallUC7611(Stride75.Mode,Local7611,Rear6842);
        if (bRear6842 || bBehind7611)
        {
            // Hold the chosen turn through the +/-180 seam. Stop turning once a side shot is legal.
            const float Step6842 = FMath::Clamp(GetWorld()->GetDeltaSeconds(),0.f,0.05f);
            const float Rate6842 = FMath::Max(90.f,FMath::Abs(M->RotationRate.Yaw));
            const float Arc6842 = Error6842*S.Sign + (Error6842*S.Sign<0.f ? 360.f : 0.f);
            const float Turn6842 = FMath::Min(Step6842*Rate6842,FMath::Max(0.f,Arc6842-86.f));
            const float Delta7611=bRear6842?S.Sign*Turn6842:
                SoccerReverseShotUC7611::Step(Error6842,S.Sign,Step6842*Rate6842,false);
            SetActorRotation(FRotator(0.f,Yaw6842+Delta7611,0.f));
#if WITH_EDITOR && WITH_EDITORONLY_DATA
            if (Stride75.Mode==3)
                SOCCER_TRACE_EVENT83(this,0,INDEX_NONE,TEXT("HUMAN_UC7611_TURN"),
                    FString::Printf(TEXT("order=%u path=ROLL yaw=%.2f error=%.2f localF=%.2f side=%.2f sign=%.0f delta=%.2f"),
                    OrderUC741,Yaw6842,Error6842,Local7611,-Side6842,S.Sign,Delta7611));
#endif
        }
        bKick6842 = bCanKick6842 && CanExecuteImmediateChargedFootShot6AO54();
        if (!bKick6842)
        {
            // Track the rolling ball, correcting only the offset outside an inner band.
            const float Inner6842 = FMath::Max(0.f,Width6842-8.f);
            const float Along6842 = FMath::Clamp(Ahead6842,-Reach6842*0.65f,0.f);
            const float Cross6842 = FMath::Clamp(Side6842,-Inner6842,Inner6842);
            const FVector Offset6842 = (Aim6842*Along6842+Across*Cross6842).GetClampedToMaxSize(Reach6842*0.8f);
            const FVector Flat6842(Delta.X,Delta.Y,0.f);
            Wanted6842 = (BV + ((Offset6842-Flat6842)*9.f).GetClampedToMaxSize(175.f)).GetClampedToMaxSize(M->MaxWalkSpeed);
            if (!S.bBorrowed)
            {
                S.bOrient = M->bOrientRotationToMovement;
                S.bDesired = M->bUseControllerDesiredRotation;
                S.PreviousMax = M->MaxWalkSpeed;
                S.bBorrowed = true;
            }
            M->bOrientRotationToMovement = false;
            M->bUseControllerDesiredRotation = false;
            S.Cap = Wanted6842.Size2D();
            M->MaxWalkSpeed = S.Cap;
            if (S.Cap>3.f) AddMovementInput(Wanted6842.GetSafeNormal2D(),1.f);
        }
    }
#if WITH_EDITOR && WITH_EDITORONLY_DATA
    if (S.bActive!=bWas6842) ++S.Changes;
    if (CVarSteerAuditUC6842.GetValueOnGameThread() && SoccerTraceBridge83::Active() &&
        (Range6842<=300.f || bWas6842))
    {
        const float V6842 = GetVelocity().Size2D();
        const float DY6842 = FMath::FindDeltaAngleDegrees(S.LastYaw,Yaw6842);
        if (S.LastSpeed>=0.f && Now-S.SampleTime<0.15f)
        {
            if (S.LastSpeed>70.f && V6842<5.f) ++S.Stops;
            if (FMath::Abs(DY6842)>=5.f)
            {
                if (DY6842*S.PrevTurn<0.f) ++S.Flips;
                S.PrevTurn = DY6842;
            }
        }
        else S.PrevTurn = 0.f;
        S.LastYaw = Yaw6842;
        S.LastSpeed = V6842;
        S.SampleTime = Now;
        const TCHAR* Gate6842 = !bHeight6842 ? TEXT("HEIGHT") : Range6842>Reach6842 ? TEXT("RANGE") :
            Ahead6842>Rear6842 ? TEXT("REAR") : FMath::Abs(Side6842)>Width6842 ? TEXT("SIDE") :
            !bFoot6842 ? TEXT("FOOT") : !bAligned6842 ? TEXT("ALIGN") : !bCanKick6842 ? TEXT("COOLDOWN") :
            bRear6842 ? TEXT("TURN") :
            RearBallUC7611(Stride75.Mode,-FVector::DotProduct(GetActorForwardVector().GetSafeNormal2D(),Delta),Rear6842)?
            TEXT("BALL_BEHIND"):TEXT("READY");
        const TCHAR* Mode6842 = bKick6842 || bReady6842 ? TEXT("KICK") : bExpired6842 ? TEXT("TIMEOUT") :
            S.bActive ? (bWas6842 ? TEXT("TRACK") : TEXT("ENTER")) : bWas6842 ? TEXT("EXIT") : TEXT("BASE");
        SOCCER_TRACE_EVENT83(this,0,INDEX_NONE,TEXT("HUMAN_UC6842_STEER"),
            FString::Printf(TEXT("attempt=%u enabled=%d mode=%s gate=%s active=%d foot=%d aligned=%d can=%d range=%.2f ahead=%.2f side=%.2f rearLimit=%.2f yaw=%.2f error=%.2f speed=%.2f ballSpeed=%.2f relative=%.2f desired=%.2f stops=%d flips=%d changes=%d"),
            ShotAuditUC683.Attempt,int32(bEnabled6842),Mode6842,Gate6842,int32(S.bActive),int32(bFoot6842),
            int32(bAligned6842),int32(bCanKick6842),Range6842,Ahead6842,Side6842,Rear6842,Yaw6842,Error6842,
            V6842,BV.Size2D(),(GetVelocity()-BV).Size2D(),Wanted6842.Size2D(),S.Stops,S.Flips,S.Changes));
    }
#endif
    if (bKick6842 || bReady6842)
    {
        ReleaseSteeringUC6842();
        S = FShotSteerUC6842();
        if (!bKick6842) return false;
        ExecutePendingKick();
        return true;
    }
    return S.bActive;
}

#if WITH_EDITOR && WITH_EDITORONLY_DATA
void AThirdPersonCppCharacter::TraceStrideClock92(bool Post92)
{
    if (Early91.Instance==INDEX_NONE || !SoccerTraceBridge83::Active() || !GetMesh() ||
        !IsValid(ControlledBall) || !Early91.Clip.IsValid() || !GetWorld()) return;
    UAnimInstance* Anim92=GetMesh()->GetAnimInstance();
    UAnimMontage* Clip92=Early91.Clip.Get();
    auto* Inst92=Anim92?Anim92->GetActiveInstanceForMontage(Clip92):nullptr;
    if (!Inst92 || Inst92->GetInstanceID()!=Early91.Instance) return;
    float Nearest92=-999.f,Gap92[2]={};
    FVector Mid92[2];
    if (!ReadShotGapUC682(GetMesh(),ControlledBall,Nearest92,Gap92,Mid92)) return;
    const float Age92=GetWorld()->GetTimeSeconds()-Early91.Time;
    if (!Post92) SamplePose93(Clip92,TEXT("CHECK"),ShotAuditUC683.Attempt,0);
    const float Cursor92=Anim92->Montage_GetPosition(Clip92);
    const FVector Local92=GetActorTransform().InverseTransformPosition(Mid92[Early91.Leg]);
    const bool Prev92=PostInstance92==Early91.Instance && PostFrame92+1==GFrameCounter;
    const float Drift92=Prev92?FVector::Dist(Local92,PostLocal92):-1.f;
    SOCCER_TRACE_EVENT83(this,0,Early91.Instance,TEXT("HUMAN_UC68792_CLOCK"),
        FString::Printf(TEXT("phase=%s ageS=%.6f cursorS=%.6f lagMs=%.3f weight=%.4f prevCursorS=%.6f midDelta=%.3f gap=%.3f mid=%s profile=%.3f adjusted=%.3f"),
        Post92?TEXT("POST"):TEXT("CHECK"),Age92,Cursor92,1000.f*(Age92-Cursor92),Inst92->GetWeight(),
        Prev92?PostCursor92:-1.f,Drift92,Gap92[Early91.Leg],*Local92.ToString(),Early91.Base92,Early91.Estimate92));
    if (Post92)
    {
        PostInstance92=Early91.Instance;
        PostFrame92=GFrameCounter;
        PostCursor92=Cursor92;
        PostLocal92=Local92;
    }
}
#endif

void AThirdPersonCppCharacter::EndLeadUC68791(const TCHAR* Why91)
{
    if (Early91.Instance==INDEX_NONE) return;
    UAnimMontage* Clip91=Early91.Clip.Get();
    UAnimInstance* Anim91=GetMesh()?GetMesh()->GetAnimInstance():nullptr;
    auto* Inst91=Anim91 && Clip91?Anim91->GetActiveInstanceForMontage(Clip91):nullptr;
    const bool bOwn91=Inst91 && Inst91->GetInstanceID()==Early91.Instance;
    SOCCER_TRACE_EVENT83(this,0,Early91.Instance,TEXT("HUMAN_UC68791_ABORT"),
        FString::Printf(TEXT("reason=%s ageS=%.6f"),Why91,GetWorld()->GetTimeSeconds()-Early91.Time));
    Early91=FLeadUC68791();
    BlockUntil91=GetWorld()->GetTimeSeconds()+.18f;
    if (bOwn91) Anim91->Montage_Stop(.035f,Clip91);
}

bool AThirdPersonCppCharacter::ValidLeadUC68791() const
{
    if (bEarlyBlocked91 || Early91.Instance==INDEX_NONE || !CVarEarlyUC68791.GetValueOnGameThread() ||
        !Early91.Clip.IsValid() || !IsValid(ControlledBall) || Early91.Ball.Get()!=ControlledBall ||
        !GetWorld() || !GetMesh() || !bImmediateChargedFootShot6AO54 ||
        SoccerControlState!=ESoccerPlayerControlState::ChasingBall ||
        PendingKickMode!=ESoccerPendingKickMode::KickAndRelease || !bHasPendingKickHorizontalSpeedOverride ||
        bIsChargingKickRelease || !PendingKickTarget.Equals(Early91.Aim,.1f) ||
        !GetCharacterMovement() || !GetCharacterMovement()->IsMovingOnGround() ||
        ControlledBall->GetTargetKickLaunchSerial()!=Early91.Serial ||
        ControlledBall->GetChargedLaunchCountUC6861()!=Early91.Charged) return false;
    UAnimInstance* Anim91=GetMesh()->GetAnimInstance();
    auto* Inst91=Anim91?Anim91->GetActiveInstanceForMontage(Early91.Clip.Get()):nullptr;
    if (!Inst91 || Inst91->GetInstanceID()!=Early91.Instance || !Anim91->Montage_IsPlaying(Early91.Clip.Get())) return false;
    const float Age91=GetWorld()->GetTimeSeconds()-Early91.Time;
    const FVector NowV91=ControlledBall->GetBallPhysicsVelocity();
    // Revision can change on a claim even without a physical deflection.
    const float Tol91=Early91.Revision==ControlledBall->GetTrajectoryRevision()?7.f:4.f;
    return Age91>=0.f && Age91<=Early91.Limit+.0001f &&
        FVector::Dist(Early91.Center+Early91.V*Age91,ControlledBall->GetActorLocation())<=Tol91 &&
        FVector::Dist(Early91.V,NowV91)<=80.f &&
        FVector::Dist2D(Early91.Start+Early91.Run*Age91,GetActorLocation())<=9.f &&
        FVector::DotProduct(GetActorForwardVector(),Early91.Run.GetSafeNormal2D())>.96f;
}

void AThirdPersonCppCharacter::UpdateLeadUC68791(bool bReady91,bool bAllowed91)
{
    if (Stride75.Mode==3 && bIsChargingKickRelease)
    {
        EndLeadUC68791(TEXT("CHARGING7612"));
        return;
    }
    if (Stride75.Mode==3 && bRetriedRunning7613)
    {
        if (Early91.Instance!=INDEX_NONE) EndLeadUC68791(TEXT("RETRY76131"));
        return;
    }
    if (Early91.Instance==INDEX_NONE && (!CVarEarlyUC68791.GetValueOnGameThread() || bReady91)) return;
    CheckedFrame91=GFrameCounter;
    bAllowed91=bAllowed91 && IsHumanBallActionAllowedNow() && (!IsValid(MatchManager) ||
        (MatchManager->CanCharacterTouchBallNow(this) &&
         (!IsValid(MatchManager->GetPossessingCharacter()) || MatchManager->GetPossessingCharacter()==this)));
    if (Early91.Instance!=INDEX_NONE)
    {
#if WITH_EDITOR && WITH_EDITORONLY_DATA
        TraceStrideClock92(false);
#endif
        if (!bAllowed91 || !ValidLeadUC68791())
            EndLeadUC68791(bEarlyBlocked91?TEXT("BLOCKED"):!bAllowed91?TEXT("RULE_OR_TURN"):TEXT("RECHECK"));
        return;
    }
    if (!bAllowed91 ||
        GetWorld()->GetTimeSeconds()<BlockUntil91 || !GetMesh() ||
        SoccerControlState!=ESoccerPlayerControlState::ChasingBall ||
        !GetCharacterMovement()->IsMovingOnGround() || IsPlayingRootMotion()) return;
    UAnimInstance* Anim91=GetMesh()->GetAnimInstance();
    if (!Anim91 || Anim91->IsAnyMontagePlaying()) return;
    const FVector Body91=GetActorLocation(),Ball91=ControlledBall->GetActorLocation();
    FVector Run91=GetVelocity();
    Run91.Z=0.f;
    const FVector V91=ControlledBall->GetBallPhysicsVelocity();
    const FVector Face91=GetActorForwardVector().GetSafeNormal2D();
    const float Dt91=GetWorld()->GetDeltaSeconds();
    if (!(Dt91>.001f && Dt91<=.05f) || V91.ContainsNaN() || Run91.ContainsNaN() ||
        Run91.Size2D()<FMath::Max(350.f,RunningKickMinSpeed) || V91.Size2D()>350.f ||
        FMath::Abs(V91.Z)>10.f || FVector::Dist2D(Body91,Ball91)>200.f ||
        FVector::DotProduct(Face91,Run91.GetSafeNormal2D())<.985f ||
        FVector::DotProduct(Face91,(Ball91-Body91).GetSafeNormal2D())<.97f) return;
    const bool Filter92=CVarStrideUC68792.GetValueOnGameThread()!=0;
    float Near92=-999.f,Gaps92[2]={};
    FVector Mid92[2];
    const bool HasPose92=ReadShotGapUC682(GetMesh(),ControlledBall,Near92,Gaps92,Mid92);
    const float Now92=GetWorld()->GetTimeSeconds();
    const float Diff92=HasPose92?FVector::DotProduct(Mid92[1]-Mid92[0],Face91):0.f;
    const float Step92=Now92-Stride92.Time;
    const bool History92=HasPose92 && Stride92.Frame+1==GFrameCounter &&
        Stride92.Ball.Get()==ControlledBall && Step92>.001f && Step92<=.0501f;
    const float Rate92=History92?(Diff92-Stride92.RightMinusLeft)/Step92:0.f;
    if (HasPose92)
    {
        Stride92.Time=Now92;
        Stride92.RightMinusLeft=Diff92;
        Stride92.Frame=GFrameCounter;
        Stride92.Ball=ControlledBall;
    }
    for (int32 N91=1;N91<=90;++N91)
    {
        const float T91=N91*Dt91;
        if (T91>.09001f) return;
        const FVector Next91=Ball91+V91*T91,To91=Body91+Run91*T91;
        if (!IsFreeShotContactAtPose6AO5(Next91,To91,PendingKickTarget,0.f)) continue;
        // Never plan past an earlier eligible contact.
        if (FVector::DotProduct(Face91,(PendingKickTarget-Next91).GetSafeNormal2D())<.05f) return;
        float Dummy91=0.f;
        UAnimMontage* Clip91=SelectKickMontageForPose6AO5(PendingKickTarget,Next91,Face91,true,Dummy91);
        if (!IsValid(Clip91) || Clip91->HasRootMotion()) return;
        const bool bSide91=Clip91==RunningLeftLegSidePassMontage || Clip91==RunningRightLegSidePassMontage;
        if (EnabledUC7616(Stride75.Mode) && (bSide91 || Gate7616.Adjust>=0.f)) return;
        const bool bLeft91=Clip91==RunningLeftLegPassMontage || Clip91==RunningLeftLegSidePassMontage;
        const bool bRight91=Clip91==RunningRightLegPassMontage || Clip91==RunningRightLegSidePassMontage;
        const float Limit91=bSide91?.055f:.090f;
        if (bLeft91==bRight91 || T91>Limit91+.00001f || T91<(bSide91?.020f:.045f)) return;
        const auto* Prof91=ProfileUC685(Clip91,Clip91->BlendIn.GetBlendTime(),Clip91->RateScale);
        const auto Pose91=SoccerShotPoseUC685::Predict(Prof91,T91);
        if (!Pose91.IsHigh()) return;
        const FVector* Bones91=Pose91.Feet+(bLeft91?0:2);
        FTransform Future91=GetActorTransform();
        Future91.SetLocation(To91);
        const float Gap91=SoccerTurnPlanner3422::SegmentDistance(Next91,
            Future91.TransformPosition(Bones91[0]),Future91.TransformPosition(Bones91[1]))-ControlledBall->GetBallRadiusCm();
        if (!FMath::IsFinite(Gap91) || Gap91>10.f) return;
        const int32 Leg92=bLeft91?0:1;
        const float Sign92=bLeft91?1.f:-1.f;
        const float GapDiff92=Gaps92[Leg92]-Gaps92[1-Leg92];
        const FStrideRisk92 Risk92=EvaluateStride92(T91,Clip91->BlendIn.GetBlendTime(),Gap91,
            GapDiff92,Sign92*Diff92,Sign92*Rate92,History92);
        const bool Skip92=Filter92 && HasPose92 && Risk92.Reject;
        SOCCER_TRACE_EVENT83(this,0,INDEX_NONE,TEXT("HUMAN_UC68792_PHASE"),
            FString::Printf(TEXT("clip=%s enabled=%d pose=%d history=%d leadS=%.6f kick=%.3f support=%.3f lag=%.3f lagRate=%.3f projected=%.3f base=%.3f adjusted=%.3f risk=%d skip=%d"),
            *GetNameSafe(Clip91),int32(Filter92),int32(HasPose92),int32(History92),T91,
            Gaps92[Leg92],Gaps92[1-Leg92],Sign92*Diff92,Sign92*Rate92,Risk92.LagAtBlend,
            Gap91,Risk92.Adjusted,int32(Risk92.Reject),int32(Skip92)));
        if (Skip92) return; // Keep pursuing. A new stride may qualify next tick.
#if WITH_EDITOR && WITH_EDITORONLY_DATA
        TraceBoundaryUC741(1,Clip91,PendingKickTarget,T91);
#endif
        if (PlayAnimMontage(Clip91,1.f)<=0.f) return;
        auto* Inst91=Anim91->GetActiveInstanceForMontage(Clip91);
        if (!Inst91) return;
        bEarlyBlocked91=false;
#if WITH_EDITOR && WITH_EDITORONLY_DATA
        BeginContact7612(Clip91,TEXT("LEAD"),0.f);
#endif
        Early91.Instance=Inst91->GetInstanceID();
        Early91.Clip=Clip91;
        Early91.Ball=ControlledBall;
        Early91.Aim=PendingKickTarget;
        Early91.Center=Ball91;
        Early91.Start=Body91;
        Early91.V=V91;
        Early91.Run=Run91;
        Early91.Leg=bLeft91?0:1;
        Early91.Time=GetWorld()->GetTimeSeconds();
        Early91.Limit=Limit91;
        Early91.Lead=T91;
        Early91.Base92=Gap91;
        Early91.Estimate92=Risk92.Adjusted;
        Early91.Serial=ControlledBall->GetTargetKickLaunchSerial();
        Early91.Charged=ControlledBall->GetChargedLaunchCountUC6861();
        Early91.Revision=ControlledBall->GetTrajectoryRevision();
        SOCCER_TRACE_EVENT83(this,0,Early91.Instance,TEXT("HUMAN_UC68791_START"),
            FString::Printf(TEXT("clip=%s leadS=%.6f gap=%.3f stepS=%.6f"),*GetNameSafe(Clip91),T91,Gap91,Dt91));
        return;
    }
}

void AThirdPersonCppCharacter::MoveTowardImmediateChargedShot6AO54(const FVector& PursuitLocation, bool bCanKick)
{
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	const UCapsuleComponent* Capsule = GetCapsuleComponent();
	if (!Movement || !Capsule || !IsValid(ControlledBall) || !GetWorld()) return;
	bFreeChargedShotFastRun6AO3 = true;
	Movement->MaxWalkSpeed = GetEnergyAdjustedFastRunSpeed();
	const FVector Player = GetActorLocation();
	const FVector Ball = ControlledBall->GetActorLocation();
	const float Distance = FVector::Dist2D(Player, Ball);
	const bool bFoot = IsBallWithinHumanFootPhysicalContact(ControlledBall);
	const bool bAligned = IsChargedKickBallPositionAligned(Ball, PendingKickTarget);
	FVector Aim = (PendingKickTarget - Ball).GetSafeNormal2D();
	if (Aim.IsNearlyZero()) Aim = GetActorForwardVector().GetSafeNormal2D();
	const float FacingDot = FVector::DotProduct(GetActorForwardVector().GetSafeNormal2D(), Aim);

#if WITH_EDITOR && WITH_EDITORONLY_DATA
    if (Distance<=600.f && CVarPoseUC763.GetValueOnGameThread()>0 && UsePowerVisualUC7614())
        PreviewInverseUC763(0,nullptr,PendingKickTarget);
    if (Distance<=400.f && !bIsChargingKickRelease && bHasPendingKickHorizontalSpeedOverride &&
        PendingKickMode==ESoccerPendingKickMode::KickAndRelease)
        ScanShotUC683(PendingKickTarget,nullptr,false,bCanKick,1.f);
#endif
	// Always try the LIVE contact first, before steering, stopping or changing yaw.
	// No ETA, fixed preparation pose, stand-off timer or safety-margin prediction.
	const bool bReady6842 = bCanKick && CanExecuteImmediateChargedFootShot6AO54();
    UpdateLeadUC68791(bReady6842,bCanKick && FacingDot>=0.f && !ShotSteerUC6842.bActive);
    if (SteerRearShotUC6842(Aim,bFoot,bAligned,bCanKick,bReady6842)) return;
    if (bReady6842)
	{
		if (bHumanAerialCalibrationLog6AO1)
		{
			UE_LOG(LogTemp, Display, TEXT("[HumanShot6AO54] FIRST CONTACT distance=%.1f playerSpeed=%.1f ballSpeed=%.1f facingDot=%.3f"),
				Distance, GetVelocity().Size2D(), ControlledBall->GetBallPhysicsVelocity().Size2D(), FacingDot);
		}
		ExecutePendingKick();
		return;
	}

	// At a valid foot position, only a rearward aim (or existing re-touch cooldown)
	// may require a wait. Turn smoothly and only until the rear hemisphere clears.
	if (bFoot && bAligned)
	{
		ConsumeMovementInputVector();
		Movement->StopMovementImmediately();
        const FVector ToBall7611=Ball-Player;
        const float Local7611=FVector::DotProduct(GetActorForwardVector().GetSafeNormal2D(),ToBall7611);
        if (FacingDot<0.f || RearBallUC7611(Stride75.Mode,Local7611,ChargedKickAlignedRearTolerance))
        {
            const float Step=FMath::Clamp(GetWorld()->GetDeltaSeconds(),0.f,0.05f);
            const float Budget7611=FMath::Max(90.f,FMath::Abs(Movement->RotationRate.Yaw))*Step;
            const float Yaw7611=GetActorRotation().Yaw;
            float NewYaw=FMath::FixedTurn(Yaw7611,Aim.Rotation().Yaw,Budget7611);
            if (Stride75.Mode==3)
            {
                const float Error7611=FMath::FindDeltaAngleDegrees(Yaw7611,Aim.Rotation().Yaw);
                const float X7611=FVector::DotProduct(ToBall7611,Aim);
                const float Y7611=FVector::CrossProduct(Aim,ToBall7611).Z;
                const float Sign7611=SoccerReverseShotUC7611::Direction(Error7611,X7611,Y7611);
                const float Delta7611=SoccerReverseShotUC7611::Step(Error7611,Sign7611,Budget7611,FacingDot<0.f);
                NewYaw=Yaw7611+Delta7611;
#if WITH_EDITOR && WITH_EDITORONLY_DATA
                SOCCER_TRACE_EVENT83(this,0,INDEX_NONE,TEXT("HUMAN_UC7611_TURN"),
                    FString::Printf(TEXT("order=%u path=BASE yaw=%.2f error=%.2f localF=%.2f side=%.2f sign=%.0f delta=%.2f"),
                    OrderUC741,Yaw7611,Error7611,Local7611,Y7611,Sign7611,Delta7611));
#endif
            }
			SetActorRotation(FRotator(0.f, NewYaw, 0.f));
			if (bCanKick && CanExecuteImmediateChargedFootShot6AO54()) ExecutePendingKick();
		}
		return;
	}

	// Pursue the existing stable ball-interception point at distance, and the
	// real ball nearby. Do not force every strike into a centered back-ball pose.
	FVector Direction = ((Distance <= 220.f ? Ball : PursuitLocation) - Player).GetSafeNormal2D();
	const FVector Right = FVector::CrossProduct(FVector::UpVector, Aim).GetSafeNormal();
	const float Ahead = FVector::DotProduct(Player - Ball, Aim);
	const float Side = FVector::DotProduct(Player - Ball, Right);
	const float Clearance = Capsule->GetScaledCapsuleRadius() + ControlledBall->GetBallRadiusCm() + 8.f;
	// A true reverse kick may require getting to the other side of the ball.
	// Keep one side; no waypoint to overshoot and no repeated full-circle route.
	if (Distance <= 300.f && Ahead > FMath::Max(0.f, ChargedKickAlignedRearTolerance))
	{
		if (FreeShotSide6AO5 == 0)
		{
			FreeShotSide6AO5 = Side >= 0.f ? 1 : -1;
			if (bHumanAerialCalibrationLog6AO1)
			{
				UE_LOG(LogTemp, Display, TEXT("[HumanShot6AO54] REVERSE SIDE side=%d ahead=%.1f"), FreeShotSide6AO5, Ahead);
			}
		}
		const FVector SideDirection = Right * float(FreeShotSide6AO5);
		const float SideProgress = Side * float(FreeShotSide6AO5);
		// Clear the ball before moving behind it. Once laterally clear, advance
		// monotonically to the striking half-plane, not around a circular target.
		Direction = SideProgress < Clearance ? (SideDirection - Aim * 0.15f).GetSafeNormal2D()
			: (-Aim + SideDirection * FMath::Clamp((Clearance - SideProgress) / 100.f, -0.4f, 0.25f)).GetSafeNormal2D();
	}
	if (!Direction.IsNearlyZero()) AddMovementInput(Direction, 1.f);
}

void AThirdPersonCppCharacter::MoveTowardFreeChargedShot6AO2(const FVector& PursuitLocation, bool bCanKick)
{
	if (bImmediateChargedFootShot6AO54)
	{
		MoveTowardImmediateChargedShot6AO54(PursuitLocation, bCanKick);
		return;
	}

	UCharacterMovementComponent* Movement = GetCharacterMovement();
	const UCapsuleComponent* Capsule = GetCapsuleComponent();
	if (!Movement || !Capsule || !IsValid(ControlledBall) || !GetWorld()) return;
	bFreeChargedShotFastRun6AO3 = true;
	Movement->MaxWalkSpeed = GetEnergyAdjustedFastRunSpeed();
	const float Now = GetWorld()->GetTimeSeconds();
	const FVector Player = GetActorLocation();
	const FVector Ball = ControlledBall->GetActorLocation();
	const float Distance = FVector::Dist2D(Player, Ball);
	const float Enter = FMath::Max(2.f, FreeShotPreparationEnterCm6AO5);
	const float Exit = FMath::Max(Enter + 2.f, FreeShotPreparationExitCm6AO5);
	const float Step = FMath::Clamp(GetWorld()->GetDeltaSeconds(), 0.f, 0.05f);
	const float BallSpeed = ControlledBall->GetBallPhysicsVelocity().Size2D();
	const float Reserve = FMath::Max(ChargedKickPredictionSafetyMargin, 14.f + FMath::Min(8.f, BallSpeed * 0.04f));
	// Keep a detour as a single movement transaction, not a new route each tick.
	const bool bFollowingDetour = FreeShotDetourPhase6AO5 == 1 || FreeShotDetourPhase6AO5 == 2;
	if (bHumanAerialCalibrationLog6AO1 && Now >= HumanShotNextSpeedLog6AO4)
	{
		HumanShotNextSpeedLog6AO4 = Now + 0.25f;
		UE_LOG(LogTemp, Display, TEXT("[HumanShot6AO4] APPROACH distance=%.1f actual=%.1f max=%.1f fastRun=%.1f"),
			Distance, GetVelocity().Size2D(), Movement->MaxWalkSpeed, GetEnergyAdjustedFastRunSpeed());
	}
	if (bFreeShotPlanValid6AO5 && !FreeShotAim6AO5.Equals(PendingKickTarget, 1.f)) ResetFreeShotPlan6AO5();
	if (bFreeShotPlanValid6AO5 && !bFollowingDetour && Now >= FreeShotNextCheck6AO5)
	{
		FreeShotBallRevision6AO5 = ControlledBall->GetTrajectoryRevision();
		FreeShotNextCheck6AO5 = Now + FMath::Max(0.05f, FreeShotRecheckSeconds6AO5);
		FVector Updated;
		const float RemainingImpact = FMath::Max(0.f, FreeShotImpactTime6AO5 - Now);
		const bool bPredicted = PredictFreeShotBall6AO5(RemainingImpact, Updated);
		const bool bDrifted = !bPredicted || FVector::Dist(Updated, FreeShotContact6AO5) > FMath::Max(5.f, FreeShotPredictionDriftCm6AO5);
		bool bExpired = Now > FreeShotImpactTime6AO5 - FreeShotDelay6AO5 + 0.15f;
		if (bExpired && !bDrifted && !bFreeShotPrepared6AO5 && BallSpeed < 35.f)
		{
			// The same stationary opportunity remains valid after its estimated ETA.
			FreeShotImpactTime6AO5 = Now + FreeShotDelay6AO5 + 0.20f;
			bExpired = false;
		}
		FVector LiveImpact;
		const float GroundZ = Player.Z - Capsule->GetScaledCapsuleHalfHeight();
		const bool bStillViable = bFreeShotPrepared6AO5 &&
			PredictFreeShotBall6AO5(FreeShotDelay6AO5, LiveImpact) &&
			LiveImpact.Z - GroundZ >= HumanFootContactMinimumHeight &&
			LiveImpact.Z - GroundZ <= HumanFootContactMaximumHeight &&
			IsFreeShotContactAtPose6AO5(LiveImpact, Player, PendingKickTarget, Reserve);
		if ((bDrifted || bExpired) && !bStillViable)
		{
			if (bHumanAerialCalibrationLog6AO1)
			{
				UE_LOG(LogTemp, Display, TEXT("[HumanShot6AO5] REPLAN reason=%s plans=%d stops=%d"),
					bDrifted ? TEXT("trajectory") : TEXT("time"), FreeShotPlans6AO5, FreeShotStops6AO5);
			}
			ResetFreeShotPlan6AO5(false);
			// Do not discard the selected side / completed route on small drift.
			FreeShotNextPlan6AO5 = Now + FMath::Max(0.05f, FreeShotRecheckSeconds6AO5);
		}
	}
	if (!bFreeShotPlanValid6AO5 && !bFollowingDetour && Now >= FreeShotNextPlan6AO5)
	{
		FreeShotNextPlan6AO5 = Now + FMath::Max(0.05f, FreeShotRecheckSeconds6AO5);
		BuildFreeShotPlan6AO5(Now);
	}
	FVector Facing = bFreeShotPlanValid6AO5 ? FreeShotFacing6AO5 : (PendingKickTarget - Ball).GetSafeNormal2D();
	if (Facing.IsNearlyZero()) Facing = GetActorForwardVector().GetSafeNormal2D();
	const float Reach = FMath::Max(1.f, FMath::Min(GetHumanFootImpactMaxDistance3432(), ChargedKickAlignedMaxDistance));
	const float StandOff = FMath::Min(Reach * 0.80f, FMath::Max(1.f, HumanDribbleRepositionBehindDistance));
	// Until a real plan is available, approach from our own side of the ball.
	// Do not chase an invented point on the opposite side of the live ball.
	FVector FallbackSide = (Player - PursuitLocation).GetSafeNormal2D();
	if (FallbackSide.IsNearlyZero()) FallbackSide = -Facing;
	const float FallbackClearance = Capsule->GetScaledCapsuleRadius() + ControlledBall->GetBallRadiusCm() + 12.f;
	FVector Setup = bFreeShotPlanValid6AO5 ? FreeShotPose6AO5 : PursuitLocation + FallbackSide * FMath::Max(StandOff, FallbackClearance);
	if (!bFreeShotPlanValid6AO5 && FVector::Dist2D(Player, PursuitLocation) <= FMath::Max(StandOff, FallbackClearance)) Setup = Player;
	Setup.Z = Player.Z;
	const float Remaining = FVector::Dist2D(Player, Setup);
	const FVector ToSetup = (Setup - Player).GetSafeNormal2D();
	const float Closing = FMath::Max(0.f, FVector::DotProduct(GetVelocity(), ToSetup));
	const float CaptureRadius = FMath::Min(FMath::Max(Exit, 32.f), Enter + Closing * FMath::Max(Step, 0.035f));
	FVector ImmediateImpact;
	const float PreparationGroundZ = Player.Z - Capsule->GetScaledCapsuleHalfHeight();
	const bool bImmediateContact = bFreeShotPlanValid6AO5 &&
		PredictFreeShotBall6AO5(FreeShotDelay6AO5, ImmediateImpact) &&
		ImmediateImpact.Z - PreparationGroundZ >= HumanFootContactMinimumHeight &&
		ImmediateImpact.Z - PreparationGroundZ <= HumanFootContactMaximumHeight &&
		IsFreeShotContactAtPose6AO5(ImmediateImpact, Player, PendingKickTarget, Reserve);
	const bool bPlannedContact = bFreeShotPlanValid6AO5 &&
		IsFreeShotContactAtPose6AO5(FreeShotContact6AO5, Player, PendingKickTarget, Reserve);
	if (bFreeShotPrepared6AO5 && Remaining > FMath::Max(Exit, 32.f) && !bImmediateContact && !bPlannedContact)
	{
		bFreeShotPrepared6AO5 = false;
	}
	// A valid actual pose wins even if it is not the preferred planned point.
	// This also allows an already viable shot to end a previously necessary route.
	if (bFreeShotPlanValid6AO5 && !bFreeShotPrepared6AO5 &&
		(bImmediateContact || (bPlannedContact && Remaining <= CaptureRadius)))
	{
		bFreeShotPrepared6AO5 = true;
		if (FreeShotDetourPhase6AO5 == 1 || FreeShotDetourPhase6AO5 == 2) FreeShotDetourPhase6AO5 = 3;
		++FreeShotStops6AO5;
		ConsumeMovementInputVector();
		Movement->StopMovementImmediately();
		if (bHumanAerialCalibrationLog6AO1)
		{
			UE_LOG(LogTemp, Display, TEXT("[HumanShot6AO5] PREPARED distance=%.1f plans=%d stops=%d"), Remaining, FreeShotPlans6AO5, FreeShotStops6AO5);
		}
	}
	if (bFreeShotPrepared6AO5)
	{
		ConsumeMovementInputVector();
		const float DesiredYaw = Facing.Rotation().Yaw;
		const float NewYaw = FMath::FixedTurn(GetActorRotation().Yaw, DesiredYaw, FMath::Max(90.f, FMath::Abs(Movement->RotationRate.Yaw)) * Step);
		SetActorRotation(FRotator(0.f, NewYaw, 0.f));
		const float GroundZ = Player.Z - Capsule->GetScaledCapsuleHalfHeight();
		FVector Impact;
		if (bCanKick && FMath::Abs(FMath::FindDeltaAngleDegrees(NewYaw, DesiredYaw)) <= 8.f &&
			PredictFreeShotBall6AO5(FreeShotDelay6AO5, Impact) &&
			Impact.Z - GroundZ >= HumanFootContactMinimumHeight && Impact.Z - GroundZ <= HumanFootContactMaximumHeight &&
			IsFreeShotContactAtPose6AO5(Impact, Player, PendingKickTarget, Reserve) &&
			(FreeShotMontage6AO5 || IsBallWithinHumanFootPhysicalContact(ControlledBall)))
		{
			// The predicted contact is viable at the exact authored timer delay.
			// Do not require current contact for a montage: the impact itself
			// must still pass the original live physical and match-rule checks.
			bFreeShotCommit6AO5 = true;
			if (bHumanAerialCalibrationLog6AO1)
			{
				UE_LOG(LogTemp, Display, TEXT("[HumanShot6AO51] COMMIT plans=%d stops=%d delay=%.3f predictedDist=%.1f reserve=%.1f impact=%s montage=%s"),
					FreeShotPlans6AO5, FreeShotStops6AO5, FreeShotDelay6AO5, FVector::Dist2D(Player, Impact), Reserve,
					*Impact.ToCompactString(), *GetNameSafe(FreeShotMontage6AO5));
			}
			ExecutePendingKick();
			ResetFreeShotPlan6AO5();
		}
		return;
	}
	// Full detour is exceptional: the player must be on the outgoing side of
	// the LIVE ball (approach and strike point in opposing half planes), and
	// the segment toward the actual planned pose must cross the ball corridor.
	const FVector Right = FVector::CrossProduct(FVector::UpVector, Facing).GetSafeNormal();
	const float Clearance = Capsule->GetScaledCapsuleRadius() + ControlledBall->GetBallRadiusCm() + 12.f;
	const FVector Segment(Setup.X - Player.X, Setup.Y - Player.Y, 0.f);
	const FVector RelativeBall(Ball.X - Player.X, Ball.Y - Player.Y, 0.f);
	const float Along = FVector::DotProduct(RelativeBall, Segment) / FMath::Max(1.f, Segment.SizeSquared());
	const float SegmentGap = (RelativeBall - Segment * FMath::Clamp(Along, 0.f, 1.f)).Size();
	const float PlayerAhead = FVector::DotProduct(Player - Ball, Facing);
	const float SetupBehind = FVector::DotProduct(Ball - Setup, Facing);
	const bool bOpposite = PlayerAhead > FMath::Max(0.f, ChargedKickAlignedRearTolerance) && SetupBehind > 0.f;
	const bool bBlocked = Along > 0.f && Along < 1.f && SegmentGap < Clearance;
	const bool bNeedsDetour = bFreeShotPlanValid6AO5 && bOpposite && bBlocked;
	const float BallShift = FVector::Dist2D(Ball, FreeShotDetourAnchor6AO5);
	if (FreeShotDetourPhase6AO5 != 0 && BallShift > FMath::Max(120.f, Clearance * 1.5f))
	{
		FreeShotDetourPhase6AO5 = 0;
		ResetFreeShotPlan6AO5(false);
		FreeShotNextPlan6AO5 = Now;
		return;
	}
	if (FreeShotDetourPhase6AO5 == 0 && bNeedsDetour && Distance < 300.f)
	{
		if (FreeShotSide6AO5 == 0) FreeShotSide6AO5 = FVector::DotProduct(Player - Ball, Right) >= 0.f ? 1 : -1;
		const FVector SideOffset = Right * float(FreeShotSide6AO5) * (Clearance + 35.f);
		FreeShotDetourAnchor6AO5 = Ball;
		FreeShotDetour6AO5 = Ball + Facing * FMath::Max(0.f, PlayerAhead) + SideOffset;
		FreeShotDetourBehind6AO5 = Ball - Facing * (Clearance + 20.f) + SideOffset;
		FreeShotDetour6AO5.Z = Player.Z;
		FreeShotDetourBehind6AO5.Z = Player.Z;
		FreeShotDetourPhase6AO5 = 1;
		if (bHumanAerialCalibrationLog6AO1)
		{
			UE_LOG(LogTemp, Display, TEXT("[HumanShot6AO52] ROUTE START opposite=1 side=%d ahead=%.1f gap=%.1f"), FreeShotSide6AO5, PlayerAhead, SegmentGap);
		}
	}
	if (FreeShotDetourPhase6AO5 == 1 || FreeShotDetourPhase6AO5 == 2)
	{
		// Fixed geometric gates: do not turn back to touch an overshot waypoint.
		FVector Back = (FreeShotDetourBehind6AO5 - FreeShotDetour6AO5).GetSafeNormal2D();
		if (Back.IsNearlyZero()) Back = -Facing;
		const FVector Side = FVector::CrossProduct(FVector::UpVector, -Back).GetSafeNormal() * float(FreeShotSide6AO5);
		const FVector FromAnchor = Player - FreeShotDetourAnchor6AO5;
		const float LateralProgress = FVector::DotProduct(FromAnchor, Side);
		const float BackProgress = FVector::DotProduct(FromAnchor, Back);
		// Leave the route as soon as a direct approach is safe; no compulsory
		// second waypoint or full arc if the ball has moved out of the way.
		if (!bBlocked || PlayerAhead <= -Clearance || (FreeShotDetourPhase6AO5 == 2 && BackProgress >= Clearance))
		{
			FreeShotDetourPhase6AO5 = 3;
			ResetFreeShotPlan6AO5(false);
			FreeShotNextPlan6AO5 = Now;
			if (bHumanAerialCalibrationLog6AO1)
			{
				UE_LOG(LogTemp, Display, TEXT("[HumanShot6AO52] ROUTE COMPLETE side=%d ahead=%.1f"), FreeShotSide6AO5, PlayerAhead);
			}
			return;
		}
		if (FreeShotDetourPhase6AO5 == 1 && LateralProgress >= Clearance + 15.f)
		{
			FreeShotDetourPhase6AO5 = 2;
			if (bHumanAerialCalibrationLog6AO1)
			{
				UE_LOG(LogTemp, Display, TEXT("[HumanShot6AO52] ROUTE SIDE CLEARED lateral=%.1f"), LateralProgress);
			}
		}
		const float Correction = FMath::Clamp((Clearance + 35.f - LateralProgress) / 120.f, -0.25f, 0.60f);
		const FVector RouteDirection = FreeShotDetourPhase6AO5 == 1 ? Side : (Back + Side * Correction).GetSafeNormal2D();
		AddMovementInput(RouteDirection, 1.f);
		return;
	}
	// The planned pose itself already accounts for lateral approach. Do not
	// manufacture a tangent around the ball for ordinary forward/diagonal kicks.
	const FVector Direction = (Setup - Player).GetSafeNormal2D();
	if (!Direction.IsNearlyZero() && Remaining > (bFreeShotPlanValid6AO5 ? 2.f : Enter))
	{
		const FVector Velocity2D(GetVelocity().X, GetVelocity().Y, 0.f);
		const FVector LateralVelocity = Velocity2D - Direction * FVector::DotProduct(Velocity2D, Direction);
		const float SteeringScale = FMath::Clamp(1.f - Remaining / 350.f, 0.f, 1.f);
		const FVector Steering = (Direction - LateralVelocity * (SteeringScale * 0.8f / FMath::Max(1.f, Movement->MaxWalkSpeed))).GetSafeNormal2D();
		AddMovementInput(Steering.IsNearlyZero() ? Direction : Steering, 1.f);
	}
	else if (!bFreeShotPlanValid6AO5)
	{
		Movement->StopMovementImmediately();
	}
}

void AThirdPersonCppCharacter::MoveTowardAerialPreparation()
{
	FVector PreparationLocation;
	float AcceptanceRadius = 45.0f;

	if (!GetAerialPreparationTarget(
		PreparationLocation,
		AcceptanceRadius
	))
	{
		CancelAerialAction();
		return;
	}

	PreparationLocation.Z = GetActorLocation().Z;

	FVector ToPreparation =
		PreparationLocation - GetActorLocation();
	ToPreparation.Z = 0.0f;

	const float DistanceToPreparation = ToPreparation.Size();

	if (DistanceToPreparation <= AcceptanceRadius)
	{
		if (UCharacterMovementComponent* Movement = GetCharacterMovement())
		{
			Movement->StopMovementImmediately();
		}

		return;
	}

	const FVector MoveDirection = ToPreparation.GetSafeNormal();

	if (MoveDirection.IsNearlyZero())
	{
		return;
	}

	AddMovementInput(MoveDirection, 1.0f);

	FRotator TargetRotation = MoveDirection.Rotation();
	TargetRotation.Pitch = 0.0f;
	TargetRotation.Roll = 0.0f;
	SetActorRotation(TargetRotation);
}

bool AThirdPersonCppCharacter::HasPendingHumanAerialPass6AO1() const
{
	if (auto* Rondo = ASoccerRondoGameMode::Find(this)) return Rondo->IsWaitingForAerialPass(this);

    const ASoccerTrainingMovementGameMode6B* Training = GetWorld()
        ? Cast<ASoccerTrainingMovementGameMode6B>(GetWorld()->GetAuthGameMode()) : nullptr;
    if (Training) return Training->HasPendingAerialPass6AO1();
    if (!IsValid(MatchManager) || MatchManager->GetActiveHumanPassRequestType() != ESoccerHumanPassRequestType::AerialHeader)
        return false;
    const ASoccerCharacterBase* Possessor = MatchManager->GetPossessingCharacter();
    return IsValid(Possessor) && Possessor != this && Possessor->GetTeam() == GetTeam();
}

bool AThirdPersonCppCharacter::HasHumanAirborneBall6AO1() const
{
    if (!IsValid(ControlledBall)) return false;
    const UCapsuleComponent* Capsule = GetCapsuleComponent();
    const float GroundZ = GetActorLocation().Z - (Capsule ? Capsule->GetScaledCapsuleHalfHeight() : 96.f);
    const FVector BallVelocity = ControlledBall->GetBallPhysicsVelocity();
    return ControlledBall->GetActorLocation().Z - GroundZ >= FMath::Max(0.f, HumanJumpHeaderArmMinimumBallHeight) ||
        FMath::Abs(BallVelocity.Z) >= FMath::Max(0.f, HumanJumpHeaderArmMinimumVerticalSpeed);
}

void AThirdPersonCppCharacter::RetryHumanAerialReception6AO1()
{
    // Only an existing user request may initiate an aerial action. Ordinary
    // autopass recovery and ground movement must not trigger automatic headers.
    if (bHumanJumpHeaderRequestActive || bIsChargingKickRelease || bIsAutoPassFollowActive ||
        bIsHumanStealAttemptActive || IsAerialActionQueuedOrPlaying() || !GetWorld() ||
        !HasHumanAirborneBall6AO1() || !IsHumanBallActionAllowedNow()) return;
    const bool bControlRequested = bInitialClickControlledReceptionPending && PendingKickMode == ESoccerPendingKickMode::None;
    const bool bRedirectRequested = PendingKickMode == ESoccerPendingKickMode::KickAndFollow;
    if (!bControlRequested && !bRedirectRequested) return;
    const float Now = GetWorld()->GetTimeSeconds();
    if (Now < HumanAerialNextRetry6AO1) return;
    HumanAerialNextRetry6AO1 = Now + FMath::Max(0.02f, HumanAerialReceptionRetryInterval6AO1);
    if (bControlRequested)
    {
        if (!TryStartHumanAerialApproach(ESoccerAerialActionIntent::Control))
            TryStartHumanAerialApproach(ESoccerAerialActionIntent::Automatic);
    }
    else if (!TryStartHumanAerialApproach(ESoccerAerialActionIntent::StandingHeaderRedirect))
        TryStartHumanAerialApproach(ESoccerAerialActionIntent::ActiveHeader);
}

void AThirdPersonCppCharacter::LogHumanAerialPhase6AO1()
{
    if (!bHumanAerialCalibrationLog6AO1 || !GetWorld()) return;
    const ESoccerAerialActionPhase Phase = GetAerialActionPhase();
    if (Phase != HumanAerialLastPhase6AO1)
    {
        if (Phase == ESoccerAerialActionPhase::None)
        {
            UE_LOG(LogTemp, Display, TEXT("[HumanAerial6AO1] END previousPhase=%d contact=%d"), int32(HumanAerialLastPhase6AO1), bHumanAerialContactSeen6AO1);
        }
        else
        {
            const FSoccerAerialInterceptionPlan& Plan = GetQueuedAerialPlan();
            UE_LOG(LogTemp, Display, TEXT("[HumanAerial6AO1] PHASE from=%d to=%d action=%d surface=%d prepDist=%.1f arrival=%.3f startDelay=%.3f margin=%.3f"),
                int32(HumanAerialLastPhase6AO1), int32(Phase), int32(Plan.ActionType), int32(Plan.PlannedContactSurface),
                FVector::Dist2D(GetActorLocation(), Plan.PreparationLocation), Plan.BallArrivalTime, Plan.MontageStartDelay, Plan.PreparationArrivalMargin);
        }
        HumanAerialLastPhase6AO1 = Phase;
    }
    if (Phase != ESoccerAerialActionPhase::Playing || bHumanAerialContactSeen6AO1) return;
    FSoccerAerialDebugSnapshot Snapshot;
    const float Now = GetWorld()->GetTimeSeconds();
    if (Now >= HumanAerialNextContactLog6AO1 && GetAerialDebugSnapshot(Snapshot))
    {
        HumanAerialNextContactLog6AO1 = Now + 0.08f;
        UE_LOG(LogTemp, Display, TEXT("[HumanAerial6AO1] MONTAGE action=%d pos=%.3f window=%d headDist=%.1f chestDist=%.1f ballRadius=%.1f headRadius=%.1f chestRadius=%.1f tolerance=%.1f playDuration=%.3f"),
            int32(Snapshot.ActionType), Snapshot.MontagePosition, Snapshot.bContactWindowActive,
            Snapshot.BallToHeadDistance, Snapshot.BallToChestDistance, Snapshot.BallRadius,
            Snapshot.HeadContactRadius, Snapshot.ChestContactRadius, Snapshot.ExtraTolerance, Snapshot.MontagePlayReturnedDuration);
    }
}

bool AThirdPersonCppCharacter::TryStartHumanAerialApproach(ESoccerAerialActionIntent Intent)
{
    if (!IsValid(ControlledBall) || IsAerialActionLocked() || IsTackleActive() || IsTackleFallReactionActive()) return false;
    if (HasPendingHumanAerialPass6AO1()) return false;
    if (IsAerialActionApproaching() || IsAerialActionWaitingToStart())
    {
        if (Intent == ESoccerAerialActionIntent::Automatic) return true;
        return TryChangeQueuedAerialActionIntent(Intent);
    }
    // Expose planning failure separately from queue rejection; use exactly the
    // shared planner and queue used by the original match implementation.
    FSoccerAerialInterceptionPlan Plan;
    const bool bPredictable = ControlledBall->IsAvailableForTrajectoryPrediction();
    const bool bFound = bPredictable && FindBestAerialInterceptionPlan(ControlledBall, Intent, Plan);
    const bool bQueued = bFound && TryStartAerialActionApproachForPlan(Plan, Intent);
    if (bQueued)
    {
        bHumanAerialContactSeen6AO1 = false;
        HumanAerialNextContactLog6AO1 = -1.f;
        if (bHumanAerialCalibrationLog6AO1 && Plan.ActionType == ESoccerAerialActionType::JumpHeaderKick)
        {
            const FVector IncomingFacing6AO4 = -Plan.PredictedIncomingBallVelocity.GetSafeNormal2D();
            const float Turn6AO4 = FMath::FindDeltaAngleDegrees(IncomingFacing6AO4.Rotation().Yaw, Plan.FacingDirection.Rotation().Yaw);
            UE_LOG(LogTemp, Display, TEXT("[HumanHeader6AO4] PLAN FACING turnFromIncoming=%.1f facing=%s prep=%s margin=%.3f"),
                Turn6AO4, *Plan.FacingDirection.ToCompactString(), *Plan.PreparationLocation.ToCompactString(), Plan.PreparationArrivalMargin);
        }
    }
    if (bHumanAerialCalibrationLog6AO1 && GetWorld() && (bQueued || GetWorld()->GetTimeSeconds() >= HumanAerialNextLog6AO1))
    {
        HumanAerialNextLog6AO1 = GetWorld()->GetTimeSeconds() + 0.30f;
        const UCapsuleComponent* Capsule = GetCapsuleComponent();
        const float GroundZ = GetActorLocation().Z - (Capsule ? Capsule->GetScaledCapsuleHalfHeight() : 96.f);
        UAnimInstance* Anim = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr;
        UE_LOG(LogTemp, Display, TEXT("[HumanAerial6AO1] %s intent=%d predictable=%d height=%.1f ballV=%s playerV=%.1f range=%.1f action=%d surface=%d arrival=%.3f prep=%.3f margin=%.3f montage=%s anim=%d busy=%d"),
            bQueued ? TEXT("PLAN QUEUED") : bFound ? TEXT("QUEUE REJECTED") : TEXT("NO PLAN"), int32(Intent), bPredictable,
            ControlledBall->GetActorLocation().Z - GroundZ, *ControlledBall->GetBallPhysicsVelocity().ToCompactString(), GetVelocity().Size2D(),
            FVector::Dist2D(GetActorLocation(), ControlledBall->GetActorLocation()), int32(Plan.ActionType), int32(Plan.PlannedContactSurface),
            Plan.BallArrivalTime, Plan.PlayerArrivalTime, Plan.PreparationArrivalMargin, *GetNameSafe(GetAerialMontage(Plan.ActionType)), Anim != nullptr, Anim && Anim->IsAnyMontagePlaying());
        if (!bFound && bPredictable)
        {
            TArray<FSoccerBallTrajectorySample> Samples;
            if (ControlledBall->BuildPredictedTrajectory(AerialPredictionHorizon, AerialPredictionSampleInterval, Samples) && Samples.Num() > 0)
            {
                float MaxHeight = 0.f;
                float LastAboveBody = -1.f;
                for (const FSoccerBallTrajectorySample& Sample : Samples)
                {
                    const float Height = Sample.Location.Z - GroundZ;
                    MaxHeight = FMath::Max(MaxHeight, Height);
                    if (Height >= HumanJumpHeaderArmMinimumBallHeight) LastAboveBody = Sample.TimeFromNow;
                }
                UE_LOG(LogTemp, Display, TEXT("[HumanAerial6AO1] TRAJECTORY samples=%d maxHeight=%.1f lastAboveBody=%.3f horizon=%.3f"),
                    Samples.Num(), MaxHeight, LastAboveBody, Samples.Last().TimeFromNow);
            }
            else UE_LOG(LogTemp, Display, TEXT("[HumanAerial6AO1] TRAJECTORY unavailable"));
        }
    }
    return bQueued;
}

bool AThirdPersonCppCharacter::ShouldArmHumanJumpHeaderFromCurrentBall() const
{
	if (
		!IsValid(ControlledBall) ||
		bIsHumanStealAttemptActive ||
		SoccerControlState == ESoccerPlayerControlState::PossessingBall ||
		SoccerControlState == ESoccerPlayerControlState::Kicking ||
		SoccerControlState == ESoccerPlayerControlState::DribbleTurning
	)
	{
		return false;
	}

	/*
	 * An active aerial request is the strongest signal: the player explicitly
	 * asked a teammate to send a ball for a header. Keep this independent from
	 * the exact first physics frame after the kick.
	 */
	if (
		IsValid(MatchManager) &&
		MatchManager->GetActiveHumanPassRequestType() ==
			ESoccerHumanPassRequestType::AerialHeader
	)
	{
		return true;
	}

	return HasPendingHumanAerialPass6AO1() || HasHumanAirborneBall6AO1();
}

bool AThirdPersonCppCharacter::ArmHumanJumpHeaderRequestFromCurrentInput()
{
	if (!ShouldArmHumanJumpHeaderFromCurrentBall())
	{
		return false;
	}

	FVector FieldLocation;

	if (!GetMouseFieldLocation(FieldLocation))
	{
		return false;
	}

	UWorld* World = GetWorld();

	if (World == nullptr)
	{
		return false;
	}

	ActivateHumanBallClaim();

	const float InitialChargePercent = GetCurrentKickChargePercent();
	const float InitialHorizontalSpeed = FMath::Lerp(
		KickChargeMinHorizontalSpeed,
		KickChargeMaxHorizontalSpeed,
		InitialChargePercent
	);

	PendingKickMode = ESoccerPendingKickMode::KickAndRelease;
	PendingKickTarget = FieldLocation;
	bHasPendingKickHorizontalSpeedOverride = true;
	PendingKickHorizontalSpeedOverride = InitialHorizontalSpeed;

	bHumanJumpHeaderRequestActive = true;
	bHumanStandingHeaderFallback6AO1 = false;
	bHumanJumpHeaderMontageStarted = false;
	if (bHumanAerialCalibrationLog6AO1)
		UE_LOG(LogTemp, Display, TEXT("[HumanAerial6AO1] REQUEST RIGHT pendingPass=%d"), HasPendingHumanAerialPass6AO1());
	HumanJumpHeaderRequestStartWorldTime = World->GetTimeSeconds();
	HumanJumpHeaderPlanSearchAccumulator =
		FMath::Max(0.01f, HumanJumpHeaderPlanSearchInterval);

	// Press only arms the charged action and gives the jump-header planner a
	// provisional internal target. The visible release target belongs strictly
	// to button release (FinishChargedKickRelease), matching normal charged kicks.
	HideAutoPassTargetMarker();
	HideReleaseTargetMarker();
	ArmChaseCancelIgnoreForCurrentMovementInput();

	if (SoccerControlState == ESoccerPlayerControlState::Manual)
	{
		EnterChasingBall();
	}

	/* Wait for the teammate's delivery, rather than plan from its dribble. */
	if (!HasPendingHumanAerialPass6AO1())
	{
		TryStartOrUpdateHumanJumpHeaderRequest(
			PendingKickTarget,
			PendingKickHorizontalSpeedOverride
		);
	}

	return true;
}

bool AThirdPersonCppCharacter::TryStartOrUpdateHumanJumpHeaderRequest(
	const FVector& TargetLocation,
	float ChargedHorizontalSpeed
)
{
	if (
		!IsValid(ControlledBall) ||
		TargetLocation.IsNearlyZero() ||
		ChargedHorizontalSpeed <= 0.0f ||
		bIsHumanStealAttemptActive ||
		SoccerControlState == ESoccerPlayerControlState::PossessingBall ||
		SoccerControlState == ESoccerPlayerControlState::Kicking ||
		SoccerControlState == ESoccerPlayerControlState::DribbleTurning
	)
	{
		return false;
	}

	if (
		!bHumanJumpHeaderRequestActive &&
		!ShouldArmHumanJumpHeaderFromCurrentBall()
	)
	{
		return false;
	}

	PendingKickMode = ESoccerPendingKickMode::KickAndRelease;
	PendingKickTarget = TargetLocation;
	bHasPendingKickHorizontalSpeedOverride = true;
	PendingKickHorizontalSpeedOverride = ChargedHorizontalSpeed;

	if (!bHumanJumpHeaderRequestActive)
	{
		UWorld* World = GetWorld();
		bHumanJumpHeaderRequestActive = true;
		bHumanStandingHeaderFallback6AO1 = false;
		bHumanJumpHeaderMontageStarted = false;
		HumanJumpHeaderRequestStartWorldTime =
			World != nullptr ? World->GetTimeSeconds() : 0.0f;
		if (SoccerControlState == ESoccerPlayerControlState::Manual) EnterChasingBall();
	}

	/* Once Playing, only target/power updates are allowed. */
	if (IsAerialActionLocked())
	{
		return
			GetActiveAerialActionType() ==
				ESoccerAerialActionType::JumpHeaderKick;
	}

	if ((IsAerialActionApproaching() || IsAerialActionWaitingToStart()) &&
		GetActiveAerialActionType() == ESoccerAerialActionType::JumpHeaderKick)
		return true; // live aim/charge changed, not the physical incoming plan

	bool bQueued = false;

	if (IsAerialActionApproaching() || IsAerialActionWaitingToStart())
	{
		bQueued = TryChangeQueuedAerialActionIntent(
			ESoccerAerialActionIntent::ActiveHeader
		);
	}
	else
	{
		bQueued = TryStartHumanAerialApproach(
			ESoccerAerialActionIntent::ActiveHeader
		);
	}

	if (!bQueued || GetActiveAerialActionType() != ESoccerAerialActionType::JumpHeaderKick)
	{
		// A low or already descending ball may permit a standing header but
		// not the longer jump montage. Only on button release, keep the same
		// requested target and use the existing passive standing redirect.
		if (bIsChargingKickRelease || !HasHumanAirborneBall6AO1() ||
			!TryStartHumanAerialApproach(ESoccerAerialActionIntent::StandingHeaderRedirect) ||
			GetActiveAerialActionType() != ESoccerAerialActionType::StandingControl)
			return false;
		bHumanStandingHeaderFallback6AO1 = true;
		if (bHumanAerialCalibrationLog6AO1)
			UE_LOG(LogTemp, Display, TEXT("[HumanAerial6AO1] STANDING HEADER FALLBACK"));
	}

	HideAutoPassTargetMarker();
	ArmChaseCancelIgnoreForCurrentMovementInput();

	if (SoccerControlState == ESoccerPlayerControlState::Manual)
	{
		EnterChasingBall();
	}

	return true;
}

void AThirdPersonCppCharacter::UpdateHumanJumpHeaderRequestLifecycle(
	float DeltaTime
)
{
	if (!bHumanJumpHeaderRequestActive)
	{
		return;
	}

	if (IsTackleActive() || IsTackleFallReactionActive())
	{
		ClearHumanJumpHeaderRequest(true, true);
		return;
	}
	const ESoccerAerialActionPhase Phase = GetAerialActionPhase();

	if (Phase == ESoccerAerialActionPhase::Playing)
	{
		bHumanJumpHeaderMontageStarted = true;
		return;
	}

	if (
		Phase == ESoccerAerialActionPhase::Approaching ||
		Phase == ESoccerAerialActionPhase::WaitingToStart
	)
	{
		/* Preserve the selected jump or physically viable standing redirect. */
		if (
			GetActiveAerialActionType() != ESoccerAerialActionType::JumpHeaderKick &&
			!(bHumanStandingHeaderFallback6AO1 && GetActiveAerialActionType() == ESoccerAerialActionType::StandingControl)
		)
		{
			CancelAerialAction();
		}
		else
		{
			return;
		}
	}

	if (GetAerialActionPhase() != ESoccerAerialActionPhase::None)
	{
		return;
	}

	/* The montage existed and ended without OnAerialBallContactResolved. */
	if (bHumanJumpHeaderMontageStarted)
	{
		if (bHumanAerialCalibrationLog6AO1) UE_LOG(LogTemp, Display, TEXT("[HumanAerial6AO1] MONTAGE ENDED WITHOUT CONTACT"));
		if (HasRondoReleasedKick10())
		{
			ClearHumanJumpHeaderRequest(false, false);
			EnterChasingBall();
			ActivateHumanBallClaim();
			UE_LOG(LogTemp,Display,TEXT("[Rondo10] SHOT RESUME aerial montage missed"));
			return;
		}
		ClearHumanJumpHeaderRequest(true, true);

		if (
			bReturnToManualControlWhenHumanJumpHeaderPlanIsLost &&
			SoccerControlState == ESoccerPlayerControlState::ChasingBall
		)
		{
			EnterManualControl();
		}

		return;
	}

	UWorld* World = GetWorld();

	if (
		World == nullptr ||
		!IsValid(ControlledBall) ||
		SoccerControlState == ESoccerPlayerControlState::PossessingBall
	)
	{
		ClearHumanJumpHeaderRequest(true, true);
		return;
	}

	const bool bWaitingForPass6AO1 = HasPendingHumanAerialPass6AO1();
	// Training can wait for the requested delivery without using up the flight search time.
	// In matches, preserve the existing bounded request timeout.
	if (bWaitingForPass6AO1 && !IsValid(MatchManager))
	{
		HumanJumpHeaderRequestStartWorldTime = World->GetTimeSeconds();
		return;
	}
	const float Elapsed =
		HumanJumpHeaderRequestStartWorldTime >= 0.0f
		? World->GetTimeSeconds() - HumanJumpHeaderRequestStartWorldTime
		: 0.0f;

	if (Elapsed > FMath::Max(0.1f, HumanJumpHeaderPlanSearchTimeout))
	{
		if (bHumanAerialCalibrationLog6AO1) UE_LOG(LogTemp, Display, TEXT("[HumanAerial6AO1] SEARCH TIMEOUT"));
		if (HasRondoReleasedKick10())
		{
			ClearHumanJumpHeaderRequest(false, false);
			EnterChasingBall();
			ActivateHumanBallClaim();
			UE_LOG(LogTemp,Display,TEXT("[Rondo10] SHOT RESUME aerial search ended"));
			return;
		}
		if (!bIsChargingKickRelease && PendingKickMode == ESoccerPendingKickMode::KickAndRelease && !HasHumanAirborneBall6AO1())
		{
			ClearHumanJumpHeaderRequest(false, false);
			return;
		}
		ClearHumanJumpHeaderRequest(true, true);

		if (
			bReturnToManualControlWhenHumanJumpHeaderPlanIsLost &&
			SoccerControlState == ESoccerPlayerControlState::ChasingBall
		)
		{
			EnterManualControl();
		}

		return;
	}

	if (bWaitingForPass6AO1) return;

	HumanJumpHeaderPlanSearchAccumulator += DeltaTime;

	if (
		HumanJumpHeaderPlanSearchAccumulator <
			FMath::Max(0.01f, HumanJumpHeaderPlanSearchInterval)
	)
	{
		return;
	}

	HumanJumpHeaderPlanSearchAccumulator = 0.0f;

	float RequestedSpeed = PendingKickHorizontalSpeedOverride;

	if (bIsChargingKickRelease)
	{
		FVector LiveAim;
		if (GetMouseFieldLocation(LiveAim)) PendingKickTarget = LiveAim;
		RequestedSpeed = FMath::Lerp(
			KickChargeMinHorizontalSpeed,
			KickChargeMaxHorizontalSpeed,
			GetCurrentKickChargePercent()
		);
		PendingKickHorizontalSpeedOverride = RequestedSpeed;
	}

	TryStartOrUpdateHumanJumpHeaderRequest(
		PendingKickTarget,
		RequestedSpeed
	);
}

void AThirdPersonCppCharacter::ClearHumanJumpHeaderRequest(
	bool bClearPendingKick,
	bool bHideTargetMarker
)
{
	bHumanJumpHeaderRequestActive = false;
	bHumanStandingHeaderFallback6AO1 = false;
	bHumanJumpHeaderMontageStarted = false;
	HumanJumpHeaderRequestStartWorldTime = -1.0f;
	HumanJumpHeaderPlanSearchAccumulator = 0.0f;

	if (bClearPendingKick)
	{
		PendingKickMode = ESoccerPendingKickMode::None;
		PendingKickTarget = FVector::ZeroVector;
		bHasPendingKickHorizontalSpeedOverride = false;
		PendingKickHorizontalSpeedOverride = 0.0f;
		bIsChargingKickRelease = false;
	}

	if (bHideTargetMarker)
	{
		HideAutoPassTargetMarker();
		HideReleaseTargetMarker();
	}
}

void AThirdPersonCppCharacter::CancelBallChaseByManualInput()
{
	if (SoccerControlState != ESoccerPlayerControlState::ChasingBall &&
		!(SoccerControlState == ESoccerPlayerControlState::Manual && HasRondoReleasedKick10()))
	{
		return;
	}

	if (HasRondoReleasedKick10())
	{
		UE_LOG(LogTemp, Display, TEXT("[Rondo10] SHOT CANCEL reason=ManualOverride"));
		// Tick processes an active steal before manual locomotion. Cancel it
		// together with the shot, so it cannot resume the automatic chase.
		ClearHumanStealAttemptOnly();
		RondoNextStealRetry10 = -1.f;
	}
	RondoReleasedKickDeadline10 = -1.f;
	CancelAerialAction();
	ClearHumanJumpHeaderRequest(true, true);
	EnterManualControl();

	PendingKickMode = ESoccerPendingKickMode::None;
	PendingKickTarget = FVector::ZeroVector;

	HideAutoPassTargetMarker();
	HideReleaseTargetMarker();

	bIgnoreChaseCancelUntilMovementInputChanges = false;
	IgnoredMovementInputForChaseCancel = FVector2D::ZeroVector;

	bIsChargingKickRelease = false;
	bHasPendingKickHorizontalSpeedOverride = false;
	PendingKickHorizontalSpeedOverride = 0.0f;

	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(
			-1,
			1.2f,
			FColor::Orange,
			TEXT("Auto-control cancelado: control manual")
		);
	}
}

FVector2D AThirdPersonCppCharacter::GetCurrentMovementInputVector() const
{
	float ForwardValue = LastMoveForwardInputValue;
	float RightValue = LastMoveRightInputValue;

	if (FMath::Abs(ForwardValue) <= MovementInputCancelDeadZone)
	{
		ForwardValue = 0.0f;
	}

	if (FMath::Abs(RightValue) <= MovementInputCancelDeadZone)
	{
		RightValue = 0.0f;
	}

	return FVector2D(ForwardValue, RightValue);
}

FVector AThirdPersonCppCharacter::GetRequestedPassMovementInputWorld() const
{
	if (Controller == nullptr || IsTackleActive() || IsTackleFallReactionActive() ||
		IsAerialActionLocked() || SoccerControlState != ESoccerPlayerControlState::Manual ||
		(IsValid(MatchManager) && MatchManager->IsHumanThrowInMovementLocked(this)))
	{
		return FVector::ZeroVector;
	}

	const FVector2D Input = GetCurrentMovementInputVector();
	const FRotator YawRotation(0.0f, Controller->GetControlRotation().Yaw, 0.0f);
	const FVector Forward = bCameraQuickViewActive
		? GetActorForwardVector().GetSafeNormal2D()
		: FRotationMatrix(YawRotation).GetUnitAxis(EAxis::X);
	const FVector Right = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::Y);
	FVector WorldInput = Forward * Input.X + Right * Input.Y;
	WorldInput.Z = 0.0f;
	return WorldInput.GetClampedToMaxSize(1.0f);
}

bool AThirdPersonCppCharacter::ShouldMovementInputCancelChase()
{
	// A new manual movement input can cancel a released Rondo shot too.
	// Keep the existing protection for input already held at button release.
	if (!bIgnoreChaseCancelUntilMovementInputChanges)
	{
		return true;
	}

	const FVector2D CurrentMovementInput = GetCurrentMovementInputVector();

	// Si el jugador soltï¿½ las teclas/stick que estaban presionadas
	// cuando soltï¿½ el click derecho, dejamos de ignorar futuros inputs.
	if (CurrentMovementInput.Size() <= MovementInputCancelDeadZone)
	{
		bIgnoreChaseCancelUntilMovementInputChanges = false;
		IgnoredMovementInputForChaseCancel = FVector2D::ZeroVector;
		return false;
	}

	const float InputChangeAmount =
		(CurrentMovementInput - IgnoredMovementInputForChaseCancel).Size();

	// Si cambiï¿½ el input mientras iba hacia la pelota,
	// eso sï¿½ cuenta como intenciï¿½n nueva de cancelar.
	if (InputChangeAmount >= MovementInputChangeCancelThreshold)
	{
		bIgnoreChaseCancelUntilMovementInputChanges = false;
		IgnoredMovementInputForChaseCancel = FVector2D::ZeroVector;
		return true;
	}

	// Sigue siendo el mismo input que ya estaba presionado antes
	// de soltar el click derecho. No cancelamos.
	return false;
}

void AThirdPersonCppCharacter::ArmChaseCancelIgnoreForCurrentMovementInput()
{
	const FVector2D CurrentMovementInput = GetCurrentMovementInputVector();

	if (CurrentMovementInput.Size() > MovementInputCancelDeadZone)
	{
		bIgnoreChaseCancelUntilMovementInputChanges = true;
		IgnoredMovementInputForChaseCancel = CurrentMovementInput;
	}
	else
	{
		bIgnoreChaseCancelUntilMovementInputChanges = false;
		IgnoredMovementInputForChaseCancel = FVector2D::ZeroVector;
	}
}

void AThirdPersonCppCharacter::UpdateChaseCancelIgnoreAfterInputChanged()
{
	if (!bIgnoreChaseCancelUntilMovementInputChanges)
	{
		return;
	}

	if (SoccerControlState != ESoccerPlayerControlState::ChasingBall &&
		!(SoccerControlState == ESoccerPlayerControlState::Manual && HasRondoReleasedKick10()))
	{
		return;
	}

	const FVector2D CurrentMovementInput = GetCurrentMovementInputVector();

	if (CurrentMovementInput.Size() <= MovementInputCancelDeadZone)
	{
		bIgnoreChaseCancelUntilMovementInputChanges = false;
		IgnoredMovementInputForChaseCancel = FVector2D::ZeroVector;
	}
}

void AThirdPersonCppCharacter::PossessBall()
{
	if (IsAerialActionApproaching() || IsAerialActionWaitingToStart())
	{
		CancelAerialAction();
	}

	if (ControlledBall == nullptr)
	{
		return;
	}

	if (!IsValid(MatchManager))
	{
		FindMatchManager();
	}

	if (
		IsValid(MatchManager) &&
		!MatchManager->CanCharacterTouchBallNow(this)
		)
	{
		return;
	}

	// Open-play control can only begin from real foot contact. A caller being
	// close in 2D is not enough: the live rigid body may still be beyond the
	// player's reach or passing overhead.
	if (!IsBallWithinHumanFootPhysicalContact(ControlledBall))
	{
		return;
	}

	if (auto* Rondo = ASoccerRondoGameMode::Find(this))
		if (!Rondo->CanHumanClaim(this)) return;
	ResetAutoPassRecovery34392(TEXT("POSSESSED"));
	ClearAutoPassFollowState();
	ClearBallPursuitTarget();
	ClearHumanBallClaim();
	ClearHumanDribbleRepositionState();
	bHumanPhysicalActionRetainsLogicalPossession = false;

	SoccerControlState = ESoccerPlayerControlState::PossessingBall;
	PendingKickMode = ESoccerPendingKickMode::None;

	GetCharacterMovement()->MaxWalkSpeed = SelectedMovementSpeed;

	CurrentDribbleDirection = GetActorForwardVector();
	CurrentDribbleDirection.Z = 0.0f;
	CurrentDribbleDirection = CurrentDribbleDirection.GetSafeNormal();

	DesiredDribbleDirection = CurrentDribbleDirection;
	bHasDesiredDribbleDirection = true;

	PendingDribbleInputDirection = FVector::ZeroVector;
	LastDribbleTouchTime = -1000.0f;
	bCanDribbleTouch = true;

	if (ControlledBall != nullptr)
	{
		LastDribbleTouchBallLocation = ControlledBall->GetActorLocation();
	}
	else
	{
		LastDribbleTouchBallLocation = FVector::ZeroVector;
	}

	// Foot possession is logical only. The ball keeps its rigid-body velocity,
	// damping and spin; subsequent control comes from real dribble touches.
	ControlledBall->SetPossessed(false);
	ASoccerRondoGameMode::Report(this, ControlledBall, ERondoContact::Control, ControlledBall->GetActorLocation());
	LogHumanPossessionDebugEvent(
		TEXT("ACQUIRE"),
		TEXT("FootContactAccepted"),
		CurrentDribbleDirection
	);

	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(
			-1,
			1.5f,
			FColor::Green,
			TEXT("Jugador posee la pelota")
		);
	}
}

void AThirdPersonCppCharacter::ReleaseBallForAISteal()
{
	ResetAutoPassRecovery34392(TEXT("STEAL"));
	if (bAutoPassCarry34392) CancelReceptionCarryForAction34392(TEXT("STEAL"));
    AbortHumanTurnContact34();
	const bool bResumeRondoShot = HasRondoReleasedKick10();
	const FVector SavedRondoTarget = PendingKickTarget;
	const float SavedRondoPower = PendingKickHorizontalSpeedOverride;
	LogHumanPossessionDebugEvent(
		TEXT("RELEASE"),
		TEXT("AIStealCompleted"),
		DesiredDribbleDirection
	);

	ClearHumanStealAttemptOnly();
	ClearAutoPassFollowState();
	ClearHumanJumpHeaderRequest(true, true);
	ClearHumanBallClaim();

	PendingKickMode = ESoccerPendingKickMode::None;
	PendingKickTarget = FVector::ZeroVector;

	bIsChargingKickRelease = false;

	bHasPendingKickHorizontalSpeedOverride = false;
	PendingKickHorizontalSpeedOverride = 0.0f;

	HideAutoPassTargetMarker();
	HideReleaseTargetMarker();

	PendingDribbleInputDirection = FVector::ZeroVector;
	bHasDesiredDribbleDirection = false;
	bCanDribbleTouch = false;
	ClearHumanDribbleRepositionState();
	bHumanPhysicalActionRetainsLogicalPossession = false;

	if (ControlledBall != nullptr)
	{
		ControlledBall->SetPossessed(false);
	}

	SoccerControlState = ESoccerPlayerControlState::Manual;

	UpdateEnergyAdjustedMovementSpeed();
	if (bResumeRondoShot && IsValid(ControlledBall))
	{
		PendingKickMode = ESoccerPendingKickMode::KickAndRelease;
		PendingKickTarget = SavedRondoTarget;
		bHasPendingKickHorizontalSpeedOverride = true;
		PendingKickHorizontalSpeedOverride = SavedRondoPower;
		EnterChasingBall();
		ActivateHumanBallClaim();
		ShowReleaseTargetMarker(PendingKickTarget);
		UE_LOG(LogTemp,Display,TEXT("[Rondo10] SHOT RESUME possession lost"));
	}

	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(
			-1,
			1.0f,
			FColor::Orange,
			TEXT("El rival robo la pelota")
		);
	}
}

void AThirdPersonCppCharacter::ReleaseBallForMatchRestart(bool bShowFeedback)
{
	ClearBallActionsForMatchRestriction();

	if (ControlledBall != nullptr)
	{
		ControlledBall->SetPossessed(false);
	}

	if (bShowFeedback && GEngine)
	{
		GEngine->AddOnScreenDebugMessage(
			-1,
			1.0f,
			FColor::Orange,
			TEXT("Posesion perdida por reinicio de juego")
		);
	}
}

void AThirdPersonCppCharacter::ClearBallActionsForMatchRestriction()
{
    Gate7616=FShotGate7616();
#if WITH_EDITOR && WITH_EDITORONLY_DATA
    ShotAuditUC683=FShotAuditUC683();
#endif
    ResetShotWaitUC682(TEXT("MATCH_RESTRICTION"));
    UC42CarryBall.Reset();
	ResetAutoPassRecovery34392(TEXT("RULE"));
	if (bAutoPassCarry34392) CancelReceptionCarryForAction34392(TEXT("RULE"));
    if (bHumanTurnNotifyMode34) CancelHumanTurnContact34(TEXT("RESTART_CLEANUP"));
    ResetHumanTurnContact34();
	ResetFreeShotPlan6AO5();
	const bool bWasKickOrDribbleTurn =
		SoccerControlState == ESoccerPlayerControlState::Kicking ||
		SoccerControlState == ESoccerPlayerControlState::DribbleTurning;
	const bool bHadHumanPossessionContext =
		SoccerControlState == ESoccerPlayerControlState::PossessingBall ||
		bWasKickOrDribbleTurn;

	if (bHadHumanPossessionContext)
	{
		LogHumanPossessionDebugEvent(
			TEXT("RELEASE"),
			TEXT("MatchRestrictionCleanup"),
			DesiredDribbleDirection
		);
	}

	ClearHumanStealAttemptOnly();
	ClearAutoPassFollowState();

	if (IsAerialActionApproaching() || IsAerialActionWaitingToStart())
	{
		CancelAerialAction();
	}

	ClearHumanJumpHeaderRequest(true, true);
	ClearHumanBallClaim();
	ClearBallPursuitTarget();
	bInitialClickControlledReceptionPending = false;

	PendingKickMode = ESoccerPendingKickMode::None;
	PendingKickTarget = FVector::ZeroVector;
	bIsChargingKickRelease = false;
	bHasPendingKickHorizontalSpeedOverride = false;
	PendingKickHorizontalSpeedOverride = 0.0f;

	HideAutoPassTargetMarker();
	HideReleaseTargetMarker();

	// A kick montage that was armed just before the restriction must not leave a
	// delayed impact timer capable of firing after the restart has completed.
	GetWorldTimerManager().ClearTimer(KickImpactTimerHandle);
	GetWorldTimerManager().ClearTimer(KickFinishTimerHandle);
    UC41ExpectedKickMontage.Reset();
    UC41EarlyRecoveryMontage.Reset();
	ActiveKickTarget = FVector::ZeroVector;
	ActiveKickHorizontalSpeed = 0.0f;
	ActiveKickRawChargedHorizontalSpeed = 0.0f;
	ActiveKickMode = ESoccerPendingKickMode::None;
	bActiveKickHasImpactedBall = false;
	bActiveKickPhysicalContactMissed = false;
	bActiveKickUsesChargedTrajectory = false;
	bActiveKickWasHumanRestartExecution = false;

	// The two dribble-turn systems also own delayed ball-contact timers. A
	// restart can begin between montage start and impact, so erase those timers
	// as part of the same restriction cleanup.
	GetWorldTimerManager().ClearTimer(StrongRunDribbleTurnImpactTimerHandle);
	GetWorldTimerManager().ClearTimer(StrongRunDribbleTurnFinishTimerHandle);
	ActiveStrongRunDribbleTurnDirection = FVector::ZeroVector;
	ActiveStrongRunDribbleTurnTouchSpeed = 0.0f;
	ActiveStrongRunDribbleTurnUpwardSpeed = 0.0f;
	bActiveStrongRunDribbleTurnHasImpactedBall = false;
	bActiveStrongRunDribbleTurnPhysicalContactMissed = false;
	ClearHumanTurnTarget343104();
	ActiveStrongRunDribbleTurnResumeSpeed = 0.0f;
	bIsStrongRunDribbleTurnActorRotating = false;
	ActiveStrongRunDribbleTurnDuration = 0.0f;
	ActiveStrongRunDribbleTurnElapsedTime = 0.0f;
	ActiveStrongRunDribbleTurnInitialSpeed = 0.0f;
	ActiveStrongRunDribbleTurnInitialDirection = FVector::ZeroVector;

	GetWorldTimerManager().ClearTimer(NormalRunDribbleTurnImpactTimerHandle);
	GetWorldTimerManager().ClearTimer(NormalRunDribbleTurnFinishTimerHandle);
	ActiveNormalRunDribbleTurnDirection = FVector::ZeroVector;
	ActiveNormalRunDribbleTurnTouchSpeed = 0.0f;
	ActiveNormalRunDribbleTurnUpwardSpeed = 0.0f;
	bActiveNormalRunDribbleTurnHasImpactedBall = false;
	bActiveNormalRunDribbleTurnPhysicalContactMissed = false;
	ActiveNormalRunDribbleTurnResumeSpeed = 0.0f;
	ActiveNormalRunDribbleTurnDuration = 0.0f;
	ActiveNormalRunDribbleTurnElapsedTime = 0.0f;
	ActiveNormalRunDribbleTurnInitialSpeed = 0.0f;
	ActiveNormalRunDribbleTurnInitialDirection = FVector::ZeroVector;

	PendingDribbleInputDirection = FVector::ZeroVector;
	bHasDesiredDribbleDirection = false;
	bCanDribbleTouch = false;
	ClearHumanDribbleRepositionState();
	bHumanPhysicalActionRetainsLogicalPossession = false;

	bIgnoreChaseCancelUntilMovementInputChanges = false;
	IgnoredMovementInputForChaseCancel = FVector2D::ZeroVector;

	if (
		SoccerControlState == ESoccerPlayerControlState::ChasingBall ||
		SoccerControlState == ESoccerPlayerControlState::PossessingBall ||
		SoccerControlState == ESoccerPlayerControlState::Kicking ||
		SoccerControlState == ESoccerPlayerControlState::DribbleTurning
		)
	{
		SoccerControlState = ESoccerPlayerControlState::Manual;
	}

	if (bWasKickOrDribbleTurn && !IsTackleFallReactionActive())
	{
		/*
		 * Restart cleanup may run synchronously in the same frame in which a
		 * tackle victim starts its fall reaction. StopAnimMontage() without a
		 * montage argument stops every montage on the human, including the fall
		 * montage that ASoccerCharacterBase has just started. Bots do not pass
		 * through this human-only cleanup, which made the symptom look as if the
		 * human never received the fall reaction.
		 *
		 * The kick/dribble timers and gameplay state have already been cleared
		 * above, so while a tackle fall owns the character we deliberately leave
		 * montage playback alone and let UpdateTackleFallReaction() finish it.
		 */
		StopAnimMontage();
	}

	UpdateEnergyAdjustedMovementSpeed();
}

bool AThirdPersonCppCharacter::HoldThrowInBall(ASoccerBall* SoccerBall)
{
	if (!IsValid(SoccerBall) || GetMesh() == nullptr)
	{
		return false;
	}

	if (
		ThrowInBallHoldSocketName.IsNone() ||
		!GetMesh()->DoesSocketExist(ThrowInBallHoldSocketName)
	)
	{
		if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(
				-1,
				3.0f,
				FColor::Red,
				FString::Printf(
					TEXT("Lateral humano: no existe socket/hueso %s"),
					*ThrowInBallHoldSocketName.ToString()
				)
			);
		}
		return false;
	}

	// Any ordinary ball action must die before the restart ball is attached to
	// the hands. The throw-in runtime below is deliberately separate from the
	// normal PossessingBall/dribble state.
	ClearBallActionsForMatchRestriction();

	ControlledBall = SoccerBall;
	ControlledBall->StopBallKeepingPhysics();
	ControlledBall->SetPossessed(true);
	ControlledBall->SetActorEnableCollision(false);
	ControlledBall->AttachToComponent(
		GetMesh(),
		FAttachmentTransformRules::SnapToTargetNotIncludingScale,
		ThrowInBallHoldSocketName
	);

	bHumanThrowInHoldingBall =
		ControlledBall->GetAttachParentActor() == this;

	if (!bHumanThrowInHoldingBall)
	{
		ControlledBall->SetActorEnableCollision(true);
		ControlledBall->SetPossessed(false);
		return false;
	}

	SoccerControlState = ESoccerPlayerControlState::Manual;
	return true;
}

bool AThirdPersonCppCharacter::IsHoldingThrowInBall() const
{
	return
		bHumanThrowInHoldingBall &&
		IsValid(ControlledBall) &&
		ControlledBall->GetAttachParentActor() == this;
}

void AThirdPersonCppCharacter::CancelHeldThrowInBall()
{
	ClearThrowInScriptedMovementVelocity();

	if (ThrowInMontage != nullptr)
	{
		StopAnimMontage(ThrowInMontage);
	}

	if (IsValid(ControlledBall))
	{
		if (ControlledBall->GetAttachParentActor() == this)
		{
			ControlledBall->DetachFromActor(
				FDetachmentTransformRules::KeepWorldTransform
			);
		}

		ControlledBall->SetActorEnableCollision(true);
		ControlledBall->SetPossessed(false);
		ControlledBall->StopBallKeepingPhysics();
	}

	bHumanThrowInHoldingBall = false;
	HideAutoPassTargetMarker();
	HideReleaseTargetMarker();
}

float AThirdPersonCppCharacter::PlayThrowInMontage()
{
	if (ThrowInMontage == nullptr || GetMesh() == nullptr)
	{
		if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(
				-1,
				2.5f,
				FColor::Red,
				TEXT("Lateral humano: Throw In Montage no asignado")
			);
		}
		return 0.0f;
	}

	UAnimInstance* AnimInstance = GetMesh()->GetAnimInstance();
	if (AnimInstance == nullptr)
	{
		return 0.0f;
	}

	ClearThrowInScriptedMovementVelocity();
	return AnimInstance->Montage_Play(ThrowInMontage, 1.0f);
}

bool AThirdPersonCppCharacter::GetThrowInMontagePlaybackState(
	float& OutMontagePosition,
	float& OutMontageLength
) const
{
	OutMontagePosition = 0.0f;
	OutMontageLength = 0.0f;

	if (ThrowInMontage == nullptr || GetMesh() == nullptr)
	{
		return false;
	}

	UAnimInstance* AnimInstance = GetMesh()->GetAnimInstance();
	if (
		AnimInstance == nullptr ||
		!AnimInstance->Montage_IsActive(ThrowInMontage)
	)
	{
		return false;
	}

	OutMontagePosition = AnimInstance->Montage_GetPosition(ThrowInMontage);
	OutMontageLength = ThrowInMontage->GetPlayLength();
	return OutMontageLength > KINDA_SMALL_NUMBER;
}

bool AThirdPersonCppCharacter::MoveThrowInByWorldDelta(
	const FVector& WorldDelta
)
{
	FVector HorizontalDelta = WorldDelta;
	HorizontalDelta.Z = 0.0f;

	if (HorizontalDelta.IsNearlyZero())
	{
		return true;
	}

	FHitResult MovementHit;
	AddActorWorldOffset(
		HorizontalDelta,
		true,
		&MovementHit,
		ETeleportType::None
	);
	return !MovementHit.bStartPenetrating;
}

bool AThirdPersonCppCharacter::ReleaseHeldThrowInBallToAirTarget(
	const FVector& TargetLocation,
	float HorizontalSpeed,
	float MinTravelTime,
	float MaxTravelTime
)
{
	if (!IsHoldingThrowInBall())
	{
		return false;
	}

	ASoccerBall* BallToRelease = ControlledBall;
	BallToRelease->DetachFromActor(
		FDetachmentTransformRules::KeepWorldTransform
	);
	BallToRelease->SetActorEnableCollision(true);
	BallToRelease->SetPossessed(false);
	BallToRelease->StopBallKeepingPhysics();
	bHumanThrowInHoldingBall = false;

	{
		const FSoccerHumanKickScope34222 HumanKickScope34222(this, BallToRelease,
			TEXT("HAND"),
			TEXT("HAND_RELEASE"), HumanFootContactMaxDistance, SelectedMovementSpeed);
		BallToRelease->KickToAirTarget(
			TargetLocation,
			HorizontalSpeed,
			MinTravelTime,
			MaxTravelTime,
			false // Hand release, not a foot kick
		);
	}

	HideAutoPassTargetMarker();
	HideReleaseTargetMarker();
	return true;
}

void AThirdPersonCppCharacter::SetThrowInScriptedMovementVelocity(
	const FVector& WorldVelocity
)
{
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	if (Movement == nullptr)
	{
		return;
	}

	FVector HorizontalVelocity = WorldVelocity;
	HorizontalVelocity.Z = Movement->Velocity.Z;

	if (!bHumanThrowInScriptedMovementActive)
	{
		HumanThrowInSavedMaxWalkSpeed = Movement->MaxWalkSpeed;
		bHumanThrowInScriptedMovementActive = true;
	}

	Movement->MaxWalkSpeed = FMath::Max(
		HumanThrowInSavedMaxWalkSpeed,
		HorizontalVelocity.Size2D()
	);
	Movement->Velocity = HorizontalVelocity;
}

void AThirdPersonCppCharacter::ClearThrowInScriptedMovementVelocity()
{
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	if (Movement != nullptr)
	{
		Movement->StopMovementImmediately();
		if (bHumanThrowInScriptedMovementActive)
		{
			Movement->MaxWalkSpeed = HumanThrowInSavedMaxWalkSpeed;
		}
	}

	bHumanThrowInScriptedMovementActive = false;
	HumanThrowInSavedMaxWalkSpeed = 0.0f;
}

bool AThirdPersonCppCharacter::IsHumanBallActionAllowedNow()
{
	if (!IsValid(MatchManager))
	{
		FindMatchManager();
	}

	// Preserve the old standalone/debug behavior when no manager exists.
	return
		!IsValid(MatchManager) ||
		MatchManager->CanHumanStartBallActionNow(this);
}

void AThirdPersonCppCharacter::ResetChainedAutoPass3439()
{
	ResetPreBrakeTurn34310();
	ChainedAutoPassAxis3439 = FVector::ZeroVector;
	bChainedAutoPassBrake3439 = false;
	bChainedAutoPassRecover3439 = false;
	bChainedAutoPassOvershot3439 = false;
	bChainedAutoPassEmergency34391 = false;
	LastChainedAutoPassUpdate3439 = -1000.f;
	LastChainedAutoPassLog3439 = -1000.f;
}

bool AThirdPersonCppCharacter::ApplyChainedAutoPassApproach3439(
	const FVector& FallbackDirection, bool bPending, bool bNeedContact)
{
	UCharacterMovementComponent* Move = GetCharacterMovement();
	if (!bUseChainedAutoPassApproach3439 || !bIsAutoPassFollowActive || !IsValid(ControlledBall) ||
		!GetWorld() || !Move || !Move->IsMovingOnGround() || !IsBallAtPlayablePossessionHeight(ControlledBall) ||
		IsAerialActionQueuedOrPlaying() || bIsHumanStealAttemptActive ||
		(IsValid(MatchManager) && MatchManager->CanHumanFootRestartTakerExecuteNow(this)))
	{
		ResetChainedAutoPass3439();
		return false;
	}
	const float Now = GetWorld()->GetTimeSeconds();
	const float Frame = FMath::Clamp(GetWorld()->GetDeltaSeconds(), .008f, .10f);
	FVector Offset = ControlledBall->GetActorLocation() - GetActorLocation(); Offset.Z = 0.f;
	FVector BallVel = ControlledBall->GetBallPhysicsVelocity(); BallVel.Z = 0.f;
	FVector PlayerVel = GetVelocity(); PlayerVel.Z = 0.f;
	const float Distance = Offset.Size2D(), Speed = PlayerVel.Size2D();
	const float Cap = Move->GetMaxSpeed();
	if (Offset.ContainsNaN() || BallVel.ContainsNaN() || PlayerVel.ContainsNaN() || !FMath::IsFinite(Cap) || Cap <= 1.f)
		return false;
	if (Now - LastChainedAutoPassUpdate3439 > .25f || Now < LastChainedAutoPassUpdate3439)
		ResetChainedAutoPass3439();
	LastChainedAutoPassUpdate3439 = Now;
	if (Distance > 350.f)
	{
		// Far pursuit remains unchanged; do not retain a stale recovery direction.
		ResetChainedAutoPass3439();
		return false;
	}
    const bool bFlow34391=bUseChainedAutoPassFlow34391;
    const bool bTerminal34391=!bPending && bAutoPassRedirectFinished;
    const bool bWasBrake=bChainedAutoPassBrake3439, bWasRecover=bChainedAutoPassRecover3439;
    const bool bWasEmergency34391=bChainedAutoPassEmergency34391, bWasOver=bChainedAutoPassOvershot3439;
    const float Friction=Move->bUseSeparateBrakingFriction?Move->BrakingFriction:Move->GroundFriction;
    const float ExtraBrake34392=bUseAutoPassRecovery34392 && bFlow34391?FMath::Clamp(AutoPassExtraBrake34392,0.f,1800.f):0.f;
    float LaunchScale34391=0.f, BallDamping34391=0.f;
    if (bFlow34391 && !bTerminal34391 && !ControlledBall->GetRollingDribbleModel34391(LaunchScale34391,BallDamping34391)) BallDamping34391=0.f;
    const auto Approach34310537=SoccerAutoPassApproach34310537::Evaluate(Offset,BallVel,PlayerVel,
        GetActorForwardVector().GetSafeNormal2D(),FallbackDirection,Cap,Frame,ChainedAutoPassLead3439,
        Move->GetMaxBrakingDeceleration(),Friction,Move->BrakingFrictionFactor,Move->MinAnalogWalkSpeed,
        ExtraBrake34392,BallDamping34391,bFlow34391,bTerminal34391,bPending,bNeedContact,ChainedAutoPassAxis3439,
        bChainedAutoPassBrake3439,bChainedAutoPassRecover3439,bChainedAutoPassOvershot3439,bChainedAutoPassEmergency34391);
    if (!Approach34310537.bValid) return false;
    const float FacingLong=Approach34310537.FacingLong,FacingLat=Approach34310537.FacingLat,Closing=Approach34310537.Closing;
    const float Wanted=Approach34310537.Wanted,Scale=Approach34310537.Scale,Gap=Approach34310537.Gap,Long=Approach34310537.Long;
    const float AxisClosing34391=Approach34310537.AxisClosing,Stop34391=Approach34310537.Stop,GuardGap34391=Approach34310537.GuardGap;
    const FVector Direction=Approach34310537.Direction;
    const bool bOwn=Approach34310537.bOwn,bCloseControl34391=Approach34310537.bCloseControl;
    if (!bWasOver && bChainedAutoPassOvershot3439 && bLogChainedAutoPass3439)
    {
        UE_LOG(LogTemp, Display, TEXT("[HumanChain3439] OVER id=%u t=%.3f f=%.1f l=%.1f p=%.0f b=%.0f"),
            ChainedAutoPassSequence3439,Now,FacingLong,FacingLat,Speed,BallVel.Size2D());
    }
	if (bLogChainedAutoPass3439 && (Now - LastChainedAutoPassLog3439 >= .12f || bWasBrake != bChainedAutoPassBrake3439 || bWasRecover != bChainedAutoPassRecover3439 || bWasEmergency34391 != bChainedAutoPassEmergency34391))
	{
		LastChainedAutoPassLog3439 = Now;
		UE_LOG(LogTemp, Display, TEXT("[HumanChain3439] POS id=%u t=%.3f pend=%d own=%d f=%.1f l=%.1f d=%.1f"),
			ChainedAutoPassSequence3439, Now, bPending?1:0, bOwn?1:0, FacingLong, FacingLat, Distance);
		UE_LOG(LogTemp, Display, TEXT("[HumanChain3439] VEL id=%u p=%.0f b=%.0f close=%.0f want=%.0f in=%.2f"),
			ChainedAutoPassSequence3439, Speed, BallVel.Size2D(), Closing, Wanted, Scale);
		UE_LOG(LogTemp, Display, TEXT("[HumanChain3439] STATE id=%u brake=%d rec=%d need=%d gap=%.1f along=%.1f"),
			ChainedAutoPassSequence3439, bChainedAutoPassBrake3439?1:0, bChainedAutoPassRecover3439?1:0, bNeedContact?1:0, Gap, Long);
		if (bFlow34391)
			UE_LOG(LogTemp, Display, TEXT("[HumanChain34391] GOV id=%u term=%d risk=%d slow=%d close=%.0f stop=%.1f gap=%.1f"),
				ChainedAutoPassSequence3439, bTerminal34391?1:0, bChainedAutoPassEmergency34391?1:0,
				bCloseControl34391?1:0, AxisClosing34391, Stop34391, GuardGap34391);
	}
	// Arbitration before either the analog reduction or the extra velocity brake.
	// Only a pending user self-pass is eligible, not autonomous corrections or collection.
	if (bUsePreBrakeTurn34310 && bPending && bOwn && Wanted + 1.f < Speed)
	{
		if (EvaluatePreBrakeTurn34310(Wanted, bNeedContact)) return true;
	}
	else ResetPreBrakeTurn34310();
	if (!bOwn) return false;
	// Additional bounded braking, only while this governor owns movement.
	// Do not touch Z, rotate velocity, or accelerate to the requested speed.
	// Never leave a modified braking property behind for another action.
	if (ExtraBrake34392 > 0.f && Speed > Wanted + 1.f &&
		(bChainedAutoPassBrake3439 || bChainedAutoPassEmergency34391 || bTerminal34391 || bCloseControl34391 || bChainedAutoPassRecover3439))
	{
		const float NewSpeed34392 = SoccerAutoPassApproach34310537::BoundedBrake(Speed,Wanted,ExtraBrake34392,GetWorld()->GetDeltaSeconds());
		const FVector Braked34392 = PlayerVel.GetSafeNormal2D() * NewSpeed34392;
		Move->Velocity.X = Braked34392.X;
		Move->Velocity.Y = Braked34392.Y;
		if (bLogChainedAutoPass3439 && Now - LastAutoPassBrakeLog34392 >= .12f)
		{
			LastAutoPassBrakeLog34392 = Now;
			UE_LOG(LogTemp, Display, TEXT("[HumanChain34392] BRAKE id=%u p=%.0f new=%.0f want=%.0f"),
				ChainedAutoPassSequence3439, Speed, NewSpeed34392, Wanted);
		}
	}
	if (Scale > 0.f && !Direction.IsNearlyZero())
	{
		AddMovementInput(Direction, Scale);
		// Normally CharacterMovement already rotates at RotationRate. Only if
		// that mode is disabled use a bounded manual yaw, never an instant snap.
		if (!Move->bOrientRotationToMovement)
		{
			const float Yaw = GetActorRotation().Yaw;
			const float MaxYaw = FMath::Clamp(Move->RotationRate.Yaw, 0.f, 540.f) * Frame;
			const float DeltaYaw = FMath::FindDeltaAngleDegrees(Yaw, Direction.Rotation().Yaw);
			SetActorRotation(FRotator(0.f, Yaw + FMath::Clamp(DeltaYaw, -MaxYaw, MaxYaw), 0.f));
		}
	}
	// Zero input invokes normal CharacterMovement braking; no velocity reset.
	return true;
}


bool AThirdPersonCppCharacter::BuildTurnApproachInput343102(UAnimMontage* Montage, float Marker,
    float AuthoredHit, const FVector& Direction, SoccerTurnApproachPlanner343101::FInput& In, const TCHAR** OutFailure, bool bStrong, bool bPlanTargetExitUC433)
{
    // Shared, read-only capture. Human policy remains local; future AI
    // callers must explicitly supply their own family and physical parameters.
    if (!SoccerTurnApproachCapture343105::Capture(this,ControlledBall,Montage,Marker,AuthoredHit,Direction,In,OutFailure))
        return false;
    In.Turn.Brake=bStrong?StrongRunDribbleTurnZeroSpeedTime:NormalRunDribbleTurnZeroSpeedTime;
    In.Turn.bSyncBrakeToContact3431053852=bSyncHumanTurnBrakeToContact3431053852;
    In.Turn.QuickTime=bStrong?StrongRunDribbleTurnQuickRotationDuration:NormalRunDribbleTurnQuickRotationDuration;
    In.Turn.QuickDegrees=bStrong?StrongRunDribbleTurnQuickRotationDegrees:NormalRunDribbleTurnQuickRotationDegrees;
    In.Turn.Agility=GetPlayerProfileAgilityTurnDurationMultiplier();
    In.Turn.bStrong=bStrong;
    In.bFrameAlignedFirstNormal34310538523=!bStrong && (IsFirstReverseAutoPass34310538521() || CanPlanUC12FinalTurn());
    In.Turn.MaxRate=FMath::Clamp(HumanTurnMaxPlayRate341,1.f,FMath::Max(1.f,HumanKickMontageMaximumPhysicalPlayRate));
    In.Turn.ContactDistance=In.Move.BallRadius+FMath::Clamp(HumanTurnPlannerFootExtra3422,0.f,20.f);
    if (UseUC432TurnPlanning())
        In.Turn.ContactDistance=FMath::Min(In.Turn.ContactDistance,
            SoccerContactGeometryUC3::ContactLimit(ControlledBall,SoccerContactGeometryUC3::DefaultFootExtra));
    In.Target=PendingKickTarget;
#if WITH_EDITOR && WITH_EDITORONLY_DATA
    In.bHumanContactScopeUC61=bPlanTargetExitUC433 &&
        PendingKickMode==ESoccerPendingKickMode::KickAndFollow && UseUC432TurnPlanning() &&
        bUseHumanTurnContactNotify34 && UAnimNotify_SoccerTurnContact34::IsDeferredContactEnabledUC1() &&
        IsLocallyControlled() && Cast<APlayerController>(GetController());
    if (In.bHumanContactScopeUC61)
    {
        In.HumanFrameModelUC61=MakeHumanFrameModelUC61(GetWorld()->GetDeltaSeconds());
        In.bHumanFrameContactUC61=CVarHumanPredictionUC61.GetValueOnGameThread()!=0 &&
            In.HumanFrameModelUC61.IsValid();
        In.bHumanDynamicPoseUC62=In.bHumanFrameContactUC61 && !bStrong &&
            CVarHumanPoseUC62.GetValueOnGameThread()!=0;
        const bool bPoseAuditUC62=In.bHumanFrameContactUC61 && bLogHumanPositionUC6 &&
            SoccerTraceBridge83::Active() && CVarHumanAuditUC61.GetValueOnGameThread()!=0 &&
            CVarHumanAuditUC62.GetValueOnGameThread()!=0;
        if (In.bHumanDynamicPoseUC62 || bPoseAuditUC62)
        {
            // Reuse the same source-bone extraction as UC5.1, with a
            // separate per-capture cache. Never store callbacks in orders.
            using FPoseUC62=SoccerTurnApproachPlanner343101::FContactPoseUC51;
            struct FSampleUC62
            {
                float Offset=0.f;
                bool bValid=false;
                FPoseUC62 Pose;
            };
            const auto PoseCacheUC62=MakeShared<TArray<FSampleUC62>>();
            const TWeakObjectPtr<UAnimMontage> PoseMontageUC62=Montage;
            const TWeakObjectPtr<USkeletalMeshComponent> PoseMeshUC62=GetMesh();
            const float AssetRateUC62=Montage->RateScale;
            In.SampleHumanFeetUC62=[this,PoseMontageUC62,PoseMeshUC62,PoseCacheUC62,Marker,AssetRateUC62](
                float Offset,FPoseUC62& Out)
            {
                if (!FMath::IsFinite(Offset) || !PoseMontageUC62.IsValid() ||
                    !PoseMeshUC62.IsValid() || GetMesh()!=PoseMeshUC62.Get()) return false;
                for (const auto& Entry : *PoseCacheUC62)
                {
                    if (!FMath::IsNearlyEqual(Entry.Offset,Offset,1.e-5f)) continue;
                    if (Entry.bValid) Out=Entry.Pose;
                    return Entry.bValid;
                }
                FSampleUC62 Entry;
                Entry.Offset=Offset;
                Entry.bValid=SoccerTurnGeometry3421::SampleContactLocal(this,PoseMeshUC62.Get(),
                    PoseMontageUC62.Get(),Marker+Offset*AssetRateUC62,Entry.Pose.Feet);
                PoseCacheUC62->Add(Entry);
                if (Entry.bValid) Out=Entry.Pose;
                return Entry.bValid;
            };
        }
    }
#endif
    if (bPlanTargetExitUC433 && UseUC433TurnExitPlanning() &&
        PendingKickMode==ESoccerPendingKickMode::KickAndFollow)
    {
        // No profile randomness or speculative launch: evaluate the nominal
        // target kick. The actual adjusted target/rolling choice is still
        // checked by the existing live guard at the native Notify.
        const TWeakObjectPtr<ASoccerBall> BallUC433=ControlledBall;
        const FVector TargetUC433=In.Target;
        const float SpeedUC433=TargetKickHorizontalSpeed;
        In.ExitClearUC433=[this,BallUC433,TargetUC433,SpeedUC433](
            const FVector& BallAtContact,const FVector& PlayerAtContact,const FVector& VelocityAtContact)
        {
            return BallUC433.IsValid() && BallUC433.Get()==ControlledBall &&
                BallUC433->IsPredictedTargetKickExitClearUC433(this,BallAtContact,PlayerAtContact,
                    VelocityAtContact,TargetUC433,SpeedUC433,TargetKickMinTravelTime,TargetKickMaxTravelTime);
        };
    }
    In.MinSpeed=bStrong?StrongRunDribbleTurnMinPlayerSpeed:NormalRunDribbleTurnMinPlayerSpeed;
    In.MaxSpeedExclusive343104=bStrong?0.f:GetNormalAutoPassTurnMaxExclusive34310538524();
    In.MinAngle=bStrong?StrongRunDribbleTurnMinAngleDegrees:NormalRunDribbleTurnMinAngleDegrees;
    In.HardAngle=bStrong?StrongRunDribbleTurnHardAngleDegrees:NormalRunDribbleTurnHardAngleDegrees;
    In.StartReach=GetHumanFootImpactMaxDistance3432()+FMath::Clamp(PreBrakeTurnExtraReach34310,0.f,80.f);
    In.Reach=FMath::Max(1.f,GetHumanFootImpactMaxDistance3432()-FMath::Max(0.f,HumanDribbleTurnPredictionSafetyMargin));
    In.MinHeight=HumanFootContactMinimumHeight; In.MaxHeight=HumanFootContactMaximumHeight;
    In.RearTolerance=FMath::Max(0.f,HumanDribbleTurnContactRearTolerance);
    In.Lateral=FMath::Max(1.f,HumanDribbleTurnContactMaxLateralOffset); In.bDirectional=bRequireDirectionalDribbleTurnContact;
    return true;
}

bool AThirdPersonCppCharacter::UseUC432TurnPlanning() const
{
#if WITH_EDITOR && WITH_EDITORONLY_DATA
    return bUseUC432PlannedTurnContact && CanUseHumanStrictTurn343105385() &&
        bUseHumanTurnPhysics341 && bUseHumanKickMontagePhysicalTiming;
#else
    return false;
#endif
}

bool AThirdPersonCppCharacter::UseUC433TurnExitPlanning() const
{
    return bUseUC433TurnExitPlanning && UseUC432TurnPlanning();
}

// For conduction there is no pending destination. Check only immediate starts,
// using the actual direction; never arm the autopass reservation for dribbling.
bool AThirdPersonCppCharacter::FindUC432DribbleRate(UAnimMontage* Montage, float Marker,
    float AuthoredHit, const FVector& Direction, bool bStrong, float& OutRate)
{
#if WITH_EDITOR && WITH_EDITORONLY_DATA
    namespace Prep=SoccerTurnApproachPlanner343101;
    Prep::FInput In;
    const TCHAR* Failure=TEXT("MARKER");
    UAnimInstance* Anim=GetMesh()?GetMesh()->GetAnimInstance():nullptr;
    if (!IsValid(Anim) || Anim->IsAnyMontagePlaying()) Failure=TEXT("ANIMATION");
    else if (Marker>=0.f && BuildTurnApproachInput343102(Montage,Marker,AuthoredHit,Direction,In,&Failure,bStrong,false))
    {
        // Montage selection in ordinary dribbling uses CurrentDribbleDirection;
        // refuse a different family from the one implied by live velocity.
        const bool bHard=In.ReferenceAngle>=In.HardAngle;
        UAnimMontage* Expected=bStrong ?
            (bHard ? (In.bReferenceRight?StrongRunDribbleTurnRightOver90Montage:StrongRunDribbleTurnLeftOver90Montage) :
                (In.bReferenceRight?StrongRunDribbleTurnRight45To90Montage:StrongRunDribbleTurnLeft45To90Montage)) :
            (bHard ? (In.bReferenceRight?NormalRunDribbleTurnRightOver90Montage:NormalRunDribbleTurnLeftOver90Montage) :
                (In.bReferenceRight?NormalRunDribbleTurnRight45To90Montage:NormalRunDribbleTurnLeft45To90Montage));
        if (Expected==Montage && In.ReferenceAngle>=In.MinAngle)
        {
            In.Target=ControlledBall->GetActorLocation()+Direction.GetSafeNormal2D()*1000.f;
            In.bFrameAlignedFirstNormal34310538523=false;
            In.MaxSpeedExclusive343104=bStrong?0.f:NormalRunDribbleTurnMaxPlayerSpeed;
            TArray<FSoccerBallTrajectorySample> Samples;
            if (SoccerTurnApproachCapture343105::CaptureTrajectory(ControlledBall,AuthoredHit+In.Turn.Frame,Samples))
            {
                const FVector Incoming=In.Move.Velocity.GetSafeNormal2D();
                const Prep::FResult Result=Prep::Search(In,Samples,&Incoming,1.f,0.f);
                const bool bReady=SoccerAutoPassPreparation34310532::IsReady(Result.Immediate,In.Turn.ContactDistance);
                SOCCER_TRACE_EVENT83(this,HumanTurnId34+1,INDEX_NONE,TEXT("HUMAN_UC432_DRIB_PLAN"),
                    FString::Printf(TEXT("accepted=%d montage=%s foot=%.3f limit=%.3f rate=%.3f"),
                        bReady?1:0,*GetNameSafe(Montage),Result.Immediate.WorstFoot,In.Turn.ContactDistance,Result.Immediate.Rate));
                if (bReady) { OutRate=Result.Immediate.Rate; return true; }
                return false;
            }
            Failure=TEXT("PATH");
        }
        else Failure=TEXT("FAMILY");
    }
    SOCCER_TRACE_EVENT83(this,HumanTurnId34+1,INDEX_NONE,TEXT("HUMAN_UC432_DRIB_PLAN"),
        FString::Printf(TEXT("accepted=0 montage=%s reason=%s"),*GetNameSafe(Montage),Failure));
#endif
    return false;
}

void AThirdPersonCppCharacter::ResetFirstReverseOrder34310538522()
{
    bFirstReverseIntent34310538522=false;
    bFirstReverseRetryPending34310538522=false;
    bFirstReverseRetried34310538522=false;
    FirstReverseBall34310538522.Reset();
    FirstReverseTarget34310538522=FVector::ZeroVector;
}

bool AThirdPersonCppCharacter::IsFirstReverseAutoPass34310538521() const
{
#if WITH_EDITOR && WITH_EDITORONLY_DATA
    if (!bUseFirstReverseTurnPreparation34310538521 || !bUseTurnPreparation343102 || !bUsePreBrakeTurn34310 ||
        !bUseHumanTurnPhysics341 || !bUseHumanKickMontagePhysicalTiming || bIsAutoPassFollowActive ||
        PendingKickMode!=ESoccerPendingKickMode::KickAndFollow || !CanUseHumanStrictTurn343105385()) return false;
    if (bFirstReverseIntent34310538522 && FirstReverseBall34310538522.Get()==ControlledBall &&
        FVector::DistSquared2D(FirstReverseTarget34310538522,PendingKickTarget)<=1.f) return true;
    // A reservation already owns the same order; its existing live checks
    // validate the exact target, ball revision and montage on every step.
    if (AutoPassPreparation34310532.IsActive()) return true;
    const FVector Incoming=GetVelocity().GetSafeNormal2D();
    const FVector Desired=(PendingKickTarget-ControlledBall->GetActorLocation()).GetSafeNormal2D();
    return !Incoming.IsNearlyZero() && !Desired.IsNearlyZero() &&
        FVector::DotProduct(Incoming,Desired)<=FMath::Cos(FMath::DegreesToRadians(150.f));
#else
    return false;
#endif
}

bool AThirdPersonCppCharacter::TryPlanFirstReverseAutoPass34310538521(bool bAtContact)
{
#if WITH_EDITOR && WITH_EDITORONLY_DATA
    if (IsUC11ReverseOrder(PendingKickTarget)) return false;
    if (!IsFirstReverseAutoPass34310538521() || !bUseTurnPreparation343102 || !bUsePreBrakeTurn34310 ||
        !bUseHumanTurnPhysics341 || !bUseHumanKickMontagePhysicalTiming ||
        bHumanDribbleRepositioningBehindBall || bHumanDribbleRepositionPreparedTouch ||
        AutoPassRetryUntil34392>=0.f || bAutoPassRetryQueued34392 || !CanCorrectAutoPassDestination34393()) return false;
    if (SoccerControlState!=ESoccerPlayerControlState::PossessingBall &&
        SoccerControlState!=ESoccerPlayerControlState::ChasingBall) return false;
    if (!bFirstReverseIntent34310538522 || FirstReverseBall34310538522.Get()!=ControlledBall ||
        FVector::DistSquared2D(FirstReverseTarget34310538522,PendingKickTarget)>1.f)
    {
        ResetFirstReverseOrder34310538522();
        bFirstReverseIntent34310538522=true;
        FirstReverseBall34310538522=ControlledBall;
        FirstReverseTarget34310538522=PendingKickTarget;
    }
    const float Speed=GetVelocity().Size2D();
    const bool bStrong=IsStrongAutoPassTurnSpeed34310538524(Speed);
    if (!bStrong && !IsNormalTurnSpeed343104(Speed))
    {
        if (bAtContact && bLogHumanStrictTurn343105385)
            UE_LOG(LogTemp,Display,TEXT("[HumanFirst34310538524] NO_FAMILY p=%.0f sel=%.0f max=%.0f"),
                Speed,SelectedMovementSpeed,GetNormalAutoPassTurnMaxExclusive34310538524());
        return false;
    }
    const float Distance=FVector::Dist2D(GetActorLocation(),ControlledBall->GetActorLocation());
    if (Distance>GetHumanFootImpactMaxDistance3432()+FMath::Clamp(PreBrakeTurnExtraReach34310,0.f,80.f)) return false;
    if (!bAtContact && (!AutoPassPreparation34310532.CanArm() || GetWorld()->GetTimeSeconds()<NextTurnApproachDiag343101)) return false;
    // Use the same physical pursuit state and movement cap as the chained
    // preparation. Do not start a follow or change the requested destination.
    if (SoccerControlState==ESoccerPlayerControlState::PossessingBall)
    {
        EnterChasingBall();
        ActivateHumanBallClaim();
    }
    const TCHAR* Failure=TEXT("ATTEMPTED");
    if (!CanPrepareTurn343102(&Failure))
    {
        if (bAtContact && bLogHumanStrictTurn343105385 && GetWorld()->GetTimeSeconds()>=NextTurnApproachDiag343101)
        {
            NextTurnApproachDiag343101=GetWorld()->GetTimeSeconds()+.12f;
            UE_LOG(LogTemp,Display,TEXT("[HumanFirst34310538521] WAIT why=%s"),Failure);
        }
        return bAtContact; // do not let an ineligible contact fall through to the legacy turn
    }
    const FVector Direction=(PendingKickTarget-ControlledBall->GetActorLocation()).GetSafeNormal2D();
    float Angle=0.f;
    UAnimMontage* Montage=bStrong?SelectStrongRunDribbleTurnMontageForDirection(Direction,Angle):
        SelectNormalRunDribbleTurnMontageForDirection(Direction,Angle);
    bool bMarker=false; float Marker=-1.f;
    const float Hit=IsValid(Montage)?ResolveHumanTurnImpactDelay34(Montage,bStrong,bMarker,Marker):0.f;
    if (AutoPassPreparation34310532.CanArm() && bMarker)
    {
        if (bAtContact) NextTurnApproachDiag343101=-1.f; // final contact search must not be throttled by early search
        if (bFirstReverseRetryPending34310538522)
        {
            bFirstReverseRetryPending34310538522=false;
            if (bLogHumanStrictTurn343105385)
                UE_LOG(LogTemp,Display,TEXT("[HumanFirst34310538522] RESEARCH p=%.0f b=%.0f"),Speed,ControlledBall->GetBallPhysicsVelocity().Size2D());
        }
        if (DiagnoseTurnApproach343101(Montage,Marker,Hit,Direction,
            bAtContact?TEXT("FIRST_CONTACT"):TEXT("FIRST_EARLY"),bStrong)) return true;
    }
    // A synchronous failed preparation may have released exactly one retry.
    // Do not consume it by starting a legacy montage or fallback in this call.
    if (bFirstReverseRetryPending34310538522 && bAtContact && bMarker && AutoPassPreparation34310532.CanArm()) return true;
    if (!bAtContact) return false;
    // No safe predicted start: do not play the old unprepared turn and
    // hope for a kick. Preserve the click and use existing physical setup.
    if (bLogHumanStrictTurn343105385)
        UE_LOG(LogTemp,Display,TEXT("[HumanFirst34310538521] SETUP p=%.0f b=%.0f mark=%d"),
            Speed,ControlledBall->GetBallPhysicsVelocity().Size2D(),bMarker?1:0);
    bFirstReverseRetryPending34310538522=false;
    AutoPassPreparation34310532.MarkAttempted();
    StartHumanDribbleReposition(Direction,ControlledBall->GetActorLocation(),TEXT("FirstReverseTurnNoPhysicalPlan"));
    return true;
#else
    return false;
#endif
}

bool AThirdPersonCppCharacter::CanPrepareTurn343102(const TCHAR** OutFailure)
{
    const auto Fail=[&](const TCHAR* Reason) { if (OutFailure) *OutFailure=Reason; return false; };
#if WITH_EDITOR && WITH_EDITORONLY_DATA
    const bool bUC12Final=CanPlanUC12FinalTurn();
    if (IsUC11ReverseOrder(PendingKickTarget) && !bUC12Final) return Fail(TEXT("UC11_ORDER"));
    if (!bUseTurnPreparation343102 || !bUsePreBrakeTurn34310 || !bUseHumanTurnPhysics341 ||
        !bUseHumanKickMontagePhysicalTiming) return Fail(TEXT("DISABLED"));
    const bool bFirstReverse=IsFirstReverseAutoPass34310538521();
    if ((!bIsAutoPassFollowActive && !bFirstReverse && !bUC12Final && !UseUC432TurnPlanning()) || SoccerControlState!=ESoccerPlayerControlState::ChasingBall ||
        PendingKickMode!=ESoccerPendingKickMode::KickAndFollow || !HasActiveHumanBallClaim()) return Fail(TEXT("ORDER"));
    if (bHumanDribbleRepositioningBehindBall || bHumanDribbleRepositionPreparedTouch ||
        AutoPassRetryUntil34392>=0.f || bAutoPassRetryQueued34392 || bIsControlledReceptionCarrying)
        return Fail(TEXT("RECOVERY"));
    if (HasPendingHumanAerialPass6AO1() || !CanCorrectAutoPassDestination34393()) return Fail(TEXT("CONTEXT"));
    if (!ControlledBall->IsNearGroundForPrediction()) return Fail(TEXT("GROUND"));
    if (bUC12Final ? !IsUC41FinalCooldownReady() :
        (!IsAutoPassTouchCooldownReady3433() || GetWorld()->GetTimeSeconds()-LastKickTime<RepossessDelayAfterKick))
        return Fail(TEXT("COOLDOWN"));
    if (PendingKickTarget.ContainsNaN() || GetVelocity().ContainsNaN() || ControlledBall->GetActorLocation().ContainsNaN() ||
        ControlledBall->GetBallPhysicsVelocity().ContainsNaN()) return Fail(TEXT("NONFINITE"));
    if (!IsStrongAutoPassTurnSpeed34310538524(GetVelocity().Size2D()) && !IsNormalTurnSpeed343104(GetVelocity().Size2D())) return Fail(TEXT("SPEED"));
    UAnimInstance* Anim=GetMesh()?GetMesh()->GetAnimInstance():nullptr;
    if (!IsValid(Anim) || Anim->IsAnyMontagePlaying()) return Fail(TEXT("ANIMATION"));
    if (OutFailure) *OutFailure=TEXT("OK");
    return true;
#else
    return Fail(TEXT("EDITOR_ONLY"));
#endif
}

void AThirdPersonCppCharacter::CancelTurnPreparation343102(const TCHAR* Reason)
{
    if (AutoPassPreparation34310532.IsActive())
        SOCCER_TRACE_EVENT83(this,AutoPassPreparation34310532.GetId(),INDEX_NONE,TEXT("HUMAN_APPROACH_CANCEL"),FString(Reason));
    if (AutoPassPreparation34310532.IsActive() && bLogTurnPreparation343102)
        UE_LOG(LogTemp,Display,TEXT("[HumanPrep343102] END id=%u why=%s"),AutoPassPreparation34310532.GetId(),Reason);
    const bool bRetryFirst34310538522=AutoPassPreparation34310532.IsActive() &&
        bFirstReverseIntent34310538522 && IsFirstReverseAutoPass34310538521() &&
        FirstReverseBall34310538522.Get()==ControlledBall &&
        FVector::DistSquared2D(FirstReverseTarget34310538522,PendingKickTarget)<=1.f &&
        !bFirstReverseRetried34310538522 &&
        (FCString::Strcmp(Reason,TEXT("REPLAN"))==0 || FCString::Strcmp(Reason,TEXT("FINAL_GEOMETRY"))==0 ||
         FCString::Strcmp(Reason,TEXT("FAMILY"))==0 || FCString::Strcmp(Reason,TEXT("SPEED_FAMILY"))==0);
    AutoPassPreparation34310532.ClearReservation();
    if (bRetryFirst34310538522)
    {
        bFirstReverseRetried34310538522=true;
        bFirstReverseRetryPending34310538522=true;
        AutoPassPreparation34310532.ResetOrder();
        NextTurnApproachDiag343101=-1.f;
        if (bLogHumanStrictTurn343105385)
            UE_LOG(LogTemp,Display,TEXT("[HumanFirst34310538522] REARM why=%s n=1"),Reason);
    }
    // Other routes retain their original one-attempt-per-order guard.
}

bool AThirdPersonCppCharacter::UpdateTurnPreparation343102()
{
    if (!AutoPassPreparation34310532.IsActive()) return false;
#if WITH_EDITOR && WITH_EDITORONLY_DATA
    namespace Prep=SoccerTurnApproachPlanner343101;
    namespace Shared=SoccerAutoPassPreparation34310532;
    const TCHAR* ContextFailure=TEXT("CONTEXT");
    if (!CanPrepareTurn343102(&ContextFailure))
    {
        CancelTurnPreparation343102(FCString::Strcmp(ContextFailure,TEXT("SPEED"))==0?TEXT("SPEED_FAMILY"):TEXT("CONTEXT"));
        return false;
    }
    if (!AutoPassPreparation34310532.MatchesContext(ControlledBall,
        ControlledBall->GetTrajectoryRevision(),ChainedAutoPassSequence3439,PendingKickTarget))
    { CancelTurnPreparation343102(TEXT("CONTEXT")); return false; }
    const float Now=GetWorld()->GetTimeSeconds(), Frame=GetWorld()->GetDeltaSeconds();
    if (!AutoPassPreparation34310532.IsTimeValid(Now,Frame))
    { CancelTurnPreparation343102(TEXT("TIME")); return false; }
    const FVector Direction=(PendingKickTarget-ControlledBall->GetActorLocation()).GetSafeNormal2D();
    float Angle=0.f;
    const bool bStrong=AutoPassPreparation34310532.IsStrong();
    const float LiveSpeed=GetVelocity().Size2D();
    if (bStrong?!IsStrongAutoPassTurnSpeed34310538524(LiveSpeed):!IsNormalTurnSpeed343104(LiveSpeed))
    { CancelTurnPreparation343102(TEXT("SPEED_FAMILY")); return false; }
    UAnimMontage* Montage=bStrong?SelectStrongRunDribbleTurnMontageForDirection(Direction,Angle):SelectNormalRunDribbleTurnMontageForDirection(Direction,Angle);
    if (!IsValid(Montage) || !AutoPassPreparation34310532.MatchesMontage(Montage))
    { CancelTurnPreparation343102(TEXT("FAMILY")); return false; }
    bool bMarker=false; float Marker=-1.f;
    const float Hit=ResolveHumanTurnImpactDelay34(Montage,bStrong,bMarker,Marker);
    Prep::FInput In;
    const TCHAR* Failure=TEXT("MARKER");
    if (!bMarker || !BuildTurnApproachInput343102(Montage,Marker,Hit,Direction,In,&Failure,bStrong))
    {
        if (bLogDynamicTurnPreparation343103)
            UE_LOG(LogTemp,Display,TEXT("[HumanPrep343103] SNAP id=%u why=%s"),AutoPassPreparation34310532.GetId(),Failure);
        CancelTurnPreparation343102(TEXT("GEOMETRY")); return false;
    }
    const FVector LiveOffset=ControlledBall->GetActorLocation()-GetActorLocation();
    if (!Shared::IsBodyClear(LiveOffset,GetVelocity(),In.Move.CapsuleRadius))
    { CancelTurnPreparation343102(TEXT("BODY")); return false; }
    const Shared::FTiming PrepTiming34310532=AutoPassPreparation34310532.Timing(Now,Frame);
    const float Remaining=PrepTiming34310532.Remaining;
    const bool bDue=PrepTiming34310532.bDue;
    const float Wait=PrepTiming34310532.Wait;
    TArray<FSoccerBallTrajectorySample> Samples;
    if (!SoccerTurnApproachCapture343105::CaptureTrajectory(ControlledBall,Wait+Hit+In.Turn.Frame,Samples))
    { CancelTurnPreparation343102(TEXT("PATH")); return false; }
    const bool bMeasureUC62=In.bHumanFrameContactUC61 && In.SampleHumanFeetUC62 &&
        CVarHumanAuditUC61.GetValueOnGameThread()!=0 && CVarHumanAuditUC62.GetValueOnGameThread()!=0 &&
        bLogHumanPositionUC6 && SoccerTraceBridge83::Active();
    const double SearchStartedUC62=bMeasureUC62?FPlatformTime::Seconds():0.0;
    const Shared::FStep PrepStep34310532=AutoPassPreparation34310532.Evaluate(In,Samples,Now,
        PrepTiming34310532,bUseDynamicTurnPreparation343103);
    const double LiveMsUC62=bMeasureUC62?(FPlatformTime::Seconds()-SearchStartedUC62)*1000.0:-1.0;
    const Prep::FResult& R=PrepStep34310532.Search;
    TraceHumanSearchUC61(In,Samples,R,AutoPassPreparation34310532.GetId(),TEXT("REPLAN"),
        TEXT("PREPARATION"),Remaining,&PrepStep34310532,LiveMsUC62);
    if (In.ExitClearUC433)
    {
        const int32 ExitIndex=int32(Prep::EReject::SelfPathUC433);
        SOCCER_TRACE_EVENT83(this,AutoPassPreparation34310532.GetId(),INDEX_NONE,TEXT("HUMAN_UC433_REPLAN_EXIT"),
            FString::Printf(TEXT("order=%u checked=%d blocked=%d blockedNow=%d altBlocked=%d immediate=%d prepared=%d"),
                ChainedAutoPassSequence3439,R.ExitCandidatesUC433,R.Rejected[ExitIndex],R.ImmediateRejected[ExitIndex],
                PrepStep34310532.Alternative.Rejected[ExitIndex],R.Immediate.bValid?1:0,R.Prepared.bValid?1:0));
    }
    if (PrepStep34310532.Decision==Shared::EDecision::Commit || bDue)
    {
        // Exact same montage family and fresh foot/height/reach/direction
        // prediction. No remembered velocity is ever substituted for live speed.
        if (PrepStep34310532.Decision!=Shared::EDecision::Commit)
        {
            if (bLogDynamicTurnPreparation343103)
                UE_LOG(LogTemp,Display,TEXT("[HumanPrep343103] FINAL id=%u miss=%.1f"),AutoPassPreparation34310532.GetId(),R.BestMiss);
            CancelTurnPreparation343102(TEXT("FINAL_GEOMETRY")); return false;
        }
        if (bLogDynamicTurnPreparation343103)
            UE_LOG(LogTemp,Display,TEXT("[HumanPrep343103] READY id=%u early=%d changes=%d left=%.0f"),
                AutoPassPreparation34310532.GetId(),bDue?0:1,AutoPassPreparation34310532.GetChanges(),Remaining*1000.f);
        const float Speed=GetVelocity().Size2D(), Rate=R.Immediate.Rate;
        const uint32 PlanId=AutoPassPreparation34310532.GetId();
        SOCCER_TRACE_EVENT83(this,HumanTurnId34+1,INDEX_NONE,TEXT("HUMAN_APPROACH_COMMIT"),FString::Printf(TEXT("prepId=%u order=%u foot=%.6f side=%d rate=%.6f hitS=%.6f"),PlanId,ChainedAutoPassSequence3439,R.Immediate.WorstFoot,R.Immediate.Side,Rate,R.Immediate.Hit));
        if (bLogTurnPreparation343102)
        {
            UE_LOG(LogTemp,Display,TEXT("[HumanPrep343102] COMMIT id=%u turn=%u p=%.0f rate=%.2f"),
                PlanId,HumanTurnId34+1,Speed,Rate);
            UE_LOG(LogTemp,Display,TEXT("[HumanPrep343102] ACTUAL id=%u ms=%.0f foot=%.1f side=%d"),
                PlanId,(Now-AutoPassPreparation34310532.GetStart())*1000.f,R.Immediate.WorstFoot,R.Immediate.Side);
        }
        if (CanUseHumanStrictTurn343105385() && bLogHumanStrictTurn343105385)
        {
            UE_LOG(LogTemp,Display,TEXT("[HumanPhysical343105385] COMMIT turn=%u foot=%.1f rate=%.2f"),
                HumanTurnId34+1,R.Immediate.WorstFoot,Rate);
        }
        if (!bIsAutoPassFollowActive && bLogHumanStrictTurn343105385)
            UE_LOG(LogTemp,Display,TEXT("[HumanFirst34310538521] COMMIT turn=%u foot=%.1f rate=%.2f"),HumanTurnId34+1,R.Immediate.WorstFoot,Rate);
        if (IsFirstReverseAutoPass34310538521())
        {
            FirstReversePredictedTurn34310538522=HumanTurnId34+1;
            FirstReversePredictedFoot34310538522=R.Immediate.WorstFoot;
        }
        TraceHumanCommitUC61(In,Samples,R.Immediate,Montage,Marker,PlanId,true);
        CommitPreparedTurn343104(bStrong,Direction,Montage,Rate);
        return true;
    }
    const Prep::FCandidate& Chosen=PrepStep34310532.Chosen;
    if (PrepStep34310532.bSearchedAlternative)
    {
        const Prep::FReplan343103& Alt=PrepStep34310532.Alternative;
        if (bLogDynamicTurnPreparation343103)
            UE_LOG(LogTemp,Display,TEXT("[HumanPrep343103] SEARCH id=%u n=%d ok=%d old=%.1f new=%.1f"),
                AutoPassPreparation34310532.GetId(),Alt.Commands,Alt.Viable,PrepStep34310532.OldFoot,Alt.Best.WorstFoot);
        if (bLogDynamicTurnPreparation343103 && !Alt.Best.bValid && !PrepStep34310532.bCurrentValid)
        {
            using E=Prep::EReject;
            UE_LOG(LogTemp,Display,TEXT("[HumanPrep343103] ALT id=%u path=%d body=%d speed=%d"),AutoPassPreparation34310532.GetId(),
                Alt.Rejected[int32(E::Path)],Alt.Rejected[int32(E::Body)],Alt.Rejected[int32(E::Speed)]);
            UE_LOG(LogTemp,Display,TEXT("[HumanPrep343103] ALT id=%u reach=%d dir=%d foot=%d"),AutoPassPreparation34310532.GetId(),
                Alt.Rejected[int32(E::Reach)],Alt.Rejected[int32(E::Direction)],Alt.Rejected[int32(E::Foot)]);
            UE_LOG(LogTemp,Display,TEXT("[HumanPrep343103] ALT id=%u family=%d start=%d h=%d t=%d"),AutoPassPreparation34310532.GetId(),
                Alt.Rejected[int32(E::Family)],Alt.Rejected[int32(E::Start)],Alt.Rejected[int32(E::Height)],Alt.Rejected[int32(E::Time)]);
        }
        if (PrepStep34310532.bSwitched)
        {
            if (bLogDynamicTurnPreparation343103)
                UE_LOG(LogTemp,Display,TEXT("[HumanPrep343103] SWITCH id=%u n=%d yaw=%.0f frac=%.2f"),
                    AutoPassPreparation34310532.GetId(),AutoPassPreparation34310532.GetChanges(),Chosen.Offset,Chosen.Fraction);
        }
    }
    if (PrepStep34310532.Decision==Shared::EDecision::Cancel &&
        FCString::Strcmp(PrepStep34310532.Reason,TEXT("REPLAN"))==0)
    {
        if (bLogDynamicTurnPreparation343103)
        {
            using E=Prep::EReject;
            UE_LOG(LogTemp,Display,TEXT("[HumanPrep343103] MISS id=%u left=%.0f changes=%d"),AutoPassPreparation34310532.GetId(),Remaining*1000.f,AutoPassPreparation34310532.GetChanges());
            UE_LOG(LogTemp,Display,TEXT("[HumanPrep343103] REJ id=%u path=%d body=%d p=%d fam=%d start=%d"),AutoPassPreparation34310532.GetId(),
                R.Rejected[int32(E::Path)],R.Rejected[int32(E::Body)],R.Rejected[int32(E::Speed)],R.Rejected[int32(E::Family)],R.Rejected[int32(E::Start)]);
            UE_LOG(LogTemp,Display,TEXT("[HumanPrep343103] REJ id=%u reach=%d dir=%d foot=%d h=%d t=%d"),AutoPassPreparation34310532.GetId(),
                R.Rejected[int32(E::Reach)],R.Rejected[int32(E::Direction)],R.Rejected[int32(E::Foot)],R.Rejected[int32(E::Height)],R.Rejected[int32(E::Time)]);
        }
        CancelTurnPreparation343102(TEXT("REPLAN")); return false;
    }
    if (PrepStep34310532.Decision!=Shared::EDecision::Continue)
    { CancelTurnPreparation343102(PrepStep34310532.Reason); return false; }
    if (bLogTurnPreparation343102)
        UE_LOG(LogTemp,Display,TEXT("[HumanPrep343102] STEP id=%u left=%.0f p=%.0f foot=%.1f"),
            AutoPassPreparation34310532.GetId(),Remaining*1000.f,GetVelocity().Size2D(),Chosen.WorstFoot);
    // Own this frame's locomotion, not the ball or character velocity. The
    // normal CharacterMovement collision and acceleration still apply.
    AutoPassPreparation34310532.ApplyMovement(*this,Frame);
    return true;
#else
    CancelTurnPreparation343102(TEXT("EDITOR_ONLY")); return false;
#endif
}

// Diagnostic search remains available independently of active preparation.
bool AThirdPersonCppCharacter::DiagnoseTurnApproach343101(UAnimMontage* Montage, float Marker,
    float AuthoredHit, const FVector& Direction, const TCHAR* Route, bool bStrong)
{
    const bool bUC12Final=CanPlanUC12FinalTurn();
    const bool bFirstReverse=IsFirstReverseAutoPass34310538521();
    const TCHAR* ArmFailure=TEXT("ATTEMPTED");
    bool bMayArm=false;
    if (AutoPassPreparation34310532.CanArm() && CanPrepareTurn343102(&ArmFailure))
    {
        bMayArm=bFirstReverse || bUC12Final || UseUC432TurnPlanning() || ControlledBall->GetBallPhysicsVelocity().Size2D()>=150.f;
        if (!bMayArm) ArmFailure=TEXT("BALL_SPEED");
    }
    if ((!bLogTurnApproach343101 && !bMayArm) || !GetWorld() || !IsValid(ControlledBall) ||
        !IsValid(Montage) || PendingKickMode != ESoccerPendingKickMode::KickAndFollow ||
        SoccerControlState != ESoccerPlayerControlState::ChasingBall ||
        !bUseHumanTurnPhysics341 || !bUseHumanKickMontagePhysicalTiming || !CanCorrectAutoPassDestination34393()) return false;
    const float Now=GetWorld()->GetTimeSeconds();
    if (Now<NextTurnApproachDiag343101 && Now>=NextTurnApproachDiag343101-.12f) return false;
    NextTurnApproachDiag343101=Now+.12f;
    const uint32 Id=++TurnApproachDiagId343101;
#if WITH_EDITOR && WITH_EDITORONLY_DATA
    namespace Prep=SoccerTurnApproachPlanner343101;
    Prep::FInput In;
    const TCHAR* SnapshotFailure=TEXT("UNKNOWN");
    if (!BuildTurnApproachInput343102(Montage,Marker,AuthoredHit,Direction,In,&SnapshotFailure,bStrong))
    {
        if (UseUC432TurnPlanning() && bLogHumanPositionUC6 && CVarHumanAuditUC61.GetValueOnGameThread()!=0)
            SOCCER_TRACE_EVENT83(this,Id,INDEX_NONE,TEXT("HUMAN_UC61_SKIP"),
                FString::Printf(TEXT("order=%u route=%s stage=SNAPSHOT reason=%s montage=%s strong=%d speed=%.6f"),
                    ChainedAutoPassSequence3439,Route,SnapshotFailure,*GetNameSafe(Montage),bStrong?1:0,GetVelocity().Size2D()));
        if (bLogDynamicTurnPreparation343103) UE_LOG(LogTemp,Display,TEXT("[HumanPrep343103] SNAP id=%u why=%s"),Id,SnapshotFailure);
        if (bFirstReverse && bLogHumanStrictTurn343105385)
            UE_LOG(LogTemp,Display,TEXT("[HumanFirst34310538521] SNAP id=%u why=%s"),Id,SnapshotFailure);
        if (bLogTurnApproach343101) UE_LOG(LogTemp,Display,TEXT("[HumanPrep343101] SKIP id=%u why=SNAPSHOT"),Id);
        return false;
    }
    TArray<FSoccerBallTrajectorySample> Samples;
    if (!SoccerTurnApproachCapture343105::CaptureTrajectory(ControlledBall,.20f+AuthoredHit+In.Turn.Frame,Samples))
    {
        if (In.bHumanContactScopeUC61 && bLogHumanPositionUC6 && CVarHumanAuditUC61.GetValueOnGameThread()!=0)
            SOCCER_TRACE_EVENT83(this,Id,INDEX_NONE,TEXT("HUMAN_UC61_SKIP"),
                FString::Printf(TEXT("order=%u route=%s stage=TRAJECTORY reason=PATH samples=%d horizonS=%.6f revision=%d"),
                    ChainedAutoPassSequence3439,Route,Samples.Num(),.20f+AuthoredHit+In.Turn.Frame,
                    IsValid(ControlledBall)?ControlledBall->GetTrajectoryRevision():-1));
        if (bFirstReverse && bLogHumanStrictTurn343105385)
            UE_LOG(LogTemp,Display,TEXT("[HumanFirst34310538521] PATH id=%u b=%.0f"),Id,ControlledBall->GetBallPhysicsVelocity().Size2D());
        if (bLogTurnApproach343101) UE_LOG(LogTemp,Display,TEXT("[HumanPrep343101] SKIP id=%u why=PATH"),Id); return false;
    }
    const bool bMeasureUC62=In.bHumanFrameContactUC61 && In.SampleHumanFeetUC62 &&
        CVarHumanAuditUC61.GetValueOnGameThread()!=0 && CVarHumanAuditUC62.GetValueOnGameThread()!=0 &&
        bLogHumanPositionUC6 && SoccerTraceBridge83::Active();
    const double SearchStartedUC62=bMeasureUC62?FPlatformTime::Seconds():0.0;
    const Prep::FResult R=Prep::Search(In,Samples);
    const double LiveMsUC62=bMeasureUC62?(FPlatformTime::Seconds()-SearchStartedUC62)*1000.0:-1.0;
    TraceHumanSearchUC61(In,Samples,R,Id,Route,TEXT("INITIAL"),0.f,nullptr,LiveMsUC62);
    if (In.ExitClearUC433)
    {
        const int32 ExitIndex=int32(Prep::EReject::SelfPathUC433);
        SOCCER_TRACE_EVENT83(this,Id,INDEX_NONE,TEXT("HUMAN_UC433_PLAN_EXIT"),
            FString::Printf(TEXT("order=%u checked=%d blocked=%d blockedNow=%d immediate=%d executable=%d"),
                ChainedAutoPassSequence3439,R.ExitCandidatesUC433,R.Rejected[ExitIndex],R.ImmediateRejected[ExitIndex],
                R.Immediate.bValid?1:0,R.Executable.bValid?1:0));
    }
    SOCCER_TRACE_EVENT83(this,Id,INDEX_NONE,TEXT("HUMAN_APPROACH_SEARCH"),FString::Printf(TEXT("order=%u montage=%s tested=%d immediate=%d prepared=%d executable=%d bestMiss=%.6f immediateFoot=%.6f executableFoot=%.6f limit=%.6f"),ChainedAutoPassSequence3439,*GetNameSafe(Montage),R.Tested,R.Immediate.bValid?1:0,R.Prepared.bValid?1:0,R.Executable.bValid?1:0,R.BestMiss,R.Immediate.WorstFoot,R.Executable.WorstFoot,In.Turn.ContactDistance));
    if (bLogHumanStrictTurn343105385 && (bFirstReverse || UseSelectedRunFamily34310538524()))
    {
        UE_LOG(LogTemp,Display,TEXT("[HumanFirst34310538524] MODE id=%u sel=%.0f run=%.0f fast=%.0f"),
            Id,SelectedMovementSpeed,RunSpeed,FastRunSpeed);
        UE_LOG(LogTemp,Display,TEXT("[HumanFirst34310538524] FAMILY id=%u fast=%d p=%.0f min=%.0f max=%.0f grid=%d"),
            Id,bStrong?1:0,In.Move.Velocity.Size2D(),In.MinSpeed,In.MaxSpeedExclusive343104,
            In.bFrameAlignedFirstNormal34310538523?1:0);
    }
    if (bFirstReverse && bLogHumanStrictTurn343105385)
    {
        UE_LOG(LogTemp,Display,TEXT("[HumanFirst34310538523] FAMILY id=%u fast=%d p=%.0f cap=%.0f"),
            Id,bStrong?1:0,In.Move.Velocity.Size2D(),In.Move.MaxSpeed);
        UE_LOG(LogTemp,Display,TEXT("[HumanFirst34310538523] BOUNDS id=%u min=%.0f max=%.0f frame=%.0f"),
            Id,In.MinSpeed,In.MaxSpeedExclusive343104,In.Turn.Frame*1000.f);
        UE_LOG(LogTemp,Display,TEXT("[HumanFirst34310538523] SEARCH id=%u grid=%d n=%d prep=%d"),
            Id,In.bFrameAlignedFirstNormal34310538523?1:0,R.Tested,R.Executable.bValid?1:0);
        using E=Prep::EReject;
        UE_LOG(LogTemp,Display,TEXT("[HumanFirst34310538523] REJ id=%u speed=%d fam=%d start=%d"),Id,
            R.Rejected[int32(E::Speed)],R.Rejected[int32(E::Family)],R.Rejected[int32(E::Start)]);
        UE_LOG(LogTemp,Display,TEXT("[HumanFirst34310538523] GEO id=%u body=%d reach=%d dir=%d foot=%d"),Id,
            R.Rejected[int32(E::Body)],R.Rejected[int32(E::Reach)],R.Rejected[int32(E::Direction)],R.Rejected[int32(E::Foot)]);
    }
    // 3431053851: compare the five-sample window against the stable search.
    // Same trajectory and locomotion snapshot; the shadow result never drives
    // SelectInitial, a reservation, movement, montage selection or a kick.
    if (bMayArm && CanUseHumanStrictTurn343105385() && bLogHumanStrictTurn343105385 &&
        bLogHumanTurnWindow3431053851)
    {
        Prep::FInput Shadow=In;
        Shadow.bFullContactWindow343105385=true;
        Shadow.Turn.ContactDistance=FMath::Min(In.Turn.ContactDistance,
            In.Move.BallRadius+FMath::Clamp(HumanFootSegmentTolerance3433,0.f,15.f));
        const Prep::FResult Strict=Prep::Search(Shadow,Samples);
        UE_LOG(LogTemp,Display,TEXT("[HumanPhysical343105385] WINDOW id=%u seq=%u"),Id,ChainedAutoPassSequence3439);
        UE_LOG(LogTemp,Display,TEXT("[HumanPhysical343105385] WIN3 id=%u now=%d prep=%d miss=%.1f"),
            Id,R.Immediate.bValid?1:0,R.Executable.bValid?1:0,R.BestMiss);
        UE_LOG(LogTemp,Display,TEXT("[HumanPhysical343105385] WIN5 id=%u now=%d prep=%d miss=%.1f"),
            Id,Strict.Immediate.bValid?1:0,Strict.Executable.bValid?1:0,Strict.BestMiss);
        UE_LOG(LogTemp,Display,TEXT("[HumanPhysical343105385] WIN_LIMIT id=%u old=%.1f new=%.1f"),
            Id,In.Turn.ContactDistance,Shadow.Turn.ContactDistance);
    }
    if (bLogTurnApproach343101)
    {
    UE_LOG(LogTemp,Display,TEXT("[HumanPrep343101] START id=%u seq=%u via=%s p=%.0f"),Id,ChainedAutoPassSequence3439,Route,In.Move.Velocity.Size2D());
    UE_LOG(LogTemp,Display,TEXT("[HumanPrep343101] MONT id=%u %s"),Id,*GetNameSafe(Montage));
    UE_LOG(LogTemp,Display,TEXT("[HumanPrep343101] CTX id=%u t=%.3f rev=%d d=%.1f"),Id,Now,
        ControlledBall->GetTrajectoryRevision(),FVector::Dist2D(In.Move.Origin,ControlledBall->GetActorLocation()));
    UE_LOG(LogTemp,Display,TEXT("[HumanPrep343101] TARGET id=%u x=%.0f y=%.0f"),Id,In.Target.X,In.Target.Y);
    UE_LOG(LogTemp,Display,TEXT("[HumanPrep343101] RESULT id=%u n=%d now=%d prep=%d"),Id,R.Tested,R.Immediate.bValid?1:0,R.PreparedNear);
    UE_LOG(LogTemp,Display,TEXT("[HumanPrep343101] MISS id=%u d=%.1f lim=%.1f"),Id,R.BestMiss,In.Turn.ContactDistance);
    const auto LogRejects=[&](const TCHAR* Label,const int32* Counts)
    {
        using E=Prep::EReject;
        UE_LOG(LogTemp,Display,TEXT("[HumanPrep343101] %s id=%u path=%d speed=%d family=%d start=%d"),Label,Id,
            Counts[int32(E::Path)],Counts[int32(E::Speed)],Counts[int32(E::Family)],Counts[int32(E::Start)]);
        UE_LOG(LogTemp,Display,TEXT("[HumanPrep343101] %s id=%u body=%d time=%d height=%d"),Label,Id,
            Counts[int32(E::Body)],Counts[int32(E::Time)],Counts[int32(E::Height)]);
        UE_LOG(LogTemp,Display,TEXT("[HumanPrep343101] %s id=%u reach=%d dir=%d foot=%d"),Label,Id,
            Counts[int32(E::Reach)],Counts[int32(E::Direction)],Counts[int32(E::Foot)]);
    };
    LogRejects(TEXT("REJ_NOW"),R.ImmediateRejected);
    LogRejects(TEXT("REJ_ALL"),R.Rejected);
    const auto LogPlan=[&](const TCHAR* Label,const Prep::FCandidate& C)
    {
        if (!C.bValid) return;
        UE_LOG(LogTemp,Display,TEXT("[HumanPrep343101] %s id=%u wait=%.0f yaw=%.0f frac=%.2f"),Label,Id,C.Wait*1000.f,C.Offset,C.Fraction);
        UE_LOG(LogTemp,Display,TEXT("[HumanPrep343101] HIT id=%u p=%.0f ang=%.0f rate=%.2f"),Id,C.Speed,C.Angle,C.Rate);
        UE_LOG(LogTemp,Display,TEXT("[HumanPrep343101] FOOT id=%u side=%d d=%.1f rad=%.1f"),Id,C.Side,C.WorstFoot,C.WorstReach);
        UE_LOG(LogTemp,Display,TEXT("[HumanPrep343101] TIME id=%u hit=%.0f startD=%.1f"),Id,C.Hit*1000.f,C.StartDistance);
    };
    LogPlan(TEXT("NOW"),R.Immediate); LogPlan(TEXT("PREP"),R.Prepared);
    // Exportable actor-local calibration at the contact marker. Future cooked
    // use requires a validated mesh/montage-specific baked asset; not enabled here.
    UE_LOG(LogTemp,Display,TEXT("[HumanPrep343101] GEO id=%u marker=%.1f mesh=%s"),Id,Marker*1000.f,*GetNameSafe(GetMesh()->SkeletalMesh));
    for (int32 Point=0;Point<4;++Point)
    {
        const FVector& P=In.Turn.Feet[Point];
        UE_LOG(LogTemp,Display,TEXT("[HumanPrep343101] LOCAL id=%u i=%d x=%.2f y=%.2f z=%.2f"),Id,Point,P.X,P.Y,P.Z);
    }
    }
    if (!bStrong && bLogNormalRunAutoPassTurn343104)
        UE_LOG(LogTemp,Display,TEXT("[HumanFamily343104] SEARCH id=%u p=%.0f now=%d prep=%d"),Id,
            In.Move.Velocity.Size2D(),R.Immediate.bValid?1:0,R.Executable.bValid?1:0);
    // UC4.3.2 requires the same 2 cm foot prediction margin for immediate
    // and prepared target-turn starts in both families.
    namespace Shared=SoccerAutoPassPreparation34310532;
    const bool bStrictHard34310538524=bUseSelectedRunTurnFamily34310538524 &&
        FCString::Strcmp(Route,TEXT("HARD_CONTACT"))==0;
    const Shared::EInitial Initial34310532=Shared::SelectInitial(R,In.Turn.ContactDistance,bMayArm,
        bStrong && !bFirstReverse && !bUC12Final && !bStrictHard34310538524 && !UseUC432TurnPlanning());
    if (bFirstReverse && bLogHumanStrictTurn343105385)
    {
        UE_LOG(LogTemp,Display,TEXT("[HumanFirst34310538521] PLAN id=%u via=%s b=%.0f ang=%.0f"),Id,Route,ControlledBall->GetBallPhysicsVelocity().Size2D(),In.ReferenceAngle);
        UE_LOG(LogTemp,Display,TEXT("[HumanFirst34310538521] DEC id=%u now=%d prep=%d miss=%.1f"),Id,
            Initial34310532==Shared::EInitial::Commit?1:0,Initial34310532==Shared::EInitial::Prepare?1:0,R.BestMiss);
    }
    SOCCER_TRACE_EVENT83(this,Id,INDEX_NONE,TEXT("HUMAN_APPROACH_DECISION"),FString::Printf(TEXT("order=%u decision=%s"),ChainedAutoPassSequence3439,Initial34310532==Shared::EInitial::Commit?TEXT("COMMIT"):Initial34310532==Shared::EInitial::Prepare?TEXT("PREPARE"):TEXT("NONE")));
    if (In.bHumanContactScopeUC61 && bLogHumanPositionUC6 && CVarHumanAuditUC61.GetValueOnGameThread()!=0)
        SOCCER_TRACE_EVENT83(this,Id,INDEX_NONE,TEXT("HUMAN_UC61_SELECT"),
            FString::Printf(TEXT("order=%u decision=%d route=%s mayArm=%d armFailure=%s firstReverse=%d finalReverse=%d strictHard=%d nowReady=%d preparedValid=%d executableValid=%d"),
                ChainedAutoPassSequence3439,static_cast<int32>(Initial34310532),Route,bMayArm?1:0,ArmFailure?ArmFailure:TEXT("UNKNOWN"),
                bFirstReverse?1:0,bUC12Final?1:0,bStrictHard34310538524?1:0,
                Shared::IsReady(R.Immediate,In.Turn.ContactDistance)?1:0,R.Prepared.bValid?1:0,R.Executable.bValid?1:0));
    if (Initial34310532==Shared::EInitial::Commit)
    {
        SOCCER_TRACE_EVENT83(this,HumanTurnId34+1,INDEX_NONE,TEXT("HUMAN_APPROACH_COMMIT"),FString::Printf(TEXT("prepId=%u order=%u foot=%.6f side=%d rate=%.6f hitS=%.6f"),Id,ChainedAutoPassSequence3439,R.Immediate.WorstFoot,R.Immediate.Side,R.Immediate.Rate,R.Immediate.Hit));
        AutoPassPreparation34310532.MarkAttempted();
        if (bFirstReverse && bLogHumanStrictTurn343105385)
            UE_LOG(LogTemp,Display,TEXT("[HumanFirst34310538521] COMMIT turn=%u foot=%.1f rate=%.2f"),HumanTurnId34+1,R.Immediate.WorstFoot,R.Immediate.Rate);
        if (bFirstReverse)
        {
            FirstReversePredictedTurn34310538522=HumanTurnId34+1;
            FirstReversePredictedFoot34310538522=R.Immediate.WorstFoot;
        }
        TraceHumanCommitUC61(In,Samples,R.Immediate,Montage,Marker,Id,false);
        CommitPreparedTurn343104(bStrong,Direction,Montage,R.Immediate.Rate);
        return true;
    }
    if (Initial34310532==Shared::EInitial::None)
    {
        if (bLogDynamicTurnPreparation343103 && R.Prepared.bValid)
        {
            UE_LOG(LogTemp,Display,TEXT("[HumanPrep343103] NO_ARM id=%u why=%s b=%.0f"),Id,
                !bMayArm?ArmFailure:(R.Immediate.bValid?TEXT("IMMEDIATE"):TEXT("EXEC_MARGIN")),
                ControlledBall->GetBallPhysicsVelocity().Size2D());
            UE_LOG(LogTemp,Display,TEXT("[HumanPrep343103] PLAN id=%u ms=%.0f frac=%.2f foot=%.1f"),
                Id,R.Prepared.Wait*1000.f,R.Prepared.Fraction,R.Prepared.WorstFoot);
        }
        return false;
    }
    const Prep::FCandidate& C=R.Executable;
    // Mark attempted BEFORE commanding any movement, including if the live
    // fixed-command revalidation cancels immediately.
    if (!AutoPassPreparation34310532.Arm(ControlledBall,Montage,ControlledBall->GetTrajectoryRevision(),
        ChainedAutoPassSequence3439,Id,PendingKickTarget,bStrong,Now,In.Move.Velocity,C)) return false;
    if (bLogTurnPreparation343102)
    {
        UE_LOG(LogTemp,Display,TEXT("[HumanPrep343102] ARM id=%u seq=%u via=%s b=%.0f"),Id,ChainedAutoPassSequence3439,Route,ControlledBall->GetBallPhysicsVelocity().Size2D());
        UE_LOG(LogTemp,Display,TEXT("[HumanPrep343102] CMD id=%u ms=%.0f yaw=%.0f frac=%.2f"),Id,C.Wait*1000.f,C.Offset,C.Fraction);
        UE_LOG(LogTemp,Display,TEXT("[HumanPrep343102] EXPECT id=%u p=%.0f foot=%.1f rate=%.2f"),Id,C.Speed,C.WorstFoot,C.Rate);
    }
    return UpdateTurnPreparation343102();
#else
    if (bLogTurnApproach343101) UE_LOG(LogTemp,Display,TEXT("[HumanPrep343101] SKIP id=%u why=EDITOR_GEOMETRY"),Id);
    return false;
#endif
}

// The selected locomotion mode, not overlap of two absolute speed thresholds,
// determines the family for open-play human self-passes in selected Running.
// Retain the old thresholds for other modes, bots, and non-experimental contexts.
bool AThirdPersonCppCharacter::UseSelectedRunFamily34310538524() const
{
    return bUseSelectedRunTurnFamily34310538524 && bUseNormalRunAutoPassTurn343104 &&
        PendingKickMode==ESoccerPendingKickMode::KickAndFollow &&
        IsSelectedMovementSpeed(RunSpeed) && !IsSelectedMovementSpeed(FastRunSpeed) &&
        CanUseHumanStrictTurn343105385();
}

float AThirdPersonCppCharacter::GetNormalAutoPassTurnMaxExclusive34310538524() const
{
    const float OldMax=FMath::Min(NormalRunDribbleTurnMaxPlayerSpeed,StrongRunDribbleTurnMinPlayerSpeed);
    // The one cm/s exclusive-bound allowance includes the actual Running cap,
    // not the speed of a sprint that has not decelerated yet. The planner also
    // independently caps every movement command at CharacterMovement.MaxWalkSpeed.
    return UseSelectedRunFamily34310538524()?RunSpeed+1.f:OldMax;
}

bool AThirdPersonCppCharacter::IsStrongAutoPassTurnSpeed34310538524(float Speed) const
{
    return FMath::IsFinite(Speed) && Speed>=StrongRunDribbleTurnMinPlayerSpeed &&
        !UseSelectedRunFamily34310538524();
}

bool AThirdPersonCppCharacter::IsNormalTurnSpeed343104(float Speed) const
{
    return bUseNormalRunAutoPassTurn343104 && FMath::IsFinite(Speed) &&
        Speed>=NormalRunDribbleTurnMinPlayerSpeed &&
        Speed<GetNormalAutoPassTurnMaxExclusive34310538524();
}

bool AThirdPersonCppCharacter::TryPlanNormalAutoPass343104(const TCHAR* Route)
{
#if WITH_EDITOR && WITH_EDITORONLY_DATA
    if (IsUC11ReverseOrder(PendingKickTarget)) return false;
    if (!IsNormalTurnSpeed343104(GetVelocity().Size2D()) || !AutoPassPreparation34310532.CanArm() || !CanPrepareTurn343102() ||
        (!UseUC432TurnPlanning() && ControlledBall->GetBallPhysicsVelocity().Size2D()<150.f)) return false;
    const float Distance=FVector::Dist2D(GetActorLocation(),ControlledBall->GetActorLocation());
    if (Distance>GetHumanFootImpactMaxDistance3432()+FMath::Clamp(PreBrakeTurnExtraReach34310,0.f,80.f)) return false;
    const FVector Direction=(PendingKickTarget-ControlledBall->GetActorLocation()).GetSafeNormal2D();
    if (Direction.IsNearlyZero()) return false;
    float Angle=0.f;
    UAnimMontage* Montage=SelectNormalRunDribbleTurnMontageForDirection(Direction,Angle);
    const auto Skip=[&](const TCHAR* Why)
    {
        const float Now=GetWorld()->GetTimeSeconds();
        if (bLogNormalRunAutoPassTurn343104 && Now>=NextTurnApproachDiag343101)
        {
            NextTurnApproachDiag343101=Now+.12f;
            UE_LOG(LogTemp,Display,TEXT("[HumanFamily343104] SKIP why=%s p=%.0f ang=%.0f"),Why,GetVelocity().Size2D(),Angle);
        }
        return false;
    };
    if (!IsValid(Montage)) return Angle>=NormalRunDribbleTurnMinAngleDegrees?Skip(TEXT("ASSET")):false;
    bool bMarker=false; float Marker=-1.f;
    const float Hit=ResolveHumanTurnImpactDelay34(Montage,false,bMarker,Marker);
    if (!bMarker) return Skip(TEXT("MARKER"));
    return DiagnoseTurnApproach343101(Montage,Marker,Hit,Direction,Route,false);
#else
    return false;
#endif
}

void AThirdPersonCppCharacter::CommitPreparedTurn343104(bool bStrong, const FVector& Direction,
    UAnimMontage* Montage, float Rate)
{
    const FVector Target=PendingKickTarget;
    const float Speed=GetVelocity().Size2D();
    if (CanPlanUC12FinalTurn())
    {
        SOCCER_TRACE_EVENT83(this,HumanTurnId34+1,INDEX_NONE,TEXT("HUMAN_ORDER_UC12_FINAL_TURN"),
            FString::Printf(TEXT("montage=%s rate=%.3f speed=%.2f target=%s"),*GetNameSafe(Montage),Rate,Speed,*Target.ToString()));
        UC12DriveCap=-1.f;
        UpdateEnergyAdjustedMovementSpeed();
    }
    LastPreparedTurn34310538524=HumanTurnId34+1;
    if (!bStrong && bLogNormalRunAutoPassTurn343104)
        UE_LOG(LogTemp,Display,TEXT("[HumanFamily343104] COMMIT turn=%u p=%.0f rate=%.2f"),HumanTurnId34+1,Speed,Rate);
    CancelTurnPreparation343102(TEXT("COMMIT"));
    ResetPreBrakeTurn34310();
    PendingKickMode=ESoccerPendingKickMode::None;
    bHasPendingKickHorizontalSpeedOverride=false; PendingKickHorizontalSpeedOverride=0.f;
    if (bStrong)
        StartStrongRunDribbleTurn(Direction,Montage,GetBasePhysicalDribbleTouchSpeed34391(Speed),
            DribbleTouchUpwardSpeed,true,Target,ESoccerPendingKickMode::KickAndFollow,TargetKickHorizontalSpeed,false,Rate);
    else
        StartNormalRunDribbleTurn(Direction,Montage,GetBasePhysicalDribbleTouchSpeed34391(Speed),
            DribbleTouchUpwardSpeed,Rate,&Target,TargetKickHorizontalSpeed);
}

void AThirdPersonCppCharacter::ResetPreBrakeTurn34310()
{
	PreBrakeBall34310.Reset();
	PreBrakeVelocity34310 = PreBrakeTarget34310 = FVector::ZeroVector;
	PreBrakeBallLocation34310 = PreBrakeBallVelocity34310 = FVector::ZeroVector;
	PreBrakeYaw34310 = 0.f;
	PreBrakeTime34310 = NextPreBrakeEval34310 = -1.f;
	PreBrakeRevision34310 = -1;
	PreBrakeSequence34310 = 0;
	bPreBrakeLateLogged34310 = false;
}

bool AThirdPersonCppCharacter::EvaluatePreBrakeTurn34310(float Wanted, bool bNeedContact)
{
    if (IsUC11ReverseOrder(PendingKickTarget)) { ResetPreBrakeTurn34310(); return false; }
	if (!bUsePreBrakeTurn34310 || !bIsAutoPassFollowActive ||
		SoccerControlState != ESoccerPlayerControlState::ChasingBall ||
		PendingKickMode != ESoccerPendingKickMode::KickAndFollow ||
		!HasActiveHumanBallClaim() || !CanCorrectAutoPassDestination34393() ||
		bHumanDribbleRepositioningBehindBall || bHumanDribbleRepositionPreparedTouch ||
		AutoPassRetryUntil34392 >= 0.f || !bUseHumanKickMontagePhysicalTiming || !bUseHumanTurnPhysics341)
	{
		ResetPreBrakeTurn34310();
		return false;
	}
	const float Now = GetWorld()->GetTimeSeconds();
	const FVector Velocity = GetVelocity();
	const float Speed = Velocity.Size2D();
	const FVector BallLocation = ControlledBall->GetActorLocation();
	const FVector BallVelocity = ControlledBall->GetBallPhysicsVelocity();
	const float Distance = FVector::Dist2D(GetActorLocation(), BallLocation);
	const int32 Revision = ControlledBall->GetTrajectoryRevision();
	if (!FMath::IsFinite(Wanted) || Velocity.ContainsNaN() || BallLocation.ContainsNaN() || BallVelocity.ContainsNaN() ||
		PendingKickTarget.ContainsNaN() || !FMath::IsFinite(Speed) || !FMath::IsFinite(Distance)) return false;
	if (PreBrakeTime34310 < 0.f || Now < PreBrakeTime34310 || Now - PreBrakeTime34310 > .25f ||
		PreBrakeBall34310.Get() != ControlledBall || PreBrakeRevision34310 != Revision ||
		PreBrakeSequence34310 != ChainedAutoPassSequence3439 ||
		FVector::DistSquared2D(PreBrakeTarget34310, PendingKickTarget) > 1.f)
	{
		ResetPreBrakeTurn34310();
		PreBrakeBall34310 = ControlledBall;
		PreBrakeTarget34310 = PendingKickTarget;
		PreBrakeVelocity34310 = Velocity;
		PreBrakeBallLocation34310 = BallLocation;
		PreBrakeBallVelocity34310 = BallVelocity;
		PreBrakeYaw34310 = GetActorRotation().Yaw;
		PreBrakeTime34310 = Now;
		PreBrakeRevision34310 = Revision;
		PreBrakeSequence34310 = ChainedAutoPassSequence3439;
		if (bLogPreBrakeTurn34310 && Speed >= StrongRunDribbleTurnMinPlayerSpeed)
		{
			UE_LOG(LogTemp, Display, TEXT("[HumanTurn34310] SNAP id=%u p=%.0f want=%.0f d=%.0f"),
				PreBrakeSequence34310, Speed, Wanted, Distance);
			UE_LOG(LogTemp, Display, TEXT("[HumanTurn34310] DIR id=%u vx=%.0f vy=%.0f yaw=%.0f b=%.0f"),
				PreBrakeSequence34310, PreBrakeVelocity34310.X, PreBrakeVelocity34310.Y, PreBrakeYaw34310,
				PreBrakeBallVelocity34310.Size2D());
		}
	}
	// Never use a historical speed to resurrect a fast-run montage. A late
	// order/decision is recorded; the already validated governor keeps control.
	if (!IsStrongAutoPassTurnSpeed34310538524(Speed))
	{
		if (bLogPreBrakeTurn34310 && !bPreBrakeLateLogged34310 && !UseSelectedRunFamily34310538524() &&
			PreBrakeVelocity34310.Size2D() >= StrongRunDribbleTurnMinPlayerSpeed)
		{
			bPreBrakeLateLogged34310 = true;
			UE_LOG(LogTemp, Display, TEXT("[HumanTurn34310] LATE id=%u pre=%.0f p=%.0f ms=%.0f"),
				PreBrakeSequence34310, PreBrakeVelocity34310.Size2D(), Speed, (Now-PreBrakeTime34310)*1000.f);
		}
        if (bNeedContact && Distance>GetHumanFootImpactMaxDistance3432() &&
            !bChainedAutoPassBrake3439 && !bChainedAutoPassRecover3439 &&
            TryPlanNormalAutoPass343104(TEXT("RUN_EARLY"))) return true;
		return false;
	}
	// This is an early START check, not an early kick. Inside normal reach
	// ExecutePendingKick already has first refusal. Never bypass a rejected setup.
	const float Reach = GetHumanFootImpactMaxDistance3432();
	const float ExtraReach = FMath::Clamp(PreBrakeTurnExtraReach34310, 0.f, 80.f);
	if (!bNeedContact || Distance <= Reach || Distance > Reach + ExtraReach ||
		bChainedAutoPassBrake3439 || bChainedAutoPassRecover3439 ||
		!ControlledBall->IsNearGroundForPrediction() ||
		Now - LastKickTime < RepossessDelayAfterKick || !IsAutoPassTouchCooldownReady3433()) return false;
	const FVector Incoming = Velocity.GetSafeNormal2D();
	const FVector ToBall = (BallLocation - GetActorLocation()).GetSafeNormal2D();
	const FVector Direction = (PendingKickTarget - BallLocation).GetSafeNormal2D();
	if (Incoming.IsNearlyZero() || ToBall.IsNearlyZero() || Direction.IsNearlyZero() ||
		FVector::DotProduct(Incoming, ToBall) < .75f ||
		FVector::DotProduct(Incoming, GetActorForwardVector().GetSafeNormal2D()) < .82f) return false;
	float Angle = 0.f;
	UAnimMontage* Montage = SelectStrongRunDribbleTurnMontageForDirection(Direction, Angle);
	UAnimInstance* Anim = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr;
	if (!IsValid(Montage) || !IsValid(Anim) || Anim->IsAnyMontagePlaying()) return false;
	bool bMarker = false;
	float Marker = -1.f;
	const float AuthoredHit = ResolveHumanTurnImpactDelay34(Montage, true, bMarker, Marker);
	if (!bMarker || !FMath::IsFinite(AuthoredHit) || AuthoredHit <= 0.f || AuthoredHit > .60f ||
		!FMath::IsFinite(Montage->RateScale) || Montage->RateScale <= KINDA_SMALL_NUMBER) return false;
	if (Now < NextPreBrakeEval34310) return false;
	NextPreBrakeEval34310 = Now + .05f;
    if (UseUC432TurnPlanning())
    {
        // Do not fall through to the legacy radial-only immediate start.
        return DiagnoseTurnApproach343101(Montage,Marker,AuthoredHit,Direction,TEXT("UC432_EARLY"),true);
    }
	const float Delta34310 = GetWorld()->GetDeltaSeconds();
	// A long hitch invalidates the one-frame safety envelope; keep the brake.
	if (!FMath::IsFinite(Delta34310) || Delta34310 <= 0.f || Delta34310 > .08f) return false;
	const float Frame = FMath::Max(.008f, Delta34310);
	const float MaxRate = FMath::Clamp(HumanTurnMaxPlayRate341, 1.f,
		FMath::Max(1.f, HumanKickMontageMaximumPhysicalPlayRate));
	const UCapsuleComponent* Capsule = GetCapsuleComponent();
	if (!Capsule) return false;
	const float GroundZ = GetActorLocation().Z - Capsule->GetScaledCapsuleHalfHeight();
	const float SafeReach = FMath::Max(1.f, Reach - FMath::Max(0.f, HumanDribbleTurnPredictionSafetyMargin));
	const FVector Right = FVector::CrossProduct(FVector::UpVector, Direction).GetSafeNormal();
	TArray<FSoccerBallTrajectorySample> Samples;
	if (!ControlledBall->BuildDiagnosticTrajectory34224(AuthoredHit + Frame, .02f, Samples) || Samples.Num() < 2)
	{
		if (bLogPreBrakeTurn34310)
			UE_LOG(LogTemp, Display, TEXT("[HumanTurn34310] SKIP id=%u why=NO_PATH"), PreBrakeSequence34310);
		return false;
	}
	// Reuse the ball's rolling prediction and the same authored turn brake as
	// UpdateHumanTurnMovement341. A ground/obstacle change makes the trial invalid.
	const auto SampleBall = [&Samples](float Time, FVector& OutLocation) -> bool
	{
		for (int32 Index = 0; Index < Samples.Num(); ++Index)
		{
			const FSoccerBallTrajectorySample& Current = Samples[Index];
			if (Current.bTrajectoryTerminated || Current.bHitObstacle || Current.bAfterBounce ||
				!Current.bNearGround || Current.Location.ContainsNaN()) return false;
			if (Current.TimeFromNow >= Time && Index > 0)
			{
				const FSoccerBallTrajectorySample& Previous = Samples[Index-1];
				const float Alpha = FMath::Clamp((Time-Previous.TimeFromNow) /
					FMath::Max(KINDA_SMALL_NUMBER, Current.TimeFromNow-Previous.TimeFromNow), 0.f, 1.f);
				OutLocation = FMath::Lerp(Previous.Location, Current.Location, Alpha);
				return true;
			}
			if (Current.bBallStopped) { OutLocation = Current.Location; return true; }
		}
		return false;
	};
	float ChosenRate = 0.f, ChosenHit = 0.f, ChosenWorst = 0.f;
	const int32 RateSteps = FMath::CeilToInt((MaxRate-1.f)*10.f);
	for (int32 Step = 0; Step <= FMath::Min(20, RateSteps); ++Step)
	{
		const float Rate = FMath::Min(MaxRate, 1.f + .1f*Step);
		const float Duration = FMath::Max(.05f, Montage->GetPlayLength()) / (Rate*Montage->RateScale);
		const float Hit = AuthoredHit / Rate;
		if (Hit <= 0.f || Hit + Frame > Duration) continue;
		const float Brake = SoccerTurnPhysics341::BrakeDuration(StrongRunDribbleTurnZeroSpeedTime, Hit, bSyncHumanTurnBrakeToContact3431053852);
        const float BrakeReference3431053852=bSyncHumanTurnBrakeToContact3431053852?
            SoccerTurnPhysics341::BrakeDuration(StrongRunDribbleTurnZeroSpeedTime,Hit):0.f;
		bool bViable = true;
		float Worst = 0.f;
		for (int32 OffsetIndex = 0; OffsetIndex < 2; ++OffsetIndex)
		{
			const float Time = Hit + OffsetIndex*Frame;
			FVector PredictedBall;
			if (!SampleBall(Time, PredictedBall)) { bViable = false; break; }
			const float Height = PredictedBall.Z - GroundZ;
			if (Height < HumanFootContactMinimumHeight || Height > HumanFootContactMaximumHeight)
				{ bViable = false; break; }
			const FVector Relative = PredictedBall - GetActorLocation() - Incoming *
				SoccerTurnPhysics341::BrakeDistance(Speed, Time, Brake, true, BrakeReference3431053852);
			Worst = FMath::Max(Worst, Relative.Size2D());
			if (Worst > SafeReach || (bRequireDirectionalDribbleTurnContact &&
				(FVector::DotProduct(Relative, Direction) < -FMath::Max(0.f, HumanDribbleTurnContactRearTolerance) ||
				FMath::Abs(FVector::DotProduct(Relative, Right)) > FMath::Min(SafeReach, FMath::Max(1.f, HumanDribbleTurnContactMaxLateralOffset)))))
				{ bViable = false; break; }
		}
		if (bViable) { ChosenRate = Rate; ChosenHit = Hit; ChosenWorst = Worst; break; }
	}
	if (bLogPreBrakeTurn34310)
	{
		UE_LOG(LogTemp, Display, TEXT("[HumanTurn34310] EVAL id=%u p=%.0f d=%.0f ang=%.0f"), PreBrakeSequence34310, Speed, Distance, Angle);
		UE_LOG(LogTemp, Display, TEXT("[HumanTurn34310] DEC id=%u turn=%d rate=%.2f hit=%.0f"),
			PreBrakeSequence34310, ChosenRate > 0.f ? 1 : 0, ChosenRate, ChosenHit*1000.f);
	}
	if (ChosenRate <= 0.f)
	{
		return DiagnoseTurnApproach343101(Montage, Marker, AuthoredHit, Direction, TEXT("EARLY"));
	}
	// Immediate commit from LIVE state, no deferred reservation or velocity restore.
	// The notify, rule gate, body-path guard and recovery of 34392 still own impact.
	const FVector Target = PendingKickTarget;
	const float TouchSpeed = GetBasePhysicalDribbleTouchSpeed34391(Speed);
	if (bLogPreBrakeTurn34310)
		UE_LOG(LogTemp, Display, TEXT("[HumanTurn34310] START id=%u turn=%u d=%.0f pred=%.0f"),
			PreBrakeSequence34310, HumanTurnId34+1, Distance, ChosenWorst);
	ResetPreBrakeTurn34310();
	PendingKickMode = ESoccerPendingKickMode::None;
	bHasPendingKickHorizontalSpeedOverride = false;
	PendingKickHorizontalSpeedOverride = 0.f;
	StartStrongRunDribbleTurn(Direction, Montage, TouchSpeed, DribbleTouchUpwardSpeed, true,
		Target, ESoccerPendingKickMode::KickAndFollow, TargetKickHorizontalSpeed, false, ChosenRate);
	return true;
}

void AThirdPersonCppCharacter::CancelReceptionCarryForAction34392(const TCHAR* Reason)
{
	if (!bUseAutoPassRecovery34392 || !bIsControlledReceptionCarrying) return;
	if (bLogChainedAutoPass3439 && GetWorld())
		UE_LOG(LogTemp, Display, TEXT("[HumanChain34392] CARRY_END why=%s left=%.0f p=%.0f"),
			Reason, (ControlledReceptionCarryEndTime - GetWorld()->GetTimeSeconds()) * 1000.f, GetVelocity().Size2D());
	ClearControlledReceptionCarryState();
}

// Human-only, open-play assist. The original click remains the pending target.
void AThirdPersonCppCharacter::ResetLateralAutoPass3431053853()
{
    LateralOrderBall3431053853.Reset();
    LateralOrderTarget3431053853=LateralIncoming3431053853=FVector::ZeroVector;
    LateralLaunch3431053853=LateralDirection3431053853=FVector::ZeroVector;
    bLateralEligible3431053853=bLateralUsed3431053853=bLateralFlight3431053853=false;
    LateralStartTime3431053853=LateralNextAttempt3431053853=-1.f;
    bUC11LongReverse=false;
    bUC131SelfPathPreparation=false;
    UC131BlockedMontageBall.Reset();
    UC11OrderStart=UC11NextReport=-1.f;
    UC11SideSign=1.f;
    UC11MaxPrepTravel=0.f;
    UC12DriveCap=UC12NearStart=UC12NextGateReport=UC41NextDriveReport=-1.f;
    UC12PassPoint=FVector::ZeroVector;
    bUC12PassedPoint=false;
    bUC431Reapproach=false;
    UC431RecoveryAxis=FVector::ZeroVector;
    UC431NextReport=-1.f;
    RecoveryOrderBall3431053853.Reset();
    RecoveryOrderTarget3431053853=FVector::ZeroVector;
    RecoveryOrderCount3431053853=0;
}

void AThirdPersonCppCharacter::CaptureLateralAutoPass3431053853(bool bForceSelfPathUC131)
{
    if (!bUseLateralAutoPass3431053853 ||
        PendingKickMode!=ESoccerPendingKickMode::KickAndFollow || !CanUseHumanStrictTurn343105385()) return;
    const FVector Desired=(PendingKickTarget-ControlledBall->GetActorLocation()).GetSafeNormal2D();
    const FVector Velocity=GetVelocity();
    const float Speed=Velocity.Size2D();
    const float ReverseDot=FMath::Cos(FMath::DegreesToRadians(150.f));
    const float TargetDistanceUC11=FVector::Dist2D(PendingKickTarget,ControlledBall->GetActorLocation());
    const bool bLongGroundUC13=bUseUC11LongReversePreparation && TargetDistanceUC11>=600.f &&
        ControlledBall->IsNearGroundForPrediction() && !IsAerialActionQueuedOrPlaying() &&
        !HasPendingHumanAerialPass6AO1() && !bIsHumanStealAttemptActive;
    FVector Incoming=Velocity.GetSafeNormal2D();
    const TCHAR* IncomingSourceUC13=TEXT("VELOCITY");
    if (Velocity.ContainsNaN() || Desired.ContainsNaN() || Desired.IsNearlyZero()) return;
    // Preserve the UC1.2 path at running speed. At low speed the relative
    // position of the ball (not an arbitrary minimum player speed) tells us
    // whether a long kick would have to pass back through the player.
    if (bForceSelfPathUC131)
    {
        // The same body-path test that refused the long launch is evidence
        // for preparation, independent of speed and of the 150-degree gate.
        if (!bLongGroundUC13 || !CanCorrectAutoPassDestination34393() ||
            bLateralUsed3431053853 || bLateralFlight3431053853 || bUC11LongReverse) return;
        Incoming=(ControlledBall->GetActorLocation()-GetActorLocation()).GetSafeNormal2D();
        if (Incoming.IsNearlyZero()) Incoming=GetActorForwardVector().GetSafeNormal2D();
        if (Incoming.IsNearlyZero()) Incoming=-Desired;
        IncomingSourceUC13=TEXT("SELF_PATH_UC131");
    }
    else if (Speed<450.f)
    {
        if (!bLongGroundUC13) return;
        const FVector Approach=(ControlledBall->GetActorLocation()-GetActorLocation()).GetSafeNormal2D();
        const FVector Facing=GetActorForwardVector().GetSafeNormal2D();
        if (Approach.ContainsNaN() || Facing.ContainsNaN()) return;
        if (!Approach.IsNearlyZero() && FVector::DotProduct(Approach,Desired)<=ReverseDot)
        { Incoming=Approach; IncomingSourceUC13=TEXT("BALL_SIDE"); }
        else if (Speed>=30.f && !Incoming.IsNearlyZero() && FVector::DotProduct(Incoming,Desired)<=ReverseDot)
        { IncomingSourceUC13=TEXT("SLOW_VELOCITY"); }
        else if (Approach.IsNearlyZero() && !Facing.IsNearlyZero() && FVector::DotProduct(Facing,Desired)<=ReverseDot)
        { Incoming=Facing; IncomingSourceUC13=TEXT("OVERLAP_FACING"); }
        else return;
    }
    if (Incoming.ContainsNaN() || Incoming.IsNearlyZero() ||
        (!bForceSelfPathUC131 && FVector::DotProduct(Incoming,Desired)>ReverseDot)) return;
    const bool bLongReverseUC11=bLongGroundUC13;
    if (bLongReverseUC11)
        SOCCER_TRACE_EVENT83(this,ChainedAutoPassSequence3439,INDEX_NONE,TEXT("HUMAN_ORDER_UC13_CLASSIFY"),
            FString::Printf(TEXT("source=%s playerSpeed=%.3f angle=%.3f distance=%.3f target=%s"),IncomingSourceUC13,Speed,
                FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(Incoming,Desired),-1.f,1.f))),TargetDistanceUC11,*PendingKickTarget.ToString()));
    if (!bIsAutoPassFollowActive && !bLongReverseUC11) return;
    bUC11LongReverse=bLongReverseUC11;
    bUC131SelfPathPreparation=bLongReverseUC11 && bForceSelfPathUC131;
    if (bUC11LongReverse)
    {
        UC11OrderStart=GetWorld()->GetTimeSeconds();
        // Select a preferred side at the click; actual launch still requires a safe path.
        const FVector Side=FVector::CrossProduct(FVector::UpVector,Incoming).GetSafeNormal2D();
        const float AimSide=FVector::DotProduct(Desired,Side);
        const float BallSide=FVector::DotProduct(ControlledBall->GetActorLocation()-GetActorLocation(),Side);
        UC11SideSign=FMath::Abs(AimSide)>.05f?(AimSide>=0.f?1.f:-1.f):(BallSide>=0.f?1.f:-1.f);
        SOCCER_TRACE_EVENT83(this,ChainedAutoPassSequence3439,INDEX_NONE,TEXT("HUMAN_ORDER_UC12_PLAN"),
            FString::Printf(TEXT("side=%.0f incoming=%s target=%s"),UC11SideSign,*Incoming.ToString(),*PendingKickTarget.ToString()));
        SOCCER_TRACE_EVENT83(this,ChainedAutoPassSequence3439,INDEX_NONE,TEXT("HUMAN_ORDER_UC11_INTENT"),
            FString::Printf(TEXT("target=%s distance=%.3f angle=%.3f chained=%d"),*PendingKickTarget.ToString(),TargetDistanceUC11,
                FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(Incoming,Desired),-1.f,1.f))),bIsAutoPassFollowActive?1:0));
    }
    LateralOrderBall3431053853=ControlledBall;
    LateralOrderTarget3431053853=PendingKickTarget;
    LateralIncoming3431053853=Incoming;
    bLateralEligible3431053853=true;
    SOCCER_TRACE_EVENT83(this,ChainedAutoPassSequence3439,INDEX_NONE,TEXT("HUMAN_ORDER_LATERAL_INTENT"),FString::Printf(TEXT("target=%s incoming=%s desired=%s"),*PendingKickTarget.ToString(),*Incoming.ToString(),*Desired.ToString()));
    if (bLogLateralAutoPass3431053853)
        UE_LOG(LogTemp,Display,TEXT("[HumanLateral3431053853] INTENT id=%u p=%.0f ang=%.0f"),ChainedAutoPassSequence3439,
            GetVelocity().Size2D(),FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(Incoming,Desired),-1.f,1.f))));
}

// A blocked long launch is not a cancelled user order. Arm the existing
// bounded lateral preparation and resume on the following chase tick.
bool AThirdPersonCppCharacter::BeginUC131SelfPathPreparation(const TCHAR* Route)
{
    if (PendingKickMode!=ESoccerPendingKickMode::KickAndFollow ||
        !bUseUC11LongReversePreparation || !bUseLateralAutoPass3431053853 ||
        !CanUseHumanStrictTurn343105385() || !CanCorrectAutoPassDestination34393() ||
        bLateralUsed3431053853 || bLateralFlight3431053853 || bUC11LongReverse ||
        AutoPassRetryUntil34392>=0.f || bAutoPassRetryQueued34392) return false;
    const FVector OriginalTarget=PendingKickTarget;
    CaptureLateralAutoPass3431053853(true);
    if (!IsUC11ReverseOrder(OriginalTarget) || !bUC131SelfPathPreparation) return false;
    CancelTurnPreparation343102(TEXT("UC131_SELF_PATH"));
    AutoPassPreparation34310532.ResetOrder();
    ResetFirstReverseOrder34310538522();
    ResetChainedAutoPass3439();
    CancelReceptionCarryForAction34392(TEXT("UC131_SELF_PATH"));
    bInitialClickControlledReceptionPending=false;
    if (SoccerControlState!=ESoccerPlayerControlState::ChasingBall) EnterChasingBall();
    ClearHumanDribbleRepositionState();
    ActivateHumanBallClaim();
    ArmChaseCancelIgnoreForCurrentMovementInput();
    ShowAutoPassTargetMarker(OriginalTarget);
    SOCCER_TRACE_EVENT83(this,ChainedAutoPassSequence3439,INDEX_NONE,TEXT("HUMAN_ORDER_UC131_KEEP"),
        FString::Printf(TEXT("route=%s target=%s timeout=4.0"),Route,*OriginalTarget.ToString()));
    return true;
}

bool AThirdPersonCppCharacter::TryLateralAutoPass3431053853()
{
    if (!bUseLateralAutoPass3431053853 || !bLateralEligible3431053853 || bLateralUsed3431053853 ||
        bLateralFlight3431053853 || (!bIsAutoPassFollowActive && !IsUC11ReverseOrder(PendingKickTarget)) ||
        PendingKickMode!=ESoccerPendingKickMode::KickAndFollow ||
        LateralOrderBall3431053853.Get()!=ControlledBall || FVector::DistSquared2D(PendingKickTarget,LateralOrderTarget3431053853)>1.f ||
        !CanUseHumanStrictTurn343105385() || !CanCorrectAutoPassDestination34393() || AutoPassPreparation34310532.IsActive() ||
        AutoPassRetryUntil34392>=0.f || bAutoPassRetryQueued34392 || bHumanDribbleRepositioningBehindBall || bHumanDribbleRepositionPreparedTouch ||
        HasPendingHumanAerialPass6AO1() || bIsControlledReceptionCarrying)
    {
        if (bUC11LongReverse && GetWorld() && GetWorld()->GetTimeSeconds()>=UC12NextGateReport)
        {
            UC12NextGateReport=GetWorld()->GetTimeSeconds()+.15f;
            SOCCER_TRACE_EVENT83(this,ChainedAutoPassSequence3439,INDEX_NONE,TEXT("HUMAN_ORDER_UC12_TOUCH_WAIT"),FString(TEXT("reason=CONTEXT")));
        }
        return false;
    }
    const float Now=GetWorld()->GetTimeSeconds();
    const auto WaitUC12=[&](const TCHAR* Reason)->bool
    {
        if (bUC11LongReverse && Now>=UC12NextGateReport)
        {
            UC12NextGateReport=Now+.15f;
            SOCCER_TRACE_EVENT83(this,ChainedAutoPassSequence3439,INDEX_NONE,TEXT("HUMAN_ORDER_UC12_TOUCH_WAIT"),
                FString::Printf(TEXT("reason=%s dist=%.2f playerSpeed=%.2f ballSpeed=%.2f"),Reason,
                    FVector::Dist2D(GetActorLocation(),ControlledBall->GetActorLocation()),GetVelocity().Size2D(),ControlledBall->GetBallPhysicsVelocity().Size2D()));
        }
        return false;
    };
    if (Now-LastKickTime<RepossessDelayAfterKick || !IsAutoPassTouchCooldownReady3433() || Now<LateralNextAttempt3431053853)
        return WaitUC12(TEXT("COOLDOWN"));
    if (!ControlledBall->IsNearGroundForPrediction() || !IsBallWithinHumanFootPhysicalContact(ControlledBall))
        return WaitUC12(TEXT("REACH_OR_HEIGHT"));
    if (!CheckHumanFootGeometry3433(TEXT("LATERAL3853"),true)) return WaitUC12(TEXT("FOOT"));
    LateralNextAttempt3431053853=Now+.12f;
    ASoccerBall* Ball=ControlledBall;
    const ASoccerField* Field=MatchManager->GetSoccerField();
    const FVector Start=Ball->GetActorLocation();
    const float BaseDistance=FMath::Clamp(LateralAutoPassDistance3431053853,100.f,150.f);
    const float ExtraDistance=(bUC11LongReverse && bUseUC42ExtendedLateralTouch && FMath::IsFinite(UC42ExtraLateralDistance))
        ? FMath::Clamp(UC42ExtraLateralDistance,0.f,100.f) : 0.f;
    if (Start.ContainsNaN() || !Field->IsWorldLocationInsidePitch(Start) ||
        !Field->IsWorldLocationInsidePitch(PendingKickTarget)) return false;
    float Scale=0.f,Damping=0.f;
    if (!Ball->GetRollingDribbleModel34391(Scale,Damping) || !FMath::IsFinite(Scale) || Scale<=KINDA_SMALL_NUMBER) return false;
    const FVector Side=FVector::CrossProduct(FVector::UpVector,LateralIncoming3431053853).GetSafeNormal2D();
    float BestScore=-TNumericLimits<float>::Max(), BestInput=0.f, BestTravel=0.f;
    FVector BestDirection=FVector::ZeroVector;
    int32 BestSide=0;
    float SelectedDistance=BaseDistance;
    float SelectedLimit=450.f;
    bool bExtendedSelected=false;
    // Prefer the requested longer preparation only if the original safety
    // checks pass over the entire rolling path. Otherwise try the old touch.
    const int32 Attempts=ExtraDistance>KINDA_SMALL_NUMBER?2:1;
    for (int32 Attempt=0; Attempt<Attempts && BestInput<=0.f; ++Attempt)
    {
        const bool bExtended=Attempts==2 && Attempt==0;
        const float Distance=BaseDistance+(bExtended?ExtraDistance:0.f);
        const float MaxLaunchSpeedUC11=bExtended?650.f:450.f;
        const float MinTravel=bExtended?FMath::Max(100.f,Distance-10.f):100.f;
        const float MaxTravel=bExtended?Distance+10.f:150.f;
        if (FVector::Dist2D(Start,PendingKickTarget)<Distance+FMath::Max(60.f,AutoPassTargetArrivalRadius)) continue;
        for (int32 Sign=-1; Sign<=1; Sign+=2)
        {
            const FVector Dir=Side*static_cast<float>(Sign);
            float Input=0.f;
            if (Dir.IsNearlyZero() || !Ball->FindTwoPhaseAutoPassInput343105383(Dir,Distance,MaxLaunchSpeedUC11/Scale,true,Input) ||
                !FMath::IsFinite(Input) || Input<=0.f || (Input*Scale>MaxLaunchSpeedUC11+.01f) ||
                Ball->WouldDribbleTouchCrossOwnBody341(this,Dir,Input,0.f)) continue;
            TArray<FSoccerBallTrajectorySample> Path;
            if (!Ball->BuildPredictedTwoPhaseAutoPass343105383(Dir,Input,true,4.f,.04f,Path) || Path.Num()<2 || !Path.Last().bBallStopped) continue;
            bool bSafe=true;
            for (const auto& Sample:Path)
            {
                if (Sample.Location.ContainsNaN() || Sample.Velocity.ContainsNaN() || !Sample.bNearGround ||
                    Sample.bHitObstacle || Sample.bTrajectoryTerminated || !Field->IsWorldLocationInsidePitch(Sample.Location))
                { bSafe=false; break; }
            }
            const float Travel=FVector::Dist2D(Start,Path.Last().Location);
            if (!bSafe || Travel<MinTravel || Travel>MaxTravel) continue;
            // Prefer the side that improves the outgoing direction and keeps
            // the stopped ball closer to the player; ties are deterministic.
            const float SideQuality3853=-FVector::Dist2D(Path.Last().Location,PendingKickTarget)-.25f*FVector::Dist2D(Path.Last().Location,GetActorLocation())
                +(bUC11LongReverse && static_cast<float>(Sign)==UC11SideSign?25.f:0.f);
            if (SideQuality3853>BestScore)
            { BestScore=SideQuality3853; BestInput=Input; BestTravel=Travel; BestDirection=Dir; BestSide=Sign; }
        }
        if (BestInput>0.f)
        {
            SelectedDistance=Distance;
            SelectedLimit=MaxLaunchSpeedUC11;
            bExtendedSelected=bExtended;
        }
    }
    if (BestInput<=0.f)
    {
        if (bLogLateralAutoPass3431053853)
            UE_LOG(LogTemp,Display,TEXT("[HumanLateral3431053853] SKIP id=%u why=NO_SAFE_SIDE"),ChainedAutoPassSequence3439);
        return WaitUC12(TEXT("NO_SAFE_SIDE"));
    }
    // The preparatory touch is not a new destination. Same exact modeled
    // rolling launch (including reset spin); no target/force randomization.
    const int32 Revision=Ball->GetTrajectoryRevision();
    if (!TryRegisterHumanKickTouchForRules())
    { EndAutoPassRecovery34392(TEXT("LATERAL_RULE3853"),false); return true; }
    if (ControlledBall!=Ball || !CanUseHumanStrictTurn343105385() || Ball->GetTrajectoryRevision()!=Revision ||
        FVector::DistSquared(Ball->GetActorLocation(),Start)>1.f || PendingKickMode!=ESoccerPendingKickMode::KickAndFollow ||
        FVector::DistSquared2D(PendingKickTarget,LateralOrderTarget3431053853)>1.f ||
        !IsBallWithinHumanFootPhysicalContact(Ball) || !CheckHumanFootGeometry3433(TEXT("LATERAL_COMMIT3853"),true))
    { EndAutoPassRecovery34392(TEXT("LATERAL_CHANGED3853"),false); return true; }
    bLateralUsed3431053853=true; // consume even if the launch fails
    bool bLaunched3853=false;
    {
        const FSoccerHumanKickScope34222 Scope3853(this,Ball,TEXT("AUTO"),TEXT("LATERAL3853"),GetHumanFootImpactMaxDistance3432(),SelectedMovementSpeed);
        bLaunched3853=Ball->KickRollingAutoPass34310538(BestDirection,BestInput);
    }
    if (!bLaunched3853)
    { EndAutoPassRecovery34392(TEXT("LATERAL_NO_LAUNCH3853"),true); return true; }
    SOCCER_TRACE_EVENT83(this,ChainedAutoPassSequence3439,INDEX_NONE,TEXT("HUMAN_ORDER_UC42_LATERAL"),
        FString::Printf(TEXT("extended=%d requested=%.2f selected=%.2f planned=%.2f launch=%.3f cap=%.2f fallback=%d"),
            bExtendedSelected?1:0,BaseDistance+ExtraDistance,SelectedDistance,BestTravel,
            Ball->GetBallPhysicsVelocity().Size2D(),SelectedLimit,ExtraDistance>KINDA_SMALL_NUMBER&&!bExtendedSelected?1:0));
    if (bUseUC431KeepFirstTouchOrder && bUC11LongReverse)
        ReportUC431FirstTouch(TEXT("LAUNCHED"),Now,FVector::Dist2D(GetActorLocation(),Start),
            FVector::DotProduct(Start-GetActorLocation(),LateralIncoming3431053853));
    if (IsValid(MatchManager)) MatchManager->ReleaseControlledBallPossession(this);
    CancelTurnPreparation343102(TEXT("LATERAL3853"));
    AutoPassPreparation34310532.ResetOrder();
    ResetChainedAutoPass3439();
    EnterChasingBall();
    ActivateHumanBallClaim();
    ClearBallPursuitTarget();
    LateralLaunch3431053853=Start;
    LateralDirection3431053853=BestDirection;
    LateralStartTime3431053853=Now;
    bLateralFlight3431053853=true;
    if (bUC11LongReverse)
    {
        UC11MaxPrepTravel=0.f;
        // Continue past the old ball position through the space freed by the touch.
        // The point is fixed at launch; do not recompute an orbit around a moving ball.
        UC12PassPoint=Start+LateralIncoming3431053853*75.f-BestDirection*20.f;
        bUC12PassedPoint=false;
        SOCCER_TRACE_EVENT83(this,ChainedAutoPassSequence3439,INDEX_NONE,TEXT("HUMAN_ORDER_UC12_PASS_POINT"),
            FString::Printf(TEXT("point=%s side=%d target=%s"),*UC12PassPoint.ToString(),BestSide,*PendingKickTarget.ToString()));
        SOCCER_TRACE_EVENT83(this,ChainedAutoPassSequence3439,INDEX_NONE,TEXT("HUMAN_ORDER_UC11_PREP_KICK"),
            FString::Printf(TEXT("input=%.3f launch=%.3f planned=%.3f serial=%u origin=%s direction=%s target=%s"),BestInput,
                Ball->GetBallPhysicsVelocity().Size2D(),BestTravel,Ball->GetTargetKickLaunchSerial(),*Start.ToString(),*BestDirection.ToString(),*PendingKickTarget.ToString()));
        UE_LOG(LogTemp,Display,TEXT("[UC11] PREP travel=%.1f speed=%.1f"),BestTravel,Ball->GetBallPhysicsVelocity().Size2D());
    }
    SOCCER_TRACE_EVENT83(this,ChainedAutoPassSequence3439,INDEX_NONE,TEXT("HUMAN_ORDER_LATERAL_KICK"),FString::Printf(TEXT("side=%d travel=%.6f target=%s"),BestSide,BestTravel,*PendingKickTarget.ToString()));
    LastKickTime=LastAutoPassRedirectTime=Now;
    if (bLogLateralAutoPass3431053853)
    {
        UE_LOG(LogTemp,Display,TEXT("[HumanLateral3431053853] KICK id=%u side=%d dist=%.0f v=%.0f"),ChainedAutoPassSequence3439,BestSide,BestTravel,Ball->GetBallPhysicsVelocity().Size2D());
        UE_LOG(LogTemp,Display,TEXT("[HumanLateral3431053853] KEEP id=%u x=%.0f y=%.0f"),ChainedAutoPassSequence3439,PendingKickTarget.X,PendingKickTarget.Y);
    }
    if (bUC11LongReverse) DriveUC12AfterLateral();
    return true;
}

bool AThirdPersonCppCharacter::UpdateLateralAutoPass3431053853()
{
    if (!bLateralFlight3431053853) return false;
    if (!bUseLateralAutoPass3431053853 || !CanUseHumanStrictTurn343105385() || !CanCorrectAutoPassDestination34393() ||
        LateralOrderBall3431053853.Get()!=ControlledBall || PendingKickMode!=ESoccerPendingKickMode::KickAndFollow ||
        FVector::DistSquared2D(PendingKickTarget,LateralOrderTarget3431053853)>1.f)
    {
        EndAutoPassRecovery34392(TEXT("LATERAL_CONTEXT3853"),false);
        return true;
    }
    if (bUC131SelfPathPreparation && GetWorld()->GetTimeSeconds()-UC11OrderStart>=4.f)
    {
        EndAutoPassRecovery34392(TEXT("UC131_FLIGHT_TIMEOUT"),true);
        return true;
    }
    const float Age=GetWorld()->GetTimeSeconds()-LateralStartTime3431053853;
    const float Travel=FVector::DotProduct(ControlledBall->GetActorLocation()-LateralLaunch3431053853,LateralDirection3431053853);
    const float Speed=ControlledBall->GetBallPhysicsVelocity().Size2D();
    // The first few frames are exclusively pursuit: do not kick again from
    // the original contact. Never wait indefinitely for a blocked side touch.
    if (bUC11LongReverse) UC11MaxPrepTravel=FMath::Max(UC11MaxPrepTravel,FVector::Dist2D(ControlledBall->GetActorLocation(),LateralLaunch3431053853));
    const bool bResumeUC11=bUC11LongReverse && (Age>=1.25f || (Age>=.18f && (Travel>=65.f || Speed<=60.f)));
    const bool bResumeLegacy=!bUC11LongReverse && (Age>=1.25f || (Age>=.18f && (Travel>=65.f || Speed<=60.f)));
    if (bResumeUC11 || bResumeLegacy)
    {
        bLateralFlight3431053853=false;
        if (bUC11LongReverse)
        {
            SOCCER_TRACE_EVENT83(this,ChainedAutoPassSequence3439,INDEX_NONE,TEXT("HUMAN_ORDER_UC11_PREP_RESUME"),
                FString::Printf(TEXT("travel=%.3f maxTravel=%.3f speed=%.3f age=%.3f"),Travel,UC11MaxPrepTravel,Speed,Age));
            UE_LOG(LogTemp,Display,TEXT("[UC11] RESUME travel=%.1f speed=%.1f"),Travel,Speed);
        }
        SOCCER_TRACE_EVENT83(this,ChainedAutoPassSequence3439,INDEX_NONE,TEXT("HUMAN_ORDER_LATERAL_RESUME"),FString::Printf(TEXT("age=%.6f travel=%.6f speed=%.6f"),Age,Travel,Speed));
        ResetChainedAutoPass3439();
        if (bLogLateralAutoPass3431053853)
            UE_LOG(LogTemp,Display,TEXT("[HumanLateral3431053853] RESUME id=%u ms=%.0f travel=%.0f b=%.0f"),ChainedAutoPassSequence3439,Age*1000.f,Travel,Speed);
        return false;
    }
    if (bUC11LongReverse)
    {
        DriveUC12AfterLateral();
        return true;
    }
    const FVector Dir=(ControlledBall->GetActorLocation()-GetActorLocation()).GetSafeNormal2D();
    if (!ApplyChainedAutoPassApproach3439(Dir,false,true) && !Dir.IsNearlyZero()) AddMovementInput(Dir,1.f);
    return true;
}

// A short preparatory launch must never consume the original long target.
// This guard is shared by the pursuit tick and the direct click entry point.
bool AThirdPersonCppCharacter::IsUC11ReverseOrder(const FVector& Target) const
{
    return bUC11LongReverse && IsValid(ControlledBall) && LateralOrderBall3431053853.Get()==ControlledBall &&
        !Target.ContainsNaN() && FVector::DistSquared2D(Target,LateralOrderTarget3431053853)<=1.f;
}

bool AThirdPersonCppCharacter::IsUC11FinalAligned(const FVector& Target) const
{
    if (!IsUC11ReverseOrder(Target) || !CanUseHumanStrictTurn343105385() || !GetCharacterMovement() ||
        !GetCharacterMovement()->IsMovingOnGround() || !ControlledBall->IsNearGroundForPrediction() ||
        !IsBallWithinHumanFootPhysicalContact(ControlledBall)) return false;
    const FVector Ball=ControlledBall->GetActorLocation();
    const FVector Aim=(Target-Ball).GetSafeNormal2D();
    const FVector ToBall=Ball-GetActorLocation();
    const FVector Right=FVector::CrossProduct(FVector::UpVector,Aim);
    const FVector Velocity=GetVelocity();
    if (Aim.IsNearlyZero() || Aim.ContainsNaN() || ToBall.ContainsNaN() || Velocity.ContainsNaN()) return false;
    const bool bAligned=FVector::DotProduct(ToBall,Aim)>=15.f && FMath::Abs(FVector::DotProduct(ToBall,Right))<=25.f &&
        FVector::DotProduct(GetActorForwardVector().GetSafeNormal2D(),Aim)>=.70710678f &&
        (Velocity.Size2D()<220.f || FVector::DotProduct(Velocity.GetSafeNormal2D(),Aim)>=.70710678f);
    return bAligned && (!bUC131SelfPathPreparation || bLateralUsed3431053853) &&
        (!bLateralUsed3431053853 || (bUC12PassedPoint && ControlledBall->GetBallPhysicsVelocity().Size2D()<=120.f));
}

// UC4.1: the final touch is a continuation of the same lateral order, not
// a new possession attempt. Shorten only its re-touch delay, after clearance.
// Other kicks and possession retain RepossessDelayAfterKick.
bool AThirdPersonCppCharacter::IsUC41FinalCooldownReady() const
{
    if (!GetWorld() || !IsAutoPassTouchCooldownReady3433()) return false;
    const float Now=GetWorld()->GetTimeSeconds();
    if (Now-LastKickTime>=RepossessDelayAfterKick) return true;
    if (!bUseUC41AgilePreparation || PendingKickMode!=ESoccerPendingKickMode::KickAndFollow ||
        !IsUC11ReverseOrder(PendingKickTarget) || !CanUseHumanStrictTurn343105385() ||
        !bLateralUsed3431053853 || bLateralFlight3431053853 || !bUC12PassedPoint ||
        LateralStartTime3431053853<0.f || FMath::Abs(LastKickTime-LateralStartTime3431053853)>.001f ||
        FMath::Abs(LastAutoPassRedirectTime-LateralStartTime3431053853)>.001f ||
        Now-LateralStartTime3431053853<.30f) return false;
    const float Travel=FVector::DotProduct(ControlledBall->GetActorLocation()-LateralLaunch3431053853,LateralDirection3431053853);
    const float Speed=ControlledBall->GetBallPhysicsVelocity().Size2D();
    return FMath::IsFinite(Travel) && FMath::IsFinite(Speed) && Travel>=65.f && Speed<=120.f;
}

float AThirdPersonCppCharacter::GetUC41PreparationCap(float Distance, float Reserve, float Terminal, const FVector& Direction) const
{
    const UCharacterMovementComponent* Move=GetCharacterMovement();
    if (!Move || Direction.ContainsNaN()) return 0.f;
    const float Selected=IsSelectedMovementSpeed(FastRunSpeed)?GetEnergyAdjustedFastRunSpeed():SelectedMovementSpeed;
    const FVector V=GetVelocity();
    if (V.ContainsNaN()) return 0.f;
    // Keep the selected/energy speed authoritative. Reduce the envelope when
    // changing travel direction; never overwrite velocity or acceleration.
    const float Dot=V.Size2D()>30.f && !Direction.IsNearlyZero()?
        FVector::DotProduct(V.GetSafeNormal2D(),Direction.GetSafeNormal2D()):1.f;
    const float Factor=.65f+.35f*SoccerTurnPhysics341::PreparationSmooth01((Dot+1.f)*.5f);
    const float Decel=FMath::Max(0.f,Move->GetMaxAcceleration())*.75f*Factor;
    return SoccerTurnPhysics341::PreparationSpeedCap(Distance,Reserve,Terminal,Decel,Selected);
}

void AThirdPersonCppCharacter::ReportUC41Drive(const TCHAR* Phase, float Cap, float Gap, float Facing, float Travel)
{
    if (!bUseUC41AgilePreparation || !GetWorld() || GetWorld()->GetTimeSeconds()<UC41NextDriveReport) return;
    UC41NextDriveReport=GetWorld()->GetTimeSeconds()+.12f;
    SOCCER_TRACE_EVENT83(this,ChainedAutoPassSequence3439,INDEX_NONE,TEXT("HUMAN_ORDER_UC41_DRIVE"),
        FString::Printf(TEXT("phase=%s cap=%.2f gap=%.2f facing=%.3f travel=%.2f speed=%.2f ballSpeed=%.2f passed=%d cooldown=%d age=%.3f"),
            Phase,Cap,Gap,Facing,Travel,GetVelocity().Size2D(),IsValid(ControlledBall)?ControlledBall->GetBallPhysicsVelocity().Size2D():-1.f,
            bUC12PassedPoint?1:0,IsUC41FinalCooldownReady()?1:0,bLateralUsed3431053853?GetWorld()->GetTimeSeconds()-LateralStartTime3431053853:-1.f));
}

// UC4.3.1: the same three time gates as TryLateralAutoPass3431053853.
// This is a movement forecast only; the launch still checks all live gates.
float AThirdPersonCppCharacter::GetUC431FirstTouchCooldownRemaining(float Now) const
{
    return FMath::Max(0.f,FMath::Max(LastKickTime+RepossessDelayAfterKick-Now,
        FMath::Max(LastAutoPassRedirectTime+FMath::Max(.05f,AutoPassRedirectCooldown)-Now,
            LateralNextAttempt3431053853-Now)));
}

void AThirdPersonCppCharacter::ReportUC431FirstTouch(const TCHAR* Phase, float Now, float Distance, float Along)
{
    const AActor* PossessingActorUC431=IsValid(MatchManager)?MatchManager->GetPossessingCharacter():nullptr;
    SOCCER_TRACE_EVENT83(this,ChainedAutoPassSequence3439,INDEX_NONE,TEXT("HUMAN_ORDER_UC431_FIRST"),
        FString::Printf(TEXT("phase=%s age=%.3f remaining=%.3f kickWait=%.3f redirectWait=%.3f retryWait=%.3f dist=%.2f along=%.2f cap=%.2f speed=%.2f logical=%d possessing=%d owner=%s claim=%d retry=%d target=%s"),
            Phase,Now-UC11OrderStart,GetUC431FirstTouchCooldownRemaining(Now),
            FMath::Max(0.f,LastKickTime+RepossessDelayAfterKick-Now),
            FMath::Max(0.f,LastAutoPassRedirectTime+FMath::Max(.05f,AutoPassRedirectCooldown)-Now),
            FMath::Max(0.f,LateralNextAttempt3431053853-Now),Distance,Along,UC12DriveCap,GetVelocity().Size2D(),
            HasHumanLogicalBallControl()?1:0,IsPossessingBall()?1:0,*GetNameSafe(PossessingActorUC431),bHumanBallClaimActive?1:0,
            bUC431Reapproach?1:0,*PendingKickTarget.ToString()));
}

void AThirdPersonCppCharacter::DriveUC431FirstTouch(const FVector& Ball, const FVector& Player, float Now, bool bReapproach)
{
    const FVector ToBall=Ball-Player;
    const float Distance=ToBall.Size2D();
    const bool bWaiting=Now-LastKickTime<RepossessDelayAfterKick ||
        !IsAutoPassTouchCooldownReady3433() || Now<LateralNextAttempt3431053853;
    FVector Axis=bReapproach?UC431RecoveryAxis:ToBall.GetSafeNormal2D();
    if (Axis.IsNearlyZero()) Axis=LateralIncoming3431053853;
    if (Axis.IsNearlyZero() || Axis.ContainsNaN())
    {
        DriveUC12PreparationPoint(Player,0.f);
        return;
    }
    // Stop on the approach side while waiting. After the gate opens, creep
    // closer if necessary for a live foot pose. Never drive through the ball.
    const float Reserve=bWaiting?38.f:18.f;
    const float Along=FVector::DotProduct(ToBall,Axis);
    const FVector Point=Ball-Axis*Reserve;
    const FVector Delta=Point-Player;
    const float Gap=Delta.Size2D();
    const bool bCrossed=bReapproach && Along<0.f;
    const bool bHold=bCrossed || Along<=Reserve+8.f;
    const float Cap=bHold?0.f:FMath::Min(bReapproach?180.f:650.f,
        GetUC41PreparationCap(Gap,8.f,0.f,Delta.GetSafeNormal2D()));
    DriveUC12PreparationPoint(bHold?Player:Point,Cap);
    // At low speed orient toward the ball, without overriding a running turn.
    if (bHold && GetVelocity().Size2D()<80.f && Distance>1.f)
    {
        const float Step=FMath::Abs(GetCharacterMovement()->RotationRate.Yaw)*FMath::Clamp(GetWorld()->GetDeltaSeconds(),0.f,.05f);
        SetActorRotation(FRotator(0.f,FMath::FixedTurn(GetActorRotation().Yaw,ToBall.Rotation().Yaw,Step),0.f));
    }
    if (Now>=UC431NextReport)
    {
        UC431NextReport=Now+.12f;
        ReportUC431FirstTouch(bCrossed?TEXT("RETRY_CROSSED_HOLD"):(bWaiting?TEXT("WAIT_COOLDOWN"):
            (bReapproach?TEXT("REAPPROACH"):TEXT("CONTACT_APPROACH"))),Now,Distance,
            FVector::DotProduct(ToBall,LateralIncoming3431053853));
    }
}

bool AThirdPersonCppCharacter::UpdateUC11ReversePreparation()
{
    if (PendingKickMode!=ESoccerPendingKickMode::KickAndFollow || !bUC11LongReverse) return false;
    if (!IsUC11ReverseOrder(PendingKickTarget))
    {
        EndAutoPassRecovery34392(TEXT("UC11_ORDER_CHANGED"),false);
        return true;
    }
    if (bLateralFlight3431053853) return true;
    if (!CanUseHumanStrictTurn343105385() || !GetCharacterMovement() || !GetCharacterMovement()->IsMovingOnGround() ||
        !ControlledBall->IsNearGroundForPrediction() || IsTackleActive() || IsTackleFallReactionActive() || IsAerialActionQueuedOrPlaying())
    {
        EndAutoPassRecovery34392(TEXT("UC11_CONTEXT"),false);
        return true;
    }
    const float Now=GetWorld()->GetTimeSeconds();
    if (Now-UC11OrderStart>=4.f)
    {
        SOCCER_TRACE_EVENT83(this,ChainedAutoPassSequence3439,INDEX_NONE,TEXT("HUMAN_ORDER_UC11_TIMEOUT"),
            FString::Printf(TEXT("used=%d travel=%.3f target=%s"),bLateralUsed3431053853?1:0,UC11MaxPrepTravel,*PendingKickTarget.ToString()));
        UE_LOG(LogTemp,Display,TEXT("[UC11] TIMEOUT collect instead of long kick"));
        if (bUseUC431KeepFirstTouchOrder && !bLateralUsed3431053853)
            ReportUC431FirstTouch(TEXT("TIMEOUT"),Now,FVector::Dist2D(GetActorLocation(),ControlledBall->GetActorLocation()),
                FVector::DotProduct(ControlledBall->GetActorLocation()-GetActorLocation(),LateralIncoming3431053853));
        EndAutoPassRecovery34392(TEXT("UC11_TIMEOUT"),true);
        return true;
    }
    const FVector Ball=ControlledBall->GetActorLocation();
    const FVector Player=GetActorLocation();
    const FVector Aim=(PendingKickTarget-Ball).GetSafeNormal2D();
    const float Distance=FVector::Dist2D(Player,Ball);
    if (bLateralUsed3431053853) UC11MaxPrepTravel=FMath::Max(UC11MaxPrepTravel,FVector::Dist2D(Ball,LateralLaunch3431053853));
    if (Aim.IsNearlyZero() || Aim.ContainsNaN())
    {
        EndAutoPassRecovery34392(TEXT("UC11_TARGET_CLOSE"),true);
        return true;
    }
    // A reserved final montage owns movement, just as for an ordinary prepared turn.
    UC12DriveCap=-1.f;
    UpdateEnergyAdjustedMovementSpeed();
    if (AutoPassPreparation34310532.IsActive() && UpdateTurnPreparation343102()) return true;
    const bool bAligned=IsUC11FinalAligned(PendingKickTarget);
    const bool bCooldown=IsUC41FinalCooldownReady();
    if (bAligned && CheckHumanFootGeometry3433(TEXT("UC12_FINAL_READY"),true))
    {
        if (bCooldown)
        {
            if (bUseUC41AgilePreparation && bLateralUsed3431053853)
                ReportUC41Drive(TEXT("READY"),GetCharacterMovement()->MaxWalkSpeed,Distance,
                    FVector::DotProduct(GetActorForwardVector().GetSafeNormal2D(),Aim),UC11MaxPrepTravel);
            return false;
        }
        if (SoccerControlState!=ESoccerPlayerControlState::ChasingBall)
        {
            if (bUseUC431KeepFirstTouchOrder && !bLateralUsed3431053853)
                ReportUC431FirstTouch(TEXT("CHASE_ENTRY_DIRECT"),Now,Distance,FVector::DotProduct(Ball-Player,LateralIncoming3431053853));
            EnterChasingBall(); ActivateHumanBallClaim();
        }
        if (bUseUC41AgilePreparation && bLateralUsed3431053853) DriveUC12AfterLateral();
        else if (bUseUC431KeepFirstTouchOrder && !bLateralUsed3431053853)
        {
            DriveUC12PreparationPoint(Player,0.f);
            if (Now>=UC431NextReport)
            {
                UC431NextReport=Now+.12f;
                ReportUC431FirstTouch(TEXT("WAIT_DIRECT"),Now,Distance,FVector::DotProduct(Ball-Player,LateralIncoming3431053853));
            }
        }
        else DriveUC12PreparationPoint(Player,120.f);
        return true;
    }
    if (SoccerControlState!=ESoccerPlayerControlState::ChasingBall)
    {
        if (bUseUC431KeepFirstTouchOrder && !bLateralUsed3431053853)
            ReportUC431FirstTouch(TEXT("CHASE_ENTRY"),Now,Distance,FVector::DotProduct(Ball-Player,LateralIncoming3431053853));
        EnterChasingBall();
        ActivateHumanBallClaim();
    }
    if (!bLateralUsed3431053853)
    {
        // Keep moving into the first contact; never run the recovery circle
        // merely because the first available foot pose was not valid.
        if (Distance<=GetHumanFootImpactMaxDistance3432() && TryLateralAutoPass3431053853()) return true;
        if (Distance<=145.f && UC12NearStart<0.f) UC12NearStart=Now;
        const float Along=FVector::DotProduct(Ball-Player,LateralIncoming3431053853);
        const bool bFirstTouchUnavailable=UC12NearStart>=0.f && (Now-UC12NearStart>.85f || Along<-18.f);
        if (bUseUC431KeepFirstTouchOrder && UC12NearStart>=0.f)
        {
            // Once near the ball, retain the original order only while the
            // existing recovery context is valid. Never claim another owner.
            if (!CanCorrectAutoPassDestination34393())
            {
                ReportUC431FirstTouch(TEXT("CONTEXT_LOST"),Now,Distance,Along);
                EndAutoPassRecovery34392(TEXT("UC431_FIRST_CONTEXT"),false);
                return true;
            }
            if (bFirstTouchUnavailable && !bUC431Reapproach)
            {
                // One bounded re-approach from the current side. Do not reset
                // UC11OrderStart or the touch count, target or ball identity.
                bUC431Reapproach=true;
                UC431RecoveryAxis=(Ball-Player).GetSafeNormal2D();
                if (UC431RecoveryAxis.IsNearlyZero()) UC431RecoveryAxis=Along<0.f?-LateralIncoming3431053853:LateralIncoming3431053853;
                ReportUC431FirstTouch(TEXT("KEEP_REAPPROACH"),Now,Distance,Along);
                UC431NextReport=Now;
            }
            DriveUC431FirstTouch(Ball,Player,Now,bUC431Reapproach);
            return true;
        }
        if (bFirstTouchUnavailable)
        {
            SOCCER_TRACE_EVENT83(this,ChainedAutoPassSequence3439,INDEX_NONE,TEXT("HUMAN_ORDER_UC12_ABORT"),
                FString::Printf(TEXT("reason=FIRST_TOUCH_UNAVAILABLE dist=%.2f along=%.2f"),Distance,Along));
            EndAutoPassRecovery34392(TEXT("UC12_NO_FIRST_TOUCH"),true);
            return true;
        }
        const FVector Lead=Ball+ControlledBall->GetBallPhysicsVelocity().GetClampedToMaxSize(500.f)*.08f;
        // Brake before the ball, keeping a moving foot available for the short touch.
        const float Cap=FMath::Sqrt(FMath::Square(340.f)+2.f*FMath::Max(350.f,GetCharacterMovement()->GetMaxAcceleration())*FMath::Max(0.f,Distance-45.f));
        DriveUC12PreparationPoint(Lead,Cap);
        ReportUC41Drive(TEXT("FIRST"),UC12DriveCap,Distance,
            FVector::DotProduct(GetActorForwardVector().GetSafeNormal2D(),Aim),0.f);
    }
    else
    {
        // Only after the ball has shifted and the player has cleared the old
        // contact point may the original geometric turn planner launch a final montage.
        if (TryPlanUC12FinalTurn()) return true;
        DriveUC12AfterLateral();
        if (!bUC11LongReverse || !IsValid(ControlledBall)) return true;
    }
    if (Now>=UC11NextReport)
    {
        UC11NextReport=Now+.25f;
        SOCCER_TRACE_EVENT83(this,ChainedAutoPassSequence3439,INDEX_NONE,TEXT("HUMAN_ORDER_UC12_SETUP"),
            FString::Printf(TEXT("used=%d passed=%d dist=%.2f playerSpeed=%.2f ballSpeed=%.2f cap=%.2f yawDot=%.4f velDot=%.4f cooldown=%d"),
                bLateralUsed3431053853?1:0,bUC12PassedPoint?1:0,Distance,GetVelocity().Size2D(),ControlledBall->GetBallPhysicsVelocity().Size2D(),GetCharacterMovement()->MaxWalkSpeed,
                FVector::DotProduct(GetActorForwardVector().GetSafeNormal2D(),Aim),FVector::DotProduct(GetVelocity().GetSafeNormal2D(),Aim),bCooldown?1:0));
    }
    return true;
}

bool AThirdPersonCppCharacter::CanPlanUC12FinalTurn() const
{
    return PendingKickMode==ESoccerPendingKickMode::KickAndFollow && IsUC11ReverseOrder(PendingKickTarget) &&
        bLateralUsed3431053853 && !bLateralFlight3431053853 && bUC12PassedPoint;
}

bool AThirdPersonCppCharacter::TryPlanUC12FinalTurn()
{
#if WITH_EDITOR && WITH_EDITORONLY_DATA
    if (!CanPlanUC12FinalTurn() || !AutoPassPreparation34310532.CanArm() || !CanPrepareTurn343102()) return false;
    const bool bStrong=IsStrongAutoPassTurnSpeed34310538524(GetVelocity().Size2D());
    if (!bStrong && !IsNormalTurnSpeed343104(GetVelocity().Size2D())) return false;
    if (FVector::Dist2D(GetActorLocation(),ControlledBall->GetActorLocation())>
        GetHumanFootImpactMaxDistance3432()+FMath::Clamp(PreBrakeTurnExtraReach34310,0.f,80.f)) return false;
    const FVector Direction=(PendingKickTarget-ControlledBall->GetActorLocation()).GetSafeNormal2D();
    if (Direction.IsNearlyZero()) return false;
    float Angle=0.f;
    UAnimMontage* Montage=bStrong?SelectStrongRunDribbleTurnMontageForDirection(Direction,Angle):SelectNormalRunDribbleTurnMontageForDirection(Direction,Angle);
    if (!IsValid(Montage)) return false;
    bool bMarker=false;
    float Marker=-1.f;
    const float Hit=ResolveHumanTurnImpactDelay34(Montage,bStrong,bMarker,Marker);
    if (!bMarker) return false;
    return DiagnoseTurnApproach343101(Montage,Marker,Hit,Direction,TEXT("UC12_FINAL"),bStrong);
#else
    return false;
#endif
}

void AThirdPersonCppCharacter::DriveUC12PreparationPoint(const FVector& Point, float MaximumSpeed)
{
    UCharacterMovementComponent* MovementUC12=GetCharacterMovement();
    if (!MovementUC12 || Point.ContainsNaN() || !FMath::IsFinite(MaximumSpeed)) return;
    const FVector Delta=Point-GetActorLocation();
    const float SelectedCap=IsSelectedMovementSpeed(FastRunSpeed)?GetEnergyAdjustedFastRunSpeed():SelectedMovementSpeed;
    UC12DriveCap=FMath::Min(SelectedCap,FMath::Max(0.f,MaximumSpeed));
    MovementUC12->MaxWalkSpeed=UC12DriveCap;
    if (Delta.Size2D()>8.f) AddMovementInput(Delta.GetSafeNormal2D(),1.f);
}

void AThirdPersonCppCharacter::DriveUC12AfterLateral()
{
    if (!IsUC11ReverseOrder(PendingKickTarget) || !GetCharacterMovement()) return;
    const FVector Player=GetActorLocation(), Ball=ControlledBall->GetActorLocation();
    const FVector Aim=(PendingKickTarget-Ball).GetSafeNormal2D();
    if (Aim.IsNearlyZero()) return;
    if (!bUC12PassedPoint)
    {
        const float Passed=FVector::DotProduct(Player-LateralLaunch3431053853,LateralIncoming3431053853);
        if (FVector::Dist2D(Player,UC12PassPoint)<=35.f || Passed>=55.f)
        {
            bUC12PassedPoint=true;
            SOCCER_TRACE_EVENT83(this,ChainedAutoPassSequence3439,INDEX_NONE,TEXT("HUMAN_ORDER_UC12_PASS_REACHED"),
                FString::Printf(TEXT("passed=%.2f age=%.3f"),Passed,GetWorld()->GetTimeSeconds()-LateralStartTime3431053853));
        }
        else
        {
            const float Travel=FVector::DotProduct(Ball-LateralLaunch3431053853,LateralDirection3431053853);
            float Cap=(Travel<35.f && Passed>-60.f)?220.f:850.f;
            if (bUseUC41AgilePreparation)
            {
                const FVector Direction=(UC12PassPoint-Player).GetSafeNormal2D();
                const float Gap=FVector::Dist2D(Player,UC12PassPoint);
                // As the ball clears the old contact corridor, progressively
                // release the 220 cap instead of jumping straight to 850.
                const float Clearance=SoccerTurnPhysics341::PreparationSmooth01((Travel-15.f)/40.f);
                const float Corridor=Passed>-60.f?FMath::Lerp(220.f,850.f,Clearance):850.f;
                Cap=FMath::Min(Corridor,GetUC41PreparationCap(Gap,25.f,300.f,Direction));
            }
            DriveUC12PreparationPoint(UC12PassPoint,Cap);
            ReportUC41Drive(TEXT("PASS"),UC12DriveCap,FVector::Dist2D(Player,UC12PassPoint),
                FVector::DotProduct(GetActorForwardVector().GetSafeNormal2D(),Aim),Travel);
            return;
        }
    }
    // Approach from the outgoing side, not from the old chase axis. The
    // phase is monotonic: passing the waypoint never sends the player back.
    const FVector ToBall=Ball-Player;
    const FVector Right=FVector::CrossProduct(FVector::UpVector,Aim);
    const float Ahead=FVector::DotProduct(ToBall,Aim);
    const float Lateral=FMath::Abs(FVector::DotProduct(ToBall,Right));
    const FVector Setup=Ball+ControlledBall->GetBallPhysicsVelocity().GetClampedToMaxSize(400.f)*.10f-Aim*42.f;
    const float Gap=FVector::Dist2D(Player,Setup);
    if (Ahead>=15.f && Lateral<=25.f && ToBall.Size2D()<=GetHumanFootImpactMaxDistance3432()+15.f)
    {
        const float Facing=FVector::DotProduct(GetActorForwardVector().GetSafeNormal2D(),Aim);
        const FVector Velocity=GetVelocity();
        const bool bVelocityAligned=Velocity.Size2D()<220.f ||
            FVector::DotProduct(Velocity.GetSafeNormal2D(),Aim)>=.70710678f;
        if (bUseUC41AgilePreparation)
        {
            // Close to the outgoing contact, guide the player into the final
            // direction while respecting the remaining space before the ball.
            // If alignment is still poor, brake and turn without orbiting.
            const float Travel=FVector::DotProduct(Ball-LateralLaunch3431053853,LateralDirection3431053853);
            const float AlongBall=FMath::Max(0.f,FVector::DotProduct(ControlledBall->GetBallPhysicsVelocity(),Aim));
            const float Room=FMath::Max(0.f,Ahead-30.f);
            const float FacingFactor=SoccerTurnPhysics341::PreparationSmooth01((Facing-.25f)/.45710678f);
            const float MaxClosing=GetUC41PreparationCap(Room,0.f,0.f,Aim)*FacingFactor;
            const bool bGuide=Facing>=.25f && bVelocityAligned && Room>8.f;
            const float Cap=bGuide?FMath::Min(380.f,MaxClosing+FMath::Min(AlongBall,120.f)):120.f;
            if (bGuide)
                DriveUC12PreparationPoint(Player+Aim*Room,Cap);
            else
            {
                DriveUC12PreparationPoint(Player,Cap);
                const float Step=FMath::Abs(GetCharacterMovement()->RotationRate.Yaw)*FMath::Clamp(GetWorld()->GetDeltaSeconds(),0.f,.05f);
                SetActorRotation(FRotator(0.f,FMath::FixedTurn(GetActorRotation().Yaw,Aim.Rotation().Yaw,Step),0.f));
            }
            ReportUC41Drive(bGuide?TEXT("ALIGN_MOVE"):TEXT("ALIGN_TURN"),UC12DriveCap,Room,Facing,Travel);
            return;
        }
        // UC4: identical velocity gate to IsUC11FinalAligned. Do not force
        // another stop just because a correctly aligned player is moving.
        if (Facing<.70710678f || !bVelocityAligned)
        {
            // Let braking happen without further travel around the ball.
            DriveUC12PreparationPoint(Player,120.f);
            const float Step=FMath::Abs(GetCharacterMovement()->RotationRate.Yaw)*FMath::Clamp(GetWorld()->GetDeltaSeconds(),0.f,.05f);
            SetActorRotation(FRotator(0.f,FMath::FixedTurn(GetActorRotation().Yaw,Aim.Rotation().Yaw,Step),0.f));
            return;
        }
        if (Ahead>25.f) DriveUC12PreparationPoint(Ball,150.f);
        else DriveUC12PreparationPoint(Player,120.f);
        return;
    }
    // If we have overshot the outgoing side, don't begin another orbit.
    if (!bLateralFlight3431053853 && Ahead<-15.f && ToBall.Size2D()<85.f)
    {
        SOCCER_TRACE_EVENT83(this,ChainedAutoPassSequence3439,INDEX_NONE,TEXT("HUMAN_ORDER_UC12_ABORT"),FString(TEXT("reason=FINAL_OVERSHOOT")));
        EndAutoPassRecovery34392(TEXT("UC12_FINAL_OVERSHOOT"),true);
        return;
    }
    float Cap=FMath::Sqrt(FMath::Square(220.f)+2.f*FMath::Max(350.f,GetCharacterMovement()->GetMaxAcceleration())*FMath::Max(0.f,Gap-20.f));
    if (bUseUC41AgilePreparation)
    {
        const float Facing=FVector::DotProduct(GetActorForwardVector().GetSafeNormal2D(),Aim);
        const float Terminal=FMath::Lerp(220.f,340.f,SoccerTurnPhysics341::PreparationSmooth01((Facing+.2f)/.9f));
        Cap=GetUC41PreparationCap(Gap,12.f,Terminal,(Setup-Player).GetSafeNormal2D());
    }
    DriveUC12PreparationPoint(Setup,FMath::Min(850.f,Cap));
    ReportUC41Drive(TEXT("EXIT"),UC12DriveCap,Gap,FVector::DotProduct(GetActorForwardVector().GetSafeNormal2D(),Aim),
        FVector::DotProduct(Ball-LateralLaunch3431053853,LateralDirection3431053853));
}

void AThirdPersonCppCharacter::ResetAutoPassRecovery34392(const TCHAR* Reason)
{
	if (bLogChainedAutoPass3439 && (AutoPassRetryUntil34392 >= 0.f || bAutoPassRetryQueued34392))
		UE_LOG(LogTemp, Display, TEXT("[HumanChain34392] END why=%s n=%d"), Reason, AutoPassRetryCount34392);
	bAutoPassRetryQueued34392 = false;
	AutoPassRetryBall34392.Reset();
	AutoPassMontageBall34392.Reset();
	AutoPassRetryUntil34392 = -1.f;
	AutoPassRetryCount34392 = 0;
	AutoPassGeometryWait34392 = -1.f;
	AutoPassGeometryLast34392 = -1.f;
}

bool AThirdPersonCppCharacter::CanRecoverAutoPass34392()
{
	return bUseAutoPassRecovery34392 && CanCorrectAutoPassDestination34393();
}

bool AThirdPersonCppCharacter::CanCorrectAutoPassDestination34393()
{
	if (!GetWorld() || !IsValid(ControlledBall) ||
		!GetCharacterMovement() || !GetCharacterMovement()->IsMovingOnGround() ||
		IsTackleActive() || IsTackleFallReactionActive() || IsAerialActionQueuedOrPlaying() ||
		bHumanJumpHeaderRequestActive || bIsHumanStealAttemptActive || bIsChargingKickRelease ||
		!IsBallAtPlayablePossessionHeight(ControlledBall) ||
		FVector::Dist2D(GetActorLocation(), ControlledBall->GetActorLocation()) > 350.f ||
		!IsHumanBallActionAllowedNow()) return false;
	if (IsValid(MatchManager) && (MatchManager->GetSoccerBall() != ControlledBall ||
		MatchManager->GetMatchPlayState() != ESoccerMatchPlayState::Playing ||
		!MatchManager->IsMatchPeriodGameplayActive() || MatchManager->IsHalfTimeFieldTransitionActive() ||
		MatchManager->IsOffsideRestartActive() || MatchManager->IsPenaltyKickRestartActive() ||
		MatchManager->IsGoalLineRestartActive() || MatchManager->IsThrowInRestartActive() ||
		MatchManager->CanHumanFootRestartTakerExecuteNow(this) || !MatchManager->CanCharacterTouchBallNow(this) ||
		(IsValid(MatchManager->GetPossessingCharacter()) && MatchManager->GetPossessingCharacter() != this))) return false;
	if (auto* Rondo = ASoccerRondoGameMode::Find(this))
		if (!Rondo->CanHumanClaim(this)) return false;
	return true;
}

bool AThirdPersonCppCharacter::QueueAutoPassRecovery34392(const TCHAR* Reason)
{
	if (!CanRecoverAutoPass34392()) return false;
	// Keep the original order until the montage finish path. UC4.3.2 may
    // shorten the finish after a consumed, rejected contact, never its impact.
	// No extra impact timer, no touch registration, no forced possession.
	bAutoPassRetryQueued34392 = true;
	AutoPassRetryBall34392 = ControlledBall;
    const bool bSelfPathUC433=UseUC433TurnExitPlanning() &&
        FCString::Strcmp(Reason,TEXT("TURN_SELF_PATH"))==0;
    if (UseUC432TurnPlanning() && bHumanTurnFromNotify34 && bHumanTurnNotifyMode34 &&
        IsHumanTurnInstanceLive34() && bActiveHumanTurnShouldKickToTarget343104 &&
        ActiveHumanTurnKickMode343104==ESoccerPendingKickMode::KickAndFollow &&
        (FCString::Strcmp(Reason,TEXT("UC3_FOOT"))==0 || FCString::Strcmp(Reason,TEXT("TURN_FOOT385"))==0 ||
         FCString::Strcmp(Reason,TEXT("TURN_CONTACT"))==0 || bSelfPathUC433) &&
        (bHumanTurnStrong34?bActiveStrongRunDribbleTurnPhysicalContactMissed:bActiveNormalRunDribbleTurnPhysicalContactMissed))
    {
        // Never launch again from this montage. End it early via its existing
        // finish path, on a subsequent timer tick (not inside the Notify).
        FTimerHandle& FinishHandle=bHumanTurnStrong34?StrongRunDribbleTurnFinishTimerHandle:NormalRunDribbleTurnFinishTimerHandle;
        const float Remaining=GetWorldTimerManager().GetTimerRemaining(FinishHandle);
        const float RecoveryDelayUC433=bSelfPathUC433?.06f:.10f;
        if (Remaining>RecoveryDelayUC433)
        {
            UC432EarlyRecoveryTurn=HumanTurnId34;
            if (bHumanTurnStrong34)
                GetWorldTimerManager().SetTimer(FinishHandle,this,&AThirdPersonCppCharacter::FinishStrongRunDribbleTurnAnimation,RecoveryDelayUC433,false);
            else
                GetWorldTimerManager().SetTimer(FinishHandle,this,&AThirdPersonCppCharacter::FinishNormalRunDribbleTurnAnimation,RecoveryDelayUC433,false);
            SOCCER_TRACE_EVENT83(this,HumanTurnId34,HumanTurnInstance34,TEXT("HUMAN_UC432_RECOVERY_ARM"),
                FString::Printf(TEXT("reason=%s remaining=%.3f new=%.3f"),Reason,Remaining,RecoveryDelayUC433));
            if (bSelfPathUC433)
                SOCCER_TRACE_EVENT83(this,HumanTurnId34,HumanTurnInstance34,TEXT("HUMAN_UC433_RECOVERY_ARM"),
                    FString::Printf(TEXT("remaining=%.3f new=%.3f"),Remaining,RecoveryDelayUC433));
        }
    }
	if (bLogChainedAutoPass3439)
		UE_LOG(LogTemp, Display, TEXT("[HumanChain34392] QUEUE why=%s d=%.0f"), Reason,
			FVector::Dist2D(GetActorLocation(), ControlledBall->GetActorLocation()));
	return true;
}

void AThirdPersonCppCharacter::EndAutoPassRecovery34392(const TCHAR* Reason, bool bCollect)
{
	const bool bCanCollect = bCollect && CanRecoverAutoPass34392();
    SOCCER_TRACE_EVENT83(this,ChainedAutoPassSequence3439,INDEX_NONE,TEXT("HUMAN_ORDER_RECOVERY_END"),FString::Printf(TEXT("reason=%s collect=%d"),Reason,bCanCollect?1:0));
	if (bUseAutoPassDestination34393 && bIsAutoPassFollowActive && bLogChainedAutoPass3439 && IsValid(ControlledBall))
		UE_LOG(LogTemp, Display, TEXT("[HumanDest34393] ABORT id=%u why=%s d=%.0f collect=%d"),
			ChainedAutoPassSequence3439, Reason, FVector::Dist2D(ControlledBall->GetActorLocation(), AutoPassTargetLocation), bCanCollect?1:0);
	ResetAutoPassRecovery34392(Reason);
	PendingKickMode = ESoccerPendingKickMode::None;
	PendingKickTarget = FVector::ZeroVector;
	bHasPendingKickHorizontalSpeedOverride = false;
	PendingKickHorizontalSpeedOverride = 0.f;
	HideAutoPassTargetMarker();
	ClearAutoPassFollowState();
	ClearHumanDribbleRepositionState();
	if (bCanCollect)
	{
		// Fall back to the normal first-click physical collection, not a kick.
		EnterChasingBall();
		ActivateHumanBallClaim();
		bInitialClickControlledReceptionPending = true;
		ArmChaseCancelIgnoreForCurrentMovementInput();
		if (bLogChainedAutoPass3439)
			UE_LOG(LogTemp, Display, TEXT("[HumanChain34392] COLLECT why=%s"), Reason);
	}
	else
	{
		if (IsValid(MatchManager) && MatchManager->GetPossessingCharacter() == this)
			MatchManager->ReleaseControlledBallPossession(this);
		EnterManualControl();
	}
}

bool AThirdPersonCppCharacter::BeginAutoPassRecovery34392(const FVector& Target, const TCHAR* Reason)
{
    if (!CanRecoverAutoPass34392() || Target.ContainsNaN()) return false;
    if (IsUC11ReverseOrder(Target))
    {
        EndAutoPassRecovery34392(TEXT("UC12_FINAL_RECOVERY_COLLECT"),true);
        return true;
    }
	const FVector Direction = (Target - ControlledBall->GetActorLocation()).GetSafeNormal2D();
	if (Direction.IsNearlyZero() || FVector::Dist2D(Target, ControlledBall->GetActorLocation()) < 10.f)
	{
		EndAutoPassRecovery34392(TEXT("TARGET_CLOSE"), true);
		return true;
	}
	const float Now = GetWorld()->GetTimeSeconds();
    // Count across successful recovery kicks, not just within a single retry
    // window. NEW_TARGET and actual follow cancellation reset this budget.
    if (bUseLateralAutoPass3431053853 && bIsAutoPassFollowActive && CanUseHumanStrictTurn343105385())
    {
        if (RecoveryOrderBall3431053853.Get()!=ControlledBall ||
            FVector::DistSquared2D(RecoveryOrderTarget3431053853,Target)>1.f)
        {
            RecoveryOrderBall3431053853=ControlledBall;
            RecoveryOrderTarget3431053853=Target;
            RecoveryOrderCount3431053853=0;
        }
        if (RecoveryOrderCount3431053853>=FMath::Clamp(AutoPassRecoveryOrderLimit3431053853,1,5))
        {
            if (bLogLateralAutoPass3431053853)
                UE_LOG(LogTemp,Display,TEXT("[HumanLateral3431053853] LIMIT id=%u n=%d"),ChainedAutoPassSequence3439,RecoveryOrderCount3431053853);
            EndAutoPassRecovery34392(TEXT("ORDER_LIMIT3853"),true);
            return true;
        }
        ++RecoveryOrderCount3431053853;
        if (bLogLateralAutoPass3431053853)
            UE_LOG(LogTemp,Display,TEXT("[HumanLateral3431053853] RECOVERY id=%u n=%d"),ChainedAutoPassSequence3439,RecoveryOrderCount3431053853);
    }
	if (!SoccerAutoPassRecovery34310536::TryBeginRetry(Now,AutoPassRetryUntil34392,AutoPassRetryCount34392))
	{
		EndAutoPassRecovery34392(TEXT("LIMIT"), true);
		return true;
	}
	bAutoPassRetryQueued34392 = false;
	AutoPassRetryBall34392 = ControlledBall;
	AutoPassGeometryWait34392 = AutoPassGeometryLast34392 = -1.f;
	CancelReceptionCarryForAction34392(TEXT("RECOVERY"));
	if (IsValid(MatchManager) && MatchManager->GetPossessingCharacter() == this)
		MatchManager->ReleaseControlledBallPossession(this);
	EnterChasingBall();
	ActivateHumanBallClaim();
	PendingKickTarget = Target;
	PendingKickMode = ESoccerPendingKickMode::KickAndFollow;
	bHasPendingKickHorizontalSpeedOverride = false;
	PendingKickHorizontalSpeedOverride = 0.f;
	bInitialClickControlledReceptionPending = false;
	ResetChainedAutoPass3439();
	ShowAutoPassTargetMarker(Target);
	ArmChaseCancelIgnoreForCurrentMovementInput();
	if (IsBallWithinHumanFootPhysicalContact(ControlledBall))
		StartHumanDribbleReposition(Direction, ControlledBall->GetActorLocation(), TEXT("AutoPassRetry34392"));
	if (bLogChainedAutoPass3439)
		UE_LOG(LogTemp, Display, TEXT("[HumanChain34392] RETRY why=%s n=%d d=%.0f"), Reason,
			AutoPassRetryCount34392, FVector::Dist2D(GetActorLocation(), ControlledBall->GetActorLocation()));
	return true;
}

void AThirdPersonCppCharacter::UpdateAutoPassRecovery34392()
{
	if (!bAutoPassRetryQueued34392 && AutoPassRetryUntil34392 < 0.f) return;
	if (!bUseAutoPassRecovery34392 || !IsValid(ControlledBall) || AutoPassRetryBall34392.Get() != ControlledBall ||
		!CanRecoverAutoPass34392())
	{
		// If a montage owns this frame, let its finish clean up; never rearm it.
		if (SoccerControlState == ESoccerPlayerControlState::DribbleTurning || SoccerControlState == ESoccerPlayerControlState::Kicking)
		{
			if (SoccerControlState == ESoccerPlayerControlState::Kicking && ActiveKickMode == ESoccerPendingKickMode::KickAndFollow &&
				AutoPassRetryUntil34392 >= 0.f && !bActiveKickHasImpactedBall)
			{
				bActiveKickHasImpactedBall = true;
				bActiveKickPhysicalContactMissed = true;
				GetWorldTimerManager().ClearTimer(KickImpactTimerHandle);
			}
			ResetAutoPassRecovery34392(TEXT("INVALID"));
		}
		else EndAutoPassRecovery34392(TEXT("INVALID"), false);
		return;
	}
	if (SoccerControlState == ESoccerPlayerControlState::ChasingBall)
	{
		if (PendingKickMode != ESoccerPendingKickMode::KickAndFollow)
			ResetAutoPassRecovery34392(TEXT("ORDER_CHANGED"));
		else if (AutoPassRetryUntil34392 >= 0.f && GetWorld()->GetTimeSeconds() >= AutoPassRetryUntil34392)
			EndAutoPassRecovery34392(TEXT("TIMEOUT"), true);
	}
}

void AThirdPersonCppCharacter::ClearAutoPassFollowState()
{
    ResetLateralAutoPass3431053853();
	CancelTurnPreparation343102(TEXT("CLEAR"));
	AutoPassPreparation34310532.ResetOrder();
	ResetFirstReverseOrder34310538522();
	if (bIsAutoPassFollowActive && bLogChainedAutoPass3439 && GetWorld())
		UE_LOG(LogTemp, Display, TEXT("[HumanChain3439] CLEAR id=%u t=%.3f"), ChainedAutoPassSequence3439, GetWorld()->GetTimeSeconds());
	if (bUseAutoPassDestination34393 && bIsAutoPassFollowActive && bLogChainedAutoPass3439 && IsValid(ControlledBall))
		UE_LOG(LogTemp, Display, TEXT("[HumanDest34393] CLEAR id=%u d=%.0f n=%d"), ChainedAutoPassSequence3439,
			FVector::Dist2D(ControlledBall->GetActorLocation(), AutoPassTargetLocation), Destination34310535.CorrectionCount);
	ResetAutoPassDestination34393();
	ResetChainedAutoPass3439();
	bIsAutoPassFollowActive = false;
	bAutoPassRedirectFinished = false;
	AutoPassTargetLocation = FVector::ZeroVector;
	LastAutoPassBallLocation = FVector::ZeroVector;
	LastAutoPassRedirectTime = -1000.0f;
	LastAutoPassWaitLog3433 = -1000.f;
}

void AThirdPersonCppCharacter::StartAutoPassFollow(const FVector& TargetLocation)
{
    if (bUseUC41AgilePreparation && IsUC11ReverseOrder(TargetLocation) && bLateralUsed3431053853 && GetWorld())
        SOCCER_TRACE_EVENT83(this,ChainedAutoPassSequence3439,INDEX_NONE,TEXT("HUMAN_ORDER_UC41_FOLLOW_START"),
            FString::Printf(TEXT("sinceKick=%.3f speed=%.2f target=%s"),GetWorld()->GetTimeSeconds()-LastKickTime,GetVelocity().Size2D(),*TargetLocation.ToString()));
    if (bLateralEligible3431053853 && bLateralUsed3431053853 && LateralOrderBall3431053853.Get()==ControlledBall &&
        FVector::DistSquared2D(TargetLocation,LateralOrderTarget3431053853)<=1.f && bLogLateralAutoPass3431053853)
        UE_LOG(LogTemp,Display,TEXT("[HumanLateral3431053853] FINAL id=%u x=%.0f y=%.0f"),ChainedAutoPassSequence3439,TargetLocation.X,TargetLocation.Y);
    bLateralEligible3431053853=false;
    bLateralFlight3431053853=false;
    bUC11LongReverse=false;
    bUC131SelfPathPreparation=false;
    UC131BlockedMontageBall.Reset();
    UC11OrderStart=UC11NextReport=-1.f;
	CancelTurnPreparation343102(TEXT("NEW_FOLLOW"));
	AutoPassPreparation34310532.ResetOrder();
	ResetFirstReverseOrder34310538522();
	const bool bSameRecovery34393 = bUseAutoPassDestination34393 && AutoPassRetryUntil34392 >= 0.f &&
		bIsAutoPassFollowActive && DestinationBall34393.Get() == ControlledBall &&
		FVector::Dist2D(TargetLocation, AutoPassTargetLocation) <= 1.f;
	if (!bSameRecovery34393) ResetAutoPassDestination34393();
	Destination34310535.NextForecast = -1.f;
	Destination34310535.ContactWait = -1.f;
	Destination34310535.bNeedsCorrection = false;
	CancelReceptionCarryForAction34392(TEXT("NEW_FOLLOW"));
	ResetAutoPassRecovery34392(TEXT("KICK_OK"));
	ResetChainedAutoPass3439();
	++ChainedAutoPassSequence3439;
    SOCCER_TRACE_EVENT83(this,ChainedAutoPassSequence3439,INDEX_NONE,TEXT("HUMAN_ORDER_FOLLOW"),FString::Printf(TEXT("target=%s sameRecovery=%d"),*TargetLocation.ToString(),bSameRecovery34393?1:0));
	if (bLogChainedAutoPass3439 && GetWorld())
		UE_LOG(LogTemp, Display, TEXT("[HumanChain3439] START id=%u t=%.3f chained=%d"),
			ChainedAutoPassSequence3439, GetWorld()->GetTimeSeconds(), bIsAutoPassFollowActive?1:0);
	bInitialClickControlledReceptionPending = false;
	bIsAutoPassFollowActive = true;
	bAutoPassRedirectFinished = false;
	// Starting a follow means a kick has just happened (or its animation ended).
	// Reserve a new contact interval even if the previous follow was cleared.
	LastAutoPassRedirectTime = GetWorld() ? GetWorld()->GetTimeSeconds() : -1000.f;
	LastAutoPassWaitLog3433 = -1000.f;
	if (bLogHumanFootGeometry3433)
		UE_LOG(LogTemp, Display, TEXT("[HumanFoot3433] FOLLOW_START t=%.3f cd=%.3f"),
			LastAutoPassRedirectTime, FMath::Max(.05f, AutoPassRedirectCooldown));

	AutoPassTargetLocation = TargetLocation;
	AutoPassTargetLocation.Z = 0.0f;
	if (bUseAutoPassDestination34393 && IsValid(ControlledBall) && GetWorld())
	{
		DestinationBall34393 = ControlledBall;
		const float Remaining34393 = FVector::Dist2D(ControlledBall->GetActorLocation(), AutoPassTargetLocation);
		if (!bSameRecovery34393)
		{
			Destination34310535.BestDistance = Remaining34393;
			Destination34310535.ProgressTime = GetWorld()->GetTimeSeconds();
		}
		if (bLogChainedAutoPass3439)
		{
			UE_LOG(LogTemp, Display, TEXT("[HumanDest34393] START id=%u x=%.0f y=%.0f d=%.0f"),
				ChainedAutoPassSequence3439, AutoPassTargetLocation.X, AutoPassTargetLocation.Y, Remaining34393);
            if (CanUseHumanTwoPhase343105384() && bLogHumanTwoPhasePrediction343105384)
            { UE_LOG(LogTemp,Display,TEXT("[HumanModel343105384] FOLLOW id=%u serial=%u"),ChainedAutoPassSequence3439,ControlledBall->GetTargetKickLaunchSerial()); }
		}
	}

	if (ControlledBall != nullptr)
	{
		LastAutoPassBallLocation = ControlledBall->GetActorLocation();
		LastAutoPassBallLocation.Z = 0.0f;
	}
	else
	{
		LastAutoPassBallLocation = FVector::ZeroVector;
	}

	EnterChasingBall();
}

bool AThirdPersonCppCharacter::HasAutoPassBallReachedTarget(
	const FVector& PreviousBallLocation,
	const FVector& CurrentBallLocation
) const
{
	FVector Previous = PreviousBallLocation;
	Previous.Z = 0.0f;

	FVector Current = CurrentBallLocation;
	Current.Z = 0.0f;

	FVector Target = AutoPassTargetLocation;
	Target.Z = 0.0f;

	const float CurrentDistanceToTarget =
		FVector::Dist2D(Current, Target);

	if (CurrentDistanceToTarget <= AutoPassTargetArrivalRadius)
	{
		return true;
	}

	const FVector Segment = Current - Previous;
	const float SegmentLengthSquared = Segment.SizeSquared2D();

	if (SegmentLengthSquared <= KINDA_SMALL_NUMBER)
	{
		return false;
	}

	const float Alpha = FMath::Clamp(
		FVector::DotProduct(Target - Previous, Segment) / SegmentLengthSquared,
		0.0f,
		1.0f
	);

	const FVector ClosestPoint = Previous + Segment * Alpha;

	const float SegmentDistanceToTarget =
		FVector::Dist2D(ClosestPoint, Target);

	return SegmentDistanceToTarget <= AutoPassTargetArrivalRadius;
}


void AThirdPersonCppCharacter::ResetAutoPassDestination34393()
{
	DestinationBall34393.Reset();
	Destination34310535.Reset();
}

// This experiment is deliberately confined to open-play self-passes. The
// existing standalone, training, Rondo and restart routes remain unchanged.
bool AThirdPersonCppCharacter::CanUseHumanTwoPhase343105384() const
{
    return bUseHumanTwoPhasePrediction343105384 && bUseAutoPassDestination34393 && GetWorld() &&
        IsValid(ControlledBall) && IsValid(MatchManager) &&
        !ASoccerRondoGameMode::Find(this) && !Cast<ASoccerTrainingMovementGameMode6B>(GetWorld()->GetAuthGameMode()) &&
        MatchManager->GetSoccerBall()==ControlledBall &&
        MatchManager->GetMatchPlayState()==ESoccerMatchPlayState::Playing &&
        MatchManager->IsMatchPeriodGameplayActive() && !MatchManager->IsHalfTimeFieldTransitionActive() &&
        !MatchManager->IsOffsideRestartActive() && !MatchManager->IsPenaltyKickRestartActive() &&
        !MatchManager->IsGoalLineRestartActive() && !MatchManager->IsThrowInRestartActive() &&
        !MatchManager->CanHumanFootRestartTakerExecuteNow(this) &&
        MatchManager->CanHumanStartBallActionNow(this) && MatchManager->CanCharacterTouchBallNow(this) &&
        (!IsValid(MatchManager->GetPossessingCharacter()) || MatchManager->GetPossessingCharacter()==this) &&
        IsValid(MatchManager->GetSoccerField());
}

bool AThirdPersonCppCharacter::CanUseHumanStrictTurn343105385() const
{
    return bUseHumanStrictTurn343105385 && CanUseHumanTwoPhase343105384();
}

float AThirdPersonCppCharacter::PlanHumanTurnRolling343105384(const FVector& Target, const FVector& Executed,
    float OriginalInput, float AdjustedInput, bool bStrong)
{
    using namespace SoccerAutoPassLaunch34310538;
    if (!CanUseHumanTwoPhase343105384() || !bActiveHumanTurnShouldKickToTarget343104 ||
        ActiveHumanTurnKickMode343104!=ESoccerPendingKickMode::KickAndFollow ||
        bActiveHumanTurnUsesChargedTrajectory343104) return 0.f;
    const auto Skip=[&](const TCHAR* Why)
    {
        if (bLogHumanTwoPhasePrediction343105384)
        { UE_LOG(LogTemp,Display,TEXT("[HumanModel343105384] FALLBACK turn=%u why=%s"),HumanTurnId34,Why); }
        return 0.f;
    };
    if (!bHumanTurnPhysicsActive341 || !bHumanTurnFromNotify34) return Skip(TEXT("NOT_NATIVE"));
    ASoccerBall* Ball=ControlledBall;
    const ASoccerField* Field=MatchManager->GetSoccerField();
    const auto* Move=GetCharacterMovement();
    const FVector Start=Ball->GetActorLocation(), Player=GetActorLocation();
    const FVector Direction=(Target-Start).GetSafeNormal2D(), ActualDirection=(Executed-Start).GetSafeNormal2D();
    if (!Move || !Move->IsMovingOnGround() || !IsBallWithinHumanFootPhysicalContact(Ball) ||
        !CheckHumanFootGeometry3433(TEXT("TURN_ROLL384"),true)) return Skip(TEXT("FOOT"));
    if (Start.ContainsNaN() || Target.ContainsNaN() || Executed.ContainsNaN() || Player.ContainsNaN() ||
        Direction.IsNearlyZero() || ActualDirection.IsNearlyZero() || !Field->IsWorldLocationInsidePitch(Start) ||
        !Field->IsWorldLocationInsidePitch(Target) || !Field->IsWorldLocationInsidePitch(Executed) ||
        !FMath::IsFinite(OriginalInput) || OriginalInput<=0.f || !FMath::IsFinite(AdjustedInput) || AdjustedInput<=0.f)
        return Skip(TEXT("CONTEXT"));
    float Scale=0.f,Damping=0.f;
    if (!Ball->GetRollingDribbleModel34391(Scale,Damping)) return Skip(TEXT("GROUND"));
    const float Distance=FVector::Dist2D(Start,Target);
    const float Arrival=FMath::Max(10.f,AutoPassTargetArrivalRadius), Stop=FMath::Max(0.f,AutoPassLooseBallCollectSpeed);
    // Human chase speed follows the currently selected locomotion mode after
    // the montage, whereas the ramp is the actual balance-adjusted turn speed.
    const float Cap=IsSelectedMovementSpeed(FastRunSpeed)?GetEnergyAdjustedFastRunSpeed():SelectedMovementSpeed;
    const float Resume=bStrong?ActiveStrongRunDribbleTurnResumeSpeed:ActiveNormalRunDribbleTurnResumeSpeed;
    const float Total=bStrong?ActiveStrongRunDribbleTurnDuration:ActiveNormalRunDribbleTurnDuration;
    const float Ramp=Total-FMath::Max(0.f,GetWorld()->GetTimeSeconds()-HumanTurnStartTime34);
    const bool bStrict385=CanUseHumanStrictTurn343105385();
    if (bStrict385 && bLogHumanStrictTurn343105385)
    {
        UE_LOG(LogTemp,Display,TEXT("[HumanPhysical343105385] RANGE turn=%u d=%.0f arr=%.0f stop=%.0f"),HumanTurnId34,Distance,Arrival,Stop);
        UE_LOG(LogTemp,Display,TEXT("[HumanPhysical343105385] MOVE turn=%u cap=%.0f resume=%.0f ramp=%.0f"),HumanTurnId34,Cap,Resume,Ramp*1000.f);
    }
    // A human may click a much shorter mark than a tactical bot. Keep a
    // minimum separation from the arrival zone, but do not require 80 cm.
    if (!FMath::IsFinite(Distance) || Distance<Arrival+(bStrict385?35.f:80.f) || Distance>1500.f)
        return Skip(bStrict385?TEXT("DISTANCE"):TEXT("RANGE"));
    if (!FMath::IsFinite(Cap) || Cap<=1.f || !FMath::IsFinite(Resume) || Resume<0.f ||
        !FMath::IsFinite(Ramp) || Ramp<=.01f || Ramp>1.f) return Skip(bStrict385?TEXT("RAMP_OR_SPEED"):TEXT("RANGE"));
    const float Ratio=AdjustedInput/OriginalInput;
    const float MaxSpeed=FMath::IsFinite(HumanInitialRollingMaxSpeed343105384)?
        FMath::Clamp(HumanInitialRollingMaxSpeed343105384,100.f,1800.f):1800.f;
    const float Limit=FMath::Min(1.65f*OriginalInput,MaxSpeed/(Scale*FMath::Max(1.f,Ratio)));
    float Seed=0.f;
    if (!FMath::IsFinite(Ratio) || !FMath::IsFinite(Limit) || Limit<=0.f ||
        !Ball->FindTwoPhaseAutoPassInput343105383(Direction,Distance,Limit,true,Seed)) return Skip(TEXT("MODEL_OR_RANGE"));
    if (bStrict385 && bLogHumanStrictTurn343105385)
    {
        UE_LOG(LogTemp,Display,TEXT("[HumanPhysical343105385] LIMIT turn=%u seed=%.0f max=%.0f"),HumanTurnId34,Seed,Limit);
    }
    const float Reach=GetHumanFootImpactMaxDistance3432();
    TArray<FSoccerBallTrajectorySample> Samples;
    const auto Inspect=[&](const FVector& Dir,float Input,FQuality& Q)
    {
        if (!Ball->BuildPredictedTwoPhaseAutoPass343105383(Dir,Input,true,4.f,.06f,Samples) || Samples.Num()<2)
        {
            if (bStrict385 && bLogHumanStrictTurn343105385)
            {
                UE_LOG(LogTemp,Display,TEXT("[HumanPhysical343105385] CAND turn=%u v=%.0f why=NO_PATH"),HumanTurnId34,Input);
            }
            return false;
        }
        for (const auto& Sample:Samples)
        {
            const bool bSafe=!Sample.Location.ContainsNaN() && !Sample.Velocity.ContainsNaN() && Sample.bNearGround &&
                !Sample.bHitObstacle && !Sample.bTrajectoryTerminated && Field->IsWorldLocationInsidePitch(Sample.Location);
            Q.Sample(Sample.TimeFromNow,FVector::Dist2D(Sample.Location,Target),FVector::Dist2D(Sample.Location,Player),
                Sample.Velocity.Size2D(),Reach,Arrival,Stop,Resume,Cap,Ramp,bStrong,bSafe);
            if (!Q.bValid)
            {
                if (bStrict385 && bLogHumanStrictTurn343105385)
                {
                    UE_LOG(LogTemp,Display,TEXT("[HumanPhysical343105385] CAND turn=%u v=%.0f why=UNSAFE_SAMPLE"),HumanTurnId34,Input);
                }
                return false;
            }
            if (Sample.bBallStopped) break;
        }
        return Q.bValid;
    };
    // The human chooses the distance: do not import the bot's tactical
    // pressure floor. Rank the same five relative forces around the solution.
    float BestInput=0.f; FQuality Best, Actual;
    if (!SelectNominal343105384([&](int I) { return TwoPhaseCandidate343105384(Seed,0.f,Limit,I); },
        [&](float Input,FQuality& Q)
        {
            const bool bPath=Inspect(Direction,Input,Q);
            if (bStrict385 && bLogHumanStrictTurn343105385 && bPath)
            {
                UE_LOG(LogTemp,Display,TEXT("[HumanPhysical343105385] CAND turn=%u v=%.0f ok=%d"),HumanTurnId34,Input,Q.Accept(Arrival,Stop)?1:0);
                UE_LOG(LogTemp,Display,TEXT("[HumanPhysical343105385] END turn=%u d=%.0f b=%.0f meet=%d"),HumanTurnId34,Q.End,Q.EndSpeed,Q.bMeet?1:0);
            }
            return bPath;
        },Arrival,Stop,BestInput,Best))
        return Skip(TEXT("NO_SAFE_CANDIDATE"));
    const float Input=BestInput*Ratio;
    // Re-evaluate the actual, already adjusted target and force. Never draw
    // profile randomness twice or replace the clicked mark with its error.
    if (!FMath::IsFinite(Input) || Input<=0.f || !Inspect(ActualDirection,Input,Actual) ||
        Ball->WouldDribbleTouchCrossOwnBody341(this,ActualDirection,Input,0.f)) return Skip(TEXT("ACTUAL_PATH"));
    if (bLogHumanTwoPhasePrediction343105384)
    {
        UE_LOG(LogTemp,Display,TEXT("[HumanModel343105384] PLAN turn=%u strong=%d d=%.0f"),HumanTurnId34,bStrong?1:0,Distance);
        UE_LOG(LogTemp,Display,TEXT("[HumanModel343105384] FORCE turn=%u seed=%.0f input=%.0f"),HumanTurnId34,Seed,Input);
        UE_LOG(LogTemp,Display,TEXT("[HumanModel343105384] PRED turn=%u end=%.0f entry=%.0f"),HumanTurnId34,Actual.End,Actual.EntrySpeed);
        UE_LOG(LogTemp,Display,TEXT("[HumanModel343105384] MEET turn=%u ms=%.0f cap=%.0f"),HumanTurnId34,Best.MeetTime*1000.f,Cap);
    }
    return Input;
}

bool AThirdPersonCppCharacter::UpdateAutoPassDestination34393()
{
	if (!GetWorld() || !IsValid(ControlledBall) || !IsHumanBallActionAllowedNow() ||
		IsTackleActive() || IsTackleFallReactionActive() ||
		(Destination34310535.ProgressTime >= 0.f && DestinationBall34393.Get() != ControlledBall) ||
		(IsValid(MatchManager) && (MatchManager->GetSoccerBall() != ControlledBall ||
		 (IsValid(MatchManager->GetPossessingCharacter()) && MatchManager->GetPossessingCharacter() != this))))
	{
		if (bLogChainedAutoPass3439) UE_LOG(LogTemp, Display, TEXT("[HumanDest34393] ABORT id=%u why=CONTEXT"), ChainedAutoPassSequence3439);
		EnterManualControl();
		return false;
	}
	const float Now = GetWorld()->GetTimeSeconds();
	const UCharacterMovementComponent* Movement = GetCharacterMovement();
	const UCapsuleComponent* Capsule = GetCapsuleComponent();
	SoccerAutoPassDestination34310535::FInput In;
	In.Target = AutoPassTargetLocation;
	In.Player = GetActorLocation();
	In.Cap = Movement ? FMath::Max(1.f, Movement->GetMaxSpeed()) : 1.f;
	In.Reach = GetHumanFootImpactMaxDistance3432();
	In.Arrival = FMath::Max(10.f, AutoPassTargetArrivalRadius);
	In.GroundZ = Capsule ? GetActorLocation().Z - Capsule->GetScaledCapsuleHalfHeight() : GetActorLocation().Z;
	In.MinHeight = HumanFootContactMinimumHeight;
	In.MaxHeight = HumanFootContactMaximumHeight;
	In.StopSpeed = AutoPassLooseBallCollectSpeed;
	In.bCanPredict = Movement && Capsule;
    In.bUseTwoPhase343105383=CanUseHumanTwoPhase343105384();
	if (Destination34310535.ProgressTime < 0.f) DestinationBall34393 = ControlledBall;
	const auto Result = Destination34310535.Update(*ControlledBall, In, Now, bAutoPassRedirectFinished);
	LastAutoPassBallLocation = ControlledBall->GetActorLocation();
    if (In.bUseTwoPhase343105383 && Result.bForecast && bLogHumanTwoPhasePrediction343105384)
    {
        UE_LOG(LogTemp,Display,TEXT("[HumanModel343105384] FORE id=%u two=%d end=%.0f"),ChainedAutoPassSequence3439,
            Result.bUsedTwoPhase343105383?1:0,Result.Preview.End<TNumericLimits<float>::Max()?Result.Preview.End:-1.f);
    }
	if (bLogChainedAutoPass3439)
	{
		if (Result.bEntered)
		{
			UE_LOG(LogTemp, Display, TEXT("[HumanDest34393] ZONE id=%u d=%.0f b=%.0f"), ChainedAutoPassSequence3439, Result.Distance, Result.Speed);
		}
		if (Result.bExited)
		{
			UE_LOG(LogTemp, Display, TEXT("[HumanDest34393] EXIT_ZONE id=%u d=%.0f"), ChainedAutoPassSequence3439, Result.Distance);
		}
		if (Result.bForecast)
		{
			const auto& Preview = Result.Preview;
			UE_LOG(LogTemp, Display, TEXT("[HumanDest34393] FORE id=%u d=%.0f best=%.0f end=%.0f"), ChainedAutoPassSequence3439,
				Result.Distance, Preview.Best < TNumericLimits<float>::Max() ? Preview.Best : -1.f,
				Preview.End < TNumericLimits<float>::Max() ? Preview.End : -1.f);
			UE_LOG(LogTemp, Display, TEXT("[HumanDest34393] DEC id=%u ok=%d need=%d valid=%d stop=%d"), ChainedAutoPassSequence3439,
				Preview.bArrival?1:0, Destination34310535.bNeedsCorrection?1:0, Result.bValid?1:0, Preview.bComplete?1:0);
		}
	}
	if (Result.bStall && !IsAerialActionQueuedOrPlaying())
	{
		EndAutoPassRecovery34392(TEXT("DEST_STALL"), true);
		return false;
	}
	return true;
}

bool AThirdPersonCppCharacter::TryCorrectAutoPassDestination34393(float DistanceToBall)
{
	if (!Destination34310535.bNeedsCorrection || !GetWorld() || !IsValid(ControlledBall) ||
		!IsAutoPassTouchCooldownReady3433() || !CanCorrectAutoPassDestination34393())
	{
		Destination34310535.ContactWait = -1.f;
		return false;
	}
	const float Now = GetWorld()->GetTimeSeconds();
	const float Remaining = FVector::Dist2D(ControlledBall->GetActorLocation(), AutoPassTargetLocation);
	const float Arrival = FMath::Max(10.f, AutoPassTargetArrivalRadius);
	if (Remaining <= Arrival || DistanceToBall > AutoPassRedirectDistance) { Destination34310535.ContactWait = -1.f; return false; }
	const bool bContact = IsBallWithinHumanFootPhysicalContact(ControlledBall) &&
		CheckHumanFootGeometry3433(TEXT("AUTO_REDIRECT"), bRequireAutoPassRedirectGeometry3433);
	if (!bContact)
	{
		if (SoccerAutoPassRecovery34310536::SlowContactWait(Now,GetVelocity().Size2D(),
			ControlledBall->GetBallPhysicsVelocity().Size2D(),Destination34310535.ContactWait))
			BeginAutoPassRecovery34392(AutoPassTargetLocation, TEXT("DEST_GEOM"));
		return false;
	}
	Destination34310535.ContactWait = -1.f;
	if (Now < Destination34310535.NextCorrection) return false;
	Destination34310535.NextCorrection = Now + .18f;
	const FVector BallLocation = ControlledBall->GetActorLocation();
	const FVector Intended = AutoPassTargetLocation;
	const FVector Direction = (Intended - BallLocation).GetSafeNormal2D();
	const UCharacterMovementComponent* Movement = GetCharacterMovement();
	const UCapsuleComponent* Capsule = GetCapsuleComponent();
	if (Direction.IsNearlyZero() || !Movement || !Capsule) return false;
	SoccerAutoPassDestination34310535::FInput In;
	In.Target = Intended;
	In.Player = GetActorLocation();
	In.Cap = FMath::Max(1.f, Movement->GetMaxSpeed());
	In.Reach = GetHumanFootImpactMaxDistance3432();
	In.Arrival = Arrival;
	In.GroundZ = GetActorLocation().Z - Capsule->GetScaledCapsuleHalfHeight();
	In.MinHeight = HumanFootContactMinimumHeight;
	In.MaxHeight = HumanFootContactMaximumHeight;
	In.StopSpeed = AutoPassLooseBallCollectSpeed;
	In.RawTargetInput = FMath::Max(100.f, TargetKickHorizontalSpeed);
	In.MinTravelTime = TargetKickMinTravelTime;
	In.MaxTravelTime = TargetKickMaxTravelTime;
    In.bUseTwoPhase343105383=CanUseHumanTwoPhase343105384();
    In.bPreferSettledRolling343105381=In.bUseTwoPhase343105383;
	const auto Choice = SoccerAutoPassDestination34310535::Choose(*ControlledBall, In);
    const bool bTwoPhaseCorrection384=In.bUseTwoPhase343105383 && Choice.bRolling && Choice.bUsedTwoPhase343105383;
    if (In.bUseTwoPhase343105383 && bLogHumanTwoPhasePrediction343105384)
    {
        UE_LOG(LogTemp,Display,TEXT("[HumanModel343105384] CHOICE id=%u two=%d roll=%d input=%.0f"),
            ChainedAutoPassSequence3439,bTwoPhaseCorrection384?1:0,Choice.bRolling?1:0,Choice.Input);
    }
	const auto& RollingPreview = Choice.RollingPreview;
	const auto& TargetPreview = Choice.TargetPreview;
	const bool bRolling = Choice.bRolling;
	if (bLogChainedAutoPass3439)
		UE_LOG(LogTemp, Display, TEXT("[HumanDest34393] CAND id=%u d=%.0f roll=%.0f kick=%.0f"), ChainedAutoPassSequence3439,
			Remaining, RollingPreview.Best < TNumericLimits<float>::Max() ? RollingPreview.Best : -1.f,
			TargetPreview.Best < TNumericLimits<float>::Max() ? TargetPreview.Best : -1.f);
	if (!Choice.bProgress)
	{
		if (bLogChainedAutoPass3439) UE_LOG(LogTemp, Display, TEXT("[HumanDest34393] WAIT id=%u why=NO_PROGRESS"), ChainedAutoPassSequence3439);
		if (GetVelocity().Size2D() < 220.f && ControlledBall->GetBallPhysicsVelocity().Size2D() < 220.f)
			BeginAutoPassRecovery34392(Intended, TEXT("DEST_NO_PATH"));
		return false;
	}
	// The intention stays fixed. Apply the existing profile error once to the
	// actual kick, and let the next real trajectory determine if it succeeded.
	const FVector Executed = GetProfileAdjustedAutoPassTarget(BallLocation, Intended);
	const float Input = GetProfileAdjustedDribbleTouchSpeed(Choice.Input, true);
	const FVector ActualDirection = (Executed - BallLocation).GetSafeNormal2D();
	const bool bBlocked = Executed.ContainsNaN() || ActualDirection.IsNearlyZero() ||
		FVector::Dist2D(Executed, BallLocation) < 10.f || Input <= 0.f || !FMath::IsFinite(Input) ||
		(bRolling ? ControlledBall->WouldDribbleTouchCrossOwnBody341(this, ActualDirection, Input, 0.f)
			: ControlledBall->WouldTargetKickCrossOwnBody22(this, Executed, Input, TargetKickMinTravelTime, TargetKickMaxTravelTime));
	if (bBlocked)
	{
		if (bLogChainedAutoPass3439) UE_LOG(LogTemp, Display, TEXT("[HumanDest34393] WAIT id=%u why=SELF_PATH"), ChainedAutoPassSequence3439);
        if (CanUseHumanStrictTurn343105385() && bLogHumanStrictTurn343105385)
        {
            const FVector ToBall=BallLocation-GetActorLocation();
            const FVector Right=FVector::CrossProduct(FVector::UpVector,ActualDirection);
            UE_LOG(LogTemp,Display,TEXT("[HumanPhysical343105385] SELF id=%u roll=%d v=%.0f"),ChainedAutoPassSequence3439,bRolling?1:0,Input);
            UE_LOG(LogTemp,Display,TEXT("[HumanPhysical343105385] GEO id=%u f=%.1f l=%.1f d=%.0f"),ChainedAutoPassSequence3439,
                FVector::DotProduct(ToBall,ActualDirection),FVector::DotProduct(ToBall,Right),Remaining);
            UE_LOG(LogTemp,Display,TEXT("[HumanPhysical343105385] VEL id=%u p=%.0f b=%.0f"),ChainedAutoPassSequence3439,GetVelocity().Size2D(),ControlledBall->GetBallPhysicsVelocity().Size2D());
        }
		BeginAutoPassRecovery34392(Intended, TEXT("DEST_SELF_PATH"));
		return false;
	}
    // As with the bots, validate the actual adjusted rolling path before
    // registering the touch. The old route is untouched when disabled.
    ASoccerBall* CorrectionBall384=ControlledBall;
    const uint32 CorrectionOrder384=ChainedAutoPassSequence3439;
    const uint32 CorrectionSerial384=CorrectionBall384->GetTargetKickLaunchSerial();
    const int32 CorrectionRevision384=CorrectionBall384->GetTrajectoryRevision();
    if (bTwoPhaseCorrection384)
    {
        TArray<FSoccerBallTrajectorySample> ActualPath;
        const auto* Field=MatchManager->GetSoccerField();
        bool bSafe=IsValid(Field) && Field->IsWorldLocationInsidePitch(Executed) &&
            CorrectionBall384->BuildPredictedTwoPhaseAutoPass343105383(ActualDirection,Input,false,4.f,.08f,ActualPath);
        if (bSafe) for (const auto& Sample:ActualPath)
            if (!Field->IsWorldLocationInsidePitch(Sample.Location)) { bSafe=false; break; }
        if (!bSafe)
        {
            if (bLogHumanTwoPhasePrediction343105384)
            { UE_LOG(LogTemp,Display,TEXT("[HumanModel343105384] WAIT id=%u why=ACTUAL_PATH"),ChainedAutoPassSequence3439); }
            BeginAutoPassRecovery34392(Intended,TEXT("DEST_ACTUAL_PATH"));
            return false;
        }
    }
	if (!TryRegisterHumanKickTouchForRules())
	{
		EndAutoPassRecovery34392(TEXT("DEST_RULE"), false);
		return false;
	}
    if (bTwoPhaseCorrection384 && (!bIsAutoPassFollowActive || PendingKickMode!=ESoccerPendingKickMode::None ||
        !CanUseHumanTwoPhase343105384() || ControlledBall!=CorrectionBall384 || ChainedAutoPassSequence3439!=CorrectionOrder384 ||
        CorrectionBall384->GetTargetKickLaunchSerial()!=CorrectionSerial384 || CorrectionBall384->GetTrajectoryRevision()!=CorrectionRevision384 ||
        FVector::DistSquared(CorrectionBall384->GetActorLocation(),BallLocation)>1.f ||
        FVector::DistSquared2D(AutoPassTargetLocation,Intended)>1.f || !IsBallWithinHumanFootPhysicalContact(CorrectionBall384) ||
        !CheckHumanFootGeometry3433(TEXT("AUTO_ROLL_COMMIT384"),bRequireAutoPassRedirectGeometry3433)))
    {
        EndAutoPassRecovery34392(TEXT("DEST_TOUCH_CHANGED"),false);
        return false;
    }
	ASoccerRondoGameMode::Report(this, ControlledBall, ERondoContact::Dribble, BallLocation);
	{
		const FSoccerHumanKickScope34222 Scope34393(this, ControlledBall, TEXT("AUTO"), TEXT("AUTO_REDIRECT"),
			GetHumanFootImpactMaxDistance3432(), SelectedMovementSpeed);
		if (bRolling) ControlledBall->DribbleTouch(ActualDirection, Input, 0.f);
		else ControlledBall->KickToTarget(Executed, Input, TargetKickMinTravelTime, TargetKickMaxTravelTime);
	}
    if (bTwoPhaseCorrection384 && CorrectionBall384->GetTrajectoryRevision()==CorrectionRevision384)
    {
        EndAutoPassRecovery34392(TEXT("DEST_NO_LAUNCH"),false);
        return false;
    }
	LastAutoPassRedirectTime = Now;
	LastKickTime = Now;
	Destination34310535.MarkCorrection();
    if (bTwoPhaseCorrection384 && bLogHumanTwoPhasePrediction343105384)
    {
        UE_LOG(LogTemp,Display,TEXT("[HumanModel343105384] CORRECTION id=%u n=%d"),ChainedAutoPassSequence3439,Destination34310535.CorrectionCount);
        CorrectionBall384->BeginRollingCalibration343105381(this,ChainedAutoPassSequence3439,Intended);
    }
	if (bLogHumanFootGeometry3433)
		UE_LOG(LogTemp, Display, TEXT("[HumanFoot3433] REDIRECT t=%.3f d=%.1f"), Now, DistanceToBall);
	if (bLogChainedAutoPass3439)
		UE_LOG(LogTemp, Display, TEXT("[HumanDest34393] KICK id=%u n=%d roll=%d d=%.0f v=%.0f"), ChainedAutoPassSequence3439,
			Destination34310535.CorrectionCount, bRolling?1:0, Remaining, ControlledBall->GetBallPhysicsVelocity().Size2D());
	if (bLogChainedAutoPass3439)
		UE_LOG(LogTemp, Display, TEXT("[HumanDest34393] AIM id=%u err=%.0f input=%.0f"), ChainedAutoPassSequence3439,
			FVector::Dist2D(Executed, Intended), Input);
	return true;
}


void AThirdPersonCppCharacter::UpdateAutoPassFollowTargetState()
{
	if (!bIsAutoPassFollowActive)
	{
		return;
	}

	if (bUseAutoPassDestination34393)
	{
		UpdateAutoPassDestination34393();
		return;
	}

	if (bAutoPassRedirectFinished)
	{
		return;
	}

	if (ControlledBall == nullptr)
	{
		ClearAutoPassFollowState();
		return;
	}

	const FVector CurrentBallLocation = ControlledBall->GetActorLocation();

	const bool bReachedTarget =
		HasAutoPassBallReachedTarget(
			LastAutoPassBallLocation,
			CurrentBallLocation
		);

	const float BallSpeed2D =
		ControlledBall->GetVelocity().Size2D();

	const bool bBallBecameLoose =
		BallSpeed2D <= AutoPassLooseBallCollectSpeed;

	if (bReachedTarget || bBallBecameLoose)
	{
		bAutoPassRedirectFinished = true;

		if (GEngine)
		{
			const FString Message =
				bReachedTarget
				? TEXT("Auto-pase: pelota llego a la zona objetivo")
				: TEXT("Auto-pase: pelota desviada/lenta, redireccion finalizada");

			GEngine->AddOnScreenDebugMessage(
				-1,
				1.0f,
				FColor::Cyan,
				Message
			);
		}
	}

	LastAutoPassBallLocation = CurrentBallLocation;
}

void AThirdPersonCppCharacter::CollectAutoPassBallWithoutCollision()
{
	if (ControlledBall == nullptr)
	{
		EnterManualControl();
		return;
	}

	// A horizontally close ball may still be several metres above the player.
	// Keep following its physical trajectory instead of pulling it to the feet.
	if (!IsBallWithinHumanFootPhysicalContact(ControlledBall) || !IsAutoPassTouchCooldownReady3433())
	{
		return;
	}

	if (bUseAutoPassRecovery34392 && IsValid(MatchManager) &&
		IsValid(MatchManager->GetPossessingCharacter()) && MatchManager->GetPossessingCharacter() != this)
	{
		if (bLogChainedAutoPass3439)
			UE_LOG(LogTemp, Display, TEXT("[HumanChain34392] RELEASE why=COLLECT_OTHER_OWNER"));
		EnterManualControl();
		return;
	}
	// PossessBall clears the follow itself on success. If collection was refused,
	// leave the existing follow intact rather than silently abandoning its context.
	const float CollectedDistance34393 = FVector::Dist2D(ControlledBall->GetActorLocation(), AutoPassTargetLocation);
    const int32 CollectedCorrections384=Destination34310535.CorrectionCount;
	if (!bUseAutoPassRecovery34392 && !bUseAutoPassDestination34393) ClearAutoPassFollowState();
	PossessBall();
	if (!IsPossessingBall())
	{
		if (bUseAutoPassRecovery34392 && bLogChainedAutoPass3439 && GetWorld() &&
			GetWorld()->GetTimeSeconds() - LastAutoPassWaitLog3433 >= .15f)
		{
			LastAutoPassWaitLog3433 = GetWorld()->GetTimeSeconds();
			UE_LOG(LogTemp, Display, TEXT("[HumanChain34392] WAIT_COLLECT id=%u"), ChainedAutoPassSequence3439);
		}
		EnterChasingBall();
		return;
	}

	if (bUseAutoPassDestination34393 && bLogChainedAutoPass3439)
		UE_LOG(LogTemp, Display, TEXT("[HumanDest34393] ARRIVE id=%u d=%.0f n=%d"), ChainedAutoPassSequence3439, CollectedDistance34393, CollectedCorrections384);
    SOCCER_TRACE_EVENT83(this,ChainedAutoPassSequence3439,INDEX_NONE,TEXT("HUMAN_ORDER_COLLECT"),FString::Printf(TEXT("distance=%.6f corrections=%d"),CollectedDistance34393,CollectedCorrections384));
	StartControlledReceptionCarry(
		bUseAutoPassRecovery34392 ? FMath::Min(AutoPassCollectCarryDuration,
			FMath::Clamp(AutoPassQuickCollectDuration34392, .05f, .35f)) : AutoPassCollectCarryDuration,
		AutoPassCollectCarryStartSpeedMultiplier,
		AutoPassCollectCarryMinSpeed,
		AutoPassCollectSoftTouchSpeed,
		TEXT("AutoPassCollectionSoftTouch")
	);
	bAutoPassCarry34392 = bUseAutoPassRecovery34392 && bIsControlledReceptionCarrying;
	if (bAutoPassCarry34392 && bLogChainedAutoPass3439)
		UE_LOG(LogTemp, Display, TEXT("[HumanChain34392] CARRY id=%u ms=%.0f p=%.0f"),
			ChainedAutoPassSequence3439, ControlledReceptionCarryDuration * 1000.f, GetVelocity().Size2D());

	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(
			-1,
			1.2f,
			FColor::Green,
			TEXT("Auto-pase controlado: pelota cerca de los pies")
		);
	}
}

bool AThirdPersonCppCharacter::IsAutoPassTouchCooldownReady3433() const
{
	return GetWorld() && GetWorld()->GetTimeSeconds() - LastAutoPassRedirectTime >=
		FMath::Max(.05f, AutoPassRedirectCooldown);
}

void AThirdPersonCppCharacter::LogAutoPassCooldownWait3433()
{
	if (!bLogHumanFootGeometry3433 || !GetWorld()) return;
	const float Now = GetWorld()->GetTimeSeconds();
	if (Now - LastAutoPassWaitLog3433 < .15f) return;
	LastAutoPassWaitLog3433 = Now;
	UE_LOG(LogTemp, Display, TEXT("[HumanFoot3433] WAIT_COOLDOWN t=%.3f age=%.3f"),
		Now, Now - LastAutoPassRedirectTime);
}

bool AThirdPersonCppCharacter::CheckHumanFootGeometry3433(const TCHAR* Route, bool bEnforce)
{
    if (!bEnforce && !bLogHumanFootGeometry3433) return true;
    const bool bUC3 = FCString::Strcmp(Route,TEXT("UC3_TURN_STRONG"))==0 ||
        FCString::Strcmp(Route,TEXT("UC3_TURN_NORMAL"))==0;
    float L = -1.f, R = -1.f;
	int32 AgeL = -1, AgeR = -1;
	if (IsValid(LocomotionContact34223))
	{
        if (!bUC3) LocomotionContact34223->ReadLiveFootDistances3433(ControlledBall, L, R);
		LocomotionContact34223->ReadWindowEvidence34223(AgeL, AgeR);
	}
    // New turn gate reads the live mesh directly, not a cached window.
    if (bUC3) SoccerContactGeometryUC3::ReadLiveDistances(GetMesh(), ControlledBall, L, R);
    const float Limit = SoccerContactGeometryUC3::ContactLimit(ControlledBall,
        bUC3 ? SoccerContactGeometryUC3::DefaultFootExtra : HumanFootSegmentTolerance3433);
    const bool bNearL = SoccerContactGeometryUC3::IsNear(L, Limit);
    const bool bNearR = SoccerContactGeometryUC3::IsNear(R, Limit);
	const bool bNear = bNearL || bNearR;
	// Correlate the callback with the last completed post-physics pose.
	// Age 1 is explicitly previous-frame evidence, never impact permission.
	const int32 SyncL = IsValid(LocomotionContact34223) ? LocomotionContact34223->ReadSynchronizedPhase3434(0, AgeL) : -1;
	const int32 SyncR = IsValid(LocomotionContact34223) ? LocomotionContact34223->ReadSynchronizedPhase3434(1, AgeR) : -1;
	const bool bPhase = (bNearL && SyncL >= 0) || (bNearR && SyncR >= 0);
	if (bLogHumanFootGeometry3433 && GetWorld())
	{
		const float Now = GetWorld()->GetTimeSeconds();
		const bool bWait = bEnforce && !bNear;
		if (!bWait || Now - LastAutoPassWaitLog3433 >= .15f)
		{
			if (bWait) LastAutoPassWaitLog3433 = Now;
			UE_LOG(LogTemp, Display, TEXT("[HumanFoot3433] %s %s t=%.3f near=%d phase=%d"),
				bWait ? TEXT("WAIT_GEOM") : (bEnforce ? TEXT("READY") : TEXT("SHADOW")),
				Route, Now, bNear ? 1 : 0, bPhase ? 1 : 0);
			UE_LOG(LogTemp, Display, TEXT("[HumanFoot3433] GEO L=%.1f R=%.1f lim=%.1f"), L, R, Limit);
			UE_LOG(LogTemp, Display, TEXT("[HumanFoot3433] PHASE L=%d R=%d p=%.0f"), AgeL, AgeR, GetVelocity().Size2D());
			if (IsValid(LocomotionContact34223) && LocomotionContact34223->bLogFootContact3434)
				UE_LOG(LogTemp, Display, TEXT("[HumanFoot3434] SYNC %s L=%d R=%d near=%d"), Route, SyncL, SyncR, bNear ? 1 : 0);
		}
	}
    if (bEnforce && (FCString::Strcmp(Route,TEXT("TURN_CONTACT385"))==0 || FCString::Strcmp(Route,TEXT("TURN_NORMAL_AUTO"))==0 || FCString::Strcmp(Route,TEXT("TURN_ROLL_COMMIT384"))==0))
        SOCCER_TRACE_EVENT83(this,HumanTurnId34,HumanTurnInstance34,TEXT("HUMAN_FOOT_GATE"),FString::Printf(TEXT("route=%s accepted=%d left=%.6f right=%.6f limit=%.6f phase=%d"),Route,bNear?1:0,L,R,Limit,bPhase?1:0));
#if WITH_EDITOR && WITH_EDITORONLY_DATA
    if (bEnforce && bHumanTurnNotifyMode34 && bHumanTurnFromNotify34 && bLogHumanPositionUC6 &&
        CVarHumanAuditUC61.GetValueOnGameThread()!=0 && SoccerTraceBridge83::Active() &&
        (bUC3 || FCString::Strcmp(Route,TEXT("TURN_CONTACT385"))==0 ||
            FCString::Strcmp(Route,TEXT("TURN_NORMAL_AUTO"))==0 || FCString::Strcmp(Route,TEXT("TURN_ROLL_COMMIT384"))==0))
        SOCCER_TRACE_EVENT83(this,HumanTurnId34,HumanTurnInstance34,TEXT("HUMAN_UC61_GATE"),
            FString::Printf(TEXT("route=%s accepted=%d left=%.6f right=%.6f limit=%.6f nearL=%d nearR=%d ageL=%d ageR=%d syncL=%d syncR=%d phase=%d"),
                Route,bNear?1:0,L,R,Limit,bNearL?1:0,bNearR?1:0,AgeL,AgeR,SyncL,SyncR,bPhase?1:0));
#endif
    if (bUC3)
    {
        SOCCER_TRACE_EVENT83(this,HumanTurnId34,HumanTurnInstance34,TEXT("UC3_FOOT"),FString::Printf(TEXT("route=%s accepted=%d left=%.6f right=%.6f limit=%.6f notify=%d target=%d"),Route,bNear?1:0,L,R,Limit,bHumanTurnFromNotify34?1:0,bActiveHumanTurnShouldKickToTarget343104?1:0));
        UE_LOG(LogTemp,Display,TEXT("[UC3] Human turn=%u ok=%d L=%.1f R=%.1f lim=%.1f"),HumanTurnId34,bNear?1:0,L,R,Limit);
    }
    return !bEnforce || bNear;
}

bool AThirdPersonCppCharacter::BuildChainedAutoPassTouch34391(const FVector& Target, bool bRedirect,
	float LegacyInput, float ProfileFactor, float& OutTouchInput)
{
	OutTouchInput = 0.f;
	if (!bUseChainedAutoPassApproach3439 || !bUseChainedAutoPassFlow34391 || !bIsAutoPassFollowActive ||
		!IsValid(ControlledBall) || !GetWorld() || !GetCharacterMovement() ||
		!GetCharacterMovement()->IsMovingOnGround() || !IsBallAtPlayablePossessionHeight(ControlledBall) ||
		IsAerialActionQueuedOrPlaying() || bIsHumanStealAttemptActive ||
		(IsValid(MatchManager) && MatchManager->CanHumanFootRestartTakerExecuteNow(this))) return false;
	const FVector Delta = Target - ControlledBall->GetActorLocation();
	const FVector Direction = Delta.GetSafeNormal2D();
	const FVector PlayerVelocity = GetVelocity();
	const float Distance = Delta.Size2D(), PlayerSpeed = PlayerVelocity.Size2D();
	const float Arrival = FMath::Max(0.f, AutoPassTargetArrivalRadius);
	const TCHAR* Route34391 = bRedirect ? TEXT("REDIR") : TEXT("DIRECT");
	auto Skip34391 = [&](const TCHAR* Reason)
	{
		if (bLogChainedAutoPass3439)
			UE_LOG(LogTemp, Display, TEXT("[HumanChain34391] SKIP id=%u via=%s why=%s d=%.0f p=%.0f"),
				ChainedAutoPassSequence3439, Route34391, Reason, Distance, PlayerSpeed);
		return false;
	};
	if (Delta.ContainsNaN() || PlayerVelocity.ContainsNaN() || !FMath::IsFinite(LegacyInput) ||
		!FMath::IsFinite(ProfileFactor) || Direction.IsNearlyZero()) return false;
	if (Distance <= FMath::Max(140.f, Arrival) || Distance > FMath::Clamp(ChainedAutoPassMaxTouchDistance34391, 150.f, 1000.f))
		return Skip34391(TEXT("RANGE"));
	if (PlayerSpeed >= 140.f && FVector::DotProduct(PlayerVelocity.GetSafeNormal2D(), Direction) < .50f)
		return Skip34391(TEXT("TURN"));
	float LaunchScale34391 = 0.f, Damping34391 = 0.f;
	if (!ControlledBall->GetRollingDribbleModel34391(LaunchScale34391, Damping34391)) return Skip34391(TEXT("GROUND"));
	const float BaseInput34391 = GetBasePhysicalDribbleTouchSpeed34391(PlayerSpeed) * FMath::Clamp(ProfileFactor, .25f, 2.f);
	const float MaxInput34391 = FMath::Min(DribbleTouchMaxSpeed, AutoPassRedirectMaxSpeed);
	if (!FMath::IsFinite(BaseInput34391) || !FMath::IsFinite(MaxInput34391) || MaxInput34391 <= 0.f) return Skip34391(TEXT("CAP"));
	const float Candidate34391 = ChainedRollingInput34391(BaseInput34391, MaxInput34391, PlayerSpeed,
		LaunchScale34391, Damping34391, Distance, Arrival);
	const float Physical34391 = Candidate34391 * LaunchScale34391;
	float LegacyPhysical34391 = LegacyInput * LaunchScale34391;
	if (!bRedirect)
	{
		float Travel34391 = 0.f;
		if (!ControlledBall->EstimateTargetKickTravelTime(Target, LegacyInput, TargetKickMinTravelTime,
			TargetKickMaxTravelTime, false, Travel34391) || Travel34391 <= KINDA_SMALL_NUMBER)
			return Skip34391(TEXT("PREVIEW"));
		LegacyPhysical34391 = Distance / Travel34391;
	}
	// No change when the old launch is already better, or the mark is too
	// close to provide useful extra forward speed within the rolling envelope.
	if (!FMath::IsFinite(Physical34391) || !FMath::IsFinite(LegacyPhysical34391)) return Skip34391(TEXT("CAP"));
	if (Physical34391 / Damping34391 < FMath::Max(0.f, Distance - Arrival))
		return Skip34391(TEXT("SHORT"));
	if (Physical34391 < PlayerSpeed + 80.f || Physical34391 < LegacyPhysical34391 + 30.f)
	{
		if (bLogChainedAutoPass3439)
			UE_LOG(LogTemp, Display, TEXT("[HumanChain34391] GAIN id=%u old=%.0f new=%.0f p=%.0f"),
				ChainedAutoPassSequence3439, LegacyPhysical34391, Physical34391, PlayerSpeed);
		return Skip34391(TEXT("NO_GAIN"));
	}
	if (ControlledBall->WouldDribbleTouchCrossOwnBody341(this, Direction, Candidate34391, 0.f))
		return Skip34391(TEXT("SELF_PATH"));
	OutTouchInput = Candidate34391;
	if (bLogChainedAutoPass3439)
	{
		UE_LOG(LogTemp, Display, TEXT("[HumanChain34391] TOUCH id=%u via=%s d=%.0f p=%.0f old=%.0f new=%.0f"),
			ChainedAutoPassSequence3439, Route34391, Distance, PlayerSpeed, LegacyPhysical34391, Physical34391);
		UE_LOG(LogTemp, Display, TEXT("[HumanChain34391] LIMIT id=%u input=%.0f scale=%.2f damp=%.2f range=%.0f"),
			ChainedAutoPassSequence3439, Candidate34391, LaunchScale34391, Damping34391, Physical34391 / Damping34391);
	}
	return true;
}

bool AThirdPersonCppCharacter::RedirectAutoPassBallTowardTargetIfNeeded(float DistanceToBall)
{
	if (!IsValid(ControlledBall) || !GetWorld() || !bIsAutoPassFollowActive || bAutoPassRedirectFinished)
		return false;
	if (bUseAutoPassDestination34393) return TryCorrectAutoPassDestination34393(DistanceToBall);
	if (DistanceToBall > AutoPassRedirectDistance || !IsBallWithinHumanFootPhysicalContact(ControlledBall))
		return false;
	if (!IsAutoPassTouchCooldownReady3433())
	{
		LogAutoPassCooldownWait3433();
		return false;
	}
	const float CurrentTime = GetWorld()->GetTimeSeconds();

	FVector DirectionToTarget =
		AutoPassTargetLocation - ControlledBall->GetActorLocation();

	DirectionToTarget.Z = 0.0f;
	DirectionToTarget = DirectionToTarget.GetSafeNormal();

	if (DirectionToTarget.IsNearlyZero()) return false;
	if (!CheckHumanFootGeometry3433(TEXT("AUTO_REDIRECT"), bRequireAutoPassRedirectGeometry3433)) return false;

	const float PlayerSpeed2D = GetVelocity().Size2D();
	const float BallSpeed2D = ControlledBall->GetVelocity().Size2D();

	const float DesiredRedirectSpeed = FMath::Clamp(
		FMath::Max(
			BallSpeed2D,
			PlayerSpeed2D * AutoPassRedirectPlayerSpeedMultiplier
		),
		AutoPassRedirectMinSpeed,
		AutoPassRedirectMaxSpeed
	);

	float RollingInput34391 = 0.f;
	const bool bRolling34391 = bRequireAutoPassRedirectGeometry3433 &&
		BuildChainedAutoPassTouch34391(AutoPassTargetLocation, true, DesiredRedirectSpeed, 1.f, RollingInput34391);
	ASoccerRondoGameMode::Report(this, ControlledBall, ERondoContact::Dribble, ControlledBall->GetActorLocation());
	{
		const FSoccerHumanKickScope34222 HumanKickScope34222(this, ControlledBall,
			TEXT("AUTO"),
			TEXT("AUTO_REDIRECT"), GetHumanFootImpactMaxDistance3432(), SelectedMovementSpeed);
		ControlledBall->DribbleTouch(
			DirectionToTarget,
			bRolling34391 ? RollingInput34391 : DesiredRedirectSpeed,
			0.0f
		);
	}
	if (bRolling34391 && bLogChainedAutoPass3439)
		UE_LOG(LogTemp, Display, TEXT("[HumanChain34391] ACTUAL id=%u via=REDIR b=%.0f z=%.0f"),
			ChainedAutoPassSequence3439, ControlledBall->GetBallPhysicsVelocity().Size2D(), ControlledBall->GetBallPhysicsVelocity().Z);

	LastAutoPassRedirectTime = CurrentTime;
	if (bLogHumanFootGeometry3433)
		UE_LOG(LogTemp, Display, TEXT("[HumanFoot3433] REDIRECT t=%.3f d=%.1f"), CurrentTime, DistanceToBall);

	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(
			-1,
			0.5f,
			FColor::Cyan,
			TEXT("Auto-pase: contacto redirigido hacia la marca")
		);
	}
	return true;
}

void AThirdPersonCppCharacter::StartControlledReceptionCarry(
	float CarryDuration,
	float CarryStartSpeedMultiplier,
	float CarryMinSpeed,
	float SoftTouchSpeed,
	const TCHAR* ReceptionReason
)
{
	ClearControlledReceptionCarryState();

	if (
		GetWorld() == nullptr ||
		ControlledBall == nullptr ||
		!IsPossessingBall()
	)
	{
		return;
	}
	// Even a logical possession is not permission to change a distant ball's velocity.
	if (!IsBallWithinHumanFootPhysicalContact(ControlledBall))
	{
		LogHumanPossessionDebugEvent(TEXT("TOUCH_WAIT"), TEXT("ReceptionOutsideImpactReach3432"));
		return;
	}


    ControlledReceptionCarryDirection=SoccerAutoPassApproach34310537::CarryDirection(GetVelocity(),GetActorForwardVector());

	ControlledReceptionCarryDuration = FMath::Max(0.0f, CarryDuration);

	if (
		!ControlledReceptionCarryDirection.IsNearlyZero() &&
		ControlledReceptionCarryDuration > KINDA_SMALL_NUMBER
	)
	{
		const float CurrentSpeed = GetVelocity().Size2D();

        ControlledReceptionCarryStartSpeed=SoccerAutoPassApproach34310537::CarryStartSpeed(CurrentSpeed,CarryStartSpeedMultiplier,CarryMinSpeed);

		bIsControlledReceptionCarrying = true;
		ControlledReceptionCarryStartTime = GetWorld()->GetTimeSeconds();
		ControlledReceptionCarryEndTime =
			ControlledReceptionCarryStartTime +
			ControlledReceptionCarryDuration;
	}

	FVector Forward = GetActorForwardVector();
	Forward.Z = 0.0f;
	Forward = Forward.GetSafeNormal();

	if (Forward.IsNearlyZero())
	{
		Forward = ControlledReceptionCarryDirection;
	}

	if (Forward.IsNearlyZero())
	{
		Forward = FVector::ForwardVector;
	}

	// Reception always starts from the ball's real rigid-body location. The
	// controlled touch changes only its physical velocity; no location is set.
	CheckHumanFootGeometry3433(TEXT("RECEPTION"), false);
	ASoccerRondoGameMode::Report(this, ControlledBall, ERondoContact::Dribble, ControlledBall->GetActorLocation());
	{
		const FSoccerHumanKickScope34222 HumanKickScope34222(this, ControlledBall,
			TEXT("DRIB"),
			TEXT("RECEPTION"), GetHumanFootImpactMaxDistance3432(), SelectedMovementSpeed);
		ControlledBall->DribbleTouch(
			Forward,
			FMath::Max(0.0f, SoftTouchSpeed),
			0.0f
		);
	}
	LogHumanPossessionDebugEvent(
		TEXT("TOUCH_APPLIED"),
		ReceptionReason,
		Forward
	);

	CurrentDribbleDirection = Forward;
	DesiredDribbleDirection = Forward;
	bHasDesiredDribbleDirection = true;

	LastDribbleTouchBallLocation = ControlledBall->GetActorLocation();
	LastDribbleTouchTime = GetWorld()->GetTimeSeconds();

	// Prevent the normal dribble loop from adding another touch next frame.
	bCanDribbleTouch = false;
}

void AThirdPersonCppCharacter::UpdateControlledReceptionCarry()
{
	if (!bIsControlledReceptionCarrying)
	{
		return;
	}

	if (GetWorld() == nullptr || GetCharacterMovement() == nullptr)
	{
		ClearControlledReceptionCarryState();
		return;
	}

	if (bUseAutoPassRecovery34392 && (PendingKickMode != ESoccerPendingKickMode::None ||
		SoccerControlState == ESoccerPlayerControlState::Kicking || SoccerControlState == ESoccerPlayerControlState::DribbleTurning ||
		(bAutoPassCarry34392 && (!IsPossessingBall() || IsTackleActive() || IsTackleFallReactionActive() ||
			IsAerialActionQueuedOrPlaying()))))
	{
		CancelReceptionCarryForAction34392(TEXT("NEW_ACTION"));
		return;
	}
	const float CurrentTime = GetWorld()->GetTimeSeconds();

	if (
		CurrentTime >= ControlledReceptionCarryEndTime ||
		ControlledReceptionCarryDuration <= KINDA_SMALL_NUMBER
	)
	{
		if (bAutoPassCarry34392 && bLogChainedAutoPass3439)
			UE_LOG(LogTemp, Display, TEXT("[HumanChain34392] CARRY_END why=TIME p=%.0f"), GetVelocity().Size2D());
		ClearControlledReceptionCarryState();
		return;
	}

    const float CurrentCarrySpeed=SoccerAutoPassApproach34310537::CarrySpeed(ControlledReceptionCarryStartSpeed,
        CurrentTime-ControlledReceptionCarryStartTime,ControlledReceptionCarryDuration);

	FVector NewVelocity =
		ControlledReceptionCarryDirection * CurrentCarrySpeed;
	NewVelocity.Z = GetCharacterMovement()->Velocity.Z;

	GetCharacterMovement()->Velocity = NewVelocity;
}

void AThirdPersonCppCharacter::ClearControlledReceptionCarryState()
{
	bIsControlledReceptionCarrying = false;
	bAutoPassCarry34392 = false;
	ControlledReceptionCarryDuration = 0.0f;
	ControlledReceptionCarryStartTime = 0.0f;
	ControlledReceptionCarryEndTime = 0.0f;
	ControlledReceptionCarryStartSpeed = 0.0f;
	ControlledReceptionCarryDirection = FVector::ZeroVector;
}

void AThirdPersonCppCharacter::ClearHumanDribbleRepositionState()
{
	bHumanDribbleRepositioningBehindBall = false;
	HumanDribbleRepositionSideSign = 0.0f;
	HumanDribbleRepositionDirection = FVector::ZeroVector;
	bHumanDribbleRepositionPreparedTouch = false;
	HumanDribbleRepositionPreparedDirection = FVector::ZeroVector;
}

void AThirdPersonCppCharacter::StartHumanDribbleReposition(
	const FVector& IntendedDirection,
	const FVector& BallLocation,
	const TCHAR* Reason
)
{
	FVector SafeDirection = IntendedDirection;
	SafeDirection.Z = 0.0f;
	SafeDirection = SafeDirection.GetSafeNormal();

	if (SafeDirection.IsNearlyZero())
	{
		return;
	}

	bHumanDribbleRepositionPreparedTouch = false;
	HumanDribbleRepositionPreparedDirection = FVector::ZeroVector;
	bHumanDribbleRepositioningBehindBall = true;
	HumanDribbleRepositionDirection = SafeDirection;
	HumanDribbleRepositionSideSign = SoccerAutoPassRecovery34310536::ChooseSide(
		GetActorLocation(), BallLocation, SafeDirection, GetActorRightVector());

	LogHumanPossessionDebugEvent(
		TEXT("REPOSITION_START"),
		Reason,
		SafeDirection
	);
}

bool AThirdPersonCppCharacter::UpdateHumanDribbleRepositionMovement(
	const FVector& BallLocation,
	float MaximumControlDistance
)
{
	if (!bHumanDribbleRepositioningBehindBall)
	{
		return false;
	}

	const auto Setup = SoccerAutoPassRecovery34310536::Plan(GetActorLocation(), BallLocation,
		HumanDribbleRepositionDirection, HumanDribbleRepositionSideSign, MaximumControlDistance,
		HumanDribbleRepositionBehindDistance, HumanDribbleRepositionSideClearance, HumanDribbleRepositionSetupAcceptanceRadius);
	if (!Setup.bValid)
	{
		ClearHumanDribbleRepositionState();
		return false;
	}
	if (Setup.bReady)
	{
		ClearHumanDribbleRepositionState();
		bHumanDribbleRepositionPreparedTouch = true;
		HumanDribbleRepositionPreparedDirection = Setup.Direction;
		LogHumanPossessionDebugEvent(TEXT("REPOSITION_READY"),TEXT("HumanReachedBehindBallSetup"),Setup.Direction);
		return false;
	}
	const FVector& RepositionTarget=Setup.Target;
	const FVector& RepositionMoveDirection=Setup.MoveDirection;
	const float SetupAcceptance=Setup.Acceptance;

	if (!RepositionMoveDirection.IsNearlyZero())
	{
		AddMovementInput(
			RepositionMoveDirection,
			FMath::Clamp(
				HumanDribbleRepositionInputScale,
				0.1f,
				1.0f
			)
		);
	}

	if (ASoccerDebugManager::IsWorldDrawingEnabled(
		this,
		ESoccerDebugCategory::PlayerInput
	))
	{
		DrawDebugSphere(
			GetWorld(),
			RepositionTarget,
			SetupAcceptance,
			12,
			FColor::Cyan,
			false,
			0.0f,
			0,
			1.5f
		);
	}

	// This frame belongs exclusively to the physical setup. No turn montage or
	// kick may start until the live player reaches the live behind-ball target.
	return true;
}

float AThirdPersonCppCharacter::GetBasePhysicalDribbleTouchSpeed34391(float PlayerSpeed) const
{
	return FMath::Clamp(DribbleTouchSpeed + PlayerSpeed * DribbleTouchPlayerSpeedMultiplier,
		DribbleTouchSpeed, DribbleTouchMaxSpeed);
}

FString AThirdPersonCppCharacter::GetPhysicalDribbleDiagnostics6E() const
{
    const float CurrentPlayerSpeed = GetVelocity().Size2D();
    const float BaseRequestedSpeed = GetBasePhysicalDribbleTouchSpeed34391(CurrentPlayerSpeed);
    // Do not call GetProfileAdjustedDribbleTouchSpeed here: that function
    // consumes randomness when a profile is installed and would affect play.
    const float MaximumWalkSpeed = GetCharacterMovement()
        ? GetCharacterMovement()->MaxWalkSpeed : 0.0f;
    const FString LastTouchText = LastPhysicalDribbleCommandedSpeed6E >= 0.0f
        ? FString::Printf(TEXT("%.0f"), LastPhysicalDribbleCommandedSpeed6E)
        : TEXT("sin toque");
    return FString::Printf(
        TEXT("Jugador %.0f / max %.0f cm/s | Toque base %.0f | Ult. toque %s cm/s | Param %.0f + v*%.2f, tope %.0f"),
        CurrentPlayerSpeed, MaximumWalkSpeed, BaseRequestedSpeed,
        *LastTouchText, DribbleTouchSpeed,
        DribbleTouchPlayerSpeedMultiplier, DribbleTouchMaxSpeed);
}

void AThirdPersonCppCharacter::UpdatePhysicalDribbleControl()
{
	if (ControlledBall == nullptr)
	{
		LogHumanPossessionDebugEvent(
			TEXT("RELEASE"),
			TEXT("ControlledBallMissingDuringDribble")
		);
		EnterManualControl();
		return;
	}

	FVector InputDirection = PendingDribbleInputDirection;
	InputDirection.Z = 0.0f;

	const bool bHasInputThisFrame = !InputDirection.IsNearlyZero();

	if (bHasInputThisFrame)
	{
		DesiredDribbleDirection = InputDirection.GetSafeNormal();
		bHasDesiredDribbleDirection = true;
	}

	PendingDribbleInputDirection = FVector::ZeroVector;

	const FVector BallLocation = ControlledBall->GetActorLocation();
	FVector ToBall = BallLocation - GetActorLocation();
	ToBall.Z = 0.0f;

	const float DistanceToBall = ToBall.Size();
	const float PhysicalPossessionDistance = FMath::Min(
		FMath::Max(1.0f, DribbleMaxPossessionDistance),
		FMath::Max(1.0f, HumanPhysicalPossessionMaxDistance)
	);

	// Logical possession never drags the rigid body back. Once the live ball
	// escapes the physical control envelope it becomes genuinely free.
	if (
		DistanceToBall > PhysicalPossessionDistance ||
		!IsBallAtPlayablePossessionHeight(ControlledBall)
	)
	{
		const bool bDistanceExceeded =
			DistanceToBall > PhysicalPossessionDistance;
		const bool bHeightRejected =
			!IsBallAtPlayablePossessionHeight(ControlledBall);
		const TCHAR* ReleaseReason =
			bDistanceExceeded && bHeightRejected
			? TEXT("PhysicalEnvelopeDistanceAndHeight")
			: (bDistanceExceeded
				? TEXT("PhysicalEnvelopeDistanceExceeded")
				: TEXT("PhysicalEnvelopeHeightRejected"));
		ReleaseHumanPhysicalPossession(false, ReleaseReason);

		if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(
				-1,
				1.2f,
				FColor::Red,
				TEXT("Posesion perdida: pelota demasiado lejos")
			);
		}

		return;
	}

	// Sin input: no perseguir y no tocar.
	// Esto evita el bucle: alcanza pelota -> la toca -> la sigue -> la toca...
	if (!bHasInputThisFrame)
	{
		ClearHumanDribbleRepositionState();

		if (bIsControlledReceptionCarrying)
		{
			return;
		}

		if (GetVelocity().Size2D() <= DribbleNoInputStopSpeed)
		{
			GetCharacterMovement()->StopMovementImmediately();
		}

		return;
	}

	if (!bHasDesiredDribbleDirection)
	{
		ClearHumanDribbleRepositionState();
		return;
	}

	FVector IntendedDribbleDirection = DesiredDribbleDirection;
	IntendedDribbleDirection.Z = 0.0f;
	IntendedDribbleDirection = IntendedDribbleDirection.GetSafeNormal();

	if (IntendedDribbleDirection.IsNearlyZero())
	{
		IntendedDribbleDirection = CurrentDribbleDirection;
		IntendedDribbleDirection.Z = 0.0f;
		IntendedDribbleDirection = IntendedDribbleDirection.GetSafeNormal();
	}

	if (IntendedDribbleDirection.IsNearlyZero())
	{
		IntendedDribbleDirection = GetActorForwardVector();
		IntendedDribbleDirection.Z = 0.0f;
		IntendedDribbleDirection = IntendedDribbleDirection.GetSafeNormal();
	}

	if (IntendedDribbleDirection.IsNearlyZero())
	{
		ClearHumanDribbleRepositionState();
		return;
	}

	if (bHumanDribbleRepositionPreparedTouch)
	{
		FVector PreparedDirection = HumanDribbleRepositionPreparedDirection;
		PreparedDirection.Z = 0.0f;
		PreparedDirection = PreparedDirection.GetSafeNormal();

		const float PreparedDirectionDot = FMath::Clamp(
			FVector::DotProduct(
				PreparedDirection,
				IntendedDribbleDirection
			),
			-1.0f,
			1.0f
		);
		const float PreparedDirectionChangeDegrees =
			FMath::RadiansToDegrees(FMath::Acos(PreparedDirectionDot));

		if (
			PreparedDirection.IsNearlyZero() ||
			PreparedDirectionChangeDegrees > FMath::Clamp(
				HumanDribbleRepositionDirectionResetAngleDegrees,
				1.0f,
				180.0f
			)
		)
		{
			bHumanDribbleRepositionPreparedTouch = false;
			HumanDribbleRepositionPreparedDirection = FVector::ZeroVector;
		}
	}

	// This radial direction is used after any required behind-ball setup.
	FVector MoveDirection = ToBall.GetSafeNormal();

	if (MoveDirection.IsNearlyZero())
	{
		MoveDirection = IntendedDribbleDirection;
	}

	const float CurrentTime = GetWorld()->GetTimeSeconds();

	const float TimeSinceLastTouch =
		CurrentTime - LastDribbleTouchTime;

	const float BallTravelSinceLastTouch =
		FVector::Dist2D(
			BallLocation,
			LastDribbleTouchBallLocation
		);

	const float BallSpeed2D =
		ControlledBall->GetVelocity().Size2D();

	// Despuï¿½s de un toque, esperamos a que la pelota se aleje.
	// Pero no bloqueamos para siempre: tambiï¿½n liberamos por tiempo
	// o si la pelota quedï¿½ casi trabada/frenada.
	if (!bCanDribbleTouch)
	{
		const bool bBallMovedEnough =
			BallTravelSinceLastTouch >= DribbleRearmDistance;

		const bool bWaitedTooLong =
			TimeSinceLastTouch >= DribbleMaxTouchWaitTime;

		const bool bBallIsStuck =
			BallSpeed2D <= DribbleStuckBallSpeed;

		if (bBallMovedEnough || bWaitedTooLong || bBallIsStuck)
		{
			bCanDribbleTouch = true;
		}
	}

	const bool bCooldownReady =
		TimeSinceLastTouch >= DribbleTouchCooldown;

	FVector TouchPointDirection = MoveDirection;
	TouchPointDirection.Z = 0.0f;
	TouchPointDirection = TouchPointDirection.GetSafeNormal();

	if (TouchPointDirection.IsNearlyZero())
	{
		TouchPointDirection = IntendedDribbleDirection;
	}

	const FVector DribbleTouchPoint =
		GetActorLocation() + TouchPointDirection * DribbleForwardExtraOffset;

	if (ASoccerDebugManager::IsWorldDrawingEnabled(this, ESoccerDebugCategory::PlayerInput))
	{
		DrawDebugSphere(
			GetWorld(),
			DribbleTouchPoint,
			DribbleTouchDistance,
			12,
			FColor::Green,
			false,
			0.0f,
			0,
			1.5f
		);
	}

	const float DistanceToDribbleTouchPoint =
		FVector::Dist2D(
			DribbleTouchPoint,
			BallLocation
		);
	const bool bTouchTimingReady =
		DistanceToDribbleTouchPoint <= DribbleTouchDistance &&
		bCooldownReady &&
		bCanDribbleTouch &&
		IsBallWithinHumanFootPhysicalContact(ControlledBall);

	// Keep the setup direction stable across frames. A meaningful input turn
	// starts a fresh setup instead of making the chosen side alternate.
	if (bHumanDribbleRepositioningBehindBall)
	{
		FVector StoredDirection = HumanDribbleRepositionDirection;
		StoredDirection.Z = 0.0f;
		StoredDirection = StoredDirection.GetSafeNormal();

		const float DirectionDot = FMath::Clamp(
			FVector::DotProduct(StoredDirection, IntendedDribbleDirection),
			-1.0f,
			1.0f
		);
		const float DirectionChangeDegrees = FMath::RadiansToDegrees(
			FMath::Acos(DirectionDot)
		);

		if (
			StoredDirection.IsNearlyZero() ||
			DirectionChangeDegrees > FMath::Clamp(
				HumanDribbleRepositionDirectionResetAngleDegrees,
				1.0f,
				180.0f
			)
		)
		{
			// A new requested direction retargets the setup instead of cancelling
			// it. Cancelling here used to let the touch-ready branch start a turn
			// montage in the very next frame, before the human had actually reached
			// a safe side of the ball.
			StartHumanDribbleReposition(
				IntendedDribbleDirection,
				BallLocation,
				TEXT("RequestedDirectionChangedDuringReposition")
			);
		}
	}

	const FVector IntendedRight = FVector::CrossProduct(
		FVector::UpVector,
		IntendedDribbleDirection
	).GetSafeNormal();
	const float BallForwardProjection = FVector::DotProduct(
		ToBall,
		IntendedDribbleDirection
	);
	const float BallLateralProjection = FVector::DotProduct(
		ToBall,
		IntendedRight
	);
	const float RepositionActivationDistance = FMath::Min(
		FMath::Max(1.0f, HumanDribbleRepositionActivationDistance),
		PhysicalPossessionDistance
	);

	// If a real touch is already ready it keeps priority. Otherwise, a ball
	// under, behind or too far across the body starts a path around the ball.
	if (
		!bHumanDribbleRepositioningBehindBall &&
		!bTouchTimingReady &&
		DistanceToBall <= RepositionActivationDistance &&
		(
			BallForwardProjection <= FMath::Max(
				0.0f,
				HumanDribbleRepositionEnterForwardDistance
			) ||
			FMath::Abs(BallLateralProjection) >= FMath::Max(
				0.0f,
				HumanDribbleRepositionEnterLateralOffset
			)
		)
	)
	{
		StartHumanDribbleReposition(
			IntendedDribbleDirection,
			BallLocation,
			TEXT("BallNotSafelyAheadOfRequestedDirection")
		);
	}

	if (UpdateHumanDribbleRepositionMovement(
		BallLocation,
		PhysicalPossessionDistance
	))
	{
		return;
	}

	// CharacterMovement turns toward input at RotationRate. Not snapping actor
	// rotation every frame prevents alternating 180-degree turns at the centre.
	AddMovementInput(MoveDirection, 1.0f);

	if (bTouchTimingReady)
	{
		const bool bSkipRedundantTurnMontage =
			bHumanDribbleRepositionPreparedTouch;
		LogHumanPossessionDebugEvent(
			TEXT("TOUCH_READY"),
			bSkipRedundantTurnMontage
				? TEXT("PreparedPhysicalTouch")
				: TEXT("RegularPhysicalTouch"),
			IntendedDribbleDirection
		);
		ClearHumanDribbleRepositionState();
		const FVector TouchDirection = IntendedDribbleDirection;

		if (!bSkipRedundantTurnMontage)
		{
			if (TryStartStrongRunDribbleTurnForDirection(TouchDirection))
			{
				return;
			}

			if (TryStartNormalRunDribbleTurnForDirection(TouchDirection))
			{
				return;
			}
		}


		FVector ExecutedDribbleDirection = GetProfileAdjustedDribbleDirection(
			TouchDirection,
			false
		);

		if (ExecutedDribbleDirection.IsNearlyZero())
		{
			ExecutedDribbleDirection = TouchDirection;
		}

		CurrentDribbleDirection = ExecutedDribbleDirection;

		// Reciï¿½n en el contacto cambia hacia la direcciï¿½n realmente ejecutada.
		if (!CurrentDribbleDirection.IsNearlyZero())
		{
			FRotator NewDirectionRotation = CurrentDribbleDirection.Rotation();
			NewDirectionRotation.Pitch = 0.0f;
			NewDirectionRotation.Roll = 0.0f;

			SetActorRotation(NewDirectionRotation);
		}

		const float PlayerSpeed2D = GetVelocity().Size2D();

		const float BaseTouchSpeed = GetBasePhysicalDribbleTouchSpeed34391(PlayerSpeed2D);

		const float TouchSpeedToUse = GetProfileAdjustedDribbleTouchSpeed(
			BaseTouchSpeed,
			false
		);

		LastPhysicalDribbleCommandedSpeed6E = TouchSpeedToUse;
		CheckHumanFootGeometry3433(bSkipRedundantTurnMontage ? TEXT("DRIB_PREPARED") : TEXT("DRIB_DIRECT"), false);
		ASoccerRondoGameMode::Report(this, ControlledBall, ERondoContact::Dribble, ControlledBall->GetActorLocation());
		{
			const FSoccerHumanKickScope34222 HumanKickScope34222(this, ControlledBall,
				TEXT("DRIB"),
				bSkipRedundantTurnMontage ? TEXT("DRIB_PREPARED") : TEXT("DRIB_DIRECT"), GetHumanFootImpactMaxDistance3432(), SelectedMovementSpeed);
			ControlledBall->DribbleTouch(
				CurrentDribbleDirection,
				TouchSpeedToUse,
				DribbleTouchUpwardSpeed
			);
		}
		LogHumanPossessionDebugEvent(
			TEXT("TOUCH_APPLIED"),
			bSkipRedundantTurnMontage
				? TEXT("PreparedDribbleImpulse")
				: TEXT("DirectDribbleImpulse"),
			CurrentDribbleDirection
		);

		LastDribbleTouchTime = CurrentTime;
		LastDribbleTouchBallLocation = ControlledBall->GetActorLocation();

		bCanDribbleTouch = false;
	}
}

// HumanTurn34.1: search the lowest viable montage rate, instead of assuming
// constant player velocity. The same braking model is used at runtime and in preflight.
float AThirdPersonCppCharacter::ChooseHumanTurnRate341(const ASoccerBall* Ball,
    const FVector& Direction, UAnimMontage* Montage, bool bStrong, float Authored) const
{
    const float MaxRate = FMath::Clamp(HumanTurnMaxPlayRate341, 1.f,
        FMath::Max(1.f, HumanKickMontageMaximumPhysicalPlayRate));
    if (!bUseHumanKickMontagePhysicalTiming) return 1.f;
    for (int32 Step = 0; Step <= 12; ++Step)
    {
        const float Rate = FMath::Min(MaxRate, 1.f + 0.1f * Step);
        if (CanHumanDribbleTurnMaintainContactAtImpact(Ball, Direction, Montage, bStrong, Authored, Rate))
            return Rate;
        if (Rate >= MaxRate) break;
    }
    return MaxRate; // caller's preflight rejects and repositions if still unsafe
}

bool AThirdPersonCppCharacter::IsHumanTurnContactAllowed341(const ASoccerBall* Ball,
    const FVector& Direction) const
{
    const bool bOriginal = IsBallWithinHumanDribbleTurnContact(Ball, Direction);
    if (!bHumanTurnPhysicsActive341) return bOriginal;
    if (!IsBallWithinHumanFootPhysicalContact(Ball))
    {
#if WITH_EDITOR && WITH_EDITORONLY_DATA
        if (bHumanTurnFromNotify34 && bLogHumanPositionUC6 && CVarHumanAuditUC61.GetValueOnGameThread()!=0)
            SOCCER_TRACE_EVENT83(this,HumanTurnId34,HumanTurnInstance34,TEXT("HUMAN_UC61_DIRECTION_GATE"),
                FString::Printf(TEXT("physical=0 directional=%d rescue=0 accepted=0 reach=%.6f"),
                    bOriginal?1:0,IsValid(Ball)?FVector::Dist2D(GetActorLocation(),Ball->GetActorLocation()):-1.f));
#endif
        return false;
    }
    // Preserve the normal radial/height bounds. A close sampled foot can
    // justify a directional exception, but never bypass the own-body preview.
    USkeletalMeshComponent* TurnContactMesh341 = GetMesh();
    const FVector BallLocation = Ball->GetActorLocation();
    float Nearest = -1.f;
    if (TurnContactMesh341)
    {
        const FName Primary[] = { FName(TEXT("LeftFoot")), FName(TEXT("RightFoot")) };
        const FName Alternate[] = { FName(TEXT("foot_l")), FName(TEXT("foot_r")) };
        for (int32 Index = 0; Index < 2; ++Index)
        {
            const FName Bone = TurnContactMesh341->GetBoneIndex(Primary[Index]) != INDEX_NONE ? Primary[Index] : Alternate[Index];
            if (TurnContactMesh341->GetBoneIndex(Bone) == INDEX_NONE) continue;
            const float D = FVector::Dist(TurnContactMesh341->GetBoneLocation(Bone), BallLocation);
            Nearest = Nearest < 0.f ? D : FMath::Min(Nearest, D);
        }
    }
    const bool bFoot = !bOriginal && HumanTurnFootRescueDistance341 > 0.f && Nearest >= 0.f &&
        Nearest <= FMath::Clamp(HumanTurnFootRescueDistance341, 0.f, 40.f);
    if (bLogHumanTurnContactNotify34)
        UE_LOG(LogTemp, Display, TEXT("[HumanTurn341] CONTACT id=%u dir=%d foot=%d near=%.1f"),
            HumanTurnId34, bOriginal ? 1 : 0, bFoot ? 1 : 0, Nearest);
#if WITH_EDITOR && WITH_EDITORONLY_DATA
    if (bHumanTurnFromNotify34 && bLogHumanPositionUC6 && CVarHumanAuditUC61.GetValueOnGameThread()!=0)
        SOCCER_TRACE_EVENT83(this,HumanTurnId34,HumanTurnInstance34,TEXT("HUMAN_UC61_DIRECTION_GATE"),
            FString::Printf(TEXT("physical=1 directional=%d rescue=%d accepted=%d nearestBone=%.6f rescueLimit=%.6f reach=%.6f"),
                bOriginal?1:0,bFoot?1:0,bOriginal || bFoot?1:0,Nearest,
                FMath::Clamp(HumanTurnFootRescueDistance341,0.f,40.f),FVector::Dist2D(GetActorLocation(),BallLocation)));
#endif
    return bOriginal || bFoot;
}

void AThirdPersonCppCharacter::MarkHumanTurnSucceeded341()
{
    if (!bHumanTurnPhysicsActive341) return;
    bHumanTurnContactSucceeded341 = true;
    HumanTurnHitElapsed341 = FMath::Max(0.f, GetWorld()->GetTimeSeconds() - HumanTurnStartTime34);
}

#if WITH_EDITOR && WITH_EDITORONLY_DATA
SoccerTurnFramePredictionUC55::FModel AThirdPersonCppCharacter::MakeHumanFrameModelUC61(float Frame) const
{
    using namespace SoccerTurnFramePredictionUC55;
    FModel Model;
    const UCharacterMovementComponent* MoveUC61=GetCharacterMovement();
    if (!MoveUC61 || !GetWorld() || !MoveUC61->IsMovingOnGround() || !SupportedFrame(Frame))
        return Model;
    const bool bFresh=HumanHistoryFrameUC6==GFrameCounter || HumanHistoryFrameUC6==GFrameCounter-1;
    Model.FutureFrame=bFresh?HumanFrameHistoryUC6.Estimate(Frame):Frame;
    if (bFresh && HumanFrameHistoryUC6.Count>=5)
        Model.FirstFollowFrameUC551=EstimateFirstFollowUC551(Model.FutureFrame);
    Model.Friction=FMath::Max(0.f,MoveUC61->bUseSeparateBrakingFriction?
        MoveUC61->BrakingFriction:MoveUC61->GroundFriction)*FMath::Max(0.f,MoveUC61->BrakingFrictionFactor);
    Model.Deceleration=MoveUC61->GetMaxBrakingDeceleration();
    Model.SubStep=FMath::Clamp(MoveUC61->BrakingSubStepTime,1.f/75.f,1.f/20.f);
    return Model;
}

void AThirdPersonCppCharacter::TraceHumanSearchUC61(const SoccerTurnApproachPlanner343101::FInput& In,
    const TArray<FSoccerBallTrajectorySample>& Samples,const SoccerTurnApproachPlanner343101::FResult& Result,
    uint32 PlanId,const TCHAR* Route,const TCHAR* Stage,float Remaining,
    const SoccerAutoPassPreparation34310532::FStep* Step,double LiveMsUC62)
{
    namespace Prep=SoccerTurnApproachPlanner343101;
    using E=Prep::EReject;
    if (!In.bHumanContactScopeUC61 || !bLogHumanPositionUC6 || !SoccerTraceBridge83::Active() ||
        CVarHumanAuditUC61.GetValueOnGameThread()==0) return;
    const auto& M=In.HumanFrameModelUC61;
    const bool bOtherValid=M.IsValid();
    // Bounded comparison: only immediate candidates for the alternate law.
    // The active search/replan is never repeated or replaced by the result.
    Prep::FResult Other;
    if (bOtherValid)
    {
        Prep::FInput Alternate=In;
        Alternate.bHumanFrameContactUC61=!In.bHumanFrameContactUC61;
        Alternate.bHumanDynamicPoseUC62=false;
        const FVector Incoming=In.Move.Velocity.GetSafeNormal2D();
        Other=Prep::Search(Alternate,Samples,&Incoming,1.f,0.f);
    }
    const auto& Now=Result.Immediate;
    const auto& Future=Result.Executable;
    const auto& Prepared=Result.Prepared;
    const auto Rejects=[](const TCHAR* Prefix,const int32* R)
    {
        const E Indices[]={E::Path,E::Speed,E::Family,E::Start,E::Body,E::Time,E::Height,E::Reach,E::Direction,E::Foot,E::SelfPathUC433,E::PoseUC51};
        const TCHAR* Names[]={TEXT("Path"),TEXT("Speed"),TEXT("Family"),TEXT("Start"),TEXT("Body"),TEXT("Time"),
            TEXT("Height"),TEXT("Reach"),TEXT("Direction"),TEXT("Foot"),TEXT("Exit"),TEXT("Pose")};
        FString Out;
        for (int32 I=0;I<UE_ARRAY_COUNT(Indices);++I)
            Out+=FString::Printf(TEXT("%s%s=%d "),Prefix,Names[I],R[int32(Indices[I])]);
        return Out;
    };
    SOCCER_TRACE_EVENT83(this,PlanId,INDEX_NONE,TEXT("HUMAN_UC61_SEARCH"),
        FString::Printf(TEXT("order=%u stage=%s route=%s active=%d modelValid=%d strong=%d frameS=%.6f futureS=%.6f friction=%.6f decel=%.6f substepS=%.6f history=%d historyFresh=%d speed=%.6f ballSpeed=%.6f startDist=%.6f angle=%.6f right=%d fullWindow=%d minSpeed=%.6f maxExclusive=%.6f maxMovement=%.6f limit=%.6f reach=%.6f startReach=%.6f remainingS=%.6f samples=%d tested=%d near=%d preparedNear=%d bestMiss=%.6f now=%d nowReady=%d nowFoot=%.6f nowReach=%.6f nowRate=%.6f nowSide=%d nowHitS=%.6f nowScore=%.6f prepared=%d preparedFoot=%.6f preparedWaitS=%.6f preparedScore=%.6f executable=%d execFoot=%.6f execReach=%.6f execWaitS=%.6f execOffset=%.6f execFraction=%.6f execRate=%.6f execSide=%d execScore=%.6f otherValid=%d otherModel=%d otherTested=%d otherNow=%d otherReady=%d otherFoot=%.6f otherRate=%.6f otherSide=%d otherScore=%.6f otherMiss=%.6f activePoseUC62=%d"),
            ChainedAutoPassSequence3439,Stage,Route,In.bHumanFrameContactUC61?1:0,M.IsValid()?1:0,In.Turn.bStrong?1:0,
            In.Turn.Frame,M.FutureFrame,M.Friction,M.Deceleration,M.SubStep,HumanFrameHistoryUC6.Count,
            (HumanHistoryFrameUC6==GFrameCounter || HumanHistoryFrameUC6==GFrameCounter-1)?1:0,In.Move.Velocity.Size2D(),
            IsValid(ControlledBall)?ControlledBall->GetBallPhysicsVelocity().Size2D():-1.f,
            IsValid(ControlledBall)?FVector::Dist2D(In.Move.Origin,ControlledBall->GetActorLocation()):-1.f,
            In.ReferenceAngle,In.bReferenceRight?1:0,In.bFullContactWindow343105385?1:0,In.MinSpeed,In.MaxSpeedExclusive343104,
            In.Move.MaxSpeed,In.Turn.ContactDistance,In.Reach,In.StartReach,Remaining,Samples.Num(),Result.Tested,Result.Near,
            Result.PreparedNear,Result.BestMiss,Now.bValid?1:0,SoccerAutoPassPreparation34310532::IsReady(Now,In.Turn.ContactDistance)?1:0,Now.WorstFoot,
            Now.WorstReach,Now.Rate,Now.Side,Now.Hit,Now.Score,Prepared.bValid?1:0,Prepared.WorstFoot,Prepared.Wait,Prepared.Score,
            Future.bValid?1:0,Future.WorstFoot,Future.WorstReach,Future.Wait,Future.Offset,Future.Fraction,Future.Rate,Future.Side,Future.Score,
            bOtherValid?1:0,!In.bHumanFrameContactUC61?1:0,Other.Tested,Other.Immediate.bValid?1:0,
            SoccerAutoPassPreparation34310532::IsReady(Other.Immediate,In.Turn.ContactDistance)?1:0,Other.Immediate.WorstFoot,Other.Immediate.Rate,
            Other.Immediate.Side,Other.Immediate.Score,Other.BestMiss,In.bHumanDynamicPoseUC62?1:0));
    const FVector BallLocation=IsValid(ControlledBall)?ControlledBall->GetActorLocation():FVector::ZeroVector;
    const FVector BallVelocity=IsValid(ControlledBall)?ControlledBall->GetBallPhysicsVelocity():FVector::ZeroVector;
    SOCCER_TRACE_EVENT83(this,PlanId,INDEX_NONE,TEXT("HUMAN_UC61_CONTEXT"),
        FString::Printf(TEXT("order=%u stage=%s actor=%s velocity=%s acceleration=%s yaw=%.6f maxAccel=%.6f groundFriction=%.6f brakeFriction=%.6f brakeDecel=%.6f turnRate=%.6f minAnalog=%.6f capsuleRadius=%.6f capsuleHalfHeight=%.6f ballRadius=%.6f energy=%.6f ball=%s ballVelocity=%s revision=%d target=%s desired=%s authoredHitS=%.6f authoredDurationS=%.6f maxRate=%.6f syncBrake=%d quickS=%.6f quickDegrees=%.6f agility=%.6f"),
            ChainedAutoPassSequence3439,Stage,*In.Move.Origin.ToString(),*In.Move.Velocity.ToString(),*In.Move.Acceleration.ToString(),
            In.Move.Yaw,In.Move.MaxAcceleration,In.Move.Friction,In.Move.BrakeFriction,In.Move.Brake,In.Move.TurnRate,
            In.Move.MinAnalogSpeed3437,In.Move.CapsuleRadius,In.Move.HalfHeight,In.Move.BallRadius,GetPlayerEnergyPercent(),
            *BallLocation.ToString(),*BallVelocity.ToString(),IsValid(ControlledBall)?ControlledBall->GetTrajectoryRevision():-1,
            *In.Target.ToString(),*In.Turn.Direction.ToString(),In.Turn.AuthoredHit,In.Turn.AuthoredDuration,In.Turn.MaxRate,
            In.Turn.bSyncBrakeToContact3431053852?1:0,In.Turn.QuickTime,In.Turn.QuickDegrees,In.Turn.Agility));
    SOCCER_TRACE_EVENT83(this,PlanId,INDEX_NONE,TEXT("HUMAN_UC61_REJECTS"),
        FString::Printf(TEXT("order=%u stage=%s %s%s%s"),
            ChainedAutoPassSequence3439,Stage,*Rejects(TEXT("all"),Result.Rejected),
            *Rejects(TEXT("now"),Result.ImmediateRejected),*Rejects(TEXT("other"),Other.ImmediateRejected)));
    if (CVarHumanAuditUC62.GetValueOnGameThread()!=0 && In.bHumanFrameContactUC61 && In.SampleHumanFeetUC62)
    {
        // Isolate the pose model with identical position, samples and gates.
        // Compare immediate candidates, and at most one fixed future command
        // that the active plan found. Do not repeat the full preparation grid.
        Prep::FInput PoseAlternate=In;
        PoseAlternate.bHumanDynamicPoseUC62=!In.bHumanDynamicPoseUC62;
        const auto& Fixed=Step && Step->Chosen.bValid && Step->Chosen.Wait>KINDA_SMALL_NUMBER?
            Step->Chosen:Result.Executable;
        const bool bFixed=Fixed.bValid && Fixed.Wait>KINDA_SMALL_NUMBER && !Fixed.Command.IsNearlyZero();
        const FVector IncomingUC62=In.Move.Velocity.GetSafeNormal2D();
        const double AlternateStartedUC62=FPlatformTime::Seconds();
        const auto Alt=Prep::Search(PoseAlternate,Samples,bFixed?&Fixed.Command:&IncomingUC62,
            bFixed?Fixed.Fraction:1.f,bFixed?Fixed.Wait:0.f);
        const double AlternateMsUC62=(FPlatformTime::Seconds()-AlternateStartedUC62)*1000.0;
        const auto& OtherNow=Alt.Immediate;
        const auto& OtherPrep=Alt.Prepared;
        SOCCER_TRACE_EVENT83(this,PlanId,INDEX_NONE,TEXT("HUMAN_UC62_SEARCH"),
            FString::Printf(TEXT("order=%u stage=%s route=%s strong=%d activePose=%d altPose=%d liveMs=%.6f altMs=%.6f tested=%d nowValid=%d nowReady=%d nowFoot=%.6f nowRate=%.6f nowSide=%d nowScore=%.6f altTested=%d altValid=%d altReady=%d altFoot=%.6f altRate=%.6f altSide=%d altScore=%.6f bestMiss=%.6f altMiss=%.6f fixed=%d fixedWaitS=%.6f fixedFraction=%.6f fixedFoot=%.6f fixedRate=%.6f fixedSide=%d fixedAltValid=%d fixedAltReady=%d fixedAltFoot=%.6f fixedAltRate=%.6f fixedAltSide=%d fixedCommand=%s %s%s%s"),
                ChainedAutoPassSequence3439,Stage,Route,In.Turn.bStrong?1:0,In.bHumanDynamicPoseUC62?1:0,
                PoseAlternate.bHumanDynamicPoseUC62?1:0,LiveMsUC62,AlternateMsUC62,Result.Tested,Now.bValid?1:0,
                SoccerAutoPassPreparation34310532::IsReady(Now,In.Turn.ContactDistance)?1:0,
                Now.WorstFoot,Now.Rate,Now.Side,Now.Score,Alt.Tested,OtherNow.bValid?1:0,
                SoccerAutoPassPreparation34310532::IsReady(OtherNow,In.Turn.ContactDistance)?1:0,
                OtherNow.WorstFoot,OtherNow.Rate,OtherNow.Side,OtherNow.Score,Result.BestMiss,Alt.BestMiss,
                bFixed?1:0,bFixed?Fixed.Wait:0.f,bFixed?Fixed.Fraction:0.f,bFixed?Fixed.WorstFoot:-1.f,
                bFixed?Fixed.Rate:-1.f,bFixed?Fixed.Side:INDEX_NONE,bFixed && OtherPrep.bValid?1:0,
                bFixed && OtherPrep.bValid && OtherPrep.WorstFoot<=FMath::Max(0.f,In.Turn.ContactDistance-2.f)?1:0,
                OtherPrep.WorstFoot,OtherPrep.Rate,OtherPrep.Side,*Fixed.Command.ToString(),
                *Rejects(TEXT("liveNow"),Result.ImmediateRejected),*Rejects(TEXT("altNow"),Alt.ImmediateRejected),
                *Rejects(TEXT("altAll"),Alt.Rejected)));
    }
    if (Step)
    {
        const auto& Chosen=Step->Chosen;
        SOCCER_TRACE_EVENT83(this,PlanId,INDEX_NONE,TEXT("HUMAN_UC61_REPLAN"),
            FString::Printf(TEXT("order=%u decision=%d reason=%s remainingS=%.6f changes=%d oldFoot=%.6f currentValid=%d searchedAlternative=%d switched=%d altCommands=%d altViable=%d altTested=%d altFoot=%.6f chosenValid=%d chosenFoot=%.6f chosenReach=%.6f chosenWaitS=%.6f chosenRate=%.6f chosenFraction=%.6f chosenOffset=%.6f chosenCommand=%s %s"),
                ChainedAutoPassSequence3439,static_cast<int32>(Step->Decision),Step->Reason,Remaining,
                AutoPassPreparation34310532.GetChanges(),Step->OldFoot,Step->bCurrentValid?1:0,Step->bSearchedAlternative?1:0,
                Step->bSwitched?1:0,Step->Alternative.Commands,Step->Alternative.Viable,Step->Alternative.Tested,
                Step->Alternative.Best.WorstFoot,Chosen.bValid?1:0,Chosen.WorstFoot,Chosen.WorstReach,Chosen.Wait,Chosen.Rate,
                Chosen.Fraction,Chosen.Offset,*Chosen.Command.ToString(),*Rejects(TEXT("alt"),Step->Alternative.Rejected)));
    }
}

void AThirdPersonCppCharacter::TraceHumanCommitUC61(const SoccerTurnApproachPlanner343101::FInput& In,
    const TArray<FSoccerBallTrajectorySample>& Samples,const SoccerTurnApproachPlanner343101::FCandidate& Candidate,
    UAnimMontage* Montage,float Marker,uint32 PlanId,bool bPrepared)
{
    namespace Prep=SoccerTurnApproachPlanner343101;
    namespace Turn=SoccerTurnPlanner3422;
    using namespace SoccerTurnFramePredictionUC55;
    HumanCommitUC61=FHumanCommitUC61();
    if (!In.bHumanContactScopeUC61 || !bLogHumanPositionUC6 || !SoccerTraceBridge83::Active() ||
        CVarHumanAuditUC61.GetValueOnGameThread()==0 || !GetWorld() || !IsValid(ControlledBall) || !IsValid(Montage) ||
        !Candidate.bValid || Candidate.Wait>KINDA_SMALL_NUMBER || Candidate.Side<0 || Candidate.Side>1) return;
    FVector AtStart;
    if (!Prep::SampleGround(Samples,0.f,AtStart)) return;
    auto& H=HumanCommitUC61;
    H.bValid=true; H.bActiveModel=In.bHumanFrameContactUC61; H.bFullWindow=In.bFullContactWindow343105385;
    H.bPrepared=bPrepared; H.Turn=HumanTurnId34+1; H.PlanId=PlanId; H.Order=ChainedAutoPassSequence3439;
    H.Frame=GFrameCounter; H.Time=GetWorld()->GetTimeSeconds(); H.Revision=ControlledBall->GetTrajectoryRevision();
    H.Ball=ControlledBall; H.Montage=Montage; H.Marker=Marker; H.Side=Candidate.Side;
    H.Limit=In.Turn.ContactDistance; H.WorstFoot=Candidate.WorstFoot; H.WorstReach=Candidate.WorstReach;
    H.Target=In.Target; H.BallStart=AtStart; H.BallVelocity=ControlledBall->GetBallPhysicsVelocity();
    H.Reach=In.Reach; H.MinHeight=In.MinHeight; H.MaxHeight=In.MaxHeight; H.Rear=In.RearTolerance; H.Lateral=In.Lateral;
    H.Input=In.Turn; H.Input.Actor=FTransform(FRotator(0.f,In.Move.Yaw,0.f),In.Move.Origin,In.Turn.Actor.GetScale3D());
    H.Input.Velocity=In.Move.Velocity; H.Input.Direction=(In.Target-AtStart).GetSafeNormal2D();
    H.TurnCandidate.Rate=Candidate.Rate; H.TurnCandidate.Hit=H.Input.AuthoredHit/Candidate.Rate;
    H.TurnCandidate.BrakeTime=SoccerTurnPhysics341::BrakeDuration(H.Input.Brake,H.TurnCandidate.Hit,H.Input.bSyncBrakeToContact3431053852);
    H.TurnCandidate.BrakeReference3431053852=H.Input.bSyncBrakeToContact3431053852?
        SoccerTurnPhysics341::BrakeDuration(H.Input.Brake,H.TurnCandidate.Hit):0.f;
    H.Model=In.HumanFrameModelUC61; H.Samples=Samples;
    const auto& T=H.Input; const auto& C=H.TurnCandidate;
    const float MarkerFrame=HumanMarkerFrameUC6(C.Hit,H.Model,false);
    H.bActivePoseUC62=In.bHumanDynamicPoseUC62;
    H.bPoseAuditUC62=CVarHumanAuditUC62.GetValueOnGameThread()!=0 && In.bHumanFrameContactUC61 && In.SampleHumanFeetUC62;
    H.AssetRateUC62=Montage->RateScale;
    double ExtendedMsUC62=-1.0;
    if (H.bPoseAuditUC62)
    {
        // Extra 40 ms for the diagnostic capture only. Do NOT replace the
        // selected trajectory or extrapolate past a bounce/obstacle/end.
        H.HorizonUC62=C.Hit+FMath::Max(T.Frame,H.Model.FutureFrame)+.04f;
        const double ExtendedStartedUC62=FPlatformTime::Seconds();
        H.bExtendedUC62=SoccerTurnApproachCapture343105::CaptureTrajectory(ControlledBall,H.HorizonUC62,H.ExtendedSamplesUC62) &&
            ControlledBall->GetTrajectoryRevision()==H.Revision;
        ExtendedMsUC62=(FPlatformTime::Seconds()-ExtendedStartedUC62)*1000.0;
    }
    SOCCER_TRACE_EVENT83(this,H.Turn,INDEX_NONE,TEXT("HUMAN_UC61_COMMIT"),
        FString::Printf(TEXT("planId=%u order=%u active=%d prepared=%d montage=%s strong=%d side=%d foot=%.6f reachObserved=%.6f limit=%.6f maxReach=%.6f minH=%.6f maxH=%.6f rear=%.6f lateral=%.6f speed=%.6f angle=%.6f startDist=%.6f rate=%.6f assetRate=%.6f hitS=%.6f authoredMarkerS=%.6f markerFrameS=%.6f windowFrameS=%.6f futureS=%.6f brakeS=%.6f refS=%.6f fullWindow=%d revision=%d origin=%s incoming=%s desired=%s ball=%s ballVelocity=%s target=%s activePoseUC62=%d"),
            PlanId,H.Order,H.bActiveModel?1:0,bPrepared?1:0,*GetNameSafe(Montage),T.bStrong?1:0,H.Side,H.WorstFoot,H.WorstReach,
            H.Limit,H.Reach,H.MinHeight,H.MaxHeight,H.Rear,H.Lateral,Candidate.Speed,Candidate.Angle,Candidate.StartDistance,
            C.Rate,Montage->RateScale,C.Hit,Marker,MarkerFrame,T.Frame,H.Model.FutureFrame,C.BrakeTime,C.BrakeReference3431053852,
            H.bFullWindow?1:0,H.Revision,*T.Actor.GetLocation().ToString(),*T.Velocity.ToString(),*T.Direction.ToString(),
            *AtStart.ToString(),*H.BallVelocity.ToString(),*H.Target.ToString(),H.bActivePoseUC62?1:0));
    // Five observational times, plus the independently forecast marker tick.
    // The early two are NOT active gates unless the existing caller used the full window.
    float WorstStaticUC62[2]={0.f,0.f}, WorstDynamicUC62[2]={0.f,0.f};
    int32 ActiveSamplesUC62=0, StaticSamplesUC62=0, DynamicSamplesUC62=0;
    for (int32 K=-2; K<=3; ++K)
    {
        if (K==3 && MarkerFrame<=0.f) continue;
        const float E=K==3?MarkerFrame:FMath::Max(0.f,C.Hit+T.Frame*.5f*K);
        FVector PredBall=FVector::ZeroVector;
        const bool bBall=Prep::SampleGround(H.Samples,E,PredBall);
        const FVector Continuous=Turn::PredictPlayer(T,C,E);
        const FVector PredPlayer=H.Model.IsValid()?T.Actor.GetLocation()+T.Velocity.GetSafeNormal2D()*
            HumanDistanceUC6(T.Velocity.Size2D(),E,C.BrakeTime,T.bStrong,C.BrakeReference3431053852,H.Model,false):Continuous;
        const float Yaw=Turn::PredictYaw(T,C,E);
        const FTransform NewPose(FRotator(0.f,Yaw,0.f),PredPlayer,T.Actor.GetScale3D());
        const FTransform OldPose(FRotator(0.f,Yaw,0.f),Continuous,T.Actor.GetScale3D());
        float NewFeet[2]={-1.f,-1.f}, OldFeet[2]={-1.f,-1.f};
        if (bBall) for (int32 S=0;S<2;++S)
        {
            NewFeet[S]=Turn::SegmentDistance(PredBall,NewPose.TransformPosition(T.Feet[2*S]),NewPose.TransformPosition(T.Feet[2*S+1]));
            OldFeet[S]=Turn::SegmentDistance(PredBall,OldPose.TransformPosition(T.Feet[2*S]),OldPose.TransformPosition(T.Feet[2*S+1]));
        }
        const FVector Rel=bBall?PredBall-PredPlayer:FVector::ZeroVector;
        SOCCER_TRACE_EVENT83(this,H.Turn,INDEX_NONE,TEXT("HUMAN_UC61_WINDOW"),
            FString::Printf(TEXT("planId=%u sample=%d tested=%d elapsedS=%.6f ballValid=%d uniformValid=%d left=%.6f right=%.6f oldLeft=%.6f oldRight=%.6f reach=%.6f forward=%.6f lateral=%.6f yaw=%.6f playerDelta=%.6f player=%s oldPlayer=%s ball=%s"),
                PlanId,K,K!=3 && (H.bFullWindow || K>=0)?1:0,E,bBall?1:0,H.Model.IsValid()?1:0,
                NewFeet[0],NewFeet[1],OldFeet[0],OldFeet[1],bBall?Rel.Size2D():-1.f,
                bBall?FVector::DotProduct(Rel,T.Direction):0.f,bBall?FVector::DotProduct(Rel,FVector::CrossProduct(FVector::UpVector,T.Direction)):0.f,
                Yaw,FVector::Dist2D(PredPlayer,Continuous),*PredPlayer.ToString(),*Continuous.ToString(),*PredBall.ToString()));
        if (H.bPoseAuditUC62)
        {
            const bool bTested=K!=3 && (H.bFullWindow || K>=0);
            const float PoseOffset=(E-C.Hit)*C.Rate;
            const float PoseTime=H.Marker+PoseOffset*H.AssetRateUC62;
            Prep::FContactPoseUC51 DynamicFeet;
            bool bPoseValid=true;
            if (FMath::Abs(PoseOffset)<=1.e-5f)
            {
                for (int32 I=0;I<4;++I) DynamicFeet.Feet[I]=T.Feet[I];
            }
            else bPoseValid=In.SampleHumanFeetUC62(PoseOffset,DynamicFeet);
            FVector ExtendedBall=FVector::ZeroVector;
            const bool bExtendedBall=H.bExtendedUC62 && Prep::SampleGround(H.ExtendedSamplesUC62,E,ExtendedBall);
            const bool bDiagnosticBall=bBall || bExtendedBall;
            const FVector& DiagnosticBall=bBall?PredBall:ExtendedBall;
            float Dyn[2]={-1.f,-1.f}, Static[2]={-1.f,-1.f};
            for (int32 S=0;S<2;++S)
            {
                if (bDiagnosticBall) Static[S]=Turn::SegmentDistance(DiagnosticBall,
                    NewPose.TransformPosition(T.Feet[2*S]),NewPose.TransformPosition(T.Feet[2*S+1]));
                if (bDiagnosticBall && bPoseValid) Dyn[S]=Turn::SegmentDistance(DiagnosticBall,
                    NewPose.TransformPosition(DynamicFeet.Feet[2*S]),NewPose.TransformPosition(DynamicFeet.Feet[2*S+1]));
                if (bTested && bBall)
                {
                    WorstStaticUC62[S]=FMath::Max(WorstStaticUC62[S],Static[S]);
                    if (bPoseValid) WorstDynamicUC62[S]=FMath::Max(WorstDynamicUC62[S],Dyn[S]);
                }
            }
            // Only the original trajectory contributes to window maxima.
            if (bTested)
            {
                ++ActiveSamplesUC62;
                if (bBall) ++StaticSamplesUC62;
                if (bBall && bPoseValid) ++DynamicSamplesUC62;
            }
            if (K==3)
            {
                H.ForecastTimeUC62=E; H.ForecastPoseUC62=PoseTime;
                H.ForecastStaticUC62=Static[H.Side]; H.ForecastDynamicUC62=Dyn[H.Side];
            }
            SOCCER_TRACE_EVENT83(this,H.Turn,INDEX_NONE,TEXT("HUMAN_UC62_WINDOW"),
                FString::Printf(TEXT("planId=%u order=%u sample=%d tested=%d activePose=%d side=%d elapsedS=%.6f poseS=%.6f poseOffsetS=%.6f poseValid=%d ballValid=%d extendedBallValid=%d staticL=%.6f staticR=%.6f dynamicL=%.6f dynamicR=%.6f ballDelta=%.6f diagnosticBall=%s"),
                    H.PlanId,H.Order,K,bTested?1:0,H.bActivePoseUC62?1:0,H.Side,E,PoseTime,PoseOffset,
                    bPoseValid?1:0,bBall?1:0,bExtendedBall?1:0,Static[0],Static[1],Dyn[0],Dyn[1],
                    bBall && bExtendedBall?FVector::Dist(PredBall,ExtendedBall):-1.f,*DiagnosticBall.ToString()));
        }
    }
    if (H.bPoseAuditUC62)
        SOCCER_TRACE_EVENT83(this,H.Turn,INDEX_NONE,TEXT("HUMAN_UC62_COMMIT"),
            FString::Printf(TEXT("planId=%u order=%u strong=%d activePose=%d prepared=%d side=%d rate=%.6f assetRate=%.6f planFoot=%.6f limit=%.6f activeSamples=%d staticSamples=%d dynamicSamples=%d worstStaticL=%.6f worstStaticR=%.6f worstDynamicL=%.6f worstDynamicR=%.6f forecastTimeS=%.6f forecastPoseS=%.6f forecastStatic=%.6f forecastDynamic=%.6f samples=%d horizonEndS=%.6f extendedValid=%d extendedRequestedS=%.6f extendedSamples=%d extendedEndS=%.6f extendedMs=%.6f"),
                H.PlanId,H.Order,T.bStrong?1:0,H.bActivePoseUC62?1:0,bPrepared?1:0,H.Side,C.Rate,H.AssetRateUC62,
                H.WorstFoot,H.Limit,ActiveSamplesUC62,StaticSamplesUC62,DynamicSamplesUC62,
                StaticSamplesUC62==ActiveSamplesUC62?WorstStaticUC62[0]:-1.f,StaticSamplesUC62==ActiveSamplesUC62?WorstStaticUC62[1]:-1.f,
                DynamicSamplesUC62==ActiveSamplesUC62?WorstDynamicUC62[0]:-1.f,DynamicSamplesUC62==ActiveSamplesUC62?WorstDynamicUC62[1]:-1.f,
                H.ForecastTimeUC62,H.ForecastPoseUC62,H.ForecastStaticUC62,H.ForecastDynamicUC62,
                H.Samples.Num(),H.Samples.Num()>0?H.Samples.Last().TimeFromNow:-1.f,H.bExtendedUC62?1:0,
                H.HorizonUC62,H.ExtendedSamplesUC62.Num(),H.ExtendedSamplesUC62.Num()>0?H.ExtendedSamplesUC62.Last().TimeFromNow:-1.f,ExtendedMsUC62));
}

void AThirdPersonCppCharacter::TraceHumanCommitCancelUC61(const TCHAR* Reason)
{
    auto& H=HumanCommitUC61;
    if (!H.bValid || H.Turn!=HumanTurnId34) return;
    H.bValid=false;
    if (!bLogHumanPositionUC6 || CVarHumanAuditUC61.GetValueOnGameThread()==0) return;
    SOCCER_TRACE_EVENT83(this,H.Turn,HumanTurnInstance34,TEXT("HUMAN_UC61_END"),
        FString::Printf(TEXT("planId=%u order=%u reason=%s"),H.PlanId,H.Order,Reason));
}

void AThirdPersonCppCharacter::TraceHumanContactUC61()
{
    namespace Prep=SoccerTurnApproachPlanner343101;
    namespace Turn=SoccerTurnPlanner3422;
    using namespace SoccerTurnFramePredictionUC55;
    auto& H=HumanCommitUC61;
    if (!H.bValid || H.Turn!=HumanTurnId34) return;
    H.bValid=false;
    if (!bLogHumanPositionUC6 || !SoccerTraceBridge83::Active() || CVarHumanAuditUC61.GetValueOnGameThread()==0 ||
        !GetWorld() || !H.Ball.IsValid() || H.Ball.Get()!=ControlledBall ||
        H.Montage.Get()!=HumanTurnMontage34.Get()) return;
    // Do not attach a plan to a later launch after an unobserved failed start.
    if (FMath::Abs(H.Time-HumanTurnStartTime34)>.002f)
    {
        SOCCER_TRACE_EVENT83(this,H.Turn,HumanTurnInstance34,TEXT("HUMAN_UC61_END"),
            FString::Printf(TEXT("planId=%u order=%u reason=STALE_COMMIT"),H.PlanId,H.Order));
        return;
    }
    const float E=FMath::Max(0.f,GetWorld()->GetTimeSeconds()-HumanTurnStartTime34);
    const auto& T=H.Input; const auto& C=H.TurnCandidate;
    const bool bUniform=H.Model.IsValid();
    const FVector Actual=GetActorLocation(), BallNow=ControlledBall->GetActorLocation();
    const FVector Continuous=Turn::PredictPlayer(T,C,E);
    const FVector Uniform=bUniform?T.Actor.GetLocation()+T.Velocity.GetSafeNormal2D()*
        HumanDistanceUC6(T.Velocity.Size2D(),E,C.BrakeTime,T.bStrong,C.BrakeReference3431053852,H.Model,false):Continuous;
    const FVector Selected=H.bActiveModel && bUniform?Uniform:Continuous;
    FVector PredBall=FVector::ZeroVector;
    const bool bPredBall=Prep::SampleGround(H.Samples,E,PredBall);
    const float MarkerFrame=HumanMarkerFrameUC6(C.Hit,H.Model,false);
    const FVector Nominal=bUniform?T.Actor.GetLocation()+T.Velocity.GetSafeNormal2D()*
        HumanDistanceUC6(T.Velocity.Size2D(),MarkerFrame,C.BrakeTime,T.bStrong,C.BrakeReference3431053852,H.Model,false):Continuous;
    const float Yaw=Turn::PredictYaw(T,C,E);
    UAnimInstance* AnimUC61=HumanTurnAnim34.Get();
    UAnimMontage* MontageUC61=HumanTurnMontage34.Get();
    const float PoseS=AnimUC61 && MontageUC61?AnimUC61->Montage_GetPosition(MontageUC61):-1.f;
    const FAnimMontageInstance* InstanceUC61=AnimUC61 && MontageUC61?AnimUC61->GetActiveInstanceForMontage(MontageUC61):nullptr;
    const UCharacterMovementComponent* MoveUC61=GetCharacterMovement();
    const FVector Rel=BallNow-Actual;
    const FVector Incoming=T.Velocity.GetSafeNormal2D();
    SOCCER_TRACE_EVENT83(this,H.Turn,HumanTurnInstance34,TEXT("HUMAN_UC61_CONTACT"),
        FString::Printf(TEXT("planId=%u order=%u active=%d uniformValid=%d prepared=%d side=%d chosenFoot=%.6f elapsedS=%.6f lateS=%.6f poseS=%.6f posePastMarkerS=%.6f weight=%.6f hitForecastS=%.6f timingErrorS=%.6f continuousError=%.6f uniformError=%.6f selectedError=%.6f markerFrameError=%.6f ballPredValid=%d ballError=%.6f yawError=%.6f yawActual=%.6f yawPred=%.6f alongError=%.6f lateralError=%.6f reachActual=%.6f forwardActual=%.6f lateralActual=%.6f ballHeight=%.6f revStart=%d revNow=%d player=%s predictedPlayer=%s ball=%s predictedBall=%s ballVelocity=%s playerVelocity=%s accel=%s"),
            H.PlanId,H.Order,H.bActiveModel?1:0,bUniform?1:0,H.bPrepared?1:0,H.Side,H.WorstFoot,E,E-C.Hit,PoseS,
            PoseS>=0.f?PoseS-H.Marker:-1.f,InstanceUC61?InstanceUC61->GetWeight():-1.f,MarkerFrame,
            bUniform?E-MarkerFrame:0.f,FVector::Dist2D(Actual,Continuous),bUniform?FVector::Dist2D(Actual,Uniform):-1.f,
            FVector::Dist2D(Actual,Selected),bUniform?FVector::Dist2D(Actual,Nominal):-1.f,bPredBall?1:0,
            bPredBall?FVector::Dist(PredBall,BallNow):-1.f,FMath::Abs(FMath::FindDeltaAngleDegrees(Yaw,GetActorRotation().Yaw)),
            GetActorRotation().Yaw,Yaw,FVector::DotProduct(Actual-Selected,Incoming),
            FVector::DotProduct(Actual-Selected,FVector::CrossProduct(FVector::UpVector,Incoming)),Rel.Size2D(),
            FVector::DotProduct(Rel,T.Direction),FVector::DotProduct(Rel,FVector::CrossProduct(FVector::UpVector,T.Direction)),
            Rel.Z+(GetCapsuleComponent()?GetCapsuleComponent()->GetScaledCapsuleHalfHeight():0.f),H.Revision,ControlledBall->GetTrajectoryRevision(),
            *Actual.ToString(),*Selected.ToString(),*BallNow.ToString(),*PredBall.ToString(),*ControlledBall->GetBallPhysicsVelocity().ToString(),
            *GetVelocity().ToString(),*(MoveUC61?MoveUC61->GetCurrentAcceleration():FVector::ZeroVector).ToString()));
    // Independent substitution audit: expected marker at forecast transform/ball,
    // marker at actual transform/ball, authored late pose at actual transform/ball,
    // and cached live foot segments used by UC3. No pose evaluation is forced.
    const FTransform ActualPose=GetActorTransform();
    const FTransform ExpectedPose(FRotator(0.f,Yaw,0.f),Selected,T.Actor.GetScale3D());
    float PredMarker[2]={-1.f,-1.f}, RealMarker[2]={-1.f,-1.f}, AuthoredLate[2]={-1.f,-1.f};
    FVector LateFeet[4];
    const bool bLate=PoseS>=0.f && SoccerTurnGeometry3421::SampleContactLocal(this,GetMesh(),MontageUC61,PoseS,LateFeet);
    for (int32 S=0;S<2;++S)
    {
        if (bPredBall) PredMarker[S]=Turn::SegmentDistance(PredBall,ExpectedPose.TransformPosition(T.Feet[2*S]),ExpectedPose.TransformPosition(T.Feet[2*S+1]));
        RealMarker[S]=Turn::SegmentDistance(BallNow,ActualPose.TransformPosition(T.Feet[2*S]),ActualPose.TransformPosition(T.Feet[2*S+1]));
        if (bLate) AuthoredLate[S]=Turn::SegmentDistance(BallNow,ActualPose.TransformPosition(LateFeet[2*S]),ActualPose.TransformPosition(LateFeet[2*S+1]));
    }
    float LiveL=-1.f, LiveR=-1.f, GateL=-1.f, GateR=-1.f;
    SoccerContactGeometryUC3::ReadLiveDistances(GetMesh(),ControlledBall,LiveL,LiveR);
    if (IsValid(LocomotionContact34223))
        LocomotionContact34223->ReadLiveFootDistances3433(ControlledBall,GateL,GateR);
    SOCCER_TRACE_EVENT83(this,H.Turn,HumanTurnInstance34,TEXT("HUMAN_UC61_FEET"),
        FString::Printf(TEXT("planId=%u order=%u side=%d predMarkerL=%.6f predMarkerR=%.6f actualMarkerL=%.6f actualMarkerR=%.6f lateValid=%d authoredLateL=%.6f authoredLateR=%.6f liveL=%.6f liveR=%.6f gateL=%.6f gateR=%.6f planLimit=%.6f gateLimit=%.6f uc3Limit=%.6f"),
            H.PlanId,H.Order,H.Side,PredMarker[0],PredMarker[1],RealMarker[0],RealMarker[1],bLate?1:0,AuthoredLate[0],AuthoredLate[1],
            LiveL,LiveR,GateL,GateR,H.Limit,SoccerContactGeometryUC3::ContactLimit(ControlledBall,HumanFootSegmentTolerance3433),
            SoccerContactGeometryUC3::ContactLimit(ControlledBall,SoccerContactGeometryUC3::DefaultFootExtra)));
    if (H.bPoseAuditUC62 && CVarHumanAuditUC62.GetValueOnGameThread()!=0)
    {
        // Retrospective evaluation at observed elapsed time, not a forecast
        // of that time. The causal marker-frame forecast was stored at commit.
        FVector ExtendedBall=FVector::ZeroVector;
        const bool bExtendedBall=H.bExtendedUC62 && Prep::SampleGround(H.ExtendedSamplesUC62,E,ExtendedBall);
        const bool bDiagnosticBall=bPredBall || bExtendedBall;
        const FVector& DiagnosticBall=bPredBall?PredBall:ExtendedBall;
        const float ModelPose=H.Marker+(E-C.Hit)*C.Rate*H.AssetRateUC62;
        FVector ModelFeet[4];
        const bool bModelPose=SoccerTurnGeometry3421::SampleContactLocal(this,GetMesh(),MontageUC61,ModelPose,ModelFeet);
        float StaticAtElapsed[2]={-1.f,-1.f}, DynamicAtElapsed[2]={-1.f,-1.f}, DynamicAtActual[2]={-1.f,-1.f};
        for (int32 S=0;S<2;++S)
        {
            if (bDiagnosticBall)
                StaticAtElapsed[S]=Turn::SegmentDistance(DiagnosticBall,ExpectedPose.TransformPosition(T.Feet[2*S]),
                    ExpectedPose.TransformPosition(T.Feet[2*S+1]));
            if (bModelPose)
            {
                if (bDiagnosticBall)
                    DynamicAtElapsed[S]=Turn::SegmentDistance(DiagnosticBall,ExpectedPose.TransformPosition(ModelFeet[2*S]),
                        ExpectedPose.TransformPosition(ModelFeet[2*S+1]));
                DynamicAtActual[S]=Turn::SegmentDistance(BallNow,ActualPose.TransformPosition(ModelFeet[2*S]),
                    ActualPose.TransformPosition(ModelFeet[2*S+1]));
            }
        }
        const float LiveFoot=H.Side==0?LiveL:LiveR;
        SOCCER_TRACE_EVENT83(this,H.Turn,HumanTurnInstance34,TEXT("HUMAN_UC62_CONTACT"),
            FString::Printf(TEXT("planId=%u order=%u strong=%d activePose=%d prepared=%d side=%d elapsedS=%.6f windowEndS=%.6f beyondWindowS=%.6f poseActualS=%.6f poseModelS=%.6f poseModelValid=%d poseModelErrorS=%.6f ballValid=%d extendedBallValid=%d ballError=%.6f extendedBallError=%.6f predStatic=%.6f predDynamic=%.6f dynamicActual=%.6f actualMarker=%.6f authoredActual=%.6f live=%.6f predStaticError=%.6f predDynamicError=%.6f planFoot=%.6f forecastTimeS=%.6f forecastPoseS=%.6f forecastPoseErrorS=%.6f forecastStatic=%.6f forecastDynamic=%.6f forecastStaticError=%.6f forecastDynamicError=%.6f limit=%.6f"),
                H.PlanId,H.Order,T.bStrong?1:0,H.bActivePoseUC62?1:0,H.bPrepared?1:0,H.Side,E,C.Hit+T.Frame,
                FMath::Max(0.f,E-(C.Hit+T.Frame)),PoseS,ModelPose,bModelPose?1:0,PoseS>=0.f?FMath::Abs(ModelPose-PoseS):-1.f,
                bPredBall?1:0,bExtendedBall?1:0,bPredBall?FVector::Dist(PredBall,BallNow):-1.f,
                bExtendedBall?FVector::Dist(ExtendedBall,BallNow):-1.f,StaticAtElapsed[H.Side],DynamicAtElapsed[H.Side],
                DynamicAtActual[H.Side],RealMarker[H.Side],AuthoredLate[H.Side],LiveFoot,
                StaticAtElapsed[H.Side]>=0.f && LiveFoot>=0.f?FMath::Abs(StaticAtElapsed[H.Side]-LiveFoot):-1.f,
                DynamicAtElapsed[H.Side]>=0.f && LiveFoot>=0.f?FMath::Abs(DynamicAtElapsed[H.Side]-LiveFoot):-1.f,H.WorstFoot,
                H.ForecastTimeUC62,H.ForecastPoseUC62,PoseS>=0.f && H.ForecastPoseUC62>=0.f?FMath::Abs(H.ForecastPoseUC62-PoseS):-1.f,
                H.ForecastStaticUC62,H.ForecastDynamicUC62,
                H.ForecastStaticUC62>=0.f && LiveFoot>=0.f?FMath::Abs(H.ForecastStaticUC62-LiveFoot):-1.f,
                H.ForecastDynamicUC62>=0.f && LiveFoot>=0.f?FMath::Abs(H.ForecastDynamicUC62-LiveFoot):-1.f,H.Limit));
    }
}

void AThirdPersonCppCharacter::UpdateHumanHistoryUC6(float DeltaTime)
{
    if ((CVarHumanPredictionUC61.GetValueOnGameThread()==0 &&
         !(bLogHumanPositionUC6 && SoccerTraceBridge83::Active())) ||
        !IsLocallyControlled() || !Cast<APlayerController>(GetController())) return;
    if (HumanHistoryFrameUC6==GFrameCounter) return;
    if (HumanHistoryFrameUC6!=GFrameCounter-1)
        HumanFrameHistoryUC6=SoccerTurnFramePredictionUC55::FFrameHistory();
    HumanHistoryFrameUC6=GFrameCounter;
    HumanFrameHistoryUC6.Add(GetWorld()?GetWorld()->GetDeltaSeconds():DeltaTime);
}

namespace
{
    // Preserve exact object/component identity (including generated BP instance name).
    FString HumanCollisionOtherUC63(const AThirdPersonCppCharacter* Human,const AActor* OtherActorUC63,
        const UPrimitiveComponent* OtherCompUC63)
    {
        const ASoccerCharacterBase* PlayerUC63=Cast<ASoccerCharacterBase>(OtherActorUC63);
        const TCHAR* Kind=Cast<ASoccerAICharacter>(OtherActorUC63)?TEXT("BOT"):
            (Cast<AThirdPersonCppCharacter>(OtherActorUC63)?TEXT("HUMAN"):
            (PlayerUC63?TEXT("SOCCER_PLAYER"):(Cast<ASoccerBall>(OtherActorUC63)?TEXT("BALL"):
            (Cast<APawn>(OtherActorUC63)?TEXT("PAWN"):(OtherActorUC63?TEXT("WORLD_OR_OTHER"):TEXT("UNKNOWN"))))));
        const FVector OtherPos=OtherActorUC63?OtherActorUC63->GetActorLocation():FVector::ZeroVector;
        const FVector OtherVel=OtherActorUC63?OtherActorUC63->GetVelocity():FVector::ZeroVector;
        return FString::Printf(TEXT("otherKind=%s otherActor=%s otherClass=%s otherPath=%s otherComp=%s otherCompClass=%s otherTeam=%d sameTeam=%d otherChannel=%d otherProfile=%s otherCollision=%d otherPos=%s otherVel=%s"),
            Kind,*GetNameSafe(OtherActorUC63),*GetNameSafe(OtherActorUC63?OtherActorUC63->GetClass():nullptr),
            *(OtherActorUC63?OtherActorUC63->GetPathName():FString(TEXT("None"))),
            *GetNameSafe(OtherCompUC63),*GetNameSafe(OtherCompUC63?OtherCompUC63->GetClass():nullptr),
            PlayerUC63?static_cast<int32>(PlayerUC63->GetTeam()):-1,PlayerUC63?(PlayerUC63->GetTeam()==Human->GetTeam()?1:0):-1,
            OtherCompUC63?static_cast<int32>(OtherCompUC63->GetCollisionObjectType()):-1,
            *(OtherCompUC63?OtherCompUC63->GetCollisionProfileName().ToString():FString(TEXT("None"))),
            OtherCompUC63?static_cast<int32>(OtherCompUC63->GetCollisionEnabled()):-1,
            *OtherPos.ToString(),*OtherVel.ToString());
    }
}

FString AThirdPersonCppCharacter::DescribeBallAuditUC64(const ASoccerBall* ObservedBallUC64) const
{
    // Only a snapshot: the existing claim, order and recovery state are untouched.
    const bool bTurnUC64=bHumanTurnPhysicsActive341 && HumanTurnId34!=0;
    return FString::Printf(TEXT("humanOrder=%u humanState=%d claim=%d controlledBall=%d follow=%d followTarget=%s pendingMode=%d pendingTarget=%s turnActive=%d turnId=%u turnInstance=%d turnContact=%d turnTarget=%s retryQueued=%d retryUntil=%.6f reception=%d logicalControl=%d"),
        ChainedAutoPassSequence3439,static_cast<int32>(SoccerControlState),HasActiveHumanBallClaim()?1:0,ControlledBall==ObservedBallUC64?1:0,
        bIsAutoPassFollowActive?1:0,*AutoPassTargetLocation.ToString(),static_cast<int32>(PendingKickMode),*PendingKickTarget.ToString(),
        bTurnUC64?1:0,bTurnUC64?HumanTurnId34:0u,bTurnUC64?HumanTurnInstance34:INDEX_NONE,
        bTurnUC64 && bHumanTurnContactSucceeded341?1:0,*ActiveHumanTurnKickTarget343104.ToString(),
        bAutoPassRetryQueued34392?1:0,AutoPassRetryUntil34392,bIsControlledReceptionCarrying?1:0,HasHumanLogicalBallControl()?1:0);
}

bool AThirdPersonCppCharacter::CanAuditHumanCollisionUC63() const
{
    return SoccerTraceBridge83::Active() && CVarHumanCollisionAuditUC63.GetValueOnGameThread()!=0 &&
        IsLocallyControlled() && Cast<APlayerController>(GetController()) && GetWorld();
}

void AThirdPersonCppCharacter::UpdateHumanCollisionFrameUC63()
{
    if (!CanAuditHumanCollisionUC63())
    {
        if (CollisionBudgetUC63.Frame!=static_cast<uint64>(-1))
            CollisionBudgetUC63=SoccerHumanCollisionAuditUC63::FFrameBudget();
        return;
    }
    if (CollisionBudgetUC63.Frame!=GFrameCounter && CollisionBudgetUC63.Suppressed>0)
    {
        // This is an aggregate for the preceding frame, NOT a new impact.
        SOCCER_TRACE_EVENT83(this,0,INDEX_NONE,TEXT("HUMAN_UC63_HIT_OVERFLOW"),
            FString::Printf(TEXT("hitFrame=%llu notify=%d moveBlocked=%d emitted=%d suppressed=%d"),
                static_cast<unsigned long long>(CollisionBudgetUC63.Frame),
                CollisionBudgetUC63.Notify,CollisionBudgetUC63.MoveBlocked,CollisionBudgetUC63.Emitted,CollisionBudgetUC63.Suppressed));
    }
    CollisionBudgetUC63.Begin(GFrameCounter);
}

void AThirdPersonCppCharacter::RecordHumanCollisionUC63(bool bMoveBlocked,UPrimitiveComponent* SelfCompUC63,
    AActor* OtherActorUC63,UPrimitiveComponent* OtherCompUC63,bool bSelfMovedUC63,
    const FVector& HitLocationUC63,const FVector& HitNormalUC63,const FVector& ImpulseUC63,const FHitResult& HitUC63)
{
    if ((bMoveBlocked || FMath::Abs(HitNormalUC63.Z)<.75f) && GetWorld() && TrackerUC71.Ready)
        BlockedUntilUC71=GetWorld()->GetTimeSeconds()+.12f;
    // Link by source frame/time even when no turn is active. Callbacks may overlap.
    if (CVarApproachUC6879.GetValueOnGameThread() && LiveAuditUC684() && IsLocallyControlled() &&
        (bMoveBlocked || FMath::Abs(HitNormalUC63.Z)<.75f))
    {
        const AActor* Obstacle79=IsValid(OtherActorUC63)?OtherActorUC63:HitUC63.GetActor();
        SOCCER_TRACE_EVENT83(this,0,INDEX_NONE,TEXT("HUMAN_UC6879_HIT"),
            FString::Printf(TEXT("blocked=%d actor=%s bot=%d normal=%s point=%s"),
            int32(bMoveBlocked),*GetNameSafe(Obstacle79),int32(Cast<ASoccerAICharacter>(Obstacle79)!=nullptr),
            *HitNormalUC63.ToString(),*HitLocationUC63.ToString()));
    }
    if (!CanAuditHumanCollisionUC63()) return;
    UpdateHumanCollisionFrameUC63();
    if (!IsValid(SelfCompUC63)) SelfCompUC63=nullptr;
    if (!IsValid(OtherCompUC63)) OtherCompUC63=HitUC63.GetComponent();
    if (!IsValid(OtherCompUC63)) OtherCompUC63=nullptr;
    if (!IsValid(OtherActorUC63)) OtherActorUC63=HitUC63.GetActor();
    if (!IsValid(OtherActorUC63) && OtherCompUC63) OtherActorUC63=OtherCompUC63->GetOwner();
    if (!IsValid(OtherActorUC63)) OtherActorUC63=nullptr;
    auto& H=HumanPositionUC6;
    const bool bTurn=bHumanTurnPhysicsActive341 && HumanTurnId34!=0;
    const bool bReplay=H.bActive && H.bCollisionAuditUC63 && H.Turn==HumanTurnId34 && H.Instance==HumanTurnInstance34;
    const bool bCapsule=SelfCompUC63 && SelfCompUC63==GetCapsuleComponent();
    const TCHAR* Source=bMoveBlocked?TEXT("MOVE_BLOCKED"):TEXT("NOTIFY_HIT");
    const bool bReport=CollisionBudgetUC63.Record(bMoveBlocked,bTurn);
    if (bReplay)
    {
        H.CollisionUC63.Native.Add(bMoveBlocked,HitUC63.bBlockingHit,HitUC63.bStartPenetrating,bCapsule,!bReport);
        H.LastCollisionFrameUC63=static_cast<int64>(GFrameCounter);
        H.LastCollisionActorUC63=GetNameSafe(OtherActorUC63);
        H.LastCollisionComponentUC63=GetNameSafe(OtherCompUC63);
        H.LastCollisionSourceUC63=Source;
    }
    const uint32 TurnUC63=bTurn?HumanTurnId34:0;
    const int32 InstanceUC63=bTurn?HumanTurnInstance34:INDEX_NONE;
    if (!bReport)
    {
        if (CollisionBudgetUC63.Suppressed==1)
            SOCCER_TRACE_EVENT83(this,TurnUC63,InstanceUC63,TEXT("HUMAN_UC63_HIT_LIMIT"),
                FString::Printf(TEXT("hitFrame=%llu emitted=%d firstSuppressedSource=%s firstSuppressedActor=%s"),
                    static_cast<unsigned long long>(GFrameCounter),CollisionBudgetUC63.Emitted,Source,*GetNameSafe(OtherActorUC63)));
        return;
    }
    const UCharacterMovementComponent* MovementUC63=GetCharacterMovement();
    const float Elapsed=bTurn?FMath::Max(0.f,GetWorld()->GetTimeSeconds()-HumanTurnStartTime34):-1.f;
    const ASoccerBall* BallUC63=IsValid(ControlledBall)?ControlledBall:nullptr;
    if (!BallUC63)
    {
        if (auto* RondoUC63=ASoccerRondoGameMode::Find(this)) BallUC63=RondoUC63->GetBall();
        else if (IsValid(MatchManager)) BallUC63=MatchManager->GetSoccerBall();
    }
    if (!IsValid(BallUC63)) BallUC63=nullptr;
    const FVector ActorPos=GetActorLocation();
    const FVector BallPos=BallUC63?BallUC63->GetActorLocation():FVector::ZeroVector;
    const FVector BallVel=BallUC63?BallUC63->GetBallPhysicsVelocity():FVector::ZeroVector;
    const FString Other=HumanCollisionOtherUC63(this,OtherActorUC63,OtherCompUC63);
    SOCCER_TRACE_EVENT83(this,TurnUC63,InstanceUC63,TEXT("HUMAN_UC63_HIT"),
        FString::Printf(TEXT("source=%s hitFrame=%llu frameIndex=%d stage=%s order=%u state=%d turnMode=%d pendingMode=%d elapsedS=%.6f contactSucceeded=%d selfMoved=%d blocking=%d penetrating=%d capsule=%d selfComp=%s selfChannel=%d selfProfile=%s responseToOther=%d responseToSelf=%d movementMode=%d customMode=%d rootMotion=%d tackleFall=%d actor=%s velocity=%s accel=%s hitLocation=%s impactPoint=%s hitNormal=%s impactNormal=%s sweepStart=%s sweepEnd=%s hitFraction=%.6f hitDistanceCm=%.6f penetrationCm=%.6f bone=%s item=%d impulseProvided=%d impulse=%s normalAlong=%.6f ballKnown=%d controlled=%d reach=%.6f revision=%d ball=%s ballVelocity=%s %s"),
            Source,static_cast<unsigned long long>(GFrameCounter),CollisionBudgetUC63.Notify+CollisionBudgetUC63.MoveBlocked,
            bReplay?TEXT("PRECONTACT_REPLAY"):(bTurn?TEXT("TURN_OTHER"):TEXT("NON_TURN")),
            ChainedAutoPassSequence3439,static_cast<int32>(SoccerControlState),static_cast<int32>(ActiveHumanTurnKickMode343104),
            static_cast<int32>(PendingKickMode),Elapsed,bTurn && bHumanTurnContactSucceeded341?1:0,bSelfMovedUC63?1:0,
            HitUC63.bBlockingHit?1:0,HitUC63.bStartPenetrating?1:0,SelfCompUC63?(bCapsule?1:0):-1,
            *GetNameSafe(SelfCompUC63),SelfCompUC63?static_cast<int32>(SelfCompUC63->GetCollisionObjectType()):-1,
            *(SelfCompUC63?SelfCompUC63->GetCollisionProfileName().ToString():FString(TEXT("None"))),
            SelfCompUC63 && OtherCompUC63?static_cast<int32>(SelfCompUC63->GetCollisionResponseToChannel(OtherCompUC63->GetCollisionObjectType())):-1,
            SelfCompUC63 && OtherCompUC63?static_cast<int32>(OtherCompUC63->GetCollisionResponseToChannel(SelfCompUC63->GetCollisionObjectType())):-1,
            MovementUC63?static_cast<int32>(MovementUC63->MovementMode):-1,MovementUC63?static_cast<int32>(MovementUC63->CustomMovementMode):-1,
            MovementUC63 && MovementUC63->HasAnimRootMotion()?1:0,IsTackleFallReactionActive()?1:0,*ActorPos.ToString(),*GetVelocity().ToString(),
            *(MovementUC63?MovementUC63->GetCurrentAcceleration().ToString():FVector::ZeroVector.ToString()),
            *HitLocationUC63.ToString(),*HitUC63.ImpactPoint.ToString(),*HitNormalUC63.ToString(),*HitUC63.ImpactNormal.ToString(),
            *HitUC63.TraceStart.ToString(),*HitUC63.TraceEnd.ToString(),HitUC63.Time,HitUC63.Distance,HitUC63.PenetrationDepth,
            *HitUC63.BoneName.ToString(),HitUC63.Item,bMoveBlocked?0:1,*ImpulseUC63.ToString(),bReplay?FVector::DotProduct(H.Incoming,HitNormalUC63):0.f,
            BallUC63?1:0,BallUC63 && BallUC63==ControlledBall?1:0,BallUC63?FVector::Dist2D(ActorPos,BallPos):-1.f,
            BallUC63?BallUC63->GetTrajectoryRevision():-1,*BallPos.ToString(),*BallVel.ToString(),*Other));
}

void AThirdPersonCppCharacter::TraceHumanBodyContestUC63(const ASoccerCharacterBase* OtherPlayer,bool bHumanDisplaced,bool bPushResolved,
    float OwnDrive,float OtherDrive,float NetTowardOther,bool bRearPressure,bool bRearSurprise,
    const FVector& PushDirection,float RequestedSpeedChange,float RequestedPersistence,float PushAlpha)
{
    if (IsValid(OtherPlayer) && GetWorld() && TrackerUC71.Ready)
        BlockedUntilUC71=GetWorld()->GetTimeSeconds()+.12f;
    if (!CanAuditHumanCollisionUC63() || !IsValid(OtherPlayer)) return;
    auto& H=HumanPositionUC6;
    const bool bTurn=bHumanTurnPhysicsActive341 && HumanTurnId34!=0;
    const bool bReplay=H.bActive && H.bCollisionAuditUC63 && H.Turn==HumanTurnId34 && H.Instance==HumanTurnInstance34;
    if (bReplay)
    {
        ++H.CollisionUC63.BodyContests;
        if (bHumanDisplaced && bPushResolved) ++H.CollisionUC63.ReceivedPushes;
        H.LastContestFrameUC63=static_cast<int64>(GFrameCounter);
        H.LastContestActorUC63=GetNameSafe(OtherPlayer);
    }
    const uint32 TurnUC63=bTurn?HumanTurnId34:0;
    const int32 InstanceUC63=bTurn?HumanTurnInstance34:INDEX_NONE;
    const ASoccerBall* BallUC63=IsValid(ControlledBall)?ControlledBall:(IsValid(MatchManager)?MatchManager->GetSoccerBall():nullptr);
    if (!IsValid(BallUC63)) BallUC63=nullptr;
    const FString Other=HumanCollisionOtherUC63(this,OtherPlayer,OtherPlayer->GetCapsuleComponent());
    SOCCER_TRACE_EVENT83(this,TurnUC63,InstanceUC63,TEXT("HUMAN_UC63_BODY_CONTEST"),
        FString::Printf(TEXT("contestFrame=%llu order=%u stage=%s elapsedS=%.6f displaced=%s ownDrive=%.6f otherDrive=%.6f netTowardOther=%.6f rearPressure=%d rearSurprise=%d brace=%d ownMovementAlpha=%.6f pushAlpha=%.6f requestedSpeedChange=%.6f requestedPersistence=%.6f pushDirection=%s separation=%.6f actor=%s velocity=%s reach=%.6f revision=%d %s"),
            static_cast<unsigned long long>(GFrameCounter),ChainedAutoPassSequence3439,
            bReplay?TEXT("PRECONTACT_REPLAY"):(bTurn?TEXT("TURN_OTHER"):TEXT("NON_TURN")),
            bTurn?FMath::Max(0.f,GetWorld()->GetTimeSeconds()-HumanTurnStartTime34):-1.f,
            bPushResolved?(bHumanDisplaced?TEXT("HUMAN"):TEXT("OTHER")):TEXT("NONE"),OwnDrive,OtherDrive,NetTowardOther,
            bRearPressure?1:0,bRearSurprise?1:0,GetSoccerIsBracingPhysicalContact()?1:0,GetGroundBodyContestOwnMovementAlpha(),
            PushAlpha,RequestedSpeedChange,RequestedPersistence,*PushDirection.ToString(),
            FVector::Dist2D(GetActorLocation(),OtherPlayer->GetActorLocation()),*GetActorLocation().ToString(),*GetVelocity().ToString(),
            BallUC63?FVector::Dist2D(GetActorLocation(),BallUC63->GetActorLocation()):-1.f,BallUC63?BallUC63->GetTrajectoryRevision():-1,*Other));
}

void AThirdPersonCppCharacter::TraceHumanCollisionSweepUC63(bool bArm,const FVector& ActorStart,const FVector& ActorEnd)
{
    if (!CanAuditHumanCollisionUC63()) return;
    auto& H=HumanPositionUC6;
    UCapsuleComponent* CapsuleUC63=GetCapsuleComponent();
    UWorld* WorldUC63=GetWorld();
    FHitResult HitUC63;
    FVector Start=ActorStart,End=ActorEnd;
    float Radius=0.f,HalfHeight=0.f;
    bool bValid=false,bBlocked=false;
    if (IsValid(CapsuleUC63) && GetActorEnableCollision() && WorldUC63 && !ActorStart.ContainsNaN() && !ActorEnd.ContainsNaN() &&
        FVector::Dist2D(ActorStart,ActorEnd)>=.05f &&
        (CapsuleUC63->GetCollisionEnabled()==ECollisionEnabled::QueryOnly ||
         CapsuleUC63->GetCollisionEnabled()==ECollisionEnabled::QueryAndPhysics))
    {
        Radius=CapsuleUC63->GetScaledCapsuleRadius();
        HalfHeight=CapsuleUC63->GetScaledCapsuleHalfHeight();
        const FVector CapsuleOffset=CapsuleUC63->GetComponentLocation()-GetActorLocation();
        Start+=CapsuleOffset;
        End+=CapsuleOffset;
        if (Radius>0.f && HalfHeight>=Radius && !Start.ContainsNaN() && !End.ContainsNaN())
        {
            FCollisionQueryParams Params(SCENE_QUERY_STAT(HumanUC63Capsule),false,this);
            FCollisionResponseParams Responses;
            CapsuleUC63->InitSweepCollisionParams(Params,Responses);
            Params.AddIgnoredActor(this);
            Params.bFindInitialOverlaps=true;
            bValid=true;
            // Current-world snapshot: no movement, hit dispatch, impulse or collision setting changes.
            bBlocked=WorldUC63->SweepSingleByChannel(HitUC63,Start,End,CapsuleUC63->GetComponentQuat(),
                CapsuleUC63->GetCollisionObjectType(),FCollisionShape::MakeCapsule(Radius,HalfHeight),Params,Responses);
        }
    }
    const AActor* OtherActorUC63=HitUC63.GetActor();
    const UPrimitiveComponent* OtherCompUC63=HitUC63.GetComponent();
    if (!IsValid(OtherActorUC63)) OtherActorUC63=nullptr;
    if (!IsValid(OtherCompUC63)) OtherCompUC63=nullptr;
    if (bArm)
    {
        H.CollisionUC63.bArmQueryValid=bValid;
        H.CollisionUC63.bArmQueryHit=bBlocked;
        H.ArmQueryActorUC63=GetNameSafe(OtherActorUC63);
        H.ArmQueryComponentUC63=GetNameSafe(OtherCompUC63);
    }
    else if (bValid)
    {
        ++H.CollisionUC63.StepQueries;
        if (bBlocked) ++H.CollisionUC63.StepQueryHits;
    }
    const FString Other=HumanCollisionOtherUC63(this,OtherActorUC63,OtherCompUC63);
    SOCCER_TRACE_EVENT83(this,H.Turn,H.Instance,TEXT("HUMAN_UC63_PATH"),
        FString::Printf(TEXT("kind=%s snapshotFrame=%llu sample=%d order=%u valid=%d blocked=%d penetrating=%d floorLike=%d radius=%.6f halfHeight=%.6f pathCm=%.6f channel=%d start=%s end=%s hitLocation=%s impactPoint=%s normal=%s impactNormal=%s fraction=%.6f penetrationCm=%.6f normalAlong=%.6f %s"),
            bArm?TEXT("ARM_SNAPSHOT"):TEXT("AFTER_STEP_SNAPSHOT"),static_cast<unsigned long long>(GFrameCounter),H.Progress.Samples,
            ChainedAutoPassSequence3439,bValid?1:0,bBlocked?1:0,HitUC63.bStartPenetrating?1:0,
            bBlocked && FMath::Abs(HitUC63.ImpactNormal.Z)>.7f?1:0,Radius,HalfHeight,FVector::Dist2D(Start,End),
            IsValid(CapsuleUC63)?static_cast<int32>(CapsuleUC63->GetCollisionObjectType()):-1,
            *Start.ToString(),*End.ToString(),*HitUC63.Location.ToString(),*HitUC63.ImpactPoint.ToString(),
            *HitUC63.Normal.ToString(),*HitUC63.ImpactNormal.ToString(),HitUC63.Time,HitUC63.PenetrationDepth,
            FVector::DotProduct(H.Incoming,HitUC63.Normal),*Other));
}

void AThirdPersonCppCharacter::TraceHumanCollisionStepUC63(const SoccerTurnFramePredictionUC55::FProgressStepUC551& Step,
    float Elapsed,float Dt,const FVector& Actual,float Along)
{
    if (!CanAuditHumanCollisionUC63()) return;
    auto& H=HumanPositionUC6;
    const FVector LateralAxis=FVector::CrossProduct(FVector::UpVector,H.Incoming);
    const float LateralStep=FVector::DotProduct(Actual-H.LastObserved,LateralAxis);
    const auto Evidence=H.CollisionUC63.Observe(Step.Expected,Step.Actual,LateralStep,Step.bLimited);
    if (!Evidence.bValid || (!Evidence.bAnomaly && !Evidence.HasNative() && Evidence.BodyContestDelta==0)) return;
    const UCharacterMovementComponent* MovementUC63=GetCharacterMovement();
    const UPrimitiveComponent* BaseUC63=GetMovementBase();
    const ASoccerBall* BallUC63=IsValid(ControlledBall)?ControlledBall:nullptr;
    const FVector BallPos=BallUC63?BallUC63->GetActorLocation():FVector::ZeroVector;
    const FVector BallVel=BallUC63?BallUC63->GetBallPhysicsVelocity():FVector::ZeroVector;
    SOCCER_TRACE_EVENT83(this,H.Turn,H.Instance,TEXT("HUMAN_UC63_STEP"),
        FString::Printf(TEXT("sample=%d fromFrame=%llu toFrame=%llu order=%u elapsedS=%.6f dtS=%.6f cmdPrev=%.6f expectedStepCm=%.6f actualStepCm=%.6f longErrorCm=%.6f lateralStepCm=%.6f alongCm=%.6f replayCm=%.6f deficitCm=%.6f anomalous=%d limited=%d nativeNotify=%d nativeMoveBlocked=%d nativeBlocking=%d nativePenetrating=%d nativeCapsule=%d nativeSuppressed=%d bodyContests=%d lastContestFrame=%lld lastContestActor=%s brace=%d ownMovementAlpha=%.6f lastHitFrame=%lld lastHitActor=%s lastHitComp=%s lastHitSource=%s mode=%d customMode=%d rootMotion=%d tackleFall=%d movementBase=%s previousActor=%s actor=%s expectedEnd=%s velocity=%s acceleration=%s reach=%.6f revision=%d ball=%s ballVelocity=%s"),
            H.Progress.Samples,static_cast<unsigned long long>(H.LastFrame),static_cast<unsigned long long>(GFrameCounter),
            ChainedAutoPassSequence3439,Elapsed,Dt,H.LastCommand,Step.Expected,Step.Actual,Evidence.LongError,Evidence.LateralDelta,
            Along,H.Replay,Step.CumulativeDeficit,Evidence.bAnomaly?1:0,Step.bLimited?1:0,Evidence.NotifyDelta,Evidence.MoveBlockedDelta,
            Evidence.BlockingDelta,Evidence.PenetratingDelta,Evidence.CapsuleDelta,Evidence.SuppressedDelta,
            Evidence.BodyContestDelta,static_cast<long long>(H.LastContestFrameUC63),*H.LastContestActorUC63,
            GetSoccerIsBracingPhysicalContact()?1:0,GetGroundBodyContestOwnMovementAlpha(),
            static_cast<long long>(H.LastCollisionFrameUC63),*H.LastCollisionActorUC63,*H.LastCollisionComponentUC63,*H.LastCollisionSourceUC63,
            MovementUC63?static_cast<int32>(MovementUC63->MovementMode):-1,MovementUC63?static_cast<int32>(MovementUC63->CustomMovementMode):-1,
            MovementUC63 && MovementUC63->HasAnimRootMotion()?1:0,IsTackleFallReactionActive()?1:0,*GetNameSafe(BaseUC63),
            *H.LastObserved.ToString(),*Actual.ToString(),*(H.LastObserved+H.Incoming*Step.Expected).ToString(),
            *GetVelocity().ToString(),*(MovementUC63?MovementUC63->GetCurrentAcceleration().ToString():FVector::ZeroVector.ToString()),
            BallUC63?FVector::Dist2D(Actual,BallPos):-1.f,BallUC63?BallUC63->GetTrajectoryRevision():-1,*BallPos.ToString(),*BallVel.ToString()));
    if (Evidence.bAnomaly && Step.Expected>=.05f)
        TraceHumanCollisionSweepUC63(false,H.LastObserved,H.LastObserved+H.Incoming*Step.Expected);
}

void AThirdPersonCppCharacter::TraceHumanCollisionSummaryUC63(const TCHAR* Reason,bool bContact,float Elapsed,
    float UniformError,float ReplayError)
{
    if (!CanAuditHumanCollisionUC63()) return;
    const auto& H=HumanPositionUC6;
    const auto& E=H.CollisionUC63;
    const ASoccerBall* BallUC63=IsValid(ControlledBall)?ControlledBall:nullptr;
    SOCCER_TRACE_EVENT83(this,H.Turn,H.Instance,TEXT("HUMAN_UC63_SUMMARY"),
        FString::Printf(TEXT("reason=%s notifyObserved=%d order=%u elapsedS=%.6f uniformErrorCm=%.6f replayValid=%d replayErrorCm=%.6f samples=%d anomalous=%d maxAbsLongErrorCm=%.6f maxAbsLateralStepCm=%.6f nativeNotify=%d nativeMoveBlocked=%d nativeBlocking=%d nativePenetrating=%d nativeCapsule=%d nativeSuppressed=%d bodyContests=%d receivedPushes=%d lastContestFrame=%lld lastContestActor=%s lastHitFrame=%lld lastHitActor=%s lastHitComp=%s lastHitSource=%s armQueryValid=%d armQueryHit=%d armQueryActor=%s armQueryComp=%s afterStepQueries=%d afterStepHits=%d reach=%.6f revision=%d actor=%s ball=%s"),
            Reason,bContact?1:0,ChainedAutoPassSequence3439,Elapsed,UniformError,H.bReplayValid?1:0,ReplayError,
            H.Progress.Samples,E.Anomalies,E.MaxLongError,E.MaxLateralDelta,E.Native.Notify,E.Native.MoveBlocked,E.Native.Blocking,
            E.Native.Penetrating,E.Native.Capsule,E.Native.Suppressed,E.BodyContests,E.ReceivedPushes,
            static_cast<long long>(H.LastContestFrameUC63),*H.LastContestActorUC63,static_cast<long long>(H.LastCollisionFrameUC63),
            *H.LastCollisionActorUC63,*H.LastCollisionComponentUC63,*H.LastCollisionSourceUC63,
            E.bArmQueryValid?1:0,E.bArmQueryHit?1:0,*H.ArmQueryActorUC63,*H.ArmQueryComponentUC63,E.StepQueries,E.StepQueryHits,
            BallUC63?FVector::Dist2D(GetActorLocation(),BallUC63->GetActorLocation()):-1.f,BallUC63?BallUC63->GetTrajectoryRevision():-1,
            *GetActorLocation().ToString(),*(BallUC63?BallUC63->GetActorLocation().ToString():FVector::ZeroVector.ToString())));
}

void AThirdPersonCppCharacter::ArmHumanPositionUC6()
{
    using namespace SoccerTurnFramePredictionUC55;
    if (!bLogHumanPositionUC6 || !SoccerTraceBridge83::Active() ||
        !bHumanTurnPhysicsActive341 || !UAnimNotify_SoccerTurnContact34::IsDeferredContactEnabledUC1() ||
        !bHumanTurnNotifyMode34 || !IsHumanTurnInstanceLive34() || !CanUseHumanStrictTurn343105385() ||
        !IsLocallyControlled() || !Cast<APlayerController>(GetController())) return;
    const UCharacterMovementComponent* MoveUC6=GetCharacterMovement();
    if (!MoveUC6 || !GetWorld() || !MoveUC6->IsMovingOnGround()) return;
    const float Frame=GetWorld()->GetDeltaSeconds();
    const float Hit=HumanTurnExpectedHit341;
    if (!SupportedFrame(Frame) || !FMath::IsFinite(Hit) || Hit<=0.f || Hit>2.f) return;
    FHumanPositionUC6 Trial;
    Trial.bStrong=bHumanTurnStrong34;
    Trial.Turn=HumanTurnId34;
    Trial.Instance=HumanTurnInstance34;
    Trial.ArmFrame=Trial.LastFrame=GFrameCounter;
    Trial.Origin=Trial.LastObserved=GetActorLocation();
    Trial.Incoming=(Trial.bStrong?ActiveStrongRunDribbleTurnInitialDirection:
        ActiveNormalRunDribbleTurnInitialDirection).GetSafeNormal2D();
    Trial.Initial=Trial.LastCommand=Trial.bStrong?ActiveStrongRunDribbleTurnInitialSpeed:
        ActiveNormalRunDribbleTurnInitialSpeed;
    if (Trial.Origin.ContainsNaN() || Trial.Incoming.ContainsNaN() || Trial.Incoming.IsNearlyZero() ||
        !FMath::IsFinite(Trial.Initial) || Trial.Initial<=0.f) return;
    Trial.Hit=Hit;
    const float Configured=Trial.bStrong?StrongRunDribbleTurnZeroSpeedTime:NormalRunDribbleTurnZeroSpeedTime;
    Trial.Brake=SoccerTurnPhysics341::BrakeDuration(Configured,Hit,bSyncHumanTurnBrakeToContact3431053852);
    Trial.Reference=bSyncHumanTurnBrakeToContact3431053852?SoccerTurnPhysics341::BrakeDuration(Configured,Hit):0.f;
    UAnimInstance* AnimUC6=HumanTurnAnim34.Get();
    UAnimMontage* MontageUC6=HumanTurnMontage34.Get();
    if (!AnimUC6 || !MontageUC6) return;
    Trial.Rate=AnimUC6->Montage_GetPlayRate(MontageUC6)*MontageUC6->RateScale;
    Trial.ArmPose=AnimUC6->Montage_GetPosition(MontageUC6);
    if (!FMath::IsFinite(Trial.Rate) || Trial.Rate<=0.f || !FMath::IsFinite(Trial.ArmPose)) return;
    const bool bFresh=HumanHistoryFrameUC6==GFrameCounter || HumanHistoryFrameUC6==GFrameCounter-1;
    Trial.Model=MakeHumanFrameModelUC61(Frame);
    if (!Trial.Model.IsValid()) return;
    Trial.NominalDistance=HumanDistanceUC6(Trial.Initial,Hit,Trial.Brake,Trial.bStrong,Trial.Reference,Trial.Model,true);
    Trial.MarkerFrame=HumanMarkerFrameUC6(Hit,Trial.Model,true);
    Trial.bActive=true;
    Trial.bCollisionAuditUC63=CanAuditHumanCollisionUC63();
    HumanPositionUC6=Trial;
    const auto& H=HumanPositionUC6;
    const auto& Plan=HumanCommitUC61;
    if (CVarHumanAuditUC61.GetValueOnGameThread()!=0 && Plan.bValid && Plan.Turn==H.Turn &&
        Plan.Ball.Get()==ControlledBall && Plan.Montage.Get()==HumanTurnMontage34.Get())
    {
        SOCCER_TRACE_EVENT83(this,H.Turn,H.Instance,TEXT("HUMAN_UC61_ARM_CHECK"),
            FString::Printf(TEXT("planId=%u order=%u active=%d sameFrame=%d timeDeltaS=%.6f positionDelta=%.6f initialSpeedDelta=%.6f initialDirDot=%.6f yawDelta=%.6f hitDeltaS=%.6f ballDelta=%.6f ballVelDelta=%.6f futureDeltaS=%.6f frictionDelta=%.6f decelDelta=%.6f revisionPlan=%d revisionArm=%d"),
                Plan.PlanId,Plan.Order,Plan.bActiveModel?1:0,Plan.Frame==GFrameCounter?1:0,HumanTurnStartTime34-Plan.Time,
                FVector::Dist2D(H.Origin,Plan.Input.Actor.GetLocation()),H.Initial-Plan.Input.Velocity.Size2D(),
                FVector::DotProduct(H.Incoming,Plan.Input.Velocity.GetSafeNormal2D()),
                FMath::Abs(FMath::FindDeltaAngleDegrees(GetActorRotation().Yaw,Plan.Input.Actor.Rotator().Yaw)),
                H.Hit-Plan.TurnCandidate.Hit,FVector::Dist(ControlledBall->GetActorLocation(),Plan.BallStart),
                FVector::Dist(ControlledBall->GetBallPhysicsVelocity(),Plan.BallVelocity),H.Model.FutureFrame-Plan.Model.FutureFrame,
                H.Model.Friction-Plan.Model.Friction,H.Model.Deceleration-Plan.Model.Deceleration,Plan.Revision,ControlledBall->GetTrajectoryRevision()));
    }
    SOCCER_TRACE_EVENT83(this,H.Turn,H.Instance,TEXT("HUMAN_UC6_ARM"),
        FString::Printf(TEXT("strong=%d mode=%d plannerCommit=%d chain=%u origin=%s incoming=%s speed=%.6f hitS=%.6f brakeS=%.6f refS=%.6f rate=%.6f armPoseS=%.6f frameS=%.6f futureS=%.6f firstS=%.6f history=%d friction=%.6f decel=%.6f substepS=%.6f continuousCm=%.6f nominalCm=%.6f markerFrameS=%.6f markerFrameCm=%.6f"),
            H.bStrong?1:0,static_cast<int32>(ActiveHumanTurnKickMode343104),
            LastPreparedTurn34310538524==H.Turn?1:0,ChainedAutoPassSequence3439,
            *H.Origin.ToString(),*H.Incoming.ToString(),H.Initial,H.Hit,H.Brake,H.Reference,H.Rate,H.ArmPose,
            Frame,H.Model.FutureFrame,H.Model.FirstFollowFrameUC551,bFresh?HumanFrameHistoryUC6.Count:0,
            H.Model.Friction,H.Model.Deceleration,H.Model.SubStep,
            SoccerTurnPhysics341::BrakeDistance(H.Initial,H.Hit,H.Brake,H.bStrong,H.Reference),H.NominalDistance,
            H.MarkerFrame,HumanDistanceUC6(H.Initial,H.MarkerFrame,H.Brake,H.bStrong,H.Reference,H.Model,true)));
    if (H.bCollisionAuditUC63)
    {
        // Use the existing nominal contact-frame horizon. This is an obstacle
        // snapshot, not a replacement for the actual movement or contact solver.
        const float TravelUC63=HumanDistanceUC6(H.Initial,H.MarkerFrame,H.Brake,H.bStrong,H.Reference,H.Model,false);
        TraceHumanCollisionSweepUC63(true,H.Origin,H.Origin+H.Incoming*TravelUC63);
    }
}

void AThirdPersonCppCharacter::ObserveHumanPositionUC6()
{
    using namespace SoccerTurnFramePredictionUC55;
    auto& H=HumanPositionUC6;
    if (!H.bActive || !GetWorld()) return;
    if (!bLogHumanPositionUC6 || !SoccerTraceBridge83::Active())
    {
        H.bActive=false;
        return;
    }
    if (H.Turn!=HumanTurnId34 || H.Instance!=HumanTurnInstance34)
    {
        H.bActive=false;
        return;
    }
    if (H.LastFrame==GFrameCounter)
    {
        if (H.ArmFrame==GFrameCounter && !H.bArmObserved)
        {
            H.bArmObserved=true;
            H.LastObserved=GetActorLocation();
            SOCCER_TRACE_EVENT83(this,H.Turn,H.Instance,TEXT("HUMAN_UC6_ARM_TICK"),
                FString::Printf(TEXT("shiftCm=%.6f velocity=%s"),FVector::Dist2D(H.Origin,H.LastObserved),*GetVelocity().ToString()));
        }
        return;
    }
    const float Elapsed=FMath::Max(0.f,GetWorld()->GetTimeSeconds()-HumanTurnStartTime34);
    const float Dt=GetWorld()->GetDeltaSeconds();
    const FVector Actual=GetActorLocation();
    const UCharacterMovementComponent* MoveUC6=GetCharacterMovement();
    const bool bGround=MoveUC6 && MoveUC6->IsMovingOnGround();
    const bool bGap=H.LastFrame+1!=GFrameCounter;
    const bool bBadDelta=!SupportedFrame(Dt);
    const bool bClock=FMath::Abs((Elapsed-H.LastElapsed)-Dt)>.002f;
    if (bGap || bBadDelta || !bGround || bClock || Actual.ContainsNaN())
    {
        if (H.bReplayValid && CVarHumanAuditUC61.GetValueOnGameThread()!=0)
            SOCCER_TRACE_EVENT83(this,H.Turn,H.Instance,TEXT("HUMAN_UC61_REPLAY_INVALID"),
                FString::Printf(TEXT("gap=%d badDelta=%d ground=%d clock=%d nan=%d dtS=%.6f elapsedS=%.6f lastElapsedS=%.6f"),
                    bGap?1:0,bBadDelta?1:0,bGround?1:0,bClock?1:0,Actual.ContainsNaN()?1:0,Dt,Elapsed,H.LastElapsed));
        if (H.bReplayValid && H.bCollisionAuditUC63 && CanAuditHumanCollisionUC63())
        {
            SOCCER_TRACE_EVENT83(this,H.Turn,H.Instance,TEXT("HUMAN_UC63_REPLAY_INVALID"),
                FString::Printf(TEXT("order=%u gap=%d badDelta=%d ground=%d clock=%d nan=%d dtS=%.6f elapsedS=%.6f mode=%d customMode=%d rootMotion=%d notifyHits=%d moveBlocks=%d actor=%s velocity=%s"),
                    ChainedAutoPassSequence3439,bGap?1:0,bBadDelta?1:0,bGround?1:0,bClock?1:0,Actual.ContainsNaN()?1:0,Dt,Elapsed,
                    MoveUC6?static_cast<int32>(MoveUC6->MovementMode):-1,MoveUC6?static_cast<int32>(MoveUC6->CustomMovementMode):-1,
                    MoveUC6 && MoveUC6->HasAnimRootMotion()?1:0,H.CollisionUC63.Native.Notify,H.CollisionUC63.Native.MoveBlocked,
                    *Actual.ToString(),*GetVelocity().ToString()));
        }
        H.bReplayValid=false;
    }
    if (H.bReplayValid)
    {
        const float Cmd=H.LastCommand;
        H.Replay+=BrakedSpeed(Cmd,Dt,H.Model)*Dt;
        const float Along=FVector::DotProduct(Actual-H.Origin,H.Incoming);
        const auto Step=H.Progress.Observe(H.Replay,Along);
        if (H.bCollisionAuditUC63) TraceHumanCollisionStepUC63(Step,Elapsed,Dt,Actual,Along);
        if (CVarHumanAuditUC61.GetValueOnGameThread()!=0 && H.Progress.Samples<=64)
        {
            UAnimInstance* AnimUC61=HumanTurnAnim34.Get();
            UAnimMontage* MontageUC61=HumanTurnMontage34.Get();
            const FAnimMontageInstance* InstanceUC61=AnimUC61 && MontageUC61?AnimUC61->GetActiveInstanceForMontage(MontageUC61):nullptr;
            const FVector ActualDelta=Actual-H.Origin;
            const FVector BallLocation=IsValid(ControlledBall)?ControlledBall->GetActorLocation():FVector::ZeroVector;
            const FVector BallVelocity=IsValid(ControlledBall)?ControlledBall->GetBallPhysicsVelocity():FVector::ZeroVector;
            const float Uniform=HumanDistanceUC6(H.Initial,Elapsed,H.Brake,H.bStrong,H.Reference,H.Model,false);
            SOCCER_TRACE_EVENT83(this,H.Turn,H.Instance,TEXT("HUMAN_UC61_STEP"),
                FString::Printf(TEXT("sample=%d dtS=%.6f elapsedS=%.6f cmdPrev=%.6f actualStep=%.6f expectedStep=%.6f along=%.6f lateral=%.6f uniformCm=%.6f replayCm=%.6f deficit=%.6f limited=%d poseS=%.6f weight=%.6f yaw=%.6f reach=%.6f revision=%d actor=%s velocity=%s accel=%s ball=%s ballVelocity=%s"),
                    H.Progress.Samples,Dt,Elapsed,Cmd,Step.Actual,Step.Expected,Along,
                    FVector::DotProduct(ActualDelta,FVector::CrossProduct(FVector::UpVector,H.Incoming)),Uniform,H.Replay,
                    Step.CumulativeDeficit,Step.bLimited?1:0,
                    AnimUC61 && MontageUC61?AnimUC61->Montage_GetPosition(MontageUC61):-1.f,
                    InstanceUC61?InstanceUC61->GetWeight():-1.f,GetActorRotation().Yaw,
                    IsValid(ControlledBall)?FVector::Dist2D(Actual,BallLocation):-1.f,
                    IsValid(ControlledBall)?ControlledBall->GetTrajectoryRevision():-1,
                    *Actual.ToString(),*GetVelocity().ToString(),*MoveUC6->GetCurrentAcceleration().ToString(),
                    *BallLocation.ToString(),*BallVelocity.ToString()));
        }
        if (H.LastFrame==H.ArmFrame)
        {
            H.FirstObserved=Dt;
            UAnimInstance* AnimUC6=HumanTurnAnim34.Get();
            UAnimMontage* MontageUC6=HumanTurnMontage34.Get();
            SOCCER_TRACE_EVENT83(this,H.Turn,H.Instance,TEXT("HUMAN_UC6_FIRST"),
                FString::Printf(TEXT("dtS=%.6f elapsedS=%.6f cmd=%.6f actualCm=%.6f replayCm=%.6f accel=%.6f poseS=%.6f limited=%d"),
                    Dt,Elapsed,Cmd,Along,H.Replay,MoveUC6->GetCurrentAcceleration().Size2D(),
                    AnimUC6 && MontageUC6?AnimUC6->Montage_GetPosition(MontageUC6):-1.f,Step.bLimited?1:0));
        }
    }
    H.LastFrame=GFrameCounter;
    H.LastElapsed=Elapsed;
    H.LastObserved=Actual;
}

void AThirdPersonCppCharacter::FinishHumanPositionUC6(const TCHAR* Reason,bool bContact)
{
    using namespace SoccerTurnFramePredictionUC55;
    auto& H=HumanPositionUC6;
    if (!H.bActive) return;
    ObserveHumanPositionUC6();
    if (!H.bActive) return;
    H.bActive=false;
    if (!GetWorld()) return;
    const float Elapsed=FMath::Max(0.f,GetWorld()->GetTimeSeconds()-HumanTurnStartTime34);
    const FVector Actual=GetActorLocation();
    const FVector Delta=Actual-H.Origin;
    const float Along=FVector::DotProduct(Delta,H.Incoming);
    const float Lateral=FVector::DotProduct(Delta,FVector::CrossProduct(FVector::UpVector,H.Incoming));
    const float Continuous=SoccerTurnPhysics341::BrakeDistance(H.Initial,Elapsed,H.Brake,H.bStrong,H.Reference);
    const float Uniform=HumanDistanceUC6(H.Initial,Elapsed,H.Brake,H.bStrong,H.Reference,H.Model,false);
    const float Variable=HumanDistanceUC6(H.Initial,Elapsed,H.Brake,H.bStrong,H.Reference,H.Model,true);
    const float MarkerDistance=HumanDistanceUC6(H.Initial,H.MarkerFrame,H.Brake,H.bStrong,H.Reference,H.Model,true);
    UAnimInstance* AnimUC6=HumanTurnAnim34.Get();
    UAnimMontage* MontageUC6=HumanTurnMontage34.Get();
    const float Pose=AnimUC6 && MontageUC6?AnimUC6->Montage_GetPosition(MontageUC6):-1.f;
    const float PhaseOffset=Pose>=0.f?(Pose-H.ArmPose)/H.Rate-Elapsed:0.f;
    const auto Error=[&](float Distance){return FVector::Dist2D(Actual,H.Origin+H.Incoming*Distance);};
    SOCCER_TRACE_EVENT83(this,H.Turn,H.Instance,bContact?TEXT("HUMAN_UC6_CONTACT"):TEXT("HUMAN_UC6_CANCEL"),
        FString::Printf(TEXT("reason=%s elapsedS=%.6f poseS=%.6f phaseOffsetS=%.6f actual=%s alongCm=%.6f lateralCm=%.6f continuousCm=%.6f continuousError=%.6f uniformCm=%.6f uniformError=%.6f variableCm=%.6f variableError=%.6f nominalError=%.6f markerFrameError=%.6f replayCm=%.6f replayError=%.6f replayValid=%d firstObservedS=%.6f samples=%d limited=%d consecutive=%d deficitCm=%.6f suspect=%d sameFrameShiftCm=%.6f"),
            Reason,Elapsed,Pose,PhaseOffset,*Actual.ToString(),Along,Lateral,Continuous,Error(Continuous),
            Uniform,Error(Uniform),Variable,Error(Variable),Error(H.NominalDistance),Error(MarkerDistance),
            H.Replay,H.bReplayValid?Error(H.Replay):-1.f,H.bReplayValid?1:0,H.FirstObserved,
            H.Progress.Samples,H.Progress.Limited,H.Progress.MaxConsecutive,H.Progress.MaxCumulativeDeficit,
            H.bReplayValid && H.Progress.IsSuspect()?1:0,FVector::Dist2D(Actual,H.LastObserved)));
    if (H.bCollisionAuditUC63)
        TraceHumanCollisionSummaryUC63(Reason,bContact,Elapsed,Error(Uniform),H.bReplayValid?Error(H.Replay):-1.f);
}
#endif

bool AThirdPersonCppCharacter::UpdateHumanTurnMovement341(bool bStrong)
{
    if (!bHumanTurnPhysicsActive341 || bStrong != bHumanTurnStrong34) return false;
    UCharacterMovementComponent* Move = GetCharacterMovement();
    if (!Move || !GetWorld()) return true;
    const float Elapsed = FMath::Max(0.f, GetWorld()->GetTimeSeconds() - HumanTurnStartTime34);
    const float Initial = bStrong ? ActiveStrongRunDribbleTurnInitialSpeed : ActiveNormalRunDribbleTurnInitialSpeed;
    const float Resume = bStrong ? ActiveStrongRunDribbleTurnResumeSpeed : ActiveNormalRunDribbleTurnResumeSpeed;
    const float Total = bStrong ? ActiveStrongRunDribbleTurnDuration : ActiveNormalRunDribbleTurnDuration;
    const float Brake = SoccerTurnPhysics341::BrakeDuration(
        bStrong ? StrongRunDribbleTurnZeroSpeedTime : NormalRunDribbleTurnZeroSpeedTime, HumanTurnExpectedHit341, bSyncHumanTurnBrakeToContact3431053852);
    const float BrakeReference3431053852=bSyncHumanTurnBrakeToContact3431053852?
        SoccerTurnPhysics341::BrakeDuration(bStrong ? StrongRunDribbleTurnZeroSpeedTime : NormalRunDribbleTurnZeroSpeedTime,HumanTurnExpectedHit341):0.f;
#if WITH_EDITOR && WITH_EDITORONLY_DATA
    ObserveHumanPositionUC6();
#endif
    const float CommandedSpeed3431053852 = SoccerTurnMovement34310534::Apply(*this, bStrong, bHumanTurnContactSucceeded341,
        Initial, Resume, Elapsed, Brake, Total, HumanTurnHitElapsed341,
        bStrong ? ActiveStrongRunDribbleTurnInitialDirection : ActiveNormalRunDribbleTurnInitialDirection,
        bStrong ? ActiveStrongRunDribbleTurnDirection : ActiveNormalRunDribbleTurnDirection, BrakeReference3431053852);
#if WITH_EDITOR && WITH_EDITORONLY_DATA
    if (HumanPositionUC6.bActive)
        HumanPositionUC6.LastCommand=CommandedSpeed3431053852;
#endif
    if (bHumanTurnContactSucceeded341 && !bHumanTurnResumeLogged3431053852 &&
        Elapsed > HumanTurnHitElapsed341 && CommandedSpeed3431053852 > 0.f)
    {
        bHumanTurnResumeLogged3431053852 = true;
        if (bLogHumanTurnContactNotify34)
            UE_LOG(LogTemp, Display, TEXT("[HumanTurn3431053852] RESUME id=%u dt=%.1f p=%.0f"),
                HumanTurnId34, (Elapsed-HumanTurnHitElapsed341)*1000.f, CommandedSpeed3431053852);
    }
    return true;
}

// Human turn contact: reuse the bot montage marker, while preserving human movement.
float AThirdPersonCppCharacter::ResolveHumanTurnImpactDelay34(UAnimMontage* Montage,
    bool bStrong, bool& bOutNotify, float& OutMarkerTime) const
{
    return UAnimNotify_SoccerTurnContact34::ResolveImpactDelay(Montage,
        bUseHumanTurnContactNotify34, bStrong ? StrongRunDribbleTurnImpactDelay : NormalRunDribbleTurnImpactDelay,
        bOutNotify, OutMarkerTime);
}

void AThirdPersonCppCharacter::CaptureHumanTurnPlan3422(UAnimMontage* Montage,
    bool bStrong, float Marker, float Rate, float ImpactDelay, const FVector& Direction)
{
#if WITH_EDITOR && WITH_EDITORONLY_DATA
    if (!bLogHumanTurnPlanner3422 || !bHumanTurnPhysicsActive341 || !IsValid(ControlledBall) ||
        !IsValid(Montage) || !GetWorld()) return;
    SoccerTurnPlanner3422::FInput Input;
    Input.Actor = GetActorTransform();
    Input.Velocity = bStrong
        ? ActiveStrongRunDribbleTurnInitialDirection * ActiveStrongRunDribbleTurnInitialSpeed
        : ActiveNormalRunDribbleTurnInitialDirection * ActiveNormalRunDribbleTurnInitialSpeed;
    Input.Direction = Direction.GetSafeNormal2D();
    Input.AuthoredHit = ImpactDelay;
    Input.AuthoredDuration = FMath::Max(.05f, Montage->GetPlayLength())/Montage->RateScale;
    Input.Brake = bStrong ? StrongRunDribbleTurnZeroSpeedTime : NormalRunDribbleTurnZeroSpeedTime;
    Input.bSyncBrakeToContact3431053852 = bSyncHumanTurnBrakeToContact3431053852;
    Input.QuickTime = bStrong ? StrongRunDribbleTurnQuickRotationDuration : NormalRunDribbleTurnQuickRotationDuration;
    Input.QuickDegrees = bStrong ? StrongRunDribbleTurnQuickRotationDegrees : NormalRunDribbleTurnQuickRotationDegrees;
    Input.Agility = GetPlayerProfileAgilityTurnDurationMultiplier();
    Input.Frame = FMath::Clamp(GetWorld()->GetDeltaSeconds(), .0f, .10f);
    Input.Rate = Rate;
    Input.MaxRate = bUseHumanKickMontagePhysicalTiming ? FMath::Clamp(HumanTurnMaxPlayRate341, 1.f,
        FMath::Max(1.f, HumanKickMontageMaximumPhysicalPlayRate)) : 1.f;
    Input.ContactDistance = ControlledBall->GetBallRadiusCm() + FMath::Clamp(HumanTurnPlannerFootExtra3422,0.f,20.f);
    Input.bStrong = bStrong;
    const bool bCaptured34221 = SoccerTurnPlanner3422::Capture(HumanTurnPlan3422, this, GetMesh(), Montage, Marker,
        ControlledBall, HumanTurnId34, Input);
    if (bCaptured34221 && bLogHumanTurnBallTrace34221)
    {
        const TCHAR* Intent34221 = TEXT("DRIB");
        if (bActiveHumanTurnShouldKickToTarget343104)
            Intent34221 = ActiveHumanTurnKickMode343104 == ESoccerPendingKickMode::KickAndFollow
                ? TEXT("AUTO") : ((bActiveHumanTurnUsesChargedTrajectory343104 ||
                    IsPlayerProfileShotTarget(ActiveHumanTurnKickTarget343104)) ? TEXT("SHOT") : TEXT("KICK"));
        ControlledBall->BeginTurnBallTrace34221(this, HumanTurnId34, Intent34221,
            HumanTurnStartTime34, HumanTurnExpectedHit341, HumanTurnPlan3422.Samples);
    }
#endif
}

void AThirdPersonCppCharacter::FinishUC432RejectedTurn()
{
    if (UC432EarlyRecoveryTurn==0 || UC432EarlyRecoveryTurn!=HumanTurnId34 || bHumanTurnAborting34) return;
    UC432EarlyRecoveryTurn=0;
    // Stop only the exact montage instance belonging to the consumed contact.
    if (IsHumanTurnInstanceLive34())
        HumanTurnAnim34->Montage_Stop(.08f,HumanTurnMontage34.Get());
    SOCCER_TRACE_EVENT83(this,HumanTurnId34,HumanTurnInstance34,TEXT("HUMAN_UC432_RECOVERY_FINISH"),
        FString::Printf(TEXT("queued=%d elapsedS=%.3f"),bAutoPassRetryQueued34392?1:0,GetWorld()->GetTimeSeconds()-HumanTurnStartTime34));
}

void AThirdPersonCppCharacter::ResetHumanTurnContact34()
{
#if WITH_EDITOR && WITH_EDITORONLY_DATA
    FinishHumanPositionUC6(TEXT("RESET"),false);
    // A commit snapshot for the NEXT turn survives ArmHumanTurnContact34's reset.
    if (HumanCommitUC61.bValid && HumanCommitUC61.Turn==HumanTurnId34)
        TraceHumanCommitCancelUC61(TEXT("RESET"));
#endif
    UC432EarlyRecoveryTurn=0;
    SoccerTurnMovement34310534::RestoreRotation(*this,bUC4RotationOwned,
        bUC4OldOrient,bUC4OldDesired,bUC4OldControllerYaw);
    if (ASoccerBall* TraceBall34221 = HumanTurnBall34.Get())
        TraceBall34221->EndTurnBallTrace34221(this, HumanTurnId34, TEXT("RESET"));
    HumanTurnPlan3422 = SoccerTurnPlanner3422::FSnapshot();
    bHumanTurnPhysicsActive341 = false;
    bHumanTurnContactSucceeded341 = false;
    bHumanTurnResumeLogged3431053852 = false;
    HumanTurnExpectedHit341 = 0.f;
    HumanTurnHitElapsed341 = 0.f;
    bHumanTurnNotifyMode34 = false;
    bHumanTurnStrong34 = false;
    bHumanTurnFromNotify34 = false;
    bHumanTurnAborting34 = false;
    HumanTurnInstance34 = INDEX_NONE;
    HumanTurnMarker34 = -1.f;
    HumanTurnMontage34.Reset();
    HumanTurnAnim34.Reset();
    HumanTurnBall34.Reset();
}

void AThirdPersonCppCharacter::ArmHumanTurnContact34(UAnimMontage* Montage, bool bStrong,
    bool bNotify, float MarkerTime, float PlayRate)
{
    ResetHumanTurnContact34();
    ++HumanTurnId34;
    bHumanTurnStrong34 = bStrong;
    bHumanTurnNotifyMode34 = bNotify;
    bHumanTurnPhysicsActive341 = bNotify && bUseHumanTurnPhysics341;
    HumanTurnMarker34 = MarkerTime;
    HumanTurnStartTime34 = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f;
    HumanTurnMontage34 = Montage;
    HumanTurnBall34 = ControlledBall;
    UAnimInstance* Anim = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr;
    HumanTurnAnim34 = Anim;
    if (IsValid(Anim) && IsValid(Montage))
        if (FAnimMontageInstance* Instance = Anim->GetActiveInstanceForMontage(Montage))
            HumanTurnInstance34 = Instance->GetInstanceID();
    if (bHumanTurnPhysicsActive341 && CanUseHumanStrictTurn343105385() && IsHumanTurnInstanceLive34())
        SoccerTurnMovement34310534::AcquireRotation(*this,bUC4RotationOwned,
            bUC4OldOrient,bUC4OldDesired,bUC4OldControllerYaw);
    SOCCER_TRACE_EVENT83(this,HumanTurnId34,HumanTurnInstance34,TEXT("HUMAN_ARM"),FString::Printf(TEXT("montage=%s strong=%d notify=%d markerS=%.6f rate=%.6f"),*GetNameSafe(Montage),bStrong?1:0,bNotify?1:0,MarkerTime,PlayRate));
    SOCCER_TRACE_EVENT83(this,HumanTurnId34,HumanTurnInstance34,TEXT("HUMAN_TURN_CONTEXT"),FString::Printf(TEXT("chain=%u mode=%d target=%s velocity=%s"),ChainedAutoPassSequence3439,static_cast<int32>(ActiveHumanTurnKickMode343104),*ActiveHumanTurnKickTarget343104.ToString(),*GetVelocity().ToString()));
    if (bLogHumanTurnContactNotify34)
    {
        UE_LOG(LogTemp, Display, TEXT("[HumanTurn34] START id=%u fast=%d via=%s"),
            HumanTurnId34, bStrong ? 1 : 0, bNotify ? TEXT("NOTIFY") : TEXT("LEGACY"));
        UE_LOG(LogTemp, Display, TEXT("[HumanTurn34] MONT id=%u %s"), HumanTurnId34, *GetNameSafe(Montage));
        UE_LOG(LogTemp, Display, TEXT("[HumanTurn34] MARK id=%u ms=%.1f rate=%.2f inst=%d"),
            HumanTurnId34, MarkerTime * 1000.f, PlayRate, HumanTurnInstance34);
        UE_LOG(LogTemp, Display, TEXT("[HumanTurn34] SPEED id=%u p=%.1f"), HumanTurnId34, GetVelocity().Size2D());
    }
}

bool AThirdPersonCppCharacter::IsHumanTurnInstanceLive34() const
{
    UAnimInstance* Anim = HumanTurnAnim34.Get();
    UAnimMontage* Montage = HumanTurnMontage34.Get();
    if (!GetMesh() || !IsValid(Anim) || GetMesh()->GetAnimInstance() != Anim ||
        !IsValid(Montage) || HumanTurnInstance34 == INDEX_NONE) return false;
    FAnimMontageInstance* Instance = Anim->GetActiveInstanceForMontage(Montage);
    return Instance && Instance->GetInstanceID() == HumanTurnInstance34 && Anim->Montage_IsPlaying(Montage);
}

void AThirdPersonCppCharacter::LogHumanTurnResult34(const TCHAR* Result) const
{
    SOCCER_TRACE_EVENT83(this,HumanTurnId34,HumanTurnInstance34,TEXT("HUMAN_RESULT"),FString(Result));
    if (bLogHumanTurnContactNotify34)
        UE_LOG(LogTemp, Display, TEXT("[HumanTurn34] RESULT id=%u %s"), HumanTurnId34, Result);
}

void AThirdPersonCppCharacter::CancelHumanTurnContact34(const TCHAR* Reason)
{
    bool& bHandled = bHumanTurnStrong34 ? bActiveStrongRunDribbleTurnHasImpactedBall : bActiveNormalRunDribbleTurnHasImpactedBall;
    bool& bMissed = bHumanTurnStrong34 ? bActiveStrongRunDribbleTurnPhysicalContactMissed : bActiveNormalRunDribbleTurnPhysicalContactMissed;
    if (bHandled) return;
#if WITH_EDITOR && WITH_EDITORONLY_DATA
    FinishHumanPositionUC6(Reason,false);
    TraceHumanCommitCancelUC61(Reason);
#endif
    bHandled = true;
    bMissed = true;
    SOCCER_TRACE_EVENT83(this,HumanTurnId34,HumanTurnInstance34,TEXT("HUMAN_CANCEL"),FString(Reason));
    if (ASoccerBall* TraceBall34221 = HumanTurnBall34.Get())
        TraceBall34221->EndTurnBallTrace34221(this, HumanTurnId34, Reason);
    GetWorldTimerManager().ClearTimer(bHumanTurnStrong34 ? StrongRunDribbleTurnImpactTimerHandle : NormalRunDribbleTurnImpactTimerHandle);
    if (bLogHumanTurnContactNotify34)
        UE_LOG(LogTemp, Display, TEXT("[HumanTurn34] CANCEL id=%u why=%s"), HumanTurnId34, Reason);
}

void AThirdPersonCppCharacter::AbortHumanTurnContact34()
{
    // Existing legacy actions keep their old behavior. For notify-driven actions,
    // consume the pending contact and clear the finish timer before another action starts.
    if (!bHumanTurnNotifyMode34 || bHumanTurnAborting34) return;
    bHumanTurnAborting34 = true;
    CancelHumanTurnContact34(TEXT("CONTROL_EXIT"));
    if (bHumanTurnStrong34) FinishStrongRunDribbleTurnAnimation();
    else FinishNormalRunDribbleTurnAnimation();
}

bool AThirdPersonCppCharacter::GuardHumanTurnImpact34(bool bStrong)
{
    if (!bHumanTurnNotifyMode34) return true;
    if (bStrong != bHumanTurnStrong34) return false;
    if (bStrong ? bActiveStrongRunDribbleTurnHasImpactedBall : bActiveNormalRunDribbleTurnHasImpactedBall) return false;
    // With UC1 no notify-driven turn may kick through an unsynchronized timer.
    if (!bHumanTurnFromNotify34 && UAnimNotify_SoccerTurnContact34::IsDeferredContactEnabledUC1())
    {
        CancelHumanTurnContact34(TEXT("UC1_NO_NOTIFY"));
        return false;
    }
    const TCHAR* Reason = nullptr;
    if (SoccerControlState != ESoccerPlayerControlState::DribbleTurning ||
        (!HasHumanLogicalBallControl() && !(bActiveHumanTurnShouldKickToTarget343104 && HasActiveHumanBallClaim())))
        Reason = TEXT("LOST_CONTROL");
    else if (!IsValid(ControlledBall) || ControlledBall != HumanTurnBall34.Get()) Reason = TEXT("BALL_CHANGED");
    else if (IsTackleActive() || IsTackleFallReactionActive() || IsAerialActionQueuedOrPlaying()) Reason = TEXT("ACTION");
    else if (!IsHumanBallActionAllowedNow()) Reason = TEXT("RULE");
    else if (IsValid(MatchManager) && (MatchManager->GetSoccerBall() != ControlledBall ||
        MatchManager->GetMatchPlayState() != ESoccerMatchPlayState::Playing ||
        !MatchManager->IsMatchPeriodGameplayActive() || MatchManager->IsHalfTimeFieldTransitionActive() ||
        MatchManager->IsOffsideRestartActive() || MatchManager->IsPenaltyKickRestartActive() ||
        MatchManager->IsGoalLineRestartActive() || MatchManager->IsThrowInRestartActive() ||
        !MatchManager->CanCharacterTouchBallNow(this))) Reason = TEXT("RULE");
    else if (IsValid(MatchManager) && IsValid(MatchManager->GetPossessingCharacter()) &&
        MatchManager->GetPossessingCharacter() != this) Reason = TEXT("OTHER_OWNER");
    if (!Reason)
        if (auto* Rondo = ASoccerRondoGameMode::Find(this))
            if (!Rondo->CanHumanClaim(this)) Reason = TEXT("RONDO_RULE");
    if (!Reason && !IsHumanTurnInstanceLive34()) Reason = TEXT("NO_LIVE_MONTAGE");
    // A backup must not strike before the marker or after the animation has stopped.
    if (!Reason && !bHumanTurnFromNotify34)
    {
        UAnimInstance* Anim = HumanTurnAnim34.Get();
        UAnimMontage* Montage = HumanTurnMontage34.Get();
        const float Position = Anim->Montage_GetPosition(Montage);
        const float RecentFrame = GetWorld() ? GetWorld()->GetDeltaSeconds() : 0.f;
        const float Margin = FMath::Clamp(RecentFrame, 0.025f, 0.060f) *
            FMath::Max(1.f, Anim->Montage_GetPlayRate(Montage) * Montage->RateScale);
        if (Position + 0.001f < HumanTurnMarker34 || Position > HumanTurnMarker34 + Margin)
            Reason = TEXT("BACKUP_OUTSIDE_MARKER");
    }
    if (Reason)
    {
        CancelHumanTurnContact34(Reason);
        return false;
    }
    GetWorldTimerManager().ClearTimer(bStrong ? StrongRunDribbleTurnImpactTimerHandle : NormalRunDribbleTurnImpactTimerHandle);
#if WITH_EDITOR && WITH_EDITORONLY_DATA
    FinishHumanPositionUC6(TEXT("NATIVE_NOTIFY"),true);
    TraceHumanContactUC61();
#endif
    // Close before any contact validation/impulse: no kick is part of this prediction window.
    ControlledBall->EndTurnBallTrace34221(this, HumanTurnId34, TEXT("IMPACT"));
#if WITH_EDITOR && WITH_EDITORONLY_DATA
    if (bHumanTurnPhysicsActive341 && GetWorld())
    {
        const float E=FMath::Max(0.f,GetWorld()->GetTimeSeconds()-HumanTurnStartTime34);
        const float Start=bStrong?StrongRunDribbleTurnActorStartRotation.Yaw:NormalRunDribbleTurnActorStartRotation.Yaw;
        const float Target=bStrong?StrongRunDribbleTurnActorTargetRotation.Yaw:NormalRunDribbleTurnActorTargetRotation.Yaw;
        const float Total=bStrong?StrongRunDribbleTurnActorRotationCurrentDuration:NormalRunDribbleTurnActorRotationCurrentDuration;
        const float Quick=bStrong?StrongRunDribbleTurnQuickRotationDuration:NormalRunDribbleTurnQuickRotationDuration;
        const float Degrees=bStrong?StrongRunDribbleTurnQuickRotationDegrees:NormalRunDribbleTurnQuickRotationDegrees;
        const float Expected=Start+SoccerTurnPhysics341::TurnYawDelta(FMath::FindDeltaAngleDegrees(Start,Target),E,Total,Quick,Degrees);
        SOCCER_TRACE_EVENT83(this,HumanTurnId34,HumanTurnInstance34,TEXT("UC4_ROTATION_IMPACT"),
            FString::Printf(TEXT("elapsedS=%.6f expectedYaw=%.6f actualYaw=%.6f errorDeg=%.6f owned=%d"),
                E,Expected,GetActorRotation().Yaw,FMath::Abs(FMath::FindDeltaAngleDegrees(Expected,GetActorRotation().Yaw)),bUC4RotationOwned?1:0));
    }
    if (bLogHumanTurnPlanner3422 && GetWorld())
        SoccerTurnPlanner3422::ReportImpact(HumanTurnPlan3422, this, ControlledBall, HumanTurnId34,
            GetWorld()->GetTimeSeconds() - HumanTurnStartTime34, bHumanTurnFromNotify34);
    if (bLogHumanTurnGeometry3421 && bHumanTurnFromNotify34)
        SoccerTurnGeometry3421::ReportImpact(this, GetMesh(), HumanTurnMontage34.Get(),
            HumanTurnMarker34, HumanTurnId34, ControlledBall->GetActorLocation());
#endif
    if (bLogHumanTurnContactNotify34)
    {
        const float Elapsed = GetWorld() ? GetWorld()->GetTimeSeconds() - HumanTurnStartTime34 : 0.f;
        UE_LOG(LogTemp, Display, TEXT("[HumanTurn34] HIT id=%u via=%s ms=%.1f"), HumanTurnId34,
            bHumanTurnFromNotify34 ? TEXT("NOTIFY") : TEXT("BACKUP"), Elapsed * 1000.f);
        UE_LOG(LogTemp, Display, TEXT("[HumanTurn34] GEO id=%u d=%.1f b=%.1f"), HumanTurnId34,
            FVector::Dist2D(GetActorLocation(), ControlledBall->GetActorLocation()), ControlledBall->GetBallPhysicsVelocity().Size2D());
        USkeletalMeshComponent* Mesh34 = GetMesh();
        float Left = -1.f, Right = -1.f;
        if (Mesh34)
        {
            const FVector BallLocation = ControlledBall->GetActorLocation();
            const FName LeftPrimary(TEXT("LeftFoot")), RightPrimary(TEXT("RightFoot"));
            const FName LeftBone = Mesh34->GetBoneIndex(LeftPrimary) != INDEX_NONE ? LeftPrimary : FName(TEXT("foot_l"));
            const FName RightBone = Mesh34->GetBoneIndex(RightPrimary) != INDEX_NONE ? RightPrimary : FName(TEXT("foot_r"));
            if (Mesh34->GetBoneIndex(LeftBone) != INDEX_NONE) Left = FVector::Dist(Mesh34->GetBoneLocation(LeftBone), BallLocation);
            if (Mesh34->GetBoneIndex(RightBone) != INDEX_NONE) Right = FVector::Dist(Mesh34->GetBoneLocation(RightBone), BallLocation);
        }
        UE_LOG(LogTemp, Display, TEXT("[HumanTurn34] FOOT id=%u l=%.1f r=%.1f"), HumanTurnId34, Left, Right);
        if (bHumanTurnPhysicsActive341)
        {
            const FVector Dir = (bStrong ? ActiveStrongRunDribbleTurnDirection : ActiveNormalRunDribbleTurnDirection).GetSafeNormal2D();
            const FVector Rel = ControlledBall->GetActorLocation() - GetActorLocation();
            const float Height = Rel.Z + (GetCapsuleComponent() ? GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 0.f);
            UE_LOG(LogTemp, Display, TEXT("[HumanTurn341] POS id=%u f=%.1f l=%.1f h=%.1f"), HumanTurnId34,
                FVector::DotProduct(Rel, Dir), FVector::DotProduct(Rel, FVector::CrossProduct(FVector::UpVector, Dir)), Height);
            UE_LOG(LogTemp, Display, TEXT("[HumanTurn341] TIME id=%u late=%.1f pos=%.1f p=%.1f"), HumanTurnId34,
                (Elapsed-HumanTurnExpectedHit341)*1000.f, HumanTurnAnim34->Montage_GetPosition(HumanTurnMontage34.Get())*1000.f,
                GetVelocity().Size2D());
            const float Brake3431053852 = SoccerTurnPhysics341::BrakeDuration(
                bStrong ? StrongRunDribbleTurnZeroSpeedTime : NormalRunDribbleTurnZeroSpeedTime,
                HumanTurnExpectedHit341, bSyncHumanTurnBrakeToContact3431053852);
            UE_LOG(LogTemp, Display, TEXT("[HumanTurn3431053852] HOLD id=%u ms=%.1f"), HumanTurnId34,
                FMath::Max(0.f, Elapsed-Brake3431053852)*1000.f);
        }
    }
    return true;
}

// Diagnostic only: read the next actor tick after the Notify, without forcing
// bone refresh or using the diagnostic to authorize a strike. Reproject the
// original ball position through the actor transform to isolate local pose.
void AThirdPersonCppCharacter::ReportPostNotifyPose34310538524()
{
#if WITH_EDITOR && WITH_EDITORONLY_DATA
    if (PoseProbeTime34310538524<0.f || !GetWorld() ||
        GetWorld()->GetTimeSeconds()<=PoseProbeTime34310538524) return;
    const float Dt=GetWorld()->GetTimeSeconds()-PoseProbeTime34310538524;
    PoseProbeTime34310538524=-1.f;
    USkeletalMeshComponent* PoseProbeMesh=GetMesh();
    UAnimInstance* Anim=PoseProbeMesh?PoseProbeMesh->GetAnimInstance():nullptr;
    UAnimMontage* Montage=PoseProbeMontage34310538524.Get();
    PoseProbeMontage34310538524.Reset();
    if (!bLogHumanStrictTurn343105385 || Dt>.15f || PoseProbeTurn34310538524!=HumanTurnId34 ||
        !IsValid(Anim) || !IsValid(Montage) || !IsHumanTurnInstanceLive34() ||
        HumanTurnMontage34.Get()!=Montage || !Anim->Montage_IsPlaying(Montage)) return;
    const FTransform Actor=GetActorTransform();
    const FVector RefBall=Actor.TransformPosition(PoseProbeLocalBall34310538524);
    const float Position=Anim->Montage_GetPosition(Montage);
    float D[2]={-1.f,-1.f};
    for (int32 Side=0;Side<2;++Side)
    {
        FName Foot(Side==0?TEXT("LeftFoot"):TEXT("RightFoot"));
        FName Toe(Side==0?TEXT("LeftToeBase"):TEXT("RightToeBase"));
        if (PoseProbeMesh->GetBoneIndex(Foot)==INDEX_NONE) Foot=FName(Side==0?TEXT("foot_l"):TEXT("foot_r"));
        if (PoseProbeMesh->GetBoneIndex(Toe)==INDEX_NONE) Toe=FName(Side==0?TEXT("ball_l"):TEXT("ball_r"));
        if (PoseProbeMesh->GetBoneIndex(Foot)!=INDEX_NONE && PoseProbeMesh->GetBoneIndex(Toe)!=INDEX_NONE)
            D[Side]=SoccerTurnPlanner3422::SegmentDistance(RefBall,PoseProbeMesh->GetBoneLocation(Foot),PoseProbeMesh->GetBoneLocation(Toe));
    }
    UE_LOG(LogTemp,Display,TEXT("[HumanFirst34310538524] POSE_NEXT turn=%u dt=%.0f pos=%.0f"),
        PoseProbeTurn34310538524,Dt*1000.f,Position*1000.f);
    UE_LOG(LogTemp,Display,TEXT("[HumanFirst34310538524] POSE_CMP turn=%u l=%.1f>%.1f r=%.1f>%.1f"),
        PoseProbeTurn34310538524,PoseProbeLeft34310538524,D[0],PoseProbeRight34310538524,D[1]);
    FVector Feet[4];
    if (SoccerTurnGeometry3421::SampleContactLocal(this,PoseProbeMesh,Montage,Position,Feet))
        UE_LOG(LogTemp,Display,TEXT("[HumanFirst34310538524] POSE_RAW turn=%u l=%.1f r=%.1f"),
            PoseProbeTurn34310538524,
            SoccerTurnPlanner3422::SegmentDistance(RefBall,Actor.TransformPosition(Feet[0]),Actor.TransformPosition(Feet[1])),
            SoccerTurnPlanner3422::SegmentDistance(RefBall,Actor.TransformPosition(Feet[2]),Actor.TransformPosition(Feet[3])));
#endif
}

void AThirdPersonCppCharacter::HandleHumanTurnContactNotify34(USkeletalMeshComponent* NotifyMesh,
    UAnimMontage* NotifyMontage, int32 NotifyInstanceId, bool bDeferredUC1, bool bPoseReadyUC1)
{
    if (!bHumanTurnNotifyMode34) return;
    const TCHAR* Drop = nullptr;
    if (bHumanTurnStrong34 ? bActiveStrongRunDribbleTurnHasImpactedBall : bActiveNormalRunDribbleTurnHasImpactedBall) Drop = TEXT("HANDLED");
    else if (NotifyMesh != GetMesh() || NotifyMontage != HumanTurnMontage34.Get()) Drop = TEXT("ASSET");
    else if (NotifyInstanceId == INDEX_NONE || NotifyInstanceId != HumanTurnInstance34) Drop = TEXT("INSTANCE");
    else if (!(bDeferredUC1 && !bPoseReadyUC1) && !IsHumanTurnInstanceLive34()) Drop = TEXT("NOT_PLAYING");
    if (Drop)
    {
        SOCCER_TRACE_EVENT83(this,HumanTurnId34,NotifyInstanceId,TEXT("HUMAN_NOTIFY_DROP"),FString(Drop));
        if (bLogHumanTurnContactNotify34)
            UE_LOG(LogTemp, Display, TEXT("[HumanTurn34] DROP id=%u why=%s"), HumanTurnId34, Drop);
        return;
    }
    if (bDeferredUC1 && !bPoseReadyUC1)
    {
        CancelHumanTurnContact34(TEXT("UC1_POSE_UNAVAILABLE"));
        return;
    }
    if (!bDeferredUC1 && UAnimNotify_SoccerTurnContact34::IsDeferredContactEnabledUC1())
    {
        if (!UAnimNotify_SoccerTurnContact34::QueueContactUC1(NotifyMesh, NotifyMontage, NotifyInstanceId))
        {
            CancelHumanTurnContact34(TEXT("UC1_QUEUE_FAILED"));
            return;
        }
        GetWorldTimerManager().ClearTimer(bHumanTurnStrong34 ? StrongRunDribbleTurnImpactTimerHandle : NormalRunDribbleTurnImpactTimerHandle);
        SOCCER_TRACE_EVENT83(this,HumanTurnId34,NotifyInstanceId,TEXT("UC1_QUEUE"),FString::Printf(TEXT("positionS=%.6f"),HumanTurnAnim34->Montage_GetPosition(NotifyMontage)));
        return;
    }
    if (bLogHumanTurnContactNotify34)
        UE_LOG(LogTemp, Display, TEXT("[HumanTurn34] NOTIFY id=%u inst=%d"), HumanTurnId34, NotifyInstanceId);
    bHumanTurnFromNotify34 = true;
    if (bHumanTurnStrong34) PerformStrongRunDribbleTurnImpact();
    else PerformNormalRunDribbleTurnImpact();
    bHumanTurnFromNotify34 = false;
}

UAnimMontage* AThirdPersonCppCharacter::SelectStrongRunDribbleTurnMontageForDirection(
	const FVector& DesiredDirection,
	float& OutAngleDegrees
) const
{
	OutAngleDegrees = 0.0f;

	FVector CurrentDirection = CurrentDribbleDirection;
	if ((SoccerControlState == ESoccerPlayerControlState::ChasingBall ||
        (SoccerControlState == ESoccerPlayerControlState::PossessingBall && UseUC432TurnPlanning())) &&
		PendingKickMode == ESoccerPendingKickMode::KickAndFollow &&
		!GetVelocity().IsNearlyZero())
	{
		// Use the actual approach direction, not a stale dribble heading.
		CurrentDirection = GetVelocity();
	}
	CurrentDirection.Z = 0.0f;
	CurrentDirection = CurrentDirection.GetSafeNormal();

	if (CurrentDirection.IsNearlyZero())
	{
		CurrentDirection = GetActorForwardVector();
		CurrentDirection.Z = 0.0f;
		CurrentDirection = CurrentDirection.GetSafeNormal();
	}

	FVector NewDirection = DesiredDirection;
	NewDirection.Z = 0.0f;
	NewDirection = NewDirection.GetSafeNormal();

	if (CurrentDirection.IsNearlyZero() || NewDirection.IsNearlyZero())
	{
		return nullptr;
	}

	const float Dot = FMath::Clamp(
		FVector::DotProduct(CurrentDirection, NewDirection),
		-1.0f,
		1.0f
	);

	OutAngleDegrees = FMath::RadiansToDegrees(FMath::Acos(Dot));

	if (OutAngleDegrees < StrongRunDribbleTurnMinAngleDegrees)
	{
		return nullptr;
	}

	const float CrossZ =
		FVector::CrossProduct(CurrentDirection, NewDirection).Z;

	// Si al probar queda invertido izquierda/derecha,
	// cambiamos este signo.
	const bool bTurnRight = CrossZ > 0.0f;

	const bool bHardTurn =
		OutAngleDegrees >= StrongRunDribbleTurnHardAngleDegrees;

	if (bHardTurn)
	{
		return bTurnRight
			? StrongRunDribbleTurnRightOver90Montage
			: StrongRunDribbleTurnLeftOver90Montage;
	}

	return bTurnRight
		? StrongRunDribbleTurnRight45To90Montage
		: StrongRunDribbleTurnLeft45To90Montage;
}

bool AThirdPersonCppCharacter::TryStartStrongRunDribbleTurnForDirection(
	const FVector& DesiredDirection
)
{
	if (ControlledBall == nullptr)
	{
		return false;
	}

	if (SoccerControlState != ESoccerPlayerControlState::PossessingBall)
	{
		return false;
	}

	const float PlayerSpeed2D = GetVelocity().Size2D();

	if (PlayerSpeed2D < StrongRunDribbleTurnMinPlayerSpeed)
	{
		return false;
	}

	FVector SafeDesiredDirection = DesiredDirection;
	SafeDesiredDirection.Z = 0.0f;
	SafeDesiredDirection = SafeDesiredDirection.GetSafeNormal();

	if (SafeDesiredDirection.IsNearlyZero())
	{
		return false;
	}

	float TurnAngleDegrees = 0.0f;

	UAnimMontage* TurnMontage = SelectStrongRunDribbleTurnMontageForDirection(
		SafeDesiredDirection,
		TurnAngleDegrees
	);

	if (TurnMontage == nullptr)
	{
		return false;
	}

    bool bMarker34 = false;
    float MarkerTime34 = -1.f;
    const float ImpactDelay34 = ResolveHumanTurnImpactDelay34(TurnMontage, true, bMarker34, MarkerTime34);

	float PhysicalMontagePlayRate =
		BuildHumanKickMontagePhysicalPlayRate(
			ControlledBall,
			ImpactDelay34,
			false
		);

    if (bMarker34 && bUseHumanTurnPhysics341)
        PhysicalMontagePlayRate = ChooseHumanTurnRate341(ControlledBall, SafeDesiredDirection, TurnMontage, true, ImpactDelay34);

    const bool bUC432Plan=UseUC432TurnPlanning();
    if (bUC432Plan && (!bMarker34 || !FindUC432DribbleRate(TurnMontage,MarkerTime34,ImpactDelay34,SafeDesiredDirection,true,PhysicalMontagePlayRate)))
    {
        StartHumanDribbleReposition(SafeDesiredDirection,ControlledBall->GetActorLocation(),TEXT("UC432_DRIB_NO_PLAN"));
        return true;
    }
	if (
		!bUC432Plan && bUseHumanKickMontagePhysicalTiming &&
		!CanHumanDribbleTurnMaintainContactAtImpact(
			ControlledBall,
			SafeDesiredDirection,
			TurnMontage,
			true,
			ImpactDelay34,
			PhysicalMontagePlayRate
		)
	)
	{
		const float FastestPhysicalPlayRate = (bMarker34 && bUseHumanTurnPhysics341)
            ? FMath::Clamp(HumanTurnMaxPlayRate341, 1.f, FMath::Max(1.f, HumanKickMontageMaximumPhysicalPlayRate))
            : FMath::Max(1.f, HumanKickMontageMaximumPhysicalPlayRate);

		if (CanHumanDribbleTurnMaintainContactAtImpact(
			ControlledBall,
			SafeDesiredDirection,
			TurnMontage,
			true,
			ImpactDelay34,
			FastestPhysicalPlayRate
		))
		{
			PhysicalMontagePlayRate = FastestPhysicalPlayRate;
		}
		else
		{
            if (bLogHumanTurnContactNotify34)
            {
                UE_LOG(LogTemp, Display, TEXT("[HumanTurn34] PRECHECK reject=%s p=%.1f"),
                    TEXT("StrongTurnPredictedContactLoss"), PlayerSpeed2D);
                UE_LOG(LogTemp, Display, TEXT("[HumanTurn34] CANDIDATE %s hit=%.1f"),
                    *GetNameSafe(TurnMontage), ImpactDelay34 * 1000.f);
            }
			StartHumanDribbleReposition(
				SafeDesiredDirection,
				ControlledBall->GetActorLocation(),
				TEXT("StrongTurnPredictedContactLoss")
			);
			return true;
		}
	}

	const float TouchSpeedToUse = GetBasePhysicalDribbleTouchSpeed34391(PlayerSpeed2D);

	StartStrongRunDribbleTurn(
		SafeDesiredDirection,
		TurnMontage,
		TouchSpeedToUse,
		DribbleTouchUpwardSpeed,
		false,
		FVector::ZeroVector,
		ESoccerPendingKickMode::None,
		0.0f,
		false,
		PhysicalMontagePlayRate
	);

	return true;
}

void AThirdPersonCppCharacter::StartStrongRunDribbleTurn(
	const FVector& DesiredDirection,
	UAnimMontage* TurnMontage,
	float TouchSpeed,
	float UpwardSpeed,
	bool bShouldKickToTargetAfterTurn,
	const FVector& KickTarget,
	ESoccerPendingKickMode KickMode,
	float KickHorizontalSpeed,
	bool bUsesChargedTrajectory,
	float MinimumPhysicalMontagePlayRate
)
{
	if (ControlledBall == nullptr || TurnMontage == nullptr)
	{
		return;
	}

	FVector SafeDesiredDirection = DesiredDirection;
	SafeDesiredDirection.Z = 0.0f;
	SafeDesiredDirection = SafeDesiredDirection.GetSafeNormal();

	if (SafeDesiredDirection.IsNearlyZero())
	{
		return;
	}

    AbortHumanTurnContact34();
    bool bMarker34 = false;
    float MarkerTime34 = -1.f;
    const float ImpactDelay34 = ResolveHumanTurnImpactDelay34(TurnMontage, true, bMarker34, MarkerTime34);
    if (bMarker34)
    {
        // A legacy turn interrupted earlier may still have an opposite-mode timer.
        GetWorldTimerManager().ClearTimer(NormalRunDribbleTurnImpactTimerHandle);
        GetWorldTimerManager().ClearTimer(NormalRunDribbleTurnFinishTimerHandle);
        ActiveNormalRunDribbleTurnDuration = 0.f;
        ActiveNormalRunDribbleTurnElapsedTime = 0.f;
        bIsNormalRunDribbleTurnActorRotating = false;
    }
	ClearHumanDribbleRepositionState();

	ActiveStrongRunDribbleTurnDirection = SafeDesiredDirection;
	ActiveStrongRunDribbleTurnTouchSpeed = TouchSpeed;
	ActiveStrongRunDribbleTurnUpwardSpeed = UpwardSpeed;
	ActiveStrongRunDribbleTurnResumeSpeed = FastRunSpeed;

	bActiveStrongRunDribbleTurnHasImpactedBall = false;
	bActiveStrongRunDribbleTurnPhysicalContactMissed = false;

	bActiveHumanTurnShouldKickToTarget343104 =
		bShouldKickToTargetAfterTurn;

	ActiveHumanTurnKickTarget343104 = KickTarget;
	ActiveHumanTurnKickMode343104 = KickMode;
	ActiveHumanTurnKickHorizontalSpeed343104 = KickHorizontalSpeed;
	bActiveHumanTurnUsesChargedTrajectory343104 =
		bUsesChargedTrajectory;

	bHumanPhysicalActionRetainsLogicalPossession =
		SoccerControlState == ESoccerPlayerControlState::PossessingBall;
	SoccerControlState = ESoccerPlayerControlState::DribbleTurning;
	LogHumanPossessionDebugEvent(
		TEXT("ACTION_START"),
		bShouldKickToTargetAfterTurn
			? TEXT("StrongTurnBeforeKick")
			: TEXT("StrongDribbleTurn"),
		SafeDesiredDirection
	);

	const FVector CurrentVelocity = GetVelocity();
	ActiveStrongRunDribbleTurnInitialSpeed = CurrentVelocity.Size2D();

	ActiveStrongRunDribbleTurnInitialDirection = CurrentVelocity;
	ActiveStrongRunDribbleTurnInitialDirection.Z = 0.0f;
	ActiveStrongRunDribbleTurnInitialDirection =
		ActiveStrongRunDribbleTurnInitialDirection.GetSafeNormal();

	if (ActiveStrongRunDribbleTurnInitialDirection.IsNearlyZero())
	{
		ActiveStrongRunDribbleTurnInitialDirection = GetActorForwardVector();
		ActiveStrongRunDribbleTurnInitialDirection.Z = 0.0f;
		ActiveStrongRunDribbleTurnInitialDirection =
			ActiveStrongRunDribbleTurnInitialDirection.GetSafeNormal();
	}

	const float StrongTurnDot = FMath::Clamp(
		FVector::DotProduct(
			ActiveStrongRunDribbleTurnInitialDirection,
			SafeDesiredDirection
		),
		-1.0f,
		1.0f
	);
	const float StrongTurnAngleDegrees = FMath::RadiansToDegrees(
		FMath::Acos(StrongTurnDot)
	);
	ActiveStrongRunDribbleTurnResumeSpeed = FastRunSpeed *
		GetPlayerProfileBalanceTurnSpeedRetention(StrongTurnAngleDegrees);

	// The live ball is never attached or repositioned for a turn montage.
	ControlledBall->SetPossessed(false);
	const float AuthoredMontageLength = FMath::Max(
		0.05f,
		TurnMontage->GetPlayLength()
	);
	const float TurnMontagePlayRate = (bMarker34 && bUseHumanTurnPhysics341)
        ? FMath::Clamp(MinimumPhysicalMontagePlayRate, 1.f, FMath::Clamp(HumanTurnMaxPlayRate341, 1.f,
            FMath::Max(1.f, HumanKickMontageMaximumPhysicalPlayRate)))
        : FMath::Clamp(
		FMath::Max(
			BuildHumanKickMontagePhysicalPlayRate(
				ControlledBall,
				ImpactDelay34,
				false
			),
			MinimumPhysicalMontagePlayRate
		),
		1.0f,
		FMath::Max(1.0f, HumanKickMontageMaximumPhysicalPlayRate)
	);
	const float MontagePlayResult = PlayAnimMontage(
		TurnMontage,
		TurnMontagePlayRate
	);
	const float MontageDuration =
		AuthoredMontageLength / (FMath::Max(1.0f, TurnMontagePlayRate) *
            (bMarker34 ? TurnMontage->RateScale : 1.f));

    ArmHumanTurnContact34(TurnMontage, true, bMarker34, MarkerTime34, TurnMontagePlayRate);
    if (bMarker34 && MontagePlayResult > 0.f)
        UAnimNotify_SoccerTurnContact34::CoordinateTurnBlendInUC2(GetMesh(), TurnMontage,
            HumanTurnInstance34, HumanTurnId34, MarkerTime34, MontagePlayResult);

	ActiveStrongRunDribbleTurnDuration = MontageDuration;
	ActiveStrongRunDribbleTurnElapsedTime = 0.0f;

	if (MontagePlayResult <= 0.0f)
	{
        if (bMarker34) CancelHumanTurnContact34(TEXT("PLAY_FAILED"));
        else PerformStrongRunDribbleTurnImpact();
		FinishStrongRunDribbleTurnAnimation();
		return;
	}

	const float BaseActorRotationDuration = FMath::Max(
		StrongRunDribbleTurnQuickRotationDuration,
		MontageDuration
	);
	const float ActorRotationDuration = FMath::Max(
		0.01f,
		BaseActorRotationDuration * GetPlayerProfileAgilityTurnDurationMultiplier()
	);

	StartStrongRunDribbleTurnActorRotation(
		SafeDesiredDirection,
		ActorRotationDuration
	);

	GetWorldTimerManager().ClearTimer(StrongRunDribbleTurnImpactTimerHandle);
	GetWorldTimerManager().ClearTimer(StrongRunDribbleTurnFinishTimerHandle);

	const float SafeImpactDelay = FMath::Clamp(
		ImpactDelay34 /
			FMath::Max(1.0f, TurnMontagePlayRate),
		0.0f,
		MontageDuration
	);

#if WITH_EDITOR && WITH_EDITORONLY_DATA
    if (bShouldKickToTargetAfterTurn && KickMode!=ESoccerPendingKickMode::KickAndFollow &&
        IsValid(ControlledBall) && (bUsesChargedTrajectory || IsPlayerProfileShotTarget(KickTarget)))
        ControlledBall->ArmShotUC68(this,TEXT("HUMAN_TURN"),KickTarget,KickHorizontalSpeed,SafeImpactDelay);
#endif
    if (bHumanTurnPhysicsActive341)
    {
        HumanTurnExpectedHit341 = SafeImpactDelay;
#if WITH_EDITOR && WITH_EDITORONLY_DATA
        ArmHumanPositionUC6();
#endif
        if (bLogHumanTurnContactNotify34)
        {
            const float ConfiguredBrake3431053852 = bHumanTurnStrong34 ? StrongRunDribbleTurnZeroSpeedTime : NormalRunDribbleTurnZeroSpeedTime;
            const float ActualBrake3431053852 = SoccerTurnPhysics341::BrakeDuration(ConfiguredBrake3431053852,
                SafeImpactDelay, bSyncHumanTurnBrakeToContact3431053852);
            UE_LOG(LogTemp, Display, TEXT("[HumanTurn341] BRAKE id=%u ms=%.1f"), HumanTurnId34, ActualBrake3431053852*1000.f);
            UE_LOG(LogTemp, Display, TEXT("[HumanTurn3431053852] SYNC id=%u on=%d old=%.0f hit=%.0f"), HumanTurnId34,
                bSyncHumanTurnBrakeToContact3431053852?1:0,
                SoccerTurnPhysics341::BrakeDuration(ConfiguredBrake3431053852,SafeImpactDelay)*1000.f, SafeImpactDelay*1000.f);
        }
    }
    if (bMarker34)
        CaptureHumanTurnPlan3422(TurnMontage, true, MarkerTime34, TurnMontagePlayRate, ImpactDelay34, SafeDesiredDirection);
    const float ImpactTimerDelay34 = bMarker34
        ? SafeImpactDelay + FMath::Clamp(GetWorld()->GetDeltaSeconds(), 0.025f, 0.3334f)
        : SafeImpactDelay;
    if (bLogHumanTurnContactNotify34)
        UE_LOG(LogTemp, Display, TEXT("[HumanTurn34] PLAN id=%u hit=%.1f timer=%.1f"),
            HumanTurnId34, SafeImpactDelay * 1000.f, ImpactTimerDelay34 * 1000.f);
	GetWorldTimerManager().SetTimer(
		StrongRunDribbleTurnImpactTimerHandle,
		this,
		&AThirdPersonCppCharacter::PerformStrongRunDribbleTurnImpact,
		ImpactTimerDelay34,
		false
	);

	GetWorldTimerManager().SetTimer(
		StrongRunDribbleTurnFinishTimerHandle,
		this,
		&AThirdPersonCppCharacter::FinishStrongRunDribbleTurnAnimation,
		MontageDuration + StrongRunDribbleTurnFinishExtraDelay,
		false
	);
}

void AThirdPersonCppCharacter::ClearHumanTurnTarget343104()
{
    bActiveHumanTurnShouldKickToTarget343104=false;
    ActiveHumanTurnKickTarget343104=FVector::ZeroVector;
    ActiveHumanTurnKickMode343104=ESoccerPendingKickMode::None;
    ActiveHumanTurnKickHorizontalSpeed343104=0.f;
    bActiveHumanTurnUsesChargedTrajectory343104=false;
}

void AThirdPersonCppCharacter::ApplyHumanTurnTargetImpact343104(const FVector& SafeDirection, bool bStrong)
{
    bool& bMissed=bStrong?bActiveStrongRunDribbleTurnPhysicalContactMissed:bActiveNormalRunDribbleTurnPhysicalContactMissed;

    const bool bStrictImpact385=CanUseHumanStrictTurn343105385() && bHumanTurnPhysicsActive341 &&
        ActiveHumanTurnKickMode343104==ESoccerPendingKickMode::KickAndFollow &&
        !bActiveHumanTurnUsesChargedTrajectory343104;
    const bool bUC12FinalImpact=IsUC11ReverseOrder(ActiveHumanTurnKickTarget343104) &&
        ActiveHumanTurnKickMode343104==ESoccerPendingKickMode::KickAndFollow;
    const FVector UC12Outgoing=bUC12FinalImpact?(ActiveHumanTurnKickTarget343104-ControlledBall->GetActorLocation()).GetSafeNormal2D():FVector::ZeroVector;
    const bool bUC12ImpactReady=!bUC12FinalImpact || (bStrictImpact385 && bLateralUsed3431053853 && bUC12PassedPoint &&
        !UC12Outgoing.IsNearlyZero() && FVector::DotProduct(ControlledBall->GetActorLocation()-GetActorLocation(),UC12Outgoing)>=0.f);
    const bool bContact385=bUC12ImpactReady && (!bStrictImpact385 || (bHumanTurnFromNotify34 &&
        IsBallWithinHumanFootPhysicalContact(ControlledBall) && CheckHumanFootGeometry3433(TEXT("TURN_CONTACT385"),true)));
    if (bUC12FinalImpact && !bUC12ImpactReady)
        SOCCER_TRACE_EVENT83(this,HumanTurnId34,HumanTurnInstance34,TEXT("HUMAN_ORDER_UC12_FINAL_REJECT"),FString(TEXT("route=TURN reason=OUTGOING_SIDE_OR_CONTEXT")));
    if (bStrictImpact385)
        SOCCER_TRACE_EVENT83(this,HumanTurnId34,HumanTurnInstance34,TEXT("HUMAN_STRICT_CONTACT"),FString::Printf(TEXT("accepted=%d fromNotify=%d"),bContact385?1:0,bHumanTurnFromNotify34?1:0));
    if (bStrictImpact385 && bLogHumanStrictTurn343105385)
    {
        float Left385=-1.f, Right385=-1.f;
        if (IsValid(LocomotionContact34223))
            LocomotionContact34223->ReadLiveFootDistances3433(ControlledBall,Left385,Right385);
        UE_LOG(LogTemp,Display,TEXT("[HumanPhysical343105385] LIVE turn=%u ok=%d l=%.1f r=%.1f"),
            HumanTurnId34,bContact385?1:0,Left385,Right385);
#if WITH_EDITOR && WITH_EDITORONLY_DATA
        if (bHumanTurnFromNotify34 && GetWorld() && IsValid(ControlledBall) && HumanTurnMontage34.IsValid())
        {
            PoseProbeTurn34310538524=HumanTurnId34;
            PoseProbeTime34310538524=GetWorld()->GetTimeSeconds();
            PoseProbeLocalBall34310538524=GetActorTransform().InverseTransformPosition(ControlledBall->GetActorLocation());
            PoseProbeMontage34310538524=HumanTurnMontage34;
            PoseProbeLeft34310538524=Left385;
            PoseProbeRight34310538524=Right385;
        }
        if (FirstReversePredictedTurn34310538522==HumanTurnId34 && FirstReversePredictedFoot34310538522>=0.f)
        {
            UE_LOG(LogTemp,Display,TEXT("[HumanFirst34310538522] CMP turn=%u plan=%.1f live=%.1f"),
                HumanTurnId34,FirstReversePredictedFoot34310538522,
                Left385>=0.f && Right385>=0.f?FMath::Min(Left385,Right385):FMath::Max(Left385,Right385));
            const auto& Snapshot=HumanTurnPlan3422;
            if (Snapshot.bValid && Snapshot.Id==HumanTurnId34 && Snapshot.Ball.Get()==ControlledBall && GetWorld())
            {
                const auto& Input=Snapshot.Input;
                const auto& Base=Snapshot.Baseline;
                const float Elapsed=GetWorld()->GetTimeSeconds()-HumanTurnStartTime34;
                FVector PredBall;
                if (SoccerTurnPlanner3422::SampleBall(Snapshot.Samples,Elapsed,PredBall))
                {
                    const FVector PredActor=SoccerTurnPlanner3422::PredictPlayer(Input,Base,Elapsed);
                    const float PredYaw=SoccerTurnPlanner3422::PredictYaw(Input,Base,Elapsed);
                    const FVector ActualBall=ControlledBall->GetActorLocation();
                    const FTransform RealPose=GetActorTransform();
                    const FTransform PredPose(FRotator(0.f,PredYaw,0.f),PredActor,Input.Actor.GetScale3D());
                    UE_LOG(LogTemp,Display,TEXT("[HumanFirst34310538522] ERR turn=%u p=%.1f b=%.1f yaw=%.1f"),HumanTurnId34,
                        FVector::Dist(PredActor,GetActorLocation()),FVector::Dist(PredBall,ActualBall),
                        FMath::Abs(FMath::FindDeltaAngleDegrees(PredYaw,GetActorRotation().Yaw)));
                    for (int32 Side=0;Side<2;++Side)
                    {
                        const float Pred=SoccerTurnPlanner3422::SegmentDistance(PredBall,
                            PredPose.TransformPosition(Input.Feet[2*Side]),PredPose.TransformPosition(Input.Feet[2*Side+1]));
                        const float Authored=SoccerTurnPlanner3422::SegmentDistance(ActualBall,
                            RealPose.TransformPosition(Input.Feet[2*Side]),RealPose.TransformPosition(Input.Feet[2*Side+1]));
                        UE_LOG(LogTemp,Display,TEXT("[HumanFirst34310538522] FOOT turn=%u s=%d pred=%.1f raw=%.1f live=%.1f"),
                            HumanTurnId34,Side,Pred,Authored,Side==0?Left385:Right385);
                    }
                    UE_LOG(LogTemp,Display,TEXT("[HumanFirst34310538522] TIME turn=%u hit=%.0f live=%.0f rate=%.2f"),
                        HumanTurnId34,Base.Hit*1000.f,Elapsed*1000.f,Input.Rate);
                    // Observe actual blend weight and nearby unblended poses.
                    // Never refresh the mesh recursively from a branching-point
                    // Notify and never use these samples to authorize a kick.
                    UAnimInstance* Anim23=HumanTurnAnim34.Get();
                    UAnimMontage* Montage23=HumanTurnMontage34.Get();
                    if (IsValid(Anim23) && IsValid(Montage23) && GetMesh())
                    {
                        const FAnimMontageInstance* Instance23=Anim23->GetActiveInstanceForMontage(Montage23);
                        const float Pos23=Anim23->Montage_GetPosition(Montage23);
                        const float Rate23=Anim23->Montage_GetPlayRate(Montage23)*Montage23->RateScale;
                        const float Weight23=Instance23?Instance23->GetWeight():-1.f;
                        UE_LOG(LogTemp,Display,TEXT("[HumanFirst34310538523] POSE turn=%u w=%.2f pos=%.0f mark=%.0f"),
                            HumanTurnId34,Weight23,Pos23*1000.f,HumanTurnMarker34*1000.f);
                        const float Delta23=FMath::Clamp(GetWorld()->GetDeltaSeconds(),.008f,.08f)*FMath::Abs(Rate23);
                        for (int32 K=-2;K<=1;++K)
                        {
                            const float Sample23=FMath::Clamp(Pos23+K*.5f*Delta23,0.f,FMath::Max(0.f,Montage23->GetPlayLength()-.001f));
                            FVector Feet23[4];
                            if (!SoccerTurnGeometry3421::SampleContactLocal(this,GetMesh(),Montage23,Sample23,Feet23)) continue;
                            const float Left23=SoccerTurnPlanner3422::SegmentDistance(ActualBall,RealPose.TransformPosition(Feet23[0]),RealPose.TransformPosition(Feet23[1]));
                            const float Right23=SoccerTurnPlanner3422::SegmentDistance(ActualBall,RealPose.TransformPosition(Feet23[2]),RealPose.TransformPosition(Feet23[3]));
                            UE_LOG(LogTemp,Display,TEXT("[HumanFirst34310538523] SAMPLE turn=%u k=%d ms=%.0f l=%.1f r=%.1f"),
                                HumanTurnId34,K,Sample23*1000.f,Left23,Right23);
                        }
                    }
                }
                else UE_LOG(LogTemp,Display,TEXT("[HumanFirst34310538522] SKIP turn=%u why=PATH"),HumanTurnId34);
            }
            else UE_LOG(LogTemp,Display,TEXT("[HumanFirst34310538522] SKIP turn=%u why=SNAPSHOT"),HumanTurnId34);
            FirstReversePredictedFoot34310538522=-1.f;
        }
#endif
    }
    if (!bContact385)
    {
        // Never use a rejected physical contact as permission for the old
        // target kick. Preserve the click until the montage finishes; the
        // existing bounded recovery owns the next attempt, with no fake touch.
        bMissed=true;
        if (bLogHumanStrictTurn343105385)
        {
            UE_LOG(LogTemp,Display,TEXT("[HumanPhysical343105385] BLOCK turn=%u why=FOOT_OR_NOTIFY"),HumanTurnId34);
        }
        LogHumanTurnResult34(TEXT("TURN_FOOT385"));
        if (QueueAutoPassRecovery34392(TEXT("TURN_FOOT385"))) return;
        ClearHumanTurnTarget343104();
        ReleaseHumanPhysicalPossession(false,TEXT("TURN_FOOT385"));
        return;
    }
	if (!bHumanTurnPhysicsActive341 && !TryRegisterHumanKickTouchForRules())
	{
		bMissed = true;
		bActiveHumanTurnShouldKickToTarget343104 = false;
		ActiveHumanTurnKickMode343104 = ESoccerPendingKickMode::None;
		LogHumanTurnResult34(TEXT("StrongTurnKickRejectedByMatchRules"));
    ReleaseHumanPhysicalPossession(
			false,
			TEXT("StrongTurnKickRejectedByMatchRules")
		);
		return;
	}
	FVector ExecutedKickTarget = ActiveHumanTurnKickTarget343104;
	float ExecutedKickHorizontalSpeed =
		ActiveHumanTurnKickHorizontalSpeed343104;

	if (ActiveHumanTurnKickMode343104 == ESoccerPendingKickMode::KickAndFollow)
	{
		ExecutedKickTarget = GetProfileAdjustedAutoPassTarget(
			ControlledBall->GetActorLocation(),
			ExecutedKickTarget
		);
		ExecutedKickHorizontalSpeed = GetProfileAdjustedDribbleTouchSpeed(
			ExecutedKickHorizontalSpeed,
			true
		);
		// Keep the unadjusted click target until the physical launch is accepted.
	}
	else
	{
		const bool bProfileShot =
			bActiveHumanTurnUsesChargedTrajectory343104 ||
			IsPlayerProfileShotTarget(ExecutedKickTarget);

		ExecutedKickTarget = GetProfileAdjustedTechnicalKickTarget(
			ControlledBall->GetActorLocation(),
			ExecutedKickTarget,
			bProfileShot
		);
		ExecutedKickHorizontalSpeed = GetProfileAdjustedTechnicalKickSpeed(
			ExecutedKickHorizontalSpeed,
			bProfileShot
		);
	}

    const float RollingInput384=PlanHumanTurnRolling343105384(ActiveHumanTurnKickTarget343104,ExecutedKickTarget,
        ActiveHumanTurnKickHorizontalSpeed343104,ExecutedKickHorizontalSpeed,bStrong);
    ASoccerBall* TurnBall384=ControlledBall;
    const uint32 TurnSerial384=TurnBall384->GetTargetKickLaunchSerial();
    const int32 TurnRevision384=TurnBall384->GetTrajectoryRevision();
    const FVector TurnBallPosition384=TurnBall384->GetActorLocation();
    const FVector TurnTarget384=ActiveHumanTurnKickTarget343104;
    const uint32 TurnId384=HumanTurnId34;
    const FVector RollingDirection384=(ExecutedKickTarget-TurnBallPosition384).GetSafeNormal2D();
    if (bHumanTurnPhysicsActive341)
    {
        const bool bBlocked = RollingInput384>0.f
            ? TurnBall384->WouldDribbleTouchCrossOwnBody341(this,RollingDirection384,RollingInput384,0.f)
            : bActiveHumanTurnUsesChargedTrajectory343104
            ? ControlledBall->WouldChargedKickCrossOwnBody341(this, ExecutedKickTarget, ExecutedKickHorizontalSpeed)
            : ControlledBall->WouldTargetKickCrossOwnBody22(this, ExecutedKickTarget, ExecutedKickHorizontalSpeed,
                TargetKickMinTravelTime, TargetKickMaxTravelTime);
        if (UseUC433TurnExitPlanning() && bStrictImpact385)
        {
            const FVector RelUC433=TurnBallPosition384-GetActorLocation();
            SOCCER_TRACE_EVENT83(this,HumanTurnId34,HumanTurnInstance34,TEXT("HUMAN_UC433_EXIT_IMPACT"),
                FString::Printf(TEXT("blocked=%d route=%s distance=%.3f outwardDot=%.4f ball=%s player=%s target=%s"),
                    bBlocked?1:0,RollingInput384>0.f?TEXT("ROLL"):TEXT("TARGET"),RelUC433.Size2D(),
                    FVector::DotProduct(RelUC433.GetSafeNormal2D(),RollingDirection384),
                    *TurnBallPosition384.ToString(),*GetActorLocation().ToString(),*ExecutedKickTarget.ToString()));
        }
        if (bBlocked || !TryRegisterHumanKickTouchForRules())
        {
            bMissed = true;
            LogHumanTurnResult34(bBlocked ? TEXT("SELF_PATH") : TEXT("RULE"));
            if (bBlocked && ActiveHumanTurnKickMode343104 == ESoccerPendingKickMode::KickAndFollow &&
                QueueAutoPassRecovery34392(TEXT("TURN_SELF_PATH"))) return;
            bActiveHumanTurnShouldKickToTarget343104 = false;
            ActiveHumanTurnKickMode343104 = ESoccerPendingKickMode::None;
            ReleaseHumanPhysicalPossession(false, TEXT("HumanTurnKickRejected341"));
            return;
        }
    }
    if ((RollingInput384>0.f || bStrictImpact385) && (!CanUseHumanTwoPhase343105384() || !IsValid(TurnBall384) || ControlledBall!=TurnBall384 ||
        !bHumanTurnPhysicsActive341 || !bActiveHumanTurnShouldKickToTarget343104 ||
        HumanTurnId34!=TurnId384 || FVector::DistSquared2D(ActiveHumanTurnKickTarget343104,TurnTarget384)>1.f ||
        ActiveHumanTurnKickMode343104!=ESoccerPendingKickMode::KickAndFollow ||
        TurnBall384->GetTargetKickLaunchSerial()!=TurnSerial384 || TurnBall384->GetTrajectoryRevision()!=TurnRevision384 ||
        FVector::DistSquared(TurnBallPosition384,TurnBall384->GetActorLocation())>1.f ||
        !IsBallWithinHumanFootPhysicalContact(TurnBall384) ||
        !CheckHumanFootGeometry3433(TEXT("TURN_ROLL_COMMIT384"),true)))
    {
        bMissed=true;
        LogHumanTurnResult34(RollingInput384>0.f?TEXT("ROLL_CONTEXT_CHANGED"):TEXT("TURN_CONTEXT385"));
        bActiveHumanTurnShouldKickToTarget343104=false;
        ActiveHumanTurnKickMode343104=ESoccerPendingKickMode::None;
        ReleaseHumanPhysicalPossession(false,TEXT("HumanTurnRollingContext384"));
        return;
    }
	if (!bUseAutoPassDestination34393 && ActiveHumanTurnKickMode343104 == ESoccerPendingKickMode::KickAndFollow)
		ActiveHumanTurnKickTarget343104 = ExecutedKickTarget;
    if (RollingInput384>0.f)
    {
        bool bSent384=false;
        {
            const FSoccerHumanKickScope34222 HumanKickScope34222(this,TurnBall384,TEXT("AUTO"),
                bStrong?TEXT("TURN_STRONG"):TEXT("TURN_NORMAL"),GetHumanFootImpactMaxDistance3432(),SelectedMovementSpeed);
            bSent384=TurnBall384->KickRollingAutoPass34310538(RollingDirection384,RollingInput384);
        }
        if (!bSent384 || TurnBall384->GetTargetKickLaunchSerial()==TurnSerial384)
        {
            bMissed=true;
            LogHumanTurnResult34(TEXT("ROLL_NO_LAUNCH"));
            if (QueueAutoPassRecovery34392(TEXT("TURN_ROLL_NO_LAUNCH"))) return;
            bActiveHumanTurnShouldKickToTarget343104=false;
            ActiveHumanTurnKickMode343104=ESoccerPendingKickMode::None;
            ReleaseHumanPhysicalPossession(false,TEXT("HumanTurnRollingFailed384"));
            return;
        }
        if (bLogHumanTwoPhasePrediction343105384)
        {
            UE_LOG(LogTemp,Display,TEXT("[HumanModel343105384] KICK turn=%u serial=%u b=%.0f"),HumanTurnId34,
                TurnBall384->GetTargetKickLaunchSerial(),TurnBall384->GetBallPhysicsVelocity().Size2D());
            TurnBall384->BeginRollingCalibration343105381(this,HumanTurnId34,ActiveHumanTurnKickTarget343104);
        }
    }
	else if (bActiveHumanTurnUsesChargedTrajectory343104)
	{
		ASoccerRondoGameMode::Report(this, ControlledBall, ERondoContact::Kick, ControlledBall->GetActorLocation());
		{
			const FSoccerHumanKickScope34222 HumanKickScope34222(this, ControlledBall,
				ActiveHumanTurnKickMode343104 == ESoccerPendingKickMode::KickAndFollow ? TEXT("AUTO") : ((bActiveHumanTurnUsesChargedTrajectory343104 || IsPlayerProfileShotTarget(ExecutedKickTarget)) ? TEXT("SHOT") : TEXT("PASS")),
				bStrong ? TEXT("TURN_STRONG") : TEXT("TURN_NORMAL"), GetHumanFootImpactMaxDistance3432(), SelectedMovementSpeed);
#if WITH_EDITOR && WITH_EDITORONLY_DATA
            ControlledBall->TurnSourceUC68(this,bHumanTurnFromNotify34);
#endif
			ControlledBall->ChargedKickToTarget(
				ExecutedKickTarget,
				ExecutedKickHorizontalSpeed
			);
		}
	}
	else
	{
		ASoccerRondoGameMode::Report(this, ControlledBall, ERondoContact::Kick, ControlledBall->GetActorLocation());
		{
			const FSoccerHumanKickScope34222 HumanKickScope34222(this, ControlledBall,
				ActiveHumanTurnKickMode343104 == ESoccerPendingKickMode::KickAndFollow ? TEXT("AUTO") : ((bActiveHumanTurnUsesChargedTrajectory343104 || IsPlayerProfileShotTarget(ExecutedKickTarget)) ? TEXT("SHOT") : TEXT("PASS")),
				bStrong ? TEXT("TURN_STRONG") : TEXT("TURN_NORMAL"), GetHumanFootImpactMaxDistance3432(), SelectedMovementSpeed);
#if WITH_EDITOR && WITH_EDITORONLY_DATA
            ControlledBall->TurnSourceUC68(this,bHumanTurnFromNotify34);
#endif
			ControlledBall->KickToTarget(
				ExecutedKickTarget,
				ExecutedKickHorizontalSpeed,
				TargetKickMinTravelTime,
				TargetKickMaxTravelTime
			);
		}
	}
    if (IsUC11ReverseOrder(TurnTarget384) && bLateralUsed3431053853)
    {
        SOCCER_TRACE_EVENT83(this,HumanTurnId34,HumanTurnInstance34,TEXT("HUMAN_ORDER_UC12_FINAL_KICK"),
            FString::Printf(TEXT("route=TURN launched=%d speed=%.3f prepTravel=%.3f target=%s"),
                TurnBall384->GetTargetKickLaunchSerial()!=TurnSerial384?1:0,TurnBall384->GetBallPhysicsVelocity().Size2D(),UC11MaxPrepTravel,*TurnTarget384.ToString()));
    }
    MarkHumanTurnSucceeded341();
    LogHumanTurnResult34(TEXT("AUTO_OK"));
	LogHumanPossessionDebugEvent(
		TEXT("KICK_APPLIED"),
		bStrong ? TEXT("StrongTurnKickImpact") : TEXT("NormalTurnKickImpact"),
		SafeDirection
	);
	bHumanPhysicalActionRetainsLogicalPossession = false;

	if (
		ActiveHumanTurnKickMode343104 !=
			ESoccerPendingKickMode::KickAndFollow
		)
	{
		ClearHumanBallClaim();
	}

	LastKickTime = GetWorld()->GetTimeSeconds();
	if (IsValid(MatchManager))
	{
		MatchManager->ReleaseControlledBallPossession(this);
	}

	return;
}

void AThirdPersonCppCharacter::PerformStrongRunDribbleTurnImpact()
{
    if (!GuardHumanTurnImpact34(true)) return;
	if (ControlledBall == nullptr)
	{
		bActiveStrongRunDribbleTurnHasImpactedBall = true;
		bActiveStrongRunDribbleTurnPhysicalContactMissed = true;
		LogHumanTurnResult34(TEXT("StrongTurnBallMissingAtImpact"));
        ReleaseHumanPhysicalPossession(
			false,
			TEXT("StrongTurnBallMissingAtImpact")
		);
		return;
	}

	if (bActiveStrongRunDribbleTurnHasImpactedBall)
	{
		return;
	}

	bActiveStrongRunDribbleTurnHasImpactedBall = true;
	FVector SafeDirection = ActiveStrongRunDribbleTurnDirection;
	SafeDirection.Z = 0.0f;
	SafeDirection = SafeDirection.GetSafeNormal();

	if (SafeDirection.IsNearlyZero())
	{
		bActiveStrongRunDribbleTurnPhysicalContactMissed = true;
		LogHumanTurnResult34(TEXT("StrongTurnDirectionInvalidAtImpact"));
        ReleaseHumanPhysicalPossession(
			false,
			TEXT("StrongTurnDirectionInvalidAtImpact")
		);
		return;
	}

	if (!IsHumanTurnContactAllowed341(ControlledBall, SafeDirection))
	{
		bActiveStrongRunDribbleTurnPhysicalContactMissed = true;
		LogHumanTurnResult34(TEXT("StrongTurnDirectionalContactMiss"));
		if (bHumanTurnNotifyMode34 && bActiveHumanTurnShouldKickToTarget343104 &&
			ActiveHumanTurnKickMode343104 == ESoccerPendingKickMode::KickAndFollow &&
			QueueAutoPassRecovery34392(TEXT("TURN_CONTACT"))) return;
        ReleaseHumanPhysicalPossession(
			false,
			TEXT("StrongTurnDirectionalContactMiss")
		);
		return;
	}

    if (SoccerContactGeometryUC3::ShouldEnforceMatchTurn(this, ControlledBall) &&
        !CheckHumanFootGeometry3433(TEXT("UC3_TURN_STRONG"),true))
    {
        bActiveStrongRunDribbleTurnPhysicalContactMissed = true;
        LogHumanTurnResult34(TEXT("UC3_FOOT"));
        if (bHumanTurnNotifyMode34 && bActiveHumanTurnShouldKickToTarget343104 &&
            ActiveHumanTurnKickMode343104 == ESoccerPendingKickMode::KickAndFollow &&
            QueueAutoPassRecovery34392(TEXT("UC3_FOOT"))) return;
        ReleaseHumanPhysicalPossession(false,TEXT("UC3_FOOT"));
        return;
    }

	CurrentDribbleDirection = SafeDirection;
	DesiredDribbleDirection = SafeDirection;
	bHasDesiredDribbleDirection = true;

    if (bActiveHumanTurnShouldKickToTarget343104)
    {
        ApplyHumanTurnTargetImpact343104(SafeDirection,true);
        return;
    }

	FVector ExecutedTurnDirection = GetProfileAdjustedDribbleDirection(
		SafeDirection,
		false
	);
	if (ExecutedTurnDirection.IsNearlyZero())
	{
		ExecutedTurnDirection = SafeDirection;
	}

	const float ExecutedTurnTouchSpeed = GetProfileAdjustedDribbleTouchSpeed(
		ActiveStrongRunDribbleTurnTouchSpeed,
		false
	);

    if (bHumanTurnPhysicsActive341 && ControlledBall->WouldDribbleTouchCrossOwnBody341(this,
        ExecutedTurnDirection, ExecutedTurnTouchSpeed, ActiveStrongRunDribbleTurnUpwardSpeed))
    {
        bActiveStrongRunDribbleTurnPhysicalContactMissed = true;
        LogHumanTurnResult34(TEXT("SELF_PATH"));
        ReleaseHumanPhysicalPossession(false, TEXT("HumanTurnSelfPath341"));
        return;
    }
	CurrentDribbleDirection = ExecutedTurnDirection;
	DesiredDribbleDirection = ExecutedTurnDirection;

	ASoccerRondoGameMode::Report(this, ControlledBall, ERondoContact::Dribble, ControlledBall->GetActorLocation());
	{
		const FSoccerHumanKickScope34222 HumanKickScope34222(this, ControlledBall,
			TEXT("DRIB"),
			TEXT("TURN_STRONG"), GetHumanFootImpactMaxDistance3432(), SelectedMovementSpeed);
		ControlledBall->DribbleTouch(
			ExecutedTurnDirection,
			ExecutedTurnTouchSpeed,
			ActiveStrongRunDribbleTurnUpwardSpeed,
			false
		);
	}
    MarkHumanTurnSucceeded341();
    LogHumanTurnResult34(TEXT("DRIB_OK"));
	LogHumanPossessionDebugEvent(
		TEXT("TOUCH_APPLIED"),
		TEXT("StrongTurnDribbleImpulse"),
		ExecutedTurnDirection
	);
}

void AThirdPersonCppCharacter::FinishStrongRunDribbleTurnAnimation()
{
    if (bHumanTurnNotifyMode34 && bHumanTurnStrong34 != true) return;
    const bool bNotify34 = bHumanTurnNotifyMode34;
    const bool bSameBall34 = !bNotify34 || (IsValid(ControlledBall) && ControlledBall == HumanTurnBall34.Get());
    const bool bMayResume34 = !bNotify34 || (!bHumanTurnAborting34 &&
        SoccerControlState == ESoccerPlayerControlState::DribbleTurning);
    const bool bInterrupted34 = bNotify34 && (IsTackleActive() || IsTackleFallReactionActive() ||
        IsAerialActionQueuedOrPlaying());
    if (!bActiveStrongRunDribbleTurnHasImpactedBall)
    {
        if (bNotify34) CancelHumanTurnContact34(TEXT("FINISH_WITHOUT_CONTACT"));
        else PerformStrongRunDribbleTurnImpact();
    }
    // Never retry an expired notify or let an old finish resume another action.
    if (bNotify34)
    {
        GetWorldTimerManager().ClearTimer(StrongRunDribbleTurnImpactTimerHandle);
        GetWorldTimerManager().ClearTimer(StrongRunDribbleTurnFinishTimerHandle);
        FinishUC432RejectedTurn();
        ResetHumanTurnContact34();
    }

	const bool bShouldKickToTarget =
		bActiveHumanTurnShouldKickToTarget343104;

	const ESoccerPendingKickMode FinishedKickMode =
		ActiveHumanTurnKickMode343104;

	const FVector FinishedDirection = ActiveStrongRunDribbleTurnDirection;
	const float FinishedResumeSpeed = ActiveStrongRunDribbleTurnResumeSpeed;
	const FVector FinishedKickTarget = ActiveHumanTurnKickTarget343104;
	const bool bPhysicalContactMissed =
		bActiveStrongRunDribbleTurnPhysicalContactMissed;

	ActiveStrongRunDribbleTurnDirection = FVector::ZeroVector;
	ActiveStrongRunDribbleTurnTouchSpeed = 0.0f;
	ActiveStrongRunDribbleTurnUpwardSpeed = 0.0f;

	bActiveStrongRunDribbleTurnHasImpactedBall = false;
	bActiveStrongRunDribbleTurnPhysicalContactMissed = false;

	ClearHumanTurnTarget343104();
	ActiveStrongRunDribbleTurnResumeSpeed = 0.0f;
	ActiveStrongRunDribbleTurnDuration = 0.0f;
	ActiveStrongRunDribbleTurnElapsedTime = 0.0f;
	ActiveStrongRunDribbleTurnInitialSpeed = 0.0f;
	ActiveStrongRunDribbleTurnInitialDirection = FVector::ZeroVector;
	bIsStrongRunDribbleTurnActorRotating = false;
	StrongRunDribbleTurnActorRotationElapsedTime = 0.0f;
	StrongRunDribbleTurnActorRotationCurrentDuration = 0.0f;
	StrongRunDribbleTurnActorTotalYawDelta = 0.0f;

    if (!bMayResume34) return;
    if (bInterrupted34 || !bSameBall34)
    {
        if (IsValid(MatchManager) && MatchManager->GetPossessingCharacter() == this)
            MatchManager->ReleaseControlledBallPossession(this);
        EnterManualControl();
        return;
    }
    if (bNotify34 && !bShouldKickToTarget && IsValid(MatchManager) &&
        IsValid(MatchManager->GetPossessingCharacter()) && MatchManager->GetPossessingCharacter() != this)
    {
        EnterManualControl();
        return;
    }
	if (bPhysicalContactMissed)
	{
		if (bAutoPassRetryQueued34392 && bShouldKickToTarget && FinishedKickMode == ESoccerPendingKickMode::KickAndFollow &&
			AutoPassRetryBall34392.Get() == ControlledBall && BeginAutoPassRecovery34392(FinishedKickTarget, TEXT("TURN_FINISH"))) return;
        if (bNotify34 && IsValid(MatchManager) && MatchManager->GetPossessingCharacter() == this)
            MatchManager->ReleaseControlledBallPossession(this);
		EnterManualControl();
		return;
	}

	if (bShouldKickToTarget)
	{
		if (FinishedKickMode == ESoccerPendingKickMode::KickAndFollow)
		{
			StartAutoPassFollow(FinishedKickTarget);
		}
		else
		{
			EnterManualControl();
		}

		return;
	}

	ClearHumanBallClaim();
	SoccerControlState = ESoccerPlayerControlState::PossessingBall;
	bHumanPhysicalActionRetainsLogicalPossession = false;
	GetCharacterMovement()->MaxWalkSpeed = SelectedMovementSpeed;
	LogHumanPossessionDebugEvent(
		TEXT("CONTROL_RESUMED"),
		TEXT("StrongTurnCompleted"),
		FinishedDirection
	);

	ResumeDribbleMovementAfterTurn(FinishedDirection, FinishedResumeSpeed);
}

bool AThirdPersonCppCharacter::TryStartStrongRunDribbleTurnForPendingKick()
{
    if (IsUC11ReverseOrder(PendingKickTarget) || IsFirstReverseAutoPass34310538521()) return false;
	if (ControlledBall == nullptr)
	{
		return false;
	}

	// Por ahora lo aplicamos solamente al click izquierdo / autopase.
	if (PendingKickMode != ESoccerPendingKickMode::KickAndFollow)
	{
		return false;
	}

	if (
		SoccerControlState == ESoccerPlayerControlState::Kicking ||
		SoccerControlState == ESoccerPlayerControlState::DribbleTurning
		)
	{
		return false;
	}

	const float PlayerSpeed2D = GetVelocity().Size2D();

	if (!IsStrongAutoPassTurnSpeed34310538524(PlayerSpeed2D))
	{
		return false;
	}

	FVector DesiredKickDirection =
		PendingKickTarget - ControlledBall->GetActorLocation();

	DesiredKickDirection.Z = 0.0f;
	DesiredKickDirection = DesiredKickDirection.GetSafeNormal();

	if (DesiredKickDirection.IsNearlyZero())
	{
		return false;
	}

	float TurnAngleDegrees = 0.0f;

	UAnimMontage* TurnMontage =
		SelectStrongRunDribbleTurnMontageForDirection(
			DesiredKickDirection,
			TurnAngleDegrees
		);

	if (TurnMontage == nullptr)
	{
		return false;
	}

    bool bMarker34 = false;
    float MarkerTime34 = -1.f;
    const float ImpactDelay34 = ResolveHumanTurnImpactDelay34(TurnMontage, true, bMarker34, MarkerTime34);

    const bool bUC432Plan=UseUC432TurnPlanning();
    if (bUC432Plan || (bUseSelectedRunTurnFamily34310538524 && bUseFirstReverseTurnPreparation34310538521 &&
        bUseTurnPreparation343102 && bUsePreBrakeTurn34310 && bUseHumanTurnPhysics341 &&
        bUseHumanKickMontagePhysicalTiming && CanUseHumanStrictTurn343105385() &&
        TurnAngleDegrees>=StrongRunDribbleTurnHardAngleDegrees))
    {
#if WITH_EDITOR && WITH_EDITORONLY_DATA
        // UC4.3.2 applies the same prepared-contact gate to short turns as
        // well as hard turns. Never fall through to radial-only legacy start.
        if (bLogHumanStrictTurn343105385)
            UE_LOG(LogTemp,Display,TEXT("[HumanFirst34310538524] LEGACY_HARD ang=%.0f chain=%d p=%.0f"),
                TurnAngleDegrees,bIsAutoPassFollowActive?1:0,PlayerSpeed2D);
        if (SoccerControlState!=ESoccerPlayerControlState::ChasingBall)
        {
            EnterChasingBall();
            ActivateHumanBallClaim();
        }
        if (!bIsAutoPassFollowActive && (!bUC432Plan || TurnAngleDegrees>=StrongRunDribbleTurnHardAngleDegrees))
        {
            // A hard first contact that escaped the click/early classifier
            // is still the same pending order. Preserve it for live planning.
            bFirstReverseIntent34310538522=true;
            FirstReverseBall34310538522=ControlledBall;
            FirstReverseTarget34310538522=PendingKickTarget;
        }
        if (bMarker34 && AutoPassPreparation34310532.CanArm())
        {
            NextTurnApproachDiag343101=-1.f;
            if (DiagnoseTurnApproach343101(TurnMontage,MarkerTime34,ImpactDelay34,
                DesiredKickDirection,bUC432Plan?TEXT("UC432_CONTACT"):TEXT("HARD_CONTACT"),true)) return true;
        }
        if (bUC432Plan)
            SOCCER_TRACE_EVENT83(this,ChainedAutoPassSequence3439,INDEX_NONE,TEXT("HUMAN_ORDER_UC432_NO_PLAN"),
                FString::Printf(TEXT("route=CONTACT montage=%s marker=%d attempted=%d"),*GetNameSafe(TurnMontage),bMarker34?1:0,AutoPassPreparation34310532.CanArm()?0:1));
        if (bFirstReverseRetryPending34310538522 && bMarker34 && AutoPassPreparation34310532.CanArm()) return true;
        if (TryLateralAutoPass3431053853()) return true;
        if (bLogHumanStrictTurn343105385)
            UE_LOG(LogTemp,Display,TEXT("[HumanFirst34310538524] HARD_SETUP mark=%d"),bMarker34?1:0);
        StartHumanDribbleReposition(DesiredKickDirection,ControlledBall->GetActorLocation(),TEXT("StrictHardTurnNoPhysicalPlan"));
        return true;
#endif
    }

	float PhysicalMontagePlayRate =
		BuildHumanKickMontagePhysicalPlayRate(
			ControlledBall,
			ImpactDelay34,
			false
		);

    if (bMarker34 && bUseHumanTurnPhysics341)
        PhysicalMontagePlayRate = ChooseHumanTurnRate341(ControlledBall, DesiredKickDirection, TurnMontage, true, ImpactDelay34);

	if (
		bUseHumanKickMontagePhysicalTiming &&
		!CanHumanDribbleTurnMaintainContactAtImpact(
			ControlledBall,
			DesiredKickDirection,
			TurnMontage,
			true,
			ImpactDelay34,
			PhysicalMontagePlayRate
		)
	)
	{
		const float FastestPhysicalPlayRate = (bMarker34 && bUseHumanTurnPhysics341)
            ? FMath::Clamp(HumanTurnMaxPlayRate341, 1.f, FMath::Max(1.f, HumanKickMontageMaximumPhysicalPlayRate))
            : FMath::Max(1.f, HumanKickMontageMaximumPhysicalPlayRate);

		if (CanHumanDribbleTurnMaintainContactAtImpact(
			ControlledBall,
			DesiredKickDirection,
			TurnMontage,
			true,
			ImpactDelay34,
			FastestPhysicalPlayRate
		))
		{
			PhysicalMontagePlayRate = FastestPhysicalPlayRate;
		}
		else
		{
			if (bMarker34 && DiagnoseTurnApproach343101(TurnMontage, MarkerTime34, ImpactDelay34,
					DesiredKickDirection, TEXT("NORMAL"))) return true;
			// Preserve PendingKickMode/Target. MoveTowardBall will now finish
			// this live behind-ball setup before asking ExecutePendingKick again.
            if (bLogHumanTurnContactNotify34)
            {
                UE_LOG(LogTemp, Display, TEXT("[HumanTurn34] PRECHECK reject=%s p=%.1f"),
                    TEXT("StrongTurnBeforeKickPredictedContactLoss"), PlayerSpeed2D);
                UE_LOG(LogTemp, Display, TEXT("[HumanTurn34] CANDIDATE %s hit=%.1f"),
                    *GetNameSafe(TurnMontage), ImpactDelay34 * 1000.f);
            }
			if (SoccerControlState != ESoccerPlayerControlState::ChasingBall)
			{
				EnterChasingBall();
				ActivateHumanBallClaim();
			}
			StartHumanDribbleReposition(
				DesiredKickDirection,
				ControlledBall->GetActorLocation(),
				TEXT("StrongTurnBeforeKickPredictedContactLoss")
			);
			return true;
		}
	}

	const float TouchSpeedToUse = GetBasePhysicalDribbleTouchSpeed34391(PlayerSpeed2D);

	float HorizontalSpeedToUse = TargetKickHorizontalSpeed;

	// Usamos la animaciï¿½n de giro como animaciï¿½n de autopase.
	// Por eso guardamos el destino y pateamos en el impacto del giro.
	const FVector KickTargetToUse = PendingKickTarget;
	const ESoccerPendingKickMode KickModeToUse = PendingKickMode;

	PendingKickMode = ESoccerPendingKickMode::None;

	bHasPendingKickHorizontalSpeedOverride = false;
	PendingKickHorizontalSpeedOverride = 0.0f;

	StartStrongRunDribbleTurn(
		DesiredKickDirection,
		TurnMontage,
		TouchSpeedToUse,
		DribbleTouchUpwardSpeed,
		true,
		KickTargetToUse,
		KickModeToUse,
		HorizontalSpeedToUse,
		false,
		PhysicalMontagePlayRate
	);

	return true;
}

UAnimMontage* AThirdPersonCppCharacter::SelectNormalRunDribbleTurnMontageForDirection(
	const FVector& DesiredDirection,
	float& OutAngleDegrees
) const
{
	OutAngleDegrees = 0.0f;

	FVector CurrentDirection = CurrentDribbleDirection;
    if (bUseNormalRunAutoPassTurn343104 && SoccerControlState==ESoccerPlayerControlState::ChasingBall &&
        PendingKickMode==ESoccerPendingKickMode::KickAndFollow && !GetVelocity().IsNearlyZero())
        CurrentDirection=GetVelocity();
	CurrentDirection.Z = 0.0f;
	CurrentDirection = CurrentDirection.GetSafeNormal();

	if (CurrentDirection.IsNearlyZero())
	{
		CurrentDirection = GetActorForwardVector();
		CurrentDirection.Z = 0.0f;
		CurrentDirection = CurrentDirection.GetSafeNormal();
	}

	FVector NewDirection = DesiredDirection;
	NewDirection.Z = 0.0f;
	NewDirection = NewDirection.GetSafeNormal();

	if (CurrentDirection.IsNearlyZero() || NewDirection.IsNearlyZero())
	{
		return nullptr;
	}

	const float Dot = FMath::Clamp(
		FVector::DotProduct(CurrentDirection, NewDirection),
		-1.0f,
		1.0f
	);

	OutAngleDegrees = FMath::RadiansToDegrees(FMath::Acos(Dot));

	if (OutAngleDegrees < NormalRunDribbleTurnMinAngleDegrees)
	{
		return nullptr;
	}

	const float CrossZ =
		FVector::CrossProduct(CurrentDirection, NewDirection).Z;

	// Si queda invertido izquierda/derecha, cambiar > por <.
	const bool bTurnRight = CrossZ > 0.0f;

	const bool bHardTurn =
		OutAngleDegrees >= NormalRunDribbleTurnHardAngleDegrees;

	if (bHardTurn)
	{
		return bTurnRight
			? NormalRunDribbleTurnRightOver90Montage
			: NormalRunDribbleTurnLeftOver90Montage;
	}

	return bTurnRight
		? NormalRunDribbleTurnRight45To90Montage
		: NormalRunDribbleTurnLeft45To90Montage;
}

bool AThirdPersonCppCharacter::TryStartNormalRunDribbleTurnForDirection(
	const FVector& DesiredDirection
)
{
	if (ControlledBall == nullptr)
	{
		return false;
	}

	if (SoccerControlState != ESoccerPlayerControlState::PossessingBall)
	{
		return false;
	}
	const float PlayerSpeed2D = GetVelocity().Size2D();

	if (PlayerSpeed2D < NormalRunDribbleTurnMinPlayerSpeed)
	{
		return false;
	}

	if (PlayerSpeed2D >= NormalRunDribbleTurnMaxPlayerSpeed)
	{
		return false;
	}

	FVector SafeDesiredDirection = DesiredDirection;
	SafeDesiredDirection.Z = 0.0f;
	SafeDesiredDirection = SafeDesiredDirection.GetSafeNormal();

	if (SafeDesiredDirection.IsNearlyZero())
	{
		return false;
	}

	float TurnAngleDegrees = 0.0f;

	UAnimMontage* TurnMontage = SelectNormalRunDribbleTurnMontageForDirection(
		SafeDesiredDirection,
		TurnAngleDegrees
	);

	if (TurnMontage == nullptr)
	{
		return false;
	}

    bool bMarker34 = false;
    float MarkerTime34 = -1.f;
    const float ImpactDelay34 = ResolveHumanTurnImpactDelay34(TurnMontage, false, bMarker34, MarkerTime34);

	float PhysicalMontagePlayRate =
		BuildHumanKickMontagePhysicalPlayRate(
			ControlledBall,
			ImpactDelay34,
			false
		);

    if (bMarker34 && bUseHumanTurnPhysics341)
        PhysicalMontagePlayRate = ChooseHumanTurnRate341(ControlledBall, SafeDesiredDirection, TurnMontage, false, ImpactDelay34);

    const bool bUC432Plan=UseUC432TurnPlanning();
    if (bUC432Plan && (!bMarker34 || !FindUC432DribbleRate(TurnMontage,MarkerTime34,ImpactDelay34,SafeDesiredDirection,false,PhysicalMontagePlayRate)))
    {
        StartHumanDribbleReposition(SafeDesiredDirection,ControlledBall->GetActorLocation(),TEXT("UC432_DRIB_NO_PLAN"));
        return true;
    }
	if (
		!bUC432Plan && bUseHumanKickMontagePhysicalTiming &&
		!CanHumanDribbleTurnMaintainContactAtImpact(
			ControlledBall,
			SafeDesiredDirection,
			TurnMontage,
			false,
			ImpactDelay34,
			PhysicalMontagePlayRate
		)
	)
	{
		const float FastestPhysicalPlayRate = (bMarker34 && bUseHumanTurnPhysics341)
            ? FMath::Clamp(HumanTurnMaxPlayRate341, 1.f, FMath::Max(1.f, HumanKickMontageMaximumPhysicalPlayRate))
            : FMath::Max(1.f, HumanKickMontageMaximumPhysicalPlayRate);

		if (CanHumanDribbleTurnMaintainContactAtImpact(
			ControlledBall,
			SafeDesiredDirection,
			TurnMontage,
			false,
			ImpactDelay34,
			FastestPhysicalPlayRate
		))
		{
			PhysicalMontagePlayRate = FastestPhysicalPlayRate;
		}
		else
		{
            if (bLogHumanTurnContactNotify34)
            {
                UE_LOG(LogTemp, Display, TEXT("[HumanTurn34] PRECHECK reject=%s p=%.1f"),
                    TEXT("NormalTurnPredictedContactLoss"), PlayerSpeed2D);
                UE_LOG(LogTemp, Display, TEXT("[HumanTurn34] CANDIDATE %s hit=%.1f"),
                    *GetNameSafe(TurnMontage), ImpactDelay34 * 1000.f);
            }
			StartHumanDribbleReposition(
				SafeDesiredDirection,
				ControlledBall->GetActorLocation(),
				TEXT("NormalTurnPredictedContactLoss")
			);
			return true;
		}
	}

	const float TouchSpeedToUse = GetBasePhysicalDribbleTouchSpeed34391(PlayerSpeed2D);

	StartNormalRunDribbleTurn(
		SafeDesiredDirection,
		TurnMontage,
		TouchSpeedToUse,
		DribbleTouchUpwardSpeed,
		PhysicalMontagePlayRate
	);

	return true;
}

void AThirdPersonCppCharacter::StartNormalRunDribbleTurn(
	const FVector& DesiredDirection,
	UAnimMontage* TurnMontage,
	float TouchSpeed,
	float UpwardSpeed,
	float MinimumPhysicalMontagePlayRate,
    const FVector* AutoPassTarget343104, float AutoPassSpeed343104
)
{
	if (ControlledBall == nullptr || TurnMontage == nullptr)
	{
		return;
	}

	FVector SafeDesiredDirection = DesiredDirection;
	SafeDesiredDirection.Z = 0.0f;
	SafeDesiredDirection = SafeDesiredDirection.GetSafeNormal();

	if (SafeDesiredDirection.IsNearlyZero())
	{
		return;
	}

    AbortHumanTurnContact34();
    bool bMarker34 = false;
    float MarkerTime34 = -1.f;
    const float ImpactDelay34 = ResolveHumanTurnImpactDelay34(TurnMontage, false, bMarker34, MarkerTime34);
    if (bMarker34)
    {
        // A legacy turn interrupted earlier may still have an opposite-mode timer.
        GetWorldTimerManager().ClearTimer(StrongRunDribbleTurnImpactTimerHandle);
        GetWorldTimerManager().ClearTimer(StrongRunDribbleTurnFinishTimerHandle);
        ActiveStrongRunDribbleTurnDuration = 0.f;
        ActiveStrongRunDribbleTurnElapsedTime = 0.f;
        bIsStrongRunDribbleTurnActorRotating = false;
    }
	ClearHumanDribbleRepositionState();
    ClearHumanTurnTarget343104();
    if (AutoPassTarget343104)
    {
        bActiveHumanTurnShouldKickToTarget343104=true;
        ActiveHumanTurnKickTarget343104=*AutoPassTarget343104;
        ActiveHumanTurnKickMode343104=ESoccerPendingKickMode::KickAndFollow;
        ActiveHumanTurnKickHorizontalSpeed343104=AutoPassSpeed343104;
    }

	const FVector CurrentVelocity = GetVelocity();

	ActiveNormalRunDribbleTurnInitialSpeed = CurrentVelocity.Size2D();

	ActiveNormalRunDribbleTurnInitialDirection = CurrentVelocity;
	ActiveNormalRunDribbleTurnInitialDirection.Z = 0.0f;
	ActiveNormalRunDribbleTurnInitialDirection =
		ActiveNormalRunDribbleTurnInitialDirection.GetSafeNormal();

	if (ActiveNormalRunDribbleTurnInitialDirection.IsNearlyZero())
	{
		ActiveNormalRunDribbleTurnInitialDirection = GetActorForwardVector();
		ActiveNormalRunDribbleTurnInitialDirection.Z = 0.0f;
		ActiveNormalRunDribbleTurnInitialDirection =
			ActiveNormalRunDribbleTurnInitialDirection.GetSafeNormal();
	}

	const float NormalTurnDot = FMath::Clamp(
		FVector::DotProduct(
			ActiveNormalRunDribbleTurnInitialDirection,
			SafeDesiredDirection
		),
		-1.0f,
		1.0f
	);
	const float NormalTurnAngleDegrees = FMath::RadiansToDegrees(
		FMath::Acos(NormalTurnDot)
	);

	ActiveNormalRunDribbleTurnDirection = SafeDesiredDirection;
	ActiveNormalRunDribbleTurnTouchSpeed = TouchSpeed;
	ActiveNormalRunDribbleTurnUpwardSpeed = UpwardSpeed;
	ActiveNormalRunDribbleTurnResumeSpeed = RunSpeed *
		GetPlayerProfileBalanceTurnSpeedRetention(NormalTurnAngleDegrees);

	bActiveNormalRunDribbleTurnHasImpactedBall = false;
	bActiveNormalRunDribbleTurnPhysicalContactMissed = false;

	bHumanPhysicalActionRetainsLogicalPossession =
		SoccerControlState == ESoccerPlayerControlState::PossessingBall;
	SoccerControlState = ESoccerPlayerControlState::DribbleTurning;
	LogHumanPossessionDebugEvent(
		TEXT("ACTION_START"),
		AutoPassTarget343104 ? TEXT("NormalTurnBeforeKick") : TEXT("NormalDribbleTurn"),
		SafeDesiredDirection
	);

	// Preserve the live rigid body throughout the turn animation.
	ControlledBall->SetPossessed(false);
	const float AuthoredMontageLength = FMath::Max(
		0.05f,
		TurnMontage->GetPlayLength()
	);
	const float TurnMontagePlayRate = (bMarker34 && bUseHumanTurnPhysics341)
        ? FMath::Clamp(MinimumPhysicalMontagePlayRate, 1.f, FMath::Clamp(HumanTurnMaxPlayRate341, 1.f,
            FMath::Max(1.f, HumanKickMontageMaximumPhysicalPlayRate)))
        : FMath::Clamp(
		FMath::Max(
			BuildHumanKickMontagePhysicalPlayRate(
				ControlledBall,
				ImpactDelay34,
				false
			),
			MinimumPhysicalMontagePlayRate
		),
		1.0f,
		FMath::Max(1.0f, HumanKickMontageMaximumPhysicalPlayRate)
	);
	const float MontagePlayResult = PlayAnimMontage(
		TurnMontage,
		TurnMontagePlayRate
	);
	const float MontageDuration =
		AuthoredMontageLength / (FMath::Max(1.0f, TurnMontagePlayRate) *
            (bMarker34 ? TurnMontage->RateScale : 1.f));

    ArmHumanTurnContact34(TurnMontage, false, bMarker34, MarkerTime34, TurnMontagePlayRate);
    if (bMarker34 && MontagePlayResult > 0.f)
        UAnimNotify_SoccerTurnContact34::CoordinateTurnBlendInUC2(GetMesh(), TurnMontage,
            HumanTurnInstance34, HumanTurnId34, MarkerTime34, MontagePlayResult);

	ActiveNormalRunDribbleTurnDuration = MontageDuration;
	ActiveNormalRunDribbleTurnElapsedTime = 0.0f;

	if (MontagePlayResult <= 0.0f)
	{
        if (bMarker34) CancelHumanTurnContact34(TEXT("PLAY_FAILED"));
        else PerformNormalRunDribbleTurnImpact();
		FinishNormalRunDribbleTurnAnimation();
		return;
	}

	const float BaseActorRotationDuration = FMath::Max(
		NormalRunDribbleTurnQuickRotationDuration,
		MontageDuration
	);
	const float ActorRotationDuration = FMath::Max(
		0.01f,
		BaseActorRotationDuration * GetPlayerProfileAgilityTurnDurationMultiplier()
	);

	StartNormalRunDribbleTurnActorRotation(
		SafeDesiredDirection,
		ActorRotationDuration
	);

	GetWorldTimerManager().ClearTimer(NormalRunDribbleTurnImpactTimerHandle);
	GetWorldTimerManager().ClearTimer(NormalRunDribbleTurnFinishTimerHandle);

	const float SafeImpactDelay = FMath::Clamp(
		ImpactDelay34 /
			FMath::Max(1.0f, TurnMontagePlayRate),
		0.0f,
		MontageDuration
	);

    if (bHumanTurnPhysicsActive341)
    {
        HumanTurnExpectedHit341 = SafeImpactDelay;
#if WITH_EDITOR && WITH_EDITORONLY_DATA
        ArmHumanPositionUC6();
#endif
        if (bLogHumanTurnContactNotify34)
        {
            const float ConfiguredBrake3431053852 = bHumanTurnStrong34 ? StrongRunDribbleTurnZeroSpeedTime : NormalRunDribbleTurnZeroSpeedTime;
            const float ActualBrake3431053852 = SoccerTurnPhysics341::BrakeDuration(ConfiguredBrake3431053852,
                SafeImpactDelay, bSyncHumanTurnBrakeToContact3431053852);
            UE_LOG(LogTemp, Display, TEXT("[HumanTurn341] BRAKE id=%u ms=%.1f"), HumanTurnId34, ActualBrake3431053852*1000.f);
            UE_LOG(LogTemp, Display, TEXT("[HumanTurn3431053852] SYNC id=%u on=%d old=%.0f hit=%.0f"), HumanTurnId34,
                bSyncHumanTurnBrakeToContact3431053852?1:0,
                SoccerTurnPhysics341::BrakeDuration(ConfiguredBrake3431053852,SafeImpactDelay)*1000.f, SafeImpactDelay*1000.f);
        }
    }
    if (bMarker34)
        CaptureHumanTurnPlan3422(TurnMontage, false, MarkerTime34, TurnMontagePlayRate, ImpactDelay34, SafeDesiredDirection);
    const float ImpactTimerDelay34 = bMarker34
        ? SafeImpactDelay + FMath::Clamp(GetWorld()->GetDeltaSeconds(), 0.025f, 0.3334f)
        : SafeImpactDelay;
    if (bLogHumanTurnContactNotify34)
        UE_LOG(LogTemp, Display, TEXT("[HumanTurn34] PLAN id=%u hit=%.1f timer=%.1f"),
            HumanTurnId34, SafeImpactDelay * 1000.f, ImpactTimerDelay34 * 1000.f);
	GetWorldTimerManager().SetTimer(
		NormalRunDribbleTurnImpactTimerHandle,
		this,
		&AThirdPersonCppCharacter::PerformNormalRunDribbleTurnImpact,
		ImpactTimerDelay34,
		false
	);

	GetWorldTimerManager().SetTimer(
		NormalRunDribbleTurnFinishTimerHandle,
		this,
		&AThirdPersonCppCharacter::FinishNormalRunDribbleTurnAnimation,
		MontageDuration + NormalRunDribbleTurnFinishExtraDelay,
		false
	);
}

void AThirdPersonCppCharacter::PerformNormalRunDribbleTurnImpact()
{
    if (!GuardHumanTurnImpact34(false)) return;
	if (ControlledBall == nullptr)
	{
		bActiveNormalRunDribbleTurnHasImpactedBall = true;
		bActiveNormalRunDribbleTurnPhysicalContactMissed = true;
		LogHumanTurnResult34(TEXT("NormalTurnBallMissingAtImpact"));
        ReleaseHumanPhysicalPossession(
			false,
			TEXT("NormalTurnBallMissingAtImpact")
		);
		return;
	}

	if (bActiveNormalRunDribbleTurnHasImpactedBall)
	{
		return;
	}

	bActiveNormalRunDribbleTurnHasImpactedBall = true;
	FVector SafeDirection = ActiveNormalRunDribbleTurnDirection;
	SafeDirection.Z = 0.0f;
	SafeDirection = SafeDirection.GetSafeNormal();

	if (SafeDirection.IsNearlyZero())
	{
		bActiveNormalRunDribbleTurnPhysicalContactMissed = true;
		LogHumanTurnResult34(TEXT("NormalTurnDirectionInvalidAtImpact"));
        ReleaseHumanPhysicalPossession(
			false,
			TEXT("NormalTurnDirectionInvalidAtImpact")
		);
		return;
	}

	if (!IsHumanTurnContactAllowed341(ControlledBall, SafeDirection) ||
        (bActiveHumanTurnShouldKickToTarget343104 && !CheckHumanFootGeometry3433(TEXT("TURN_NORMAL_AUTO"),true)))
	{
		bActiveNormalRunDribbleTurnPhysicalContactMissed = true;
		LogHumanTurnResult34(TEXT("NormalTurnDirectionalContactMiss"));
        if (bHumanTurnNotifyMode34 && bActiveHumanTurnShouldKickToTarget343104 &&
            QueueAutoPassRecovery34392(TEXT("TURN_CONTACT"))) return;
        ReleaseHumanPhysicalPossession(
			false,
			TEXT("NormalTurnDirectionalContactMiss")
		);
		return;
	}

    if (SoccerContactGeometryUC3::ShouldEnforceMatchTurn(this, ControlledBall) &&
        !CheckHumanFootGeometry3433(TEXT("UC3_TURN_NORMAL"),true))
    {
        bActiveNormalRunDribbleTurnPhysicalContactMissed = true;
        LogHumanTurnResult34(TEXT("UC3_FOOT"));
        if (bHumanTurnNotifyMode34 && bActiveHumanTurnShouldKickToTarget343104 &&
            ActiveHumanTurnKickMode343104 == ESoccerPendingKickMode::KickAndFollow &&
            QueueAutoPassRecovery34392(TEXT("UC3_FOOT"))) return;
        ReleaseHumanPhysicalPossession(false,TEXT("UC3_FOOT"));
        return;
    }

	CurrentDribbleDirection = SafeDirection;
	DesiredDribbleDirection = SafeDirection;
	bHasDesiredDribbleDirection = true;
    if (bActiveHumanTurnShouldKickToTarget343104)
    {
        ApplyHumanTurnTargetImpact343104(SafeDirection,false);
        return;
    }

	FVector ExecutedTurnDirection = GetProfileAdjustedDribbleDirection(
		SafeDirection,
		false
	);
	if (ExecutedTurnDirection.IsNearlyZero())
	{
		ExecutedTurnDirection = SafeDirection;
	}

	const float ExecutedTurnTouchSpeed = GetProfileAdjustedDribbleTouchSpeed(
		ActiveNormalRunDribbleTurnTouchSpeed,
		false
	);

    if (bHumanTurnPhysicsActive341 && ControlledBall->WouldDribbleTouchCrossOwnBody341(this,
        ExecutedTurnDirection, ExecutedTurnTouchSpeed, ActiveNormalRunDribbleTurnUpwardSpeed))
    {
        bActiveNormalRunDribbleTurnPhysicalContactMissed = true;
        LogHumanTurnResult34(TEXT("SELF_PATH"));
        ReleaseHumanPhysicalPossession(false, TEXT("HumanTurnSelfPath341"));
        return;
    }
	CurrentDribbleDirection = ExecutedTurnDirection;
	DesiredDribbleDirection = ExecutedTurnDirection;

	ASoccerRondoGameMode::Report(this, ControlledBall, ERondoContact::Dribble, ControlledBall->GetActorLocation());
	{
		const FSoccerHumanKickScope34222 HumanKickScope34222(this, ControlledBall,
			TEXT("DRIB"),
			TEXT("TURN_NORMAL"), GetHumanFootImpactMaxDistance3432(), SelectedMovementSpeed);
		ControlledBall->DribbleTouch(
			ExecutedTurnDirection,
			ExecutedTurnTouchSpeed,
			ActiveNormalRunDribbleTurnUpwardSpeed,
			false
		);
	}
    MarkHumanTurnSucceeded341();
    LogHumanTurnResult34(TEXT("DRIB_OK"));
	LogHumanPossessionDebugEvent(
		TEXT("TOUCH_APPLIED"),
		TEXT("NormalTurnDribbleImpulse"),
		ExecutedTurnDirection
	);

}

void AThirdPersonCppCharacter::FinishNormalRunDribbleTurnAnimation()
{
    if (bHumanTurnNotifyMode34 && bHumanTurnStrong34 != false) return;
    const bool bNotify34 = bHumanTurnNotifyMode34;
    const bool bSameBall34 = !bNotify34 || (IsValid(ControlledBall) && ControlledBall == HumanTurnBall34.Get());
    const bool bMayResume34 = !bNotify34 || (!bHumanTurnAborting34 &&
        SoccerControlState == ESoccerPlayerControlState::DribbleTurning);
    const bool bInterrupted34 = bNotify34 && (IsTackleActive() || IsTackleFallReactionActive() ||
        IsAerialActionQueuedOrPlaying());
    if (!bActiveNormalRunDribbleTurnHasImpactedBall)
    {
        if (bNotify34) CancelHumanTurnContact34(TEXT("FINISH_WITHOUT_CONTACT"));
        else PerformNormalRunDribbleTurnImpact();
    }
    // Never retry an expired notify or let an old finish resume another action.
    if (bNotify34)
    {
        GetWorldTimerManager().ClearTimer(NormalRunDribbleTurnImpactTimerHandle);
        GetWorldTimerManager().ClearTimer(NormalRunDribbleTurnFinishTimerHandle);
        FinishUC432RejectedTurn();
        ResetHumanTurnContact34();
    }

    const bool bShouldKickToTarget=bActiveHumanTurnShouldKickToTarget343104;
    const FVector FinishedKickTarget=ActiveHumanTurnKickTarget343104;
    ClearHumanTurnTarget343104();
	const FVector FinishedDirection = ActiveNormalRunDribbleTurnDirection;
	const float FinishedResumeSpeed = ActiveNormalRunDribbleTurnResumeSpeed;
	const bool bPhysicalContactMissed =
		bActiveNormalRunDribbleTurnPhysicalContactMissed;

	ActiveNormalRunDribbleTurnDirection = FVector::ZeroVector;
	ActiveNormalRunDribbleTurnTouchSpeed = 0.0f;
	ActiveNormalRunDribbleTurnUpwardSpeed = 0.0f;
	ActiveNormalRunDribbleTurnResumeSpeed = 0.0f;

	bActiveNormalRunDribbleTurnHasImpactedBall = false;
	bActiveNormalRunDribbleTurnPhysicalContactMissed = false;
	ActiveNormalRunDribbleTurnDuration = 0.0f;
	ActiveNormalRunDribbleTurnElapsedTime = 0.0f;
	ActiveNormalRunDribbleTurnInitialSpeed = 0.0f;
	ActiveNormalRunDribbleTurnInitialDirection = FVector::ZeroVector;
	bIsNormalRunDribbleTurnActorRotating = false;
	NormalRunDribbleTurnActorRotationElapsedTime = 0.0f;
	NormalRunDribbleTurnActorRotationCurrentDuration = 0.0f;
	NormalRunDribbleTurnActorTotalYawDelta = 0.0f;

    if (!bMayResume34) return;
    if (bInterrupted34 || !bSameBall34)
    {
        if (IsValid(MatchManager) && MatchManager->GetPossessingCharacter() == this)
            MatchManager->ReleaseControlledBallPossession(this);
        EnterManualControl();
        return;
    }
    if (bNotify34 && !bShouldKickToTarget && IsValid(MatchManager) &&
        IsValid(MatchManager->GetPossessingCharacter()) && MatchManager->GetPossessingCharacter() != this)
    {
        EnterManualControl();
        return;
    }
	if (bPhysicalContactMissed)
	{
        if (bAutoPassRetryQueued34392 && bShouldKickToTarget &&
            AutoPassRetryBall34392.Get()==ControlledBall && BeginAutoPassRecovery34392(FinishedKickTarget,TEXT("TURN_FINISH"))) return;
        if (bNotify34 && IsValid(MatchManager) && MatchManager->GetPossessingCharacter() == this)
            MatchManager->ReleaseControlledBallPossession(this);
		EnterManualControl();
		return;
	}

    if (bShouldKickToTarget)
    {
        StartAutoPassFollow(FinishedKickTarget);
        return;
    }
	ClearHumanBallClaim();
	SoccerControlState = ESoccerPlayerControlState::PossessingBall;
	bHumanPhysicalActionRetainsLogicalPossession = false;
	GetCharacterMovement()->MaxWalkSpeed = SelectedMovementSpeed;
	LogHumanPossessionDebugEvent(
		TEXT("CONTROL_RESUMED"),
		TEXT("NormalTurnCompleted"),
		FinishedDirection
	);

	ResumeDribbleMovementAfterTurn(FinishedDirection, FinishedResumeSpeed);
}

void AThirdPersonCppCharacter::StartStrongRunDribbleTurnActorRotation(
	const FVector& DesiredDirection,
	float Duration
)
{
	FVector SafeDirection = DesiredDirection;
	SafeDirection.Z = 0.0f;
	SafeDirection = SafeDirection.GetSafeNormal();

	if (SafeDirection.IsNearlyZero())
	{
		return;
	}

	StrongRunDribbleTurnActorStartRotation = GetActorRotation();

	StrongRunDribbleTurnActorTargetRotation = SafeDirection.Rotation();
	StrongRunDribbleTurnActorTargetRotation.Pitch = 0.0f;
	StrongRunDribbleTurnActorTargetRotation.Roll = 0.0f;

	StrongRunDribbleTurnActorTotalYawDelta = FMath::FindDeltaAngleDegrees(
		StrongRunDribbleTurnActorStartRotation.Yaw,
		StrongRunDribbleTurnActorTargetRotation.Yaw
	);

	StrongRunDribbleTurnActorRotationElapsedTime = 0.0f;

	StrongRunDribbleTurnActorRotationCurrentDuration =
		FMath::Max(
			StrongRunDribbleTurnQuickRotationDuration,
			Duration
		);

	bIsStrongRunDribbleTurnActorRotating = true;
    if (bHumanTurnPhysicsActive341)
        SOCCER_TRACE_EVENT83(this,HumanTurnId34,HumanTurnInstance34,TEXT("UC4_ROTATION_ARM"),
            FString::Printf(TEXT("startYaw=%.6f targetYaw=%.6f delta=%.6f totalS=%.6f quickS=%.6f quickDegrees=%.6f owned=%d"),
                StrongRunDribbleTurnActorStartRotation.Yaw,StrongRunDribbleTurnActorTargetRotation.Yaw,StrongRunDribbleTurnActorTotalYawDelta,
                StrongRunDribbleTurnActorRotationCurrentDuration,StrongRunDribbleTurnQuickRotationDuration,StrongRunDribbleTurnQuickRotationDegrees,bUC4RotationOwned?1:0));
}


void AThirdPersonCppCharacter::UpdateStrongRunDribbleTurnActorRotation(float DeltaTime)
{
	if (!bIsStrongRunDribbleTurnActorRotating)
	{
		return;
	}

    if (bHumanTurnPhysicsActive341 && bHumanTurnStrong34 && GetWorld())
        StrongRunDribbleTurnActorRotationElapsedTime=FMath::Max(0.f,GetWorld()->GetTimeSeconds()-HumanTurnStartTime34);
    else
        StrongRunDribbleTurnActorRotationElapsedTime += DeltaTime;

	const float TotalDuration = FMath::Max(
		0.01f,
		StrongRunDribbleTurnActorRotationCurrentDuration
	);

	const float AppliedYawDegrees = SoccerTurnPhysics341::TurnYawDelta(
        StrongRunDribbleTurnActorTotalYawDelta, StrongRunDribbleTurnActorRotationElapsedTime,
        TotalDuration, StrongRunDribbleTurnQuickRotationDuration, StrongRunDribbleTurnQuickRotationDegrees);

	FRotator NewRotation = GetActorRotation();
	NewRotation.Pitch = 0.0f;
	NewRotation.Roll = 0.0f;
	NewRotation.Yaw =
		StrongRunDribbleTurnActorStartRotation.Yaw + AppliedYawDegrees;

	SetActorRotation(NewRotation);

	if (StrongRunDribbleTurnActorRotationElapsedTime >= TotalDuration)
	{
		FRotator FinalRotation = StrongRunDribbleTurnActorTargetRotation;
		FinalRotation.Pitch = 0.0f;
		FinalRotation.Roll = 0.0f;

		SetActorRotation(FinalRotation);

		bIsStrongRunDribbleTurnActorRotating = false;
		StrongRunDribbleTurnActorTotalYawDelta = 0.0f;
	}
}

void AThirdPersonCppCharacter::StartNormalRunDribbleTurnActorRotation(
	const FVector& DesiredDirection,
	float Duration
)
{
	FVector SafeDirection = DesiredDirection;
	SafeDirection.Z = 0.0f;
	SafeDirection = SafeDirection.GetSafeNormal();

	if (SafeDirection.IsNearlyZero())
	{
		return;
	}

	NormalRunDribbleTurnActorStartRotation = GetActorRotation();

	NormalRunDribbleTurnActorTargetRotation = SafeDirection.Rotation();
	NormalRunDribbleTurnActorTargetRotation.Pitch = 0.0f;
	NormalRunDribbleTurnActorTargetRotation.Roll = 0.0f;

	NormalRunDribbleTurnActorTotalYawDelta = FMath::FindDeltaAngleDegrees(
		NormalRunDribbleTurnActorStartRotation.Yaw,
		NormalRunDribbleTurnActorTargetRotation.Yaw
	);

	NormalRunDribbleTurnActorRotationElapsedTime = 0.0f;

	NormalRunDribbleTurnActorRotationCurrentDuration =
		FMath::Max(
			NormalRunDribbleTurnQuickRotationDuration,
			Duration
		);

	bIsNormalRunDribbleTurnActorRotating = true;
    if (bHumanTurnPhysicsActive341)
        SOCCER_TRACE_EVENT83(this,HumanTurnId34,HumanTurnInstance34,TEXT("UC4_ROTATION_ARM"),
            FString::Printf(TEXT("startYaw=%.6f targetYaw=%.6f delta=%.6f totalS=%.6f quickS=%.6f quickDegrees=%.6f owned=%d"),
                NormalRunDribbleTurnActorStartRotation.Yaw,NormalRunDribbleTurnActorTargetRotation.Yaw,NormalRunDribbleTurnActorTotalYawDelta,
                NormalRunDribbleTurnActorRotationCurrentDuration,NormalRunDribbleTurnQuickRotationDuration,NormalRunDribbleTurnQuickRotationDegrees,bUC4RotationOwned?1:0));
}

void AThirdPersonCppCharacter::UpdateNormalRunDribbleTurnActorRotation(float DeltaTime)
{
	if (!bIsNormalRunDribbleTurnActorRotating)
	{
		return;
	}

    if (bHumanTurnPhysicsActive341 && !bHumanTurnStrong34 && GetWorld())
        NormalRunDribbleTurnActorRotationElapsedTime=FMath::Max(0.f,GetWorld()->GetTimeSeconds()-HumanTurnStartTime34);
    else
        NormalRunDribbleTurnActorRotationElapsedTime += DeltaTime;

	const float TotalDuration = FMath::Max(
		0.01f,
		NormalRunDribbleTurnActorRotationCurrentDuration
	);

	const float AppliedYawDegrees = SoccerTurnPhysics341::TurnYawDelta(
        NormalRunDribbleTurnActorTotalYawDelta, NormalRunDribbleTurnActorRotationElapsedTime,
        TotalDuration, NormalRunDribbleTurnQuickRotationDuration, NormalRunDribbleTurnQuickRotationDegrees);

	FRotator NewRotation = GetActorRotation();
	NewRotation.Pitch = 0.0f;
	NewRotation.Roll = 0.0f;
	NewRotation.Yaw =
		NormalRunDribbleTurnActorStartRotation.Yaw + AppliedYawDegrees;

	SetActorRotation(NewRotation);

	if (NormalRunDribbleTurnActorRotationElapsedTime >= TotalDuration)
	{
		FRotator FinalRotation = NormalRunDribbleTurnActorTargetRotation;
		FinalRotation.Pitch = 0.0f;
		FinalRotation.Roll = 0.0f;

		SetActorRotation(FinalRotation);

		bIsNormalRunDribbleTurnActorRotating = false;
		NormalRunDribbleTurnActorTotalYawDelta = 0.0f;
	}
}

void AThirdPersonCppCharacter::UpdateNormalRunDribbleTurnMovement(float DeltaTime)
{
	if (SoccerControlState != ESoccerPlayerControlState::DribbleTurning)
	{
		return;
	}

	if (ActiveNormalRunDribbleTurnDuration <= 0.0f)
	{
		return;
	}

	ActiveNormalRunDribbleTurnElapsedTime += DeltaTime;
    if (UpdateHumanTurnMovement341(false)) return;

	const float ZeroTime = FMath::Clamp(
		NormalRunDribbleTurnZeroSpeedTime,
		0.01f,
		ActiveNormalRunDribbleTurnDuration - 0.01f
	);

	// El giro normal ya no fuerza una parada completa. Bajamos hasta una
	// velocidad minima configurable y desde ahi aceleramos en la nueva direccion.
	// Ademas limitamos el piso por las velocidades inicial/de reanudacion para
	// evitar que una configuracion alta acelere accidentalmente la fase de frenado.
	const float MinimumTurnSpeed = FMath::Clamp(
		NormalRunDribbleTurnMinimumSpeed,
		0.0f,
		FMath::Min(
			ActiveNormalRunDribbleTurnInitialSpeed,
			ActiveNormalRunDribbleTurnResumeSpeed
		)
	);

	float SpeedToUse = MinimumTurnSpeed;
	FVector DirectionToUse = ActiveNormalRunDribbleTurnInitialDirection;

	if (ActiveNormalRunDribbleTurnElapsedTime <= ZeroTime)
	{
		const float Alpha = FMath::Clamp(
			ActiveNormalRunDribbleTurnElapsedTime / ZeroTime,
			0.0f,
			1.0f
		);

		const float SmoothAlpha = FMath::InterpEaseInOut(
			0.0f,
			1.0f,
			Alpha,
			2.0f
		);

		SpeedToUse = FMath::Lerp(
			ActiveNormalRunDribbleTurnInitialSpeed,
			MinimumTurnSpeed,
			SmoothAlpha
		);

		DirectionToUse = ActiveNormalRunDribbleTurnInitialDirection;
	}
	else
	{
		const float AccelDuration =
			FMath::Max(0.01f, ActiveNormalRunDribbleTurnDuration - ZeroTime);

		const float Alpha = FMath::Clamp(
			(ActiveNormalRunDribbleTurnElapsedTime - ZeroTime) / AccelDuration,
			0.0f,
			1.0f
		);

		const float SmoothAlpha = FMath::InterpEaseInOut(
			0.0f,
			1.0f,
			Alpha,
			2.0f
		);

		SpeedToUse = FMath::Lerp(
			MinimumTurnSpeed,
			ActiveNormalRunDribbleTurnResumeSpeed,
			SmoothAlpha
		);

		DirectionToUse = ActiveNormalRunDribbleTurnDirection;
	}

	DirectionToUse.Z = 0.0f;
	DirectionToUse = DirectionToUse.GetSafeNormal();

	if (DirectionToUse.IsNearlyZero())
	{
		return;
	}

	FVector NewVelocity = DirectionToUse * SpeedToUse;
	NewVelocity.Z = GetCharacterMovement()->Velocity.Z;

	GetCharacterMovement()->Velocity = NewVelocity;
}


bool AThirdPersonCppCharacter::FindHumanRunningJumpTackleThreat(
    ASoccerCharacterBase*& OutThreat,
    float& OutTimeToCrossing,
    bool& bOutAmbiguous
) const
{
    OutThreat = nullptr;
    OutTimeToCrossing = TNumericLimits<float>::Max();
    bOutAmbiguous = false;

    UWorld* World = GetWorld();
    if (World == nullptr)
    {
        return false;
    }

    const FVector HumanLocation = GetActorLocation();
    const float ThreatHalfWidth =
        FMath::Max(1.0f, HumanRunningJumpThreatHalfWidth);
    const float MinimumSlideSpeed =
        FMath::Max(1.0f, HumanRunningJumpMinimumIncomingSlideSpeed);
    const float MaximumThreatTime =
        FMath::Max(0.05f, HumanRunningJumpMaximumThreatTime);
    const float TieTime =
        FMath::Max(0.0f, HumanRunningJumpThreatTieTime);

    float SecondBestTime = TNumericLimits<float>::Max();

    for (TActorIterator<ASoccerCharacterBase> It(World); It; ++It)
    {
        ASoccerCharacterBase* Tackler = *It;
        if (
            !IsValid(Tackler) ||
            Tackler == this ||
            Tackler->GetTeam() == GetTeam() ||
            !Tackler->IsTackleActive() ||
            Tackler->GetTacklePhase() != ESoccerTacklePhase::Sliding ||
            Tackler->GetTackleNormalizedTime() >
                FMath::Clamp(HumanRunningJumpMaximumTacklerNormalizedTime, 0.0f, 1.0f)
        )
        {
            continue;
        }

        const FVector SlideDirection = Tackler->GetActiveTackleDirection();
        const float SlideSpeed = Tackler->GetCurrentTackleHorizontalSpeed();
        if (SlideDirection.IsNearlyZero() || SlideSpeed < MinimumSlideSpeed)
        {
            continue;
        }

        FVector ToHuman = HumanLocation - Tackler->GetActorLocation();
        ToHuman.Z = 0.0f;
        const float AlongDistance = FVector::DotProduct(ToHuman, SlideDirection);
        if (AlongDistance <= 0.0f)
        {
            continue;
        }

        const float TimeToCrossing = AlongDistance / SlideSpeed;
        if (TimeToCrossing > MaximumThreatTime)
        {
            continue;
        }

        const FVector ClosestPoint =
            Tackler->GetActorLocation() + SlideDirection * AlongDistance;
        const float LateralDistance = FVector::Dist2D(HumanLocation, ClosestPoint);
        if (LateralDistance > ThreatHalfWidth)
        {
            continue;
        }

        if (TimeToCrossing < OutTimeToCrossing)
        {
            SecondBestTime = OutTimeToCrossing;
            OutTimeToCrossing = TimeToCrossing;
            OutThreat = Tackler;
        }
        else if (TimeToCrossing < SecondBestTime)
        {
            SecondBestTime = TimeToCrossing;
        }
    }

    if (!IsValid(OutThreat))
    {
        return false;
    }

    bOutAmbiguous =
        FMath::IsFinite(SecondBestTime) &&
        FMath::Abs(SecondBestTime - OutTimeToCrossing) <= TieTime;
    return true;
}

void AThirdPersonCppCharacter::HandleHumanRunningJump()
{
    if (
        IsValid(MatchManager) &&
        MatchManager->IsHumanThrowInMovementLocked(this)
    )
    {
        return;
    }

    if (bHumanJumpHeaderRequestActive)
    {
        ClearHumanJumpHeaderRequest(true, true);
    }

    if (IsAerialActionQueuedOrPlaying())
    {
        CancelAerialAction();
    }

    if (IsTackleActive() || IsTackleFallReactionActive() || IsTackleEvasionActive())
    {
        return;
    }

    ASoccerCharacterBase* Threat = nullptr;
    float TimeToCrossing = TNumericLimits<float>::Max();
    bool bAmbiguousThreat = false;
    const bool bHasThreat = FindHumanRunningJumpTackleThreat(
        Threat,
        TimeToCrossing,
        bAmbiguousThreat
    );

    bool bStarted = false;
    if (bHasThreat && !bAmbiguousThreat && IsValid(Threat))
    {
        bStarted = TryStartTackleEvasion(Threat);
    }
    else
    {
        bStarted = TryStartRunningJump(DefaultHumanRunningJumpSide);
    }

    if (!bStarted)
    {
        return;
    }

    if (bHasThreat && bAmbiguousThreat)
    {
        ASoccerDebugManager::Message(
            this,
            ESoccerDebugCategory::Tackle,
            FString::Printf(TEXT("HUMAN JUMP: amenaza ambigua -> DEFAULT | t=%.2f"), TimeToCrossing),
            FColor::Green
        );
    }
    else if (bHasThreat && IsValid(Threat))
    {
        ASoccerDebugManager::Message(
            this,
            ESoccerDebugCategory::Tackle,
            FString::Printf(TEXT("HUMAN JUMP: evade %s | t=%.2f"), *Threat->GetName(), TimeToCrossing),
            FColor::Green
        );
    }
    else
    {
        ASoccerDebugManager::Message(
            this,
            ESoccerDebugCategory::Tackle,
            TEXT("HUMAN JUMP: DEFAULT"),
            FColor::Green
        );
    }
}

void AThirdPersonCppCharacter::HandleTackleInput()
{
    if (
        (IsTackleActive() || IsTackleFallReactionActive()) ||
        IsAerialActionQueuedOrPlaying() ||
        SoccerControlState == ESoccerPlayerControlState::PossessingBall ||
        SoccerControlState == ESoccerPlayerControlState::DribbleTurning ||
        SoccerControlState == ESoccerPlayerControlState::Kicking ||
        bIsHumanStealAttemptActive
    )
    {
        return;
    }

	if (!IsHumanBallActionAllowedNow())
	{
		ClearBallActionsForMatchRestriction();
		return;
	}

    if (SoccerControlState == ESoccerPlayerControlState::ChasingBall)
    {
        CancelBallChaseByManualInput();
    }

    if (!IsValid(MatchManager))
    {
        FindMatchManager();
    }

    // 6AM.1: the standalone training has no SoccerMatchManager. Without
    // this branch the legacy fallback would launch the human 500 cm forward
    // regardless of where the (moving) training ball actually is.
    // Reuse the same physical tackle, side selection and yaw limiter as the
    // match. Only the training target prediction differs.
    const UWorld* TackleWorld6AM1 = GetWorld();
    const ASoccerTrainingMovementGameMode6B* TrainingMode6AM1 =
        TackleWorld6AM1 != nullptr
            ? Cast<ASoccerTrainingMovementGameMode6B>(
                TackleWorld6AM1->GetAuthGameMode())
            : nullptr;
    if (TrainingMode6AM1 != nullptr &&
        (TrainingMode6AM1->IsWinTackleLesson6AK() ||
            (TrainingMode6AM1->IsPassLesson6AO() && TrainingMode6AM1->CanCollectGroundPass6AN())) &&
        TrainingMode6AM1->IsExerciseRunning6H())
    {
        ASoccerBall* TrainingBall6AM1 = ResolveTackleBall();
        if (!IsValid(TrainingBall6AM1))
        {
            UE_LOG(LogTemp, Warning,
                TEXT("[Training6AM1] HUMAN TACKLE BLOCKED: no training ball"));
            return;
        }

        const FVector BallNow6AM1 = TrainingBall6AM1->GetActorLocation();
        FVector EstimatedBallVelocity6AM1 =
            TrainingBall6AM1->GetBallPhysicsVelocity();
        EstimatedBallVelocity6AM1.Z = 0.0f;
        bool bCarrierEstimate6AM1 = false;

        // In this lesson the rival alternates physical autopasses and
        // possession. During an autopass the ball's PHYSICS velocity is the
        // reliable source; while held, use the carrier's world velocity.
        if (EstimatedBallVelocity6AM1.Size2D() < 80.0f)
        {
            for (TActorIterator<ASoccerAICharacter> It(GetWorld()); It; ++It)
            {
                ASoccerAICharacter* Candidate = *It;
                if (!IsValid(Candidate) || Candidate->GetTeam() == GetTeam() ||
                    !Candidate->IsAIPossessingBall() ||
                    FVector::Dist2D(Candidate->GetActorLocation(), BallNow6AM1) > 190.0f)
                {
                    continue;
                }
                EstimatedBallVelocity6AM1 = Candidate->GetVelocity();
                EstimatedBallVelocity6AM1.Z = 0.0f;
                bCarrierEstimate6AM1 = true;
                break;
            }
        }

        // Estimate the time to the middle/contact portion of the sliding
        // action. Use the shared match/training lead arithmetic introduced
        // for predictive tackles in 6AL.6.4; do not teleport or steer the
        // player after the montage begins.
        const float RunSpeed6AM1 = GetVelocity().Size2D();
        const float MinLead6AM1 = 0.14f;
        const float MaxLead6AM1 = 0.55f;
        float LeadSeconds6AM1 = (MinLead6AM1 + MaxLead6AM1) * 0.5f;
        FVector PredictedBall6AM1 = BallNow6AM1 + EstimatedBallVelocity6AM1 * LeadSeconds6AM1;
        FindMovingBallTackleContact(BallNow6AM1, EstimatedBallVelocity6AM1,
            MinLead6AM1, MaxLead6AM1, LeadSeconds6AM1, PredictedBall6AM1, LeadSeconds6AM1);

        // For a rolling/free ball, reuse the match's PHYSICAL ground
        // trajectory predictor (friction, bounce and stopping) rather than
        // simply extrapolating its initial velocity linearly.
        bool bPhysicsPrediction6AM1 = false;
        if (!bCarrierEstimate6AM1 && EstimatedBallVelocity6AM1.Size2D() > 80.0f)
        {
            TArray<FSoccerBallTrajectorySample> Samples6AM1;
            if (TrainingBall6AM1->BuildPredictedGroundTrajectory(
                MaxLead6AM1 + 0.06f, 0.04f, Samples6AM1))
            {
                float BestTimeError6AM1 = FLT_MAX;
                float BestSampleTime6AM1 = LeadSeconds6AM1;
                for (const FSoccerBallTrajectorySample& Sample : Samples6AM1)
                {
                    if (!Sample.bNearGround || Sample.bTrajectoryTerminated)
                    {
                        continue;
                    }
                    if (Sample.TimeFromNow < MinLead6AM1 || Sample.TimeFromNow > MaxLead6AM1) continue;
                    const float Arrival = EstimateTackleContactTime(Sample.Location, Sample.TimeFromNow);
                    const bool bFeasible = Arrival >= 0.0f && FMath::Abs(Arrival - Sample.TimeFromNow) <= 0.026f;
                    const float TimeError = FMath::Abs(Sample.TimeFromNow - LeadSeconds6AM1) + (bFeasible ? 0.0f : 10.0f);
                    if (TimeError < BestTimeError6AM1)
                    {
                        BestTimeError6AM1 = TimeError;
                        BestSampleTime6AM1 = Sample.TimeFromNow;
                        PredictedBall6AM1 = Sample.Location;
                        bPhysicsPrediction6AM1 = true;
                    }
                }
                LeadSeconds6AM1 = BestSampleTime6AM1;
            }
        }

        // A running player must not make an instantaneous 180-degree
        // reversal. The base class additionally clamps the actual slide to
        // TackleMaximumStartTurnAngle relative to the actor's facing.
        FVector ToTarget6AM1 = PredictedBall6AM1 - GetActorLocation();
        ToTarget6AM1.Z = 0.0f;
        const FVector RunDirection6AM1 = GetVelocity().GetSafeNormal2D();
        const float RunningAngle6AM1 =
            !RunDirection6AM1.IsNearlyZero() && !ToTarget6AM1.IsNearlyZero()
                ? FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(
                    FVector::DotProduct(RunDirection6AM1, ToTarget6AM1.GetSafeNormal()),
                    -1.0f, 1.0f)))
                : 0.0f;
        const float MaximumRunningTurn6AM1 =
            FMath::Min(85.0f, FMath::Max(0.0f, TackleMaximumStartTurnAngle));
        if (RunSpeed6AM1 > 260.0f && RunningAngle6AM1 > MaximumRunningTurn6AM1)
        {
            UE_LOG(LogTemp, Display,
                TEXT("[Training6AM1] HUMAN TACKLE BLOCKED turn=%.1f limit=%.1f runSpeed=%.1f (no reverse slide)"),
                RunningAngle6AM1, MaximumRunningTurn6AM1, RunSpeed6AM1);
            return;
        }

        const bool bTackleStarted6AM1 =
            TryStartTackleTowardPredictedLocation(PredictedBall6AM1, LeadSeconds6AM1);
        UE_LOG(LogTemp, Display,
            TEXT("[Training6AM1] HUMAN TACKLE %s source=%s lead=%.2fs ballSpeed=%.1f ballDist=%.1f leadDist=%.1f turn=%.1f slideDir=(%.2f,%.2f)"),
            bTackleStarted6AM1 ? TEXT("START") : TEXT("FAILED"),
            bPhysicsPrediction6AM1 ? TEXT("PHYSICS") :
                (bCarrierEstimate6AM1 ? TEXT("CARRIER") : TEXT("VELOCITY")),
            LeadSeconds6AM1, EstimatedBallVelocity6AM1.Size2D(),
            FVector::Dist2D(GetActorLocation(), BallNow6AM1),
            FVector::Dist2D(BallNow6AM1, PredictedBall6AM1),
            RunningAngle6AM1, GetActiveTackleDirection().X,
            GetActiveTackleDirection().Y);
        return;
    }

    // Match: keep manual tackle available even if the target is not reachable.
    // Use carried-ball velocity or actual ground-trajectory samples when possible.
    FVector TackleTarget = GetActorLocation() + GetActorForwardVector() * 500.0f;
    float TackleContactTime = 0.0f;
    if (IsValid(MatchManager))
    {
        ASoccerBall* SoccerBall = MatchManager->GetSoccerBall();
        if (IsValid(SoccerBall))
        {
            const FVector BallNow = SoccerBall->GetActorLocation();
            TackleTarget = BallNow;
            ASoccerCharacterBase* Carrier = MatchManager->GetPossessingCharacter();
            if (IsValid(Carrier) && Carrier != this)
            {
                FindMovingBallTackleContact(BallNow, Carrier->GetVelocity(),
                    0.01f, 1.5f, 0.35f, TackleTarget, TackleContactTime);
            }
            else
            {
                TArray<FSoccerBallTrajectorySample> Samples;
                if (SoccerBall->BuildPredictedGroundTrajectory(1.5f, 0.04f, Samples))
                {
                    float BestScore = FLT_MAX;
                    for (const FSoccerBallTrajectorySample& Sample : Samples)
                    {
                        if (!Sample.bNearGround || Sample.bTrajectoryTerminated || Sample.TimeFromNow <= 0.0f) continue;
                        const float Arrival = EstimateTackleContactTime(Sample.Location, Sample.TimeFromNow);
                        if (Arrival < 0.0f || FMath::Abs(Arrival - Sample.TimeFromNow) > 0.026f) continue;
                        const float TackleCandidateScore = FMath::Abs(Sample.TimeFromNow - 0.35f);
                        if (TackleCandidateScore < BestScore)
                        {
                            BestScore = TackleCandidateScore;
                            TackleTarget = Sample.Location;
                            TackleContactTime = Sample.TimeFromNow;
                        }
                    }
                }
            }
        }
    }
    TryStartTackleTowardPredictedLocation(TackleTarget, TackleContactTime);
}

void AThirdPersonCppCharacter::RequestNormalPassFromTeammate()
{
	if (IsTackleActive() || IsTackleFallReactionActive())
	{
		return;
	}

	RequestPassFromTeammate(
		ESoccerHumanPassRequestType::Normal
	);
}

void AThirdPersonCppCharacter::RequestAerialPassFromTeammate()
{
	if (IsTackleActive() || IsTackleFallReactionActive())
	{
		return;
	}

	RequestPassFromTeammate(
		ESoccerHumanPassRequestType::AerialHeader
	);
}

void AThirdPersonCppCharacter::RequestPassFromTeammate(
	ESoccerHumanPassRequestType RequestType
)
{
	if (auto* Rondo = ASoccerRondoGameMode::Find(this)) { Rondo->TogglePassRequest(this, RequestType); return; }

    if (ASoccerTrainingMovementGameMode6B* Training = GetWorld()
        ? Cast<ASoccerTrainingMovementGameMode6B>(GetWorld()->GetAuthGameMode()) : nullptr)
    {
        if (Training->IsPassLesson6AO())
        {
            if ((Training->IsAerialPassLesson6AO() && RequestType == ESoccerHumanPassRequestType::AerialHeader) ||
                (Training->IsGroundPassLesson6AN() && RequestType == ESoccerHumanPassRequestType::Normal))
                Training->RequestGroundPass6AN();
            return;
        }
    }
	// The pass request is a persistent tactical state, not a one-frame action.
	// Always forward the key press so the same key can turn it off and the
	// other key can switch its type, even while another assisted action exists.
	if (!IsValid(MatchManager))
	{
		FindMatchManager();
	}

	if (!IsValid(MatchManager))
	{
		if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(
				-1,
				1.2f,
				FColor::Red,
				TEXT("No se encontro SoccerMatchManager")
			);
		}

		return;
	}

	if (
		IsValid(MatchManager) &&
		MatchManager->IsHumanThrowInMovementLocked(this)
	)
	{
		return;
	}

	MatchManager->ToggleHumanPassRequest(this, RequestType);
}

void AThirdPersonCppCharacter::HandleLeftClickTarget()
{
	if (IsTackleActive() || IsTackleFallReactionActive())
	{
		return;
	}

    if (ASoccerTrainingMovementGameMode6B* Training = GetWorld()
        ? Cast<ASoccerTrainingMovementGameMode6B>(GetWorld()->GetAuthGameMode()) : nullptr)
    {
        if (Training->IsPassLesson6AO())
        {
            if (!Training->CanCollectGroundPass6AN() && !Training->HasPendingAerialPass6AO1()) return;
            if (!HasHumanLogicalBallControl()) Training->RegisterGroundPassCollect6AN();
        }
    }

	if (!IsValid(MatchManager))
	{
		FindMatchManager();
	}

	// Throw-ins are deliberately not ordinary ball actions. During the human
	// execution window the left click only selects the throw target; all normal
	// chase/kick/tackle input remains locked by the restart system.
	if (
		IsValid(MatchManager) &&
		MatchManager->CanHumanThrowInTakerExecuteNow(this)
	)
	{
		FVector ThrowTarget;
		if (
			GetMouseFieldLocation(ThrowTarget) &&
			MatchManager->TryStartHumanThrowInToTarget(this, ThrowTarget)
		)
		{
			HideAutoPassTargetMarker();
			ShowReleaseTargetMarker(ThrowTarget);
		}
		return;
	}

	if (!IsHumanBallActionAllowedNow())
	{
		ClearBallActionsForMatchRestriction();
		return;
	}

	if (
		IsValid(MatchManager) &&
		MatchManager->IsPenaltyKickRestartActive() &&
		!MatchManager->IsHumanPenaltyTaker(this)
	)
	{
		return;
	}

	if (IsAerialActionLocked())
	{
		return;
	}

	if (SoccerControlState == ESoccerPlayerControlState::Kicking)
	{
		return;
	}

	// A human set-piece taker is already at a dead-ball restart: the first left click
	// must arm the actual pass/kick, not the generic "collect the loose ball"
	// action used in open play.
	if (
		IsValid(MatchManager) &&
		MatchManager->CanHumanFootRestartTakerExecuteNow(this)
	)
	{
		ArmChaseCancelIgnoreForCurrentMovementInput();
		StoreKickTarget(ESoccerPendingKickMode::KickAndFollow);
		return;
	}

	if (bIsHumanStealAttemptActive)
	{
		StoreKickTarget(ESoccerPendingKickMode::KickAndFollow);
		ArmChaseCancelIgnoreForCurrentMovementInput();

		if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(
				-1,
				1.0f,
				FColor::Cyan,
				TEXT("Destino de autopase guardado para despuï¿½s del robo")
			);
		}

		return;
	}

	if (SoccerControlState != ESoccerPlayerControlState::PossessingBall)
	{
		ASoccerAICharacter* OpponentPossessingAI =
			GetOpponentPossessingAICharacter();

		if (IsValid(OpponentPossessingAI))
		{
			bInitialClickControlledReceptionPending = false;
			StartHumanStealAttempt(OpponentPossessingAI);
			return;
		}
	}

	if (ControlledBall == nullptr)
	{
		if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(
				-1,
				1.5f,
				FColor::Red,
				TEXT("No se encontro SoccerBall en el nivel")
			);
		}

		return;
	}

	// Primer click izquierdo sin pelota:
	// solo va a buscar la pelota para dominarla.
	if (SoccerControlState == ESoccerPlayerControlState::Manual)
	{
		PendingKickMode = ESoccerPendingKickMode::None;
		PendingKickTarget = FVector::ZeroVector;

		ActivateHumanBallClaim();
		EnterChasingBall();
		bInitialClickControlledReceptionPending = true;
		HumanAerialNextRetry6AO1 = -1.f;
		if (bHumanAerialCalibrationLog6AO1) UE_LOG(LogTemp, Display, TEXT("[HumanAerial6AO1] REQUEST LEFT control pendingPass=%d"), HasPendingHumanAerialPass6AO1());

		/* First click asks for a controlled reception: chest, then soft head. */
		if (!TryStartHumanAerialApproach(
			ESoccerAerialActionIntent::Control
		))
		{
			TryStartHumanAerialApproach(
				ESoccerAerialActionIntent::Automatic
			);
		}
		ArmChaseCancelIgnoreForCurrentMovementInput();

		if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(
				-1,
				1.2f,
				FColor::Yellow,
				TEXT("Primer click: yendo a buscar la pelota")
			);
		}

		return;
	}

	// Segundo click izquierdo mientras ya va hacia la pelota:
	// ahora sï¿½ marca destino y prepara KickAndFollow.
	if (SoccerControlState == ESoccerPlayerControlState::ChasingBall)
	{
		StoreKickTarget(ESoccerPendingKickMode::KickAndFollow);
		ArmChaseCancelIgnoreForCurrentMovementInput();

		if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(
				-1,
				1.2f,
				FColor::Cyan,
				TEXT("Segundo click: patear y seguir al llegar")
			);
		}

		return;
	}

	// Si ya domina la pelota:
	// click izquierdo = marcar destino, patear y seguir.
	if (SoccerControlState == ESoccerPlayerControlState::PossessingBall)
	{
		ArmChaseCancelIgnoreForCurrentMovementInput();
		StoreKickTarget(ESoccerPendingKickMode::KickAndFollow);
		return;
	}
}

void AThirdPersonCppCharacter::StartChargedKickRelease()
{
	if (IsTackleActive() || IsTackleFallReactionActive())
	{
		return;
	}

	if (!IsHumanBallActionAllowedNow())
	{
		ClearBallActionsForMatchRestriction();
		return;
	}

	if (IsValid(MatchManager) && MatchManager->IsPenaltyKickRestartActive())
	{
		if (
			!MatchManager->IsHumanPenaltyTaker(this) ||
			MatchManager->GetMatchPlayState() !=
				ESoccerMatchPlayState::PenaltyKickTaking
		)
		{
			return;
		}

		// During a penalty this button is only the normal charged shot.
		// Do not arm the jump-header planner for the stationary ball.
		bIsChargingKickRelease = true;
		KickChargeStartTime = GetWorld()->GetTimeSeconds();
		return;
	}

	if (
		IsValid(MatchManager) &&
		MatchManager->CanHumanFootRestartTakerExecuteNow(this)
	)
	{
		if (SoccerControlState == ESoccerPlayerControlState::Kicking)
		{
			return;
		}

		// This is a stationary set piece, so right click
		// charges a normal ground kick instead of arming aerial interception logic.
		bIsChargingKickRelease = true;
		KickChargeStartTime = GetWorld()->GetTimeSeconds();
		return;
	}

	if (IsAerialActionLocked())
	{
		return;
	}

	if (SoccerControlState == ESoccerPlayerControlState::Kicking)
	{
		return;
	}

	if (ASoccerRondoGameMode::Find(this))
	{
		RondoReleasedKickDeadline10 = -1.f;
		HideReleaseTargetMarker();
	}
	bIsChargingKickRelease = true;
	KickChargeStartTime = GetWorld()->GetTimeSeconds();

	/*
	 * A jump header cannot wait for button release: the animation reaches the
	 * head contact about 1.23 seconds after it begins. Arm and search on press,
	 * while release remains responsible for final aim and power.
	 */
    Gate7616=FShotGate7616();
    bRetriedRunning7613=false;
    SetupUntil76131=-1.f;
    if (Stride75.Mode==3 && Early91.Instance!=INDEX_NONE) EndLeadUC68791(TEXT("CHARGING7612"));
#if WITH_EDITOR && WITH_EDITORONLY_DATA
    ++Charge7612;
    bLoggedHold7612=false;
    SOCCER_TRACE_EVENT83(this,0,INDEX_NONE,TEXT("HUMAN_UC7612_PRESS"),
        FString::Printf(TEXT("chargeId=%u order=%u pending=%d state=%d"),Charge7612,OrderUC741,
        int(PendingKickMode),int(SoccerControlState)));
#endif
	const bool bArmedAerial6AO1 = ArmHumanJumpHeaderRequestFromCurrentInput();
    if (!bArmedAerial6AO1) ReplaceGroundShotUC76132();
	if (bHumanAerialCalibrationLog6AO1 && !bArmedAerial6AO1 && (HasPendingHumanAerialPass6AO1() || HasHumanAirborneBall6AO1()))
		UE_LOG(LogTemp, Display, TEXT("[HumanAerial6AO1] RIGHT NOT ARMED state=%d pendingPass=%d"), int32(SoccerControlState), HasPendingHumanAerialPass6AO1());
}

void AThirdPersonCppCharacter::FinishChargedKickRelease()
{
	if (IsTackleActive() || IsTackleFallReactionActive())
	{
		return;
	}

	if (!IsHumanBallActionAllowedNow())
	{
		ClearBallActionsForMatchRestriction();
		return;
	}

	if (
		IsValid(MatchManager) &&
		MatchManager->IsPenaltyKickRestartActive() &&
		!MatchManager->IsHumanPenaltyTaker(this)
	)
	{
		bIsChargingKickRelease = false;
		return;
	}

	if (!bIsChargingKickRelease)
	{
		return;
	}

#if WITH_EDITOR && WITH_EDITORONLY_DATA
    ShotAuditUC683=FShotAuditUC683();
#endif
	const float ChargePercent = GetCurrentKickChargePercent();
	bIsChargingKickRelease = false;

#if WITH_EDITOR && WITH_EDITORONLY_DATA
    SOCCER_TRACE_EVENT83(this,0,INDEX_NONE,TEXT("HUMAN_UC7612_RELEASE"),
        FString::Printf(TEXT("chargeId=%u order=%u charge=%.4f state=%d header=%d held=%d"),
        Charge7612,OrderUC741,ChargePercent,int(SoccerControlState),int(bHumanJumpHeaderRequestActive),int(bLoggedHold7612)));
#endif
	const float ChargedHorizontalSpeed = FMath::Lerp(
		KickChargeMinHorizontalSpeed,
		KickChargeMaxHorizontalSpeed,
		ChargePercent
	);

	bHasPendingKickHorizontalSpeedOverride = true;
	PendingKickHorizontalSpeedOverride = ChargedHorizontalSpeed;
	if (ASoccerRondoGameMode::Find(this))
	{
		RondoReleasedKickDeadline10 = GetWorld()->GetTimeSeconds() + FMath::Max(0.1f, KickTargetMarkerLifeTime);
		RondoNextStealRetry10 = -1.f;
		UE_LOG(LogTemp,Display,TEXT("[Rondo10] SHOT RELEASE timeout=%.2f power=%.1f"),FMath::Max(0.1f,KickTargetMarkerLifeTime),ChargedHorizontalSpeed);
	}

	/*
	 * The montage may already be queued or even playing because the request was
	 * armed on press. Release is still allowed to finalize the outgoing target
	 * and power until the actual head contact occurs.
	 */
	if (bHumanJumpHeaderRequestActive)
	{
		FVector FieldLocation;

		if (GetMouseFieldLocation(FieldLocation))
		{
			PendingKickTarget = FieldLocation;
			PendingKickMode = ESoccerPendingKickMode::KickAndRelease;
			HideAutoPassTargetMarker();
			ShowReleaseTargetMarker(PendingKickTarget);
		}

		ArmChaseCancelIgnoreForCurrentMovementInput();

		if (!IsAerialActionLocked() &&
			(!HasPendingHumanAerialPass6AO1()))
		{
			TryStartOrUpdateHumanJumpHeaderRequest(
				PendingKickTarget,
				PendingKickHorizontalSpeedOverride
			);
		}

		return;
	}

	if (IsAerialActionLocked())
	{
		return;
	}

	if (SoccerControlState == ESoccerPlayerControlState::Kicking)
	{
		return;
	}

	// Caso 1:
	// Ya esta corriendo a robar por click izquierdo.
	// Entonces el click derecho sirve para guardar destino verde release.
	if (bIsHumanStealAttemptActive)
	{
		StoreKickTarget(ESoccerPendingKickMode::KickAndRelease);
		ArmChaseCancelIgnoreForCurrentMovementInput();
		return;
	}

	// Caso 2:
	// No tiene pelota, pero un bot rival si.
	// El click derecho inicia intento de robo y guarda destino verde.
	if (SoccerControlState != ESoccerPlayerControlState::PossessingBall)
	{
		ASoccerAICharacter* OpponentPossessingAI =
			GetOpponentPossessingAICharacter();

		if (IsValid(OpponentPossessingAI))
		{
			StartHumanStealAttempt(OpponentPossessingAI);

			// StartHumanStealAttempt limpia pendientes.
			bHasPendingKickHorizontalSpeedOverride = true;
			PendingKickHorizontalSpeedOverride = ChargedHorizontalSpeed;

			StoreKickTarget(ESoccerPendingKickMode::KickAndRelease);
			ArmChaseCancelIgnoreForCurrentMovementInput();
			return;
		}
	}

	// Flujo generico de disparo/patada cargada.
	StoreKickTarget(ESoccerPendingKickMode::KickAndRelease);
	ArmChaseCancelIgnoreForCurrentMovementInput();
}

float AThirdPersonCppCharacter::GetCurrentKickChargePercent() const
{
	if (!bIsChargingKickRelease)
	{
		return 0.0f;
	}

	const float SafeFullTime = FMath::Max(0.01f, KickChargeFullTime);

	const float HeldTime =
		GetWorld()->GetTimeSeconds() - KickChargeStartTime;

	return FMath::Clamp(HeldTime / SafeFullTime, 0.0f, 1.0f);
}

bool AThirdPersonCppCharacter::GetKickChargePercent(float& OutPercent) const
{
	if (!bIsChargingKickRelease)
	{
		OutPercent = 0.0f;
		return false;
	}

	OutPercent = GetCurrentKickChargePercent();
	return true;
}

void AThirdPersonCppCharacter::StoreKickTarget(ESoccerPendingKickMode KickMode)
{
	if (!IsHumanBallActionAllowedNow())
	{
		ClearBallActionsForMatchRestriction();
		return;
	}

	FVector FieldLocation;

	if (!GetMouseFieldLocation(FieldLocation))
	{
		if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(
				-1,
				1.0f,
				FColor::Red,
				TEXT("No se pudo seleccionar un punto del campo")
			);
		}

		return;
	}

	// A valid set-piece target is the human equivalent of the AI committing its
	// receiver. Freeze only the bots' live plans; the human remains fully manual.
	if (
		IsValid(MatchManager) &&
		MatchManager->CanHumanFootRestartTakerExecuteNow(this)
	)
	{
		MatchManager->CommitActiveRestartLivePositioningForHumanAction();
	}

    ResetLateralAutoPass3431053853();
    Gate7616=FShotGate7616();
	CancelTurnPreparation343102(TEXT("NEW_TARGET"));
	AutoPassPreparation34310532.ResetOrder();
	ResetFirstReverseOrder34310538522();
	ResetPreBrakeTurn34310();
	CancelReceptionCarryForAction34392(TEXT("CLICK"));
	ResetAutoPassRecovery34392(TEXT("NEW_TARGET"));
	ResetAutoPassDestination34393();
	ResetFreeShotPlan6AO5();

	// A valid follow-up click replaces the first-click reception with the
	// requested kick/pass action.
	bInitialClickControlledReceptionPending = false;

	// StoreKickTarget is reached only from the left/right click handlers. Once
	// the field target is valid, the human owns this recovery attempt until the
	// action finishes or manual input cancels it.
	ActivateHumanBallClaim();

	/*
	 * While an assisted jump header is already queued, another click only
	 * updates the outgoing target/mode. It must not replace the jumping plan
	 * with a standing reception. A left click can therefore request follow-up
	 * after the header, while a charged release updates target and power.
	 */
	if (
		bHumanJumpHeaderRequestActive &&
		(IsAerialActionApproaching() || IsAerialActionWaitingToStart()) &&
		GetActiveAerialActionType() ==
			ESoccerAerialActionType::JumpHeaderKick
	)
	{
		PendingKickTarget = FieldLocation;
		PendingKickMode = KickMode;

		HideAutoPassTargetMarker();
		HideReleaseTargetMarker();

		if (PendingKickMode == ESoccerPendingKickMode::KickAndFollow)
		{
			ShowAutoPassTargetMarker(PendingKickTarget);
		}
		else
		{
			ShowReleaseTargetMarker(PendingKickTarget);
		}

		ArmChaseCancelIgnoreForCurrentMovementInput();
		return;
	}

	/*
	 * A charged right-button release prefers a synchronized jump header.
	 * If it is physically unavailable, the shared standing redirect can be
	 * selected on release; ordinary ground-kick behavior remains the fallback.
	 */
	const bool bExplicitJumpHeaderRequest =
		KickMode == ESoccerPendingKickMode::KickAndRelease &&
		bHasPendingKickHorizontalSpeedOverride &&
		PendingKickHorizontalSpeedOverride > 0.0f &&
		SoccerControlState != ESoccerPlayerControlState::PossessingBall &&
		!bIsHumanStealAttemptActive;

	if (
		bExplicitJumpHeaderRequest &&
		TryStartOrUpdateHumanJumpHeaderRequest(
			FieldLocation,
			PendingKickHorizontalSpeedOverride
		)
	)
	{
		return;
	}

	PendingKickTarget = FieldLocation;
	PendingKickMode = KickMode;
#if WITH_EDITOR && WITH_EDITORONLY_DATA
    ++OrderUC741;
#endif
    SOCCER_TRACE_EVENT83(this,ChainedAutoPassSequence3439,INDEX_NONE,TEXT("HUMAN_INTENT"),FString::Printf(TEXT("chain=%u mode=%d target=%s velocity=%s"),ChainedAutoPassSequence3439,static_cast<int32>(KickMode),*FieldLocation.ToString(),*GetVelocity().ToString()));
    CaptureLateralAutoPass3431053853();
    if (!IsUC11ReverseOrder(PendingKickTarget) && IsFirstReverseAutoPass34310538521())
    {
        bFirstReverseIntent34310538522=true;
        FirstReverseBall34310538522=ControlledBall;
        FirstReverseTarget34310538522=PendingKickTarget;
        if (bLogHumanStrictTurn343105385)
            UE_LOG(LogTemp,Display,TEXT("[HumanFirst34310538522] INTENT p=%.0f"),GetVelocity().Size2D());
    }

	if (
		KickMode == ESoccerPendingKickMode::KickAndFollow &&
        !IsUC11ReverseOrder(PendingKickTarget) &&
		SoccerControlState != ESoccerPlayerControlState::PossessingBall &&
		IsValid(ControlledBall)
	)
	{
		/*
		 * Left-click remains the finesse request: passive standing redirect
		 * first, with an uncharged jump header only as a physical fallback.
		 */
		const ESoccerAerialActionIntent PrimaryIntent =
			ESoccerAerialActionIntent::StandingHeaderRedirect;
		const ESoccerAerialActionIntent FallbackIntent =
			ESoccerAerialActionIntent::ActiveHeader;

		bool bPrimaryQueued = false;

		if (IsAerialActionApproaching() || IsAerialActionWaitingToStart())
		{
			bPrimaryQueued = TryChangeQueuedAerialActionIntent(
				PrimaryIntent
			);

			if (!bPrimaryQueued)
			{
				TryChangeQueuedAerialActionIntent(FallbackIntent);
			}
		}
		else
		{
			bPrimaryQueued = TryStartHumanAerialApproach(
				PrimaryIntent
			);

			if (!bPrimaryQueued)
			{
				TryStartHumanAerialApproach(FallbackIntent);
			}
		}
	}

	if (PendingKickMode == ESoccerPendingKickMode::KickAndFollow)
	{
		ShowAutoPassTargetMarker(PendingKickTarget);
	}
	else if (PendingKickMode == ESoccerPendingKickMode::KickAndRelease)
	{
		ShowReleaseTargetMarker(PendingKickTarget);
	}

	if (SoccerControlState == ESoccerPlayerControlState::PossessingBall)
	{
		if (ControlledBall == nullptr)
		{
			EnterManualControl();
			return;
		}

		const float DistanceToBall = FVector::Dist2D(
			GetActorLocation(),
			ControlledBall->GetActorLocation()
		);

		if (DistanceToBall <= KickExecutionDistance ||
			(bImmediatePassKickImpact6AO55 && PendingKickMode == ESoccerPendingKickMode::KickAndFollow &&
			 IsBallWithinHumanFootPhysicalContact(ControlledBall)))
		{
			ExecutePendingKick();
		}
		else
		{
			EnterChasingBall();

			if (GEngine)
			{
				const FString Message =
					KickMode == ESoccerPendingKickMode::KickAndFollow
					? TEXT("Objetivo guardado: buscando pelota para auto-pase")
					: TEXT("Objetivo guardado: buscando pelota para disparo");

				GEngine->AddOnScreenDebugMessage(
					-1,
					1.2f,
					FColor::Cyan,
					Message
				);
			}
		}
	}
	else if (SoccerControlState == ESoccerPlayerControlState::ChasingBall)
	{
		if (GEngine)
		{
			const FString Message =
				KickMode == ESoccerPendingKickMode::KickAndFollow
				? TEXT("Objetivo guardado: patear y seguir")
				: TEXT("Objetivo guardado: patear y soltar control");

			GEngine->AddOnScreenDebugMessage(
				-1,
				1.2f,
				FColor::Cyan,
				Message
			);
		}
	}
	else if (SoccerControlState == ESoccerPlayerControlState::Manual)
	{
		EnterChasingBall();

		if (GEngine)
		{
			const FString Message =
				KickMode == ESoccerPendingKickMode::KickAndFollow
				? TEXT("Objetivo guardado: yendo a la pelota para patear y seguir")
				: TEXT("Objetivo guardado: yendo a la pelota para patear y soltar control");

			GEngine->AddOnScreenDebugMessage(
				-1,
				1.2f,
				FColor::Yellow,
				Message
			);
		}
	}
}

bool AThirdPersonCppCharacter::GetMouseFieldLocation(FVector& OutLocation) const
{
	const APlayerController* PlayerController = Cast<APlayerController>(Controller);

	if (PlayerController == nullptr)
	{
		return false;
	}

	float ScreenX = 0.0f;
	float ScreenY = 0.0f;

	// Match and autopass training both target the virtual green aiming reticle.
	// Its X stays centered while vertical mouse input adjusts its Y.
	if (!GetAimCursorScreenPosition(ScreenX, ScreenY))
	{
		return false;
	}

	FVector WorldLocation;
	FVector WorldDirection;

	const bool bDeprojected = PlayerController->DeprojectScreenPositionToWorld(
		ScreenX,
		ScreenY,
		WorldLocation,
		WorldDirection
	);

	if (!bDeprojected)
	{
		return false;
	}

	const FVector TraceStart = WorldLocation;
	const FVector TraceEnd = TraceStart + WorldDirection * 50000.0f;

	FHitResult Hit;

	FCollisionQueryParams QueryParams;
	QueryParams.AddIgnoredActor(this);

	const bool bHit = GetWorld()->LineTraceSingleByChannel(
		Hit,
		TraceStart,
		TraceEnd,
		ECC_Visibility,
		QueryParams
	);

	if (!bHit)
	{
		return false;
	}

	OutLocation = Hit.ImpactPoint;
	return true;
}

void AThirdPersonCppCharacter::ExecutePendingKick()
{
    if (StopStaleShotUC7616()) return;
    if (bLateralFlight3431053853) return;
	if (AutoPassPreparation34310532.IsActive()) return;

	if (ControlledBall == nullptr)
	{
		LogHumanPossessionDebugEvent(
			TEXT("KICK_ABORT"),
			TEXT("ControlledBallMissingBeforeKick")
		);
		EnterManualControl();
		return;
	}

	if (!IsValid(MatchManager))
	{
		FindMatchManager();
	}

	if (
		IsValid(MatchManager) &&
		!MatchManager->CanCharacterTouchBallNow(this)
	)
	{
		LogHumanPossessionDebugEvent(
			TEXT("KICK_ABORT"),
			TEXT("MatchRulesBlockedBeforeKick")
		);
		PendingKickMode = ESoccerPendingKickMode::None;
		bHasPendingKickHorizontalSpeedOverride = false;
		PendingKickHorizontalSpeedOverride = 0.0f;
		EnterManualControl();
		return;
	}

	if (HasRondoReleasedKick10())
		if (auto* Rondo = ASoccerRondoGameMode::Find(this))
			if (!Rondo->CanHumanClaim(this))
			{
				EnterChasingBall();
				ActivateHumanBallClaim();
				return;
			}

	const bool bHumanRestartExecution =
		IsValid(MatchManager) &&
		MatchManager->CanHumanFootRestartTakerExecuteNow(this);

    // All grounded entry points, including steals and prepared touches.
    if (SoccerChargeUC7612::Hold(Stride75.Mode,bIsChargingKickRelease,
        PendingKickMode==ESoccerPendingKickMode::KickAndRelease,bHumanRestartExecution))
    {
#if WITH_EDITOR && WITH_EDITORONLY_DATA
        if (!bLoggedHold7612)
        {
            bLoggedHold7612=true;
            SOCCER_TRACE_EVENT83(this,0,INDEX_NONE,TEXT("HUMAN_UC7612_HOLD"),
                FString::Printf(TEXT("chargeId=%u order=%u route=EXECUTE charge=%.4f distance=%.2f"),
                Charge7612,OrderUC741,GetCurrentKickChargePercent(),
                FVector::Dist2D(GetActorLocation(),ControlledBall->GetActorLocation())));
        }
#endif
        return;
    }
	const bool bImmediateChargedShot6AO54 = bImmediateChargedFootShot6AO54 &&
		!bHumanRestartExecution && !bIsChargingKickRelease &&
		PendingKickMode == ESoccerPendingKickMode::KickAndRelease && bHasPendingKickHorizontalSpeedOverride;
	if (bImmediateChargedShot6AO54 && !CanExecuteImmediateChargedFootShot6AO54())
	{
		// Direct callers (including possession on mouse release) must use the
		// same live contact gate. Keep aim/charge and let the chase handle a turn.
		if (SoccerControlState != ESoccerPlayerControlState::ChasingBall) EnterChasingBall();
		return;
	}

	const bool bPlannedFreeShot6AO5 = !bImmediateChargedShot6AO54 && bFreeShotCommit6AO5 && bFreeShotPlanValid6AO5 &&
		bFreeShotPrepared6AO5 && !bHumanRestartExecution &&
		SoccerControlState == ESoccerPlayerControlState::ChasingBall &&
		PendingKickMode == ESoccerPendingKickMode::KickAndRelease && bHasPendingKickHorizontalSpeedOverride;

	// DistanceToBall is intentionally evaluated in 2D while chasing. Therefore
	// ExecutePendingKick must independently reject a foot action when the ball
	// is still overhead. Preserve the pending intent so it can be reconsidered
	// when the physical ball returns to a playable height.
	if (
		!bHumanRestartExecution && !(bPlannedFreeShot6AO5 && FreeShotMontage6AO5) &&
		!IsBallWithinHumanFootPhysicalContact(ControlledBall)
	)
	{
		LogHumanPossessionDebugEvent(
			TEXT("KICK_WAIT"),
			TEXT("FootContactMissingBeforeKick")
		);
		EnterChasingBall();
		return;
	}

    const bool bUC11FinalOrder=PendingKickMode==ESoccerPendingKickMode::KickAndFollow && IsUC11ReverseOrder(PendingKickTarget);
    if (PendingKickMode==ESoccerPendingKickMode::KickAndFollow && bUC11LongReverse &&
        (UpdateUC11ReversePreparation() || !bUC11FinalOrder || !IsUC11FinalAligned(PendingKickTarget) ||
        !CheckHumanFootGeometry3433(TEXT("UC11_FINAL_ENTRY"),true))) return;

	// Open-play turn montages get first refusal, before immediate self-passes.
	// A completed fallback setup must not start the same rejected turn again.
    if (!bUC11FinalOrder && !bHumanRestartExecution && !bPlannedFreeShot6AO5 &&
        TryPlanFirstReverseAutoPass34310538521(true)) return;
	if (!bUC11FinalOrder && !bHumanRestartExecution && !bPlannedFreeShot6AO5 &&
		!bHumanDribbleRepositionPreparedTouch && AutoPassRetryUntil34392 < 0.f &&
        !IsFirstReverseAutoPass34310538521() &&
		(TryStartStrongRunDribbleTurnForPendingKick() || TryPlanNormalAutoPass343104(TEXT("RUN_CONTACT"))))
	{
		if (bLogHumanTurnContactNotify34)
			UE_LOG(LogTemp, Display, TEXT("[HumanTurn3432] %s d=%.1f cap=%.1f"),
				AutoPassPreparation34310532.IsActive() ? TEXT("PREP") : (bHumanDribbleRepositioningBehindBall ? TEXT("SETUP") :
                    (HumanTurnId34!=0 && LastPreparedTurn34310538524==HumanTurnId34 && SoccerControlState==ESoccerPlayerControlState::DribbleTurning ? TEXT("TURN_PREPARED") : TEXT("TURN_FIRST"))), FVector::Dist2D(GetActorLocation(), ControlledBall->GetActorLocation()), GetHumanFootImpactMaxDistance3432());
		return;
	}

    // Direct turn planning has priority. A valid chained reverse order may
    // instead spend its single short lateral touch before the ordinary kick.
    if (!bUC11FinalOrder && !bHumanRestartExecution && !bPlannedFreeShot6AO5 && TryLateralAutoPass3431053853()) return;
	const bool bImmediateAutoPass6AO55 = !bHumanRestartExecution && CanExecuteImmediateAutoPass6AO55();

	const bool bUseChargedTrajectory =
		bHasPendingKickHorizontalSpeedOverride &&
		PendingKickMode == ESoccerPendingKickMode::KickAndRelease;

	float HorizontalSpeedToUse = TargetKickHorizontalSpeed;

	if (
		bUseChargedTrajectory &&
		!bHumanRestartExecution && !(bPlannedFreeShot6AO5 && FreeShotMontage6AO5) &&
		!IsChargedKickBallPositionAligned(
			ControlledBall->GetActorLocation(), PendingKickTarget
		)
	)
	{
		// Preserve charge/aim and pursue the REAL ball rather than launching
		// from behind or beside the human. Never stop or teleport the ball.
		LogHumanPossessionDebugEvent(
			TEXT("KICK_WAIT"),
			TEXT("ChargedKickNeedsFootAlignment")
		);
		EnterChasingBall();
		FVector Direction = PendingKickTarget - ControlledBall->GetActorLocation();
		Direction.Z = 0.0f;
		Direction = Direction.GetSafeNormal();
		if (
			!Direction.IsNearlyZero() &&
			IsBallWithinHumanFootPhysicalContact(ControlledBall)
		)
		{
			StartHumanDribbleReposition(
				Direction,
				ControlledBall->GetActorLocation(),
				TEXT("ChargedKickFootAlignment")
			);
		}
		return;
	}

	UAnimMontage* KickMontage = bPlannedFreeShot6AO5 ? FreeShotMontage6AO5 : SelectKickMontageForTarget(
		PendingKickTarget,
		HorizontalSpeedToUse
	);

    // Settle before playing a swing when a slow ball is beside the body.
    // Bound the turn and reselect from the live pose on the next tick.
    const bool bImmediate76131=Stride75.Mode==3 && bImmediateChargedShot6AO54 &&
        bUseChargedTrajectory && CVarShotWaitUC682.GetValueOnGameThread()!=0;
    const bool bRunClip76131=KickMontage && (KickMontage==RunningLeftLegPassMontage ||
        KickMontage==RunningRightLegPassMontage || KickMontage==RunningLeftLegSidePassMontage ||
        KickMontage==RunningRightLegSidePassMontage);
    if (bImmediate76131 && (bRunClip76131 || SetupUntil76131>=0.f) && KickMontage &&
        Early91.Instance==INDEX_NONE && SoccerControlState==ESoccerPlayerControlState::ChasingBall &&
        GetCharacterMovement() && GetWorld() && IsValid(ControlledBall))
    {
        const FVector Delta76131=ControlledBall->GetActorLocation()-GetActorLocation();
        const float Front76131=FVector::DotProduct(Delta76131,GetActorForwardVector().GetSafeNormal2D());
        const float Side76131=FVector::DotProduct(Delta76131,GetActorRightVector().GetSafeNormal2D());
        const float Now76131=GetWorld()->GetTimeSeconds();
        if (SoccerContactUC76131::NeedsSetup(ControlledBall->GetBallPhysicsVelocity().Size2D(),Front76131,Side76131)
            && Delta76131.Size2D()>1.f)
        {
            if (SetupUntil76131<0.f) SetupUntil76131=Now76131+.18f;
            const float Yaw76131=GetActorRotation().Yaw;
            const float Aim76131=(PendingKickTarget-ControlledBall->GetActorLocation()).Rotation().Yaw;
            const float Goal76131=Aim76131+FMath::Clamp(FMath::FindDeltaAngleDegrees(Aim76131,
                Delta76131.Rotation().Yaw),-87.f,87.f);
            if (Now76131<SetupUntil76131 && FMath::Abs(FMath::FindDeltaAngleDegrees(Yaw76131,Goal76131))>2.f)
            {
                const float Step76131=FMath::Max(90.f,FMath::Abs(GetCharacterMovement()->RotationRate.Yaw))*
                    FMath::Clamp(GetWorld()->GetDeltaSeconds(),0.f,.05f);
                ConsumeMovementInputVector();
                GetCharacterMovement()->StopMovementImmediately();
                SetActorRotation(FRotator(0.f,FMath::FixedTurn(Yaw76131,Goal76131,Step76131),0.f));
                SOCCER_TRACE_EVENT83(this,0,INDEX_NONE,TEXT("HUMAN_UC76131_SETUP"),
                    FString::Printf(TEXT("front=%.2f side=%.2f"),Front76131,Side76131));
                return;
            }
        }
    }

    // Only the committed immediate human shot may change feet. Keep the planned
    // pose, AI, restarts, self-passes and long Strike montages independent.
    UAnimMontage* const Original86=KickMontage;
    float Angle86=0.f,Speed86=0.f,Feet86[2]={-999.f,-999.f};
    const TCHAR* Decision86=TEXT("FAMILY");
    const TCHAR* Wait861=TEXT("NOT_EVALUATED");
    const bool bEnabled861=CVarWaitLegUC687861.GetValueOnGameThread()!=0;
    bool bLegacy861=false,bWouldSwitch861=false;
    const float Step861=GetWorld()?GetWorld()->GetDeltaSeconds():0.f;
    float Reduced861=0.f;
    if (bImmediateChargedShot6AO54 && bUseChargedTrajectory && Original86 && IsValid(ControlledBall))
    {
        const FVector Aim86=(PendingKickTarget-ControlledBall->GetActorLocation()).GetSafeNormal2D();
        const FVector Face86=GetActorForwardVector().GetSafeNormal2D();
        Angle86=FMath::RadiansToDegrees(FMath::Atan2(FVector::CrossProduct(Face86,Aim86).Z,
            FVector::DotProduct(Face86,Aim86)));
        Speed86=ControlledBall->GetBallPhysicsVelocity().Size2D();
        UAnimMontage* const Pairs86[][2]={
            {RunningLeftLegPassMontage,RunningRightLegPassMontage},
            {StandLeftLegPassMontage,StandRightLegPassMontage},
            {RunningLeftLegSidePassMontage,RunningRightLegSidePassMontage},
            {StandLeftLegSidePassMontage,StandRightLegSidePassMontage}};
        const int32 Same86=Angle86<0.f?0:1;
        UAnimMontage* Other86=nullptr;
        int32 Matches86=0;
        for (const auto& Pair86:Pairs86)
        {
            if (Pair86[Same86]==Original86) ++Matches86;
            if (Pair86[1-Same86]==Original86) { ++Matches86; Other86=Pair86[Same86]; }
        }
        float Near86=0.f;
        if (!CVarOutsideUC68786.GetValueOnGameThread()) Decision86=TEXT("OFF");
        else if (Aim86.IsNearlyZero() || Face86.IsNearlyZero() || Angle86==0.f || FMath::Abs(Angle86)>45.f)
            Decision86=TEXT("ANGLE");
        else if (Matches86!=1 || !IsValid(Other86) || Other86==Original86 ||
            Other86->GetPlayLength()<=0.f || Other86->GetSkeleton()!=Original86->GetSkeleton())
            Decision86=TEXT("FAMILY");
        else if (!ReadShotGapUC682(GetMesh(),ControlledBall,Near86,Feet86)) Decision86=TEXT("POSE");
        else
        {
            const float Cross861=Feet86[1-Same86],Same861=Feet86[Same86];
            bLegacy861=PreferOutsideUC68786(Angle86,Speed86,Cross861,Same861);
            Wait861=TEXT("GAP");
            if (bLegacy861) Wait861=TEXT("LEGACY");
            else if (Speed86<1.f) Wait861=TEXT("STILL");
            else if (CandidateUC687861(Angle86,Speed86,Cross861,Same861))
            {
                // The special Running Side reach and lateral windows require
                // a live montage. Leave those families to their existing gate.
                const FVector Velocity861=ControlledBall->GetBallPhysicsVelocity();
                if (Original86==RunningLeftLegSidePassMontage || Original86==RunningRightLegSidePassMontage)
                    Wait861=TEXT("SIDE");
                else if (!(Step861>0.f && Step861<=.050f) || Velocity861.ContainsNaN() ||
                    FMath::Abs(Velocity861.Z)>10.f || !GetCapsuleComponent() ||
                    !CVarShotWaitUC682.GetValueOnGameThread() ||
                    !IsBallWithinHumanFootPhysicalContact(ControlledBall) ||
                    !IsChargedKickBallPositionAligned(ControlledBall->GetActorLocation(),PendingKickTarget))
                    Wait861=TEXT("STATE");
                else if (Speed86>=500.f)
                {
                    Wait861=TEXT("FAST");
                    bWouldSwitch861=true;
                }
                else if (CanHumanChargedKickContactBallAtImpact(ControlledBall,PendingKickTarget,Step861))
                    Wait861=TEXT("NORMAL");
                else
                {
                    // For frontal passes with both feet beyond 10 cm, a failed
                    // normal reserve also rules out the standard UC68785 window.
                    Reduced861=ReserveUC6873(Original86,Near86,0.f,Step861,true,&PendingKickTarget);
                    bWouldSwitch861=Reduced861<=0.f;
                    Wait861=bWouldSwitch861?TEXT("RISK"):TEXT("REDUCED");
                }
            }
            if (bLegacy861 || (bEnabled861 && bWouldSwitch861))
            {
                KickMontage=Other86;
                Decision86=TEXT("SWITCH");
            }
            else Decision86=TEXT("KEEP");
        }
    }

    if (bImmediate76131 && EnabledUC7616(Stride75.Mode) && UsePowerVisualUC7614() && KickMontage)
    {
        UAnimMontage* const Before16=KickMontage;
        if (PrepareShotUC7616(KickMontage)) return;
        // Even a missing forecast or a leg switch must not replay the same failed setup.
        if (EnabledUC7617(Stride75.Mode) && RepeatedShotUC7617(KickMontage) &&
            GetWorld() && GetCharacterMovement() && GetCharacterMovement()->IsMovingOnGround() &&
            !IsPlayingRootMotion() && Early91.Instance==INDEX_NONE)
        {
            float Near17=0.f,Feet17[2]={};
            const int32 Leg17=(KickMontage==RunningLeftLegPassMontage || KickMontage==RunningLeftLegSidePassMontage ||
                KickMontage==StandLeftLegPassMontage || KickMontage==StandLeftLegSidePassMontage)?0:1;
            if (!ReadShotGapUC682(GetMesh(),ControlledBall,Near17,Feet17) || Feet17[Leg17]>10.f)
            {
                AdjustShotUC7617(ControlledBall->GetActorLocation());
                return;
            }
        }
        if (KickMontage!=Before16) Decision86=TEXT("SWITCH7616");
    }

    // Long self-pass with no active preparation: do not launch a target kick
    // through the player merely because a legacy route skipped UC1.2.
    if (bUseUC11LongReversePreparation && !bUC11FinalOrder && !bHumanRestartExecution && AutoPassRetryUntil34392<0.f &&
        !bLateralUsed3431053853 &&
        PendingKickMode==ESoccerPendingKickMode::KickAndFollow && CanUseHumanStrictTurn343105385() &&
        ControlledBall->IsNearGroundForPrediction() && FVector::Dist2D(PendingKickTarget,ControlledBall->GetActorLocation())>=600.f &&
        ControlledBall->WouldTargetKickCrossOwnBody22(this,PendingKickTarget,HorizontalSpeedToUse,TargetKickMinTravelTime,TargetKickMaxTravelTime))
    {
        SOCCER_TRACE_EVENT83(this,ChainedAutoPassSequence3439,INDEX_NONE,TEXT("HUMAN_ORDER_UC13_BLOCK"),FString(TEXT("route=PRE_MONTAGE reason=SELF_PATH")));
        if (BeginUC131SelfPathPreparation(TEXT("PRE_MONTAGE"))) return;
        // Ineligible context (e.g. disabled assist) must not launch the ball.
        EndAutoPassRecovery34392(TEXT("UC131_PREP_CONTEXT"),true);
        return;
    }

	// Si es disparo cargado, la carga manda sobre cualquier ajuste
	// que haya hecho SelectKickMontageForTarget.
	if (bUseChargedTrajectory)
	{
		HorizontalSpeedToUse = GetDistanceAdjustedChargedKickSpeed(
			PendingKickHorizontalSpeedOverride,
			PendingKickTarget
		);
	}

	// HumanTurn3434: keep the original intent until there is actual live
	// geometry for a montage-free self pass. Rules and strong turns have
	// already had first refusal. No changes to charged shots or restarts.
	const bool bDirectAuto3434 = KickMontage == nullptr && !bHumanRestartExecution &&
		!bIsHumanStealAttemptActive && !IsAerialActionQueuedOrPlaying() &&
		PendingKickMode == ESoccerPendingKickMode::KickAndFollow &&
		IsValid(LocomotionContact34223) && LocomotionContact34223->bRequireDirectAutoPassGeometry3434 &&
		GetWorld() && GetCharacterMovement() && GetCharacterMovement()->IsMovingOnGround();
	if (bDirectAuto3434 && !CheckHumanFootGeometry3433(
		bImmediateAutoPass6AO55 ? TEXT("DIRECT_IMMEDIATE") : TEXT("DIRECT"), true))
	{
		if (SoccerControlState != ESoccerPlayerControlState::ChasingBall)
		{
			EnterChasingBall();
			ActivateHumanBallClaim();
		}
		if (bUseAutoPassRecovery34392 && (bIsAutoPassFollowActive || AutoPassRetryUntil34392 >= 0.f) &&
			CanRecoverAutoPass34392() && GetVelocity().Size2D() < 220.f && ControlledBall->GetBallPhysicsVelocity().Size2D() < 220.f)
		{
			const float WaitNow34392 = GetWorld()->GetTimeSeconds();
			if (AutoPassGeometryWait34392 < 0.f || WaitNow34392 - AutoPassGeometryLast34392 > .15f)
				AutoPassGeometryWait34392 = WaitNow34392;
			AutoPassGeometryLast34392 = WaitNow34392;
			if (WaitNow34392 - AutoPassGeometryWait34392 >= .30f &&
				BeginAutoPassRecovery34392(PendingKickTarget, TEXT("GEOM_WAIT"))) return;
		}
		else AutoPassGeometryWait34392 = AutoPassGeometryLast34392 = -1.f;
		// MoveTowardBall returns after ExecutePendingKick. Supply movement here
		// instead of stalling inside the radial reach. Retain the prepared flag
		// while already chasing, so a rejected turn is not started repeatedly.
		FVector LiveDirection = (ControlledBall->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
		// An exact center overlap must not freeze a pending order. Make room
		// behind the requested direction using normal movement, not a teleport.
		if (LiveDirection.IsNearlyZero())
			LiveDirection = (ControlledBall->GetActorLocation() - PendingKickTarget).GetSafeNormal2D();
		if (bIsAutoPassFollowActive && !bHumanDribbleRepositionPreparedTouch &&
			!bHumanDribbleRepositioningBehindBall && !bHumanJumpHeaderRequestActive &&
			ApplyChainedAutoPassApproach3439(LiveDirection, true, true))
			return;
		FVector Direction = LiveDirection;
		FVector PlannedDirection;
		uint32 PlanId = 0;
		float InputScale3437 = 1.f;
		const bool bPlan = !bHumanDribbleRepositionPreparedTouch &&
			LocomotionContact34223->RequestDirectAutoPassSteering3435(ControlledBall, PendingKickTarget, LiveDirection, PlannedDirection, PlanId, InputScale3437);
		if (bPlan) Direction = PlannedDirection;
		if (!Direction.IsNearlyZero())
		{
			AddMovementInput(Direction, bPlan ? InputScale3437 : (AutoPassRetryUntil34392 >= 0.f ? .30f : 1.f));
			// Preserve bounded yaw for the experimental steering, not a snap.
			const float Yaw = GetActorRotation().Yaw;
			const float MaxYaw = FMath::Abs(GetCharacterMovement()->RotationRate.Yaw) *
				FMath::Clamp(GetWorld()->GetDeltaSeconds(), 0.f, .05f);
			const float DeltaYaw = FMath::FindDeltaAngleDegrees(Yaw, Direction.Rotation().Yaw);
			SetActorRotation(FRotator(0.f, Yaw + FMath::Clamp(DeltaYaw, -MaxYaw, MaxYaw), 0.f));
		}
		return;
	}

	const bool bHadPreparedAuto34391 = bHumanDribbleRepositionPreparedTouch || bHumanDribbleRepositioningBehindBall;
	if (bImmediateAutoPass6AO55 || bHumanDribbleRepositionPreparedTouch)
	{
		ClearHumanDribbleRepositionState();
	}
	if (bImmediateAutoPass6AO55 && bHumanAerialCalibrationLog6AO1)
	{
		UE_LOG(LogTemp, Display, TEXT("[KickTiming6AO55] LEFT FIRST CONTACT distance=%.1f playerSpeed=%.1f ballSpeed=%.1f"),
			FVector::Dist2D(GetActorLocation(), ControlledBall->GetActorLocation()),
			GetVelocity().Size2D(), ControlledBall->GetBallPhysicsVelocity().Size2D());
	}
    const bool bPower7614=UsePowerVisualUC7614();
#if WITH_EDITOR && WITH_EDITORONLY_DATA
    if (bPower7614 && SoccerTraceBridge83::Active() && CVarAuditUC7615.GetValueOnGameThread())
    {
        UAnimMontage* Preview15=KickMontage?KickMontage:PowerVisualUC7614(PendingKickTarget,
            ControlledBall->GetActorLocation(),GetActorForwardVector(),GetVelocity().Size2D()>=RunningKickMinSpeed,
            GetProfileAdjustedTechnicalKickSpeed(HorizontalSpeedToUse,true),true);
        AuditShotUC7615(PendingKickTarget,Preview15,!KickMontage,nullptr);
    }
    if (bPower7614 && KickMontage)
        SOCCER_TRACE_EVENT83(this,0,INDEX_NONE,TEXT("HUMAN_UC7614_SELECT"),
            FString::Printf(TEXT("chargeId=%u route=MONTAGE distance=%.2f input=%.2f effective=%.2f clip=%s"),
            Charge7612,FVector::Dist2D(ControlledBall->GetActorLocation(),PendingKickTarget),HorizontalSpeedToUse,
            GetProfileAdjustedTechnicalKickSpeed(HorizontalSpeedToUse,true),*GetNameSafe(KickMontage)));
#endif
	// Si no hay montaje, por ejemplo pase corto, pateamos inmediatamente.
	if (KickMontage == nullptr)
	{
		FVector ExecutedTarget = PendingKickTarget;
		const FVector IntendedTarget34393 = ExecutedTarget;
		const ESoccerPendingKickMode ExecutedMode = PendingKickMode;

		const bool bRetryDirect34392 = bDirectAuto3434 && AutoPassRetryUntil34392 >= 0.f;
        const bool bLateralFinal3853=(bUC11FinalOrder || (bLateralEligible3431053853 && bLateralUsed3431053853)) &&
            PendingKickMode==ESoccerPendingKickMode::KickAndFollow && !bHumanRestartExecution &&
            LateralOrderBall3431053853.Get()==ControlledBall && FVector::DistSquared2D(PendingKickTarget,LateralOrderTarget3431053853)<=1.f;
		// For retries, preview the actual outgoing path before registering the rule touch.
		const auto RegisterDirect34392 = [&]() -> bool
		{
			if (!TryRegisterHumanKickTouchForRules())
			{
				PendingKickMode = ESoccerPendingKickMode::None;

				bHasPendingKickHorizontalSpeedOverride = false;
				PendingKickHorizontalSpeedOverride = 0.0f;

				if (bHumanRestartExecution)
				{
					EnterManualControl();
				}
				else
				{
					ReleaseHumanPhysicalPossession(
						false,
						TEXT("DirectKickRejectedByMatchRules")
					);
				}

				return false;
			}

			if (bDirectAuto3434)
				LocomotionContact34223->ReportDirectAutoPassContact3435(ControlledBall, PendingKickTarget);

			return true;
		};
        const bool bUC13DirectGuard=bUseUC11LongReversePreparation && !bRetryDirect34392 && !bLateralFinal3853 &&
            !bHumanRestartExecution && ExecutedMode==ESoccerPendingKickMode::KickAndFollow && CanUseHumanStrictTurn343105385() &&
            ControlledBall->IsNearGroundForPrediction() && FVector::Dist2D(IntendedTarget34393,ControlledBall->GetActorLocation())>=600.f;
		if (!bRetryDirect34392 && !bLateralFinal3853 && !bUC13DirectGuard && !RegisterDirect34392()) return;

		// KickAndFollow is normally a self-pass/dribble action, except when the
		// human is the authorised restart taker. Restarts are true passes/shots.
		const bool bTreatAsSelfPass =
			ExecutedMode == ESoccerPendingKickMode::KickAndFollow &&
			!bHumanRestartExecution;
		const float OriginalTargetInput34391 = HorizontalSpeedToUse;

		if (bTreatAsSelfPass)
		{
			ExecutedTarget = GetProfileAdjustedAutoPassTarget(
				ControlledBall->GetActorLocation(),
				ExecutedTarget
			);
			HorizontalSpeedToUse = GetProfileAdjustedDribbleTouchSpeed(
				HorizontalSpeedToUse,
				true
			);
		}
		else
		{
			const bool bProfileShot =
				bUseChargedTrajectory || IsPlayerProfileShotTarget(ExecutedTarget);

			ExecutedTarget = GetProfileAdjustedTechnicalKickTarget(
				ControlledBall->GetActorLocation(),
				ExecutedTarget,
				bProfileShot
			);
			HorizontalSpeedToUse = GetProfileAdjustedTechnicalKickSpeed(
				HorizontalSpeedToUse,
				bProfileShot
			);
		}

        if (bUC13DirectGuard)
        {
            if (ControlledBall->WouldTargetKickCrossOwnBody22(this,ExecutedTarget,HorizontalSpeedToUse,TargetKickMinTravelTime,TargetKickMaxTravelTime))
            {
                SOCCER_TRACE_EVENT83(this,ChainedAutoPassSequence3439,INDEX_NONE,TEXT("HUMAN_ORDER_UC13_BLOCK"),FString(TEXT("route=DIRECT reason=SELF_PATH_ADJUSTED")));
                if (BeginUC131SelfPathPreparation(TEXT("DIRECT"))) return;
                EndAutoPassRecovery34392(TEXT("UC131_DIRECT_CONTEXT"),true);
                return;
            }
            if (!RegisterDirect34392()) return;
        }
		if (bRetryDirect34392 || bLateralFinal3853)
		{
			if ((bRetryDirect34392 && AutoPassRetryBall34392.Get() != ControlledBall) || !CanRecoverAutoPass34392() ||
                (bLateralFinal3853 && (!CanUseHumanStrictTurn343105385() || !CheckHumanFootGeometry3433(TEXT("LATERAL_FINAL3853"),true))))
			{
				EndAutoPassRecovery34392(TEXT("DIRECT_INVALID"), false);
				return;
			}
			if (ControlledBall->WouldTargetKickCrossOwnBody22(this, ExecutedTarget, HorizontalSpeedToUse,
				TargetKickMinTravelTime, TargetKickMaxTravelTime))
			{
				if (!BeginAutoPassRecovery34392(PendingKickTarget, TEXT("DIRECT_SELF_PATH")))
					EndAutoPassRecovery34392(TEXT("DIRECT_INVALID"), false);
				return;
			}
			if (!RegisterDirect34392()) return;
		}
#if WITH_EDITOR && WITH_EDITORONLY_DATA
        if (bUseChargedTrajectory && !bHumanRestartExecution)
        {
            SOCCER_TRACE_EVENT83(this,0,INDEX_NONE,TEXT("HUMAN_UC7612_DIRECT"),
                FString::Printf(TEXT("chargeId=%u order=%u charging=%d ballSpeed=%.3f"),
                Charge7612,OrderUC741,int(bIsChargingKickRelease),ControlledBall->GetBallPhysicsVelocity().Size2D()));
        }
        if (!bHumanRestartExecution) TraceBoundaryUC741(5,nullptr,IntendedTarget34393,0.f);
#endif
		AutoPassGeometryWait34392 = AutoPassGeometryLast34392 = -1.f;
		if (!bHumanRestartExecution && !bDirectAuto3434)
			CheckHumanFootGeometry3433(bImmediateAutoPass6AO55 ? TEXT("DIRECT_IMMEDIATE") : TEXT("DIRECT"), false);
		if (bUseChargedTrajectory)
		{
			if (bImmediateChargedShot6AO54 && bHumanAerialCalibrationLog6AO1)
			{
				UE_LOG(LogTemp, Display, TEXT("[HumanShot6AO54] IMMEDIATE montage=None delay=0.000"));
			}
			ASoccerRondoGameMode::Report(this, ControlledBall, ERondoContact::Kick, ControlledBall->GetActorLocation());
			{
				const FSoccerHumanKickScope34222 HumanKickScope34222(this, ControlledBall,
					bHumanRestartExecution ? TEXT("RESTART") : (bTreatAsSelfPass ? TEXT("AUTO") : ((bUseChargedTrajectory || IsPlayerProfileShotTarget(ExecutedTarget)) ? TEXT("SHOT") : TEXT("PASS"))),
					bImmediateAutoPass6AO55 ? TEXT("DIRECT_IMMEDIATE") : TEXT("DIRECT"), GetHumanFootImpactMaxDistance3432(), SelectedMovementSpeed);
#if WITH_EDITOR && WITH_EDITORONLY_DATA
                if (FCString::Strcmp(HumanKickScope34222.Intent,TEXT("SHOT"))==0)
                    ControlledBall->ArmShotUC68(this,TEXT("HUMAN_DIRECT"),IntendedTarget34393,
                        OriginalTargetInput34391,0.f,bUseChargedTrajectory?PendingKickHorizontalSpeedOverride:-1.f);
#endif
				ControlledBall->ChargedKickToTarget(
					ExecutedTarget,
					HorizontalSpeedToUse
				);
			}
            if (bPower7614 && IsValid(ControlledBall) &&
                FVector::Dist2D(ExecutedTarget,ControlledBall->GetActorLocation())>=10.f)
            {
                // The launch has already run. Never arm a timer, replay an impulse
                // or drive actor movement from a DIRECT visual.
                UAnimMontage* Visual7614=PowerVisualUC7614(IntendedTarget34393,ControlledBall->GetActorLocation(),
                    GetActorForwardVector(),GetVelocity().Size2D()>=RunningKickMinSpeed,HorizontalSpeedToUse,true);
                const float Played7614=Visual7614?PlayAnimMontage(Visual7614,1.f):0.f;
#if WITH_EDITOR && WITH_EDITORONLY_DATA
                if (Played7614>0.f) BindShotUC7615(Visual7614);
                SOCCER_TRACE_EVENT83(this,0,INDEX_NONE,TEXT("HUMAN_UC7614_SELECT"),
                    FString::Printf(TEXT("chargeId=%u route=DIRECT distance=%.2f input=%.2f effective=%.2f clip=%s played=%d"),
                    Charge7612,FVector::Dist2D(ControlledBall->GetActorLocation(),IntendedTarget34393),OriginalTargetInput34391,
                    HorizontalSpeedToUse,*GetNameSafe(Visual7614),int(Played7614>0.f)));
#endif
                (void)Played7614;
            }
			if (RondoReleasedKickDeadline10 >= 0.f)
			{
				RondoReleasedKickDeadline10 = -1.f;
				HideReleaseTargetMarker();
				UE_LOG(LogTemp,Display,TEXT("[Rondo10] SHOT CONTACT foot direct"));
			}
		}
		else
		{
			float RollingInput34391 = 0.f;
            const uint32 UC11SerialBefore= bUC11FinalOrder?ControlledBall->GetTargetKickLaunchSerial():0;
			const bool bRolling34391 = bDirectAuto3434 && !bHadPreparedAuto34391 && !bRetryDirect34392 && !bLateralFinal3853 &&
				BuildChainedAutoPassTouch34391(ExecutedTarget, false, HorizontalSpeedToUse,
					HorizontalSpeedToUse / FMath::Max(1.f, OriginalTargetInput34391), RollingInput34391);
			ASoccerRondoGameMode::Report(this, ControlledBall, ERondoContact::Kick, ControlledBall->GetActorLocation());
			{
				const FSoccerHumanKickScope34222 HumanKickScope34222(this, ControlledBall,
					bHumanRestartExecution ? TEXT("RESTART") : (bTreatAsSelfPass ? TEXT("AUTO") : ((bUseChargedTrajectory || IsPlayerProfileShotTarget(ExecutedTarget)) ? TEXT("SHOT") : TEXT("PASS"))),
					bImmediateAutoPass6AO55 ? TEXT("DIRECT_IMMEDIATE") : TEXT("DIRECT"), GetHumanFootImpactMaxDistance3432(), SelectedMovementSpeed);
#if WITH_EDITOR && WITH_EDITORONLY_DATA
                if (FCString::Strcmp(HumanKickScope34222.Intent,TEXT("SHOT"))==0)
                    ControlledBall->ArmShotUC68(this,TEXT("HUMAN_DIRECT"),IntendedTarget34393,
                        OriginalTargetInput34391,0.f,bUseChargedTrajectory?PendingKickHorizontalSpeedOverride:-1.f);
#endif
				if (bRolling34391)
				{
					// Same release as KickToTarget, followed by the existing physical touch.
					ControlledBall->SetPossessed(false);
					ControlledBall->DribbleTouch((ExecutedTarget - ControlledBall->GetActorLocation()).GetSafeNormal2D(), RollingInput34391, 0.f);
				}
				else
					ControlledBall->KickToTarget(ExecutedTarget, HorizontalSpeedToUse, TargetKickMinTravelTime, TargetKickMaxTravelTime);
			}
			if (bUC11FinalOrder)
            {
                SOCCER_TRACE_EVENT83(this,ChainedAutoPassSequence3439,INDEX_NONE,TEXT("HUMAN_ORDER_UC11_FINAL_KICK"),
                    FString::Printf(TEXT("route=DIRECT launched=%d speed=%.3f distance=%.3f prepUsed=%d prepTravel=%.3f target=%s serial=%u"),
                        ControlledBall->GetTargetKickLaunchSerial()!=UC11SerialBefore?1:0,ControlledBall->GetBallPhysicsVelocity().Size2D(),FVector::Dist2D(ControlledBall->GetActorLocation(),IntendedTarget34393),
                        bLateralUsed3431053853?1:0,UC11MaxPrepTravel,*IntendedTarget34393.ToString(),ControlledBall->GetTargetKickLaunchSerial()));
                UE_LOG(LogTemp,Display,TEXT("[UC11] FINAL DIRECT launched=%d speed=%.1f prepTravel=%.1f"),ControlledBall->GetTargetKickLaunchSerial()!=UC11SerialBefore?1:0,ControlledBall->GetBallPhysicsVelocity().Size2D(),UC11MaxPrepTravel);
            }
            if (bRolling34391 && bLogChainedAutoPass3439)
				UE_LOG(LogTemp, Display, TEXT("[HumanChain34391] ACTUAL id=%u via=DIRECT b=%.0f z=%.0f"),
					ChainedAutoPassSequence3439, ControlledBall->GetBallPhysicsVelocity().Size2D(), ControlledBall->GetBallPhysicsVelocity().Z);
		}
        if (ASoccerTrainingMovementGameMode6B* GroundPassTraining = Cast<ASoccerTrainingMovementGameMode6B>(GetWorld()->GetAuthGameMode()))
        {
            GroundPassTraining->RegisterGroundPassHumanKick6AN(ExecutedMode == ESoccerPendingKickMode::KickAndRelease);
        }
        if (IsValid(MatchManager) &&
            ExecutedMode == ESoccerPendingKickMode::KickAndRelease)
        {
            MatchManager->RegisterShot5E(this);
        }
		LogHumanPossessionDebugEvent(
			TEXT("KICK_APPLIED"),
			bHumanRestartExecution
				? TEXT("RestartKickWithoutMontage")
				: TEXT("OpenPlayKickWithoutMontage"),
			ExecutedTarget - ControlledBall->GetActorLocation()
		);

		LastKickTime = GetWorld()->GetTimeSeconds();
		if (IsValid(MatchManager))
		{
			MatchManager->ReleaseControlledBallPossession(this);
		}
		PendingKickMode = ESoccerPendingKickMode::None;

		bHasPendingKickHorizontalSpeedOverride = false;
		PendingKickHorizontalSpeedOverride = 0.0f;

		if (
			ExecutedMode == ESoccerPendingKickMode::KickAndFollow &&
			!bHumanRestartExecution
		)
		{
			StartAutoPassFollow(bUseAutoPassDestination34393 ? IntendedTarget34393 : ExecutedTarget);
		}
		else
		{
			EnterManualControl();
		}

		return;
	}

	const float AuthoredMontageLength = FMath::Max(
		0.05f,
		KickMontage->GetPlayLength()
	);
	const float AuthoredImpactDelay = (bImmediateChargedShot6AO54 || bImmediateAutoPass6AO55) ? 0.f : GetKickImpactDelayForMontage(
		KickMontage,
		AuthoredMontageLength
	);
	const float MontagePlayRate = bPlannedFreeShot6AO5 ? 1.f : BuildHumanKickMontagePhysicalPlayRate(
		ControlledBall,
		AuthoredImpactDelay,
		bHumanRestartExecution
	);
	const float ImpactDelay = ResolveKickImpactDelay6AO5(AuthoredImpactDelay, AuthoredMontageLength, MontagePlayRate);
    if (bUseUC41AgilePreparation && bUC11FinalOrder && bLateralUsed3431053853)
        SOCCER_TRACE_EVENT83(this,ChainedAutoPassSequence3439,INDEX_NONE,TEXT("HUMAN_ORDER_UC41_FINAL_ARM"),
            FString::Printf(TEXT("montage=%s impact=%.3f length=%.3f rate=%.3f age=%.3f speed=%.2f"),
                *GetNameSafe(KickMontage),ImpactDelay,AuthoredMontageLength,MontagePlayRate,
                GetWorld()->GetTimeSeconds()-LateralStartTime3431053853,GetVelocity().Size2D()));

	if (
		bUseChargedTrajectory &&
		!bHumanRestartExecution && !bPlannedFreeShot6AO5 && !bImmediateChargedShot6AO54 &&
		!CanHumanChargedKickContactBallAtImpact(
			ControlledBall,
			PendingKickTarget,
			ImpactDelay
		)
	)
	{
		if (SoccerControlState == ESoccerPlayerControlState::ChasingBall && !HasHumanLogicalBallControl())
		{
			// A free ball would leave the foot zone before the authored impact.
			// Do not start an empty kick. Keep the released aim and power.
			return;
		}
		LogHumanPossessionDebugEvent(
			TEXT("KICK_RISK"),
			TEXT("ChargedKickPredictedEscapeStillAttemptingContact")
		);
	}

	if (bUseChargedTrajectory && !bHumanRestartExecution && SoccerControlState == ESoccerPlayerControlState::ChasingBall)
	{
		UE_LOG(LogTemp, Display, TEXT("[HumanShot6AO2] STRIKE START distance=%.1f ballSpeed=%.1f impactDelay=%.3f"),
			FVector::Dist2D(GetActorLocation(), ControlledBall->GetActorLocation()),
			ControlledBall->GetBallPhysicsVelocity().Size2D(), ImpactDelay);
	}
    UC131BlockedMontageBall.Reset();
    UC41ExpectedKickMontage.Reset();
    UC41EarlyRecoveryMontage.Reset();
    UC42CarryBall.Reset();
    UC43CarryMontageInstance=INDEX_NONE;
    const bool bUC42ImmediateCandidate=bUseUC42KickInertia && bUseUC41AgilePreparation &&
        bUC11FinalOrder && bLateralUsed3431053853 && !bUseChargedTrajectory && !bHumanRestartExecution &&
        ImpactDelay<=0.f && CanUseHumanStrictTurn343105385() && GetCharacterMovement()->IsMovingOnGround();
    const FVector UC42Incoming=bUC42ImmediateCandidate?GetVelocity():FVector::ZeroVector;
    TWeakObjectPtr<ASoccerBall> UC42OriginalBall=bUC42ImmediateCandidate?ControlledBall:nullptr;
    const uint32 UC42OriginalSerial=UC42OriginalBall.IsValid()?UC42OriginalBall->GetTargetKickLaunchSerial():0;
    ResetShotWaitUC682(TEXT("SUPERSEDED"));
    bLimitShotRetry76131=bImmediate76131;
    float Elapsed91=0.f;
    if (Early91.Instance!=INDEX_NONE)
    {
        float Near91=-999.f,Feet91[2]={};
        if (bImmediateChargedShot6AO54 && ValidLeadUC68791() && Early91.Clip.Get()==KickMontage &&
            ReadShotGapUC682(GetMesh(),ControlledBall,Near91,Feet91) &&
            FMath::IsFinite(Feet91[Early91.Leg]) && Feet91[Early91.Leg]<=10.f)
        {
            const float Cursor91=GetMesh()->GetAnimInstance()->Montage_GetPosition(KickMontage);
            if (Cursor91>0.f && Cursor91<=Early91.Limit+.0001f)
                Elapsed91=Cursor91;
        }
        if (Elapsed91>0.f)
        {
            SOCCER_TRACE_EVENT83(this,0,Early91.Instance,TEXT("HUMAN_UC68791_COMMIT"),
                FString::Printf(TEXT("leadS=%.6f cursorS=%.6f leg=%d gap=%.3f"),Early91.Lead,Elapsed91,
                    Early91.Leg,Feet91[Early91.Leg]));
            Early91=FLeadUC68791();
        }
        else
        {
            SOCCER_TRACE_EVENT83(this,0,Early91.Instance,TEXT("HUMAN_UC68791_FALLBACK"),
                FString::Printf(TEXT("match=%d leg=%d measured=%d gap=%.3f leadS=%.6f"),
                int32(Early91.Clip.Get()==KickMontage),Early91.Leg,int32(Near91!=-999.f),
                Near91!=-999.f?Feet91[Early91.Leg]:-999.f,Early91.Lead));
            EndLeadUC68791(TEXT("FALLBACK"));
        }
    }
#if WITH_EDITOR && WITH_EDITORONLY_DATA
    // SetPossessed(false) can advance the trajectory revision during the handoff.
    // Validate the incoming trajectory here, before that intentional change.
    bLinkedShot761=!bHumanRestartExecution && bUseChargedTrajectory &&
        PendingKickMode==ESoccerPendingKickMode::KickAndRelease && Stride75.Mode==3 &&
        Sequence76.Plan && Sequence76.Order==OrderUC741 && IsValid(ControlledBall) &&
        Sequence76.Ball==ControlledBall->GetUniqueID() &&
        Sequence76.Revision==ControlledBall->GetTrajectoryRevision() &&
        FMath::Abs(PendingKickTarget.X-Sequence76.AimX)<=1.f &&
        FMath::Abs(PendingKickTarget.Y-Sequence76.AimY)<=1.f;
    if (!bHumanRestartExecution)
        TraceBoundaryUC741(Elapsed91>0.f?3:2,KickMontage,PendingKickTarget,ImpactDelay);
#endif
	ActiveKickTarget = PendingKickTarget;
	ActiveKickHorizontalSpeed = HorizontalSpeedToUse;
	// Keep the ORIGINAL charging value, not the distance-adjusted speed,
	// so a missed physical impact can be retried without losing power.
	ActiveKickRawChargedHorizontalSpeed = bUseChargedTrajectory
		? PendingKickHorizontalSpeedOverride : 0.0f;
	ActiveKickMode = PendingKickMode;
	AutoPassMontageBall34392 = (bUseAutoPassRecovery34392 && !bHumanRestartExecution &&
		ActiveKickMode == ESoccerPendingKickMode::KickAndFollow) ? ControlledBall : nullptr;
	bActiveKickHasImpactedBall = false;
	bActiveKickPhysicalContactMissed = false;
	bActiveKickUsesChargedTrajectory = bUseChargedTrajectory;
	bActiveKickWasHumanRestartExecution = bHumanRestartExecution;

	PendingKickMode = ESoccerPendingKickMode::None;

	bHasPendingKickHorizontalSpeedOverride = false;
	PendingKickHorizontalSpeedOverride = 0.0f;

	bHumanPhysicalActionRetainsLogicalPossession =
		!bHumanRestartExecution &&
		SoccerControlState == ESoccerPlayerControlState::PossessingBall;
	SoccerControlState = ESoccerPlayerControlState::Kicking;
	LogHumanPossessionDebugEvent(
		TEXT("ACTION_START"),
		bHumanRestartExecution
			? TEXT("RestartKickMontage")
			: TEXT("OpenPlayKickMontage"),
		ActiveKickTarget - ControlledBall->GetActorLocation()
	);

	GetCharacterMovement()->StopMovementImmediately();

	if (!bHumanRestartExecution)
	{
		// Open play keeps the ball live throughout the montage. The actual
		// contact test at impact decides whether the kick succeeds.
		ControlledBall->SetPossessed(false);
	}
	else
	{
		// Preparation/Execution owns the restart spot until the impact callback.
		// Do not attach or dribble the ball toward the human foot.
		ControlledBall->SetPossessed(false);
		ControlledBall->StopBallKeepingPhysics();
	}

#if WITH_EDITOR && WITH_EDITORONLY_DATA
    ActiveOrderUC741=OrderUC741;
    if (bImmediateChargedShot6AO54 && bActiveKickUsesChargedTrajectory && !bActiveKickWasHumanRestartExecution)
    {
        ScanShotUC683(ActiveKickTarget,KickMontage,true,true,MontagePlayRate);
        SOCCER_TRACE_EVENT83(this,0,INDEX_NONE,TEXT("HUMAN_UC68786_LEG"),
            FString::Printf(TEXT("attempt=%u reason=%s angle=%.4f speed=%.3f left=%.3f right=%.3f original=%s selected=%s"),
            ShotAuditUC683.Attempt,Decision86,Angle86,Speed86,Feet86[0],Feet86[1],
            *GetNameSafe(Original86),*GetNameSafe(KickMontage)));
        SOCCER_TRACE_EVENT83(this,0,INDEX_NONE,TEXT("HUMAN_UC687861_COMPARE"),
            FString::Printf(TEXT("attempt=%u enabled=%d reason=%s stepS=%.6f reduced=%.1f oldSwitch=%d newSwitch=%d applied=%d"),
            ShotAuditUC683.Attempt,int32(bEnabled861),Wait861,Step861,Reduced861,
            int32(bLegacy861),int32(bLegacy861 || bWouldSwitch861),int32(KickMontage!=Original86)));
    }
    else ShotAuditUC683=FShotAuditUC683();
#else
    (void)Decision86;
    (void)Wait861;
#endif
	const float MontagePlayResult = Elapsed91>0.f ? AuthoredMontageLength : PlayAnimMontage(
		KickMontage,
		MontagePlayRate
	);

#if WITH_EDITOR && WITH_EDITORONLY_DATA
    if (bUseChargedTrajectory && !bHumanRestartExecution)
    {
        const TCHAR* Route7612=Elapsed91>0.f?TEXT("LEAD_COMMIT"):bPlannedFreeShot6AO5?TEXT("PLAN"):
            bImmediateChargedShot6AO54?TEXT("IMMEDIATE"):TEXT("STANDARD");
        if (MontagePlayResult>0.f && !(Elapsed91>0.f && Contact7612.Id &&
            Contact7612.Clip.Get()==KickMontage && Contact7612.Order==ActiveOrderUC741 &&
            Contact7612.Ball.Get()==ControlledBall && Contact7612.Hit<0.f))
            BeginContact7612(KickMontage,Route7612,Elapsed91);
        if (MontagePlayResult<=0.f) Contact7612.Id=0;
        if (bPower7614 && MontagePlayResult>0.f && CVarPoseUC763.GetValueOnGameThread()>0)
            PreviewInverseUC763(1,KickMontage,ActiveKickTarget);
        if (bPower7614 && MontagePlayResult>0.f) BindShotUC7615(KickMontage);
        SOCCER_TRACE_EVENT83(this,0,INDEX_NONE,TEXT("HUMAN_UC7612_COMMIT"),
            FString::Printf(TEXT("id=%u chargeId=%u order=%u route=%s decision=%s charging=%d played=%d delayMs=%.3f clip=%s"),
            Contact7612.Id,Charge7612,ActiveOrderUC741,Route7612,Decision86,int(bIsChargingKickRelease),
            int(MontagePlayResult>0.f),ImpactDelay*1000.f,*GetNameSafe(KickMontage)));
    }
    if (!bHumanRestartExecution && MontagePlayResult<=0.f) TraceBoundaryUC741(6,KickMontage,ActiveKickTarget,0.f);
    if (WindowUC6872.Attempt && WindowUC6872.Attempt==ShotAuditUC683.Attempt)
    {
        MarkShotUC6872(TEXT("PLAY"),MontagePlayResult>0.f?TEXT("START"):TEXT("FAILED"));
        if (MontagePlayResult<=0.f) WindowUC6872.Closed=true;
    }
    if (MontagePlayResult>0.f && bImmediateChargedShot6AO54 && ShotAuditUC683.Arm>=0.f)
        BeginBlendUC684(KickMontage);
    if (IsValid(ControlledBall) && !bActiveKickWasHumanRestartExecution &&
        ActiveKickMode!=ESoccerPendingKickMode::KickAndFollow &&
        (bActiveKickUsesChargedTrajectory || IsPlayerProfileShotTarget(ActiveKickTarget)))
        ControlledBall->ArmShotUC68(this,MontagePlayResult>0.f?TEXT("HUMAN_MONTAGE"):TEXT("HUMAN_PLAY_FAILED"),
            ActiveKickTarget,ActiveKickHorizontalSpeed,ImpactDelay,
            bActiveKickUsesChargedTrajectory?ActiveKickRawChargedHorizontalSpeed:-1.f,
            bPlannedFreeShot6AO5?&FreeShotPose6AO5:nullptr,bPlannedFreeShot6AO5?&FreeShotContact6AO5:nullptr,
            bPlannedFreeShot6AO5?FreeShotImpactTime6AO5:-1.f);
#endif
    // A recovery or setup can change Running to Stand. Verify that foot too.
    const bool bCheckStand76131=bRetriedRunning7613 || SetupUntil76131>=0.f ||
        (EnabledUC7616(Stride75.Mode) && Gate7616.Adjust>=0.f);
    Gate7616.Adjust=-1.f;
    Gate7616.Retry=-1.f;
    const int32 Leg7613=(KickMontage==RunningLeftLegPassMontage || KickMontage==RunningLeftLegSidePassMontage ||
        (bCheckStand76131 && (KickMontage==StandLeftLegPassMontage || KickMontage==StandLeftLegSidePassMontage)))?0:
        (KickMontage==RunningRightLegPassMontage || KickMontage==RunningRightLegSidePassMontage ||
        (bCheckStand76131 && (KickMontage==StandRightLegPassMontage || KickMontage==StandRightLegSidePassMontage)))?1:INDEX_NONE;
    const bool bRunning7613=KickMontage && Leg7613!=INDEX_NONE && Stride75.Mode==3 &&
        CVarShotWaitUC682.GetValueOnGameThread() && bImmediateChargedShot6AO54 &&
        !bPlannedFreeShot6AO5 && Elapsed91<=0.f && ImpactDelay<=0.f && bActiveKickUsesChargedTrajectory &&
        !bActiveKickWasHumanRestartExecution && ActiveKickMode==ESoccerPendingKickMode::KickAndRelease;
	if (MontagePlayResult <= 0.0f)
	{
        if (bRunning7613)
        {
            bActiveKickHasImpactedBall=true;
            bActiveKickPhysicalContactMissed=true;
            ReleaseHumanPhysicalPossession(false,TEXT("RUNNING_PLAY_FAILED7613"));
        }
		else if (bPlannedFreeShot6AO5)
		{
#if WITH_EDITOR && WITH_EDITORONLY_DATA
        if (IsValid(ControlledBall)) ControlledBall->CancelShotUC681(this,TEXT("MONTAGE_PLAY_FAILED"));
#endif
			UE_LOG(LogTemp, Warning, TEXT("[HumanShot6AO5] MONTAGE FAILED; cancelling planned strike"));
			bActiveKickHasImpactedBall = true;
			bActiveKickPhysicalContactMissed = true;
			ReleaseHumanPhysicalPossession(false, TEXT("PlannedFreeShotMontageFailed"));
		}
		else
		{
			PerformPendingKickImpact();
		}
		FinishPendingKickAnimation();
		return;
	}

    if (bUseUC41AgilePreparation && bUC11FinalOrder && bLateralUsed3431053853)
        UC41ExpectedKickMontage=KickMontage;
	const float MontageDuration =
		(AuthoredMontageLength-Elapsed91) / FMath::Max(1.0f, MontagePlayRate);


	GetWorldTimerManager().ClearTimer(KickImpactTimerHandle);
	GetWorldTimerManager().ClearTimer(KickFinishTimerHandle);

	GetWorldTimerManager().SetTimer(
		KickFinishTimerHandle,
		this,
		&AThirdPersonCppCharacter::FinishPendingKickAnimation,
		MontageDuration + KickAnimationFinishExtraDelay,
		false
	);

	if (bHumanAerialCalibrationLog6AO1)
	{
		UE_LOG(LogTemp, Display, TEXT("[KickTiming6AO53] HUMAN montage=%s authored=%.3f actual=%.3f rate=%.2f immediate=%d"),
			*GetNameSafe(KickMontage), AuthoredImpactDelay, ImpactDelay, MontagePlayRate, ImpactDelay <= 0.f ? 1 : 0);
	}
	// SetTimer(0) clears a timer; it does NOT call its delegate.
	// All active kick state and the finish timer are ready before impact.
	if (ImpactDelay <= 0.f)
	{
        if (bRunning7613)
        {
            UAnimInstance* Anim7613=GetMesh()?GetMesh()->GetAnimInstance():nullptr;
            auto* Inst7613=Anim7613?Anim7613->GetActiveInstanceForMontage(KickMontage):nullptr;
            ShotWaitUC682=FShotWaitUC682();
            ShotWaitUC682.Active=true;
            ShotWaitUC682.RunningLeg7613=Leg7613;
            if (EnabledUC7617(Stride75.Mode) && IsValid(ControlledBall))
            {
                RememberShotUC7616();
                Gate7616.Clip17=KickMontage;
                Gate7616.Offset17=ControlledBall->GetActorLocation()-GetActorLocation();
                Gate7616.Velocity17=ControlledBall->GetBallPhysicsVelocity();
                Gate7616.Yaw17=GetActorRotation().Yaw;
                ASoccerCharacterBase* Last17=IsValid(MatchManager)?MatchManager->GetLastTouchCharacter():nullptr;
                ShotWaitUC682.Touch17=IsValid(Last17)?Last17->GetUniqueID():0u;
            }
            ShotWaitUC682.Ball=ControlledBall;
            ShotWaitUC682.Serial=IsValid(ControlledBall)?ControlledBall->GetTargetKickLaunchSerial():0u;
            ShotWaitUC682.Montage=KickMontage;
            ShotWaitUC682.Instance=Inst7613?Inst7613->GetInstanceID():INDEX_NONE;
            ShotWaitUC682.Start=GetWorld()->GetTimeSeconds();
            ResolveShotUC682(false);
            return;
        }
        if (bImmediateChargedShot6AO54 && !bPlannedFreeShot6AO5 &&
            Elapsed91<=0.f && MontageDuration>0.12f && BeginShotWaitUC682(KickMontage)) return;
		PerformPendingKickImpact();
        // The original stop and contact gates execute unchanged. For an
        // immediate successful impact no movement simulation occurred between
        // capturing the velocity and this check. Keep only a bounded part of
        // the real incoming velocity, never a synthetic speed from rest.
        if (bUC42ImmediateCandidate && UC42OriginalBall.IsValid() && UC42OriginalBall.Get()==ControlledBall &&
            ControlledBall->GetTargetKickLaunchSerial()==UC42OriginalSerial+1u &&
            bActiveKickHasImpactedBall && !bActiveKickPhysicalContactMissed &&
            SoccerControlState==ESoccerPlayerControlState::Kicking &&
            ActiveKickMode==ESoccerPendingKickMode::KickAndFollow && UC41ExpectedKickMontage.Get()==KickMontage &&
            IsUC11ReverseOrder(ActiveKickTarget) && CanUseHumanStrictTurn343105385() &&
            !IsTackleActive() && !IsTackleFallReactionActive() && !IsAerialActionQueuedOrPlaying() &&
            GetWorldTimerManager().TimerExists(KickFinishTimerHandle))
        {
            UCharacterMovementComponent* Move=GetCharacterMovement();
            const FVector Out=ControlledBall->GetBallPhysicsVelocity();
            const FVector Direction=Out.GetSafeNormal2D();
            const FVector Incoming2D(UC42Incoming.X,UC42Incoming.Y,0.f);
            const float Selected=IsSelectedMovementSpeed(FastRunSpeed)?GetEnergyAdjustedFastRunSpeed():SelectedMovementSpeed;
            const float Dot=FVector::DotProduct(Incoming2D.GetSafeNormal2D(),Direction);
            const float Retained=FMath::Min(FMath::Min(300.f,FMath::Max(0.f,Selected)),Incoming2D.Size2D()*.70f);
            if (Move && Move->IsMovingOnGround() && Move->Velocity.SizeSquared2D()<1.f &&
                FMath::IsFinite(Selected) && !UC42Incoming.ContainsNaN() && !Out.ContainsNaN() &&
                !Direction.IsNearlyZero() && Dot>=.8660254f && Retained>=20.f &&
                FVector::DotProduct(ControlledBall->GetActorLocation()-GetActorLocation(),Direction)>=15.f &&
                Out.Size2D()>=Retained+200.f && !Move->HasAnimRootMotion())
            {
                Move->Velocity=Incoming2D.GetSafeNormal2D()*Retained;
                UC42CarryBall=ControlledBall;
                UC42CarrySerial=ControlledBall->GetTargetKickLaunchSerial();
                UC42CarryDirection=Direction;
                UC42CarryInitialSpeed=Retained;
                UC42CarryStart=GetWorld()->GetTimeSeconds();
                SOCCER_TRACE_EVENT83(this,ChainedAutoPassSequence3439,INDEX_NONE,TEXT("HUMAN_ORDER_UC42_INERTIA_START"),
                    FString::Printf(TEXT("incoming=%.3f retained=%.3f dot=%.4f ballSpeed=%.3f serial=%u"),
                        Incoming2D.Size2D(),Retained,Dot,Out.Size2D(),UC42CarrySerial));
            }
            else
                SOCCER_TRACE_EVENT83(this,ChainedAutoPassSequence3439,INDEX_NONE,TEXT("HUMAN_ORDER_UC42_INERTIA_SKIP"),
                    FString::Printf(TEXT("incoming=%.3f dot=%.4f ballSpeed=%.3f"),Incoming2D.Size2D(),Dot,Out.Size2D()));
            // No synthetic residual velocity on a rejected inertia check.
            // UC4.3 can nevertheless accelerate from rest once the live ball
            // has cleared the foot zone, then enter the normal follow state.
            if (bUseUC43ContinuousFollow && Move && Move->IsMovingOnGround() &&
                !Move->HasAnimRootMotion() && FMath::IsFinite(Selected) && Selected>0.f &&
                !Out.ContainsNaN() && !Direction.IsNearlyZero() &&
                FVector::DotProduct(ControlledBall->GetActorLocation()-GetActorLocation(),Direction)>=15.f &&
                Out.Size2D()>=200.f)
            {
                UAnimInstance* Anim=GetMesh()?GetMesh()->GetAnimInstance():nullptr;
                FAnimMontageInstance* Instance=Anim?Anim->GetActiveInstanceForMontage(KickMontage):nullptr;
                UC43CarryMontageInstance=Instance?Instance->GetInstanceID():INDEX_NONE;
                if (Instance)
                {
                    const bool bRetained=UC42CarryBall.IsValid();
                    if (!bRetained)
                    {
                        UC42CarryBall=ControlledBall;
                        UC42CarrySerial=ControlledBall->GetTargetKickLaunchSerial();
                        UC42CarryDirection=Direction;
                        UC42CarryInitialSpeed=0.f;
                        UC42CarryStart=GetWorld()->GetTimeSeconds();
                    }
                    SOCCER_TRACE_EVENT83(this,ChainedAutoPassSequence3439,INDEX_NONE,TEXT("HUMAN_ORDER_UC43_ARM"),
                        FString::Printf(TEXT("instance=%d retained=%.2f serial=%u"),UC43CarryMontageInstance,
                            UC42CarryInitialSpeed,UC42CarrySerial));
                }
            }
        }
	}
	else
	{
		GetWorldTimerManager().SetTimer(
			KickImpactTimerHandle, this,
			&AThirdPersonCppCharacter::PerformPendingKickImpact,
			ImpactDelay, false);
	}
}

float AThirdPersonCppCharacter::GetKickImpactDelayForMontage(
	UAnimMontage* KickMontage,
	float MontageDuration
) const
{
	float DesiredDelay = bImmediatePassKickImpact6AO55 ? 0.f : PassKickImpactDelay;

	if (
		KickMontage == StrikeLeftLegForwardJogMontage ||
		KickMontage == StrikeRightLegForwardJogMontage
		)
	{
		DesiredDelay = bStrikeKickImpactAtMontageStart6AO53 ? 0.f : StrikeKickImpactDelay;
	}

	if (DesiredDelay <= 0.f) return 0.f;
	const float MaxSafeDelay = FMath::Max(0.05f, MontageDuration - 0.05f);

	return FMath::Clamp(
		DesiredDelay,
		0.05f,
		MaxSafeDelay
	);
}

namespace
{
    // One evaluation per timer tick. Budget the next frame, not just elapsed time.
    bool ShouldWaitUC682(float Gap682,float Speed682,float Age682,float Step682)
    {
        return Gap682>10.f && Speed682>=0.f && Speed682<500.f &&
            Age682>=0.f && Age682<.120f && Step682>0.f && Age682+Step682<=.12001f;
    }

    bool ReadShotGapUC682(USkeletalMeshComponent* Mesh682,const ASoccerBall* Ball682,float& Gap682,float (&Gaps75)[2],FVector* Centers92,FVector* Segments17)
    {
        Gap682=-999.f;
        if (!IsValid(Mesh682) || !IsValid(Ball682)) return false;
        const FVector Center682=Ball682->GetActorLocation();
        float Nearest682=MAX_flt;
        for (int32 Side682=0;Side682<2;++Side682)
        {
            FName Foot682(Side682?TEXT("RightFoot"):TEXT("LeftFoot"));
            FName Toe682(Side682?TEXT("RightToeBase"):TEXT("LeftToeBase"));
            if (Mesh682->GetBoneIndex(Foot682)==INDEX_NONE) Foot682=FName(Side682?TEXT("foot_r"):TEXT("foot_l"));
            if (Mesh682->GetBoneIndex(Toe682)==INDEX_NONE) Toe682=FName(Side682?TEXT("ball_r"):TEXT("ball_l"));
            if (Mesh682->GetBoneIndex(Foot682)==INDEX_NONE || Mesh682->GetBoneIndex(Toe682)==INDEX_NONE) return false;
            const FVector A682=Mesh682->GetBoneLocation(Foot682);
            const FVector B682=Mesh682->GetBoneLocation(Toe682);
            if (A682.ContainsNaN() || B682.ContainsNaN() || FVector::DistSquared(A682,B682)<.01f) return false;
            if (Centers92) Centers92[Side682]=(A682+B682)*.5f;
            if (Segments17) { Segments17[2*Side682]=A682; Segments17[2*Side682+1]=B682; }
            const float Distance75=SoccerTurnPlanner3422::SegmentDistance(Center682,A682,B682);
            Gaps75[Side682]=Distance75-Ball682->GetBallRadiusCm();
            Nearest682=FMath::Min(Nearest682,Distance75);
        }
        Gap682=Nearest682-Ball682->GetBallRadiusCm();
        return FMath::IsFinite(Gap682);
    }
    float SideSpeedLimitUC68781()
    {
        return CVarTravelUC68781.GetValueOnGameThread()?250.f:30.f;
    }

    // Step is in seconds. Only the pre-impact horizon is estimated here.
    const TCHAR* SideRejectUC68781(float Kick781,float Next781,float XY781,float Z781,float Step781)
    {
        if (!CVarSideReachUC6878.GetValueOnGameThread()) return TEXT("DISABLED");
        if (!(Step781>0.f && Step781<=.050f)) return TEXT("STEP");
        if (!(XY781>=1.f && XY781<=SideSpeedLimitUC68781())) return TEXT("SPEED");
        if (!(FMath::Abs(Z781)<=10.f)) return TEXT("VERTICAL");
        if (XY781*Step781>9.f) return TEXT("TRAVEL");
        if (!(Kick781>=40.f)) return TEXT("KICK_GAP");
        if (!FMath::IsFinite(Next781) || Next781==-999.f || Next781>12.f) return TEXT("NEXT_GAP");
        return nullptr;
    }

    // +1 grants a single observation, -1 vetoes a pending wait.
    int32 FootChoiceUC6875(float Kick75,float Support75,float Future75,float Speed75,
        float Age75,float Step75)
    {
        if (!FMath::IsFinite(Kick75) || !FMath::IsFinite(Support75) ||
            !FMath::IsFinite(Future75) || Future75==-999.f ||
            !ShouldWaitUC682(Kick75,Speed75,Age75,Step75)) return 0;
        if (Support75<=10.f && Future75<=15.f && Kick75-FMath::Max(0.f,Future75)>=12.f)
            return 1;
        if (Age75>0.f && Support75>10.f && Kick75<=18.f && Future75>=Kick75+8.f)
            return -1;
        return 0;
    }
}

// The timer may fire after the ball moved but before either shot clock
// advanced. Reproject from the new ball position, never from the old sample.
bool AThirdPersonCppCharacter::SideExitUC687853(float Step853,bool bRecheck853) const
{
    if (!CVarSafeSideUC687853.GetValueOnGameThread()) return false;
    const FVector Here853=ControlledBall->GetActorLocation();
    const FVector Next853=Here853+ControlledBall->GetBallPhysicsVelocity()*Step853;
    const bool bExit853=!(Step853>0.f && Step853<=.050f) || Next853.ContainsNaN() ||
        !IsChargedKickBallPositionAligned(Next853,ActiveKickTarget);
#if WITH_EDITOR && WITH_EDITORONLY_DATA
    SOCCER_TRACE_EVENT83(this,0,INDEX_NONE,TEXT("HUMAN_UC687853_CHECK"),
        FString::Printf(TEXT("attempt=%u phase=%s risk=%d stepS=%.6f aligned=%d here=%s next=%s"),
        ShotAuditUC683.Attempt,bRecheck853?TEXT("RECHECK"):TEXT("REQUEST"),int32(bExit853),Step853,
        int32(IsChargedKickBallPositionAligned(Here853,ActiveKickTarget)),*Here853.ToString(),*Next853.ToString()));
#else
    (void)bRecheck853;
#endif
    return bExit853;
}

bool AThirdPersonCppCharacter::CanWaitForSideUC6878(const FVector& Next78) const
{
    if (!GetCapsuleComponent() || !IsValid(ControlledBall) || Next78.ContainsNaN() ||
        !FMath::IsNearlyEqual(ChargedKickPredictionSafetyMargin,6.f,.0001f) ||
        !FMath::IsNearlyEqual(ChargedKickAlignedMaxLateralOffset,55.f,.0001f) ||
        !IsBallWithinHumanFootPhysicalContact(ControlledBall) ||
        !IsChargedKickBallPositionAligned(ControlledBall->GetActorLocation(),ActiveKickTarget))
        return false;
    const FVector Body78=GetActorLocation();
    const float Height78=Next78.Z-Body78.Z+GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
    // Preserve radial and rear reserves. Allow up to 56 cm laterally in
    // the prediction, leaving 1 cm for integration error at impact.
    return Height78>=HumanFootContactMinimumHeight && Height78<=HumanFootContactMaximumHeight &&
        IsFreeShotContactAtPose6AO5(Next78,Body78,ActiveKickTarget,ChargedKickPredictionSafetyMargin,1.f);
}

void AThirdPersonCppCharacter::ArmSideReachUC687811(UAnimMontage* Clip7811,float Cursor7811,float Age7811)
{
    ShotWaitUC682.FootAge75=Age7811;
    ShotWaitUC682.ReachSide78=Clip7811==RunningLeftLegSidePassMontage?0:1;
    ShotWaitUC682.ReachCursor78=Cursor7811;
    ShotWaitUC682.ReachBall781=ControlledBall->GetActorLocation();
}

int32 AThirdPersonCppCharacter::FootTimingUC6875(UAnimMontage* Clip75,const float* Gaps75,
    float Age75,float Step75,bool bStart75,bool bAfterRisk7811) const
{
    if (!IsValid(Clip75) || !IsValid(ControlledBall) || !GetMesh()) return 0;
    const bool bFront77=Clip75==StandLeftLegPassMontage || Clip75==StandRightLegPassMontage;
    const bool bStand77=bFront77 || Clip75==StandLeftLegSidePassMontage || Clip75==StandRightLegSidePassMontage;
    if (!(bStand77?CVarStandTimingUC6877.GetValueOnGameThread():CVarFootTimingUC6875.GetValueOnGameThread()))
        return 0;
    const bool bLeft75=Clip75==RunningLeftLegPassMontage || Clip75==RunningLeftLegSidePassMontage ||
        Clip75==StandLeftLegPassMontage || Clip75==StandLeftLegSidePassMontage;
    const bool bRight75=Clip75==RunningRightLegPassMontage || Clip75==RunningRightLegSidePassMontage ||
        Clip75==StandRightLegPassMontage || Clip75==StandRightLegSidePassMontage;
    if (bLeft75==bRight75) return 0;
    const int32 Side75=bLeft75?0:1;
    const float Kick75=Gaps75[Side75], Support75=Gaps75[1-Side75];
    const FVector Velocity75=ControlledBall->GetBallPhysicsVelocity();
    const bool bSide781=!bStand77 && (Clip75==RunningLeftLegSidePassMontage ||
        Clip75==RunningRightLegSidePassMontage);
    // Only GATE/POLL after both ordinary and reduced reserves declined.
    // This path cannot advance an impact or authorize an ordinary wait.
    if (bAfterRisk7811 && (!bSide781 || !CVarIndependentUC687811.GetValueOnGameThread() ||
        !(Kick75>10.f && Support75>10.f) || !FMath::IsFinite(Support75))) return 0;
    const auto Decision781=[&](int32 Value781,const TCHAR* Why781,float Future781,int32 Instance781)
    {
#if WITH_EDITOR && WITH_EDITORONLY_DATA
        if (bSide781 && (Support75<=10.f || bAfterRisk7811) && SoccerTraceBridge83::Active())
        {
            const float Speed781=Velocity75.Size2D();
            SOCCER_TRACE_EVENT83(this,0,Instance781,
                (bAfterRisk7811?TEXT("HUMAN_UC687811_DECISION"):TEXT("HUMAN_UC68781_DECISION")),
                FString::Printf(TEXT("attempt=%u phase=%s clip=%s result=%d reason=%s ageS=%.6f stepS=%.6f speed=%.3f limit=%.1f travel=%.3f kick=%.3f support=%.3f nextKick=%.3f"),
                ShotAuditUC683.Attempt,bStart75?TEXT("GATE"):TEXT("POLL"),*GetNameSafe(Clip75),
                Value781,Why781,Age75,Step75,Speed781,SideSpeedLimitUC68781(),Speed781*Step75,
                Kick75,Support75,Future781));
        }
#else
        (void)Why781; (void)Future781; (void)Instance781;
#endif
        return Value781;
    };
    if (Velocity75.ContainsNaN() || !ShouldWaitUC682(Kick75,Velocity75.Size2D(),Age75,Step75))
        return Decision781(0,Kick75<=10.f?TEXT("NEAR"):Velocity75.Size2D()>=500.f?
            TEXT("SPEED"):TEXT("BUDGET"),-999.f,INDEX_NONE);
    UAnimInstance* Anim75=GetMesh()->GetAnimInstance();
    auto* Inst75=Anim75?Anim75->GetActiveInstanceForMontage(Clip75):nullptr;
    if (!Inst75) return Decision781(0,TEXT("INSTANCE"),-999.f,INDEX_NONE);
    const int32 Id781=Inst75->GetInstanceID();
    const float Cursor75=Anim75->Montage_GetPosition(Clip75);
    const bool bSideClock82=UsesStandClockUC68782(Clip75,StandLeftLegSidePassMontage,StandRightLegSidePassMontage);
    if (!FMath::IsFinite(Cursor75) || Cursor75<0.f ||
        (!bFront77 && !bSideClock82 && FMath::Abs(Cursor75-Age75)>.005f))
        return Decision781(0,TEXT("CLOCK"),-999.f,Id781);
    const float Rate77=Inst75->GetPlayRate()*Clip75->RateScale;
    const auto* Profile77=bFront77?FrontProfileUC6877(Clip75,Inst75->GetBlendTime(),Rate77):
        ProfileUC685(Clip75,Inst75->GetBlendTime(),Rate77);
    const float Time77=bSideClock82?StandLookupUC68782(Age75,Cursor75,Rate77,Step75):
        (bFront77?Cursor75+Rate77*Step75:Age75+Step75);
    const auto Pose75=SoccerShotPoseUC685::Predict(Profile77,Time77);
    // Frontal fits use cursor-local samples (nine left, ten right).
    // Do not weaken the confidence threshold for the other six profiles.
    if (bFront77)
    {
        if (!Pose75.bValid || Pose75.Count<6 || Pose75.Spread>2.f) return 0;
    }
    else if (!Pose75.IsHigh()) return Decision781(0,Pose75.Status,-999.f,Id781);
    const FVector Center75=ControlledBall->GetActorLocation()+Velocity75*Step75;
    if (Center75.ContainsNaN()) return Decision781(0,TEXT("CENTER"),-999.f,Id781);
    const FTransform Body75=GetActorTransform();
    const FVector* Pair75=Pose75.Feet+2*Side75;
    const float Next75=SoccerTurnPlanner3422::SegmentDistance(Center75,
        Body75.TransformPosition(Pair75[0]),Body75.TransformPosition(Pair75[1]))-ControlledBall->GetBallRadiusCm();
    const int32 Choice75=bAfterRisk7811?0:FootChoiceUC6875(Kick75,Support75,Next75,Velocity75.Size2D(),Age75,Step75);
    if (!bAfterRisk7811 && !Choice75) return Decision781(0,Next75>15.f?TEXT("NEXT_GAP"):TEXT("GAIN"),Next75,Id781);
    if ((bAfterRisk7811 || Choice75>0) && !bStart75 && ShotWaitUC682.FootAge75>=0.f &&
        Age75>ShotWaitUC682.FootAge75) return Decision781(0,TEXT("USED"),Next75,Id781);
    if (bAfterRisk7811 || (Choice75>0 && !CanWaitForShotUC682(Step75)))
    {
        if (!bSide781) return 0;
        const TCHAR* Reject781=SideRejectUC68781(Kick75,Next75,Velocity75.Size2D(),Velocity75.Z,Step75);
        if (Reject781) return Decision781(0,Reject781,Next75,Id781);
        if (!CanWaitForSideUC6878(Center75))
            return Decision781(0,TEXT("GEOMETRY"),Next75,Id781);
        if (SideExitUC687853(Step75,false))
            return Decision781(0,TEXT("EXIT853"),Next75,Id781);
#if WITH_EDITOR && WITH_EDITORONLY_DATA
        SOCCER_TRACE_EVENT83(this,0,Inst75->GetInstanceID(),TEXT("HUMAN_UC6878_WAIT"),
            FString::Printf(TEXT("attempt=%u phase=%s clip=%s foot=%s ageS=%.6f cursorS=%.6f stepS=%.6f speed=%.3f kick=%.3f support=%.3f nextKick=%.3f"),
            ShotAuditUC683.Attempt,bStart75?TEXT("GATE"):TEXT("POLL"),*GetNameSafe(Clip75),
            bLeft75?TEXT("L"):TEXT("R"),Age75,Cursor75,Step75,Velocity75.Size2D(),Kick75,Support75,Next75));
#endif
        return Decision781(2,TEXT("SIDE_WAIT"),Next75,Id781);
    }
#if WITH_EDITOR && WITH_EDITORONLY_DATA
    SOCCER_TRACE_EVENT83(this,0,Inst75->GetInstanceID(),(bStand77?TEXT("HUMAN_UC6877_DECISION"):TEXT("HUMAN_UC6875_DECISION")),
        FString::Printf(TEXT("attempt=%u phase=%s clip=%s foot=%s action=%s ageS=%.6f stepS=%.6f kick=%.3f support=%.3f nextKick=%.3f speed=%.2f cursorS=%.6f lookupS=%.6f n=%d spread=%.3f"),
        ShotAuditUC683.Attempt,bStart75?TEXT("GATE"):TEXT("POLL"),*GetNameSafe(Clip75),
        bLeft75?TEXT("L"):TEXT("R"),Choice75>0?TEXT("WAIT"):TEXT("EARLY"),
        Age75,Step75,Kick75,Support75,Next75,Velocity75.Size2D(),Cursor75,Time77,Pose75.Count,Pose75.Spread));
#endif
    return Decision781(Choice75,TEXT("NORMAL"),Next75,Id781);
}

bool AThirdPersonCppCharacter::CanWaitForShotUC682(float Step682,float TrialMargin851,bool bLateral852) const
{
    if (!IsValid(ControlledBall) || !GetCapsuleComponent()) return false;
    const FVector V682=ControlledBall->GetBallPhysicsVelocity();
    const float Ground682=GetActorLocation().Z-GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
    const float Height682=ControlledBall->GetActorLocation().Z-Ground682+V682.Z*Step682;
    if (Height682>HumanFootContactMaximumHeight || Height682<HumanFootContactMinimumHeight) return false;
    if (V682.Size2D()<1.f)
        return IsBallWithinHumanFootPhysicalContact(ControlledBall) &&
            IsChargedKickBallPositionAligned(ControlledBall->GetActorLocation(),ActiveKickTarget);
    if (bLateral852)
    {
        const FVector At852=ControlledBall->GetActorLocation();
        return IsBallWithinHumanFootPhysicalContact(ControlledBall) &&
            IsChargedKickBallPositionAligned(At852,ActiveKickTarget) &&
            IsFreeShotContactAtPose6AO5(At852+V682*Step682,GetActorLocation(),ActiveKickTarget,
                ChargedKickPredictionSafetyMargin,0.f,true);
    }
    return CanHumanChargedKickContactBallAtImpact(ControlledBall,ActiveKickTarget,Step682,TrialMargin851);
}

// Only invoked when the normal next-frame reserve failed. This authorizes
// one additional frame of observation, never the actual ball launch.
float AThirdPersonCppCharacter::ReserveUC6873(UAnimMontage* Clip73,float Gap73,float Age73,
    float Step73,bool bStart73,const FVector* PreviewAim73) const
{
    const FVector& Aim73=PreviewAim73?*PreviewAim73:ActiveKickTarget;
    if (!CVarReserveUC6873.GetValueOnGameThread() ||
        !FMath::IsNearlyEqual(ChargedKickPredictionSafetyMargin,6.f,.0001f) ||
        !IsValid(Clip73) || !IsValid(ControlledBall) || !GetCapsuleComponent() ||
        !FMath::IsFinite(Gap73) || Gap73<=10.f ||
        (Clip73!=RunningLeftLegPassMontage && Clip73!=RunningRightLegPassMontage &&
         Clip73!=RunningLeftLegSidePassMontage && Clip73!=RunningRightLegSidePassMontage))
        return 0.f;

    // A next-tick timer may run in the launch frame itself. Recheck live
    // geometry then, but never renew the exception after game time advances.
    if (!bStart73 && ShotWaitUC682.ReserveAge73>=0.f && Age73>ShotWaitUC682.ReserveAge73)
        return 0.f;
    const FVector Velocity73=ControlledBall->GetBallPhysicsVelocity();
    const float Speed73=Velocity73.Size2D();
    if (Velocity73.ContainsNaN() || Speed73<1.f ||
        !ShouldWaitUC682(Gap73,Speed73,Age73,Step73)) return 0.f;
    const FVector Here73=ControlledBall->GetActorLocation();
    if (!IsBallWithinHumanFootPhysicalContact(ControlledBall) ||
        !IsChargedKickBallPositionAligned(Here73,Aim73)) return 0.f;
    const FVector Next73=Here73+Velocity73*Step73;
    const float Height73=Next73.Z-GetActorLocation().Z+GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
    if (Next73.ContainsNaN() || Height73<HumanFootContactMinimumHeight ||
        Height73>HumanFootContactMaximumHeight) return 0.f;
    const float Margin73=IsChargedKickBallPositionAligned(Next73,Aim73,4.f)?4.f:
        (IsChargedKickBallPositionAligned(Next73,Aim73,2.f)?2.f:0.f);
    if (Margin73==0.f) return 0.f;

    UAnimInstance* Anim73=GetMesh()?GetMesh()->GetAnimInstance():nullptr;
    FAnimMontageInstance* Inst73=Anim73?Anim73->GetActiveInstanceForMontage(Clip73):nullptr;
    // Before PlayAnimMontage there is no instance for the new shot.
    // Immediate shots have authored delay zero and start at rate 1.
    if (!PreviewAim73 && !Inst73) return 0.f;
    const float Cursor73=PreviewAim73?0.f:Anim73->Montage_GetPosition(Clip73);
    const auto* Profile73=PreviewAim73?
        ProfileUC685(Clip73,Clip73->BlendIn.GetBlendTime(),Clip73->RateScale):
        ProfileUC685(Clip73,Inst73->GetBlendTime(),Inst73->GetPlayRate()*Clip73->RateScale);
    const auto Pose73=SoccerShotPoseUC685::Predict(Profile73,Age73+Step73);
    const auto Forecast73=EvaluateFinalStepUC686(Pose73,GetActorTransform(),Next73,
        ControlledBall->GetBallRadiusCm(),Gap73);
    // Do not count deeper intersection as extra improvement.
    const float Gain73=Gap73-FMath::Max(0.f,Forecast73.Gap);
    const bool bClock73=FMath::IsFinite(Cursor73) && Cursor73>=0.f && FMath::Abs(Cursor73-Age73)<=.005f;
    const bool bValid73=Pose73.IsHigh() && FMath::IsFinite(Forecast73.Gap) && Forecast73.Gap!=-999.f;
    const bool bUse73=bClock73 && bValid73 && (Margin73==4.f?
        (Gain73>=8.f && Forecast73.Gap<=25.f):(Gain73>=15.f && Forecast73.Gap<=15.f));
#if WITH_EDITOR && WITH_EDITORONLY_DATA
    if (!PreviewAim73)
    {
        SOCCER_TRACE_EVENT83(this,0,Inst73->GetInstanceID(),TEXT("HUMAN_UC6873_DECISION"),
            FString::Printf(TEXT("attempt=%u phase=%s clip=%s ageS=%.6f stepS=%.6f cursorS=%.6f clockOK=%d speed=%.2f margin=%.1f gap=%.3f nextGap=%.3f gain=%.3f quality=%s n=%d spread=%.3f use=%d"),
            ShotAuditUC683.Attempt,bStart73?TEXT("GATE"):TEXT("POLL"),*GetNameSafe(Clip73),Age73,Step73,
            Cursor73,int32(bClock73),Speed73,Margin73,Gap73,Forecast73.Gap,bValid73?Gain73:-999.f,
            Pose73.Status,Pose73.Count,Pose73.Spread,int32(bUse73)));
    }
#endif
    return bUse73?Margin73:0.f;
}

namespace
{
    // A 60 ms planning horizon, measured from montage start. Never renew it.
    bool FitsStepUC68785(float Age85,float Step85)
    {
        return Age85>=0.f && Step85>0.f && Age85+Step85<=.06001f;
    }

    bool ClosePoseUC68785(float Initial85,float Next85,bool bHigh85)
    {
        return bHigh85 && FMath::IsFinite(Initial85) && Initial85>=30.f &&
            FMath::IsFinite(Next85) && Next85!=-999.f && Next85<=10.f &&
            Initial85-FMath::Max(0.f,Next85)>=20.f;
    }
}

// Called only when the old gate would launch immediately, or to recheck
// an already granted UC68785 wait. No dependency on editor or trace state.
const TCHAR* AThirdPersonCppCharacter::CheckWindowUC68785(UAnimMontage* Clip85,int32 Leg85,
    float Initial85,float Live85,float Age85,float Step85,float& First85,float& Last85,float TrialMargin851,
    bool bLateral852,bool bAdaptive761) const
{
    if (!CVarPredictUC68785.GetValueOnGameThread() || !CVarFootTimingUC6875.GetValueOnGameThread())
        return TEXT("OFF");
    if (!FMath::IsFinite(Live85) || Live85==-999.f) return TEXT("POSE");
    if (Live85<=(bAdaptive761?15.f:10.f)) return TEXT("CLOSE");
    if (!FitsStepUC68785(Age85,Step85)) return TEXT("LIMIT");
    if (!GetCapsuleComponent() || !IsValid(ControlledBall) || !GetMesh() || !IsValid(Clip85))
        return TEXT("STATE");
    UAnimInstance* Anim85=GetMesh()->GetAnimInstance();
    auto* Inst85=Anim85?Anim85->GetActiveInstanceForMontage(Clip85):nullptr;
    if (!Inst85) return TEXT("INSTANCE");
    const float Cursor85=Anim85->Montage_GetPosition(Clip85);
    if (!FMath::IsFinite(Cursor85) || Cursor85<0.f || FMath::Abs(Cursor85-Age85)>.005f)
        return TEXT("CLOCK");
    const float Rate85=Inst85->GetPlayRate()*Clip85->RateScale;
    const auto* Profile85=ProfileUC685(Clip85,Inst85->GetBlendTime(),Rate85);
    if (!Profile85) return TEXT("PROFILE");
    const FVector At85=ControlledBall->GetActorLocation();
    const FVector V85=ControlledBall->GetBallPhysicsVelocity();
    if (V85.ContainsNaN() || V85.Size2D()>250.f || FMath::Abs(V85.Z)>10.f) return TEXT("SPEED");
    if (bAdaptive761 && (TrialMargin851<0.f || bLateral852 || V85.Size2D()>100.f ||
        Step85>.035f || Step85*V85.Size2D()>2.5f ||
        (Clip85!=RunningLeftLegSidePassMontage && Clip85!=RunningRightLegSidePassMontage)))
        return TEXT("LIMIT761");
    if (bLateral852)
    {
        if (!CVarLateralUC687852.GetValueOnGameThread()) return TEXT("OFF");
        if ((Clip85!=RunningLeftLegSidePassMontage && Clip85!=RunningRightLegSidePassMontage) ||
            !FMath::IsNearlyEqual(ChargedKickPredictionSafetyMargin,6.f,.0001f) ||
            !FMath::IsNearlyEqual(ChargedKickAlignedMaxLateralOffset,55.f,.0001f) ||
            TrialMargin851>=0.f || Initial85<30.f) return TEXT("CONFIG");
        if (V85.Size2D()>100.f) return TEXT("SPEED");
    }
    // Keep the same asymmetric reserve in the next-frame check and the entire window.
    if (!IsBallWithinHumanFootPhysicalContact(ControlledBall) ||
        !CanWaitForShotUC682(Step85,TrialMargin851,bLateral852))
        return TEXT("RESERVE");
    const FTransform Body85=GetActorTransform();
    const FVector Here85=GetActorLocation();
    const float Ground85=Here85.Z-GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
    const float Radius85=ControlledBall->GetBallRadiusCm();
    const float Reach85=GetHumanFootImpactMaxDistance3432();
    const FVector Origin85=ShotWaitUC682.Active?ShotWaitUC682.Origin85:At85;
    // Same short-horizon extrapolation as the existing physical safety check.
    // Reject a threat anywhere up to the sample, including a crossing between ticks.
    struct FRelative85 { FVector Pos,Vel; };
    TArray<FRelative85,TInlineAllocator<16>> Players85;
    for (TActorIterator<ASoccerCharacterBase> It85(GetWorld());It85;++It85)
    {
        ASoccerCharacterBase* Player85=*It85;
        if (!IsValid(Player85) || Player85==this || Player85->IsHidden()) continue;
        FRelative85 R85;
        R85.Pos=Player85->GetActorLocation()-At85;
        R85.Vel=Player85->GetVelocity()-V85;
        R85.Pos.Z=R85.Vel.Z=0.f;
        Players85.Add(R85);
    }
    const auto Risk85=[&](float Dt85)->const TCHAR*
    {
        const FVector Center85=At85+V85*Dt85;
        const float Height85=Center85.Z-Ground85;
        if (Center85.ContainsNaN() || Height85<HumanFootContactMinimumHeight ||
            Height85>HumanFootContactMaximumHeight || FVector::Dist2D(Origin85,Center85)>9.f)
            return TEXT("TRAVEL");
        const FVector Aim85=(ActiveKickTarget-Center85).GetSafeNormal2D();
        if (Aim85.IsNearlyZero() || FVector::DotProduct(GetActorForwardVector(),Aim85)<0.f ||
            !IsFreeShotContactAtPose6AO5(Center85,Here85,ActiveKickTarget,
                TrialMargin851>=0.f?TrialMargin851:ChargedKickPredictionSafetyMargin,0.f,bLateral852))
            return TEXT("ZONE");
        for (const auto& R85:Players85)
        {
            const float Closest85=FMath::Clamp(-FVector::DotProduct(R85.Pos,R85.Vel)/
                FMath::Max(R85.Vel.SizeSquared(),.0001f),0.f,Dt85);
            if ((R85.Pos+R85.Vel*Closest85).SizeSquared()<=Reach85*Reach85) return TEXT("PLAYER");
        }
        return nullptr;
    };
    if (const TCHAR* NowRisk85=Risk85(0.f)) return NowRisk85;
    if (const TCHAR* NextRisk85=Risk85(Step85)) return NextRisk85;
    if (Last85>=0.f)
    {
        // Frozen window. The real foot can finish earlier. Never skip out
        // of the window to chase a later minimum.
        if (Age85+Step85>Last85+.00001f) return TEXT("WINDOW_END");
        return nullptr;
    }

    // Require at least one estimated timer tick inside the continuous band.
    for (int32 Ms85=5;Ms85<=60;Ms85+=5)
    {
        const float T85=float(Ms85)/1000.f;
        if (const TCHAR* Stop85=Risk85(T85))
        {
            if (First85<0.f) return Stop85;
            break;
        }
        if (Ms85<15) continue;
        const auto Pose85=SoccerShotPoseUC685::Predict(Profile85,Cursor85+Rate85*T85);
        if (Pose85.IsHigh())
        {
            const FVector* Pair85=Pose85.Feet+2*Leg85;
            const float Gap85=SoccerTurnPlanner3422::SegmentDistance(At85+V85*T85,
                Body85.TransformPosition(Pair85[0]),Body85.TransformPosition(Pair85[1]))-Radius85;
            if (bAdaptive761?SoccerContactUC761::Useful(Initial85,Gap85):ClosePoseUC68785(Initial85,Gap85,true))
            {
                if (First85<0.f) First85=T85;
                Last85=T85;
                continue;
            }
        }
        if (First85>=0.f) break;
    }
    if (First85<0.f) return TEXT("NO_WINDOW");
    const float Tick85=FMath::Max(1,FMath::CeilToInt((First85-.00001f)/Step85))*Step85;
    return Tick85<=Last85+.00001f?nullptr:TEXT("NO_TICK");
}

#if WITH_EDITOR && WITH_EDITORONLY_DATA
// Shadow decisions only. Each trial gets its own window; a POLL never
// recreates the past with a different margin or extends a frozen deadline.
void AThirdPersonCppCharacter::AuditMarginsUC687851(UAnimMontage* Clip851,int32 Instance851,
    int32 Leg851,float Initial851,float Live851,float Age851,float Step851,
    bool bPoll851,bool bEligible851,const TCHAR* Actual851)
{
    if (!CVarMarginsUC687851.GetValueOnGameThread() || !SoccerTraceBridge83::Active() ||
        !CVarShotAuditUC683.GetValueOnGameThread() || !GetCapsuleComponent() ||
        !IsValid(ControlledBall) || ShotAuditUC683.Ball.Get()!=ControlledBall ||
        ShotAuditUC683.Montage.Get()!=Clip851 || !GetWorld() ||
        !FMath::IsFinite(Step851) || Step851<=0.f) return;
    const uint32 Attempt851=ShotAuditUC683.Attempt;
    const TCHAR* Phase851=bPoll851?TEXT("POLL"):TEXT("GATE");
    const FVector At851=ControlledBall->GetActorLocation();
    const FVector V851=ControlledBall->GetBallPhysicsVelocity();
    const FVector Next851=At851+V851*Step851;
    const FVector Here851=GetActorLocation();
    const FVector Rel851=V851-GetVelocity();
    const float Ground851=Here851.Z-GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
    const float Reach851=GetHumanFootImpactMaxDistance3432();
    const float Horizon851=bPoll851?Step851:.060f;
    float Near851=-1.f,When851=-1.f,OtherRel851=-1.f;
    ASoccerCharacterBase* Other851=nullptr;
    for (TActorIterator<ASoccerCharacterBase> It851(GetWorld());It851;++It851)
    {
        ASoccerCharacterBase* P851=*It851;
        if (!IsValid(P851) || P851==this || P851->IsHidden()) continue;
        FVector Offset851=P851->GetActorLocation()-At851;
        FVector Delta851=P851->GetVelocity()-V851;
        Offset851.Z=Delta851.Z=0.f;
        const float T851=FMath::Clamp(-FVector::DotProduct(Offset851,Delta851)/
            FMath::Max(Delta851.SizeSquared(),.0001f),0.f,Horizon851);
        const float D851=(Offset851+Delta851*T851).Size2D();
        if (!Other851 || D851<Near851)
        {
            Other851=P851; Near851=D851; When851=T851; OtherRel851=Delta851.Size2D();
        }
    }
    SOCCER_TRACE_EVENT83(this,0,Instance851,TEXT("HUMAN_UC687851_CONTEXT"),
        FString::Printf(TEXT("attempt=%u phase=%s ageS=%.6f stepS=%.6f clip=%s leg=%d kick=%.3f initial=%.3f actual=%s eligible=%d configured=%.3f speed=%.3f relXY=%.3f vz=%.3f height=%.3f physical=%d near=%s opp=%d minXY=%.3f atS=%.6f otherRel=%.3f reach=%.3f"),
        Attempt851,Phase851,Age851,Step851,*GetNameSafe(Clip851),Leg851,Live851,Initial851,Actual851,
        int32(bEligible851),ChargedKickPredictionSafetyMargin,V851.Size2D(),Rel851.Size2D(),V851.Z,
        Next851.Z-Ground851,int32(IsBallWithinHumanFootPhysicalContact(ControlledBall)),
        *GetNameSafe(Other851),Other851?int32(Other851->GetTeam()!=GetTeam()):-1,Near851,When851,OtherRel851,Reach851));

    // Signed headroom to the actual three limits. Negative means outside.
    // Use the live predicate for decisions, even at a rounded boundary.
    const auto Headroom851=[&](const FVector& B851,float M851)
    {
        FVector Dir851=(ActiveKickTarget-B851).GetSafeNormal2D();
        if (Dir851.IsNearlyZero()) Dir851=GetActorForwardVector().GetSafeNormal2D();
        FVector To851=B851-Here851;
        To851.Z=0.f;
        const float Max851=FMath::Max(1.f,FMath::Min(Reach851,ChargedKickAlignedMaxDistance)-M851);
        const float Side851=FMath::Max(1.f,FMath::Min(ChargedKickAlignedMaxLateralOffset,Max851)-M851);
        return FVector(Max851-To851.Size2D(),Side851-FMath::Abs(FVector::CrossProduct(Dir851,To851).Z),
            FVector::DotProduct(To851,Dir851)+FMath::Max(0.f,ChargedKickAlignedRearTolerance-M851));
    };
    for (int32 Cm851=6;Cm851>=0;--Cm851)
    {
        const float M851=float(Cm851);
        float First851=bPoll851?ShotWaitUC682.First85:-1.f;
        float Last851=bPoll851?ShotWaitUC682.Last85:-1.f;
        const TCHAR* Why851=bEligible851?CheckWindowUC68785(Clip851,Leg851,Initial851,Live851,
            Age851,Step851,First851,Last851,M851):TEXT("BASELINE");
        const FVector Now851=Headroom851(At851,M851);
        const FVector NextRoom851=Headroom851(Next851,M851);
        const bool bNext851=IsChargedKickBallPositionAligned(Next851,ActiveKickTarget,M851);
        const bool bSame851=FMath::IsNearlyEqual(M851,ChargedKickPredictionSafetyMargin,.0001f);
        const TCHAR* Decision851=Why851?Why851:TEXT("WAIT");
        const int32 Match851=bEligible851 && bSame851 && !(bPoll851 && ShotWaitUC682.bLateral852)?int32(FCString::Strcmp(Actual851,Decision851)==0):-1;
        SOCCER_TRACE_EVENT83(this,0,Instance851,TEXT("HUMAN_UC687851_TRIAL"),
            FString::Printf(TEXT("attempt=%u phase=%s ageS=%.6f cm=%d nextOK=%d nowRad=%.3f nowLat=%.3f nowRear=%.3f nextRad=%.3f nextLat=%.3f nextRear=%.3f decision=%s firstS=%.6f lastS=%.6f match=%d"),
            Attempt851,Phase851,Age851,Cm851,int32(bNext851),Now851.X,Now851.Y,Now851.Z,
            NextRoom851.X,NextRoom851.Y,NextRoom851.Z,Decision851,First851,Last851,Match851));
    }
}
#endif

bool AThirdPersonCppCharacter::BeginShotWaitUC682(UAnimMontage* Montage682)
{
    if (!CVarShotWaitUC682.GetValueOnGameThread() || !GetWorld() || !IsValid(ControlledBall) ||
        !bActiveKickUsesChargedTrajectory || bActiveKickWasHumanRestartExecution || bActiveKickHasImpactedBall ||
        ActiveKickMode!=ESoccerPendingKickMode::KickAndRelease || SoccerControlState!=ESoccerPlayerControlState::Kicking)
        return false;
    UAnimInstance* Anim682=GetMesh()?GetMesh()->GetAnimInstance():nullptr;
    const FAnimMontageInstance* Inst682=Anim682 && Montage682?Anim682->GetActiveInstanceForMontage(Montage682):nullptr;
    if (!Inst682 || !Anim682->Montage_IsPlaying(Montage682)) return false;
    float Gap682=-999.f;
    const float Step682=GetWorld()->GetDeltaSeconds();
    const float Speed682=ControlledBall->GetBallPhysicsVelocity().Size2D();
    float Gaps75[2]={};
    const bool bFeet75=ReadShotGapUC682(GetMesh(),ControlledBall,Gap682,Gaps75);
    int32 Choice78=bFeet75 && Gap682<=10.f?
        FootTimingUC6875(Montage682,Gaps75,0.f,Step682,true):0;
    const bool bEligible73=bFeet75 &&
        ShouldWaitUC682(Gap682,Speed682,0.f,Step682);
    const bool bNormal73=bEligible73 && CanWaitForShotUC682(Step682);
    const float Extra73=bEligible73 && !bNormal73?ReserveUC6873(Montage682,Gap682,0.f,Step682,true):0.f;
    if (bEligible73 && !bNormal73 && Extra73<=0.f)
        Choice78=FootTimingUC6875(Montage682,Gaps75,0.f,Step682,true,true);
    const bool bFootWait75=Choice78>0;
    const bool bPrior85=bFootWait75 || bNormal73 || Extra73>0.f;
    const bool bLeft85=Montage682==RunningLeftLegPassMontage || Montage682==RunningLeftLegSidePassMontage;
    const bool bRight85=Montage682==RunningRightLegPassMontage || Montage682==RunningRightLegSidePassMontage;
    const int32 Leg85=bLeft85?0:1;
    float First85=-1.f,Last85=-1.f;
    bool bWindow85=false;
    bool bUseLateral852=false;
    if (!bPrior85 && bFeet75 && bLeft85!=bRight85 && Gaps75[Leg85]>=30.f &&
        CVarPredictUC68785.GetValueOnGameThread())
    {
        const TCHAR* Rejection85=CheckWindowUC68785(Montage682,Leg85,Gaps75[Leg85],Gaps75[Leg85],
            0.f,Step682,First85,Last85);
        bWindow85=Rejection85==nullptr;
#if WITH_EDITOR && WITH_EDITORONLY_DATA
        AuditMarginsUC687851(Montage682,Inst682->GetInstanceID(),Leg85,Gaps75[Leg85],Gaps75[Leg85],
            0.f,Step682,false,true,Rejection85?Rejection85:TEXT("WAIT"));
        SOCCER_TRACE_EVENT83(this,0,Inst682->GetInstanceID(),TEXT("HUMAN_UC68785_GATE"),
            FString::Printf(TEXT("attempt=%u leg=%d reason=%s kick=%.3f support=%.3f speed=%.3f stepS=%.6f firstS=%.6f lastS=%.6f"),
            ShotAuditUC683.Attempt,Leg85,Rejection85?Rejection85:TEXT("WAIT"),Gaps75[Leg85],Gaps75[1-Leg85],
            Speed682,Step682,First85,Last85));
#endif
        // A second pass can only recover a geometric rejection. Use fresh
        // bounds so a rejected partial window cannot look like an active poll.
        if (Rejection85 && CVarLateralUC687852.GetValueOnGameThread() &&
            (Montage682==RunningLeftLegSidePassMontage || Montage682==RunningRightLegSidePassMontage) &&
            (FCString::Strcmp(Rejection85,TEXT("RESERVE"))==0 || FCString::Strcmp(Rejection85,TEXT("ZONE"))==0))
        {
            float Begin852=-1.f,End852=-1.f;
            const TCHAR* Stop852=CheckWindowUC68785(Montage682,Leg85,Gaps75[Leg85],Gaps75[Leg85],
                0.f,Step682,Begin852,End852,-1.f,true);
            if (!Stop852)
            {
                bUseLateral852=true;
                bWindow85=true;
                First85=Begin852;
                Last85=End852;
            }
#if WITH_EDITOR && WITH_EDITORONLY_DATA
            SOCCER_TRACE_EVENT83(this,0,Inst682->GetInstanceID(),TEXT("HUMAN_UC687852_GATE"),
                FString::Printf(TEXT("attempt=%u leg=%d base=%s reason=%s kick=%.3f speed=%.3f stepS=%.6f firstS=%.6f lastS=%.6f"),
                ShotAuditUC683.Attempt,Leg85,Rejection85,Stop852?Stop852:TEXT("WAIT"),Gaps75[Leg85],
                Speed682,Step682,Begin852,End852));
#endif
        }
    }
    float Margin761=-1.f;
#if WITH_EDITOR && WITH_EDITORONLY_DATA
    // Last chance before an immediate CONTACT_RISK launch. Leave existing
    // UC6 windows, near-foot choices and the final impact checks intact.
    if (!bPrior85 && !bWindow85 && bEligible73 && !bNormal73 && bLeft85!=bRight85 &&
        (Montage682==RunningLeftLegSidePassMontage || Montage682==RunningRightLegSidePassMontage) &&
        Stride75.Mode==3 && Sequence76.Plan && Sequence76.Order==ActiveOrderUC741 &&
        bLinkedShot761 && Sequence76.Ball==ControlledBall->GetUniqueID() &&
        GetWorld()->GetTimeSeconds()-Sequence76.Start<=1.25f &&
        CVarLateralUC687852.GetValueOnGameThread())
    {
        const float Trial761=SoccerContactUC761::Reserve(Speed682,ControlledBall->GetBallPhysicsVelocity().Z,
            Step682,Gaps75[Leg85],Gaps75[1-Leg85]);
        float First761=-1.f,Last761=-1.f;
        const TCHAR* Reject761=Trial761<0.f?TEXT("LIMIT761"):CheckWindowUC68785(Montage682,Leg85,
            Gaps75[Leg85],Gaps75[Leg85],0.f,Step682,First761,Last761,Trial761,false,true);
        if (!Reject761)
        {
            Margin761=Trial761;
            First85=First761;
            Last85=Last761;
            bWindow85=true;
        }
        SOCCER_TRACE_EVENT83(this,0,Inst682->GetInstanceID(),TEXT("HUMAN_UC761_GATE"),
            FString::Printf(TEXT("order=%u src=%u leg=%d kick=%.3f support=%.3f speed=%.3f dt=%.6f margin=%.3f first=%.5f last=%.5f decision=%s"),
            ActiveOrderUC741,Sequence76.Source,Leg85,Gaps75[Leg85],Gaps75[1-Leg85],Speed682,Step682,
            Trial761,First761,Last761,Reject761?Reject761:TEXT("WAIT")));
    }
#endif
    const bool bWait682=bPrior85 || bWindow85;
#if WITH_EDITOR && WITH_EDITORONLY_DATA
    if (bFeet75 && bLeft85!=bRight85 && (bPrior85 || Gaps75[Leg85]<30.f ||
        !CVarPredictUC68785.GetValueOnGameThread()))
        AuditMarginsUC687851(Montage682,Inst682->GetInstanceID(),Leg85,Gaps75[Leg85],Gaps75[Leg85],
            0.f,Step682,false,false,bPrior85?TEXT("PRIOR_WAIT"):TEXT("BYPASS"));
    MarginsUC684(Gap682,Speed682,0.f,Step682,bWait682);
    if (CVarTimingAuditUC686.GetValueOnGameThread() && SoccerTraceBridge83::Active())
    {
        SOCCER_TRACE_EVENT83(this,0,Inst682->GetInstanceID(),TEXT("HUMAN_UC6861_CLIP"),
            FString::Printf(TEXT("clip=%s wait=%d lengthS=%.6f rateScale=%.4f blendOutS=%.6f triggerS=%.6f autoOut=%d"),
            *GetNameSafe(Montage682),int32(bWait682),Montage682->GetPlayLength(),Montage682->RateScale,
            Montage682->BlendOut.GetBlendTime(),Montage682->BlendOutTriggerTime,int32(Montage682->bEnableAutoBlendOut)));
    }
    if (GetCapsuleComponent() && ShotAuditUC683.Arm>=0.f && CVarShotAuditUC683.GetValueOnGameThread() && SoccerTraceBridge83::Active())
    {
        const TCHAR* Gate683=Margin761>=0.f?TEXT("UC761_WAIT"):bWindow85?TEXT("UC68785_WAIT"):Choice78==2?TEXT("UC6878_WAIT"):bFootWait75?TEXT("UC6875_WAIT"):Extra73>0.f?TEXT("UC6873_WAIT"):bWait682?TEXT("WAIT"):(Gap682==-999.f?TEXT("MISSING_POSE"):
            (Gap682<=10.f?TEXT("NEAR"):(Speed682>=500.f?TEXT("FAST"):
            (!ShouldWaitUC682(Gap682,Speed682,0.f,Step682)?TEXT("FRAME_BUDGET"):TEXT("CONTACT_RISK")))));
        const FVector Next683=ControlledBall->GetActorLocation()+ControlledBall->GetBallPhysicsVelocity()*Step682;
        const float Z683=Next683.Z-GetActorLocation().Z+GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
        const bool bHeight683=Z683>=HumanFootContactMinimumHeight && Z683<=HumanFootContactMaximumHeight;
        const bool bPlain683=IsChargedKickBallPositionAligned(Next683,ActiveKickTarget);
        const bool bMargin683=IsChargedKickBallPositionAligned(Next683,ActiveKickTarget,ChargedKickPredictionSafetyMargin);
        MarkShotUC6872(TEXT("GATE"),Gate683,Gap682);
        SOCCER_TRACE_EVENT83(this,0,Inst682->GetInstanceID(),TEXT("HUMAN_UC683_GATE"),
            FString::Printf(TEXT("attempt=%u reason=%s gap=%.3f speed=%.3f nextHeightOK=%d nextAligned=%d nextMarginOK=%d margin=%.2f"),
                ShotAuditUC683.Attempt,Gate683,Gap682,Speed682,bHeight683?1:0,bPlain683?1:0,bMargin683?1:0,ChargedKickPredictionSafetyMargin));
    }
#endif
    SOCCER_TRACE_EVENT83(this,0,Inst682->GetInstanceID(),TEXT("HUMAN_UC682_START"),
        FString::Printf(TEXT("wait=%d initialGap=%.3f ballSpeed=%.3f stepS=%.6f montage=%s"),
        bWait682?1:0,Gap682,Speed682,Step682,*GetNameSafe(Montage682)));
    if (!bWait682) return false;

    ShotWaitUC682.Ball=ControlledBall;
    ShotWaitUC682.Montage=Montage682;
    ShotWaitUC682.Instance=Inst682->GetInstanceID();
    ShotWaitUC682.Serial=ControlledBall->GetTargetKickLaunchSerial();
    ShotWaitUC682.Start=GetWorld()->GetTimeSeconds();
    if (bWindow85)
    {
        ShotWaitUC682.Margin761=Margin761;
        ShotWaitUC682.bLateral852=bUseLateral852;
        ShotWaitUC682.WindowLeg85=Leg85;
        ShotWaitUC682.First85=First85;
        ShotWaitUC682.Last85=Last85;
        ShotWaitUC682.InitialKick85=Gaps75[Leg85];
        ShotWaitUC682.Origin85=ControlledBall->GetActorLocation();
    }
    ShotWaitUC682.InitialGap=Gap682;
    ShotWaitUC682.ReserveAge73=Extra73>0.f?0.f:-1.f;
    ShotWaitUC682.ReserveGap73=Extra73>0.f?Gap682:-999.f;
    ShotWaitUC682.FootAge75=bFootWait75?0.f:-1.f;
    if (Choice78==2)
    {
        ArmSideReachUC687811(Montage682,Anim682->Montage_GetPosition(Montage682),0.f);
    }
    // The Stand animation can consume the granted step before world time advances.
    const bool bStand77=Montage682==StandLeftLegPassMontage || Montage682==StandRightLegPassMontage ||
        Montage682==StandLeftLegSidePassMontage || Montage682==StandRightLegSidePassMontage;
    ShotWaitUC682.StandCursor77=bFootWait75 && bStand77?Anim682->Montage_GetPosition(Montage682):-1.f;
    ShotWaitUC682.ReserveCm73=Extra73;
    ShotWaitUC682.Active=true;
    KickImpactTimerHandle=GetWorldTimerManager().SetTimerForNextTick(this,&AThirdPersonCppCharacter::PollShotUC682);
    return true;
}

void AThirdPersonCppCharacter::ResetShotWaitUC682(const TCHAR* Reason682)
{
    if (!ShotWaitUC682.Active) return;
    GetWorldTimerManager().ClearTimer(KickImpactTimerHandle);
#if WITH_EDITOR && WITH_EDITORONLY_DATA
    if (Reason682)
    {
        if (ShotWaitUC682.RunningLeg7613!=INDEX_NONE && EnabledUC7617(Stride75.Mode))
        {
            ASoccerCharacterBase* Owner17=IsValid(MatchManager)?MatchManager->GetPossessingCharacter():nullptr;
            ASoccerCharacterBase* Touch17=IsValid(MatchManager)?MatchManager->GetLastTouchCharacter():nullptr;
            const bool Changed17=IsValid(Touch17) && Touch17!=this && Touch17->GetUniqueID()!=ShotWaitUC682.Touch17;
            SOCCER_TRACE_EVENT83(this,0,ShotWaitUC682.Instance,TEXT("HUMAN_UC7617_ABORT"),
                FString::Printf(TEXT("chargeId=%u reason=%s owner=%s last=%s changed=%d serialBefore=%u serialNow=%u"),
                Charge7612,Reason682,*GetNameSafe(Owner17),*GetNameSafe(Touch17),
                int(Changed17),ShotWaitUC682.Serial,IsValid(ControlledBall)?ControlledBall->GetTargetKickLaunchSerial():0u));
        }
        if (ShotWaitUC682.WindowLeg85!=INDEX_NONE)
            SOCCER_TRACE_EVENT83(this,0,ShotWaitUC682.Instance,TEXT("HUMAN_UC68785_CANCEL"),
                FString::Printf(TEXT("attempt=%u reason=%s lateral852=%d"),ShotAuditUC683.Attempt,Reason682,
                    int32(ShotWaitUC682.bLateral852)));
        if (ShotWaitUC682.ReachSide78!=INDEX_NONE)
            SOCCER_TRACE_EVENT83(this,0,ShotWaitUC682.Instance,TEXT("HUMAN_UC6878_CANCEL"),
                FString::Printf(TEXT("attempt=%u reason=%s"),ShotAuditUC683.Attempt,Reason682));
        if (ShotWaitUC682.ReserveCm73>0.f)
            SOCCER_TRACE_EVENT83(this,0,ShotWaitUC682.Instance,TEXT("HUMAN_UC6873_CANCEL"),
                FString::Printf(TEXT("attempt=%u reason=%s margin=%.1f before=%.3f"),
                ShotAuditUC683.Attempt,Reason682,ShotWaitUC682.ReserveCm73,ShotWaitUC682.ReserveGap73));
        MarkShotUC6872(TEXT("CANCEL"),Reason682);
        WindowUC6872.Closed=true;
        if (ASoccerBall* Ball682=ShotWaitUC682.Ball.Get()) Ball682->CancelShotUC681(this,Reason682);
        SOCCER_TRACE_EVENT83(this,0,ShotWaitUC682.Instance,TEXT("HUMAN_UC682_CANCEL"),
            FString::Printf(TEXT("reason=%s elapsedS=%.6f initialGap=%.3f"),Reason682,
            GetWorld()->GetTimeSeconds()-ShotWaitUC682.Start,ShotWaitUC682.InitialGap));
    }
#endif
    ShotWaitUC682=FShotWaitUC682();
}

void AThirdPersonCppCharacter::PollShotUC682()
{
    ResolveShotUC682(false);
}

void AThirdPersonCppCharacter::ResolveShotUC682(bool bFinishing682)
{
    if (!ShotWaitUC682.Active) return;
    if (SoccerControlState!=ESoccerPlayerControlState::Kicking)
    {
        // An external state transition now owns the player. Do not let the
        // old montage's finish handler return it to manual control.
        ResetShotWaitUC682(TEXT("STATE_CHANGED"));
        GetWorldTimerManager().ClearTimer(KickFinishTimerHandle);
        return;
    }
    UAnimInstance* Anim682=GetMesh()?GetMesh()->GetAnimInstance():nullptr;
    UAnimMontage* Montage682=ShotWaitUC682.Montage.Get();
    FAnimMontageInstance* Inst682=Anim682 && Montage682?Anim682->GetActiveInstanceForMontage(Montage682):nullptr;
#if WITH_EDITOR && WITH_EDITORONLY_DATA
    if (CVarTimingAuditUC686.GetValueOnGameThread() && SoccerTraceBridge83::Active())
    {
        const bool bPlaying6861=Inst682 && Anim682->Montage_IsPlaying(Montage682);
        SOCCER_TRACE_EVENT83(this,0,ShotWaitUC682.Instance,TEXT("HUMAN_UC6861_POLL"),
            FString::Printf(TEXT("clip=%s ageS=%.6f expected=%d found=%d playing=%d cursorS=%.6f weight=%.4f rate=%.4f current=%s finish=%d"),
            *GetNameSafe(Montage682),GetWorld()->GetTimeSeconds()-ShotWaitUC682.Start,
            ShotWaitUC682.Instance,Inst682?Inst682->GetInstanceID():INDEX_NONE,int32(bPlaying6861),
            Inst682?Anim682->Montage_GetPosition(Montage682):-1.f,Inst682?Inst682->GetWeight():-1.f,
            Inst682?Inst682->GetPlayRate()*Montage682->RateScale:0.f,
            *GetNameSafe(Anim682?Anim682->GetCurrentActiveMontage():nullptr),int32(bFinishing682)));
    }
#endif
    const TCHAR* Abort682=nullptr;
    if (bActiveKickHasImpactedBall ||
        ActiveKickMode!=ESoccerPendingKickMode::KickAndRelease || !bActiveKickUsesChargedTrajectory ||
        bActiveKickWasHumanRestartExecution) Abort682=TEXT("STATE_CHANGED");
    else if (!IsValid(ControlledBall) || ShotWaitUC682.Ball.Get()!=ControlledBall ||
        ControlledBall->GetTargetKickLaunchSerial()!=ShotWaitUC682.Serial) Abort682=TEXT("BALL_CHANGED");
    else if (!Inst682 || Inst682->GetInstanceID()!=ShotWaitUC682.Instance ||
        !Anim682->Montage_IsPlaying(Montage682)) Abort682=TEXT("MONTAGE_INTERRUPTED");
    else if (IsTackleActive() || IsTackleFallReactionActive() || IsTackleEvasionActive() ||
        IsAerialActionQueuedOrPlaying() || bIsHumanStealAttemptActive) Abort682=TEXT("ACTION_INTERRUPTED");
    else if (!IsHumanBallActionAllowedNow() || (IsValid(MatchManager) &&
        (MatchManager->GetSoccerBall()!=ControlledBall || MatchManager->CanHumanFootRestartTakerExecuteNow(this) ||
         !MatchManager->CanCharacterTouchBallNow(this)))) Abort682=TEXT("RULE");
    else if (IsValid(MatchManager) && IsValid(MatchManager->GetPossessingCharacter()) &&
        MatchManager->GetPossessingCharacter()!=this) Abort682=TEXT("OTHER_OWNER");
    const bool Active17=ShotWaitUC682.RunningLeg7613!=INDEX_NONE && EnabledUC7617(Stride75.Mode);
    if (Active17 && IsValid(MatchManager))
    {
        ASoccerCharacterBase* Touch17=MatchManager->GetLastTouchCharacter();
        const bool Changed17=IsValid(Touch17) && Touch17!=this && Touch17->GetUniqueID()!=ShotWaitUC682.Touch17;
        if (!Abort682 && Changed17) Abort682=TEXT("TOUCH7617");
    }
    if (!Abort682 && ShotWaitUC682.RunningLeg7613!=INDEX_NONE && bIsChargingKickRelease)
        Abort682=TEXT("NEW_CHARGE7613");
    if (!Abort682)
        if (auto* Rondo682=ASoccerRondoGameMode::Find(this))
            if (!Rondo682->CanHumanClaim(this)) Abort682=TEXT("RONDO_RULE");
    if (Abort682)
    {
        ResetShotWaitUC682(Abort682);
        // Consume the old impact so the finish callback cannot launch a second time.
        if (!bActiveKickHasImpactedBall)
        {
            bActiveKickHasImpactedBall=true;
            bActiveKickPhysicalContactMissed=true;
            bHumanPhysicalActionRetainsLogicalPossession=false;
            if (IsValid(MatchManager) && MatchManager->GetPossessingCharacter()==this)
                MatchManager->ReleaseControlledBallPossession(this);
        }
        return;
    }

    const float Age682=GetWorld()->GetTimeSeconds()-ShotWaitUC682.Start;
    const float Step682=GetWorld()->GetDeltaSeconds();
    const float Speed682=ControlledBall->GetBallPhysicsVelocity().Size2D();
    float Gap682=-999.f;
    float Gaps75[2]={};
    FVector Points17[4];
    const bool bPose682=ReadShotGapUC682(GetMesh(),ControlledBall,Gap682,Gaps75,nullptr,Active17?Points17:nullptr);
    if (ShotWaitUC682.RunningLeg7613!=INDEX_NONE)
    {
        using ERunningDecision7613=SoccerRunningContactUC7613::EDecision;
        const int32 Leg7613=ShotWaitUC682.RunningLeg7613;
        const float Gap7613=bPose682?Gaps75[Leg7613]:-999.f;
        float Effective17=Gap7613;
        if (Active17 && bPose682)
        {
            auto& W17=ShotWaitUC682;
            const FVector Center17=ControlledBall->GetActorLocation();
            const FVector& A17=Points17[2*Leg7613];
            const FVector& B17=Points17[2*Leg7613+1];
            if (Speed682>1.f && W17.Age17>=0.f && Gap7613>10.f &&
                FVector::DotProduct(GetActorForwardVector().GetSafeNormal2D(),W17.Ball17-GetActorLocation())>0.f &&
                FVector::DotProduct(GetActorForwardVector().GetSafeNormal2D(),Center17-GetActorLocation())>0.f &&
                IsFreeShotContactAtPose6AO5(Center17,GetActorLocation(),ActiveKickTarget,0.f) &&
                IsFreeShotContactAtPose6AO5(W17.Ball17,GetActorLocation(),ActiveKickTarget,0.f) &&
                IsBallWithinHumanFootPhysicalContact(ControlledBall))
                Effective17=SoccerContactUC7617::Sweep(W17.Age17,Age682,W17.Gap17,Gap7613,
                    ControlledBall->GetBallRadiusCm(),W17.Heel17,W17.Toe17,A17,B17,W17.Ball17,Center17,
                    [](const FVector& P,const FVector& A,const FVector& B)
                    { return SoccerTurnPlanner3422::SegmentDistance(P,A,B); });
            W17.Age17=Age682;
            W17.Gap17=Gap7613;
            W17.Heel17=A17;
            W17.Toe17=B17;
            W17.Ball17=Center17;
        }
        else ShotWaitUC682.Age17=-1.f;
        const ERunningDecision7613 Result7613=SoccerRunningContactUC7613::Evaluate(Age682,bPose682,Effective17,bFinishing682);
        const bool bRetry7613=Result7613==ERunningDecision7613::Miss &&
            SoccerContactUC76131::CanRetry(bRetriedRunning7613,PendingKickMode==ESoccerPendingKickMode::None,
                bIsChargingKickRelease) && !ActiveKickTarget.IsNearlyZero() &&
            ActiveKickRawChargedHorizontalSpeed>0.f;
#if WITH_EDITOR && WITH_EDITORONLY_DATA
        SOCCER_TRACE_EVENT83(this,0,ShotWaitUC682.Instance,TEXT("HUMAN_UC7613_CONTACT"),
            FString::Printf(TEXT("chargeId=%u order=%u leg=%d ageMs=%.3f pose=%d gap=%.3f speed=%.3f result=%s retry=%d"),
                Charge7612,ActiveOrderUC741,Leg7613,Age682*1000.f,int(bPose682),Gap7613,Speed682,
                Result7613==ERunningDecision7613::Contact?TEXT("CONTACT"):Result7613==ERunningDecision7613::Wait?TEXT("WAIT"):TEXT("MISS"),
                int(bRetry7613)));
#endif
        if (Result7613==ERunningDecision7613::Wait)
        {
            KickImpactTimerHandle=GetWorldTimerManager().SetTimerForNextTick(this,&AThirdPersonCppCharacter::PollShotUC682);
            return;
        }
        if (Result7613==ERunningDecision7613::Contact)
        {
            const FVector Ball76131=ControlledBall->GetActorLocation();
            const FVector Offset76131=Ball76131-GetActorLocation();
            const FVector Aim76131=(ActiveKickTarget-Ball76131).GetSafeNormal2D();
            const float Dist76131=Offset76131.Size2D();
            const bool bRadius76131=!Aim76131.IsNearlyZero() && IsBallWithinHumanFootPhysicalContact(ControlledBall) &&
                SoccerContactUC76131::ExtendedReach(Gap7613,Dist76131,FVector::DotProduct(Offset76131,Aim76131),
                    FVector::CrossProduct(Aim76131,Offset76131).Z,ChargedKickAlignedMaxDistance,
                    GetHumanFootImpactMaxDistance3432(),ChargedKickAlignedMaxLateralOffset,ChargedKickAlignedRearTolerance);
            SOCCER_TRACE_EVENT83(this,0,ShotWaitUC682.Instance,TEXT("HUMAN_UC76131_REACH"),
                FString::Printf(TEXT("distance=%.3f gap=%.3f extended=%d retried=%d"),
                    Dist76131,Gap7613,int(bRadius76131),int(bRetriedRunning7613)));
            const bool Side17=Active17 && bPose682 && !Aim76131.IsNearlyZero() &&
                (Montage682==RunningLeftLegSidePassMontage || Montage682==RunningRightLegSidePassMontage) &&
                IsBallWithinHumanFootPhysicalContact(ControlledBall) &&
                SoccerContactUC7617::Lateral(Gap7613,Dist76131,
                    FVector::DotProduct(GetActorForwardVector().GetSafeNormal2D(),Offset76131),
                    FVector::DotProduct(Offset76131,Aim76131),FVector::CrossProduct(Aim76131,Offset76131).Z,
                    FMath::Min(ChargedKickAlignedMaxDistance,GetHumanFootImpactMaxDistance3432()),
                    ChargedKickAlignedMaxLateralOffset);
#if WITH_EDITOR && WITH_EDITORONLY_DATA
            if (Active17)
                SOCCER_TRACE_EVENT83(this,0,ShotWaitUC682.Instance,TEXT("HUMAN_UC7617_CONTACT"),
                    FString::Printf(TEXT("chargeId=%u leg=%d live=%.3f effective=%.3f sweep=%d side=%d"),
                    Charge7612,Leg7613,Gap7613,Effective17,int(Effective17<Gap7613),int(Side17)));
#endif
            ResetShotWaitUC682(nullptr);
            ApplyPendingImpactUC6878(bRadius76131 || Side17);
            return;
        }
        // Consume the impact before finishing. Never launch on timeout.
        ResetShotWaitUC682(TEXT("NO_RUNNING_CONTACT7613"));
        bActiveKickHasImpactedBall=true;
        bActiveKickPhysicalContactMissed=true;
        bHumanPhysicalActionRetainsLogicalPossession=false;
        if (IsValid(MatchManager) && MatchManager->GetPossessingCharacter()==this)
            MatchManager->ReleaseControlledBallPossession(this);
        if (bRetry7613)
        {
            ArmShotRetryUC7616();
            PendingKickMode=ESoccerPendingKickMode::KickAndRelease;
            PendingKickTarget=ActiveKickTarget;
            bHasPendingKickHorizontalSpeedOverride=true;
            PendingKickHorizontalSpeedOverride=ActiveKickRawChargedHorizontalSpeed;
        }
        if (!bFinishing682)
        {
            GetWorldTimerManager().ClearTimer(KickFinishTimerHandle);
            Anim682->Montage_Stop(.10f,Montage682);
            FinishPendingKickAnimation();
        }
        return;
    }
    bool bFootWait75=false;
    const TCHAR* Why682=nullptr;
    if (bFinishing682) Why682=TEXT("FINISH");
    else if (!CVarShotWaitUC682.GetValueOnGameThread()) Why682=TEXT("DISABLED");
    else if (!bPose682) Why682=TEXT("NO_POSE");
    else if (ShotWaitUC682.WindowLeg85!=INDEX_NONE)
    {
        const int32 Leg85=ShotWaitUC682.WindowLeg85;
        Why682=CheckWindowUC68785(Montage682,Leg85,ShotWaitUC682.InitialKick85,Gaps75[Leg85],
            Age682,Step682,ShotWaitUC682.First85,ShotWaitUC682.Last85,ShotWaitUC682.Margin761,
            ShotWaitUC682.bLateral852,ShotWaitUC682.Margin761>=0.f);
        bFootWait75=Why682==nullptr;
#if WITH_EDITOR && WITH_EDITORONLY_DATA
        if (ShotWaitUC682.Margin761>=0.f)
        {
            SOCCER_TRACE_EVENT83(this,0,ShotWaitUC682.Instance,TEXT("HUMAN_UC761_POLL"),
                FString::Printf(TEXT("order=%u src=%u leg=%d ageMs=%.3f kick=%.3f support=%.3f gain=%.3f decision=%s"),
                ActiveOrderUC741,Sequence76.Source,Leg85,Age682*1000.f,Gaps75[Leg85],Gaps75[1-Leg85],
                ShotWaitUC682.InitialKick85-Gaps75[Leg85],Why682?Why682:TEXT("WAIT")));
        }
        AuditMarginsUC687851(Montage682,ShotWaitUC682.Instance,Leg85,ShotWaitUC682.InitialKick85,
            Gaps75[Leg85],Age682,Step682,true,true,Why682?Why682:TEXT("WAIT"));
        SOCCER_TRACE_EVENT83(this,0,ShotWaitUC682.Instance,TEXT("HUMAN_UC68785_POLL"),
            FString::Printf(TEXT("attempt=%u reason=%s ageS=%.6f stepS=%.6f kick=%.3f support=%.3f speed=%.3f lateral852=%d"),
            ShotAuditUC683.Attempt,Why682?Why682:TEXT("WAIT"),Age682,Step682,Gaps75[Leg85],Gaps75[1-Leg85],
            Speed682,int32(ShotWaitUC682.bLateral852)));
#endif
    }
    else if (ShotWaitUC682.ReachSide78!=INDEX_NONE)
    {
        // A next-tick timer can fire again before either clock moves.
        // Never add another step to the original one-frame prediction.
        const float Cursor78=Anim682->Montage_GetPosition(Montage682);
        if (Age682>ShotWaitUC682.FootAge75 || Cursor78>ShotWaitUC682.ReachCursor78+.0001f)
            Why682=TEXT("UC6878_STEP");
        else if (!CVarSideReachUC6878.GetValueOnGameThread() || !FMath::IsFinite(Cursor78) ||
            Speed682>SideSpeedLimitUC68781() || Speed682*Step682>9.f ||
            FMath::Abs(ControlledBall->GetBallPhysicsVelocity().Z)>10.f ||
            !IsBallWithinHumanFootPhysicalContact(ControlledBall) ||
            !IsFreeShotContactAtPose6AO5(ControlledBall->GetActorLocation(),GetActorLocation(),
                ActiveKickTarget,0.f,2.f) || Gaps75[ShotWaitUC682.ReachSide78]<=10.f)
            Why682=TEXT("UC6878_RECHECK");
        else if (SideExitUC687853(Step682,true))
            Why682=TEXT("UC687853_EXIT");
        else bFootWait75=true;
    }
    else if (ShotWaitUC682.StandCursor77>=0.f &&
        Anim682->Montage_GetPosition(Montage682)>ShotWaitUC682.StandCursor77+.0001f)
        Why682=TEXT("UC6877_STEP");
    else if (ShotWaitUC682.FootAge75>=0.f && Age682>ShotWaitUC682.FootAge75)
        Why682=TEXT("UC6875_STEP");
    else if (Gap682<=10.f)
    {
        const int32 Choice78=FootTimingUC6875(Montage682,Gaps75,Age682,Step682,false);
        bFootWait75=Choice78>0;
        if (Choice78==2)
        {
            ArmSideReachUC687811(Montage682,Anim682->Montage_GetPosition(Montage682),Age682);
        }
        if (bFootWait75)
        {
            ShotWaitUC682.FootAge75=Age682;
            if (Montage682==StandLeftLegPassMontage || Montage682==StandRightLegPassMontage ||
                Montage682==StandLeftLegSidePassMontage || Montage682==StandRightLegSidePassMontage)
                ShotWaitUC682.StandCursor77=Anim682->Montage_GetPosition(Montage682);
        }
        else Why682=TEXT("NEAR");
    }
    else if (Speed682>=500.f) Why682=TEXT("FAST");
    else if (!ShouldWaitUC682(Gap682,Speed682,Age682,Step682)) Why682=TEXT("BUDGET");
    else if (!CanWaitForShotUC682(Step682))
    {
        const float Extra73=ReserveUC6873(Montage682,Gap682,Age682,Step682,false);
        if (Extra73<=0.f)
        {
            if (FootTimingUC6875(Montage682,Gaps75,Age682,Step682,false,true)==2)
            {
                ArmSideReachUC687811(Montage682,Anim682->Montage_GetPosition(Montage682),Age682);
                bFootWait75=true;
            }
            else Why682=TEXT("EXIT_RISK");
        }
        else
        {
            if (ShotWaitUC682.ReserveAge73<0.f)
            {
                ShotWaitUC682.ReserveAge73=Age682;
                ShotWaitUC682.ReserveGap73=Gap682;
            }
            ShotWaitUC682.ReserveCm73=FMath::Min(Extra73,
                ShotWaitUC682.ReserveCm73>0.f?ShotWaitUC682.ReserveCm73:Extra73);
        }
    }
#if WITH_EDITOR && WITH_EDITORONLY_DATA
    if (bPose682 && !bFinishing682) MarginsUC684(Gap682,Speed682,Age682,Step682,!Why682);
#endif
    // Only veto the last scheduled wait. At age zero the timer can still
    // run in the same frame and the skeletal pose is the pre-montage pose.
    if (!Why682 && !bFootWait75 && Age682>0.f && Age682+2.f*Step682>.12001f &&
        CVarShotTimingUC686.GetValueOnGameThread()!=0)
    {
        const float Rate82=Inst682->GetPlayRate()*Montage682->RateScale;
        const auto* Profile686=ProfileUC685(Montage682,Inst682->GetBlendTime(),Rate82);
        const bool bSideClock82=UsesStandClockUC68782(Montage682,StandLeftLegSidePassMontage,StandRightLegSidePassMontage);
        const float Lookup82=bSideClock82?StandLookupUC68782(Age682,
            Anim682->Montage_GetPosition(Montage682),Rate82,Step682):Age682+Step682;
        const auto Pose686=SoccerShotPoseUC685::Predict(Profile686,Lookup82);
        const FVector Next686=ControlledBall->GetActorLocation()+ControlledBall->GetBallPhysicsVelocity()*Step682;
        const auto Decision686=EvaluateFinalStepUC686(Pose686,GetActorTransform(),Next686,
            ControlledBall->GetBallRadiusCm(),Gap682);
        if (Decision686.bAdvance) Why682=TEXT("UC686_EARLY");
#if WITH_EDITOR && WITH_EDITORONLY_DATA
        if (CVarTimingAuditUC686.GetValueOnGameThread() && SoccerTraceBridge83::Active())
        {
            const bool bLinked686=LiveAuditUC684() && BlendUC684.Attempt &&
                BlendUC684.Instance==ShotWaitUC682.Instance && BlendUC684.Ball.Get()==ControlledBall;
            SOCCER_TRACE_EVENT83(this,0,ShotWaitUC682.Instance,TEXT("HUMAN_UC686_DECISION"),
                FString::Printf(TEXT("attempt=%u clip=%s ageS=%.6f stepS=%.6f liveGap=%.3f nextGap=%.3f quality=%s n=%d spread=%.3f advance=%d"),
                bLinked686?BlendUC684.Attempt:0u,*GetNameSafe(Montage682),Age682,Step682,Gap682,
                Decision686.Gap,Pose686.Status,Pose686.Count,Pose686.Spread,int32(Decision686.bAdvance)));
            if (Decision686.bAdvance && bLinked686)
            {
                BlendUC684.Decision=Age682;
                BlendUC684.DecisionGap=Gap682;
                BlendUC684.Mask |= 1<<4;
            }
        }
#endif
    }
    if (!Why682 && !bFootWait75 && Age682>0.f &&
        FootTimingUC6875(Montage682,Gaps75,Age682,Step682,false)<0)
        Why682=TEXT("UC6875_EARLY");
#if WITH_EDITOR && WITH_EDITORONLY_DATA
    MarkShotUC6872(bFinishing682?TEXT("FINISH"):TEXT("POLL"),Why682?Why682:
        (ShotWaitUC682.WindowLeg85!=INDEX_NONE?TEXT("UC68785_WAIT"):ShotWaitUC682.ReachSide78!=INDEX_NONE?TEXT("UC6878_WAIT"):bFootWait75?TEXT("UC6875_WAIT"):TEXT("WAIT")),Gap682);
#endif
    if (!Why682)
    {
        KickImpactTimerHandle=GetWorldTimerManager().SetTimerForNextTick(this,&AThirdPersonCppCharacter::PollShotUC682);
        return;
    }
    SOCCER_TRACE_EVENT83(this,0,ShotWaitUC682.Instance,TEXT("HUMAN_UC682_ATTEMPT"),
        FString::Printf(TEXT("reason=%s elapsedS=%.6f initialGap=%.3f finalGap=%.3f ballSpeed=%.3f"),
        Why682,Age682,ShotWaitUC682.InitialGap,Gap682,Speed682));
#if WITH_EDITOR && WITH_EDITORONLY_DATA
    const uint32 Attempt73=ShotAuditUC683.Attempt;
    const float Before73=ShotWaitUC682.ReserveGap73;
    const float Used73=ShotWaitUC682.ReserveCm73;
    const float Since73=Age682-ShotWaitUC682.ReserveAge73;
    const float InitialGap686=ShotWaitUC682.InitialGap;
    const uint32 ChargedBefore6861=ControlledBall->GetChargedLaunchCountUC6861();
    const auto Ball686=ShotWaitUC682.Ball;
    const bool bUsed852=ShotWaitUC682.bLateral852;
    const int32 Selected85=ShotWaitUC682.WindowLeg85;
    const float Before85=ShotWaitUC682.InitialKick85;
    const int32 Instance686=ShotWaitUC682.Instance;
#endif
    const int32 Side78=ShotWaitUC682.ReachSide78;
    const float Live78=Side78!=INDEX_NONE && bPose682?Gaps75[Side78]:-999.f;
    const float Travel781=Side78!=INDEX_NONE?
        FVector::Dist2D(ShotWaitUC682.ReachBall781,ControlledBall->GetActorLocation()):0.f;
    // A wait alone never authorizes a wider strike. Require live evidence
    // from the selected foot. Ordinary alignment still works independently.
    const bool bExtend78=Side78!=INDEX_NONE && bPose682 && !bFinishing682 &&
        CVarSideReachUC6878.GetValueOnGameThread() && Age682<=.12001f &&
        (!CVarTravelUC68781.GetValueOnGameThread() || Travel781<=9.f) &&
        FMath::IsFinite(Live78) && Live78<=15.f && Speed682<=SideSpeedLimitUC68781() &&
        FMath::Abs(ControlledBall->GetBallPhysicsVelocity().Z)<=10.f &&
        FMath::IsNearlyEqual(ChargedKickAlignedMaxLateralOffset,55.f,.0001f) &&
        !IsChargedKickBallPositionAligned(ControlledBall->GetActorLocation(),ActiveKickTarget) &&
        IsFreeShotContactAtPose6AO5(ControlledBall->GetActorLocation(),GetActorLocation(),ActiveKickTarget,0.f,2.f);
    ResetShotWaitUC682(nullptr);
    ApplyPendingImpactUC6878(bExtend78);
#if WITH_EDITOR && WITH_EDITORONLY_DATA
    if (Selected85!=INDEX_NONE)
    {
        const bool bHit85=Ball686.IsValid() && Ball686->GetChargedLaunchCountUC6861()==ChargedBefore6861+1u;
        SOCCER_TRACE_EVENT83(this,0,Instance686,TEXT("HUMAN_UC68785_RESULT"),
            FString::Printf(TEXT("attempt=%u leg=%d reason=%s ageS=%.6f initial=%.3f kick=%.3f launched=%d lateral852=%d"),
            Attempt73,Selected85,Why682,Age682,Before85,bPose682?Gaps75[Selected85]:-999.f,int32(bHit85),int32(bUsed852)));
    }
    if (Side78!=INDEX_NONE)
    {
        const bool bHit78=Ball686.IsValid() && Ball686->GetChargedLaunchCountUC6861()==ChargedBefore6861+1u;
        SOCCER_TRACE_EVENT83(this,0,Instance686,TEXT("HUMAN_UC6878_RESULT"),
            FString::Printf(TEXT("attempt=%u reason=%s foot=%s ageS=%.6f liveKick=%.3f extended=%d launched=%d travel=%.3f speed=%.3f"),
            Attempt73,Why682,Side78?TEXT("R"):TEXT("L"),Age682,Live78,int32(bExtend78),int32(bHit78),Travel781,Speed682));
    }
#endif
#if WITH_EDITOR && WITH_EDITORONLY_DATA
    if (Used73>0.f && SoccerTraceBridge83::Active())
    {
        const bool bHit73=Ball686.IsValid() && Ball686->GetChargedLaunchCountUC6861()==ChargedBefore6861+1u;
        SOCCER_TRACE_EVENT83(this,0,Instance686,TEXT("HUMAN_UC6873_RESULT"),
            FString::Printf(TEXT("attempt=%u reason=%s margin=%.1f ageS=%.6f sinceFirstS=%.6f before=%.3f finalGap=%.3f gain=%.3f launched=%d"),
            Attempt73,Why682,Used73,Age682,Since73,Before73,Gap682,
            bHit73 && bPose682?Before73-FMath::Max(0.f,Gap682):-999.f,int32(bHit73)));
    }
    if (CVarTimingAuditUC686.GetValueOnGameThread() && SoccerTraceBridge83::Active())
    {
        const uint32 Count6861=Ball686.IsValid()?Ball686->GetChargedLaunchCountUC6861():ChargedBefore6861;
        const bool bLaunched686=Ball686.IsValid() && Count6861==ChargedBefore6861+1u;
        const bool bSame686=BlendUC684.Instance==Instance686 && BlendUC684.Ball.Get()==Ball686.Get();
        if (bSame686 && !bLaunched686) BlendUC684.Mask &= ~(1<<4);
        SOCCER_TRACE_EVENT83(this,0,Instance686,TEXT("HUMAN_UC686_RESULT"),
            FString::Printf(TEXT("attempt=%u reason=%s elapsedS=%.6f launched=%d initialGap=%.3f finalGap=%.3f chargedBefore=%u chargedAfter=%u"),
            bSame686?BlendUC684.Attempt:0u,Why682,Age682,int32(bLaunched686),InitialGap686,Gap682,ChargedBefore6861,Count6861));
    }
#endif
}

void AThirdPersonCppCharacter::PerformPendingKickImpact()
{
    ApplyPendingImpactUC6878(false);
}

void AThirdPersonCppCharacter::ApplyPendingImpactUC6878(bool bSideReach78)
{
	if (ControlledBall == nullptr)
	{
		bActiveKickHasImpactedBall = true;
		bActiveKickPhysicalContactMissed = true;
		ReleaseHumanPhysicalPossession(
			false,
			TEXT("KickBallMissingAtImpact")
		);
		return;
	}

	if (bActiveKickHasImpactedBall)
	{
		return;
	}
    const float Front7611=FVector::DotProduct(GetActorForwardVector().GetSafeNormal2D(),
        ControlledBall->GetActorLocation()-GetActorLocation());
    const bool bBlocked7611=bActiveKickUsesChargedTrajectory && !bActiveKickWasHumanRestartExecution &&
        ActiveKickMode==ESoccerPendingKickMode::KickAndRelease &&
        RearBallUC7611(Stride75.Mode,Front7611,ChargedKickAlignedRearTolerance);
#if WITH_EDITOR && WITH_EDITORONLY_DATA
    if (Stride75.Mode==3 && bActiveKickUsesChargedTrajectory && !bActiveKickWasHumanRestartExecution)
        SOCCER_TRACE_EVENT83(this,0,INDEX_NONE,TEXT("HUMAN_UC7611_IMPACT"),
            FString::Printf(TEXT("order=%u front=%.3f rearBlocked=%d yaw=%.2f"),ActiveOrderUC741,
            Front7611,int32(bBlocked7611),GetActorRotation().Yaw));
#endif
    const bool bUC11FinalMontage=ActiveKickMode==ESoccerPendingKickMode::KickAndFollow && IsUC11ReverseOrder(ActiveKickTarget);
    const bool bUC11ImpactRejected=bUC11FinalMontage && (!IsUC11FinalAligned(ActiveKickTarget) ||
        !CheckHumanFootGeometry3433(TEXT("UC11_FINAL_IMPACT"),true));
    if (bUC11ImpactRejected)
    {
        SOCCER_TRACE_EVENT83(this,ChainedAutoPassSequence3439,INDEX_NONE,TEXT("HUMAN_ORDER_UC11_FINAL_REJECT"),FString(TEXT("route=MONTAGE reason=LIVE_ALIGNMENT")));
    }

	if (
		!bActiveKickWasHumanRestartExecution &&
		(
            bUC11ImpactRejected || bBlocked7611 ||
			!IsBallWithinHumanFootPhysicalContact(ControlledBall) ||
			(
				bActiveKickUsesChargedTrajectory && !bSideReach78 &&
				!IsChargedKickBallPositionAligned(
					ControlledBall->GetActorLocation(), ActiveKickTarget
				)
			)
		)
	)
	{
#if WITH_EDITOR && WITH_EDITORONLY_DATA
        if (IsValid(ControlledBall)) ControlledBall->CancelShotUC681(this,bBlocked7611?TEXT("BALL_BEHIND7611"):!IsBallWithinHumanFootPhysicalContact(ControlledBall)?TEXT("PHYSICAL_CONTACT"):TEXT("ALIGNMENT"));
#endif
		if (bActiveKickUsesChargedTrajectory)
		{
			UE_LOG(LogTemp, Display, TEXT("[HumanShot6AO2] CONTACT MISS distance=%.1f ballSpeed=%.1f ball=%s player=%s foot=%d aligned=%d"),
				FVector::Dist2D(GetActorLocation(), ControlledBall->GetActorLocation()), ControlledBall->GetBallPhysicsVelocity().Size2D(),
				*ControlledBall->GetActorLocation().ToCompactString(), *GetActorLocation().ToCompactString(),
				IsBallWithinHumanFootPhysicalContact(ControlledBall) ? 1 : 0,
				IsChargedKickBallPositionAligned(ControlledBall->GetActorLocation(), ActiveKickTarget) ? 1 : 0);
		}
		// A moving ball may leave the strike zone between the animation
		// starting and its real impact. Never kick a distant ball, but do NOT
		// silently discard the charged right-click request either.
		const bool bRetryChargedShot =
            (!bLimitShotRetry76131 || SoccerContactUC76131::CanRetry(bRetriedRunning7613,
                PendingKickMode==ESoccerPendingKickMode::None,bIsChargingKickRelease)) &&
			bActiveKickUsesChargedTrajectory &&
			!bActiveKickWasHumanRestartExecution &&
			ActiveKickMode == ESoccerPendingKickMode::KickAndRelease &&
			!ActiveKickTarget.IsNearlyZero() &&
			ActiveKickRawChargedHorizontalSpeed > 0.0f &&
			IsHumanBallActionAllowedNow();

		bActiveKickHasImpactedBall = true;
		bActiveKickPhysicalContactMissed = true;
		if (!bActiveKickWasHumanRestartExecution && ActiveKickMode == ESoccerPendingKickMode::KickAndFollow &&
			AutoPassMontageBall34392.Get() == ControlledBall && QueueAutoPassRecovery34392(TEXT("MONTAGE_CONTACT"))) return;
		ReleaseHumanPhysicalPossession(
			false,
			TEXT("KickFootContactMissAtImpact")
		);
		if (bRetryChargedShot)
		{
            if (bLimitShotRetry76131) ArmShotRetryUC7616();
			PendingKickMode = ESoccerPendingKickMode::KickAndRelease;
			PendingKickTarget = ActiveKickTarget;
			bHasPendingKickHorizontalSpeedOverride = true;
			PendingKickHorizontalSpeedOverride = ActiveKickRawChargedHorizontalSpeed;
			ActivateHumanBallClaim();
			ShowReleaseTargetMarker(PendingKickTarget);
			LogHumanPossessionDebugEvent(
				TEXT("KICK_RETRY"),
				TEXT("ChargedShotPreservedAfterMissedContact")
			);
		}
		return;
	}

	bActiveKickHasImpactedBall = true;

	const bool bRetryMontage34392 = bUseAutoPassRecovery34392 && AutoPassRetryUntil34392 >= 0.f &&
		!bActiveKickWasHumanRestartExecution && ActiveKickMode == ESoccerPendingKickMode::KickAndFollow;
    const bool bLateralFinalMontage3853=(bUC11FinalMontage || (bLateralEligible3431053853 && bLateralUsed3431053853)) &&
        ActiveKickMode==ESoccerPendingKickMode::KickAndFollow && !bActiveKickWasHumanRestartExecution &&
        LateralOrderBall3431053853.Get()==ControlledBall && FVector::DistSquared2D(ActiveKickTarget,LateralOrderTarget3431053853)<=1.f;
	const auto RegisterMontage34392 = [&]() -> bool
	{
		if (!TryRegisterHumanKickTouchForRules())
		{
#if WITH_EDITOR && WITH_EDITORONLY_DATA
        if (IsValid(ControlledBall)) ControlledBall->CancelShotUC681(this,TEXT("RULES_REJECTED"));
#endif
			bActiveKickPhysicalContactMissed = true;
			if (bActiveKickWasHumanRestartExecution)
			{
				EnterManualControl();
			}
			else
			{
				ReleaseHumanPhysicalPossession(
					false,
					TEXT("KickRejectedByMatchRulesAtImpact")
				);
				if (RondoReleasedKickDeadline10 >= 0.f && GetWorld()->GetTimeSeconds() < RondoReleasedKickDeadline10 &&
					ActiveKickMode == ESoccerPendingKickMode::KickAndRelease && bActiveKickUsesChargedTrajectory)
				{
					PendingKickMode = ESoccerPendingKickMode::KickAndRelease;
					PendingKickTarget = ActiveKickTarget;
					bHasPendingKickHorizontalSpeedOverride = true;
					PendingKickHorizontalSpeedOverride = ActiveKickRawChargedHorizontalSpeed;
					ActivateHumanBallClaim();
					ShowReleaseTargetMarker(PendingKickTarget);
					UE_LOG(LogTemp,Display,TEXT("[Rondo10] SHOT RESUME impact blocked"));
				}
			}
			return false;
		}
		return true;
	};
    const bool bUC13MontageGuard=bUseUC11LongReversePreparation && !bRetryMontage34392 && !bLateralFinalMontage3853 &&
        !bActiveKickWasHumanRestartExecution && ActiveKickMode==ESoccerPendingKickMode::KickAndFollow && CanUseHumanStrictTurn343105385() &&
        ControlledBall->IsNearGroundForPrediction() && FVector::Dist2D(ActiveKickTarget,ControlledBall->GetActorLocation())>=600.f;
	if (!bRetryMontage34392 && !bLateralFinalMontage3853 && !bUC13MontageGuard && !RegisterMontage34392()) return;

	FVector ExecutedKickTarget = ActiveKickTarget;
	float ExecutedKickHorizontalSpeed = ActiveKickHorizontalSpeed;

	const bool bTreatAsSelfPass =
		ActiveKickMode == ESoccerPendingKickMode::KickAndFollow &&
		!bActiveKickWasHumanRestartExecution;

	if (bTreatAsSelfPass)
	{
		ExecutedKickTarget = GetProfileAdjustedAutoPassTarget(
			ControlledBall->GetActorLocation(),
			ExecutedKickTarget
		);
		ExecutedKickHorizontalSpeed = GetProfileAdjustedDribbleTouchSpeed(
			ExecutedKickHorizontalSpeed,
			true
		);

		// FinishPendingKickAnimation starts the follow using ActiveKickTarget. Keep
		// it aligned with the actual ball path rather than the ideal click point.
		if (!bUseAutoPassDestination34393 && !bRetryMontage34392) ActiveKickTarget = ExecutedKickTarget;
	}
	else
	{
		const bool bProfileShot =
			bActiveKickUsesChargedTrajectory ||
			IsPlayerProfileShotTarget(ExecutedKickTarget);

		ExecutedKickTarget = GetProfileAdjustedTechnicalKickTarget(
			ControlledBall->GetActorLocation(),
			ExecutedKickTarget,
			bProfileShot
		);
		ExecutedKickHorizontalSpeed = GetProfileAdjustedTechnicalKickSpeed(
			ExecutedKickHorizontalSpeed,
			bProfileShot
		);
	}

    if (bUC13MontageGuard)
    {
        if (ControlledBall->WouldTargetKickCrossOwnBody22(this,ExecutedKickTarget,ExecutedKickHorizontalSpeed,TargetKickMinTravelTime,TargetKickMaxTravelTime))
        {
            SOCCER_TRACE_EVENT83(this,ChainedAutoPassSequence3439,INDEX_NONE,TEXT("HUMAN_ORDER_UC13_BLOCK"),FString(TEXT("route=MONTAGE reason=SELF_PATH_ADJUSTED")));
            bActiveKickPhysicalContactMissed=true;
            // The impact is consumed. Do not start another action while the
            // old finish timer still owns this montage. Restore on finish.
            if (bUseLateralAutoPass3431053853 && CanCorrectAutoPassDestination34393() &&
                !bLateralUsed3431053853 && !bLateralFlight3431053853 &&
                PendingKickMode==ESoccerPendingKickMode::None)
            {
                UC131BlockedMontageBall=ControlledBall;
                SOCCER_TRACE_EVENT83(this,ChainedAutoPassSequence3439,INDEX_NONE,TEXT("HUMAN_ORDER_UC131_DEFER"),
                    FString::Printf(TEXT("route=MONTAGE target=%s"),*ActiveKickTarget.ToString()));
            }
            else ReleaseHumanPhysicalPossession(false,TEXT("UC131_MONTAGE_CONTEXT"));
            return;
        }
        if (!RegisterMontage34392()) return;
    }
	if (bRetryMontage34392 || bLateralFinalMontage3853)
	{
		if (!CanRecoverAutoPass34392() || (bRetryMontage34392 && AutoPassRetryBall34392.Get() != ControlledBall) ||
            (bLateralFinalMontage3853 && (!CanUseHumanStrictTurn343105385() || !CheckHumanFootGeometry3433(TEXT("LATERAL_FINAL_MONTAGE3853"),true))) ||
			ControlledBall->WouldTargetKickCrossOwnBody22(this, ExecutedKickTarget, ExecutedKickHorizontalSpeed,
				TargetKickMinTravelTime, TargetKickMaxTravelTime))
		{
			bActiveKickPhysicalContactMissed = true;
			if ((AutoPassRetryBall34392.Get() == ControlledBall || bLateralFinalMontage3853) && QueueAutoPassRecovery34392(TEXT("MONTAGE_SELF_PATH"))) return;
			ReleaseHumanPhysicalPossession(false, TEXT("AutoPassRetryMontageInvalid34392"));
			return;
		}
		if (!RegisterMontage34392()) return;
		if (!bUseAutoPassDestination34393) ActiveKickTarget = ExecutedKickTarget;
	}

#if WITH_EDITOR && WITH_EDITORONLY_DATA
    if (!bActiveKickWasHumanRestartExecution)
    {
        UAnimInstance* Anim741=GetMesh()?GetMesh()->GetAnimInstance():nullptr;
        if (bActiveKickUsesChargedTrajectory && Contact7612.Id && Contact7612.Hit<0.f &&
            Contact7612.Order==ActiveOrderUC741 && Contact7612.Ball.Get()==ControlledBall)
        {
            auto& C7612=Contact7612;
            C7612.Hit=GetWorld()->GetTimeSeconds();
            C7612.Point=ControlledBall->GetActorLocation();
            C7612.Incoming=ControlledBall->GetBallPhysicsVelocity();
            if (CVarPoseUC763.GetValueOnGameThread()>0 && InverseId763==C7612.Id)
                PreviewInverseUC763(2,C7612.Clip.Get(),ActiveKickTarget);
            SOCCER_TRACE_EVENT83(this,0,C7612.Instance,TEXT("HUMAN_UC7612_PRELAUNCH"),
                FString::Printf(TEXT("id=%u chargeId=%u order=%u ageMs=%.3f ballSpeed=%.3f stationary=%d charging=%d"),
                C7612.Id,C7612.Charge,C7612.Order,(C7612.Hit-C7612.Start)*1000.f,C7612.Incoming.Size2D(),
                int(C7612.Incoming.Size2D()<=1.f),int(bIsChargingKickRelease)));
        }
        TraceBoundaryUC741(4,Anim741?Anim741->GetCurrentActiveMontage():nullptr,ActiveKickTarget,0.f);
    }
#endif
    bool bUC41FinalLaunched=false;
	if (bActiveKickUsesChargedTrajectory)
	{
		ASoccerRondoGameMode::Report(this, ControlledBall, ERondoContact::Kick, ControlledBall->GetActorLocation());
		{
			const FSoccerHumanKickScope34222 HumanKickScope34222(this, ControlledBall,
				bActiveKickWasHumanRestartExecution ? TEXT("RESTART") : (bTreatAsSelfPass ? TEXT("AUTO") : ((bActiveKickUsesChargedTrajectory || IsPlayerProfileShotTarget(ExecutedKickTarget)) ? TEXT("SHOT") : TEXT("PASS"))),
				TEXT("KICK_MONTAGE"), GetHumanFootImpactMaxDistance3432(), SelectedMovementSpeed);
#if WITH_EDITOR && WITH_EDITORONLY_DATA
            if (WindowUC6872.Attempt && WindowUC6872.Attempt==ShotAuditUC683.Attempt)
                MarkShotUC6872(TEXT("PRE_LAUNCH"),TEXT("IMPACT"));
            if (ShotAuditUC683.Arm>=0.f && ShotAuditUC683.Attempt==BlendUC684.Attempt)
                ObserveBlendUC684(true);
            if (ShotAuditUC683.Arm>=0.f && !bActiveKickWasHumanRestartExecution)
                CheckShotUC683(true);
#endif
			ControlledBall->ChargedKickToTarget(
				ExecutedKickTarget,
				ExecutedKickHorizontalSpeed
			);
#if WITH_EDITOR && WITH_EDITORONLY_DATA
            if (WindowUC6872.Attempt && !WindowUC6872.Closed)
            {
                WindowUC6872.Closed=true;
                MarkShotUC6872(TEXT("RETURN"),TEXT("AFTER_KICK"));
            }
#endif
		}
		if (RondoReleasedKickDeadline10 >= 0.f)
		{
			RondoReleasedKickDeadline10 = -1.f;
			HideReleaseTargetMarker();
			UE_LOG(LogTemp,Display,TEXT("[Rondo10] SHOT CONTACT foot montage"));
		}
	}
	else
	{
        const uint32 UC11SerialBefore=bUC11FinalMontage?ControlledBall->GetTargetKickLaunchSerial():0;
		ASoccerRondoGameMode::Report(this, ControlledBall, ERondoContact::Kick, ControlledBall->GetActorLocation());
		{
			const FSoccerHumanKickScope34222 HumanKickScope34222(this, ControlledBall,
				bActiveKickWasHumanRestartExecution ? TEXT("RESTART") : (bTreatAsSelfPass ? TEXT("AUTO") : ((bActiveKickUsesChargedTrajectory || IsPlayerProfileShotTarget(ExecutedKickTarget)) ? TEXT("SHOT") : TEXT("PASS"))),
				TEXT("KICK_MONTAGE"), GetHumanFootImpactMaxDistance3432(), SelectedMovementSpeed);
			ControlledBall->KickToTarget(
				ExecutedKickTarget,
				ExecutedKickHorizontalSpeed,
				TargetKickMinTravelTime,
				TargetKickMaxTravelTime
			);
		}
        if (bUC11FinalMontage)
        {
            bUC41FinalLaunched=ControlledBall->GetTargetKickLaunchSerial()!=UC11SerialBefore;
            SOCCER_TRACE_EVENT83(this,ChainedAutoPassSequence3439,INDEX_NONE,TEXT("HUMAN_ORDER_UC11_FINAL_KICK"),
                FString::Printf(TEXT("route=MONTAGE launched=%d speed=%.3f distance=%.3f prepUsed=%d prepTravel=%.3f target=%s serial=%u"),
                    ControlledBall->GetTargetKickLaunchSerial()!=UC11SerialBefore?1:0,ControlledBall->GetBallPhysicsVelocity().Size2D(),FVector::Dist2D(ControlledBall->GetActorLocation(),ActiveKickTarget),
                    bLateralUsed3431053853?1:0,UC11MaxPrepTravel,*ActiveKickTarget.ToString(),ControlledBall->GetTargetKickLaunchSerial()));
            UE_LOG(LogTemp,Display,TEXT("[UC11] FINAL MONTAGE launched=%d speed=%.1f prepTravel=%.1f"),ControlledBall->GetTargetKickLaunchSerial()!=UC11SerialBefore?1:0,ControlledBall->GetBallPhysicsVelocity().Size2D(),UC11MaxPrepTravel);
        }
	}
    if (ASoccerTrainingMovementGameMode6B* GroundPassTraining = Cast<ASoccerTrainingMovementGameMode6B>(GetWorld()->GetAuthGameMode()))
    {
        GroundPassTraining->RegisterGroundPassHumanKick6AN(ActiveKickMode == ESoccerPendingKickMode::KickAndRelease);
    }
    if (IsValid(MatchManager) &&
        ActiveKickMode == ESoccerPendingKickMode::KickAndRelease)
    {
        MatchManager->RegisterShot5E(this);
    }
	if (bActiveKickUsesChargedTrajectory && !bActiveKickWasHumanRestartExecution)
	{
		UE_LOG(LogTemp, Display, TEXT("[HumanShot6AO2] CONTACT APPLIED speed=%.1f"), ControlledBall->GetBallPhysicsVelocity().Size());
	}
	LogHumanPossessionDebugEvent(
		TEXT("KICK_APPLIED"),
		bActiveKickWasHumanRestartExecution
			? TEXT("RestartKickMontageImpact")
			: TEXT("OpenPlayKickMontageImpact"),
		ExecutedKickTarget - ControlledBall->GetActorLocation()
	);
	bHumanPhysicalActionRetainsLogicalPossession = false;

	if (ActiveKickMode != ESoccerPendingKickMode::KickAndFollow)
	{
		ClearHumanBallClaim();
	}

	LastKickTime = GetWorld()->GetTimeSeconds();
	if (IsValid(MatchManager))
	{
		MatchManager->ReleaseControlledBallPossession(this);
	}

    // Only after a verified long launch following the short lateral touch.
    // Never advance the finish of a rejected strike, a restart or a turn Notify.
    if (bUseUC41AgilePreparation && bUC41FinalLaunched && bLateralUsed3431053853 &&
        IsUC11ReverseOrder(ActiveKickTarget) && !bActiveKickPhysicalContactMissed &&
        SoccerControlState==ESoccerPlayerControlState::Kicking && GetWorld() &&
        GetWorldTimerManager().TimerExists(KickFinishTimerHandle))
    {
        UAnimInstance* Anim=GetMesh()?GetMesh()->GetAnimInstance():nullptr;
        UAnimMontage* Montage=Anim?Anim->GetCurrentActiveMontage():nullptr;
        const float OldRemaining=GetWorldTimerManager().GetTimerRemaining(KickFinishTimerHandle);
        constexpr float Recovery=.28f;
        if (IsValid(Montage) && UC41ExpectedKickMontage.Get()==Montage && OldRemaining>Recovery+.02f)
        {
            UC41EarlyRecoveryMontage=Montage;
            GetWorldTimerManager().SetTimer(KickFinishTimerHandle,this,
                &AThirdPersonCppCharacter::FinishPendingKickAnimation,Recovery,false);
            SOCCER_TRACE_EVENT83(this,ChainedAutoPassSequence3439,INDEX_NONE,TEXT("HUMAN_ORDER_UC41_EARLY_FOLLOW"),
                FString::Printf(TEXT("montage=%s old=%.3f new=%.3f blendOut=0.100"),*GetNameSafe(Montage),OldRemaining,Recovery));
        }
    }
	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(
			-1,
			1.0f,
			FColor::Cyan,
			TEXT("Impacto de patada")
		);
	}
}

// Only locomotion after a confirmed immediate launch. Never triggers a new
// contact, changes a timer or moves the ball. Movement uses the normal CMC.
void AThirdPersonCppCharacter::UpdateUC42KickCarry()
{
    if (!UC42CarryBall.IsValid()) return;
    if (bUseUC43ContinuousFollow && UC43CarryMontageInstance!=INDEX_NONE)
    {
        UpdateUC43KickCarry();
        return;
    }
    UCharacterMovementComponent* Move=GetCharacterMovement();
    UAnimInstance* Anim=GetMesh()?GetMesh()->GetAnimInstance():nullptr;
    if (!bUseUC42KickInertia || !GetWorld() || !Move || !Move->IsMovingOnGround() || Move->HasAnimRootMotion() ||
        !Anim || !UC41ExpectedKickMontage.IsValid() || Anim->GetCurrentActiveMontage()!=UC41ExpectedKickMontage.Get() ||
        SoccerControlState!=ESoccerPlayerControlState::Kicking || ActiveKickMode!=ESoccerPendingKickMode::KickAndFollow ||
        !bActiveKickHasImpactedBall || bActiveKickPhysicalContactMissed || bActiveKickWasHumanRestartExecution ||
        !CanUseHumanStrictTurn343105385() || IsTackleActive() || IsTackleFallReactionActive() || IsAerialActionQueuedOrPlaying() ||
        ControlledBall!=UC42CarryBall.Get() || ControlledBall->GetTargetKickLaunchSerial()!=UC42CarrySerial ||
        GetWorld()->GetTimeSeconds()-UC42CarryStart>.35f || !GetWorldTimerManager().TimerExists(KickFinishTimerHandle))
    { UC42CarryBall.Reset(); return; }
    const FVector ToBall=ControlledBall->GetActorLocation()-GetActorLocation();
    const FVector BallVelocity=ControlledBall->GetBallPhysicsVelocity();
    const FVector Velocity=Move->Velocity;
    const float Ahead=FVector::DotProduct(ToBall,UC42CarryDirection);
    const float BallAlong=FVector::DotProduct(BallVelocity,UC42CarryDirection);
    if (ToBall.ContainsNaN() || BallVelocity.ContainsNaN() || Velocity.ContainsNaN() ||
        Ahead<15.f || BallAlong<100.f || FVector::DotProduct(ToBall.GetSafeNormal2D(),UC42CarryDirection)<.70710678f ||
        (Velocity.Size2D()>40.f && FVector::DotProduct(Velocity.GetSafeNormal2D(),UC42CarryDirection)<.70710678f))
    { UC42CarryBall.Reset(); return; }
    // No active acceleration until the ball has cleared the old contact zone.
    if (Ahead<90.f || BallAlong<Velocity.Size2D()+100.f) return;
    const float Selected=IsSelectedMovementSpeed(FastRunSpeed)?GetEnergyAdjustedFastRunSpeed():SelectedMovementSpeed;
    const float MaxSpeed=Move->MaxWalkSpeed;
    if (!FMath::IsFinite(MaxSpeed) || MaxSpeed<=KINDA_SMALL_NUMBER || !FMath::IsFinite(Selected))
    { UC42CarryBall.Reset(); return; }
    const float Alpha=FMath::Clamp((GetWorld()->GetTimeSeconds()-UC42CarryStart)/.18f,0.f,1.f);
    const float Cap=FMath::Min(FMath::Min(450.f,FMath::Max(0.f,Selected)),
        FMath::Min(MaxSpeed,FMath::Lerp(UC42CarryInitialSpeed,450.f,Alpha)));
    // Keep the existing MaxWalkSpeed; analog input reduces the requested speed.
    if (Cap>0.f) AddMovementInput(UC42CarryDirection,FMath::Clamp(Cap/MaxSpeed,0.f,1.f));
}

// UC4.3 only owns movement after the immediate impact has been verified.
// An inactive montage is expected during blend-out; a different active
// montage (including a new instance of the same asset) is NOT equivalent.
// Never re-launch the ball or alter pre-impact gates or preparation timing.
void AThirdPersonCppCharacter::UpdateUC43KickCarry()
{
    const auto Drop=[&](const TCHAR* Reason)
    {
        SOCCER_TRACE_EVENT83(this,ChainedAutoPassSequence3439,INDEX_NONE,TEXT("HUMAN_ORDER_UC43_DROP"),
            FString::Printf(TEXT("why=%s speed=%.2f serial=%u"),Reason,GetVelocity().Size2D(),UC42CarrySerial));
        UC42CarryBall.Reset();
        UC43CarryMontageInstance=INDEX_NONE;
    };
    UCharacterMovementComponent* Move=GetCharacterMovement();
    UAnimInstance* Anim=GetMesh()?GetMesh()->GetAnimInstance():nullptr;
    if (!bUseUC42KickInertia || !GetWorld() || !Move || !Move->IsMovingOnGround() || Move->HasAnimRootMotion() ||
        !Anim || !UC41ExpectedKickMontage.IsValid() ||
        SoccerControlState!=ESoccerPlayerControlState::Kicking || ActiveKickMode!=ESoccerPendingKickMode::KickAndFollow ||
        PendingKickMode!=ESoccerPendingKickMode::None || !bActiveKickHasImpactedBall || bActiveKickPhysicalContactMissed ||
        bActiveKickWasHumanRestartExecution || !CanUseHumanStrictTurn343105385() || IsTackleActive() ||
        IsTackleFallReactionActive() || IsAerialActionQueuedOrPlaying() || bIsHumanStealAttemptActive ||
        !UC42CarryBall.IsValid() || ControlledBall!=UC42CarryBall.Get() ||
        ControlledBall->GetTargetKickLaunchSerial()!=UC42CarrySerial ||
        !GetWorldTimerManager().TimerExists(KickFinishTimerHandle))
    { Drop(TEXT("CONTEXT")); return; }
    UAnimMontage* Expected=UC41ExpectedKickMontage.Get();
    UAnimMontage* Current=Anim->GetCurrentActiveMontage();
    FAnimMontageInstance* Instance=Anim->GetActiveInstanceForMontage(Expected);
    if ((Current && Current!=Expected) ||
        (Instance && Instance->GetInstanceID()!=UC43CarryMontageInstance) || (Current && !Instance))
    { Drop(TEXT("MONTAGE_CHANGED")); return; }
    const float Age=GetWorld()->GetTimeSeconds()-UC42CarryStart;
    if (!FMath::IsFinite(Age) || Age<0.f || Age>.35f)
    { Drop(TEXT("TIME")); return; }
    const FVector ToBall=ControlledBall->GetActorLocation()-GetActorLocation();
    const FVector BallVelocity=ControlledBall->GetBallPhysicsVelocity();
    const FVector Velocity=Move->Velocity;
    const float Ahead=FVector::DotProduct(ToBall,UC42CarryDirection);
    const float BallAlong=FVector::DotProduct(BallVelocity,UC42CarryDirection);
    const float GapSpeed=BallAlong-Velocity.Size2D();
    if (ToBall.ContainsNaN() || BallVelocity.ContainsNaN() || Velocity.ContainsNaN() ||
        Ahead<15.f || BallAlong<100.f || FVector::DotProduct(ToBall.GetSafeNormal2D(),UC42CarryDirection)<.70710678f ||
        (Velocity.Size2D()>40.f && FVector::DotProduct(Velocity.GetSafeNormal2D(),UC42CarryDirection)<.70710678f))
    { Drop(TEXT("DIRECTION")); return; }
    const float Selected=IsSelectedMovementSpeed(FastRunSpeed)?GetEnergyAdjustedFastRunSpeed():SelectedMovementSpeed;
    const float MaxSpeed=Move->MaxWalkSpeed;
    if (!FMath::IsFinite(Selected) || Selected<=KINDA_SMALL_NUMBER || !FMath::IsFinite(MaxSpeed) || MaxSpeed<=KINDA_SMALL_NUMBER)
    { Drop(TEXT("SPEED")); return; }
    // Once clear, transfer ownership to the ordinary chase instead of
    // keeping it hostage to an already ending animation. Allow a little
    // more visual follow-through if the montage is still active.
    const float Earliest=Current?.16f:.12f;
    if (Age>=Earliest && Ahead>=150.f && GapSpeed>=200.f &&
        UC41EarlyRecoveryMontage.Get()==Expected && IsUC11ReverseOrder(ActiveKickTarget) &&
        GetWorldTimerManager().GetTimerRemaining(KickFinishTimerHandle)>.02f)
    {
        SOCCER_TRACE_EVENT83(this,ChainedAutoPassSequence3439,INDEX_NONE,TEXT("HUMAN_ORDER_UC43_HANDOFF"),
            FString::Printf(TEXT("age=%.3f speed=%.2f ahead=%.2f gap=%.2f active=%d serial=%u"),
                Age,Velocity.Size2D(),Ahead,GapSpeed,Current?1:0,UC42CarrySerial));
        // FinishPendingKickAnimation is also used by the timer. Clear it
        // BEFORE calling the handler here, so no stale callback can finish
        // the next action. Impact is already confirmed; no fallback kick.
        GetWorldTimerManager().ClearTimer(KickFinishTimerHandle);
        GetWorldTimerManager().ClearTimer(KickImpactTimerHandle);
        const FVector FollowDirection=UC42CarryDirection;
        const uint32 FollowSerial=UC42CarrySerial;
        const TWeakObjectPtr<ASoccerBall> FollowBall=UC42CarryBall;
        FinishPendingKickAnimation();
        // Bridge this actor tick into the normal chase. On the next tick
        // MoveTowardBall owns movement; do not insert a zero-input frame.
        if (SoccerControlState==ESoccerPlayerControlState::ChasingBall && FollowBall.IsValid() &&
            ControlledBall==FollowBall.Get() && ControlledBall->GetTargetKickLaunchSerial()==FollowSerial &&
            CanUseHumanStrictTurn343105385())
            AddMovementInput(FollowDirection,1.f);
        return;
    }
    if (Ahead<90.f || GapSpeed<100.f) return;
    // Normal CharacterMovement acceleration; no velocity injection or
    // persistent change of MaxWalkSpeed. Do not re-use the low analog ramp
    // of UC4.2 once the ball is clear. Ordinary pursuit owns the next tick.
    const float Cap=FMath::Min(FMath::Min(450.f,Selected),MaxSpeed);
    if (Cap>0.f) AddMovementInput(UC42CarryDirection,FMath::Clamp(Cap/MaxSpeed,0.f,1.f));
}

void AThirdPersonCppCharacter::FinishPendingKickAnimation()
{
    if (ShotWaitUC682.Active)
    {
        ResolveShotUC682(true);
        if (SoccerControlState!=ESoccerPlayerControlState::Kicking) return;
    }
    if (UC42CarryBall.IsValid() && GetWorld())
        SOCCER_TRACE_EVENT83(this,ChainedAutoPassSequence3439,INDEX_NONE,TEXT("HUMAN_ORDER_UC42_INERTIA_END"),
            FString::Printf(TEXT("speed=%.3f age=%.3f serial=%u"),GetVelocity().Size2D(),GetWorld()->GetTimeSeconds()-UC42CarryStart,UC42CarrySerial));
    UC42CarryBall.Reset();
    UC43CarryMontageInstance=INDEX_NONE;
    UC41ExpectedKickMontage.Reset();
    if (UC41EarlyRecoveryMontage.IsValid())
    {
        UAnimMontage* Montage=UC41EarlyRecoveryMontage.Get();
        UC41EarlyRecoveryMontage.Reset();
        UAnimInstance* Anim=GetMesh()?GetMesh()->GetAnimInstance():nullptr;
        if (Anim && Anim->GetCurrentActiveMontage()==Montage &&
            SoccerControlState==ESoccerPlayerControlState::Kicking &&
            bActiveKickHasImpactedBall && !bActiveKickPhysicalContactMissed &&
            ActiveKickMode==ESoccerPendingKickMode::KickAndFollow)
            Anim->Montage_Stop(.10f,Montage);
    }
	if (!bActiveKickHasImpactedBall)
	{
		PerformPendingKickImpact();
	}

	const ESoccerPendingKickMode FinishedKickMode = ActiveKickMode;
	const FVector FinishedKickTarget = ActiveKickTarget;
	const bool bFinishedHumanRestartExecution =
		bActiveKickWasHumanRestartExecution;
	const bool bPhysicalContactMissed =
		bActiveKickPhysicalContactMissed;
    const bool bResumeUC131=UC131BlockedMontageBall.IsValid() &&
        UC131BlockedMontageBall.Get()==ControlledBall && bPhysicalContactMissed &&
        !bFinishedHumanRestartExecution && FinishedKickMode==ESoccerPendingKickMode::KickAndFollow &&
        SoccerControlState==ESoccerPlayerControlState::Kicking && PendingKickMode==ESoccerPendingKickMode::None;
    UC131BlockedMontageBall.Reset();
	const bool bRetryPendingChargedShot =
		bPhysicalContactMissed &&
		!bFinishedHumanRestartExecution &&
		PendingKickMode == ESoccerPendingKickMode::KickAndRelease &&
		bHasPendingKickHorizontalSpeedOverride &&
		IsValid(ControlledBall) &&
		IsHumanBallActionAllowedNow();

	ActiveKickMode = ESoccerPendingKickMode::None;
	ActiveKickRawChargedHorizontalSpeed = 0.0f;
	ActiveKickHorizontalSpeed = 0.0f;
	bActiveKickHasImpactedBall = false;
	bActiveKickPhysicalContactMissed = false;
	bActiveKickUsesChargedTrajectory = false;
	bActiveKickWasHumanRestartExecution = false;

    if (bResumeUC131)
    {
        AutoPassMontageBall34392.Reset();
        PendingKickMode=ESoccerPendingKickMode::KickAndFollow;
        PendingKickTarget=FinishedKickTarget;
        if (BeginUC131SelfPathPreparation(TEXT("MONTAGE_FINISH"))) return;
        EndAutoPassRecovery34392(TEXT("UC131_MONTAGE_FINISH_CONTEXT"),true);
        return;
    }
	if (bPhysicalContactMissed && bAutoPassRetryQueued34392 && !bFinishedHumanRestartExecution &&
		FinishedKickMode == ESoccerPendingKickMode::KickAndFollow && AutoPassRetryBall34392.Get() == ControlledBall &&
		SoccerControlState == ESoccerPlayerControlState::Kicking &&
		BeginAutoPassRecovery34392(FinishedKickTarget, TEXT("MONTAGE_FINISH"))) return;
	AutoPassMontageBall34392.Reset();
	if (bRetryPendingChargedShot)
	{
		EnterChasingBall();
		ActivateHumanBallClaim();
		ArmChaseCancelIgnoreForCurrentMovementInput();
	}
	else if (bPhysicalContactMissed)
	{
		EnterManualControl();
	}
	else if (
		FinishedKickMode == ESoccerPendingKickMode::KickAndFollow &&
		!bFinishedHumanRestartExecution
	)
	{
		StartAutoPassFollow(FinishedKickTarget);
	}
	else
	{
		EnterManualControl();
	}
}

void AThirdPersonCppCharacter::MoveAimCursorVertical(float Value)
{
	const float AbsValue = FMath::Abs(Value);

	if (AbsValue <= AimCursorInputDeadZone)
	{
		AimCursorAccelerationAlpha = 0.0f;
		LastAimCursorInputSign = 0.0f;
		return;
	}

	const float CurrentInputSign = Value > 0.0f ? 1.0f : -1.0f;

	if (
		LastAimCursorInputSign != 0.0f &&
		CurrentInputSign != LastAimCursorInputSign
		)
	{
		AimCursorAccelerationAlpha = 0.0f;
	}

	LastAimCursorInputSign = CurrentInputSign;

	const float SafeAccelerationTime =
		FMath::Max(0.01f, AimCursorAccelerationTime);

	AimCursorAccelerationAlpha = FMath::Clamp(
		AimCursorAccelerationAlpha + GetWorld()->GetDeltaSeconds() / SafeAccelerationTime,
		0.0f,
		1.0f
	);

	const float SmoothAlpha = FMath::InterpEaseInOut(
		0.0f,
		1.0f,
		AimCursorAccelerationAlpha,
		2.0f
	);

	const float SmoothedValue = Value * SmoothAlpha;

	AimCursorScreenYPercent = FMath::Clamp(
		AimCursorScreenYPercent + SmoothedValue * AimCursorVerticalSensitivity,
		AimCursorMinScreenYPercent,
		AimCursorMaxScreenYPercent
	);
}

bool AThirdPersonCppCharacter::GetAimCursorScreenPosition(float& OutScreenX, float& OutScreenY) const
{
	const APlayerController* PlayerController = Cast<APlayerController>(Controller);

	if (PlayerController == nullptr)
	{
		return false;
	}

	int32 ViewportSizeX = 0;
	int32 ViewportSizeY = 0;

	PlayerController->GetViewportSize(ViewportSizeX, ViewportSizeY);

	if (ViewportSizeX <= 0 || ViewportSizeY <= 0)
	{
		return false;
	}

	OutScreenX = ViewportSizeX * 0.5f;
	OutScreenY = ViewportSizeY * AimCursorScreenYPercent;

	return true;
}

void AThirdPersonCppCharacter::ApplyCameraYaw(float NewYaw)
{
	if (Controller == nullptr)
	{
		return;
	}

	FRotator NewControlRotation = Controller->GetControlRotation();

	NewControlRotation.Pitch = 0.0f;
	NewControlRotation.Roll = 0.0f;
	NewControlRotation.Yaw = NewYaw;

	Controller->SetControlRotation(NewControlRotation);
}

void AThirdPersonCppCharacter::StartCameraRotationToRelativeYaw(float RelativeYawDegrees)
{
	if (Controller == nullptr)
	{
		return;
	}

	CameraRotationStartYaw = Controller->GetControlRotation().Yaw;
	CameraRotationTargetYaw = CameraQuickViewBaseYaw + RelativeYawDegrees;
	CameraRotationElapsedTime = 0.0f;
	bCameraRotationTransitionActive = true;
}

void AThirdPersonCppCharacter::SetCameraRightSide()
{
	bCameraQuickViewActive = true;

	CameraQuickViewBaseYaw = GetActorRotation().Yaw;
	CameraQuickViewRelativeYaw = -90.0f;

	StartCameraRotationToRelativeYaw(CameraQuickViewRelativeYaw);
}

void AThirdPersonCppCharacter::SetCameraLeftSide()
{
	bCameraQuickViewActive = true;

	CameraQuickViewBaseYaw = GetActorRotation().Yaw;
	CameraQuickViewRelativeYaw = 90.0f;

	StartCameraRotationToRelativeYaw(CameraQuickViewRelativeYaw);
}

void AThirdPersonCppCharacter::SetCameraFront()
{
	bCameraQuickViewActive = true;

	CameraQuickViewBaseYaw = GetActorRotation().Yaw;
	CameraQuickViewRelativeYaw = 180.0f;

	StartCameraRotationToRelativeYaw(CameraQuickViewRelativeYaw);
}

void AThirdPersonCppCharacter::ResetCameraBehind()
{
	bCameraQuickViewActive = false;

	CameraQuickViewBaseYaw = GetActorRotation().Yaw;
	CameraQuickViewRelativeYaw = 0.0f;

	StartCameraRotationToRelativeYaw(0.0f);
}

void AThirdPersonCppCharacter::UpdateCameraQuickView(float DeltaTime)
{
	if (!bCameraRotationTransitionActive)
	{
		return;
	}

	const float SafeTransitionTime = FMath::Max(0.01f, CameraQuickViewTransitionTime);

	CameraRotationElapsedTime += DeltaTime;

	const float RawAlpha = FMath::Clamp(
		CameraRotationElapsedTime / SafeTransitionTime,
		0.0f,
		1.0f
	);

	// Suaviza el inicio y el final del giro.
	const float SmoothAlpha = FMath::InterpEaseInOut(
		0.0f,
		1.0f,
		RawAlpha,
		2.0f
	);

	const float DeltaYaw = FMath::FindDeltaAngleDegrees(
		CameraRotationStartYaw,
		CameraRotationTargetYaw
	);

	const float NewYaw = CameraRotationStartYaw + DeltaYaw * SmoothAlpha;

	ApplyCameraYaw(NewYaw);

	if (RawAlpha >= 1.0f)
	{
		ApplyCameraYaw(CameraRotationTargetYaw);
		bCameraRotationTransitionActive = false;
	}
}

bool AThirdPersonCppCharacter::UsePowerVisualUC7614() const
{
    return Stride75.Mode==3 && bImmediateChargedFootShot6AO54 && !bIsChargingKickRelease &&
        PendingKickMode==ESoccerPendingKickMode::KickAndRelease && bHasPendingKickHorizontalSpeedOverride &&
        IsValid(ControlledBall) && !bHumanJumpHeaderRequestActive && !bIsHumanStealAttemptActive &&
        !IsAerialActionQueuedOrPlaying() && !(IsValid(MatchManager) &&
        (MatchManager->CanHumanFootRestartTakerExecuteNow(this) || MatchManager->IsPenaltyKickRestartActive()));
}

UAnimMontage* AThirdPersonCppCharacter::PowerVisualUC7614(const FVector& Aim7614,
    const FVector& Ball7614,const FVector& Forward7614,bool Moving7614,float Effective7614,
    bool VisualOnly7614) const
{
    const FVector Dir7614=(Aim7614-Ball7614).GetSafeNormal2D();
    const FVector Face7614=Forward7614.GetSafeNormal2D();
    const bool Right7614=FVector::CrossProduct(Face7614,Dir7614).Z<0.f;
    const bool Side7614=FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(
        FVector::DotProduct(Face7614,Dir7614),-1.f,1.f)))>SideKickMinAngleDegrees;
    const auto Family7614=SoccerShotUC7614::Family(Effective7614,KickChargeMaxHorizontalSpeed,Moving7614,Side7614);
    const auto Usable7614=[VisualOnly7614](UAnimMontage* Clip7614)
    {
        return IsValid(Clip7614) && Clip7614->GetPlayLength()>0.f &&
            (!VisualOnly7614 || !Clip7614->HasRootMotion());
    };
    UAnimMontage* Strike7614=Right7614?StrikeRightLegForwardJogMontage:StrikeLeftLegForwardJogMontage;
    if (Family7614==SoccerShotUC7614::EFamily::Strike && Usable7614(Strike7614)) return Strike7614;
    UAnimMontage* Run7614=Right7614?RunningRightLegPassMontage:RunningLeftLegPassMontage;
    UAnimMontage* Stand7614=Right7614?StandRightLegPassMontage:StandLeftLegPassMontage;
    if (Side7614)
    {
        UAnimMontage* SideRun7614=Right7614?RunningRightLegSidePassMontage:RunningLeftLegSidePassMontage;
        UAnimMontage* SideStand7614=Right7614?StandRightLegSidePassMontage:StandLeftLegSidePassMontage;
        if (Moving7614 && Usable7614(SideRun7614)) return SideRun7614;
        if (Usable7614(SideStand7614)) return SideStand7614;
        if (Usable7614(SideRun7614)) return SideRun7614;
    }
    if (Moving7614 && Usable7614(Run7614)) return Run7614;
    if (Usable7614(Stand7614)) return Stand7614;
    return Usable7614(Run7614)?Run7614:nullptr;
}

UAnimMontage* AThirdPersonCppCharacter::SelectKickMontageForTarget(
	const FVector& TargetLocation, float& OutHorizontalSpeed) const
{
	if (ControlledBall == nullptr) return nullptr;
	return SelectKickMontageForPose6AO5(TargetLocation, ControlledBall->GetActorLocation(),
		GetActorForwardVector(), GetVelocity().Size2D() >= RunningKickMinSpeed, OutHorizontalSpeed);
}

UAnimMontage* AThirdPersonCppCharacter::SelectKickMontageForPose6AO5(
	const FVector& TargetLocation, const FVector& BallLocation,
	const FVector& Forward, bool bMoving, float& OutHorizontalSpeed) const
{
	const float Distance2D = FVector::Dist2D(BallLocation, TargetLocation);

    // Preserve legacy DIRECT impact timing. Its visual is played independently
    // in the launch frame using the final profile-adjusted speed.
	if (Distance2D <= ShortKickMaxDistance)
	{
		return nullptr;
	}

    if (UsePowerVisualUC7614())
    {
        // Read-only preview. The actual profile adjustment still runs at impact.
        const float Input7614=GetDistanceAdjustedChargedKickSpeed(PendingKickHorizontalSpeedOverride,TargetLocation);
        return PowerVisualUC7614(TargetLocation,BallLocation,Forward,bMoving,
            GetProfileAdjustedTechnicalKickSpeed(Input7614,true),false);
    }

	FVector PlayerForward = Forward;
	PlayerForward.Z = 0.0f;
	PlayerForward.Normalize();

	FVector BallToTarget = TargetLocation - BallLocation;
	BallToTarget.Z = 0.0f;
	BallToTarget.Normalize();

	const float Dot = FMath::Clamp(
		FVector::DotProduct(PlayerForward, BallToTarget),
		-1.0f,
		1.0f
	);

	const float AngleDegrees = FMath::RadiansToDegrees(FMath::Acos(Dot));

	const float CrossZ = FVector::CrossProduct(PlayerForward, BallToTarget).Z;

	// Si el destino estï¿½ hacia la izquierda, preferimos pierna derecha.
	// Si estï¿½ hacia la derecha, preferimos pierna izquierda.
	const bool bUseRightLeg = CrossZ < 0.0f;

	const bool bSideKick = AngleDegrees > SideKickMinAngleDegrees;

	const bool bPlayerIsMoving =
		bMoving;

	const bool bLongDistance =
		Distance2D >= LongKickMinDistance;

	const bool bCanUseStrike =
		bLongDistance && !bSideKick;

	// Disparo lejano recto: usamos Strike.
	if (bCanUseStrike)
	{
		return bUseRightLeg
			? StrikeRightLegForwardJogMontage
			: StrikeLeftLegForwardJogMontage;
	}

	// Si era un tiro lejano pero demasiado abierto,
	// no permitimos Strike y reducimos la fuerza.
	if (bLongDistance && bSideKick)
	{
		OutHorizontalSpeed = ForcedLongAnglePassSpeed;
	}

	// Distancia media o tiro lejano forzado a pase.
	if (bPlayerIsMoving)
	{
		if (bSideKick)
		{
			return bUseRightLeg
				? RunningRightLegSidePassMontage
				: RunningLeftLegSidePassMontage;
		}

		return bUseRightLeg
			? RunningRightLegPassMontage
			: RunningLeftLegPassMontage;
	}

	// Jugador parado.
	if (bSideKick)
	{
		return bUseRightLeg
			? StandRightLegSidePassMontage
			: StandLeftLegSidePassMontage;
	}

	return bUseRightLeg
		? StandRightLegPassMontage
		: StandLeftLegPassMontage;
}

float AThirdPersonCppCharacter::GetDistanceAdjustedChargedKickSpeed(
	float ChargedSpeed,
	const FVector& TargetLocation
) const
{
	if (ControlledBall == nullptr)
	{
		return ChargedSpeed;
	}

	const float Distance2D = FVector::Dist2D(
		ControlledBall->GetActorLocation(),
		TargetLocation
	);

	const float SafeReferenceDistance =
		FMath::Max(1.0f, KickChargeDistanceReference);

	const float SafeDistanceMultiplier =
		FMath::Max(0.0f, KickChargeDistanceMultiplier);

	const float DistanceFactor =
		1.0f + SafeDistanceMultiplier * (Distance2D / SafeReferenceDistance);

	return FMath::Clamp(
		ChargedSpeed * DistanceFactor,
		KickChargeMinHorizontalSpeed,
		KickChargeMaxHorizontalSpeed
	);
}

void AThirdPersonCppCharacter::TurnCameraWithAcceleration(float Value)
{
	if (Controller == nullptr)
	{
		return;
	}

	const float AbsValue = FMath::Abs(Value);

	if (AbsValue <= CameraTurnInputDeadZone)
	{
		CameraTurnAccelerationAlpha = 0.0f;
		LastCameraTurnInputSign = 0.0f;
		return;
	}

	const float CurrentInputSign = Value > 0.0f ? 1.0f : -1.0f;

	if (
		LastCameraTurnInputSign != 0.0f &&
		CurrentInputSign != LastCameraTurnInputSign
		)
	{
		CameraTurnAccelerationAlpha = 0.0f;
	}

	LastCameraTurnInputSign = CurrentInputSign;

	const float SafeAccelerationTime =
		FMath::Max(0.01f, CameraTurnAccelerationTime);

	CameraTurnAccelerationAlpha = FMath::Clamp(
		CameraTurnAccelerationAlpha + GetWorld()->GetDeltaSeconds() / SafeAccelerationTime,
		0.0f,
		1.0f
	);

	const float SmoothAlpha = FMath::InterpEaseInOut(
		0.0f,
		1.0f,
		CameraTurnAccelerationAlpha,
		2.0f
	);

	AddControllerYawInput(Value * SmoothAlpha);
}

void AThirdPersonCppCharacter::ResumeDribbleMovementAfterTurn(
	const FVector& Direction,
	float ResumeSpeed
)
{
	FVector SafeDirection = Direction;
	SafeDirection.Z = 0.0f;
	SafeDirection = SafeDirection.GetSafeNormal();

	if (SafeDirection.IsNearlyZero())
	{
		return;
	}

	const float SafeResumeSpeed = FMath::Max(0.0f, ResumeSpeed);

	if (SafeResumeSpeed <= 0.0f)
	{
		return;
	}

	CurrentDribbleDirection = SafeDirection;
	DesiredDribbleDirection = SafeDirection;
	PendingDribbleInputDirection = SafeDirection;
	bHasDesiredDribbleDirection = true;

	GetCharacterMovement()->MaxWalkSpeed = SelectedMovementSpeed;

	FVector NewVelocity = SafeDirection * SafeResumeSpeed;
	NewVelocity.Z = GetCharacterMovement()->Velocity.Z;

	GetCharacterMovement()->Velocity = NewVelocity;

	AddMovementInput(SafeDirection, 1.0f);
}

bool AThirdPersonCppCharacter::ShouldForceDribbleTurnLocomotion() const
{
	if (!bForceDribbleTurnLocomotion)
	{
		return false;
	}

	if (GetWorld() == nullptr)
	{
		return false;
	}

	return GetWorld()->GetTimeSeconds() < ForcedDribbleTurnLocomotionEndTime;
}

float AThirdPersonCppCharacter::GetForcedDribbleTurnLocomotionSpeed() const
{
	if (!ShouldForceDribbleTurnLocomotion())
	{
		return 0.0f;
	}

	return ForcedDribbleTurnLocomotionSpeed;
}

void AThirdPersonCppCharacter::UpdateStrongRunDribbleTurnMovement(float DeltaTime)
{
	if (SoccerControlState != ESoccerPlayerControlState::DribbleTurning)
	{
		return;
	}

	if (ActiveStrongRunDribbleTurnDuration <= 0.0f)
	{
		return;
	}

	ActiveStrongRunDribbleTurnElapsedTime += DeltaTime;
    if (UpdateHumanTurnMovement341(true)) return;

	const float ZeroTime = FMath::Clamp(
		StrongRunDribbleTurnZeroSpeedTime,
		0.01f,
		ActiveStrongRunDribbleTurnDuration - 0.01f
	);

	float SpeedToUse = 0.0f;
	FVector DirectionToUse = ActiveStrongRunDribbleTurnInitialDirection;

	if (ActiveStrongRunDribbleTurnElapsedTime <= ZeroTime)
	{
		const float Alpha = ActiveStrongRunDribbleTurnElapsedTime / ZeroTime;

		SpeedToUse = FMath::Lerp(
			ActiveStrongRunDribbleTurnInitialSpeed,
			0.0f,
			Alpha
		);

		DirectionToUse = ActiveStrongRunDribbleTurnInitialDirection;
	}
	else
	{
		const float AccelDuration =
			FMath::Max(0.01f, ActiveStrongRunDribbleTurnDuration - ZeroTime);

		const float Alpha =
			(ActiveStrongRunDribbleTurnElapsedTime - ZeroTime) / AccelDuration;

		const float ClampedAlpha = FMath::Clamp(Alpha, 0.0f, 1.0f);

		SpeedToUse = FMath::Lerp(
			0.0f,
			ActiveStrongRunDribbleTurnResumeSpeed,
			ClampedAlpha
		);

		DirectionToUse = ActiveStrongRunDribbleTurnDirection;
	}

	DirectionToUse.Z = 0.0f;
	DirectionToUse = DirectionToUse.GetSafeNormal();

	if (DirectionToUse.IsNearlyZero())
	{
		return;
	}

	FVector NewVelocity = DirectionToUse * SpeedToUse;
	NewVelocity.Z = GetCharacterMovement()->Velocity.Z;

	GetCharacterMovement()->Velocity = NewVelocity;
}

void AThirdPersonCppCharacter::FindMatchManager()
{
	MatchManager = nullptr;

	UWorld* World = GetWorld();

	if (World == nullptr)
	{
		return;
	}

	for (TActorIterator<ASoccerMatchManager> It(World); It; ++It)
	{
		MatchManager = *It;
		return;
	}
}

bool AThirdPersonCppCharacter::TryRegisterHumanKickTouchForRules()
{
	if (auto* Rondo = ASoccerRondoGameMode::Find(this)) return Rondo->CanHumanClaim(this);

	if (!IsValid(MatchManager))
	{
		FindMatchManager();
	}

	if (!IsValid(MatchManager))
	{
		// Si no hay MatchManager, mantenemos el comportamiento anterior.
		return true;
	}

	if (!MatchManager->TryRegisterIntentionalBallTouch(this))
	{
		return false;
	}

	MatchManager->StartAttackRunReleaseForTeam(GetTeam());

	return true;
}

ASoccerAICharacter* AThirdPersonCppCharacter::GetOpponentPossessingAICharacter()
{
	if (auto* Rondo = ASoccerRondoGameMode::Find(this)) return Rondo->GetOpponentCarrier(this);

	if (!IsValid(MatchManager))
	{
		FindMatchManager();
	}

	if (!IsValid(MatchManager))
	{
		return nullptr;
	}

	ASoccerCharacterBase* PossessingCharacter =
		MatchManager->GetPossessingCharacter();

	if (!IsValid(PossessingCharacter))
	{
		return nullptr;
	}

	if (PossessingCharacter == this)
	{
		return nullptr;
	}

	if (PossessingCharacter->GetTeam() == GetTeam())
	{
		return nullptr;
	}

	ASoccerAICharacter* PossessingAICharacter =
		Cast<ASoccerAICharacter>(PossessingCharacter);

	if (!IsValid(PossessingAICharacter))
	{
		return nullptr;
	}

	if (!PossessingAICharacter->IsAIPossessingBall())
	{
		return nullptr;
	}

	// Una pelota asegurada por el arquero no ofrece una acciï¿½n
	// de robo al jugador humano.
	if (PossessingAICharacter->IsGoalkeeperHoldingBall())
	{
		return nullptr;
	}

	return PossessingAICharacter;
}

void AThirdPersonCppCharacter::StartHumanStealAttempt(
	ASoccerAICharacter* TargetAICharacter
)
{
	if (!IsHumanBallActionAllowedNow())
	{
		ClearBallActionsForMatchRestriction();
		return;
	}

	if (!IsValid(TargetAICharacter))
	{
		return;
	}

	if (TargetAICharacter->IsGoalkeeperHoldingBall())
	{
		return;
	}

	ActivateHumanBallClaim();

	bIsHumanStealAttemptActive = true;
	HumanStealTargetAICharacter = TargetAICharacter;

	HumanStealAttemptStartTime =
		GetWorld() != nullptr
		? GetWorld()->GetTimeSeconds()
		: 0.0f;

	PendingKickMode = ESoccerPendingKickMode::None;
	PendingKickTarget = FVector::ZeroVector;
	bHasPendingKickHorizontalSpeedOverride = false;
	PendingKickHorizontalSpeedOverride = 0.0f;
	bIsChargingKickRelease = false;

	HideAutoPassTargetMarker();
	HideReleaseTargetMarker();

	ClearBallPursuitTarget();
	EnterChasingBall();

	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(
			-1,
			1.0f,
			FColor::Yellow,
			TEXT("Intento de robo iniciado")
		);
	}
}

void AThirdPersonCppCharacter::UpdateHumanStealAttempt()
{
	auto* Rondo = ASoccerRondoGameMode::Find(this);

	if (!bIsHumanStealAttemptActive)
	{
		return;
	}

	if (!IsValid(HumanStealTargetAICharacter))
	{
		FailHumanStealAttempt(TEXT("TargetInvalid"));
		return;
	}

	if (!HumanStealTargetAICharacter->IsAIPossessingBall())
	{
		FailHumanStealAttempt(TEXT("TargetReleasedBall"));
		return;
	}

	if (HumanStealTargetAICharacter->IsGoalkeeperHoldingBall())
	{
		FailHumanStealAttempt(TEXT("GoalkeeperHolding"));
		return;
	}

	if (HumanStealTargetAICharacter->GetTeam() == GetTeam())
	{
		FailHumanStealAttempt(TEXT("TargetChangedTeam"));
		return;
	}

	if (!IsValid(MatchManager) && !Rondo)
	{
		FindMatchManager();
	}

	if (!IsValid(MatchManager) && !Rondo)
	{
		FailHumanStealAttempt(TEXT("NoGameMode"));
		return;
	}

	ASoccerBall* SoccerBall = Rondo ? Rondo->GetBall() : MatchManager->GetSoccerBall();

	if (!IsValid(SoccerBall))
	{
		FailHumanStealAttempt(TEXT("BallInvalid"));
		return;
	}

	MoveTowardHumanStealTarget();

	const float CurrentTime =
		GetWorld() != nullptr
		? GetWorld()->GetTimeSeconds()
		: 0.0f;

	const float ElapsedTime = CurrentTime - HumanStealAttemptStartTime;

	if (!HasRondoReleasedKick10() && ElapsedTime > HumanStealMaxAttemptTime)
	{
		FailHumanStealAttempt(TEXT("StealTimeout"));
		return;
	}

	const float DistanceToBall = FVector::Dist2D(
		GetActorLocation(),
		SoccerBall->GetActorLocation()
	);

	if (
		DistanceToBall > HumanStealSuccessDistance ||
		!IsBallWithinHumanFootPhysicalContact(SoccerBall)
	)
	{
		return;
	}

	const bool bStealSucceeded =
		FMath::FRand() <= HumanStealSuccessChance;

	if (!bStealSucceeded)
	{
		if (HasRondoReleasedKick10()) RondoNextStealRetry10 = CurrentTime + 0.5f;
		FailHumanStealAttempt(TEXT("StealRollFailed"));
		return;
	}

	CompleteHumanStealAttempt(
		HumanStealTargetAICharacter,
		SoccerBall
	);
}

void AThirdPersonCppCharacter::MoveTowardHumanStealTarget()
{
	auto* Rondo = ASoccerRondoGameMode::Find(this);

	if (!IsValid(MatchManager) && !Rondo)
	{
		return;
	}

	ASoccerBall* SoccerBall = Rondo ? Rondo->GetBall() : MatchManager->GetSoccerBall();

	if (!IsValid(SoccerBall))
	{
		return;
	}

	FVector PursuitLocation = SoccerBall->GetActorLocation();
	ResolveStableBallPursuitTarget(
		SoccerBall,
		PursuitLocation
	);

	PursuitLocation.Z = GetActorLocation().Z;

	FVector DirectionToPursuitTarget =
		PursuitLocation - GetActorLocation();

	DirectionToPursuitTarget.Z = 0.0f;

	if (DirectionToPursuitTarget.IsNearlyZero())
	{
		return;
	}

	AddMovementInput(
		DirectionToPursuitTarget.GetSafeNormal(),
		1.0f
	);
}

void AThirdPersonCppCharacter::CompleteHumanStealAttempt(
	ASoccerAICharacter* TargetAICharacter,
	ASoccerBall* SoccerBall
)
{
	if (!IsValid(TargetAICharacter) || !IsValid(SoccerBall))
	{
		FailHumanStealAttempt();
		return;
	}

	if (
		TargetAICharacter->IsGoalkeeperHoldingBall() ||
		(
			IsValid(MatchManager) &&
			!MatchManager->CanCharacterTouchBallNow(this)
		)
		)
	{
		FailHumanStealAttempt();
		return;
	}

	const ESoccerPendingKickMode SavedPendingKickMode = PendingKickMode;
	const FVector SavedPendingKickTarget = PendingKickTarget;
	const bool bSavedHasPendingKickHorizontalSpeedOverride =
		bHasPendingKickHorizontalSpeedOverride;
	const float SavedPendingKickHorizontalSpeedOverride =
		PendingKickHorizontalSpeedOverride;

	// El bot suelta la pelota.
	TargetAICharacter->ReleaseAIBall();

	// Limpiamos solo el estado de intento de robo.
	ClearHumanStealAttemptOnly();

	// Tu PossessBall() no recibe parï¿½metros:
	// primero asignamos la pelota al ControlledBall del humano.
	ControlledBall = SoccerBall;

	// PossessBall validates real foot contact and records logical control only.
	// The ball keeps the velocity and spin it had when the opponent released it.
	PossessBall();

	if (!IsPossessingBall())
	{
		ControlledBall->SetPossessed(false);

		PendingKickMode = SavedPendingKickMode;
		PendingKickTarget = SavedPendingKickTarget;
		bHasPendingKickHorizontalSpeedOverride =
			bSavedHasPendingKickHorizontalSpeedOverride;
		PendingKickHorizontalSpeedOverride =
			SavedPendingKickHorizontalSpeedOverride;

		EnterChasingBall();
		return;
	}

	// PossessBall() limpia PendingKickMode, asï¿½ que restauramos
	// el destino que el jugador pudo haber marcado durante el robo.
	PendingKickMode = SavedPendingKickMode;
	PendingKickTarget = SavedPendingKickTarget;
	bHasPendingKickHorizontalSpeedOverride =
		bSavedHasPendingKickHorizontalSpeedOverride;
	PendingKickHorizontalSpeedOverride =
		SavedPendingKickHorizontalSpeedOverride;

	// Si durante la carrera de robo el usuario marcï¿½ autopase,
	// ejecutamos el pase apenas roba.
	if (
		PendingKickMode == ESoccerPendingKickMode::KickAndFollow ||
		PendingKickMode == ESoccerPendingKickMode::KickAndRelease
		)
	{
		ExecutePendingKick();
	}

	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(
			-1,
			1.0f,
			FColor::Green,
			TEXT("Robo exitoso")
		);
	}
}

void AThirdPersonCppCharacter::FailHumanStealAttempt(const TCHAR* Reason)
{
	ClearHumanStealAttemptOnly();

	if (HasRondoReleasedKick10() && IsValid(ControlledBall) &&
		GetWorld()->GetTimeSeconds() < RondoReleasedKickDeadline10)
	{
		EnterChasingBall();
		ActivateHumanBallClaim();
		UE_LOG(LogTemp,Display,TEXT("[Rondo10] SHOT RESUME reason=%s remaining=%.2f"),Reason,
			RondoReleasedKickDeadline10-GetWorld()->GetTimeSeconds());
		return;
	}
	ClearPendingKickAfterFailedSteal();

	EnterManualControl();

	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(
			-1,
			1.0f,
			FColor::Red,
			TEXT("Robo fallido")
		);
	}
}

void AThirdPersonCppCharacter::ClearHumanStealAttemptOnly()
{
	bIsHumanStealAttemptActive = false;
	HumanStealTargetAICharacter = nullptr;
	HumanStealAttemptStartTime = 0.0f;
	ClearBallPursuitTarget();
}

bool AThirdPersonCppCharacter::HasRondoReleasedKick10() const
{
	return RondoReleasedKickDeadline10 >= 0.f && !bIsChargingKickRelease &&
		PendingKickMode == ESoccerPendingKickMode::KickAndRelease &&
		bHasPendingKickHorizontalSpeedOverride;
}

void AThirdPersonCppCharacter::UpdateRondoReleasedKick10()
{
	if (RondoReleasedKickDeadline10 < 0.f || !GetWorld()) return;
	if (!HasRondoReleasedKick10())
	{
		// PendingKickMode is transferred to ActiveKickMode before the montage
		// actually touches the ball. Keep the deadline for a possible retry.
		if (SoccerControlState == ESoccerPlayerControlState::Kicking &&
			ActiveKickMode == ESoccerPendingKickMode::KickAndRelease) return;
		RondoReleasedKickDeadline10 = -1.f;
		HideReleaseTargetMarker();
		return;
	}
	if (GetWorld()->GetTimeSeconds() < RondoReleasedKickDeadline10 && IsValid(ControlledBall))
	{
		// A temporary loss of logical possession may have returned the pawn
		// to manual control without consuming its released shot.
		if (SoccerControlState == ESoccerPlayerControlState::Manual &&
			!IsTackleActive() && !IsTackleFallReactionActive() && !IsAerialActionLocked())
		{
			EnterChasingBall();
			ActivateHumanBallClaim();
			UE_LOG(LogTemp,Display,TEXT("[Rondo10] SHOT RESUME manual state"));
		}
		return;
	}
	// Do not interrupt a header already playing; it may still touch the ball.
	if (IsAerialActionLocked()) return;
	UE_LOG(LogTemp,Display,TEXT("[Rondo10] SHOT CANCEL reason=%s"),IsValid(ControlledBall)?TEXT("Timeout"):TEXT("BallMissing"));
	RondoReleasedKickDeadline10 = -1.f;
	ClearHumanStealAttemptOnly();
	ClearHumanJumpHeaderRequest(true,true);
	ClearPendingKickAfterFailedSteal();
	if (SoccerControlState == ESoccerPlayerControlState::ChasingBall) EnterManualControl();
}

void AThirdPersonCppCharacter::ClearPendingKickAfterFailedSteal()
{
	PendingKickMode = ESoccerPendingKickMode::None;
	PendingKickTarget = FVector::ZeroVector;

	bHasPendingKickHorizontalSpeedOverride = false;
	PendingKickHorizontalSpeedOverride = 0.0f;

	bIsChargingKickRelease = false;

	HideAutoPassTargetMarker();
	HideReleaseTargetMarker();
}

bool AThirdPersonCppCharacter::IsBallAtPlayablePossessionHeight(
	const ASoccerBall* SoccerBall
) const
{
	if (!IsValid(SoccerBall))
	{
		return false;
	}

	const UCapsuleComponent* CharacterCapsule = GetCapsuleComponent();

	if (CharacterCapsule == nullptr)
	{
		return false;
	}

	const float CharacterGroundZ =
		GetActorLocation().Z -
		CharacterCapsule->GetScaledCapsuleHalfHeight();

	const float BallHeightFromGround =
		SoccerBall->GetActorLocation().Z - CharacterGroundZ;

	return
		BallHeightFromGround >= -20.0f &&
		BallHeightFromGround <= FMath::Min(
			FMath::Max(10.0f, BallPossessionMaxHeight),
			FMath::Max(10.0f, HumanFootContactMaximumHeight)
		);
}

float AThirdPersonCppCharacter::GetHumanFootImpactMaxDistance3432() const
{
	// Old Blueprint instances may have a 300 cm preparation radius. It
	// cannot authorize an open-play foot impact. Keep smaller legacy limits.
	return FMath::Min(FMath::Max(1.0f, HumanFootContactMaxDistance),
		FMath::Clamp(HumanFootImpactMaxDistance3432, 1.0f, 100.0f));
}

bool AThirdPersonCppCharacter::IsBallWithinHumanFootPhysicalContact(
	const ASoccerBall* SoccerBall
) const
{
	if (!IsValid(SoccerBall))
	{
		return false;
	}

	const UCapsuleComponent* CharacterCapsule = GetCapsuleComponent();
	if (CharacterCapsule == nullptr)
	{
		return false;
	}

	const float CharacterGroundZ =
		GetActorLocation().Z -
		CharacterCapsule->GetScaledCapsuleHalfHeight();
	const float BallHeightFromGround =
		SoccerBall->GetActorLocation().Z - CharacterGroundZ;
	const float HorizontalDistance = FVector::Dist2D(
		GetActorLocation(),
		SoccerBall->GetActorLocation()
	);

	return SoccerTurnPhysics341::WithinEnvelope(HorizontalDistance, BallHeightFromGround,
        GetHumanFootImpactMaxDistance3432(), HumanFootContactMinimumHeight, HumanFootContactMaximumHeight);
}

bool AThirdPersonCppCharacter::IsBallWithinHumanDribbleTurnContact(
	const ASoccerBall* SoccerBall,
	const FVector& IntendedDirection
) const
{
	if (!IsBallWithinHumanFootPhysicalContact(SoccerBall))
	{
		return false;
	}

	if (!bRequireDirectionalDribbleTurnContact)
	{
		return true;
	}

	FVector SafeDirection = IntendedDirection;
	SafeDirection.Z = 0.0f;
	SafeDirection = SafeDirection.GetSafeNormal();

	if (SafeDirection.IsNearlyZero())
	{
		SafeDirection = GetActorForwardVector();
		SafeDirection.Z = 0.0f;
		SafeDirection = SafeDirection.GetSafeNormal();
	}

	if (SafeDirection.IsNearlyZero())
	{
		return false;
	}

	FVector ToBall = SoccerBall->GetActorLocation() - GetActorLocation();
	ToBall.Z = 0.0f;

	const FVector ContactRight = FVector::CrossProduct(
		FVector::UpVector,
		SafeDirection
	).GetSafeNormal();
	const float ForwardDistance = FVector::DotProduct(
		ToBall,
		SafeDirection
	);
	const float LateralDistance = FMath::Abs(FVector::DotProduct(
		ToBall,
		ContactRight
	));
	const float MaximumLateralDistance = FMath::Min(
		FMath::Max(1.0f, HumanDribbleTurnContactMaxLateralOffset),
		FMath::Max(1.0f, GetHumanFootImpactMaxDistance3432())
	);

	return
		ForwardDistance >= -FMath::Max(
			0.0f,
			HumanDribbleTurnContactRearTolerance
		) &&
		LateralDistance <= MaximumLateralDistance;
}

bool AThirdPersonCppCharacter::CanHumanDribbleTurnMaintainContactAtImpact(
	const ASoccerBall* SoccerBall,
	const FVector& IntendedDirection,
	UAnimMontage* TurnMontage,
	bool bStrongRunTurn,
	float AuthoredImpactDelay,
	float MontagePlayRate
) const
{
	if (
		!IsValid(SoccerBall) ||
		TurnMontage == nullptr ||
		!IsBallWithinHumanFootPhysicalContact(SoccerBall)
	)
	{
		return false;
	}

	FVector SafeDirection = IntendedDirection;
	SafeDirection.Z = 0.0f;
	SafeDirection = SafeDirection.GetSafeNormal();

	if (SafeDirection.IsNearlyZero())
	{
		return false;
	}

	FVector RelativeLocation =
		SoccerBall->GetActorLocation() - GetActorLocation();
	RelativeLocation.Z = 0.0f;

	FVector BallVelocity = SoccerBall->GetBallPhysicsVelocity();
	BallVelocity.Z = 0.0f;

	FVector InitialPlayerVelocity = GetVelocity();
	InitialPlayerVelocity.Z = 0.0f;
	const float InitialPlayerSpeed = InitialPlayerVelocity.Size2D();
	FVector InitialPlayerDirection = InitialPlayerVelocity.GetSafeNormal();

	if (InitialPlayerDirection.IsNearlyZero())
	{
		InitialPlayerDirection = GetActorForwardVector();
		InitialPlayerDirection.Z = 0.0f;
		InitialPlayerDirection = InitialPlayerDirection.GetSafeNormal();
	}

	if (InitialPlayerDirection.IsNearlyZero())
	{
		InitialPlayerDirection = SafeDirection;
	}

	const float SafePlayRate = FMath::Max(1.0f, MontagePlayRate);
    bool bMarker34 = false;
    float MarkerTime34 = -1.f;
    ResolveHumanTurnImpactDelay34(TurnMontage, bStrongRunTurn, bMarker34, MarkerTime34);
	const float MontageDuration =
		FMath::Max(0.05f, TurnMontage->GetPlayLength()) /
        (SafePlayRate * (bMarker34 ? TurnMontage->RateScale : 1.f));
	const float PredictedImpactTime = FMath::Clamp(
		FMath::Max(0.0f, AuthoredImpactDelay) / SafePlayRate,
		0.0f,
		MontageDuration
	);

    if (bMarker34 && bUseHumanTurnPhysics341)
    {
        const float Brake = SoccerTurnPhysics341::BrakeDuration(
            bStrongRunTurn ? StrongRunDribbleTurnZeroSpeedTime : NormalRunDribbleTurnZeroSpeedTime,
            PredictedImpactTime, bSyncHumanTurnBrakeToContact3431053852);
        const float BrakeReference3431053852=bSyncHumanTurnBrakeToContact3431053852?
            SoccerTurnPhysics341::BrakeDuration(bStrongRunTurn ? StrongRunDribbleTurnZeroSpeedTime : NormalRunDribbleTurnZeroSpeedTime,PredictedImpactTime):0.f;
        const float Frame = GetWorld() ? FMath::Clamp(GetWorld()->GetDeltaSeconds(), .0f, .10f) : .025f;
        const float Reach = FMath::Max(1.f, GetHumanFootImpactMaxDistance3432() - FMath::Max(0.f, HumanDribbleTurnPredictionSafetyMargin));
        const FVector Right = FVector::CrossProduct(FVector::UpVector, SafeDirection).GetSafeNormal();
        // Check nominal time plus one frame. No acceleration before actual contact.
        // Linear ball extrapolation is an approximation; the live ball is not moved.
        for (int32 Sample = 0; Sample < 2; ++Sample)
        {
            const float T = PredictedImpactTime + Sample * Frame;
            const FVector Pred = RelativeLocation + BallVelocity*T - InitialPlayerDirection *
                SoccerTurnPhysics341::BrakeDistance(InitialPlayerSpeed, T, Brake, bStrongRunTurn, BrakeReference3431053852);
            if (Pred.SizeSquared2D() > FMath::Square(Reach)) return false;
            if (bRequireDirectionalDribbleTurnContact &&
                (FVector::DotProduct(Pred, SafeDirection) < -FMath::Max(0.f, HumanDribbleTurnContactRearTolerance) ||
                FMath::Abs(FVector::DotProduct(Pred, Right)) > FMath::Min(Reach, FMath::Max(1.f, HumanDribbleTurnContactMaxLateralOffset))))
                return false;
        }
        return true;
    }

	const float DirectionDot = FMath::Clamp(
		FVector::DotProduct(InitialPlayerDirection, SafeDirection),
		-1.0f,
		1.0f
	);
	const float TurnAngleDegrees = FMath::RadiansToDegrees(
		FMath::Acos(DirectionDot)
	);
	const float ResumeSpeed =
		(bStrongRunTurn ? FastRunSpeed : RunSpeed) *
		GetPlayerProfileBalanceTurnSpeedRetention(TurnAngleDegrees);
	const float ConfiguredZeroTime = bStrongRunTurn
		? StrongRunDribbleTurnZeroSpeedTime
		: NormalRunDribbleTurnZeroSpeedTime;
	const float MaximumZeroTime = FMath::Max(
		0.01f,
		MontageDuration - 0.01f
	);
	const float ZeroTime = FMath::Clamp(
		ConfiguredZeroTime,
		0.01f,
		MaximumZeroTime
	);
	const float AccelerationDuration = FMath::Max(
		0.01f,
		MontageDuration - ZeroTime
	);
	const float MinimumNormalTurnSpeed = bStrongRunTurn
		? 0.0f
		: FMath::Clamp(
			NormalRunDribbleTurnMinimumSpeed,
			0.0f,
			FMath::Min(InitialPlayerSpeed, ResumeSpeed)
		);

	// Integrate the same two movement phases used while the montage is playing.
	// The old prediction assumed a constant player velocity, even though the
	// runtime first brakes in the old direction and then accelerates in the new
	// one. That mismatch allowed several montages whose impact was not reachable.
	FVector PredictedPlayerDisplacement = FVector::ZeroVector;
	constexpr int32 PredictionStepCount = 16;
	const float PredictionStepTime =
		PredictedImpactTime / static_cast<float>(PredictionStepCount);

	for (int32 StepIndex = 0; StepIndex < PredictionStepCount; ++StepIndex)
	{
		const float SampleTime =
			(static_cast<float>(StepIndex) + 0.5f) * PredictionStepTime;
		float SampleSpeed = MinimumNormalTurnSpeed;
		FVector SampleDirection = InitialPlayerDirection;

		if (SampleTime <= ZeroTime)
		{
			const float Alpha = FMath::Clamp(
				SampleTime / ZeroTime,
				0.0f,
				1.0f
			);
			const float MovementAlpha = bStrongRunTurn
				? Alpha
				: FMath::InterpEaseInOut(0.0f, 1.0f, Alpha, 2.0f);
			SampleSpeed = FMath::Lerp(
				InitialPlayerSpeed,
				MinimumNormalTurnSpeed,
				MovementAlpha
			);
		}
		else
		{
			const float Alpha = FMath::Clamp(
				(SampleTime - ZeroTime) / AccelerationDuration,
				0.0f,
				1.0f
			);
			const float MovementAlpha = bStrongRunTurn
				? Alpha
				: FMath::InterpEaseInOut(0.0f, 1.0f, Alpha, 2.0f);
			SampleSpeed = FMath::Lerp(
				MinimumNormalTurnSpeed,
				ResumeSpeed,
				MovementAlpha
			);
			SampleDirection = SafeDirection;
		}

		PredictedPlayerDisplacement +=
			SampleDirection * SampleSpeed * PredictionStepTime;
	}

	const FVector PredictedRelativeLocation =
		RelativeLocation +
		BallVelocity * PredictedImpactTime -
		PredictedPlayerDisplacement;
	const float ContactRadius = FMath::Max(
		1.0f,
		GetHumanFootImpactMaxDistance3432()
	);
	const float PredictionSafetyMargin = FMath::Clamp(
		HumanDribbleTurnPredictionSafetyMargin,
		0.0f,
		FMath::Max(0.0f, ContactRadius - 1.0f)
	);
	const float PredictedContactRadius = FMath::Max(
		1.0f,
		ContactRadius - PredictionSafetyMargin
	);

	if (
		PredictedRelativeLocation.SizeSquared2D() >
		FMath::Square(PredictedContactRadius)
	)
	{
		return false;
	}

	if (!bRequireDirectionalDribbleTurnContact)
	{
		return true;
	}

	const FVector ContactRight = FVector::CrossProduct(
		FVector::UpVector,
		SafeDirection
	).GetSafeNormal();
	const float PredictedForwardDistance = FVector::DotProduct(
		PredictedRelativeLocation,
		SafeDirection
	);
	const float PredictedLateralDistance = FMath::Abs(FVector::DotProduct(
		PredictedRelativeLocation,
		ContactRight
	));
	const float MaximumLateralDistance = FMath::Min(
		FMath::Max(1.0f, HumanDribbleTurnContactMaxLateralOffset),
		ContactRadius
	);
	const float PredictedMaximumLateralDistance = FMath::Max(
		1.0f,
		MaximumLateralDistance - PredictionSafetyMargin
	);
	const float PredictedMinimumForwardDistance =
		-FMath::Max(0.0f, HumanDribbleTurnContactRearTolerance) +
		PredictionSafetyMargin;

	return
		PredictedForwardDistance >= PredictedMinimumForwardDistance &&
		PredictedLateralDistance <= PredictedMaximumLateralDistance;
}

bool AThirdPersonCppCharacter::IsChargedKickBallPositionAligned(
	const FVector& BallLocation, const FVector& KickTarget, float SafetyMarginCm) const
{
	return IsFreeShotContactAtPose6AO5(BallLocation, GetActorLocation(), KickTarget, SafetyMarginCm);
}

bool AThirdPersonCppCharacter::IsFreeShotContactAtPose6AO5(
	const FVector& BallLocation, const FVector& Pose, const FVector& Aim, float MarginCm, float SideAllowance78,bool bLateral852) const
{
	// Keep the ball ahead of the striking body and within a compact foot zone.
	// Checking distance alone allowed balls behind the human to be kicked.
	FVector KickDirection = Aim - BallLocation;
	KickDirection.Z = 0.0f;
	KickDirection = KickDirection.GetSafeNormal();
	if (KickDirection.IsNearlyZero())
	{
		KickDirection = GetActorForwardVector();
		KickDirection.Z = 0.0f;
		KickDirection = KickDirection.GetSafeNormal();
	}
	if (KickDirection.IsNearlyZero())
	{
		return false;
	}

	FVector ToBall = BallLocation - Pose;
	ToBall.Z = 0.0f;
	const float Margin = FMath::Max(0.0f, MarginCm);
	const float MaxDistance = FMath::Max(
		1.0f,
		FMath::Min(GetHumanFootImpactMaxDistance3432(), ChargedKickAlignedMaxDistance) - Margin
	);
	if (ToBall.SizeSquared2D() > FMath::Square(MaxDistance))
	{
		return false;
	}

	const FVector Right = FVector::CrossProduct(
		FVector::UpVector, KickDirection
	).GetSafeNormal();
	const float Forward = FVector::DotProduct(ToBall, KickDirection);
	const float Lateral = FMath::Abs(FVector::DotProduct(ToBall, Right));
	return
		Forward >= -FMath::Max(0.0f, ChargedKickAlignedRearTolerance - Margin) &&
		Lateral <= FMath::Max(
			1.0f,
			SideAllowance78>0.f
                ? FMath::Min(MaxDistance,ChargedKickAlignedMaxLateralOffset+FMath::Min(SideAllowance78,2.f))
                : FMath::Min(ChargedKickAlignedMaxLateralOffset, MaxDistance) - (bLateral852?3.f:Margin)
		);
}

bool AThirdPersonCppCharacter::CanHumanChargedKickContactBallAtImpact(
	const ASoccerBall* SoccerBall,
	const FVector& KickTarget,
	float ImpactDelaySeconds, float TrialMargin851
) const
{
	if (!IsValid(SoccerBall) ||
		!IsBallWithinHumanFootPhysicalContact(SoccerBall) ||
		!IsChargedKickBallPositionAligned(
			SoccerBall->GetActorLocation(), KickTarget))
	{
		return false;
	}

	// Once the montage starts the human stops, whereas the live ball keeps
	// its velocity. Estimate the contact point BEFORE committing to the kick.
	FVector BallVelocity = SoccerBall->GetBallPhysicsVelocity();
	BallVelocity.Z = 0.0f;
	const float LookAhead = FMath::Clamp(ImpactDelaySeconds, 0.0f, 0.50f);
	const FVector PredictedBallLocation =
		SoccerBall->GetActorLocation() + BallVelocity * LookAhead;
	return IsChargedKickBallPositionAligned(
		PredictedBallLocation,
		KickTarget,
		TrialMargin851>=0.f?TrialMargin851:ChargedKickPredictionSafetyMargin
	);
}

float AThirdPersonCppCharacter::BuildHumanKickMontagePhysicalPlayRate(
	const ASoccerBall* SoccerBall,
	float AuthoredImpactDelay,
	bool bTreatAsRestart
) const
{
	if (
		AuthoredImpactDelay <= 0.f ||
		bTreatAsRestart ||
		!bUseHumanKickMontagePhysicalTiming ||
		!IsValid(SoccerBall)
	)
	{
		return 1.0f;
	}

	FVector RelativeLocation =
		SoccerBall->GetActorLocation() - GetActorLocation();
	RelativeLocation.Z = 0.0f;
	FVector RelativeVelocity =
		SoccerBall->GetBallPhysicsVelocity() - GetVelocity();
	RelativeVelocity.Z = 0.0f;

	const float ContactRadius = FMath::Max(
		1.0f,
		GetHumanFootImpactMaxDistance3432()
	);
	const float RelativeSpeedSquared = RelativeVelocity.SizeSquared2D();
	if (
		RelativeSpeedSquared <= KINDA_SMALL_NUMBER ||
		RelativeLocation.SizeSquared2D() > FMath::Square(ContactRadius)
	)
	{
		return 1.0f;
	}

	const float QuadraticB = 2.0f * FVector::DotProduct(
		RelativeLocation,
		RelativeVelocity
	);
	const float QuadraticC =
		RelativeLocation.SizeSquared2D() - FMath::Square(ContactRadius);
	const float Discriminant =
		QuadraticB * QuadraticB -
		4.0f * RelativeSpeedSquared * QuadraticC;
	if (Discriminant <= 0.0f)
	{
		return 1.0f;
	}

	const float ExitTime =
		(-QuadraticB + FMath::Sqrt(Discriminant)) /
		(2.0f * RelativeSpeedSquared);
	if (ExitTime <= KINDA_SMALL_NUMBER)
	{
		return FMath::Max(1.0f, HumanKickMontageMaximumPhysicalPlayRate);
	}

	const float SafeContactTime = FMath::Max(
		HumanKickMontageMinimumPhysicalImpactDelay,
		ExitTime * FMath::Clamp(
			HumanKickMontageContactWindowSafetyFraction,
			0.10f,
			1.0f
		)
	);
	const float RequiredPlayRate =
		FMath::Max(0.01f, AuthoredImpactDelay) /
		FMath::Max(0.01f, SafeContactTime);

	return FMath::Clamp(
		RequiredPlayRate,
		1.0f,
		FMath::Max(1.0f, HumanKickMontageMaximumPhysicalPlayRate)
	);
}

void AThirdPersonCppCharacter::ReleaseHumanPhysicalPossession(
	bool bContinueChasing,
	const TCHAR* Reason
)
{
#if WITH_EDITOR && WITH_EDITORONLY_DATA
        if (IsValid(ControlledBall)) ControlledBall->CancelShotUC681(this,Reason);
#endif
	if (bUseAutoPassRecovery34392 && bLogChainedAutoPass3439 &&
		(bIsAutoPassFollowActive || bAutoPassCarry34392 || AutoPassRetryUntil34392 >= 0.f ||
			PendingKickMode == ESoccerPendingKickMode::KickAndFollow ||
			ActiveHumanTurnKickMode343104 == ESoccerPendingKickMode::KickAndFollow ||
			ActiveKickMode == ESoccerPendingKickMode::KickAndFollow))
		UE_LOG(LogTemp, Display, TEXT("[HumanChain34392] RELEASE why=%s chase=%d d=%.0f"), Reason,
			bContinueChasing ? 1 : 0, IsValid(ControlledBall) ? FVector::Dist2D(GetActorLocation(), ControlledBall->GetActorLocation()) : -1.f);
	LogHumanPossessionDebugEvent(
		TEXT("RELEASE"),
		Reason,
		DesiredDribbleDirection
	);
	bHumanPhysicalActionRetainsLogicalPossession = false;

	if (IsValid(ControlledBall))
	{
		ControlledBall->SetPossessed(false);
	}

	if (!IsValid(MatchManager))
	{
		FindMatchManager();
	}
	if (IsValid(MatchManager))
	{
		MatchManager->ReleaseControlledBallPossession(this);
	}

	if (bContinueChasing && IsValid(ControlledBall))
	{
		EnterChasingBall();
	}
	else
	{
		EnterManualControl();
	}
}


// ============================================================================
// TRAINING 6F - READ-ONLY MATCH VS TRAINING DIAGNOSTICS
// F6 starts/stops the recording. No tuning value or physical state is modified.
// ============================================================================
namespace
{
    void AppendEditableProperties6F(FString& Text, const UObject* Object, const TCHAR* Heading)
    {
        Text += FString::Printf(TEXT("\n[%s]\n"), Heading);
        if (!IsValid(Object))
        {
            Text += TEXT("Object missing\n");
            return;
        }
        Text += FString::Printf(TEXT("Class=%s\nObject=%s\n"),
            *Object->GetClass()->GetPathName(), *Object->GetPathName());
        for (TFieldIterator<FProperty> It(Object->GetClass(), EFieldIteratorFlags::IncludeSuper); It; ++It)
        {
            FProperty* Property = *It;
            if (!Property || !Property->HasAnyPropertyFlags(CPF_Edit) ||
                Property->HasAnyPropertyFlags(CPF_Deprecated)) continue;
            // Primitive values are directly comparable and avoid exporting full
            // nested asset graphs. Struct and object refs are still represented
            // by their normal UObject text rather than traversed recursively.
            FString Value;
            const void* FieldAddress = Property->ContainerPtrToValuePtr<void>(Object);
            Property->ExportTextItem(Value, FieldAddress, nullptr,
                const_cast<UObject*>(Object), PPF_None);
            Value.ReplaceInline(TEXT("\r"), TEXT(" "));
            Value.ReplaceInline(TEXT("\n"), TEXT(" "));
            Text += FString::Printf(TEXT("%s=%s\n"), *Property->GetName(), *Value);
        }
    }

    ASoccerBall* ResolveDribbleBall6F(const AThirdPersonCppCharacter* Player, ASoccerBall* Current)
    {
        if (IsValid(Current)) return Current;
        if (!Player || !Player->GetWorld()) return nullptr;
        ASoccerBall* Closest = nullptr;
        float MinDistSq = TNumericLimits<float>::Max();
        for (TActorIterator<ASoccerBall> It(Player->GetWorld()); It; ++It)
        {
            const float DistSq = FVector::DistSquared2D(It->GetActorLocation(), Player->GetActorLocation());
            if (DistSq < MinDistSq) { MinDistSq = DistSq; Closest = *It; }
        }
        return Closest;
    }
}

void AThirdPersonCppCharacter::ToggleDribbleComparison6F()
{
    if (!IsLocallyControlled() || !GetWorld()) return;
    if (bDribbleComparisonRecording6F)
    {
        bDribbleComparisonRecording6F = false;
        UE_LOG(LogTemp, Display, TEXT("[Dribble6F] Recording stopped: %s"), *DribbleComparisonCsvPath6F);
        if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 6.f, FColor::Green,
            FString::Printf(TEXT("DRIBBLE 6F: CSV saved in Saved/DribbleDiagnostics (%s)"), *DribbleComparisonMode6F));
        return;
    }

    const AGameModeBase* GameMode = GetWorld()->GetAuthGameMode();
    const FString GameModeName = GameMode ? GameMode->GetClass()->GetName() : TEXT("UnknownGameMode");
    DribbleComparisonMode6F = GameModeName.Contains(TEXT("Training"), ESearchCase::IgnoreCase)
        ? TEXT("Training") : TEXT("Match");
    const FString Folder = FPaths::ProjectSavedDir() / TEXT("DribbleDiagnostics");
    IFileManager::Get().MakeDirectory(*Folder, true);
    const FString Base = DribbleComparisonMode6F + TEXT("_") +
        FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S"));
    DribbleComparisonCsvPath6F = Folder / (Base + TEXT(".csv"));
    const FString SnapshotPath = Folder / (Base + TEXT("_properties.txt"));
    ASoccerBall* Ball = ResolveDribbleBall6F(this, ControlledBall);

    FString Properties = TEXT("TRAINING 6F - RUNTIME PROPERTIES (not C++ constructor defaults)\n");
    Properties += FString::Printf(TEXT("Mode=%s\nGameMode=%s\nDate=%s\nPossessingBall=%s\nProfile=%s\n"),
        *DribbleComparisonMode6F, *GameModeName,
        *FDateTime::Now().ToString(), IsPossessingBall() ? TEXT("Yes") : TEXT("No"),
        HasPlayerProfile() ? *GetPlayerProfileId().ToString() : TEXT("NONE"));
    if (HasPlayerProfile() && GetPlayerProfile())
    {
        Properties += FString::Printf(TEXT("Profile.Pace=%.3f\nProfile.Acceleration=%.3f\nProfile.BallControl=%.3f\nProfile.Dribbling=%.3f\n"),
            (float)GetPlayerProfile()->Attributes.Physical.Pace,
            (float)GetPlayerProfile()->Attributes.Physical.Acceleration,
            (float)GetPlayerProfile()->Attributes.Technical.BallControl,
            (float)GetPlayerProfile()->Attributes.Technical.Dribbling);
    }
    AppendEditableProperties6F(Properties, this, TEXT("PLAYER - ThirdPersonCharacter effective UPROPERTY values"));
    AppendEditableProperties6F(Properties, GetCharacterMovement(), TEXT("PLAYER MOVEMENT COMPONENT"));
    AppendEditableProperties6F(Properties, Ball, TEXT("BALL - BP_SoccerBall effective UPROPERTY values"));
    AppendEditableProperties6F(Properties,
        Ball ? Ball->FindComponentByClass<UStaticMeshComponent>() : nullptr,
        TEXT("BALL STATIC MESH COMPONENT"));
    FFileHelper::SaveStringToFile(Properties, *SnapshotPath);

    const FString Header = TEXT("time_s,possessing,player_speed_cm_s,player_max_speed_cm_s,ball_speed_cm_s,distance_cm,forward_cm,ball_x,ball_y,ball_z,last_touch_cm_s,base_touch_cm_s,profile_ballcontrol_0_1,ball_linear_damping,ball_angular_damping\n");
    FFileHelper::SaveStringToFile(Header, *DribbleComparisonCsvPath6F);
    DribbleComparisonSampleAccum6F = 0.f;
    DribbleComparisonStartedAt6F = GetWorld()->GetTimeSeconds();
    bDribbleComparisonRecording6F = true;
    UE_LOG(LogTemp, Display, TEXT("[Dribble6F] %s started: %s ; properties: %s"),
        *DribbleComparisonMode6F, *DribbleComparisonCsvPath6F, *SnapshotPath);
    if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 7.f, FColor::Yellow,
        FString::Printf(TEXT("DRIBBLE 6F: RECORDING %s - F6 to stop"), *DribbleComparisonMode6F));
}

void AThirdPersonCppCharacter::UpdateDribbleComparison6F(float DeltaSeconds)
{
    if (!bDribbleComparisonRecording6F || !IsLocallyControlled() || !GetWorld()) return;
    DribbleComparisonSampleAccum6F += DeltaSeconds;
    if (DribbleComparisonSampleAccum6F < 0.20f) return; // 5 samples per second
    DribbleComparisonSampleAccum6F = 0.f;
    ASoccerBall* Ball = ResolveDribbleBall6F(this, ControlledBall);
    if (!IsValid(Ball)) return;

    const FVector Relative = Ball->GetActorLocation() - GetActorLocation();
    const FVector Velocity = GetVelocity();
    const float Speed = Velocity.Size2D();
    const FVector Forward = Speed > 5.f ? Velocity.GetSafeNormal2D() : GetActorForwardVector();
    const float BaseTouch = FMath::Clamp(
        DribbleTouchSpeed + Speed * DribbleTouchPlayerSpeedMultiplier,
        DribbleTouchSpeed, DribbleTouchMaxSpeed);
    const UCharacterMovementComponent* Movement = GetCharacterMovement();
    const UStaticMeshComponent* BallMesh6F = Ball->FindComponentByClass<UStaticMeshComponent>();
    const float LinearDamping = BallMesh6F ? BallMesh6F->GetLinearDamping() : -1.f;
    const float AngularDamping = BallMesh6F ? BallMesh6F->GetAngularDamping() : -1.f;
    const FString Line = FString::Printf(
        TEXT("%.2f,%d,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.4f,%.3f,%.3f\n"),
        GetWorld()->GetTimeSeconds() - DribbleComparisonStartedAt6F,
        IsPossessingBall() ? 1 : 0, Speed,
        Movement ? Movement->MaxWalkSpeed : -1.f,
        Ball->GetBallPhysicsVelocity().Size2D(), Relative.Size2D(),
        FVector::DotProduct(Relative, Forward),
        Ball->GetActorLocation().X, Ball->GetActorLocation().Y, Ball->GetActorLocation().Z,
        LastPhysicalDribbleCommandedSpeed6E, BaseTouch,
        HasPlayerProfile() ? GetPlayerProfileBallControlAlpha() : -1.f,
        LinearDamping, AngularDamping);
    FFileHelper::SaveStringToFile(Line, *DribbleComparisonCsvPath6F,
        FFileHelper::EEncodingOptions::AutoDetect, &IFileManager::Get(), FILEWRITE_Append);
}

void AThirdPersonCppCharacter::BindRondoBall(ASoccerBall* NewBall)
{
    if (ASoccerRondoGameMode::Find(this)) ControlledBall = NewBall;
}
