#include "SoccerTurnApproachCapture343105.h"
#include "SoccerTurnGeometry3421.h"
#include "SoccerBall.h"
#include "Animation/AnimMontage.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Engine/World.h"

bool SoccerTurnApproachCapture343105::Capture(const ACharacter* Character, const ASoccerBall* Ball,
    UAnimMontage* Montage, float Marker, float AuthoredHit, const FVector& Direction,
    SoccerTurnApproachPlanner343101::FInput& In, const TCHAR** OutFailure)
{
    const auto Fail=[&](const TCHAR* Reason) { if (OutFailure) *OutFailure=Reason; return false; };
#if WITH_EDITOR && WITH_EDITORONLY_DATA
    if (!IsValid(Character) || !Character->GetWorld() || !IsValid(Ball) || !IsValid(Montage)) return Fail(TEXT("OBJECT"));
    const UCharacterMovementComponent* Move=Character->GetCharacterMovement();
    const UCapsuleComponent* Capsule=Character->GetCapsuleComponent();
    if (!Move || !Capsule || !Character->GetMesh()) return Fail(TEXT("COMPONENT"));
    if (Move->RotationRate.Yaw<0.f) return Fail(TEXT("ROTATION"));
    if (!FMath::IsFinite(Montage->RateScale) || Montage->RateScale<=KINDA_SMALL_NUMBER ||
        !FMath::IsFinite(AuthoredHit) || AuthoredHit<=0.f || AuthoredHit>.60f ||
        !FMath::IsFinite(Marker) || Marker<0.f) return Fail(TEXT("MARKER"));
    if (Direction.ContainsNaN() || Direction.IsNearlyZero()) return Fail(TEXT("DIRECTION"));
    if (!Ball->IsNearGroundForPrediction()) return Fail(TEXT("GROUND"));
    const float Frame=Character->GetWorld()->GetDeltaSeconds();
    if (!FMath::IsFinite(Frame) || Frame<=0.f || Frame>.08f) return Fail(TEXT("FRAME"));
    In.Move.Origin=Character->GetActorLocation(); In.Move.Velocity=Character->GetVelocity();
    In.Move.Acceleration=Move->GetCurrentAcceleration(); In.Move.Yaw=Character->GetActorRotation().Yaw;
    In.Move.MaxSpeed=Move->GetMaxSpeed(); In.Move.MaxAcceleration=Move->GetMaxAcceleration();
    In.Move.MinAnalogSpeed3437=FMath::Max(0.f,Move->MinAnalogWalkSpeed);
    In.Move.Brake=Move->GetMaxBrakingDeceleration(); In.Move.Friction=FMath::Max(0.f,Move->GroundFriction);
    In.Move.BrakeFriction=FMath::Max(0.f,Move->bUseSeparateBrakingFriction?Move->BrakingFriction:Move->GroundFriction)*FMath::Max(0.f,Move->BrakingFrictionFactor);
    In.Move.TurnRate=Move->bOrientRotationToMovement?Move->RotationRate.Yaw:FMath::Min(540.f,Move->RotationRate.Yaw); In.Move.bOrientToMovement=Move->bOrientRotationToMovement;
    In.Move.CapsuleRadius=Capsule->GetScaledCapsuleRadius(); In.Move.HalfHeight=Capsule->GetScaledCapsuleHalfHeight();
    In.Move.BallRadius=Ball->GetBallRadiusCm();
    In.Turn.Actor=Character->GetActorTransform(); In.Turn.Velocity=In.Move.Velocity; In.Turn.Direction=Direction;
    In.Turn.AuthoredHit=AuthoredHit; In.Turn.AuthoredDuration=FMath::Max(.05f,Montage->GetPlayLength())/Montage->RateScale;
    In.Turn.Frame=FMath::Max(.008f,Frame); In.Turn.Rate=1.f;
    const FVector Incoming=In.Move.Velocity.GetSafeNormal2D();
    const FVector Desired=Direction.GetSafeNormal2D();
    In.ReferenceAngle=FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(Incoming,Desired),-1.f,1.f)));
    In.bReferenceRight=FVector::CrossProduct(Incoming,Desired).Z>0.f;
    if (!SoccerLocomotionMovePlanner3431::ValidInput(In.Move)) return Fail(TEXT("LOCOMOTION"));
    if (!SoccerTurnGeometry3421::SampleContactLocal(Character,Character->GetMesh(),Montage,Marker,In.Turn.Feet))
        return Fail(TEXT("FOOT_ASSET"));
    if (OutFailure) *OutFailure=TEXT("OK");
    return true;
#else
    return Fail(TEXT("EDITOR_ONLY"));
#endif
}

bool SoccerTurnApproachCapture343105::CaptureTrajectory(const ASoccerBall* Ball, float Horizon,
    TArray<FSoccerBallTrajectorySample>& Samples)
{
#if WITH_EDITOR && WITH_EDITORONLY_DATA
    return IsValid(Ball) && Ball->BuildDiagnosticTrajectory34224(Horizon,.02f,Samples) && Samples.Num()>=2;
#else
    return false;
#endif
}
