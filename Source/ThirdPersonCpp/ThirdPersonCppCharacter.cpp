// ThirdPersonCppCharacter.cpp
#include "ThirdPersonCppCharacter.h"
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
#include "SoccerBall.h"
#include "SoccerField.h"
#include "SoccerFieldDimensions.h"
#include "DrawDebugHelpers.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "TimerManager.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "AnimNotify_SoccerTurnContact34.h"
#include "SoccerTurnPhysics341.h"
#include "SoccerTurnGeometry3421.h"
#include "SoccerTurnApproachPlanner343101.h"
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
#include "GameFramework/GameModeBase.h"


namespace
{

	// Relative closing speed budget, including one frame of reaction time.
	// a is a conservative estimate, not a guarantee of engine stopping distance.
	float ChainedClosingBudget3439(float Gap, float Deceleration, float Reaction)
	{
		const float AR = Deceleration * Reaction;
		return FMath::Max(0.f, FMath::Sqrt(AR * AR + 2.f * Deceleration * FMath::Max(0.f, Gap)) - AR);
	}

	float ChainedWantedSpeed3439(float Long, float Lat, float Lead, float BallForward,
		float Speed, float Cap, float Decel, float Reaction, bool bNeedContact, bool bBrake, bool bRecover)
	{
		const float Gap = FMath::Max(0.f, Long - Lead);
		const float Budget = ChainedClosingBudget3439(Gap, Decel, Reaction);
		// A close ball decelerates on its own; keep a modest reserve instead of
		// matching its current speed exactly while already inside the lead zone.
		const float Reserve = FMath::Max(0.f, BallForward) * .05f * (1.f - FMath::Clamp(Gap / 60.f, 0.f, 1.f));
		const float Deficit = FMath::Clamp((Lead - Long) * 4.f, 0.f, 300.f);
		float Wanted = FMath::Clamp(BallForward + Budget - Reserve - Deficit, 0.f, Cap);
		if (bNeedContact && Speed < 180.f && !bBrake)
			Wanted = FMath::Max(Wanted, FMath::Min(Cap, 120.f + FMath::Min(60.f, FMath::Abs(Lat))));
		if (bRecover) Wanted = FMath::Min(Wanted, 220.f);
		return bBrake ? 0.f : Wanted;
	}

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

	// Only a genuinely approaching, nearly aligned ball needs the emergency
	// governor. Leave ordinary stride preparation to the existing predictor.
	bool ChainedEmergency34391(bool bActive, float Long, float Lat, float Closing,
		float Decel, float Reaction, float& OutStop, float& OutGap)
	{
		OutGap = FMath::Max(0.f, Long - 12.f);
		const float PositiveClosing = FMath::Max(0.f, Closing);
		OutStop = PositiveClosing * Reaction + PositiveClosing * PositiveClosing / (2.f * FMath::Max(250.f, Decel));
		const bool bInLane = FMath::Abs(Lat) <= FMath::Max(65.f, FMath::Max(0.f, Long) * .65f);
		if (!bInLane) return false;
		if (bActive)
		{
			// A close emergency remains latched until real separation is restored.
			// This prevents alternating full input and brake at matching speeds.
			if (Closing < -100.f || OutStop + 25.f < OutGap) return false;
			return Closing > 35.f || OutGap < 25.f;
		}
		return Closing > 80.f && OutStop >= OutGap;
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

void AThirdPersonCppCharacter::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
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
	if (TurnPreparationStart343102>=0.f)
	{
		const TCHAR* Failure=TEXT("STATE");
		if (!CanPrepareTurn343102(&Failure))
		{
			if (bLogDynamicTurnPreparation343103)
				UE_LOG(LogTemp,Display,TEXT("[HumanPrep343103] STATE id=%u why=%s"),TurnPreparationId343102,Failure);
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

	if (IsTackleActive() || IsTackleFallReactionActive())
	{
		PendingDribbleInputDirection = FVector::ZeroVector;
		UpdatePlayerEnergy(DeltaTime);
		UpdateCameraQuickView(DeltaTime);
		UpdatePossessionIndicator();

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
		PendingDribbleInputDirection = FVector::ZeroVector;
		UpdatePlayerEnergy(DeltaTime);
		UpdateCameraQuickView(DeltaTime);
		UpdatePossessionIndicator();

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
	}

	UpdateStrongRunDribbleTurnActorRotation(DeltaTime);
	UpdateNormalRunDribbleTurnActorRotation(DeltaTime);

	UpdateStrongRunDribbleTurnMovement(DeltaTime);
	UpdateNormalRunDribbleTurnMovement(DeltaTime);

	UpdateControlledReceptionCarry();

	UpdatePlayerEnergy(DeltaTime);

	UpdateCameraQuickView(DeltaTime);

	UpdatePossessionIndicator();
	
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

	const bool bHasPendingKick =
		PendingKickMode != ESoccerPendingKickMode::None;

	if (UpdateTurnPreparation343102()) return;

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
			(!bUseAutoPassDestination34393 || bAutoPassRedirectFinished || bDestinationNeedsCorrection34393);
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
		if (!bHasPendingKick)
		{
			const bool bShouldApplyInitialClickReception =
				bInitialClickControlledReceptionPending;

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

bool AThirdPersonCppCharacter::CanExecuteImmediateChargedFootShot6AO54() const
{
	if (!IsValid(ControlledBall) || !IsBallWithinHumanFootPhysicalContact(ControlledBall) ||
		!IsChargedKickBallPositionAligned(ControlledBall->GetActorLocation(), PendingKickTarget))
	{
		return false;
	}
	const FVector Aim = (PendingKickTarget - ControlledBall->GetActorLocation()).GetSafeNormal2D();
	const FVector Forward = GetActorForwardVector().GetSafeNormal2D();
	// Side kicks are allowed. Only the rear hemisphere requires turning first.
	return Aim.IsNearlyZero() || FVector::DotProduct(Forward, Aim) >= 0.f;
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

	// Always try the LIVE contact first, before steering, stopping or changing yaw.
	// No ETA, fixed preparation pose, stand-off timer or safety-margin prediction.
	if (bCanKick && CanExecuteImmediateChargedFootShot6AO54())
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
		if (FacingDot < 0.f)
		{
			const float Step = FMath::Clamp(GetWorld()->GetDeltaSeconds(), 0.f, 0.05f);
			const float NewYaw = FMath::FixedTurn(GetActorRotation().Yaw, Aim.Rotation().Yaw,
				FMath::Max(90.f, FMath::Abs(Movement->RotationRate.Yaw)) * Step);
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
	const FVector LiveDir = Offset.GetSafeNormal2D();
	if (Distance > 350.f)
	{
		// Far pursuit remains unchanged; do not retain a stale recovery direction.
		ResetChainedAutoPass3439();
		return false;
	}
	const bool bFlow34391 = bUseChainedAutoPassFlow34391;
	const bool bTerminal34391 = !bPending && bAutoPassRedirectFinished;
	const bool bCruise34391 = bFlow34391 && !bTerminal34391;
	const float Closing34391 = FVector::DotProduct(PlayerVel - BallVel, LiveDir);
	const FVector Outgoing34391 = BallVel.GetSafeNormal2D();
	if (ChainedAutoPassAxis3439.IsNearlyZero())
	{
		// In the near zone preserve the incoming direction, not the direction
		// to the center of the ball which can reverse as the capsule crosses it.
		ChainedAutoPassAxis3439 = Speed > 140.f ? PlayerVel.GetSafeNormal2D() : GetActorForwardVector().GetSafeNormal2D();
		// After a real touch use the outgoing direction if compatible with the
		// incoming run, or if there is little inertia left to preserve.
		if (bCruise34391 && BallVel.Size2D() > 150.f && !Outgoing34391.IsNearlyZero() &&
			(Speed <= 140.f || FVector::DotProduct(Outgoing34391, ChainedAutoPassAxis3439) > .50f))
			ChainedAutoPassAxis3439 = Outgoing34391;
		if (ChainedAutoPassAxis3439.IsNearlyZero()) ChainedAutoPassAxis3439 = LiveDir;
		if (ChainedAutoPassAxis3439.IsNearlyZero()) ChainedAutoPassAxis3439 = FallbackDirection.GetSafeNormal2D();
		if (ChainedAutoPassAxis3439.IsNearlyZero()) return false;
	}
	const FVector Facing = GetActorForwardVector().GetSafeNormal2D();
	const float FacingLong = FVector::DotProduct(Offset, Facing);
	const float FacingLat = FVector::DotProduct(Offset, FVector(-Facing.Y, Facing.X, 0.f));
	const float Closing = FVector::DotProduct(PlayerVel - BallVel, LiveDir);
	if (!bChainedAutoPassOvershot3439 && FacingLong < -18.f && Distance < 180.f)
	{
		bChainedAutoPassOvershot3439 = true;
		if (bLogChainedAutoPass3439)
			UE_LOG(LogTemp, Display, TEXT("[HumanChain3439] OVER id=%u t=%.3f f=%.1f l=%.1f p=%.0f b=%.0f"),
				ChainedAutoPassSequence3439, Now, FacingLong, FacingLat, Speed, BallVel.Size2D());
	}
	else if (bChainedAutoPassOvershot3439 && (FacingLong > 35.f || Distance > 200.f))
		bChainedAutoPassOvershot3439 = false;

	float Long = FVector::DotProduct(Offset, ChainedAutoPassAxis3439);
	const bool bWasBrake = bChainedAutoPassBrake3439;
	const bool bWasRecover = bChainedAutoPassRecover3439;
	const bool bWasEmergency34391 = bChainedAutoPassEmergency34391;
	// A departing ball can be sideways relative to the old axis. Do not
	// classify that as catching up to it or keep projecting speed on a stale axis.
	if (bCruise34391 && Distance > 35.f && Closing34391 < -80.f &&
		FVector::DotProduct(BallVel, LiveDir) > 100.f &&
		FVector::DotProduct(ChainedAutoPassAxis3439, LiveDir) < .50f)
	{
		ChainedAutoPassAxis3439 = LiveDir;
		Long = Distance;
		bChainedAutoPassBrake3439 = false;
		bChainedAutoPassRecover3439 = false;
	}
	if (!bChainedAutoPassBrake3439 && Long < -18.f)
		bChainedAutoPassBrake3439 = true;
	if (bChainedAutoPassBrake3439 && (Speed <= 140.f || (Long > 45.f && Closing <= 0.f)))
	{
		bChainedAutoPassBrake3439 = false;
		if (Long < 35.f && !LiveDir.IsNearlyZero())
		{
			ChainedAutoPassAxis3439 = LiveDir;
			bChainedAutoPassRecover3439 = true;
		}
	}
	Long = FVector::DotProduct(Offset, ChainedAutoPassAxis3439);
	if (bChainedAutoPassRecover3439 && Long > 75.f && (Distance > 140.f || BallVel.Size2D() > 300.f))
		bChainedAutoPassRecover3439 = false;
	// Far enough to steer toward the ball without flipping the near axis.
	if (!bChainedAutoPassBrake3439 && !bChainedAutoPassRecover3439 && Distance > 150.f &&
		FVector::DotProduct(ChainedAutoPassAxis3439, LiveDir) > .50f)
	{
		ChainedAutoPassAxis3439 = (ChainedAutoPassAxis3439 * .75f + LiveDir * .25f).GetSafeNormal2D();
		Long = FVector::DotProduct(Offset, ChainedAutoPassAxis3439);
	}
	const FVector Right(-ChainedAutoPassAxis3439.Y, ChainedAutoPassAxis3439.X, 0.f);
	const float Lat = FVector::DotProduct(Offset, Right);
	const float Lead = FMath::Clamp(ChainedAutoPassLead3439, 15.f, 60.f);
	const float BallForward = FVector::DotProduct(BallVel, ChainedAutoPassAxis3439);
	const float Friction = Move->bUseSeparateBrakingFriction ? Move->BrakingFriction : Move->GroundFriction;
	const float ExtraBrake34392 = bUseAutoPassRecovery34392 && bFlow34391
		? FMath::Clamp(AutoPassExtraBrake34392, 0.f, 1800.f) : 0.f;
	const float Decel = FMath::Clamp(Move->GetMaxBrakingDeceleration() + .5f * FMath::Max(0.f, Friction) *
		FMath::Max(0.f, Move->BrakingFrictionFactor) * Speed, 250.f, 2400.f) + ExtraBrake34392;
	const float Reaction = FMath::Clamp(Frame + .045f, .06f, .15f);
	const float Gap = FMath::Max(0.f, Long - Lead);
	float Wanted = ChainedWantedSpeed3439(Long, Lat, Lead, BallForward, Speed, Cap, Decel, Reaction,
		bNeedContact, bChainedAutoPassBrake3439, bChainedAutoPassRecover3439);
	const float AxisClosing34391 = FVector::DotProduct(PlayerVel - BallVel, ChainedAutoPassAxis3439);
	float Stop34391 = 0.f, GuardGap34391 = 0.f;
	bool bCloseControl34391 = false;
	if (bCruise34391)
	{
		float LaunchScale34391 = 0.f, BallDamping34391 = 0.f;
		if (!ControlledBall->GetRollingDribbleModel34391(LaunchScale34391, BallDamping34391)) BallDamping34391 = 0.f;
		const float RelativeDecel34391 = FMath::Max(250.f, Decel -
			FMath::Min(Decel * .45f, FMath::Max(0.f, BallForward) * BallDamping34391));
		bChainedAutoPassEmergency34391 = ChainedEmergency34391(bChainedAutoPassEmergency34391,
			Long, Lat, AxisClosing34391, RelativeDecel34391, Reaction, Stop34391, GuardGap34391);
		bCloseControl34391 = Distance < 90.f && BallVel.Size2D() < 180.f;
		if (!bChainedAutoPassBrake3439 && !bChainedAutoPassRecover3439 && !bCloseControl34391)
		{
			Wanted = bChainedAutoPassEmergency34391
				? ChainedWantedSpeed3439(Long, Lat, 12.f, BallForward, Speed, Cap, RelativeDecel34391, Reaction,
					bNeedContact, false, false)
				: Cap;
		}
	}
	else bChainedAutoPassEmergency34391 = false;
	const float MinAnalog = FMath::Max(0.f, Move->MinAnalogWalkSpeed);
	const float Scale = Wanted < FMath::Max(25.f, MinAnalog) ? 0.f : FMath::Clamp(Wanted / Cap, 0.f, 1.f);
	// Aim at a moving strike zone, not the capsule center. A positive look
	// ahead maintains the incoming heading even during a close overlap.
	const float Ahead = FMath::Max(24.f, Long - Lead + FMath::Max(0.f, BallForward) * .08f);
	const float SideLimit = FMath::Min(160.f, Ahead * 1.2f);
	const float Side = FMath::Clamp(Lat + FVector::DotProduct(BallVel, Right) * .08f, -SideLimit, SideLimit);
	const FVector Direction = (ChainedAutoPassAxis3439 * Ahead + Right * Side).GetSafeNormal2D();
	// Preserve the existing direct/dynamic planner where no guard is needed.
	// Do not request a plan and then silently override its command.
	const bool bOwn = bCruise34391
		? (!bPending || bChainedAutoPassBrake3439 || bChainedAutoPassRecover3439 || bCloseControl34391 || bChainedAutoPassEmergency34391)
		: (!bPending || bChainedAutoPassBrake3439 || bChainedAutoPassRecover3439 || Scale < .98f || Distance < 105.f);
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
		const float NewSpeed34392 = FMath::Max(Wanted, Speed - ExtraBrake34392 * FMath::Clamp(GetWorld()->GetDeltaSeconds(), 0.f, .10f));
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
    float AuthoredHit, const FVector& Direction, SoccerTurnApproachPlanner343101::FInput& In, const TCHAR** OutFailure, bool bStrong)
{
    const auto Fail=[&](const TCHAR* Reason) { if (OutFailure) *OutFailure=Reason; return false; };
#if WITH_EDITOR && WITH_EDITORONLY_DATA
    if (!GetWorld() || !IsValid(ControlledBall) || !IsValid(Montage)) return Fail(TEXT("OBJECT"));
    const UCharacterMovementComponent* Move=GetCharacterMovement();
    const UCapsuleComponent* Capsule=GetCapsuleComponent();
    if (!Move || !Capsule || !GetMesh()) return Fail(TEXT("COMPONENT"));
    if (Move->RotationRate.Yaw<0.f) return Fail(TEXT("ROTATION"));
    if (!FMath::IsFinite(Montage->RateScale) || Montage->RateScale<=KINDA_SMALL_NUMBER ||
        !FMath::IsFinite(AuthoredHit) || AuthoredHit<=0.f || AuthoredHit>.60f ||
        !FMath::IsFinite(Marker) || Marker<0.f) return Fail(TEXT("MARKER"));
    if (Direction.ContainsNaN() || Direction.IsNearlyZero()) return Fail(TEXT("DIRECTION"));
    if (!ControlledBall->IsNearGroundForPrediction()) return Fail(TEXT("GROUND"));
    const float Frame=GetWorld()->GetDeltaSeconds();
    if (!FMath::IsFinite(Frame) || Frame<=0.f || Frame>.08f) return Fail(TEXT("FRAME"));
    In.Move.Origin=GetActorLocation(); In.Move.Velocity=GetVelocity();
    In.Move.Acceleration=Move->GetCurrentAcceleration(); In.Move.Yaw=GetActorRotation().Yaw;
    In.Move.MaxSpeed=Move->GetMaxSpeed(); In.Move.MaxAcceleration=Move->GetMaxAcceleration();
    In.Move.MinAnalogSpeed3437=FMath::Max(0.f,Move->MinAnalogWalkSpeed);
    In.Move.Brake=Move->GetMaxBrakingDeceleration(); In.Move.Friction=FMath::Max(0.f,Move->GroundFriction);
    In.Move.BrakeFriction=FMath::Max(0.f,Move->bUseSeparateBrakingFriction?Move->BrakingFriction:Move->GroundFriction)*FMath::Max(0.f,Move->BrakingFrictionFactor);
    In.Move.TurnRate=Move->bOrientRotationToMovement?Move->RotationRate.Yaw:FMath::Min(540.f,Move->RotationRate.Yaw); In.Move.bOrientToMovement=Move->bOrientRotationToMovement;
    In.Move.CapsuleRadius=Capsule->GetScaledCapsuleRadius(); In.Move.HalfHeight=Capsule->GetScaledCapsuleHalfHeight();
    In.Move.BallRadius=ControlledBall->GetBallRadiusCm();
    In.Turn.Actor=GetActorTransform(); In.Turn.Velocity=In.Move.Velocity; In.Turn.Direction=Direction;
    In.Turn.AuthoredHit=AuthoredHit; In.Turn.AuthoredDuration=FMath::Max(.05f,Montage->GetPlayLength())/Montage->RateScale;
    In.Turn.Brake=bStrong?StrongRunDribbleTurnZeroSpeedTime:NormalRunDribbleTurnZeroSpeedTime;
    In.Turn.QuickTime=bStrong?StrongRunDribbleTurnQuickRotationDuration:NormalRunDribbleTurnQuickRotationDuration;
    In.Turn.QuickDegrees=bStrong?StrongRunDribbleTurnQuickRotationDegrees:NormalRunDribbleTurnQuickRotationDegrees;
    In.Turn.Agility=GetPlayerProfileAgilityTurnDurationMultiplier();
    In.Turn.Frame=FMath::Max(.008f,Frame); In.Turn.Rate=1.f; In.Turn.bStrong=bStrong;
    In.Turn.MaxRate=FMath::Clamp(HumanTurnMaxPlayRate341,1.f,FMath::Max(1.f,HumanKickMontageMaximumPhysicalPlayRate));
    In.Turn.ContactDistance=In.Move.BallRadius+FMath::Clamp(HumanTurnPlannerFootExtra3422,0.f,20.f);
    In.Target=PendingKickTarget;
    In.MinSpeed=bStrong?StrongRunDribbleTurnMinPlayerSpeed:NormalRunDribbleTurnMinPlayerSpeed;
    In.MaxSpeedExclusive343104=bStrong?0.f:FMath::Min(NormalRunDribbleTurnMaxPlayerSpeed,StrongRunDribbleTurnMinPlayerSpeed);
    In.MinAngle=bStrong?StrongRunDribbleTurnMinAngleDegrees:NormalRunDribbleTurnMinAngleDegrees;
    In.HardAngle=bStrong?StrongRunDribbleTurnHardAngleDegrees:NormalRunDribbleTurnHardAngleDegrees;
    In.StartReach=GetHumanFootImpactMaxDistance3432()+FMath::Clamp(PreBrakeTurnExtraReach34310,0.f,80.f);
    In.Reach=FMath::Max(1.f,GetHumanFootImpactMaxDistance3432()-FMath::Max(0.f,HumanDribbleTurnPredictionSafetyMargin));
    In.MinHeight=HumanFootContactMinimumHeight; In.MaxHeight=HumanFootContactMaximumHeight;
    In.RearTolerance=FMath::Max(0.f,HumanDribbleTurnContactRearTolerance);
    In.Lateral=FMath::Max(1.f,HumanDribbleTurnContactMaxLateralOffset); In.bDirectional=bRequireDirectionalDribbleTurnContact;
    const FVector Incoming=In.Move.Velocity.GetSafeNormal2D();
    const FVector Desired=Direction.GetSafeNormal2D();
    In.ReferenceAngle=FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(Incoming,Desired),-1.f,1.f)));
    In.bReferenceRight=FVector::CrossProduct(Incoming,Desired).Z>0.f;
    if (!SoccerLocomotionMovePlanner3431::ValidInput(In.Move)) return Fail(TEXT("LOCOMOTION"));
    if (!SoccerTurnGeometry3421::SampleContactLocal(this,GetMesh(),Montage,Marker,In.Turn.Feet))
        return Fail(TEXT("FOOT_ASSET"));
    if (OutFailure) *OutFailure=TEXT("OK");
    return true;
#else
    return Fail(TEXT("EDITOR_ONLY"));
#endif
}

bool AThirdPersonCppCharacter::CanPrepareTurn343102(const TCHAR** OutFailure)
{
    const auto Fail=[&](const TCHAR* Reason) { if (OutFailure) *OutFailure=Reason; return false; };
#if WITH_EDITOR && WITH_EDITORONLY_DATA
    if (!bUseTurnPreparation343102 || !bUsePreBrakeTurn34310 || !bUseHumanTurnPhysics341 ||
        !bUseHumanKickMontagePhysicalTiming) return Fail(TEXT("DISABLED"));
    if (!bIsAutoPassFollowActive || SoccerControlState!=ESoccerPlayerControlState::ChasingBall ||
        PendingKickMode!=ESoccerPendingKickMode::KickAndFollow || !HasActiveHumanBallClaim()) return Fail(TEXT("ORDER"));
    if (bHumanDribbleRepositioningBehindBall || bHumanDribbleRepositionPreparedTouch ||
        AutoPassRetryUntil34392>=0.f || bAutoPassRetryQueued34392 || bIsControlledReceptionCarrying)
        return Fail(TEXT("RECOVERY"));
    if (HasPendingHumanAerialPass6AO1() || !CanCorrectAutoPassDestination34393()) return Fail(TEXT("CONTEXT"));
    if (!ControlledBall->IsNearGroundForPrediction()) return Fail(TEXT("GROUND"));
    if (!IsAutoPassTouchCooldownReady3433() || GetWorld()->GetTimeSeconds()-LastKickTime<RepossessDelayAfterKick)
        return Fail(TEXT("COOLDOWN"));
    if (PendingKickTarget.ContainsNaN() || GetVelocity().ContainsNaN() || ControlledBall->GetActorLocation().ContainsNaN() ||
        ControlledBall->GetBallPhysicsVelocity().ContainsNaN()) return Fail(TEXT("NONFINITE"));
    if (GetVelocity().Size2D()<StrongRunDribbleTurnMinPlayerSpeed && !IsNormalTurnSpeed343104(GetVelocity().Size2D())) return Fail(TEXT("SPEED"));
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
    if (TurnPreparationStart343102>=0.f && bLogTurnPreparation343102)
        UE_LOG(LogTemp,Display,TEXT("[HumanPrep343102] END id=%u why=%s"),TurnPreparationId343102,Reason);
    TurnPreparationStart343102=TurnPreparationDue343102=-1.f;
    TurnPreparationBall343102.Reset(); TurnPreparationMontage343102.Reset();
    TurnPreparationTarget343102=TurnPreparationCommand343102=FVector::ZeroVector;
    TurnPreparationFraction343102=1.f; TurnPreparationRevision343102=-1;
    TurnPreparationSequence343102=0; TurnPreparationId343102=0;
    TurnPreparationAnchor343103=FVector::ZeroVector;
    TurnPreparationChanges343103=0; TurnPreparationLastChange343103=-1.f;
    bTurnPreparationStrong343104=true;
    // Do not reset Attempted here. The same order must never retry indefinitely.
}

bool AThirdPersonCppCharacter::UpdateTurnPreparation343102()
{
    if (TurnPreparationStart343102<0.f) return false;
#if WITH_EDITOR && WITH_EDITORONLY_DATA
    namespace Prep=SoccerTurnApproachPlanner343101;
    if (!CanPrepareTurn343102() || TurnPreparationBall343102.Get()!=ControlledBall ||
        TurnPreparationRevision343102!=ControlledBall->GetTrajectoryRevision() ||
        TurnPreparationSequence343102!=ChainedAutoPassSequence3439 ||
        FVector::DistSquared2D(TurnPreparationTarget343102,PendingKickTarget)>1.f)
    { CancelTurnPreparation343102(TEXT("CONTEXT")); return false; }
    const float Now=GetWorld()->GetTimeSeconds(), Frame=GetWorld()->GetDeltaSeconds();
    if (!FMath::IsFinite(Frame) || Frame<=0.f || Frame>.08f || Now<TurnPreparationStart343102 ||
        Now-TurnPreparationStart343102>.23f)
    { CancelTurnPreparation343102(TEXT("TIME")); return false; }
    const FVector Direction=(PendingKickTarget-ControlledBall->GetActorLocation()).GetSafeNormal2D();
    float Angle=0.f;
    const bool bStrong=bTurnPreparationStrong343104;
    const float LiveSpeed=GetVelocity().Size2D();
    if (bStrong?LiveSpeed<StrongRunDribbleTurnMinPlayerSpeed:!IsNormalTurnSpeed343104(LiveSpeed))
    { CancelTurnPreparation343102(TEXT("SPEED_FAMILY")); return false; }
    UAnimMontage* Montage=bStrong?SelectStrongRunDribbleTurnMontageForDirection(Direction,Angle):SelectNormalRunDribbleTurnMontageForDirection(Direction,Angle);
    if (!IsValid(Montage) || Montage!=TurnPreparationMontage343102.Get())
    { CancelTurnPreparation343102(TEXT("FAMILY")); return false; }
    bool bMarker=false; float Marker=-1.f;
    const float Hit=ResolveHumanTurnImpactDelay34(Montage,bStrong,bMarker,Marker);
    Prep::FInput In;
    const TCHAR* Failure=TEXT("MARKER");
    if (!bMarker || !BuildTurnApproachInput343102(Montage,Marker,Hit,Direction,In,&Failure,bStrong))
    {
        if (bLogDynamicTurnPreparation343103)
            UE_LOG(LogTemp,Display,TEXT("[HumanPrep343103] SNAP id=%u why=%s"),TurnPreparationId343102,Failure);
        CancelTurnPreparation343102(TEXT("GEOMETRY")); return false;
    }
    const FVector LiveOffset=ControlledBall->GetActorLocation()-GetActorLocation();
    if (FVector::DotProduct(LiveOffset,GetVelocity().GetSafeNormal2D())<0.f ||
        LiveOffset.Size2D()<FMath::Max(12.f,In.Move.CapsuleRadius*.45f))
    { CancelTurnPreparation343102(TEXT("BODY")); return false; }
    const float Remaining=FMath::Max(0.f,TurnPreparationDue343102-Now);
    // Quantize to the next attainable Tick, allowing a small frame rounding
    // error, never extending the original reservation after it was created.
    const bool bDue=Remaining<=.5f*Frame;
    const float Wait=bDue?0.f:FMath::Min(.20f,Frame*FMath::Max(1,FMath::CeilToInt(Remaining/Frame-.5f)));
    TArray<FSoccerBallTrajectorySample> Samples;
    if (!ControlledBall->BuildDiagnosticTrajectory34224(Wait+Hit+In.Turn.Frame,.02f,Samples) || Samples.Num()<2)
    { CancelTurnPreparation343102(TEXT("PATH")); return false; }
    const Prep::FResult R=Prep::Search(In,Samples,&TurnPreparationCommand343102,TurnPreparationFraction343102,Wait);
    const bool bReady=R.Immediate.bValid && R.Immediate.WorstFoot<=FMath::Max(0.f,In.Turn.ContactDistance-2.f);
    if (bDue || (bUseDynamicTurnPreparation343103 && bReady))
    {
        // Exact same montage family and fresh foot/height/reach/direction
        // prediction. No remembered velocity is ever substituted for live speed.
        if (!bReady)
        {
            if (bLogDynamicTurnPreparation343103)
                UE_LOG(LogTemp,Display,TEXT("[HumanPrep343103] FINAL id=%u miss=%.1f"),TurnPreparationId343102,R.BestMiss);
            CancelTurnPreparation343102(TEXT("FINAL_GEOMETRY")); return false;
        }
        if (bLogDynamicTurnPreparation343103)
            UE_LOG(LogTemp,Display,TEXT("[HumanPrep343103] READY id=%u early=%d changes=%d left=%.0f"),
                TurnPreparationId343102,bDue?0:1,TurnPreparationChanges343103,Remaining*1000.f);
        const float Speed=GetVelocity().Size2D(), Rate=R.Immediate.Rate;
        const uint32 PlanId=TurnPreparationId343102;
        if (bLogTurnPreparation343102)
        {
            UE_LOG(LogTemp,Display,TEXT("[HumanPrep343102] COMMIT id=%u turn=%u p=%.0f rate=%.2f"),
                PlanId,HumanTurnId34+1,Speed,Rate);
            UE_LOG(LogTemp,Display,TEXT("[HumanPrep343102] ACTUAL id=%u ms=%.0f foot=%.1f side=%d"),
                PlanId,(Now-TurnPreparationStart343102)*1000.f,R.Immediate.WorstFoot,R.Immediate.Side);
        }
        CommitPreparedTurn343104(bStrong,Direction,Montage,Rate);
        return true;
    }
    Prep::FCandidate Chosen=R.Prepared;
    const bool bCurrentValid=Chosen.bValid && Chosen.WorstFoot<=In.Turn.ContactDistance &&
        FVector::DotProduct(TurnPreparationCommand343102,GetVelocity().GetSafeNormal2D())>=.75f;
    // Search the remaining reservation only. The original due time is immutable.
    // At most two command switches, separated by 40 ms; keep the existing
    // command if it has >=5 cm of contact margin, or improvement is <3 cm.
    if (bUseDynamicTurnPreparation343103 && (!bCurrentValid || Chosen.WorstFoot>In.Turn.ContactDistance-5.f) &&
        TurnPreparationChanges343103<2 &&
        (TurnPreparationLastChange343103<0.f || Now-TurnPreparationLastChange343103>=.04f))
    {
        const Prep::FReplan343103 Alt=Prep::SearchRemaining343103(In,Samples,TurnPreparationAnchor343103,
            TurnPreparationCommand343102,TurnPreparationFraction343102,Wait);
        if (bLogDynamicTurnPreparation343103)
            UE_LOG(LogTemp,Display,TEXT("[HumanPrep343103] SEARCH id=%u n=%d ok=%d old=%.1f new=%.1f"),
                TurnPreparationId343102,Alt.Commands,Alt.Viable,bCurrentValid?Chosen.WorstFoot:-1.f,Alt.Best.WorstFoot);
        if (bLogDynamicTurnPreparation343103 && !Alt.Best.bValid && !bCurrentValid)
        {
            using E=Prep::EReject;
            UE_LOG(LogTemp,Display,TEXT("[HumanPrep343103] ALT id=%u path=%d body=%d speed=%d"),TurnPreparationId343102,
                Alt.Rejected[int32(E::Path)],Alt.Rejected[int32(E::Body)],Alt.Rejected[int32(E::Speed)]);
            UE_LOG(LogTemp,Display,TEXT("[HumanPrep343103] ALT id=%u reach=%d dir=%d foot=%d"),TurnPreparationId343102,
                Alt.Rejected[int32(E::Reach)],Alt.Rejected[int32(E::Direction)],Alt.Rejected[int32(E::Foot)]);
            UE_LOG(LogTemp,Display,TEXT("[HumanPrep343103] ALT id=%u family=%d start=%d h=%d t=%d"),TurnPreparationId343102,
                Alt.Rejected[int32(E::Family)],Alt.Rejected[int32(E::Start)],Alt.Rejected[int32(E::Height)],Alt.Rejected[int32(E::Time)]);
        }
        if (Alt.Best.bValid && (!bCurrentValid || Alt.Best.WorstFoot+3.f<=Chosen.WorstFoot))
        {
            Chosen=Alt.Best;
            TurnPreparationCommand343102=Chosen.Command;
            TurnPreparationFraction343102=Chosen.Fraction;
            ++TurnPreparationChanges343103; TurnPreparationLastChange343103=Now;
            if (bLogDynamicTurnPreparation343103)
                UE_LOG(LogTemp,Display,TEXT("[HumanPrep343103] SWITCH id=%u n=%d yaw=%.0f frac=%.2f"),
                    TurnPreparationId343102,TurnPreparationChanges343103,Chosen.Offset,Chosen.Fraction);
        }
    }
    if (!Chosen.bValid || Chosen.WorstFoot>In.Turn.ContactDistance)
    {
        if (bLogDynamicTurnPreparation343103)
        {
            using E=Prep::EReject;
            UE_LOG(LogTemp,Display,TEXT("[HumanPrep343103] MISS id=%u left=%.0f changes=%d"),TurnPreparationId343102,Remaining*1000.f,TurnPreparationChanges343103);
            UE_LOG(LogTemp,Display,TEXT("[HumanPrep343103] REJ id=%u path=%d body=%d p=%d fam=%d start=%d"),TurnPreparationId343102,
                R.Rejected[int32(E::Path)],R.Rejected[int32(E::Body)],R.Rejected[int32(E::Speed)],R.Rejected[int32(E::Family)],R.Rejected[int32(E::Start)]);
            UE_LOG(LogTemp,Display,TEXT("[HumanPrep343103] REJ id=%u reach=%d dir=%d foot=%d h=%d t=%d"),TurnPreparationId343102,
                R.Rejected[int32(E::Reach)],R.Rejected[int32(E::Direction)],R.Rejected[int32(E::Foot)],R.Rejected[int32(E::Height)],R.Rejected[int32(E::Time)]);
        }
        CancelTurnPreparation343102(TEXT("REPLAN")); return false;
    }
    const FVector Command=TurnPreparationCommand343102;
    // Reject a direction that would now chase through the ball or reverse the run.
    if (Command.IsNearlyZero() || FVector::DotProduct(Command,GetVelocity().GetSafeNormal2D())<.75f)
    { CancelTurnPreparation343102(TEXT("DIRECTION")); return false; }
    if (bLogTurnPreparation343102)
        UE_LOG(LogTemp,Display,TEXT("[HumanPrep343102] STEP id=%u left=%.0f p=%.0f foot=%.1f"),
            TurnPreparationId343102,Remaining*1000.f,GetVelocity().Size2D(),Chosen.WorstFoot);
    // Own this frame's locomotion, not the ball or character velocity. The
    // normal CharacterMovement collision and acceleration still apply.
    AddMovementInput(Command,TurnPreparationFraction343102);
    if (!GetCharacterMovement()->bOrientRotationToMovement)
    {
        const float Yaw=GetActorRotation().Yaw;
        const float MaxYaw=FMath::Clamp(GetCharacterMovement()->RotationRate.Yaw,0.f,540.f)*Frame;
        SetActorRotation(FRotator(0.f,Yaw+FMath::Clamp(FMath::FindDeltaAngleDegrees(Yaw,Command.Rotation().Yaw),-MaxYaw,MaxYaw),0.f));
    }
    return true;
#else
    CancelTurnPreparation343102(TEXT("EDITOR_ONLY")); return false;
#endif
}

// Diagnostic search remains available independently of active preparation.
bool AThirdPersonCppCharacter::DiagnoseTurnApproach343101(UAnimMontage* Montage, float Marker,
    float AuthoredHit, const FVector& Direction, const TCHAR* Route, bool bStrong)
{
    const TCHAR* ArmFailure=TEXT("ATTEMPTED");
    bool bMayArm=false;
    if (!bTurnPreparationAttempted343102 && TurnPreparationStart343102<0.f && CanPrepareTurn343102(&ArmFailure))
    {
        bMayArm=ControlledBall->GetBallPhysicsVelocity().Size2D()>=150.f;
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
        if (bLogDynamicTurnPreparation343103) UE_LOG(LogTemp,Display,TEXT("[HumanPrep343103] SNAP id=%u why=%s"),Id,SnapshotFailure);
        if (bLogTurnApproach343101) UE_LOG(LogTemp,Display,TEXT("[HumanPrep343101] SKIP id=%u why=SNAPSHOT"),Id);
        return false;
    }
    TArray<FSoccerBallTrajectorySample> Samples;
    if (!ControlledBall->BuildDiagnosticTrajectory34224(.20f+AuthoredHit+In.Turn.Frame,.02f,Samples) || Samples.Num()<2)
    {
        if (bLogTurnApproach343101) UE_LOG(LogTemp,Display,TEXT("[HumanPrep343101] SKIP id=%u why=PATH"),Id); return false;
    }
    const Prep::FResult R=Prep::Search(In,Samples);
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
    // Standard Run has no old immediate target-turn path. Require the full
    // foot prediction plus the same 2 cm safety margin as a prepared start.
    if (!bStrong && bMayArm && R.Immediate.bValid && R.Immediate.WorstFoot<=FMath::Max(0.f,In.Turn.ContactDistance-2.f))
    {
        bTurnPreparationAttempted343102=true;
        CommitPreparedTurn343104(false,Direction,Montage,R.Immediate.Rate);
        return true;
    }
    if (!bMayArm || !R.Executable.bValid || (bStrong && R.Immediate.bValid))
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
    bTurnPreparationAttempted343102=true;
    bTurnPreparationStrong343104=bStrong;
    TurnPreparationStart343102=Now; TurnPreparationDue343102=Now+C.Wait;
    TurnPreparationBall343102=ControlledBall; TurnPreparationMontage343102=Montage;
    TurnPreparationRevision343102=ControlledBall->GetTrajectoryRevision();
    TurnPreparationSequence343102=ChainedAutoPassSequence3439;
    TurnPreparationTarget343102=PendingKickTarget; TurnPreparationCommand343102=C.Command;
    TurnPreparationFraction343102=C.Fraction; TurnPreparationId343102=Id;
    TurnPreparationAnchor343103=In.Move.Velocity.GetSafeNormal2D();
    TurnPreparationChanges343103=0; TurnPreparationLastChange343103=-1.f;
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

bool AThirdPersonCppCharacter::IsNormalTurnSpeed343104(float Speed) const
{
    return bUseNormalRunAutoPassTurn343104 && FMath::IsFinite(Speed) &&
        Speed>=NormalRunDribbleTurnMinPlayerSpeed &&
        Speed<FMath::Min(NormalRunDribbleTurnMaxPlayerSpeed,StrongRunDribbleTurnMinPlayerSpeed);
}

bool AThirdPersonCppCharacter::TryPlanNormalAutoPass343104(const TCHAR* Route)
{
#if WITH_EDITOR && WITH_EDITORONLY_DATA
    if (!IsNormalTurnSpeed343104(GetVelocity().Size2D()) || bTurnPreparationAttempted343102 ||
        TurnPreparationStart343102>=0.f || !CanPrepareTurn343102() ||
        ControlledBall->GetBallPhysicsVelocity().Size2D()<150.f) return false;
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
	if (Speed < StrongRunDribbleTurnMinPlayerSpeed)
	{
		if (bLogPreBrakeTurn34310 && !bPreBrakeLateLogged34310 &&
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
		const float Brake = SoccerTurnPhysics341::BrakeDuration(StrongRunDribbleTurnZeroSpeedTime, Hit);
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
				SoccerTurnPhysics341::BrakeDistance(Speed, Time, Brake, true);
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
	// Keep the original order in the active montage until its normal finish.
	// No extra impact timer, no touch registration, no forced possession.
	bAutoPassRetryQueued34392 = true;
	AutoPassRetryBall34392 = ControlledBall;
	if (bLogChainedAutoPass3439)
		UE_LOG(LogTemp, Display, TEXT("[HumanChain34392] QUEUE why=%s d=%.0f"), Reason,
			FVector::Dist2D(GetActorLocation(), ControlledBall->GetActorLocation()));
	return true;
}

void AThirdPersonCppCharacter::EndAutoPassRecovery34392(const TCHAR* Reason, bool bCollect)
{
	const bool bCanCollect = bCollect && CanRecoverAutoPass34392();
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
	const FVector Direction = (Target - ControlledBall->GetActorLocation()).GetSafeNormal2D();
	if (Direction.IsNearlyZero() || FVector::Dist2D(Target, ControlledBall->GetActorLocation()) < 10.f)
	{
		EndAutoPassRecovery34392(TEXT("TARGET_CLOSE"), true);
		return true;
	}
	const float Now = GetWorld()->GetTimeSeconds();
	if (AutoPassRetryUntil34392 < 0.f)
	{
		AutoPassRetryUntil34392 = Now + 1.6f;
		AutoPassRetryCount34392 = 0;
	}
	if (AutoPassRetryCount34392 >= 2 || Now >= AutoPassRetryUntil34392)
	{
		EndAutoPassRecovery34392(TEXT("LIMIT"), true);
		return true;
	}
	++AutoPassRetryCount34392;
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
	CancelTurnPreparation343102(TEXT("CLEAR"));
	bTurnPreparationAttempted343102=false;
	if (bIsAutoPassFollowActive && bLogChainedAutoPass3439 && GetWorld())
		UE_LOG(LogTemp, Display, TEXT("[HumanChain3439] CLEAR id=%u t=%.3f"), ChainedAutoPassSequence3439, GetWorld()->GetTimeSeconds());
	if (bUseAutoPassDestination34393 && bIsAutoPassFollowActive && bLogChainedAutoPass3439 && IsValid(ControlledBall))
		UE_LOG(LogTemp, Display, TEXT("[HumanDest34393] CLEAR id=%u d=%.0f n=%d"), ChainedAutoPassSequence3439,
			FVector::Dist2D(ControlledBall->GetActorLocation(), AutoPassTargetLocation), DestinationCorrectionCount34393);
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
	CancelTurnPreparation343102(TEXT("NEW_FOLLOW"));
	bTurnPreparationAttempted343102=false;
	const bool bSameRecovery34393 = bUseAutoPassDestination34393 && AutoPassRetryUntil34392 >= 0.f &&
		bIsAutoPassFollowActive && DestinationBall34393.Get() == ControlledBall &&
		FVector::Dist2D(TargetLocation, AutoPassTargetLocation) <= 1.f;
	if (!bSameRecovery34393) ResetAutoPassDestination34393();
	NextDestinationForecast34393 = -1.f;
	DestinationContactWait34393 = -1.f;
	bDestinationNeedsCorrection34393 = false;
	CancelReceptionCarryForAction34392(TEXT("NEW_FOLLOW"));
	ResetAutoPassRecovery34392(TEXT("KICK_OK"));
	ResetChainedAutoPass3439();
	++ChainedAutoPassSequence3439;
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
			DestinationBestDistance34393 = Remaining34393;
			DestinationProgressTime34393 = GetWorld()->GetTimeSeconds();
		}
		if (bLogChainedAutoPass3439)
		{
			UE_LOG(LogTemp, Display, TEXT("[HumanDest34393] START id=%u x=%.0f y=%.0f d=%.0f"),
				ChainedAutoPassSequence3439, AutoPassTargetLocation.X, AutoPassTargetLocation.Y, Remaining34393);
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

namespace
{
	// A ground/playable sample near the mark is useful only if the player
	// can plausibly get there, or the ball will remain there at rest.
	// This is a conservative speed-cap reach estimate, not an impact grant.
	struct FDestinationPreview34393
	{
		float Best = TNumericLimits<float>::Max();
		float End = TNumericLimits<float>::Max();
		bool bArrival = false;
		bool bComplete = false;
	};

	FDestinationPreview34393 EvaluateDestination34393(const TArray<FSoccerBallTrajectorySample>& Samples,
		const FVector& Target, const FVector& Player, float Cap, float Reach, float Arrival,
		float GroundZ, float MinHeight, float MaxHeight, float StopSpeed)
	{
		FDestinationPreview34393 Result;
		for (const FSoccerBallTrajectorySample& Sample : Samples)
		{
			if (Sample.Location.ContainsNaN() || Sample.Velocity.ContainsNaN() || !FMath::IsFinite(Sample.TimeFromNow)) break;
			const float Distance = FVector::Dist2D(Sample.Location, Target);
			Result.End = Distance;
			const float Height = Sample.Location.Z - GroundZ;
			const bool bPlayable = Height >= MinHeight && Height <= MaxHeight;
			const bool bStopped = Sample.bBallStopped || (Sample.bNearGround &&
				Sample.Velocity.Size2D() <= StopSpeed && FMath::Abs(Sample.Velocity.Z) <= 60.f);
			const bool bReachable = FVector::Dist2D(Player, Sample.Location) <= Reach + Cap * FMath::Max(0.f, Sample.TimeFromNow);
			if (bPlayable && (bReachable || bStopped))
			{
				Result.Best = FMath::Min(Result.Best, Distance);
				if (Distance <= Arrival) Result.bArrival = true;
			}
			if (Sample.bBallStopped || Sample.bTrajectoryTerminated)
			{
				Result.bComplete = true;
				break;
			}
		}
		return Result;
	}

	bool DestinationNeedsCorrection34393(bool bValid, const FDestinationPreview34393& Preview,
		bool bSlowGround, bool bToward, float Distance)
	{
		if (!bValid) return bSlowGround;
		if (Preview.bArrival) return false;
		const bool bStillAdvancing = !Preview.bComplete && bToward && Preview.End < Distance - 50.f;
		return !bStillAdvancing || bSlowGround;
	}

	// A rolling correction tries the entire remaining distance, never a fixed
	// dribble increment. The normal target kick remains a second candidate.
	float DestinationRollingInput34393(float Distance, float Damping, float Scale, float StopSpeed, float Cap)
	{
		if (!FMath::IsFinite(Distance) || !FMath::IsFinite(Damping) || !FMath::IsFinite(Scale) ||
			!FMath::IsFinite(Cap) || Distance <= 0.f || Damping <= 0.f || Scale <= .01f || Cap <= 0.f) return 0.f;
		return FMath::Clamp((Distance * Damping + FMath::Max(0.f, StopSpeed)) / Scale, 0.f, Cap);
	}
}

void AThirdPersonCppCharacter::ResetAutoPassDestination34393()
{
	DestinationBall34393.Reset();
	NextDestinationForecast34393 = NextDestinationCorrection34393 = -1.f;
	DestinationRevision34393 = -1;
	bDestinationNeedsCorrection34393 = false;
	DestinationBestDistance34393 = DestinationProgressTime34393 = DestinationContactWait34393 = -1.f;
	DestinationCorrectionCount34393 = 0;
}

bool AThirdPersonCppCharacter::UpdateAutoPassDestination34393()
{
	if (!GetWorld() || !IsValid(ControlledBall) || !IsHumanBallActionAllowedNow() ||
		IsTackleActive() || IsTackleFallReactionActive() ||
		(DestinationProgressTime34393 >= 0.f && DestinationBall34393.Get() != ControlledBall) ||
		(IsValid(MatchManager) && (MatchManager->GetSoccerBall() != ControlledBall ||
		 (IsValid(MatchManager->GetPossessingCharacter()) && MatchManager->GetPossessingCharacter() != this))))
	{
		if (bLogChainedAutoPass3439) UE_LOG(LogTemp, Display, TEXT("[HumanDest34393] ABORT id=%u why=CONTEXT"), ChainedAutoPassSequence3439);
		EnterManualControl();
		return false;
	}
	const float Now = GetWorld()->GetTimeSeconds();
	const FVector BallLocation = ControlledBall->GetActorLocation();
	const float Distance = FVector::Dist2D(BallLocation, AutoPassTargetLocation);
	const float Arrival = FMath::Max(10.f, AutoPassTargetArrivalRadius);
	const FVector BallVelocity = ControlledBall->GetBallPhysicsVelocity();
	const float Speed = BallVelocity.Size2D();
	if (DestinationProgressTime34393 < 0.f)
	{
		DestinationBall34393 = ControlledBall;
		DestinationProgressTime34393 = Now;
		DestinationBestDistance34393 = Distance;
	}
	if (Distance <= DestinationBestDistance34393 - 50.f)
	{
		DestinationBestDistance34393 = Distance;
		DestinationProgressTime34393 = Now;
	}
	// A swept crossing at high speed is not a successful collection. Reopen
	// the intention if the ball leaves the destination zone again.
	const bool bWasFinished = bAutoPassRedirectFinished;
	bAutoPassRedirectFinished = Distance <= Arrival;
	LastAutoPassBallLocation = BallLocation;
	if (bAutoPassRedirectFinished)
	{
		bDestinationNeedsCorrection34393 = false;
		DestinationContactWait34393 = -1.f;
		DestinationProgressTime34393 = Now;
		NextDestinationForecast34393 = -1.f;
		if (!bWasFinished && bLogChainedAutoPass3439)
			UE_LOG(LogTemp, Display, TEXT("[HumanDest34393] ZONE id=%u d=%.0f b=%.0f"), ChainedAutoPassSequence3439, Distance, Speed);
		return true;
	}
	if (bWasFinished)
	{
		DestinationBestDistance34393 = Distance;
		DestinationProgressTime34393 = Now;
		if (bLogChainedAutoPass3439)
			UE_LOG(LogTemp, Display, TEXT("[HumanDest34393] EXIT_ZONE id=%u d=%.0f"), ChainedAutoPassSequence3439, Distance);
	}

	const int32 Revision = ControlledBall->GetTrajectoryRevision();
	const bool bNearCorrection34393 = FVector::Dist2D(GetActorLocation(), BallLocation) <= 350.f;
	if (NextDestinationForecast34393 < 0.f || bWasFinished ||
		(bNearCorrection34393 && (Now >= NextDestinationForecast34393 || Revision != DestinationRevision34393)))
	{
		NextDestinationForecast34393 = Now + (bNearCorrection34393 ? .18f : .08f);
		DestinationRevision34393 = Revision;
		TArray<FSoccerBallTrajectorySample> Samples;
		const UCharacterMovementComponent* Movement = GetCharacterMovement();
		const UCapsuleComponent* Capsule = GetCapsuleComponent();
		const bool bValid = Movement && Capsule && ControlledBall->BuildPredictedTrajectory(4.f, .08f, Samples) && Samples.Num() > 1;
		FDestinationPreview34393 Preview;
		if (bValid)
			Preview = EvaluateDestination34393(Samples, AutoPassTargetLocation, GetActorLocation(),
				FMath::Max(1.f, Movement->GetMaxSpeed()), GetHumanFootImpactMaxDistance3432(), Arrival,
				GetActorLocation().Z - Capsule->GetScaledCapsuleHalfHeight(), HumanFootContactMinimumHeight,
				HumanFootContactMaximumHeight, AutoPassLooseBallCollectSpeed);
		// Unknown moving trajectories are not a reason to hit again. A slow
		// grounded ball far from the mark is sufficient evidence of a short kick.
		const bool bSlowGround = ControlledBall->IsNearGroundForPrediction() && Speed <= AutoPassLooseBallCollectSpeed;
		const bool bToward = FVector::DotProduct(BallVelocity, (AutoPassTargetLocation - BallLocation).GetSafeNormal2D()) > 0.f;
		bDestinationNeedsCorrection34393 = DestinationNeedsCorrection34393(bValid, Preview, bSlowGround, bToward, Distance);
		if (!bDestinationNeedsCorrection34393) DestinationContactWait34393 = -1.f;
		if (bLogChainedAutoPass3439)
		{
			UE_LOG(LogTemp, Display, TEXT("[HumanDest34393] FORE id=%u d=%.0f best=%.0f end=%.0f"), ChainedAutoPassSequence3439,
				Distance, Preview.Best < TNumericLimits<float>::Max() ? Preview.Best : -1.f,
				Preview.End < TNumericLimits<float>::Max() ? Preview.End : -1.f);
			UE_LOG(LogTemp, Display, TEXT("[HumanDest34393] DEC id=%u ok=%d need=%d valid=%d stop=%d"), ChainedAutoPassSequence3439,
				Preview.bArrival?1:0, bDestinationNeedsCorrection34393?1:0, bValid?1:0, Preview.bComplete?1:0);
		}
	}
	// Real lack of progress, not a fixed total lifetime. Keep going while
	// meaningful progress is made; do not loop forever at an obstruction.
	if (Now - DestinationProgressTime34393 >= 4.f && Speed < 220.f &&
		FVector::Dist2D(GetActorLocation(), BallLocation) <= 350.f && !IsAerialActionQueuedOrPlaying())
	{
		EndAutoPassRecovery34392(TEXT("DEST_STALL"), true);
		return false;
	}
	return true;
}

bool AThirdPersonCppCharacter::TryCorrectAutoPassDestination34393(float DistanceToBall)
{
	if (!bDestinationNeedsCorrection34393 || !GetWorld() || !IsValid(ControlledBall) ||
		!IsAutoPassTouchCooldownReady3433() || !CanCorrectAutoPassDestination34393())
	{
		DestinationContactWait34393 = -1.f;
		return false;
	}
	const float Now = GetWorld()->GetTimeSeconds();
	const float Remaining = FVector::Dist2D(ControlledBall->GetActorLocation(), AutoPassTargetLocation);
	const float Arrival = FMath::Max(10.f, AutoPassTargetArrivalRadius);
	if (Remaining <= Arrival || DistanceToBall > AutoPassRedirectDistance) { DestinationContactWait34393 = -1.f; return false; }
	const bool bContact = IsBallWithinHumanFootPhysicalContact(ControlledBall) &&
		CheckHumanFootGeometry3433(TEXT("AUTO_REDIRECT"), bRequireAutoPassRedirectGeometry3433);
	if (!bContact)
	{
		if (GetVelocity().Size2D() < 220.f && ControlledBall->GetBallPhysicsVelocity().Size2D() < 220.f)
		{
			if (DestinationContactWait34393 < 0.f) DestinationContactWait34393 = Now;
			if (Now - DestinationContactWait34393 >= .30f)
			{
				DestinationContactWait34393 = -1.f;
				BeginAutoPassRecovery34392(AutoPassTargetLocation, TEXT("DEST_GEOM"));
			}
		}
		else DestinationContactWait34393 = -1.f;
		return false;
	}
	DestinationContactWait34393 = -1.f;
	if (Now < NextDestinationCorrection34393) return false;
	NextDestinationCorrection34393 = Now + .18f;
	const FVector BallLocation = ControlledBall->GetActorLocation();
	const FVector Intended = AutoPassTargetLocation;
	const FVector Direction = (Intended - BallLocation).GetSafeNormal2D();
	const UCharacterMovementComponent* Movement = GetCharacterMovement();
	const UCapsuleComponent* Capsule = GetCapsuleComponent();
	if (Direction.IsNearlyZero() || !Movement || !Capsule) return false;
	const float Cap = FMath::Max(1.f, Movement->GetMaxSpeed());
	const float Reach = GetHumanFootImpactMaxDistance3432();
	const float GroundZ = GetActorLocation().Z - Capsule->GetScaledCapsuleHalfHeight();
	const float RawTargetInput = FMath::Max(100.f, TargetKickHorizontalSpeed);
	// Compare actual ball-model previews of the two intended kicks. Choose
	// the best approach to the mark, not the largest initial velocity.
	TArray<FSoccerBallTrajectorySample> Samples;
	const auto Evaluate = [&](const TArray<FSoccerBallTrajectorySample>& Path)
	{
		return EvaluateDestination34393(Path, Intended, GetActorLocation(), Cap, Reach, Arrival,
			GroundZ, HumanFootContactMinimumHeight, HumanFootContactMaximumHeight, AutoPassLooseBallCollectSpeed);
	};
	FDestinationPreview34393 TargetPreview, RollingPreview;
	if (ControlledBall->BuildPredictedTargetKickTrajectory(Intended, RawTargetInput, TargetKickMinTravelTime,
		TargetKickMaxTravelTime, false, 4.f, .08f, Samples)) TargetPreview = Evaluate(Samples);
	float Scale = 0.f, Damping = 0.f;
	float RollingInput = 0.f;
	if (ControlledBall->GetRollingDribbleModel34391(Scale, Damping))
	{
		RollingInput = DestinationRollingInput34393(Remaining, Damping, Scale, ControlledBall->GetRollingStopSpeed34393(), RawTargetInput);
		if (RollingInput > 0.f && ControlledBall->BuildPredictedRollingAutoPass34393(Direction, RollingInput, 4.f, .08f, Samples))
			RollingPreview = Evaluate(Samples);
	}
	const bool bRolling = RollingPreview.Best < TNumericLimits<float>::Max() &&
		((RollingPreview.bArrival && !TargetPreview.bArrival) ||
		 (RollingPreview.bArrival == TargetPreview.bArrival && RollingPreview.Best + 10.f < TargetPreview.Best));
	const FDestinationPreview34393& Chosen = bRolling ? RollingPreview : TargetPreview;
	if (bLogChainedAutoPass3439)
		UE_LOG(LogTemp, Display, TEXT("[HumanDest34393] CAND id=%u d=%.0f roll=%.0f kick=%.0f"), ChainedAutoPassSequence3439,
			Remaining, RollingPreview.Best < TNumericLimits<float>::Max() ? RollingPreview.Best : -1.f,
			TargetPreview.Best < TNumericLimits<float>::Max() ? TargetPreview.Best : -1.f);
	if (Chosen.Best >= Remaining - 10.f && !Chosen.bArrival)
	{
		if (bLogChainedAutoPass3439) UE_LOG(LogTemp, Display, TEXT("[HumanDest34393] WAIT id=%u why=NO_PROGRESS"), ChainedAutoPassSequence3439);
		if (GetVelocity().Size2D() < 220.f && ControlledBall->GetBallPhysicsVelocity().Size2D() < 220.f)
			BeginAutoPassRecovery34392(Intended, TEXT("DEST_NO_PATH"));
		return false;
	}
	// The intention stays fixed. Apply the existing profile error once to the
	// actual kick, and let the next real trajectory determine if it succeeded.
	const FVector Executed = GetProfileAdjustedAutoPassTarget(BallLocation, Intended);
	const float Input = GetProfileAdjustedDribbleTouchSpeed(bRolling ? RollingInput : RawTargetInput, true);
	const FVector ActualDirection = (Executed - BallLocation).GetSafeNormal2D();
	const bool bBlocked = Executed.ContainsNaN() || ActualDirection.IsNearlyZero() ||
		FVector::Dist2D(Executed, BallLocation) < 10.f || Input <= 0.f || !FMath::IsFinite(Input) ||
		(bRolling ? ControlledBall->WouldDribbleTouchCrossOwnBody341(this, ActualDirection, Input, 0.f)
			: ControlledBall->WouldTargetKickCrossOwnBody22(this, Executed, Input, TargetKickMinTravelTime, TargetKickMaxTravelTime));
	if (bBlocked)
	{
		if (bLogChainedAutoPass3439) UE_LOG(LogTemp, Display, TEXT("[HumanDest34393] WAIT id=%u why=SELF_PATH"), ChainedAutoPassSequence3439);
		BeginAutoPassRecovery34392(Intended, TEXT("DEST_SELF_PATH"));
		return false;
	}
	if (!TryRegisterHumanKickTouchForRules())
	{
		EndAutoPassRecovery34392(TEXT("DEST_RULE"), false);
		return false;
	}
	ASoccerRondoGameMode::Report(this, ControlledBall, ERondoContact::Dribble, BallLocation);
	{
		const FSoccerHumanKickScope34222 Scope34393(this, ControlledBall, TEXT("AUTO"), TEXT("AUTO_REDIRECT"),
			GetHumanFootImpactMaxDistance3432(), SelectedMovementSpeed);
		if (bRolling) ControlledBall->DribbleTouch(ActualDirection, Input, 0.f);
		else ControlledBall->KickToTarget(Executed, Input, TargetKickMinTravelTime, TargetKickMaxTravelTime);
	}
	LastAutoPassRedirectTime = Now;
	LastKickTime = Now;
	NextDestinationForecast34393 = -1.f;
	bDestinationNeedsCorrection34393 = false;
	++DestinationCorrectionCount34393;
	if (bLogHumanFootGeometry3433)
		UE_LOG(LogTemp, Display, TEXT("[HumanFoot3433] REDIRECT t=%.3f d=%.1f"), Now, DistanceToBall);
	if (bLogChainedAutoPass3439)
		UE_LOG(LogTemp, Display, TEXT("[HumanDest34393] KICK id=%u n=%d roll=%d d=%.0f v=%.0f"), ChainedAutoPassSequence3439,
			DestinationCorrectionCount34393, bRolling?1:0, Remaining, ControlledBall->GetBallPhysicsVelocity().Size2D());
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
		UE_LOG(LogTemp, Display, TEXT("[HumanDest34393] ARRIVE id=%u d=%.0f"), ChainedAutoPassSequence3439, CollectedDistance34393);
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
	float L = -1.f, R = -1.f;
	int32 AgeL = -1, AgeR = -1;
	if (IsValid(LocomotionContact34223))
	{
		LocomotionContact34223->ReadLiveFootDistances3433(ControlledBall, L, R);
		LocomotionContact34223->ReadWindowEvidence34223(AgeL, AgeR);
	}
	const float Limit = IsValid(ControlledBall) ? ControlledBall->GetBallRadiusCm() +
		FMath::Clamp(HumanFootSegmentTolerance3433, 0.f, 15.f) : 0.f;
	const bool bNearL = L >= 0.f && L <= Limit && Limit > 0.f;
	const bool bNearR = R >= 0.f && R <= Limit && Limit > 0.f;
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


	FVector CurrentVelocity = GetVelocity();
	CurrentVelocity.Z = 0.0f;

	ControlledReceptionCarryDirection = CurrentVelocity.GetSafeNormal();

	if (ControlledReceptionCarryDirection.IsNearlyZero())
	{
		ControlledReceptionCarryDirection = GetActorForwardVector();
		ControlledReceptionCarryDirection.Z = 0.0f;
		ControlledReceptionCarryDirection =
			ControlledReceptionCarryDirection.GetSafeNormal();
	}

	ControlledReceptionCarryDuration = FMath::Max(0.0f, CarryDuration);

	if (
		!ControlledReceptionCarryDirection.IsNearlyZero() &&
		ControlledReceptionCarryDuration > KINDA_SMALL_NUMBER
	)
	{
		const float CurrentSpeed = GetVelocity().Size2D();

		ControlledReceptionCarryStartSpeed = FMath::Max(
			CurrentSpeed * FMath::Max(0.0f, CarryStartSpeedMultiplier),
			FMath::Max(0.0f, CarryMinSpeed)
		);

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

	const float Alpha = FMath::Clamp(
		(CurrentTime - ControlledReceptionCarryStartTime) /
			ControlledReceptionCarryDuration,
		0.0f,
		1.0f
	);

	const float SmoothAlpha = FMath::InterpEaseOut(
		0.0f,
		1.0f,
		Alpha,
		2.0f
	);

	const float CurrentCarrySpeed = FMath::Lerp(
		ControlledReceptionCarryStartSpeed,
		0.0f,
		SmoothAlpha
	);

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

	const FVector IntendedRight = FVector::CrossProduct(
		FVector::UpVector,
		SafeDirection
	).GetSafeNormal();
	const FVector PlayerFromBall = GetActorLocation() - BallLocation;
	const float PlayerLateralFromBall = FVector::DotProduct(
		PlayerFromBall,
		IntendedRight
	);

	bHumanDribbleRepositionPreparedTouch = false;
	HumanDribbleRepositionPreparedDirection = FVector::ZeroVector;
	bHumanDribbleRepositioningBehindBall = true;
	HumanDribbleRepositionDirection = SafeDirection;

	if (FMath::Abs(PlayerLateralFromBall) > 2.0f)
	{
		HumanDribbleRepositionSideSign =
			PlayerLateralFromBall > 0.0f ? 1.0f : -1.0f;
	}
	else
	{
		FVector ActorRight = GetActorRightVector();
		ActorRight.Z = 0.0f;
		ActorRight = ActorRight.GetSafeNormal();
		HumanDribbleRepositionSideSign =
			FVector::DotProduct(ActorRight, IntendedRight) >= 0.0f
			? 1.0f
			: -1.0f;
	}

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

	FVector SetupDirection = HumanDribbleRepositionDirection;
	SetupDirection.Z = 0.0f;
	SetupDirection = SetupDirection.GetSafeNormal();

	if (SetupDirection.IsNearlyZero())
	{
		ClearHumanDribbleRepositionState();
		return false;
	}

	const FVector SetupRight = FVector::CrossProduct(
		FVector::UpVector,
		SetupDirection
	).GetSafeNormal();
	const float SetupAcceptance = FMath::Max(
		1.0f,
		HumanDribbleRepositionSetupAcceptanceRadius
	);
	const float MaximumSetupRadius = FMath::Max(
		1.0f,
		MaximumControlDistance - SetupAcceptance
	);
	const float BehindDistance = FMath::Clamp(
		HumanDribbleRepositionBehindDistance,
		1.0f,
		MaximumSetupRadius
	);
	const float MaximumSideClearance = FMath::Sqrt(FMath::Max(
		1.0f,
		FMath::Square(MaximumSetupRadius) - FMath::Square(BehindDistance)
	));
	const float SideClearance = FMath::Clamp(
		HumanDribbleRepositionSideClearance,
		1.0f,
		MaximumSideClearance
	);

	FVector ToBall = BallLocation - GetActorLocation();
	ToBall.Z = 0.0f;
	const FVector PlayerFromBall = GetActorLocation() - BallLocation;
	const float PlayerLateralFromBall = FVector::DotProduct(
		PlayerFromBall,
		SetupRight
	);
	const float BallForwardDistance = FVector::DotProduct(
		ToBall,
		SetupDirection
	);
	const bool bIsDeepEnoughBehindBall =
		BallForwardDistance >= BehindDistance - SetupAcceptance;
	const bool bIsCenteredBehindBall =
		FMath::Abs(PlayerLateralFromBall) <= SetupAcceptance;

	if (bIsDeepEnoughBehindBall && bIsCenteredBehindBall)
	{
		ClearHumanDribbleRepositionState();
		bHumanDribbleRepositionPreparedTouch = true;
		HumanDribbleRepositionPreparedDirection = SetupDirection;
		LogHumanPossessionDebugEvent(
			TEXT("REPOSITION_READY"),
			TEXT("HumanReachedBehindBallSetup"),
			SetupDirection
		);
		return false;
	}

	const float SafeSideSign =
		HumanDribbleRepositionSideSign >= 0.0f ? 1.0f : -1.0f;
	const bool bNeedsLateralClearance =
		!bIsDeepEnoughBehindBall &&
		FMath::Abs(PlayerLateralFromBall) < SideClearance;

	FVector RepositionTarget = GetActorLocation();
	FVector RepositionMoveDirection = FVector::ZeroVector;

	if (bNeedsLateralClearance)
	{
		RepositionMoveDirection = SetupRight * SafeSideSign;
		RepositionTarget += RepositionMoveDirection * SideClearance;
	}
	else
	{
		RepositionTarget = BallLocation - SetupDirection * BehindDistance;
		RepositionTarget.Z = GetActorLocation().Z;

		if (!bIsDeepEnoughBehindBall)
		{
			RepositionTarget += SetupRight * SafeSideSign * SideClearance;
		}

		RepositionMoveDirection = RepositionTarget - GetActorLocation();
		RepositionMoveDirection.Z = 0.0f;
		RepositionMoveDirection = RepositionMoveDirection.GetSafeNormal();
	}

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
    if (!IsBallWithinHumanFootPhysicalContact(Ball)) return false;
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
    return bOriginal || bFoot;
}

void AThirdPersonCppCharacter::MarkHumanTurnSucceeded341()
{
    if (!bHumanTurnPhysicsActive341) return;
    bHumanTurnContactSucceeded341 = true;
    HumanTurnHitElapsed341 = FMath::Max(0.f, GetWorld()->GetTimeSeconds() - HumanTurnStartTime34);
}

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
        bStrong ? StrongRunDribbleTurnZeroSpeedTime : NormalRunDribbleTurnZeroSpeedTime, HumanTurnExpectedHit341);
    float Speed = SoccerTurnPhysics341::BrakeSpeed(Initial, Elapsed, Brake, bStrong);
    FVector Direction = bStrong ? ActiveStrongRunDribbleTurnInitialDirection : ActiveNormalRunDribbleTurnInitialDirection;
    if (bHumanTurnContactSucceeded341)
    {
        Direction = bStrong ? ActiveStrongRunDribbleTurnDirection : ActiveNormalRunDribbleTurnDirection;
        Speed = SoccerTurnPhysics341::AccelSpeed(Resume, Elapsed - HumanTurnHitElapsed341,
            Total - HumanTurnHitElapsed341, bStrong);
    }
    // No new forward movement before successful contact. Do not pin the ball.
    ConsumeMovementInputVector();
    const FVector Velocity = Direction.GetSafeNormal2D() * Speed;
    Move->Velocity = FVector(Velocity.X, Velocity.Y, Move->Velocity.Z);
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

void AThirdPersonCppCharacter::ResetHumanTurnContact34()
{
    if (ASoccerBall* TraceBall34221 = HumanTurnBall34.Get())
        TraceBall34221->EndTurnBallTrace34221(this, HumanTurnId34, TEXT("RESET"));
    HumanTurnPlan3422 = SoccerTurnPlanner3422::FSnapshot();
    bHumanTurnPhysicsActive341 = false;
    bHumanTurnContactSucceeded341 = false;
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
    if (bLogHumanTurnContactNotify34)
        UE_LOG(LogTemp, Display, TEXT("[HumanTurn34] RESULT id=%u %s"), HumanTurnId34, Result);
}

void AThirdPersonCppCharacter::CancelHumanTurnContact34(const TCHAR* Reason)
{
    bool& bHandled = bHumanTurnStrong34 ? bActiveStrongRunDribbleTurnHasImpactedBall : bActiveNormalRunDribbleTurnHasImpactedBall;
    bool& bMissed = bHumanTurnStrong34 ? bActiveStrongRunDribbleTurnPhysicalContactMissed : bActiveNormalRunDribbleTurnPhysicalContactMissed;
    if (bHandled) return;
    bHandled = true;
    bMissed = true;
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
    // Close before any contact validation/impulse: no kick is part of this prediction window.
    ControlledBall->EndTurnBallTrace34221(this, HumanTurnId34, TEXT("IMPACT"));
#if WITH_EDITOR && WITH_EDITORONLY_DATA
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
        }
    }
    return true;
}

void AThirdPersonCppCharacter::HandleHumanTurnContactNotify34(USkeletalMeshComponent* NotifyMesh,
    UAnimMontage* NotifyMontage, int32 NotifyInstanceId)
{
    if (!bHumanTurnNotifyMode34) return;
    const TCHAR* Drop = nullptr;
    if (bHumanTurnStrong34 ? bActiveStrongRunDribbleTurnHasImpactedBall : bActiveNormalRunDribbleTurnHasImpactedBall) Drop = TEXT("HANDLED");
    else if (NotifyMesh != GetMesh() || NotifyMontage != HumanTurnMontage34.Get()) Drop = TEXT("ASSET");
    else if (NotifyInstanceId == INDEX_NONE || NotifyInstanceId != HumanTurnInstance34) Drop = TEXT("INSTANCE");
    else if (!IsHumanTurnInstanceLive34()) Drop = TEXT("NOT_PLAYING");
    if (Drop)
    {
        if (bLogHumanTurnContactNotify34)
            UE_LOG(LogTemp, Display, TEXT("[HumanTurn34] DROP id=%u why=%s"), HumanTurnId34, Drop);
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
	if (SoccerControlState == ESoccerPlayerControlState::ChasingBall &&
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

	if (
		bUseHumanKickMontagePhysicalTiming &&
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

    if (bHumanTurnPhysicsActive341)
    {
        HumanTurnExpectedHit341 = SafeImpactDelay;
        if (bLogHumanTurnContactNotify34)
            UE_LOG(LogTemp, Display, TEXT("[HumanTurn341] BRAKE id=%u ms=%.1f"), HumanTurnId34,
                SoccerTurnPhysics341::BrakeDuration(bHumanTurnStrong34 ? StrongRunDribbleTurnZeroSpeedTime : NormalRunDribbleTurnZeroSpeedTime,
                    SafeImpactDelay)*1000.f);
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

    if (bHumanTurnPhysicsActive341)
    {
        const bool bBlocked = bActiveHumanTurnUsesChargedTrajectory343104
            ? ControlledBall->WouldChargedKickCrossOwnBody341(this, ExecutedKickTarget, ExecutedKickHorizontalSpeed)
            : ControlledBall->WouldTargetKickCrossOwnBody22(this, ExecutedKickTarget, ExecutedKickHorizontalSpeed,
                TargetKickMinTravelTime, TargetKickMaxTravelTime);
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
	if (!bUseAutoPassDestination34393 && ActiveHumanTurnKickMode343104 == ESoccerPendingKickMode::KickAndFollow)
		ActiveHumanTurnKickTarget343104 = ExecutedKickTarget;
	if (bActiveHumanTurnUsesChargedTrajectory343104)
	{
		ASoccerRondoGameMode::Report(this, ControlledBall, ERondoContact::Kick, ControlledBall->GetActorLocation());
		{
			const FSoccerHumanKickScope34222 HumanKickScope34222(this, ControlledBall,
				ActiveHumanTurnKickMode343104 == ESoccerPendingKickMode::KickAndFollow ? TEXT("AUTO") : ((bActiveHumanTurnUsesChargedTrajectory343104 || IsPlayerProfileShotTarget(ExecutedKickTarget)) ? TEXT("SHOT") : TEXT("PASS")),
				bStrong ? TEXT("TURN_STRONG") : TEXT("TURN_NORMAL"), GetHumanFootImpactMaxDistance3432(), SelectedMovementSpeed);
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
			ControlledBall->KickToTarget(
				ExecutedKickTarget,
				ExecutedKickHorizontalSpeed,
				TargetKickMinTravelTime,
				TargetKickMaxTravelTime
			);
		}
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

	if (PlayerSpeed2D < StrongRunDribbleTurnMinPlayerSpeed)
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

	if (
		bUseHumanKickMontagePhysicalTiming &&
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
        if (bLogHumanTurnContactNotify34)
            UE_LOG(LogTemp, Display, TEXT("[HumanTurn341] BRAKE id=%u ms=%.1f"), HumanTurnId34,
                SoccerTurnPhysics341::BrakeDuration(bHumanTurnStrong34 ? StrongRunDribbleTurnZeroSpeedTime : NormalRunDribbleTurnZeroSpeedTime,
                    SafeImpactDelay)*1000.f);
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
}


void AThirdPersonCppCharacter::UpdateStrongRunDribbleTurnActorRotation(float DeltaTime)
{
	if (!bIsStrongRunDribbleTurnActorRotating)
	{
		return;
	}

	StrongRunDribbleTurnActorRotationElapsedTime += DeltaTime;

	const float TotalDuration = FMath::Max(
		0.01f,
		StrongRunDribbleTurnActorRotationCurrentDuration
	);

	const float QuickDuration = FMath::Clamp(
		StrongRunDribbleTurnQuickRotationDuration,
		0.01f,
		TotalDuration
	);

	const float AbsTotalYawDelta =
		FMath::Abs(StrongRunDribbleTurnActorTotalYawDelta);

	const float DirectionSign =
		StrongRunDribbleTurnActorTotalYawDelta >= 0.0f ? 1.0f : -1.0f;

	const float QuickYawDegrees = FMath::Min(
		StrongRunDribbleTurnQuickRotationDegrees,
		AbsTotalYawDelta
	);

	const float RemainingYawDegrees =
		AbsTotalYawDelta - QuickYawDegrees;

	float AppliedYawDegrees = 0.0f;

	if (
		StrongRunDribbleTurnActorRotationElapsedTime <= QuickDuration ||
		RemainingYawDegrees <= KINDA_SMALL_NUMBER
		)
	{
		const float QuickAlpha = FMath::Clamp(
			StrongRunDribbleTurnActorRotationElapsedTime / QuickDuration,
			0.0f,
			1.0f
		);

		const float SmoothQuickAlpha = FMath::InterpEaseOut(
			0.0f,
			1.0f,
			QuickAlpha,
			2.0f
		);

		AppliedYawDegrees = QuickYawDegrees * SmoothQuickAlpha;
	}
	else
	{
		const float RemainingDuration = FMath::Max(
			0.01f,
			TotalDuration - QuickDuration
		);

		const float RemainingAlpha = FMath::Clamp(
			(StrongRunDribbleTurnActorRotationElapsedTime - QuickDuration) / RemainingDuration,
			0.0f,
			1.0f
		);

		const float SmoothRemainingAlpha = FMath::InterpEaseInOut(
			0.0f,
			1.0f,
			RemainingAlpha,
			2.0f
		);

		AppliedYawDegrees =
			QuickYawDegrees +
			RemainingYawDegrees * SmoothRemainingAlpha;
	}

	FRotator NewRotation = GetActorRotation();
	NewRotation.Pitch = 0.0f;
	NewRotation.Roll = 0.0f;
	NewRotation.Yaw =
		StrongRunDribbleTurnActorStartRotation.Yaw +
		DirectionSign * AppliedYawDegrees;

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
}

void AThirdPersonCppCharacter::UpdateNormalRunDribbleTurnActorRotation(float DeltaTime)
{
	if (!bIsNormalRunDribbleTurnActorRotating)
	{
		return;
	}

	NormalRunDribbleTurnActorRotationElapsedTime += DeltaTime;

	const float TotalDuration = FMath::Max(
		0.01f,
		NormalRunDribbleTurnActorRotationCurrentDuration
	);

	const float QuickDuration = FMath::Clamp(
		NormalRunDribbleTurnQuickRotationDuration,
		0.01f,
		TotalDuration
	);

	const float AbsTotalYawDelta =
		FMath::Abs(NormalRunDribbleTurnActorTotalYawDelta);

	const float DirectionSign =
		NormalRunDribbleTurnActorTotalYawDelta >= 0.0f ? 1.0f : -1.0f;

	const float QuickYawDegrees = FMath::Min(
		NormalRunDribbleTurnQuickRotationDegrees,
		AbsTotalYawDelta
	);

	const float RemainingYawDegrees =
		AbsTotalYawDelta - QuickYawDegrees;

	float AppliedYawDegrees = 0.0f;

	if (
		NormalRunDribbleTurnActorRotationElapsedTime <= QuickDuration ||
		RemainingYawDegrees <= KINDA_SMALL_NUMBER
		)
	{
		const float QuickAlpha = FMath::Clamp(
			NormalRunDribbleTurnActorRotationElapsedTime / QuickDuration,
			0.0f,
			1.0f
		);

		const float SmoothQuickAlpha = FMath::InterpEaseOut(
			0.0f,
			1.0f,
			QuickAlpha,
			2.0f
		);

		AppliedYawDegrees = QuickYawDegrees * SmoothQuickAlpha;
	}
	else
	{
		const float RemainingDuration = FMath::Max(
			0.01f,
			TotalDuration - QuickDuration
		);

		const float RemainingAlpha = FMath::Clamp(
			(NormalRunDribbleTurnActorRotationElapsedTime - QuickDuration) / RemainingDuration,
			0.0f,
			1.0f
		);

		const float SmoothRemainingAlpha = FMath::InterpEaseInOut(
			0.0f,
			1.0f,
			RemainingAlpha,
			2.0f
		);

		AppliedYawDegrees =
			QuickYawDegrees +
			RemainingYawDegrees * SmoothRemainingAlpha;
	}

	FRotator NewRotation = GetActorRotation();
	NewRotation.Pitch = 0.0f;
	NewRotation.Roll = 0.0f;
	NewRotation.Yaw =
		NormalRunDribbleTurnActorStartRotation.Yaw +
		DirectionSign * AppliedYawDegrees;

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
	const bool bArmedAerial6AO1 = ArmHumanJumpHeaderRequestFromCurrentInput();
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

	const float ChargePercent = GetCurrentKickChargePercent();
	bIsChargingKickRelease = false;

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

	CancelTurnPreparation343102(TEXT("NEW_TARGET"));
	bTurnPreparationAttempted343102=false;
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

	if (
		KickMode == ESoccerPendingKickMode::KickAndFollow &&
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
	if (TurnPreparationStart343102>=0.f) return;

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

	// Open-play turn montages get first refusal, before immediate self-passes.
	// A completed fallback setup must not start the same rejected turn again.
	if (!bHumanRestartExecution && !bPlannedFreeShot6AO5 &&
		!bHumanDribbleRepositionPreparedTouch && AutoPassRetryUntil34392 < 0.f &&
		(TryStartStrongRunDribbleTurnForPendingKick() || TryPlanNormalAutoPass343104(TEXT("RUN_CONTACT"))))
	{
		if (bLogHumanTurnContactNotify34)
			UE_LOG(LogTemp, Display, TEXT("[HumanTurn3432] %s d=%.1f cap=%.1f"),
				TurnPreparationStart343102>=0.f ? TEXT("PREP") : (bHumanDribbleRepositioningBehindBall ? TEXT("SETUP") : TEXT("TURN_FIRST")), FVector::Dist2D(GetActorLocation(), ControlledBall->GetActorLocation()), GetHumanFootImpactMaxDistance3432());
		return;
	}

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
	// Si no hay montaje, por ejemplo pase corto, pateamos inmediatamente.
	if (KickMontage == nullptr)
	{
		FVector ExecutedTarget = PendingKickTarget;
		const FVector IntendedTarget34393 = ExecutedTarget;
		const ESoccerPendingKickMode ExecutedMode = PendingKickMode;

		const bool bRetryDirect34392 = bDirectAuto3434 && AutoPassRetryUntil34392 >= 0.f;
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
		if (!bRetryDirect34392 && !RegisterDirect34392()) return;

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

		if (bRetryDirect34392)
		{
			if (AutoPassRetryBall34392.Get() != ControlledBall || !CanRecoverAutoPass34392())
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
				ControlledBall->ChargedKickToTarget(
					ExecutedTarget,
					HorizontalSpeedToUse
				);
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
			const bool bRolling34391 = bDirectAuto3434 && !bHadPreparedAuto34391 && !bRetryDirect34392 &&
				BuildChainedAutoPassTouch34391(ExecutedTarget, false, HorizontalSpeedToUse,
					HorizontalSpeedToUse / FMath::Max(1.f, OriginalTargetInput34391), RollingInput34391);
			ASoccerRondoGameMode::Report(this, ControlledBall, ERondoContact::Kick, ControlledBall->GetActorLocation());
			{
				const FSoccerHumanKickScope34222 HumanKickScope34222(this, ControlledBall,
					bHumanRestartExecution ? TEXT("RESTART") : (bTreatAsSelfPass ? TEXT("AUTO") : ((bUseChargedTrajectory || IsPlayerProfileShotTarget(ExecutedTarget)) ? TEXT("SHOT") : TEXT("PASS"))),
					bImmediateAutoPass6AO55 ? TEXT("DIRECT_IMMEDIATE") : TEXT("DIRECT"), GetHumanFootImpactMaxDistance3432(), SelectedMovementSpeed);
				if (bRolling34391)
				{
					// Same release as KickToTarget, followed by the existing physical touch.
					ControlledBall->SetPossessed(false);
					ControlledBall->DribbleTouch((ExecutedTarget - ControlledBall->GetActorLocation()).GetSafeNormal2D(), RollingInput34391, 0.f);
				}
				else
					ControlledBall->KickToTarget(ExecutedTarget, HorizontalSpeedToUse, TargetKickMinTravelTime, TargetKickMaxTravelTime);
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

	const float MontagePlayResult = PlayAnimMontage(
		KickMontage,
		MontagePlayRate
	);

	if (MontagePlayResult <= 0.0f)
	{
		if (bPlannedFreeShot6AO5)
		{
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

	const float MontageDuration =
		AuthoredMontageLength / FMath::Max(1.0f, MontagePlayRate);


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
		PerformPendingKickImpact();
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

void AThirdPersonCppCharacter::PerformPendingKickImpact()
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

	if (
		!bActiveKickWasHumanRestartExecution &&
		(
			!IsBallWithinHumanFootPhysicalContact(ControlledBall) ||
			(
				bActiveKickUsesChargedTrajectory &&
				!IsChargedKickBallPositionAligned(
					ControlledBall->GetActorLocation(), ActiveKickTarget
				)
			)
		)
	)
	{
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
	const auto RegisterMontage34392 = [&]() -> bool
	{
		if (!TryRegisterHumanKickTouchForRules())
		{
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
	if (!bRetryMontage34392 && !RegisterMontage34392()) return;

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

	if (bRetryMontage34392)
	{
		if (!CanRecoverAutoPass34392() || AutoPassRetryBall34392.Get() != ControlledBall ||
			ControlledBall->WouldTargetKickCrossOwnBody22(this, ExecutedKickTarget, ExecutedKickHorizontalSpeed,
				TargetKickMinTravelTime, TargetKickMaxTravelTime))
		{
			bActiveKickPhysicalContactMissed = true;
			if (AutoPassRetryBall34392.Get() == ControlledBall && QueueAutoPassRecovery34392(TEXT("MONTAGE_SELF_PATH"))) return;
			ReleaseHumanPhysicalPossession(false, TEXT("AutoPassRetryMontageInvalid34392"));
			return;
		}
		if (!RegisterMontage34392()) return;
		if (!bUseAutoPassDestination34393) ActiveKickTarget = ExecutedKickTarget;
	}

	if (bActiveKickUsesChargedTrajectory)
	{
		ASoccerRondoGameMode::Report(this, ControlledBall, ERondoContact::Kick, ControlledBall->GetActorLocation());
		{
			const FSoccerHumanKickScope34222 HumanKickScope34222(this, ControlledBall,
				bActiveKickWasHumanRestartExecution ? TEXT("RESTART") : (bTreatAsSelfPass ? TEXT("AUTO") : ((bActiveKickUsesChargedTrajectory || IsPlayerProfileShotTarget(ExecutedKickTarget)) ? TEXT("SHOT") : TEXT("PASS"))),
				TEXT("KICK_MONTAGE"), GetHumanFootImpactMaxDistance3432(), SelectedMovementSpeed);
			ControlledBall->ChargedKickToTarget(
				ExecutedKickTarget,
				ExecutedKickHorizontalSpeed
			);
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

void AThirdPersonCppCharacter::FinishPendingKickAnimation()
{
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

	// Distancia corta: no usamos animaciï¿½n especial.
	if (Distance2D <= ShortKickMaxDistance)
	{
		return nullptr;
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
            PredictedImpactTime);
        const float Frame = GetWorld() ? FMath::Clamp(GetWorld()->GetDeltaSeconds(), .0f, .10f) : .025f;
        const float Reach = FMath::Max(1.f, GetHumanFootImpactMaxDistance3432() - FMath::Max(0.f, HumanDribbleTurnPredictionSafetyMargin));
        const FVector Right = FVector::CrossProduct(FVector::UpVector, SafeDirection).GetSafeNormal();
        // Check nominal time plus one frame. No acceleration before actual contact.
        // Linear ball extrapolation is an approximation; the live ball is not moved.
        for (int32 Sample = 0; Sample < 2; ++Sample)
        {
            const float T = PredictedImpactTime + Sample * Frame;
            const FVector Pred = RelativeLocation + BallVelocity*T - InitialPlayerDirection *
                SoccerTurnPhysics341::BrakeDistance(InitialPlayerSpeed, T, Brake, bStrongRunTurn);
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
	const FVector& BallLocation, const FVector& Pose, const FVector& Aim, float MarginCm) const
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
			FMath::Min(ChargedKickAlignedMaxLateralOffset, MaxDistance) - Margin
		);
}

bool AThirdPersonCppCharacter::CanHumanChargedKickContactBallAtImpact(
	const ASoccerBall* SoccerBall,
	const FVector& KickTarget,
	float ImpactDelaySeconds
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
		ChargedKickPredictionSafetyMargin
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
