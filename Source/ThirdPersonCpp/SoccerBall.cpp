//SoccerBall.cpp

#include "SoccerBall.h"
#include "SoccerClearanceUC67.h"
#include "SoccerClearanceUC671.h"
#include "SoccerTraceBridge83.h"
#include "SoccerPredictionRolling34222.h"
#include "SoccerLocomotionContact34223Component.h"
#include "Components/SkeletalMeshComponent.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "SoccerPassShared.h"
#include "Rondo/SoccerRondoGameMode.h"

#include "SoccerAICharacter.h"
#include "SoccerCharacterBase.h"
#include "ThirdPersonCppCharacter.h"
#include "SoccerMatchManager.h"
#include "Components/StaticMeshComponent.h"
#include "Components/CapsuleComponent.h"
#include "DrawDebugHelpers.h"
#include "EngineUtils.h"
#include "UObject/ConstructorHelpers.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "PhysicsEngine/BodyInstance.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "Sound/SoundAttenuation.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "CoreGlobals.h"
#include "HAL/ConsoleManager.h"


namespace
{
    TAutoConsoleVariable<int32> CVarFieldClearUC672(TEXT("Soccer.UC672.Enabled"),1,
        TEXT("1: adaptive and emergency field clearance angles. 0: UC6.7.1 selector."));
    TAutoConsoleVariable<int32> CVarFieldClearUC671(TEXT("Soccer.UC671.Enabled"),1,
        TEXT("Rotate eligible field clearances away from imminent self-contact. 0: audit only."));
    TAutoConsoleVariable<int32> CVarClearUC67(TEXT("Soccer.UC67.Enabled"),1,
        TEXT("Skip repeated keeper foot clearances while the same ball is already exiting."));
#if WITH_EDITOR && WITH_EDITORONLY_DATA
    TAutoConsoleVariable<int32> CVarReachUC681(TEXT("Soccer.UC681.Audit"),1,
        TEXT("Sample post-launch foot poses against the no-kick trajectory during UC68 traces."));
    TAutoConsoleVariable<int32> CVarShotAuditUC68(TEXT("Soccer.UC68.Audit"),1,
        TEXT("Shot diagnostics in editor. Requires active trace and UC64 audit."));
    TAutoConsoleVariable<int32> CVarBallAuditUC64(TEXT("Soccer.UC64.Audit"),1,
        TEXT("1: UC6.4 ball launch, collision and follow-up export; 0: diagnostic off. Never changes gameplay."));
    TAutoConsoleVariable<int32> CVarSelfAuditUC65(TEXT("Soccer.UC65.Audit"),1,
        TEXT("1: UC6.5 launch self-contact shadow model and outcome export; 0: off. Requires UC64 audit and active trace."));
#endif
    class FScopedBallLaunchDiag1
    {
    public:
        FScopedBallLaunchDiag1(ASoccerBall& InBall, float InRequested, const TCHAR* InMethod)
            : Ball(InBall), Requested(InRequested), Method(InMethod)
        {
            HumanSnapshot = Ball.CaptureHumanKick34222();
#if WITH_EDITOR && WITH_EDITORONLY_DATA
            bAuditCaptureUC64=Ball.CanAuditBallUC64();
            if (bAuditCaptureUC64)
            {
                AuditBeforeUC64=Ball.GetBallPhysicsVelocity();
                AuditOriginUC64=Ball.GetActorLocation();
                AuditRevisionUC64=Ball.GetTrajectoryRevision();
                AuditSerialUC64=Ball.GetTargetKickLaunchSerial();
            }
#endif
#if WITH_EDITOR
            if (SoccerTraceBridge83::Active())
            {
                const auto* HumanScopeUC13=FSoccerHumanKickScope34222::Get();
                if (HumanScopeUC13 && HumanScopeUC13->Ball==&Ball && IsValid(HumanScopeUC13->Kicker) &&
                    HumanScopeUC13->Kicker->GetWorld()==Ball.GetWorld())
                {
                    UC13Human=HumanScopeUC13->Kicker;
                    UC13Route=HumanScopeUC13->Route;
                    UC13Intent=HumanScopeUC13->Intent;
                    UC13Before=Ball.GetBallPhysicsVelocity();
                    UC13Origin=Ball.GetActorLocation();
                    UC13Serial=Ball.GetTargetKickLaunchSerial();
                }
            }
#endif
            // The explicit launch owner is also needed when logging is off.
            if (const auto* Scope = FSoccerKickDiagScope1::Get())
            {
                if (IsValid(Scope->Actor) && Scope->Actor->GetWorld() == Ball.GetWorld())
                {
                    Kicker = Scope->Actor;
                    Intent = Scope->Intent;
                    PlayerLocation = Kicker->GetActorLocation();
                    PlayerVelocity = Kicker->GetVelocity();
                }
            }
#if WITH_EDITOR && WITH_EDITORONLY_DATA
            if (bAuditCaptureUC64 && CVarShotAuditUC68.GetValueOnGameThread() && CVarReachUC681.GetValueOnGameThread() &&
                (UC13Human.IsValid()?FCString::Strcmp(UC13Intent,TEXT("SHOT"))==0:
                    (Kicker.IsValid() && Intent==ESoccerKickIntentDiag1::Shot)))
            {
                if (!Ball.BuildDiagnosticTrajectory34224(.62f,.02f,NoKick681)) NoKick681.Reset();
            }
#endif
        }
        ~FScopedBallLaunchDiag1()
        {
            if (bLaunchCalled)
                Ball.BeginKickDiag2RelativeSweep(Kicker.Get(), Intent);
            Ball.RecordKickDiag1(Kicker.Get(), Intent, Requested,
                PlayerLocation, PlayerVelocity, bLaunchCalled, Method);
            Ball.RecordHumanKick34222(HumanSnapshot, Requested, bLaunchCalled, Method);
#if WITH_EDITOR
            if (UC13Human.IsValid())
            {
                SOCCER_TRACE_EVENT83(UC13Human.Get(),0,INDEX_NONE,TEXT("UC13_BALL_LAUNCH"),
                    FString::Printf(TEXT("intent=%s route=%s method=%s launched=%d input=%.3f before=%s after=%s origin=%s serialBefore=%u serialAfter=%u revision=%d"),
                        UC13Intent,UC13Route,Method,bLaunchCalled?1:0,Requested,*UC13Before.ToString(),
                        *Ball.GetBallPhysicsVelocity().ToString(),*UC13Origin.ToString(),UC13Serial,Ball.GetTargetKickLaunchSerial(),Ball.GetTrajectoryRevision()));
            }
#endif
#if WITH_EDITOR && WITH_EDITORONLY_DATA
            if (!bLaunchCalled && bAuditCaptureUC64)
            {
                if (UC13Human.IsValid() && FCString::Strcmp(UC13Intent,TEXT("SHOT"))==0)
                    Ball.CancelShotUC681(UC13Human.Get(),TEXT("LAUNCH_NOT_APPLIED"));
                else if (Kicker.IsValid() && Intent==ESoccerKickIntentDiag1::Shot)
                    Ball.CancelShotUC681(Kicker.Get(),TEXT("LAUNCH_NOT_APPLIED"));
            }
            if (bLaunchCalled && bAuditCaptureUC64)
            {
                const ASoccerCharacterBase* ExplicitUC64=UC13Human.IsValid()?
                    static_cast<const ASoccerCharacterBase*>(UC13Human.Get()):static_cast<const ASoccerCharacterBase*>(Kicker.Get());
                Ball.RecordBallLaunchUC64(ExplicitUC64,
                    UC13Human.IsValid()?UC13Intent:(Kicker.IsValid()?SoccerKickIntentNameDiag1(Intent):TEXT("UNKNOWN")),
                    UC13Human.IsValid()?UC13Route:(Kicker.IsValid()?TEXT("AI_SCOPE"):TEXT("UNSCOPED")),
                    Method,Requested,AuditBeforeUC64,AuditOriginUC64,AuditRevisionUC64,AuditSerialUC64,Exec68,Calc68,Flight68,NoKick681);
            }
#endif
        }
#if WITH_EDITOR && WITH_EDITORONLY_DATA
        void SetShotUC68(const FVector& Aim68,const FVector& Velocity68,float Time68)
        {
            Exec68=Aim68;
            Calc68=Velocity68;
            Flight68=Time68;
        }
#endif
        void MarkLaunch()
        {
            Ball.EndRollingCalibration343105381(TEXT("NEW_LAUNCH"));
            bLaunchCalled = true;
        }
    private:
        ASoccerBall& Ball;
        const float Requested;
        const TCHAR* const Method;
        TWeakObjectPtr<ASoccerAICharacter> Kicker;
        ESoccerKickIntentDiag1 Intent = ESoccerKickIntentDiag1::Other;
        FVector PlayerLocation = FVector::ZeroVector, PlayerVelocity = FVector::ZeroVector;
        bool bLaunchCalled = false;
        FHumanKickSnapshot34222 HumanSnapshot;
#if WITH_EDITOR && WITH_EDITORONLY_DATA
        FVector Exec68=FVector::ZeroVector, Calc68=FVector::ZeroVector;
        float Flight68=-1.f;
        TArray<FSoccerBallTrajectorySample> NoKick681;
        bool bAuditCaptureUC64=false;
        FVector AuditBeforeUC64=FVector::ZeroVector, AuditOriginUC64=FVector::ZeroVector;
        int32 AuditRevisionUC64=0;
        uint32 AuditSerialUC64=0;
#endif
#if WITH_EDITOR
        TWeakObjectPtr<AThirdPersonCppCharacter> UC13Human;
        const TCHAR* UC13Route=TEXT("UNKNOWN");
        const TCHAR* UC13Intent=TEXT("OTHER");
        FVector UC13Before=FVector::ZeroVector, UC13Origin=FVector::ZeroVector;
        uint32 UC13Serial=0;
#endif
    };

    void ClearAccumulatedPhysicsForcesUE427(
        UStaticMeshComponent* MeshComponent
    )
    {
        if (MeshComponent == nullptr)
        {
            return;
        }

        /*
         * UE 4.27 does not expose ClearAllPhysicsForces() on
         * UPrimitiveComponent/UStaticMeshComponent. Clear the pending force
         * and torque accumulators through the component's FBodyInstance.
         * Linear and angular velocities are still assigned explicitly by the
         * caller immediately afterwards.
         */
        FBodyInstance* BodyInstance =
            MeshComponent->GetBodyInstance();

        if (BodyInstance != nullptr)
        {
            BodyInstance->ClearForces(false);
            BodyInstance->ClearTorques(false);
        }
    }

    FVector ClosestPointOnSegment(
        const FVector& Point,
        const FVector& SegmentStart,
        const FVector& SegmentEnd
    )
    {
        const FVector Segment = SegmentEnd - SegmentStart;
        const float SegmentLengthSquared = Segment.SizeSquared();

        if (SegmentLengthSquared <= KINDA_SMALL_NUMBER)
        {
            return SegmentStart;
        }

        const float Alpha = FMath::Clamp(
            FVector::DotProduct(Point - SegmentStart, Segment) /
                SegmentLengthSquared,
            0.0f,
            1.0f
        );

        return SegmentStart + Segment * Alpha;
    }

    void GetCapsuleAxisSegment(
        const UCapsuleComponent* Capsule,
        FVector& OutSegmentStart,
        FVector& OutSegmentEnd
    )
    {
        if (Capsule == nullptr)
        {
            OutSegmentStart = FVector::ZeroVector;
            OutSegmentEnd = FVector::ZeroVector;
            return;
        }

        const FVector CapsuleCenter = Capsule->GetComponentLocation();
        const FVector CapsuleUp = Capsule->GetUpVector().GetSafeNormal();
        const float CylinderHalfHeight = FMath::Max(
            0.0f,
            Capsule->GetScaledCapsuleHalfHeight() -
                Capsule->GetScaledCapsuleRadius()
        );

        OutSegmentStart = CapsuleCenter - CapsuleUp * CylinderHalfHeight;
        OutSegmentEnd = CapsuleCenter + CapsuleUp * CylinderHalfHeight;
    }

    bool IsPointInsideExpandedCapsule(
        const FVector& Point,
        const UCapsuleComponent* Capsule,
        float AdditionalRadius
    )
    {
        if (Capsule == nullptr)
        {
            return false;
        }

        FVector SegmentStart = FVector::ZeroVector;
        FVector SegmentEnd = FVector::ZeroVector;
        GetCapsuleAxisSegment(Capsule, SegmentStart, SegmentEnd);

        const FVector ClosestPoint = ClosestPointOnSegment(
            Point,
            SegmentStart,
            SegmentEnd
        );

        const float ExpandedRadius =
            Capsule->GetScaledCapsuleRadius() +
            FMath::Max(0.0f, AdditionalRadius);

        return FVector::DistSquared(Point, ClosestPoint) <=
            FMath::Square(ExpandedRadius);
    }

    bool FindFirstSegmentCapsuleContact(
        const FVector& SegmentStart,
        const FVector& SegmentEnd,
        const UCapsuleComponent* Capsule,
        float AdditionalRadius,
        float& OutContactAlpha,
        FVector& OutContactLocation,
        FVector& OutImpactNormal
    )
    {
        OutContactAlpha = 0.0f;
        OutContactLocation = SegmentStart;
        OutImpactNormal = FVector::ZeroVector;

        if (Capsule == nullptr)
        {
            return false;
        }

        FVector CapsuleSegmentStart = FVector::ZeroVector;
        FVector CapsuleSegmentEnd = FVector::ZeroVector;
        GetCapsuleAxisSegment(
            Capsule,
            CapsuleSegmentStart,
            CapsuleSegmentEnd
        );

        const float ExpandedRadius =
            Capsule->GetScaledCapsuleRadius() +
            FMath::Max(0.0f, AdditionalRadius);
        const float ExpandedRadiusSquared = FMath::Square(ExpandedRadius);

        const auto DistanceSquaredAtAlpha =
            [&SegmentStart,
             &SegmentEnd,
             &CapsuleSegmentStart,
             &CapsuleSegmentEnd](float Alpha)
            {
                const FVector Point = FMath::Lerp(
                    SegmentStart,
                    SegmentEnd,
                    FMath::Clamp(Alpha, 0.0f, 1.0f)
                );
                const FVector ClosestCapsuleAxisPoint =
                    ClosestPointOnSegment(
                        Point,
                        CapsuleSegmentStart,
                        CapsuleSegmentEnd
                    );

                return FVector::DistSquared(
                    Point,
                    ClosestCapsuleAxisPoint
                );
            };

        /*
         * Distance to a convex capsule along a straight segment is convex.
         * First locate its minimum, then binary-search the first entry. This
         * remains stable for the cylindrical side as well as both round caps.
         */
        float MinimumSearchStart = 0.0f;
        float MinimumSearchEnd = 1.0f;

        for (int32 Iteration = 0; Iteration < 18; ++Iteration)
        {
            const float FirstThird = FMath::Lerp(
                MinimumSearchStart,
                MinimumSearchEnd,
                1.0f / 3.0f
            );
            const float SecondThird = FMath::Lerp(
                MinimumSearchStart,
                MinimumSearchEnd,
                2.0f / 3.0f
            );

            if (
                DistanceSquaredAtAlpha(FirstThird) <=
                DistanceSquaredAtAlpha(SecondThird)
                )
            {
                MinimumSearchEnd = SecondThird;
            }
            else
            {
                MinimumSearchStart = FirstThird;
            }
        }

        float ClosestAlpha =
            (MinimumSearchStart + MinimumSearchEnd) * 0.5f;
        float ClosestDistanceSquared =
            DistanceSquaredAtAlpha(ClosestAlpha);

        const float EndDistanceSquared = DistanceSquaredAtAlpha(1.0f);
        if (EndDistanceSquared < ClosestDistanceSquared)
        {
            ClosestAlpha = 1.0f;
            ClosestDistanceSquared = EndDistanceSquared;
        }

        if (ClosestDistanceSquared > ExpandedRadiusSquared)
        {
            return false;
        }

        float EntrySearchStart = 0.0f;
        float EntrySearchEnd = ClosestAlpha;

        for (int32 Iteration = 0; Iteration < 20; ++Iteration)
        {
            const float Middle =
                (EntrySearchStart + EntrySearchEnd) * 0.5f;

            if (
                DistanceSquaredAtAlpha(Middle) <=
                ExpandedRadiusSquared
                )
            {
                EntrySearchEnd = Middle;
            }
            else
            {
                EntrySearchStart = Middle;
            }
        }

        OutContactAlpha = FMath::Clamp(
            EntrySearchEnd,
            0.0f,
            1.0f
        );
        OutContactLocation = FMath::Lerp(
            SegmentStart,
            SegmentEnd,
            OutContactAlpha
        );

        const FVector ClosestCapsuleAxisPoint = ClosestPointOnSegment(
            OutContactLocation,
            CapsuleSegmentStart,
            CapsuleSegmentEnd
        );
        OutImpactNormal = (
            OutContactLocation - ClosestCapsuleAxisPoint
        ).GetSafeNormal();

        return true;
    }
}

void FSoccerBallPostPhysicsTick24::ExecuteTick(float DeltaTime, ELevelTick TickType,
    ENamedThreads::Type /*CurrentThread*/, const FGraphEventRef& /*MyCompletionGraphEvent*/)
{
    if (IsValid(Target) && TickType != LEVELTICK_ViewportsOnly)
        Target->TickPassiveContactPostPhysics24(DeltaTime * Target->CustomTimeDilation);
}

FString FSoccerBallPostPhysicsTick24::DiagnosticMessage()
{
    return GetNameSafe(Target) + TEXT("[KickDiag24 PostPhysics]");
}

FName FSoccerBallPostPhysicsTick24::DiagnosticContext(bool /*bDetailed*/)
{
    return FName(TEXT("SoccerBallPostPhysics24"));
}

ASoccerBall::ASoccerBall()
{
    PrimaryActorTick.bCanEverTick = true;
    PostPhysicsContactTick24.bCanEverTick = true;
    PostPhysicsContactTick24.bStartWithTickEnabled = true;
    PostPhysicsContactTick24.bRunOnAnyThread = false;
    PostPhysicsContactTick24.TickGroup = TG_PostPhysics;
    PostPhysicsContactTick24.EndTickGroup = TG_PostPhysics;

    BallMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BallMesh"));
    RootComponent = BallMesh;

    static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMesh(TEXT("/Engine/BasicShapes/Sphere.Sphere"));

    if (SphereMesh.Succeeded())
    {
        BallMesh->SetStaticMesh(SphereMesh.Object);
    }

    // La esfera b�sica de Unreal mide 100 cm de di�metro.
    // 0.22 = aprox. 22 cm de di�metro, parecido a una pelota de f�tbol real.
    BallMesh->SetRelativeScale3D(FVector(0.22f));

    BallMesh->SetSimulatePhysics(true);
    BallMesh->SetEnableGravity(true);

    BallMesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
    BallMesh->SetCollisionObjectType(ECC_PhysicsBody);
    BallMesh->SetCollisionResponseToAllChannels(ECR_Block);

    // La pelota no rebota f�sicamente contra jugadores.
    // Los jugadores la tocar�n por l�gica de radio/intenci�n.
    BallMesh->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);

    BallMesh->SetNotifyRigidBodyCollision(true);

    // Ayuda a que no atraviese cosas cuando va r�pido.
    BallMesh->BodyInstance.bUseCCD = true;

    // Masa aproximada de una pelota real: 0.43 kg.
    BallMesh->SetMassOverrideInKg(NAME_None, 0.43f, true);

    // Ajustes para que no ruede eternamente.
    BallMesh->SetLinearDamping(GroundLinearDamping);
    BallMesh->SetAngularDamping(GroundAngularDamping);
}

void ASoccerBall::BeginPlay()
{
    Super::BeginPlay();

    BallMesh->OnComponentHit.AddDynamic(this, &ASoccerBall::OnBallHit);

    ResolveMatchManager();
    ResetPassiveCharacterBodyContactTracking(true);

    // Do not move the primary actor tick (damping, ground probe and stopping).
    // The dedicated tick has its own lifecycle and executes once after physics.
    if (bUseKickDiag24PostPhysics && GetLevel() &&
        PrimaryActorTick.TickGroup <= TG_PostPhysics && GetNetMode() != NM_Client)
    {
        PostPhysicsContactTick24.Target = this;
        PostPhysicsContactTick24.AddPrerequisite(this, PrimaryActorTick);
        PostPhysicsContactTick24.SetTickFunctionEnable(true);
        PostPhysicsContactTick24.RegisterTickFunction(GetLevel());
        bKickDiag24PostPhysicsActive = PostPhysicsContactTick24.IsTickFunctionRegistered();
    }
    if (bLogKickDiag1 && bLogKickDiag24)
    {
        UE_LOG(LogTemp, Display, TEXT("[KickDiag24] INIT post=%d all=%d ball=%d"),
            bKickDiag24PostPhysicsActive ? 1 : 0, bUseKickDiag24AllFootKicks ? 1 : 0,
            static_cast<int32>(PrimaryActorTick.TickGroup));
        if (bUseKickDiag24PostPhysics && !bKickDiag24PostPhysicsActive && GetNetMode() != NM_Client)
            UE_LOG(LogTemp, Warning, TEXT("[KickDiag24] FALLBACK primary tick"));
    }

    // Spatialize the kick, but calculate loudness relative to the human
    // player's actual position (not the third-person camera position).
    // No extra .uasset is required for distance attenuation.
    KickAudioSpatialization = NewObject<USoundAttenuation>(
        this,
        TEXT("KickAudioSpatialization")
    );
    if (KickAudioSpatialization != nullptr)
    {
        KickAudioSpatialization->Attenuation.bSpatialize = true;
        KickAudioSpatialization->Attenuation.bAttenuate = false;
    }

    bPredictionPossessed = !BallMesh->IsSimulatingPhysics();
    MarkTrajectoryChanged();
}

void ASoccerBall::PlayKickAudio(float LaunchSpeedCmPerSec)
{
    if (!bEnableKickAudio || GetWorld() == nullptr)
    {
        return;
    }

    // A throw-in, hand distribution or dribble does not call this helper.
    const float WorldTime = GetWorld()->GetTimeSeconds();
    if (WorldTime - LastKickAudioWorldTime <
        FMath::Max(0.0f, KickAudioCooldownSeconds))
    {
        return;
    }

    const bool bStrongKick =
        LaunchSpeedCmPerSec >= FMath::Max(0.0f, KickAudioStrongSpeedCmPerSec);
    USoundBase* SoundToPlay = bStrongKick ? StrongKickSound : ShortKickSound;
    if (SoundToPlay == nullptr)
    {
        SoundToPlay = bStrongKick ? ShortKickSound : StrongKickSound;
    }
    if (SoundToPlay == nullptr)
    {
        return;
    }

    const APawn* HumanPawn = UGameplayStatics::GetPlayerPawn(this, 0);
    if (HumanPawn == nullptr || !HumanPawn->IsLocallyControlled())
    {
        return;
    }

    const float NearDistance = FMath::Max(0.0f, KickAudioNearDistanceCm);
    const float MaxDistance = FMath::Max(
        NearDistance + 1.0f,
        KickAudioMaxDistanceCm
    );
    const float DistanceToHuman = FVector::Dist2D(
        GetActorLocation(),
        HumanPawn->GetActorLocation()
    );
    if (DistanceToHuman >= MaxDistance)
    {
        return;
    }

    const float NormalizedDistance = FMath::Clamp(
        (DistanceToHuman - NearDistance) / (MaxDistance - NearDistance),
        0.0f,
        1.0f
    );
    const float DistanceGain = FMath::Pow(1.0f - NormalizedDistance, 1.6f);
    const float StrengthAlpha = FMath::Clamp(
        LaunchSpeedCmPerSec / FMath::Max(1.0f, KickAudioStrongSpeedCmPerSec),
        0.0f,
        1.0f
    );
    const float Volume =
        FMath::Clamp(KickAudioVolume, 0.0f, 2.0f) *
        FMath::Lerp(0.70f, 1.0f, StrengthAlpha) * DistanceGain;
    const float Pitch = FMath::Lerp(0.95f, 1.03f, StrengthAlpha);

    UGameplayStatics::PlaySoundAtLocation(
        this,
        SoundToPlay,
        GetActorLocation(),
        FRotator::ZeroRotator,
        Volume,
        Pitch,
        0.0f,
        KickAudioSpatialization
    );
    LastKickAudioWorldTime = WorldTime;
    if (const auto* Rondo = ASoccerRondoGameMode::Find(this))
    {
        if (Rondo->IsOurBall(this))
            UE_LOG(LogTemp, Display, TEXT("[Rondo7] AUDIO PLAY sound=%s speed=%.1f volume=%.3f distance=%.1f"),
                *GetNameSafe(SoundToPlay), LaunchSpeedCmPerSec, Volume, DistanceToHuman);
    }
}

ASoccerMatchManager* ASoccerBall::ResolveMatchManager()
{
    if (IsValid(CachedMatchManager))
    {
        return CachedMatchManager;
    }

    CachedMatchManager = nullptr;

    UWorld* World = GetWorld();
    if (World == nullptr)
    {
        return nullptr;
    }

    for (TActorIterator<ASoccerMatchManager> It(World); It; ++It)
    {
        ASoccerMatchManager* Candidate = *It;
        if (IsValid(Candidate))
        {
            CachedMatchManager = Candidate;
            break;
        }
    }

    return CachedMatchManager;
}

void ASoccerBall::ResetPassiveCharacterBodyContactTracking(
    bool bSeedFromCurrentLocation
)
{
    KickDiag2Kicker.Reset();
    bKickDiag24FirstSamplePending = false;
    LastPassiveCharacterBodyContact = nullptr;
    LastPassiveCharacterBodyContactWorldTime = -1000.0f;

    bHasPreviousPassiveCharacterBodyBallLocation =
        bSeedFromCurrentLocation && BallMesh != nullptr;

    PreviousPassiveCharacterBodyBallLocation =
        bHasPreviousPassiveCharacterBodyBallLocation
        ? GetActorLocation()
        : FVector::ZeroVector;
}

void ASoccerBall::BeginKickDiag2RelativeSweep(ASoccerAICharacter* Kicker,
    ESoccerKickIntentDiag1 Intent)
{
    FootKeeperUC67.Reset();
    // A later launch always invalidates the previous owner's sweep history.
    KickDiag2Kicker.Reset();
    bKickDiag24FirstSamplePending = false;
    const bool bDribbleIntent = Intent == ESoccerKickIntentDiag1::Drib || Intent == ESoccerKickIntentDiag1::Auto;
    const bool bOtherFootIntent = Intent == ESoccerKickIntentDiag1::Pass || Intent == ESoccerKickIntentDiag1::Shot ||
        Intent == ESoccerKickIntentDiag1::Clear || Intent == ESoccerKickIntentDiag1::Restart;
    if (!bUseKickDiag2RelativeSweep || KickDiag2RelativeSweepSeconds <= 0.f ||
        (!bDribbleIntent && !(bUseKickDiag24AllFootKicks && bOtherFootIntent)) ||
        !IsValid(Kicker) || !GetWorld() || !BallMesh || !BallMesh->IsSimulatingPhysics())
    {
        return;
    }
    const UCapsuleComponent* Capsule = Kicker->GetCapsuleComponent();
    if (!IsValid(Capsule))
    {
        return;
    }
    KickDiag2Kicker = Kicker;
    KickDiag2StartTime = GetWorld()->GetTimeSeconds();
    KickDiag24LaunchFrame = GFrameCounter;
    bKickDiag24FirstSamplePending = true;
    KickDiag2PreviousCapsuleLocation = Capsule->GetComponentLocation();
    // Seed the ball and capsule at the same instant, after actual launch.
    PreviousPassiveCharacterBodyBallLocation = GetActorLocation();
    bHasPreviousPassiveCharacterBodyBallLocation = true;
}

void ASoccerBall::UpdatePassiveCharacterBodyContact(float DeltaTime)
{
    if (BallMesh == nullptr)
    {
        ResetPassiveCharacterBodyContactTracking(false);
        return;
    }

    const FVector CurrentBallLocation = GetActorLocation();

    // A launch late in this frame may have set velocity after the physics step.
    // Do not consume its matched seed with an unchanged ball and a moved capsule.
    // Only defer this exact same-frame, zero-travel sample; later stationary
    // frames keep the original passive-contact semantics.
    if (bKickDiag24PostPhysicsActive && bKickDiag24FirstSamplePending &&
        KickDiag2Kicker.IsValid() && bHasPreviousPassiveCharacterBodyBallLocation &&
        GFrameCounter == KickDiag24LaunchFrame &&
        FVector::DistSquared(CurrentBallLocation, PreviousPassiveCharacterBodyBallLocation) <= FMath::Square(KINDA_SMALL_NUMBER))
    {
        if (bLogKickDiag1 && bLogKickDiag24)
            for (const auto& Sample : KickSamplesDiag1)
                if (Sample.Kicker.Get() == KickDiag2Kicker.Get() && Sample.NextLaunch == 0)
                    UE_LOG(LogTemp, Display, TEXT("[KickDiag24] SEED id=%u f=%llu keep=1"),
                        Sample.Id, static_cast<unsigned long long>(GFrameCounter));
        return;
    }
    bKickDiag24FirstSamplePending = false;
    UpdateKickDiag21History(CurrentBallLocation);

    // Sample capsule motion even when this frame exits the passive detector
    // early, keeping its history synchronized with the ball's history.
    ASoccerAICharacter* RelativeKicker = KickDiag2Kicker.Get();
    FVector KickerCapsuleDelta = FVector::ZeroVector;
    if (bUseKickDiag2RelativeSweep && IsValid(RelativeKicker) && GetWorld() &&
        GetWorld()->GetTimeSeconds() - KickDiag2StartTime <= FMath::Clamp(KickDiag2RelativeSweepSeconds, 0.f, 1.f))
    {
        const UCapsuleComponent* Capsule = RelativeKicker->GetCapsuleComponent();
        if (IsValid(Capsule))
        {
            const FVector CurrentCapsuleLocation = Capsule->GetComponentLocation();
            KickerCapsuleDelta = CurrentCapsuleLocation - KickDiag2PreviousCapsuleLocation;
            KickDiag2PreviousCapsuleLocation = CurrentCapsuleLocation;
            // A teleport is not capsule movement along a physical segment.
            const float MaxMotion = FMath::Max(150.f, 2.f * RelativeKicker->GetVelocity().Size() *
                FMath::Clamp(DeltaTime, 0.f, 0.25f) + 50.f);
            if (KickerCapsuleDelta.SizeSquared() > FMath::Square(MaxMotion))
                RelativeKicker = nullptr;
        }
        else
        {
            RelativeKicker = nullptr;
        }
    }
    else
    {
        RelativeKicker = nullptr;
    }
    if (!RelativeKicker)
    {
        KickDiag2Kicker.Reset();
        bKickDiag24FirstSamplePending = false;
    }

    const auto AdvanceTrackingSample =
        [this]()
        {
            PreviousPassiveCharacterBodyBallLocation = GetActorLocation();
            bHasPreviousPassiveCharacterBodyBallLocation = true;
        };

    if (
        !bEnablePassiveCharacterBodyContact ||
        GetNetMode() == NM_Client ||
        !GetActorEnableCollision() ||
        !BallMesh->IsSimulatingPhysics()
        )
    {
        AdvanceTrackingSample();
        return;
    }

    UWorld* World = GetWorld();
    ASoccerMatchManager* MatchManager = ResolveMatchManager();
    ASoccerRondoGameMode* Rondo = ASoccerRondoGameMode::Find(this);
    const bool bRondo = Rondo && Rondo->IsOurBall(this);

    /*
     * Field possession is logical in this project: the rigid body can remain
     * awake while a player carries the ball. Never infer a free ball from
     * IsSimulatingPhysics() alone.
     */
    if (
        World == nullptr ||
        (bRondo ? false :
            (!IsValid(MatchManager) || MatchManager->GetMatchPlayState() != ESoccerMatchPlayState::Playing || IsValid(MatchManager->GetPossessingCharacter())))
        )
    {
        AdvanceTrackingSample();
        return;
    }

    const FVector IncomingBallVelocity =
        BallMesh->GetPhysicsLinearVelocity();
    const float IncomingBallSpeed = IncomingBallVelocity.Size();

    if (
        IncomingBallSpeed <
            FMath::Max(0.0f, bRondo ? FMath::Min(PassiveCharacterBodyMinimumBallSpeed, 80.f) : PassiveCharacterBodyMinimumBallSpeed) ||
        !bHasPreviousPassiveCharacterBodyBallLocation
        )
    {
        AdvanceTrackingSample();
        return;
    }

    const FVector SweepStart =
        PreviousPassiveCharacterBodyBallLocation;
    const FVector SweepEnd = CurrentBallLocation;
    const float TravelDistance = FVector::Dist(SweepStart, SweepEnd);

    if (TravelDistance <= KINDA_SMALL_NUMBER)
    {
        AdvanceTrackingSample();
        return;
    }

    const float SafeDeltaTime = FMath::Clamp(
        DeltaTime,
        1.0f / 240.0f,
        0.25f
    );
    const float SweepRadius = FMath::Max(
        1.0f,
        GetBallRadiusCm() *
            FMath::Clamp(
                PassiveCharacterBodyBallRadiusScale,
                0.50f,
                1.25f
            )
    );
    const float MaximumContinuousTravel =
        IncomingBallSpeed * SafeDeltaTime *
            FMath::Max(1.0f, PassiveCharacterBodySweepTravelMultiplier) +
        FMath::Max(0.0f, PassiveCharacterBodyTeleportSlack) +
        SweepRadius * 2.0f;

    /* A restart/reset placement is not a physical flight segment. */
    if (TravelDistance > MaximumContinuousTravel)
    {
        AdvanceTrackingSample();
        return;
    }

    ASoccerCharacterBase* BestCharacter = nullptr;
    FVector BestContactBallLocation = FVector::ZeroVector;
    FVector BestImpactNormal = FVector::ZeroVector;
    float BestHitTime = 2.0f;
    const float CurrentWorldTime = World->GetTimeSeconds();

    for (TActorIterator<ASoccerCharacterBase> It(World); It; ++It)
    {
        ASoccerCharacterBase* Candidate = *It;

        if (
            !IsValid(Candidate) ||
            !Candidate->GetActorEnableCollision()
            )
        {
            continue;
        }

        UCapsuleComponent* CandidateCapsule =
            Candidate->GetCapsuleComponent();

        /*
         * The analytic test uses only the movement capsule. Enabling the
         * skeletal PhysicsAsset as well would create duplicate and
         * animation-dependent surfaces.
         */
        if (
            CandidateCapsule == nullptr ||
            CandidateCapsule->GetCollisionEnabled() ==
                ECollisionEnabled::NoCollision
            )
        {
            continue;
        }

        if (
            Candidate->IsTackleActive() ||
            Candidate->IsAerialActionQueuedOrPlaying()
            )
        {
            continue;
        }

        const ASoccerAICharacter* AICharacter =
            Cast<ASoccerAICharacter>(Candidate);

        if (
            IsValid(AICharacter) &&
            (
                AICharacter->IsGoalkeeperActionActive() ||
                AICharacter->IsAIKickMontageActive()
            )
            )
        {
            continue;
        }

        if (bRondo ? (!Rondo->ContainsPlayer(Candidate) || Candidate==Rondo->GetCarrier()) : !MatchManager->CanCharacterTouchBallNow(Candidate))
        {
            continue;
        }

        const AThirdPersonCppCharacter* Human = Cast<AThirdPersonCppCharacter>(Candidate);
        if (IsValid(Human) && Human->ShouldDeferPassiveBallBodyContact6AO2(this))
        {
            // Intentional low foot action owns this contact until its impact.
            // The ball remains physical and can still be touched by others.
            continue;
        }

        if (
            Candidate == LastPassiveCharacterBodyContact &&
            CurrentWorldTime - LastPassiveCharacterBodyContactWorldTime <
                FMath::Max(
                    0.0f,
                    PassiveCharacterBodySamePlayerCooldown
                )
            )
        {
            continue;
        }

        // The capsule is sampled at the end of the frame. Transform the
        // previous ball point into that same frame for the recent kicker.
        // This is a relative sweep, not a blanket immunity to re-contact.
        const bool bRelativeKicker = Candidate == RelativeKicker;
        const FVector CandidateSweepStart = bRelativeKicker
            ? SweepStart + KickerCapsuleDelta : SweepStart;
        const FVector RelativeIncomingVelocity =
            IncomingBallVelocity - Candidate->GetVelocity();

        const auto FindApproachingContact =
            [&](const FVector& Start, float& Alpha, FVector& Location, FVector& Normal)
            {
                // An initially overlapping shape is an exit, not a new hit.
                if (IsPointInsideExpandedCapsule(Start, CandidateCapsule, SweepRadius) ||
                    !FindFirstSegmentCapsuleContact(Start, SweepEnd, CandidateCapsule,
                        SweepRadius, Alpha, Location, Normal))
                {
                    return false;
                }
                if (Normal.IsNearlyZero())
                    Normal = -IncomingBallVelocity.GetSafeNormal();
                return -FVector::DotProduct(RelativeIncomingVelocity, Normal) >=
                    FMath::Max(0.f, PassiveCharacterBodyMinimumApproachSpeed);
            };

        float ContactAlpha = 0.f;
        FVector ContactBallLocation = FVector::ZeroVector;
        FVector ImpactNormal = FVector::ZeroVector;
        if (!FindApproachingContact(CandidateSweepStart, ContactAlpha, ContactBallLocation, ImpactNormal))
        {
            // Compare with the old stationary-capsule algorithm only for
            // diagnostics. Never apply the rejected response.
            if (bRelativeKicker && bLogKickDiag1 && !KickerCapsuleDelta.IsNearlyZero())
            {
                float OldAlpha = 0.f;
                FVector OldLocation = FVector::ZeroVector, OldNormal = FVector::ZeroVector;
                if (FindApproachingContact(SweepStart, OldAlpha, OldLocation, OldNormal))
                {
                    for (auto& Sample : KickSamplesDiag1)
                        if (Sample.Kicker.Get() == Candidate && Sample.NextLaunch == 0)
                            ++Sample.SweepRejected;
                }
            }
            continue;
        }
        if (ContactAlpha >= BestHitTime)
            continue;

        if (bRelativeKicker)
        {
            // The relative contact point is in the final capsule frame.
            // Map its alpha back to the ball's actual world-space segment.
            ContactBallLocation = FMath::Lerp(SweepStart, SweepEnd, ContactAlpha);
        }

        BestCharacter = Candidate;
        BestContactBallLocation = ContactBallLocation;
        BestImpactNormal = ImpactNormal;
        BestHitTime = ContactAlpha;
    }

    if (!IsValid(BestCharacter))
    {
        AdvanceTrackingSample();
        return;
    }

    const FVector PlayerVelocity = BestCharacter->GetVelocity();
    const FVector RelativeIncomingVelocity =
        IncomingBallVelocity - PlayerVelocity;
    const float RelativeNormalVelocity = FVector::DotProduct(
        RelativeIncomingVelocity,
        BestImpactNormal
    );
    const FVector RelativeTangentialVelocity =
        RelativeIncomingVelocity -
        BestImpactNormal * RelativeNormalVelocity;

    FVector OutgoingBallVelocity =
        RelativeTangentialVelocity *
            FMath::Clamp(
                PassiveCharacterBodyTangentialVelocityRetention,
                0.0f,
                1.0f
            ) +
        BestImpactNormal *
            (-RelativeNormalVelocity) *
            FMath::Clamp(
                PassiveCharacterBodyNormalVelocityRetention,
                0.0f,
                1.0f
            ) +
        PlayerVelocity *
            FMath::Clamp(
                PassiveCharacterBodyPlayerVelocityTransfer,
                0.0f,
                1.0f
            );

    const float MinimumOutgoingNormalSpeed = FMath::Max(
        0.0f,
        PassiveCharacterBodyMinimumOutgoingNormalSpeed
    );
    const float CurrentOutgoingNormalSpeed = FVector::DotProduct(
        OutgoingBallVelocity,
        BestImpactNormal
    );

    if (CurrentOutgoingNormalSpeed < MinimumOutgoingNormalSpeed)
    {
        OutgoingBallVelocity +=
            BestImpactNormal *
            (MinimumOutgoingNormalSpeed - CurrentOutgoingNormalSpeed);
    }

    OutgoingBallVelocity = OutgoingBallVelocity.GetClampedToMaxSize(
        IncomingBallSpeed *
            FMath::Max(
                1.0f,
                PassiveCharacterBodyMaximumOutgoingSpeedMultiplier
            )
    );

    FVector ContactBallLocation = BestContactBallLocation;

    ContactBallLocation +=
        BestImpactNormal *
        FMath::Max(0.0f, PassiveCharacterBodyContactSkin);

    // Observer only: capture the selected impact before teleport/velocity writes.
    const bool bUsedRelativeSweep = BestCharacter == RelativeKicker;
#if WITH_EDITOR && WITH_EDITORONLY_DATA
    const bool bAuditBodyUC64=CanAuditBallUC64();
    const int32 BodyRevisionUC64=bAuditBodyUC64?GetTrajectoryRevision():0;
#endif
    LogKickDiag21SelfSweep(BestCharacter, SweepStart, SweepEnd,
        bUsedRelativeSweep ? KickerCapsuleDelta : FVector::ZeroVector,
        bUsedRelativeSweep, SweepRadius, BestHitTime, DeltaTime, BestImpactNormal,
        BestContactBallLocation, IncomingBallVelocity, PlayerVelocity, OutgoingBallVelocity);

    ClearAccumulatedPhysicsForcesUE427(BallMesh);
    SetActorLocation(
        ContactBallLocation,
        false,
        nullptr,
        ETeleportType::TeleportPhysics
    );
    BallMesh->SetPhysicsLinearVelocity(OutgoingBallVelocity, false);
    BallMesh->SetPhysicsAngularVelocityInDegrees(
        BallMesh->GetPhysicsAngularVelocityInDegrees() *
            FMath::Clamp(
                PassiveCharacterBodyAngularVelocityRetention,
                0.0f,
                1.0f
            ),
        false
    );
    BallMesh->WakeAllRigidBodies();

    if (const AThirdPersonCppCharacter* Human = Cast<AThirdPersonCppCharacter>(BestCharacter))
    {
        SOCCER_TRACE_EVENT83(Human,0,INDEX_NONE,TEXT("UC13_BODY_DEFLECTION"),
            FString::Printf(TEXT("before=%s after=%s origin=%s normal=%s serial=%u revision=%d"),
                *IncomingBallVelocity.ToString(),*OutgoingBallVelocity.ToString(),*BestContactBallLocation.ToString(),
                *BestImpactNormal.ToString(),GetTargetKickLaunchSerial(),GetTrajectoryRevision()));
        if (Human->HasActiveHumanBallClaim())
        {
            UE_LOG(LogTemp, Display, TEXT("[HumanShot6AO2] PASSIVE BODY DEFLECTION incoming=%.1f outgoing=%.1f"),
                IncomingBallSpeed, OutgoingBallVelocity.Size());
        }
    }
    NotifyKickContactDiag1(BestCharacter, true);
    KickDiag2Kicker.Reset();
    bKickDiag24FirstSamplePending = false;
    if (TurnBallTrace34221.bActive)
    {
        ++TurnBallTrace34221.BodyHits;
        TraceTurnBallEvent34221(TEXT("BODY"), BestCharacter, IncomingBallVelocity, OutgoingBallVelocity);
        UE_LOG(LogTemp, Display, TEXT("[TurnBall34221] BODY_POS id=%u jump=%.1f"),
            TurnBallTrace34221.Id, FVector::Dist(SweepEnd, ContactBallLocation));
    }
    LastPassiveCharacterBodyContact = BestCharacter;
    LastPassiveCharacterBodyContactWorldTime = CurrentWorldTime;
    PreviousPassiveCharacterBodyBallLocation = ContactBallLocation;
    bHasPreviousPassiveCharacterBodyBallLocation = true;

    MarkTrajectoryChanged();
#if WITH_EDITOR && WITH_EDITORONLY_DATA
    if (bAuditBodyUC64)
    {
        TraceBallImpactUC64(TEXT("PASSIVE_CAPSULE"),BestCharacter,BestCharacter->GetCapsuleComponent(),
            false,true,true,IncomingBallVelocity,GetBallPhysicsVelocity(),BestContactBallLocation,BestImpactNormal,
            FVector::ZeroVector,false,BodyRevisionUC64,true,ObservationUC64,BestHitTime,false,SweepStart,SweepEnd,
            SweepRadius,bUsedRelativeSweep,bUsedRelativeSweep?KickerCapsuleDelta:FVector::ZeroVector,GetBallPhysicsVelocity());
    }
#endif
    if (bRondo) ASoccerRondoGameMode::Report(BestCharacter, this, ERondoContact::Body, BestContactBallLocation);
    else MatchManager->RegisterPassiveBallDeflection(BestCharacter, ContactBallLocation);

    if (bDebugPassiveCharacterBodyContact)
    {
        DrawDebugSphere(
            World,
            ContactBallLocation,
            SweepRadius,
            12,
            FColor::Orange,
            false,
            0.45f,
            0,
            1.5f
        );
        DrawDebugDirectionalArrow(
            World,
            ContactBallLocation,
            ContactBallLocation +
                OutgoingBallVelocity.GetSafeNormal() * 180.0f,
            28.0f,
            FColor::Orange,
            false,
            0.45f,
            0,
            2.0f
        );

        UE_LOG(
            LogTemp,
            Warning,
            TEXT(
                "Passive body deflection: %s | in=%.1f cm/s | out=%.1f cm/s"
            ),
            *GetNameSafe(BestCharacter),
            IncomingBallSpeed,
            OutgoingBallVelocity.Size()
        );
    }
}

float ASoccerBall::GetBallRadiusCm() const
{
    if (BallMesh == nullptr)
    {
        return 22.0f;
    }

    return FMath::Max(1.0f, BallMesh->Bounds.SphereRadius);
}

FVector ASoccerBall::GetBallPhysicsVelocity() const
{
    if (BallMesh == nullptr)
    {
        return FVector::ZeroVector;
    }

    return BallMesh->GetPhysicsLinearVelocity();
}

bool ASoccerBall::IsNearGroundForPrediction() const
{
    if (BallMesh == nullptr || !BallMesh->IsSimulatingPhysics())
    {
        return false;
    }

    const FVector CurrentVelocity =
        BallMesh->GetPhysicsLinearVelocity();

    return
        bHasCachedPredictionGround &&
        bCachedBallIsNearGround &&
        FMath::Abs(CurrentVelocity.Z) <=
        FMath::Max(0.0f, GroundTrajectoryMaxVerticalSpeed);
}

int32 ASoccerBall::GetTrajectoryRevision() const
{
    return static_cast<int32>(TrajectoryRevision);
}

bool ASoccerBall::IsAvailableForTrajectoryPrediction() const
{
    return
        BallMesh != nullptr &&
        BallMesh->IsSimulatingPhysics() &&
        !bPredictionPossessed;
}

void ASoccerBall::MarkTrajectoryChanged()
{
    ++TrajectoryRevision;

    if (TrajectoryRevision == 0)
    {
        TrajectoryRevision = 1;
    }

    CachedTrajectoryFrame = TNumericLimits<uint64>::Max();
    CachedTrajectoryRevision = 0;
    bCachedTrajectoryValid = false;
    CachedTrajectorySamples.Reset();
    if (TurnBallTrace34221.bActive)
    {
        ++TurnBallTrace34221.Revisions;
        TraceTurnBallEvent34221(TEXT("REV"), nullptr, TurnBallTrace34221.LastVelocity, GetBallPhysicsVelocity());
    }
}

bool ASoccerBall::BuildPredictedGroundTrajectory(
    float MaxPredictionTime,
    float SampleInterval,
    TArray<FSoccerBallTrajectorySample>& OutSamples
) const
{
    OutSamples.Reset();

    if (!IsNearGroundForPrediction())
    {
        return false;
    }

    if (!BuildPredictedTrajectory(
        MaxPredictionTime,
        SampleInterval,
        OutSamples
    ))
    {
        return false;
    }

    if (OutSamples.Num() <= 0 || !OutSamples[0].bNearGround)
    {
        OutSamples.Reset();
        return false;
    }

    return true;
}

bool ASoccerBall::BuildPredictedTrajectory(
    float MaxPredictionTime,
    float SampleInterval,
    TArray<FSoccerBallTrajectorySample>& OutSamples
) const
{
    return BuildPredictedTrajectoryInternal(MaxPredictionTime, SampleInterval, OutSamples, nullptr);
}

bool ASoccerBall::BuildPredictedTrajectoryInternal(
    float MaxPredictionTime, float SampleInterval,
    TArray<FSoccerBallTrajectorySample>& OutSamples, const FVector* HypotheticalLaunchVelocity,
    bool bUseLiveCache) const
{
    OutSamples.Reset();
    const bool bPreview = HypotheticalLaunchVelocity != nullptr;

    if (BallMesh == nullptr || (!bPreview && !IsAvailableForTrajectoryPrediction()))
    {
        return false;
    }

    UWorld* World = GetWorld();

    if (World == nullptr)
    {
        return false;
    }

    bool bPredictionHasGround = bHasCachedPredictionGround;
    float PredictionGroundZ = CachedPredictionGroundZ;

    if (!bPredictionHasGround)
    {
        FCollisionQueryParams GroundQueryParams;
        GroundQueryParams.AddIgnoredActor(this);

        FHitResult GroundHit;
        const FVector BallLocation = GetActorLocation();

        bPredictionHasGround = World->LineTraceSingleByChannel(
            GroundHit,
            BallLocation,
            BallLocation - FVector::UpVector *
                FMath::Max(GroundCheckDistance, PredictionGroundProbeDistance),
            ECC_Visibility,
            GroundQueryParams
        );

        if (bPredictionHasGround)
        {
            PredictionGroundZ = GroundHit.ImpactPoint.Z;
        }
    }

    const float SafeMaxPredictionTime =
        FMath::Clamp(MaxPredictionTime, 0.0f, 10.0f);

    if (SafeMaxPredictionTime <= KINDA_SMALL_NUMBER)
    {
        return false;
    }

    const float SafeSampleInterval =
        FMath::Clamp(SampleInterval, 0.02f, 0.50f);

    const bool bCanReuseCachedTrajectory =
        bUseLiveCache && !bPreview && CachedTrajectoryFrame == GFrameCounter &&
        CachedTrajectoryRevision == TrajectoryRevision &&
        FMath::IsNearlyEqual(
            CachedTrajectoryMaxTime,
            SafeMaxPredictionTime,
            KINDA_SMALL_NUMBER
        ) &&
        FMath::IsNearlyEqual(
            CachedTrajectorySampleInterval,
            SafeSampleInterval,
            KINDA_SMALL_NUMBER
        );

    if (bCanReuseCachedTrajectory)
    {
        OutSamples = CachedTrajectorySamples;
        return bCachedTrajectoryValid;
    }

    const float SafeSimulationStep =
        FMath::Clamp(
            PredictionSimulationStep,
            0.002f,
            SafeSampleInterval
        );

    const float BallRadius = GetBallRadiusCm();
    const float SweepRadius = FMath::Max(1.0f, BallRadius * 0.90f);
    const float GroundContactZ =
        PredictionGroundZ + BallRadius;

    FVector SimulatedLocation = GetActorLocation();
    FVector SimulatedVelocity = bPreview ? *HypotheticalLaunchVelocity : BallMesh->GetPhysicsLinearVelocity();
    float SimulatedAngularSpeed = bPreview ? 0.0f : BallMesh->GetPhysicsAngularVelocityInDegrees().Size();

    const float GravityZ = World->GetGravityZ();

    FCollisionQueryParams QueryParams(
        SCENE_QUERY_STAT(SoccerBallTrajectoryPrediction),
        false,
        this
    );
    QueryParams.AddIgnoredActor(this);

    FCollisionObjectQueryParams ObjectQueryParams;
    ObjectQueryParams.AddObjectTypesToQuery(ECC_WorldStatic);
    ObjectQueryParams.AddObjectTypesToQuery(ECC_WorldDynamic);
    ObjectQueryParams.AddObjectTypesToQuery(ECC_PhysicsBody);

    const FCollisionShape BallShape =
        FCollisionShape::MakeSphere(SweepRadius);

    auto IsNearGround =
        [this, bPredictionHasGround, PredictionGroundZ](
            const FVector& Location
        )
        {
            return
                bPredictionHasGround &&
                Location.Z - PredictionGroundZ <=
                GroundCheckDistance;
        };

    auto AddSample =
        [&OutSamples](
            float TimeFromNow,
            const FVector& Location,
            const FVector& Velocity,
            bool bBallStopped,
            bool bNearGround,
            bool bAfterBounce,
            bool bHitObstacle,
            bool bTrajectoryTerminated,
            int32 BounceCount,
            const FVector& LastImpactNormal
        )
        {
            FSoccerBallTrajectorySample Sample;
            Sample.TimeFromNow = TimeFromNow;
            Sample.Location = Location;
            Sample.Velocity = Velocity;
            Sample.bBallStopped = bBallStopped;
            Sample.bNearGround = bNearGround;
            Sample.bAfterBounce = bAfterBounce;
            Sample.bHitObstacle = bHitObstacle;
            Sample.bTrajectoryTerminated = bTrajectoryTerminated;
            Sample.BounceCount = BounceCount;
            Sample.LastImpactNormal = LastImpactNormal;
            OutSamples.Add(Sample);
        };

    bool bBallStopped =
        IsNearGround(SimulatedLocation) &&
        SimulatedVelocity.Size2D() <= StopRollingSpeedThreshold &&
        FMath::Abs(SimulatedVelocity.Z) <=
        PredictionMinimumVerticalBounceSpeed &&
        SimulatedAngularSpeed <= StopSpinningSpeedThreshold;

    if (bBallStopped)
    {
        SimulatedVelocity = FVector::ZeroVector;
        SimulatedAngularSpeed = 0.0f;

        if (bPredictionHasGround)
        {
            SimulatedLocation.Z =
                FMath::Max(SimulatedLocation.Z, GroundContactZ);
        }
    }

    int32 BounceCount = 0;
    bool bTrajectoryTerminated = false;
    FVector LastImpactNormal = FVector::ZeroVector;

    AddSample(
        0.0f,
        SimulatedLocation,
        SimulatedVelocity,
        bBallStopped,
        IsNearGround(SimulatedLocation),
        false,
        false,
        false,
        BounceCount,
        LastImpactNormal
    );

    float SimulatedTime = 0.0f;
    float NextSampleTime =
        FMath::Min(SafeSampleInterval, SafeMaxPredictionTime);

    bool bBounceSinceLastSample = false;
    bool bObstacleHitSinceLastSample = false;

    while (
        SimulatedTime < SafeMaxPredictionTime &&
        !bTrajectoryTerminated
    )
    {
        const float TargetSampleTime =
            FMath::Min(NextSampleTime, SafeMaxPredictionTime);

        while (
            SimulatedTime < TargetSampleTime - KINDA_SMALL_NUMBER &&
            !bTrajectoryTerminated
        )
        {
            const float StepTime =
                FMath::Min(
                    SafeSimulationStep,
                    TargetSampleTime - SimulatedTime
                );

            if (!bBallStopped)
            {
                const bool bNearGroundBeforeStep =
                    IsNearGround(SimulatedLocation);

                /*
                 * Estar geométricamente cerca del césped no convierte una
                 * pelota que está subiendo/bajando rápido en una pelota
                 * terrestre. Esto mantiene el lanzamiento aéreo bajo
                 * AirLinearDamping desde su primer paso y replica Tick().
                 */
                const bool bUseGroundDamping =
                    bNearGroundBeforeStep &&
                    FMath::Abs(SimulatedVelocity.Z) <=
                    FMath::Max(
                        0.0f,
                        GroundTrajectoryMaxVerticalSpeed
                    );

                const float LinearDamping =
                    bUseGroundDamping
                    ? GroundLinearDamping
                    : AirLinearDamping;

                const float AngularDamping =
                    bUseGroundDamping
                    ? GroundAngularDamping
                    : AirAngularDamping;

                SimulatedVelocity.Z += GravityZ * StepTime;

                SimulatedVelocity *= FMath::Exp(
                    -FMath::Max(0.0f, LinearDamping) * StepTime
                );

                SimulatedAngularSpeed *= FMath::Exp(
                    -FMath::Max(0.0f, AngularDamping) * StepTime
                );

                float RemainingStepTime = StepTime;
                int32 CollisionIteration = 0;

                while (
                    RemainingStepTime > KINDA_SMALL_NUMBER &&
                    CollisionIteration <
                    FMath::Max(1, PredictionMaximumCollisionIterationsPerStep)
                )
                {
                    ++CollisionIteration;

                    const FVector IntendedLocation =
                        SimulatedLocation +
                        SimulatedVelocity * RemainingStepTime;

                    FHitResult Hit;
                    const bool bHit = World->SweepSingleByObjectType(
                        Hit,
                        SimulatedLocation,
                        IntendedLocation,
                        FQuat::Identity,
                        ObjectQueryParams,
                        BallShape,
                        QueryParams
                    );

                    if (!bHit || !Hit.bBlockingHit)
                    {
                        SimulatedLocation = IntendedLocation;
                        RemainingStepTime = 0.0f;
                        break;
                    }

                    FVector ImpactNormal = Hit.ImpactNormal.GetSafeNormal();

                    if (ImpactNormal.IsNearlyZero())
                    {
                        ImpactNormal = -SimulatedVelocity.GetSafeNormal();
                    }

                    LastImpactNormal = ImpactNormal;
                    SimulatedLocation =
                        Hit.Location +
                        ImpactNormal * FMath::Max(0.0f, PredictionCollisionSkin);

                    const bool bGroundImpact =
                        ImpactNormal.Z >= 0.55f;

                    const UPrimitiveComponent* HitComponent =
                        Hit.Component.Get();

                    if (IsGoalNetComponent(HitComponent))
                    {
                        const float VelocityAlongNormal =
                            FVector::DotProduct(
                                SimulatedVelocity,
                                ImpactNormal
                            );

                        const FVector NormalVelocity =
                            ImpactNormal * VelocityAlongNormal;

                        const FVector TangentialVelocity =
                            SimulatedVelocity - NormalVelocity;

                        SimulatedVelocity =
                            TangentialVelocity * GoalNetSideVelocityRetention +
                            NormalVelocity * GoalNetForwardVelocityRetention;

                        SimulatedVelocity.Z *=
                            GoalNetUpVelocityRetention;

                        SimulatedVelocity =
                            SimulatedVelocity.GetClampedToMaxSize(
                                FMath::Max(0.0f, GoalNetMaxSpeedAfterHit)
                            );

                        SimulatedAngularSpeed *=
                            FMath::Clamp(
                                GoalNetAngularVelocityRetention,
                                0.0f,
                                1.0f
                            );

                        bObstacleHitSinceLastSample = true;
                        bTrajectoryTerminated = true;
                        RemainingStepTime = 0.0f;
                    }
                    else
                    {
                        const float VelocityAlongNormal =
                            FVector::DotProduct(
                                SimulatedVelocity,
                                ImpactNormal
                            );

                        if (VelocityAlongNormal < 0.0f)
                        {
                            const FVector TangentialVelocity =
                                SimulatedVelocity -
                                ImpactNormal * VelocityAlongNormal;

                            const float NormalSpeedIntoSurface =
                                -VelocityAlongNormal;

                            bool bProducedBounce = false;

                            if (bGroundImpact)
                            {
                                FVector NewNormalVelocity =
                                    ImpactNormal *
                                    NormalSpeedIntoSurface *
                                    FMath::Clamp(
                                        PredictionGroundBounceVelocityRetention,
                                        0.0f,
                                        1.0f
                                    );

                                if (
                                    NormalSpeedIntoSurface <
                                    PredictionMinimumVerticalBounceSpeed
                                )
                                {
                                    NewNormalVelocity = FVector::ZeroVector;
                                }
                                else
                                {
                                    bProducedBounce = true;
                                }

                                SimulatedVelocity =
                                    TangentialVelocity *
                                    SoccerPredictionRolling34222::TangentialRetention(
                                        bUsePredictionRollingContact34222, bProducedBounce,
                                        PredictionGroundTangentialVelocityRetention) +
                                    NewNormalVelocity;
                            }
                            else
                            {
                                SimulatedVelocity =
                                    TangentialVelocity *
                                    FMath::Clamp(
                                        PredictionObstacleTangentialVelocityRetention,
                                        0.0f,
                                        1.0f
                                    ) +
                                    ImpactNormal *
                                    NormalSpeedIntoSurface *
                                    FMath::Clamp(
                                        PredictionObstacleBounceVelocityRetention,
                                        0.0f,
                                        1.0f
                                    );

                                bObstacleHitSinceLastSample = true;
                                bProducedBounce = true;
                            }

                            if (bProducedBounce)
                            {
                                ++BounceCount;
                                bBounceSinceLastSample = true;
                            }
                        }
                    }

                    const float RemainingFraction =
                        FMath::Clamp(1.0f - Hit.Time, 0.0f, 1.0f);

                    RemainingStepTime *= RemainingFraction;

                    if (Hit.Time <= KINDA_SMALL_NUMBER)
                    {
                        RemainingStepTime *= 0.5f;
                    }

                    if (
                        BounceCount >
                        FMath::Max(0, PredictionMaximumBounceCount)
                    )
                    {
                        SimulatedVelocity = FVector::ZeroVector;
                        SimulatedAngularSpeed = 0.0f;
                        bBallStopped = true;
                        bTrajectoryTerminated = true;
                        break;
                    }
                }

                /* Respaldo para campos planos si el sweep no detecta el cesped. */
                if (
                    bPredictionHasGround &&
                    SimulatedLocation.Z < GroundContactZ
                )
                {
                    SimulatedLocation.Z = GroundContactZ;

                    if (SimulatedVelocity.Z < 0.0f)
                    {
                        const float DownwardSpeed = -SimulatedVelocity.Z;

                        const bool bGroundBounce34222 = SoccerPredictionRolling34222::IsBounce(
                            DownwardSpeed, PredictionMinimumVerticalBounceSpeed);
                        const float TangentialRetention34222 = SoccerPredictionRolling34222::TangentialRetention(
                            bUsePredictionRollingContact34222, bGroundBounce34222,
                            PredictionGroundTangentialVelocityRetention);
                        SimulatedVelocity.X *= TangentialRetention34222;
                        SimulatedVelocity.Y *= TangentialRetention34222;

                        if (
                            DownwardSpeed >=
                            PredictionMinimumVerticalBounceSpeed
                        )
                        {
                            SimulatedVelocity.Z =
                                DownwardSpeed *
                                FMath::Clamp(
                                    PredictionGroundBounceVelocityRetention,
                                    0.0f,
                                    1.0f
                                );

                            ++BounceCount;
                            bBounceSinceLastSample = true;
                            LastImpactNormal = FVector::UpVector;
                        }
                        else
                        {
                            SimulatedVelocity.Z = 0.0f;
                        }
                    }
                }

                const bool bNearGroundAfterStep =
                    IsNearGround(SimulatedLocation);

                if (
                    bNearGroundAfterStep &&
                    SimulatedVelocity.Size2D() <= StopRollingSpeedThreshold &&
                    FMath::Abs(SimulatedVelocity.Z) <=
                    PredictionMinimumVerticalBounceSpeed &&
                    SimulatedAngularSpeed <= StopSpinningSpeedThreshold
                )
                {
                    SimulatedVelocity = FVector::ZeroVector;
                    SimulatedAngularSpeed = 0.0f;
                    bBallStopped = true;

                    if (bPredictionHasGround)
                    {
                        SimulatedLocation.Z =
                            FMath::Max(
                                SimulatedLocation.Z,
                                GroundContactZ
                            );
                    }
                }
            }

            SimulatedTime += StepTime;
        }

        SimulatedTime = TargetSampleTime;

        AddSample(
            TargetSampleTime,
            SimulatedLocation,
            SimulatedVelocity,
            bBallStopped,
            IsNearGround(SimulatedLocation),
            bBounceSinceLastSample,
            bObstacleHitSinceLastSample,
            bTrajectoryTerminated,
            BounceCount,
            LastImpactNormal
        );

        bBounceSinceLastSample = false;
        bObstacleHitSinceLastSample = false;

        if (
            TargetSampleTime >=
            SafeMaxPredictionTime - KINDA_SMALL_NUMBER
        )
        {
            break;
        }

        NextSampleTime += SafeSampleInterval;
    }

    if (bPreview || !bUseLiveCache)
    {
        return OutSamples.Num() > 0;
    }

    CachedTrajectoryFrame = GFrameCounter;
    CachedTrajectoryRevision = TrajectoryRevision;
    CachedTrajectoryMaxTime = SafeMaxPredictionTime;
    CachedTrajectorySampleInterval = SafeSampleInterval;
    CachedTrajectorySamples = OutSamples;
    bCachedTrajectoryValid = OutSamples.Num() > 0;

    return bCachedTrajectoryValid;
}

#if WITH_EDITOR && WITH_EDITORONLY_DATA
namespace
{
    const TCHAR* BallAuditKindUC64(const AActor* OtherActorUC64,bool bGround,bool bNet)
    {
        if (Cast<AThirdPersonCppCharacter>(OtherActorUC64)) return TEXT("HUMAN");
        if (Cast<ASoccerAICharacter>(OtherActorUC64)) return TEXT("BOT");
        if (Cast<ASoccerCharacterBase>(OtherActorUC64)) return TEXT("PLAYER");
        if (bNet) return TEXT("NET");
        if (bGround) return TEXT("GROUND_LIKE");
        return OtherActorUC64?TEXT("WORLD_OR_OTHER"):TEXT("UNKNOWN");
    }
}

void ASoccerBall::ArmPassAuditUC662(ASoccerAICharacter* PasserUC662,ASoccerCharacterBase* ReceiverUC662,
    const FVector& TargetUC662,const TCHAR* RouteUC662,bool bRetryUC662)
{
    auto& A=PendingPassUC662;
    A=FPassAuditUC662();
    if (!IsValid(PasserUC662)||!IsValid(ReceiverUC662)||!CanAuditBallUC64()) return;
    A.Passer=PasserUC662;
    A.Receiver=ReceiverUC662;
    A.Route=RouteUC662;
    A.Target=TargetUC662;
    A.Start=GetWorld()->GetTimeSeconds();
    A.Serial=GetTargetKickLaunchSerial();
    A.bRetry=bRetryUC662;
    A.bActive=true;
}

// Observe first actual control, independently of the short self-hit window.
// An intervening launch or rule touch alone never credits a completed pass.
void ASoccerBall::SamplePassAuditUC662(bool bNextUC662,const ASoccerCharacterBase* NextUC662)
{
    auto& A=LivePassUC662;
    if (!A.bActive) return;
    ASoccerAICharacter* FromUC662=A.Passer.Get();
    ASoccerCharacterBase* ToUC662=A.Receiver.Get();
    if (!CanAuditBallUC64()||!IsValid(FromUC662))
    {
        A=FPassAuditUC662();
        return;
    }
    const float AgeUC662=GetWorld()->GetTimeSeconds()-A.Start;
    const auto* M=IsValid(CachedMatchManager)&&CachedMatchManager->GetSoccerBall()==this?
        CachedMatchManager:nullptr;
    const ASoccerCharacterBase* HolderUC662=M?M->GetPossessingCharacter():nullptr;
    const ASoccerCharacterBase* TouchUC662=M?M->GetLastTouchCharacter():nullptr;
    const auto EmitUC662=[&](const TCHAR* ResultUC662)
    {
        SOCCER_TRACE_EVENT83(FromUC662,0,INDEX_NONE,TEXT("BALL_UC662_PASS"),
            FString::Printf(TEXT("launchId=%u launchSerial=%u result=%s route=%s retry=%d elapsedS=%.6f bot=%s receiver=%s owner=%s lastTouch=%s nextKicker=%s nextTeam=%d botTeam=%d target=%s receiverPos=%s ball=%s"),
                A.Id,A.Serial,ResultUC662,*A.Route,A.bRetry?1:0,AgeUC662,*FromUC662->GetName(),
                *GetNameSafe(ToUC662),*GetNameSafe(HolderUC662),*GetNameSafe(TouchUC662),
                *GetNameSafe(NextUC662),IsValid(NextUC662)?static_cast<int32>(NextUC662->GetTeam()):-1,
                static_cast<int32>(FromUC662->GetTeam()),*A.Target.ToString(),
                *(ToUC662?ToUC662->GetActorLocation():FVector::ZeroVector).ToString(),*GetActorLocation().ToString()));
    };
    if (!bNextUC662&&A.Frame==GFrameCounter)
    {
        A.bReleased=!FromUC662->IsAIPossessingBall()||FromUC662->GetControlledAIBall()!=this;
        EmitUC662(TEXT("BEGIN"));
        return;
    }
    const TCHAR* EndUC662=nullptr;
    if (!IsValid(ToUC662)||AgeUC662<0.f) EndUC662=TEXT("INVALIDATED");
    else if (AgeUC662>2.25f) EndUC662=TEXT("TIMEOUT");
    else if (M&&(M->GetMatchPlayState()!=ESoccerMatchPlayState::Playing||
        !M->IsMatchPeriodGameplayActive()||M->IsHalfTimeFieldTransitionActive())) EndUC662=TEXT("STOPPAGE");
    else if (bNextUC662) EndUC662=TEXT("NEXT_LAUNCH");
    else if (!M) EndUC662=TEXT("NO_MANAGER");
    else
    {
        if (!A.bTouch&&IsValid(TouchUC662)&&TouchUC662!=FromUC662)
        {
            A.bTouch=true;
            EmitUC662(TEXT("OTHER_RULE_TOUCH"));
        }
        bool bControlUC662=false;
        if (IsValid(HolderUC662))
        {
            if (const auto* AIUC662=Cast<ASoccerAICharacter>(HolderUC662))
                bControlUC662=AIUC662->IsAIPossessingBall()&&AIUC662->GetControlledAIBall()==this;
            else if (const auto* HumanUC662=Cast<AThirdPersonCppCharacter>(HolderUC662))
                bControlUC662=HumanUC662->HasHumanLogicalBallControl();
            else bControlUC662=HolderUC662->GetSoccerIsPossessingBall();
        }
        if (!bControlUC662) A.bReleased=true;
        else if (HolderUC662==ToUC662) EndUC662=TEXT("RECEIVED");
        else if (HolderUC662!=FromUC662)
            EndUC662=HolderUC662->GetTeam()==FromUC662->GetTeam()?TEXT("TEAMMATE"):TEXT("INTERCEPTED");
        else if (A.bReleased) EndUC662=TEXT("REGAINED");
    }
    if (EndUC662)
    {
        EmitUC662(EndUC662);
        A=FPassAuditUC662();
    }
}

// Editor-only observer. Never advance a montage, refresh bones or drive the ball.
namespace
{
    float SignedShotAngleUC68(const FVector& A,const FVector& B)
    {
        if (A.Size2D()<0.01f || B.Size2D()<0.01f) return -999.f;
        return FMath::RadiansToDegrees(FMath::Atan2(A.X*B.Y-A.Y*B.X,A.X*B.X+A.Y*B.Y));
    }

    int32 DueShotSampleUC68(float Age,int32 Next)
    {
        const int32 Due=Age>=0.4f?2:(Age>=0.2f?1:(Age>=0.1f?0:-1));
        return Due>=Next?Due:-1;
    }

    float FootCenterUC68(USkeletalMeshComponent* M,bool bLeft,const FVector& Center,int32& Mode)
    {
        Mode=0;
        if (!M) return -1.f;
        FName Foot(bLeft?TEXT("LeftFoot"):TEXT("RightFoot"));
        FName Toe(bLeft?TEXT("LeftToeBase"):TEXT("RightToeBase"));
        if (M->GetBoneIndex(Foot)==INDEX_NONE) Foot=FName(bLeft?TEXT("foot_l"):TEXT("foot_r"));
        if (M->GetBoneIndex(Toe)==INDEX_NONE) Toe=FName(bLeft?TEXT("ball_l"):TEXT("ball_r"));
        if (M->GetBoneIndex(Foot)==INDEX_NONE) return -1.f;
        Mode=1;
        const FVector Start=M->GetBoneLocation(Foot);
        if (M->GetBoneIndex(Toe)==INDEX_NONE) return FVector::Dist(Start,Center);
        Mode=2;
        return FVector::Dist(Center,FMath::ClosestPointOnSegment(Center,Start,M->GetBoneLocation(Toe)));
    }
}

void ASoccerBall::ArmShotUC68(ASoccerCharacterBase* Shooter68,const TCHAR* Path68,const FVector& Aim68,
    float Input68,float Delay68,float Charge68,const FVector* Pose68,const FVector* Contact68,float Impact68)
{
    if (!CanAuditBallUC64() || !CVarShotAuditUC68.GetValueOnGameThread() || !IsValid(Shooter68)) return;
    ASoccerCharacterBase* T68=GetBallAuditTransportUC64(Shooter68);
    if (!T68) return;
    uint32 Replaced68=0;
    for (int32 I68=OrdersUC68.Num()-1;I68>=0;--I68)
        if (OrdersUC68[I68].Shooter.Get()==Shooter68)
        {
            Replaced68=OrdersUC68[I68].Id;
            OrdersUC68.RemoveAtSwap(I68,1,false);
        }
    FShotOrderUC68 O68;
    O68.Shooter=Shooter68;
    O68.Id=++OrderSequenceUC68;
    O68.Path=Path68;
    O68.Start=GetWorld()->GetTimeSeconds();
    O68.Delay=FMath::Max(0.f,Delay68);
    O68.Input=Input68;
    O68.Charge=Charge68;
    O68.Aim=Aim68;
    if (Pose68 && Contact68 && Impact68>=0.f)
    {
        O68.Pose=*Pose68;
        O68.Contact=*Contact68;
        O68.Impact=Impact68;
    }
    OrdersUC68.Add(O68);
    SOCCER_TRACE_EVENT83(T68,0,INDEX_NONE,TEXT("BALL_UC68_ARM"),
        FString::Printf(TEXT("orderId=%u replaced=%u shooter=%s path=%s startS=%.6f delayS=%.6f aim=%s input=%.3f charge=%.3f player=%s vel=%s ball=%s ballVel=%s nativeAtS=%.6f"),
        O68.Id,Replaced68,*Shooter68->GetName(),Path68,O68.Start,O68.Delay,*Aim68.ToString(),Input68,Charge68,
        *Shooter68->GetActorLocation().ToString(),*Shooter68->GetVelocity().ToString(),*GetActorLocation().ToString(),
        *GetBallPhysicsVelocity().ToString(),O68.Impact));
}

void ASoccerBall::TurnSourceUC68(ASoccerCharacterBase* Shooter68,bool bNotify68)
{
    for (auto& O68:OrdersUC68)
        if (O68.Shooter.Get()==Shooter68 && O68.Path==TEXT("HUMAN_TURN")) O68.Notify=bNotify68?1:0;
}

void ASoccerBall::CloseOrdersUC68(bool bAll68)
{
    const float Now68=GetWorld()->GetTimeSeconds();
    for (int32 I68=OrdersUC68.Num()-1;I68>=0;--I68)
    {
        const auto& O68=OrdersUC68[I68];
        if (!bAll68 && O68.Shooter.IsValid() && Now68>=O68.Start && Now68-O68.Start<=O68.Delay+0.4f) continue;
        if (ASoccerCharacterBase* T68=GetBallAuditTransportUC64(O68.Shooter.Get()))
        {
            SOCCER_TRACE_EVENT83(T68,0,INDEX_NONE,TEXT("BALL_UC68_UNPAIRED"),
                FString::Printf(TEXT("orderId=%u elapsedS=%.6f reason=%s"),O68.Id,Now68-O68.Start,
                bAll68?TEXT("OTHER_LAUNCH"):TEXT("EXPIRED_OR_INVALID")));
        }
        OrdersUC68.RemoveAtSwap(I68,1,false);
    }
}

void ASoccerBall::TickShotsUC68()
{
    if (!CanAuditBallUC64() || !CVarShotAuditUC68.GetValueOnGameThread())
    {
        if (ReachUC681.Id) ReachUC681=FWindowUC681();
        HistoryUC68.Reset();
        OrdersUC68.Reset();
        FollowUC68.Reset();
        LastSampleUC68=-1.f;
        return;
    }
    const float Now68=GetWorld()->GetTimeSeconds();
    CloseOrdersUC68(false);
    if (LastSampleUC68<0.f || Now68-LastSampleUC68>=0.04f || Now68<LastSampleUC68)
    {
        LastSampleUC68=Now68;
        for (int32 I68=HistoryUC68.Num()-1;I68>=0;--I68)
            if (Now68-HistoryUC68[I68].At>0.24f || Now68<HistoryUC68[I68].At)
                HistoryUC68.RemoveAtSwap(I68,1,false);
        FShotSampleUC68 S68;
        S68.At=Now68;
        S68.Id=LaunchSequenceUC64;
        S68.BallPos=GetActorLocation();
        S68.BallVel=GetBallPhysicsVelocity();
        for (TActorIterator<ASoccerCharacterBase> It68(GetWorld());It68;++It68)
        {
            if (!IsValid(*It68) || !It68->HasActorBegunPlay()) continue;
            S68.Shooter=*It68;
            S68.Pos=It68->GetActorLocation();
            S68.Vel=It68->GetVelocity();
            HistoryUC68.Add(S68);
        }
    }
    for (int32 I68=FollowUC68.Num()-1;I68>=0;--I68)
    {
        auto& S68=FollowUC68[I68];
        const float Age68=Now68-S68.At;
        const int32 Due68=DueShotSampleUC68(Age68,S68.Next);
        if (Due68<0) continue;
        ASoccerCharacterBase* K68=S68.Shooter.Get();
        ASoccerCharacterBase* T68=GetBallAuditTransportUC64(K68);
        if (T68)
        {
            const FVector BallDelta68=GetActorLocation()-S68.BallPos;
            const FVector Dir68=S68.BallVel.GetSafeNormal2D();
            SOCCER_TRACE_EVENT83(T68,0,INDEX_NONE,TEXT("BALL_UC68_FOLLOW"),
                FString::Printf(TEXT("launchId=%u expectedMs=%d elapsedS=%.6f skipped=%d sameLaunch=%d playerSpeed=%.3f playerTravel=%.3f playerForward=%.3f ball=%s ballVel=%s ballForward=%.3f ballSide=%.3f"),
                S68.Id,100<<Due68,Age68,Due68-S68.Next,S68.Id==LaunchSequenceUC64?1:0,
                K68?K68->GetVelocity().Size2D():-1.f,K68?FVector::Dist2D(K68->GetActorLocation(),S68.Pos):-1.f,
                K68?FVector::DotProduct(K68->GetActorLocation()-S68.Pos,Dir68):-999.f,
                *GetActorLocation().ToString(),*GetBallPhysicsVelocity().ToString(),FVector::DotProduct(BallDelta68,Dir68),
                Dir68.X*BallDelta68.Y-Dir68.Y*BallDelta68.X));
        }
        S68.Next=Due68+1;
        if (S68.Next==3) FollowUC68.RemoveAtSwap(I68,1,false);
    }
}

void ASoccerBall::ShotLaunchUC68(const FVector& Exec68,const FVector& Calc68,float Flight68,float Requested68)
{
    const auto& W68=WindowUC64;
    ASoccerCharacterBase* K68=W68.Kicker.Get();
    ASoccerCharacterBase* T68=GetBallAuditTransportUC64(K68);
    if (!T68 || !K68) return;
    FShotSampleUC68 S68;
    S68.At=GetWorld()->GetTimeSeconds();
    S68.Id=W68.Timeline.Id;
    S68.Shooter=K68;
    S68.Pos=K68->GetActorLocation();
    S68.Vel=K68->GetVelocity();
    S68.BallPos=W68.Origin;
    S68.BallVel=W68.LaunchVelocity;
    FollowUC68.Add(S68);

    CloseOrdersUC68(false);
    FShotOrderUC68 O68;
    for (int32 I68=OrdersUC68.Num()-1;I68>=0;--I68)
    {
        if (OrdersUC68[I68].Shooter.Get()!=K68) continue;
        O68=OrdersUC68[I68];
        OrdersUC68.RemoveAtSwap(I68,1,false);
        break;
    }
    const float Age68=O68.Id?S68.At-O68.Start:-1.f;
    SOCCER_TRACE_EVENT83(T68,0,INDEX_NONE,TEXT("BALL_UC68_CONTACT"),
        FString::Printf(TEXT("launchId=%u orderId=%u shooter=%s path=%s route=%s method=%s frame=%llu elapsedS=%.6f delayS=%.6f timingErrorS=%.6f player=%s vel=%s yaw=%.3f ball=%s"),
        S68.Id,O68.Id,*K68->GetName(),O68.Id?*O68.Path:TEXT("UNKNOWN"),*W68.Route,*W68.Method,
        static_cast<unsigned long long>(W68.Frame),Age68,O68.Id?O68.Delay:-1.f,O68.Id?Age68-O68.Delay:-999.f,
        *S68.Pos.ToString(),*S68.Vel.ToString(),K68->GetActorRotation().Yaw,*S68.BallPos.ToString()));
    SOCCER_TRACE_EVENT83(T68,0,INDEX_NONE,TEXT("BALL_UC68_POWER"),
        FString::Printf(TEXT("launchId=%u orderId=%u charge=%.3f input=%.3f requested=%.3f execValid=%d execTarget=%s flightS=%.6f calculated=%s calcXY=%.3f applied=%s appliedXY=%.3f aimErrorDeg=%.4f execErrorDeg=%.4f"),
        S68.Id,O68.Id,O68.Charge,O68.Input,Requested68,Flight68>=0.f?1:0,*Exec68.ToString(),Flight68,
        *Calc68.ToString(),Flight68>=0.f?Calc68.Size2D():-1.f,*S68.BallVel.ToString(),S68.BallVel.Size2D(),
        O68.Id?SignedShotAngleUC68(O68.Aim-S68.BallPos,S68.BallVel):-999.f,
        Flight68>=0.f?SignedShotAngleUC68(Exec68-S68.BallPos,S68.BallVel):-999.f));

    const FShotSampleUC68* Best68=nullptr;
    float Delta68=-1.f;
    for (const auto& H68:HistoryUC68)
    {
        const float Dt68=S68.At-H68.At;
        if (H68.Shooter.Get()==K68 && Dt68>=0.05f && Dt68<=0.20f &&
            FMath::Abs(Dt68-0.10f)<FMath::Abs(Delta68-0.10f))
        {
            Best68=&H68;
            Delta68=Dt68;
        }
    }
    const FVector Linear68=Best68?Best68->Pos+Best68->Vel*Delta68:FVector::ZeroVector;
    const FVector BallLinear68=Best68?Best68->BallPos+Best68->BallVel*Delta68:FVector::ZeroVector;
    const bool bNative68=O68.Impact>=0.f;
    SOCCER_TRACE_EVENT83(T68,0,INDEX_NONE,TEXT("BALL_UC68_POSE"),
        FString::Printf(TEXT("launchId=%u linearDtS=%.6f linearInterveningLaunch=%d linearPlayer=%s linearBall=%s linearPlayerErrXY=%.3f linearBallErrXY=%.3f nativeValid=%d nativePlayer=%s nativeBall=%s nativePlayerErrXY=%.3f nativeBallErrXY=%.3f nativeTimeErrS=%.6f"),
        S68.Id,Delta68,Best68?(Best68->Id+1u==S68.Id?0:1):-1,*Linear68.ToString(),*BallLinear68.ToString(),Best68?FVector::Dist2D(Linear68,S68.Pos):-1.f,
        Best68?FVector::Dist2D(BallLinear68,S68.BallPos):-1.f,bNative68?1:0,*O68.Pose.ToString(),*O68.Contact.ToString(),
        bNative68?FVector::Dist2D(O68.Pose,S68.Pos):-1.f,bNative68?FVector::Dist2D(O68.Contact,S68.BallPos):-1.f,
        bNative68?S68.At-O68.Impact:-999.f));

    USkeletalMeshComponent* M68=K68->GetMesh();
    int32 LM68=0, RM68=0;
    const float L68=FootCenterUC68(M68,true,S68.BallPos,LM68);
    const float R68=FootCenterUC68(M68,false,S68.BallPos,RM68);
    const float Radius68=GetBallRadiusCm();
    SOCCER_TRACE_EVENT83(T68,0,INDEX_NONE,TEXT("BALL_UC68_FOOT"),
        FString::Printf(TEXT("launchId=%u radius=%.3f leftMode=%d leftCenter=%.3f leftGap=%.3f rightMode=%d rightCenter=%.3f rightGap=%.3f"),
        S68.Id,Radius68,LM68,L68,LM68?L68-Radius68:-999.f,RM68,R68,RM68?R68-Radius68:-999.f));
    UAnimInstance* Anim68=M68?M68->GetAnimInstance():nullptr;
    UAnimMontage* Montage68=Anim68?Anim68->GetCurrentActiveMontage():nullptr;
    const float Cursor68=Montage68?Anim68->Montage_GetPosition(Montage68):-1.f;
    const float Rate68=Montage68?Anim68->Montage_GetPlayRate(Montage68)*Montage68->RateScale:0.f;
    float Offset68=-999.f;
    FName Marker68=NAME_None;
    if (Montage68)
    {
        for (const FAnimNotifyEvent& Event68:Montage68->Notifies)
        {
            const float D68=Cursor68-Event68.GetTriggerTime();
            if (FMath::Abs(D68)<FMath::Abs(Offset68))
            {
                Marker68=Event68.NotifyName;
                Offset68=D68;
            }
        }
    }
    SOCCER_TRACE_EVENT83(T68,0,INDEX_NONE,TEXT("BALL_UC68_ANIM"),
        FString::Printf(TEXT("launchId=%u activeMontage=%s cursorS=%.6f rate=%.4f nearestMarker=%s markerDeltaTrackS=%.6f turnFromNotify=%d"),
        S68.Id,*GetNameSafe(Montage68),Cursor68,Rate68,*Marker68.ToString(),Offset68,O68.Notify));
}

bool ASoccerBall::CanAuditBallUC64() const
{
    return SoccerTraceBridge83::Active() && CVarBallAuditUC64.GetValueOnGameThread()!=0 && GetWorld();
}

ASoccerCharacterBase* ASoccerBall::GetBallAuditTransportUC64(const AActor* Preferred)
{
    // The exporter 8.4 accepts character rows, not ball rows. In a human
    // match anchor the global ball timeline to the local human, even when
    // the actual kicker or obstacle is a bot. Never treat this anchor as
    // evidence of the kicker/last touch. In a simulation use a valid player.
    ASoccerCharacterBase* LocalUC64=Cast<ASoccerCharacterBase>(UGameplayStatics::GetPlayerPawn(this,0));
    if (IsValid(LocalUC64) && LocalUC64->IsPlayerControlled() && LocalUC64->IsLocallyControlled() &&
        LocalUC64->HasActorBegunPlay() && LocalUC64->GetWorld()==GetWorld()) return LocalUC64;
    const ASoccerCharacterBase* PreferredUC64=Cast<ASoccerCharacterBase>(Preferred);
    if (IsValid(PreferredUC64) && PreferredUC64->GetWorld()==GetWorld() && PreferredUC64->HasActorBegunPlay())
        return const_cast<ASoccerCharacterBase*>(PreferredUC64);
    if (ASoccerCharacterBase* CachedUC64=TransportUC64.Get())
        if (CachedUC64->GetWorld()==GetWorld() && CachedUC64->HasActorBegunPlay()) return CachedUC64;
    for (TActorIterator<ASoccerCharacterBase> It(GetWorld()); It; ++It)
        if (IsValid(*It) && It->HasActorBegunPlay())
        {
            TransportUC64=*It;
            return *It;
        }
    return nullptr;
}

FString ASoccerBall::BallAuditContextUC64(const ASoccerCharacterBase* Transport,const FVector& PositionUC64) const
{
    const auto& W=WindowUC64;
    const ASoccerCharacterBase* KickerUC64=W.Kicker.Get();
    const AThirdPersonCppCharacter* HumanUC64=Cast<AThirdPersonCppCharacter>(Transport);
    if (!IsValid(HumanUC64)) HumanUC64=nullptr;
    const ASoccerMatchManager* MatchUC64=IsValid(CachedMatchManager) && CachedMatchManager->GetSoccerBall()==this?
        CachedMatchManager:nullptr;
    const ASoccerCharacterBase* PossessorUC64=MatchUC64?MatchUC64->GetPossessingCharacter():nullptr;
    const ASoccerCharacterBase* LastTouchUC64=MatchUC64?MatchUC64->GetLastTouchCharacter():nullptr;
    const FString HumanStateUC64=HumanUC64?HumanUC64->DescribeBallAuditUC64(this):FString(TEXT("humanOrder=0"));
    return FString::Printf(TEXT("ballActor=%s ballPath=%s launchId=%u kickerKnown=%d kicker=%s kickerPath=%s kickerTeam=%d intent=%s route=%s method=%s launchFrame=%llu launchSerial=%u serial=%u elapsedS=%.6f launchRevision=%d kickerPos=%s kickerVel=%s kickerReach=%.6f human=%s humanPos=%s humanVel=%s humanReach=%.6f physics=%d predictionPossessed=%d possessor=%s ruleLastTouch=%s matchState=%d %s"),
        *GetName(),*GetPathName(),W.Timeline.bActive?W.Timeline.Id:0u,W.Timeline.bActive && W.bKickerKnown?1:0,
        *GetNameSafe(KickerUC64),*W.KickerPath,KickerUC64?static_cast<int32>(KickerUC64->GetTeam()):-1,
        *W.Intent,*W.Route,*W.Method,static_cast<unsigned long long>(W.Frame),W.Serial,GetTargetKickLaunchSerial(),
        W.Timeline.bActive?FMath::Max(0.f,GetWorld()->GetTimeSeconds()-W.Timeline.Start):-1.f,W.Revision,
        *(KickerUC64?KickerUC64->GetActorLocation().ToString():FVector::ZeroVector.ToString()),
        *(KickerUC64?KickerUC64->GetVelocity().ToString():FVector::ZeroVector.ToString()),
        KickerUC64?FVector::Dist2D(KickerUC64->GetActorLocation(),PositionUC64):-1.f,*GetNameSafe(HumanUC64),
        *(HumanUC64?HumanUC64->GetActorLocation().ToString():FVector::ZeroVector.ToString()),
        *(HumanUC64?HumanUC64->GetVelocity().ToString():FVector::ZeroVector.ToString()),
        HumanUC64?FVector::Dist2D(HumanUC64->GetActorLocation(),PositionUC64):-1.f,
        BallMesh && BallMesh->IsSimulatingPhysics()?1:0,bPredictionPossessed?1:0,
        *GetNameSafe(PossessorUC64),*GetNameSafe(LastTouchUC64),MatchUC64?static_cast<int32>(MatchUC64->GetMatchPlayState()):-1,
        *HumanStateUC64);
}

void ASoccerBall::ObserveBallUC64(const TCHAR* Basis)
{
    if (!CanAuditBallUC64())
    {
        // No stale launch or previous observation survives a disabled audit.
        if (WindowUC64.Timeline.bActive || ObservationUC64.bValid)
        {
            WindowUC64=FBallWindowUC64();
            ObservationUC64=FBallObservationUC64();
            HitBudgetUC64=SoccerBallAuditUC64::FHitBudget();
        }
        return;
    }
    if (!BallMesh) { ObservationUC64=FBallObservationUC64(); return; }
    ObservationUC64.bValid=true;
    ObservationUC64.Frame=GFrameCounter;
    ObservationUC64.Time=GetWorld()->GetTimeSeconds();
    ObservationUC64.Revision=GetTrajectoryRevision();
    ObservationUC64.Position=GetActorLocation();
    ObservationUC64.Velocity=GetBallPhysicsVelocity();
    ObservationUC64.Basis=Basis;
    if (ObservationUC64.Position.ContainsNaN() || ObservationUC64.Velocity.ContainsNaN()) ObservationUC64.bValid=false;
}

namespace
{
    SoccerSelfContactAuditUC65::V SelfVectorUC65(const FVector& Vec)
    {
        return SoccerSelfContactAuditUC65::V(Vec.X,Vec.Y,Vec.Z);
    }
    FVector WorldVectorUC65(const SoccerSelfContactAuditUC65::V& Vec)
    {
        return FVector(Vec.X,Vec.Y,Vec.Z);
    }
}

void ASoccerBall::BeginSelfAuditUC65()
{
    auto& W=WindowUC64;
    auto& S=W.SelfUC65;
    if (!CanAuditBallUC64() || CVarSelfAuditUC65.GetValueOnGameThread()==0) return;
    ASoccerCharacterBase* Transport=GetBallAuditTransportUC64(W.Kicker.Get());
    if (!Transport) return;
    const ASoccerCharacterBase* KickerUC65=W.Kicker.Get();
    const UCapsuleComponent* Capsule=KickerUC65?KickerUC65->GetCapsuleComponent():nullptr;
    if (!IsValid(Capsule) || !BallMesh || !BallMesh->IsSimulatingPhysics())
    {
        SOCCER_TRACE_EVENT83(Transport,0,INDEX_NONE,TEXT("BALL_UC65_PRED"),
            FString::Printf(TEXT("valid=0 reason=NO_KICKER_CAPSULE_OR_PHYSICS %s"),*BallAuditContextUC64(Transport,W.Origin)));
        return;
    }

    using namespace SoccerSelfContactAuditUC65;
    auto& I=S.Input;
    FVector AxisStart,AxisEnd;
    GetCapsuleAxisSegment(Capsule,AxisStart,AxisEnd);
    S.InitialCapsule=Capsule->GetComponentLocation();
    I.Ball=SelfVectorUC65(W.Origin);
    I.Velocity=SelfVectorUC65(W.LaunchVelocity);
    I.AxisA=SelfVectorUC65(AxisStart);
    I.AxisB=SelfVectorUC65(AxisEnd);
    I.PlayerVelocity=SelfVectorUC65(KickerUC65->GetVelocity());
    const float RadiusUC65=GetBallRadiusCm();
    I.Radius=Capsule->GetScaledCapsuleRadius()+FMath::Max(1.f,RadiusUC65*
        FMath::Clamp(PassiveCharacterBodyBallRadiusScale,.50f,1.25f));
    I.GroundZ=CachedPredictionGroundZ+RadiusUC65;
    // A cached plane below the release is a local approximation, not a new
    // scene query. Reject a plane significantly above the actual ball.
    I.bGroundKnown=bHasCachedPredictionGround && FMath::IsFinite(I.GroundZ) && I.GroundZ<=W.Origin.Z+3.f;
    if (!I.bGroundKnown) I.GroundZ=0.f;
    I.Gravity=BallMesh->IsGravityEnabled()?GetWorld()->GetGravityZ():0.f;
    I.GroundDrag=GroundLinearDamping;
    I.AirDrag=AirLinearDamping;
    I.GroundDistance=FMath::Max(0.f,GroundCheckDistance-RadiusUC65);
    I.GroundVerticalSpeed=GroundTrajectoryMaxVerticalSpeed;
    I.GroundBounce=PredictionGroundBounceVelocityRetention;
    I.MinSpeed=PassiveCharacterBodyMinimumBallSpeed;
    I.MinApproach=PassiveCharacterBodyMinimumApproachSpeed;
    S.Static=Predict(I,false);
    S.Moving=Predict(I,true);
    S.bTracked=S.Static.bValid && S.Moving.bValid;
    if (!S.bTracked)
    {
        SOCCER_TRACE_EVENT83(Transport,0,INDEX_NONE,TEXT("BALL_UC65_PRED"),
            FString::Printf(TEXT("valid=0 reason=INVALID_INPUT %s"),*BallAuditContextUC64(Transport,W.Origin)));
        return;
    }
    S.ObservedClearance=S.Moving.InitialClearance;
    const FAlternatives Alt=Alternatives(I,S.Moving);
    const ASoccerAICharacter* AIUC65=Cast<ASoccerAICharacter>(KickerUC65);
    const AThirdPersonCppCharacter* HumanUC65=Cast<AThirdPersonCppCharacter>(KickerUC65);
    const FVector RadialUC65=W.Origin-S.InitialCapsule;
    const float RadialDotUC65=FVector::DotProduct(RadialUC65.GetSafeNormal2D(),W.LaunchVelocity.GetSafeNormal2D());
    SOCCER_TRACE_EVENT83(Transport,0,INDEX_NONE,TEXT("BALL_UC65_PRED"),
        FString::Printf(TEXT("valid=1 horizonS=%.3f launchDtS=%.6f ballPos=%s launchVel=%s capsule=%s axisA=%s axisB=%s capsuleVel=%s radius=%.6f ballRadius=%.6f expandedRadius=%.6f radialDotXY=%.6f groundKnown=%d groundCenterZ=%.6f gravity=%.6f groundDrag=%.6f airDrag=%.6f groundDistance=%.6f groundVertical=%.6f groundBounce=%.6f minSpeed=%.6f minApproach=%.6f passiveEnabled=%d capsuleEnabled=%d lastSelfCooldown=%d tackle=%d aerial=%d aiKick=%d aiGK=%d humanDefer=%d relativeAI=%d initialOverlap=%d initialClearance=%.6f staticGeom=%d staticEligible=%d staticGeomS=%.6f staticHitS=%.6f staticMinCm=%.6f staticApproach=%.6f staticSpeed=%.6f movingGeom=%d movingEligible=%d movingGeomS=%.6f movingHitS=%.6f movingMinCm=%.6f movingApproach=%.6f movingSpeed=%.6f endBall=%s alternatives=%d angleFound=%d angleDeg=%.6f angleClearanceCm=%.6f shiftFound=%d shiftCm=%.6f shiftClearanceCm=%.6f %s"),
            Horizon(),GetWorld()->GetDeltaSeconds(),*W.Origin.ToString(),*W.LaunchVelocity.ToString(),
            *S.InitialCapsule.ToString(),*AxisStart.ToString(),*AxisEnd.ToString(),*WorldVectorUC65(I.PlayerVelocity).ToString(),
            Capsule->GetScaledCapsuleRadius(),RadiusUC65,I.Radius,RadialDotUC65,I.bGroundKnown?1:0,I.GroundZ,I.Gravity,I.GroundDrag,I.AirDrag,
            I.GroundDistance,I.GroundVerticalSpeed,I.GroundBounce,I.MinSpeed,I.MinApproach,bEnablePassiveCharacterBodyContact?1:0,
            Capsule->GetCollisionEnabled()!=ECollisionEnabled::NoCollision?1:0,
            KickerUC65==LastPassiveCharacterBodyContact && GetWorld()->GetTimeSeconds()-LastPassiveCharacterBodyContactWorldTime<
                FMath::Max(0.f,PassiveCharacterBodySamePlayerCooldown)?1:0,
            KickerUC65->IsTackleActive()?1:0,KickerUC65->IsAerialActionQueuedOrPlaying()?1:0,
            AIUC65&&AIUC65->IsAIKickMontageActive()?1:0,AIUC65&&AIUC65->IsGoalkeeperActionActive()?1:0,
            HumanUC65&&HumanUC65->ShouldDeferPassiveBallBodyContact6AO2(this)?1:0,
            AIUC65&&bUseKickDiag2RelativeSweep?1:0,S.Moving.bInitialOverlap?1:0,S.Moving.InitialClearance,
            S.Static.bGeometry?1:0,S.Static.bEligible?1:0,S.Static.GeometryTime,S.Static.HitTime,S.Static.MinClearance,S.Static.Approach,S.Static.HitSpeed,
            S.Moving.bGeometry?1:0,S.Moving.bEligible?1:0,S.Moving.GeometryTime,S.Moving.HitTime,S.Moving.MinClearance,S.Moving.Approach,S.Moving.HitSpeed,
            *WorldVectorUC65(S.Moving.EndBall).ToString(),Alt.bEvaluated?1:0,Alt.bAngleFound?1:0,Alt.AngleDeg,Alt.AngleClearance,
            Alt.bShiftFound?1:0,Alt.ShiftCm,Alt.ShiftClearance,*BallAuditContextUC64(Transport,W.Origin)));
}

void ASoccerBall::FinishSelfAuditUC65(const TCHAR* Status,const TCHAR* Reason)
{
    auto& W=WindowUC64;
    auto& S=W.SelfUC65;
    if (!S.bTracked || S.bResolved) return;
    S.bResolved=true;
    if (!CanAuditBallUC64() || CVarSelfAuditUC65.GetValueOnGameThread()==0)
    { S.bTracked=false; return; }
    if (ASoccerCharacterBase* Transport=GetBallAuditTransportUC64(W.Kicker.Get()))
    {
        SOCCER_TRACE_EVENT83(Transport,0,INDEX_NONE,TEXT("BALL_UC65_RESULT"),
            FString::Printf(TEXT("status=%s reason=%s selfHit=%d selfS=%.6f selfFrame=%llu sameFrame=%d hitSource=%s hitExact=%d beforeValid=%d beforeSpeedXY=%.6f afterSpeedXY=%.6f outgoingDot=%.6f firstOther=%s staticEligible=%d movingEligible=%d staticGeom=%d movingGeom=%d samples=%d maxGapS=%.6f observedUntilS=%.6f frameDtS=%.6f sampledMinClearanceCm=%.6f sampleValid=%d sampleS=%.6f sampleBall=%s sampleCapsule=%s ballErrorCm=%.6f capsuleErrorCm=%.6f %s"),
                Status,Reason,S.bSelfHit?1:0,S.SelfTime,static_cast<unsigned long long>(S.SelfFrame),
                S.bSelfHit&&S.SelfFrame==W.Frame?1:0,*S.HitSource,S.bHitExact?1:0,S.bBeforeValid?1:0,S.BeforeSpeed,S.AfterSpeed,S.SelfDot,*S.Other,
                S.Static.bEligible?1:0,S.Moving.bEligible?1:0,S.Static.bGeometry?1:0,S.Moving.bGeometry?1:0,
                S.SampleCount,S.MaxGap,S.LastObserved,GetWorld()->GetDeltaSeconds(),S.ObservedClearance,S.bSampleValid?1:0,S.SampleTime,
                *S.SampleBall.ToString(),*S.SampleCapsule.ToString(),S.BallError,S.PlayerError,
                *BallAuditContextUC64(Transport,GetActorLocation())));
    }
}

void ASoccerBall::SampleSelfAuditUC65()
{
    auto& W=WindowUC64;
    auto& S=W.SelfUC65;
    if (!S.bTracked || S.bResolved) return;
    if (CVarSelfAuditUC65.GetValueOnGameThread()==0) { S.bTracked=false; return; }
    const ASoccerCharacterBase* KickerUC65=W.Kicker.Get();
    const UCapsuleComponent* Capsule=KickerUC65?KickerUC65->GetCapsuleComponent():nullptr;
    if (!IsValid(Capsule)) { FinishSelfAuditUC65(TEXT("CENSORED"),TEXT("KICKER_GONE"));return; }
    const float T=GetWorld()->GetTimeSeconds()-W.Timeline.Start;
    if (!FMath::IsFinite(T)||T<0.f) { FinishSelfAuditUC65(TEXT("CENSORED"),TEXT("CLOCK_RESET"));return; }
    if (T<=S.LastObserved) return; // no invented sub-frame observations
    S.MaxGap=FMath::Max(S.MaxGap,T-S.LastObserved);
    S.LastObserved=T;
    ++S.SampleCount;
    using namespace SoccerSelfContactAuditUC65;
    if (T<=Horizon())
    {
        FInput Actual=S.Input;
        FVector AxisStart,AxisEnd;
        GetCapsuleAxisSegment(Capsule,AxisStart,AxisEnd);
        Actual.AxisA=SelfVectorUC65(AxisStart);
        Actual.AxisB=SelfVectorUC65(AxisEnd);
        Actual.Ball=SelfVectorUC65(GetActorLocation());
        if (!Actual.Valid()) { FinishSelfAuditUC65(TEXT("CENSORED"),TEXT("INVALID_SAMPLE"));return; }
        S.ObservedClearance=FMath::Min(S.ObservedClearance,Clearance(Actual,Actual.Ball));
        if (!S.bSampleValid && T>=.04f)
        {
            S.bSampleValid=true;S.SampleTime=T;
            S.SampleBall=GetActorLocation();S.SampleCapsule=Capsule->GetComponentLocation();
            S.BallError=FVector::Dist(S.SampleBall,WorldVectorUC65(BallAt(S.Input,T)));
            S.PlayerError=FVector::Dist(S.SampleCapsule,S.InitialCapsule+WorldVectorUC65(S.Input.PlayerVelocity)*T);
        }
    }
    if (T>=Horizon())
        FinishSelfAuditUC65(S.MaxGap>.10f?TEXT("CENSORED"):TEXT("NO_HIT"),
            S.MaxGap>.10f?TEXT("FRAME_GAP"):TEXT("HORIZON_OBSERVED"));
}

void ASoccerBall::ImpactSelfAuditUC65(const TCHAR* Source,const AActor* OtherActorUC65,bool bGround,
    bool bExactIncoming,bool bBeforeValid,const FVector& Incoming,const FVector& Outgoing)
{
    auto& W=WindowUC64;
    auto& S=W.SelfUC65;
    if (!S.bTracked || S.bResolved) return;
    if (CVarSelfAuditUC65.GetValueOnGameThread()==0) { S.bTracked=false;return; }
    const float T=GetWorld()->GetTimeSeconds()-W.Timeline.Start;
    if (!FMath::IsFinite(T)||T<0.f) { FinishSelfAuditUC65(TEXT("CENSORED"),TEXT("CLOCK_RESET"));return; }
    if (bGround && !Cast<ASoccerCharacterBase>(OtherActorUC65)) return; // ordinary ground contact is part of the approximate model
    // An impact in the first frame past the horizon cannot be placed on
    // either side of the boundary from world time alone.
    const bool bWithin=T<=SoccerSelfContactAuditUC65::Horizon();
    const bool bBoundary=!bWithin && S.LastObserved<SoccerSelfContactAuditUC65::Horizon() &&
        T<=SoccerSelfContactAuditUC65::Horizon()+.10f;
    if (!bWithin&&!bBoundary)
    { FinishSelfAuditUC65(TEXT("CENSORED"),TEXT("FRAME_GAP_BEFORE_IMPACT"));return; }
    if (W.Kicker.IsValid() && W.Kicker.Get()==OtherActorUC65)
    {
        S.bSelfHit=true;S.SelfTime=T;S.SelfFrame=GFrameCounter;S.HitSource=Source;S.bHitExact=bExactIncoming;S.bBeforeValid=bBeforeValid;
        S.BeforeSpeed=bBeforeValid?Incoming.Size2D():-1.f;S.AfterSpeed=Outgoing.Size2D();
        S.SelfDot=bBeforeValid?FVector::DotProduct(Incoming.GetSafeNormal2D(),Outgoing.GetSafeNormal2D()):-2.f;
        FinishSelfAuditUC65(bBoundary?TEXT("BOUNDARY_HIT"):TEXT("HIT"),TEXT("SELF_CONTACT"));
    }
    else
    {
        S.Other=GetNameSafe(OtherActorUC65);
        FinishSelfAuditUC65(TEXT("CENSORED"),TEXT("OTHER_IMPACT"));
    }
}

void ASoccerBall::FollowSelfAuditUC65(const TCHAR* Reason,const FVector& PositionUC65,const FVector& VelocityUC65,
    const ASoccerCharacterBase* NextKickerUC65)
{
    const auto& W=WindowUC64;
    const auto& S=W.SelfUC65;
    if (!S.bTracked || !S.bSelfHit || !CanAuditBallUC64() || CVarSelfAuditUC65.GetValueOnGameThread()==0) return;
    if (!IsValid(NextKickerUC65)) NextKickerUC65=nullptr;
    if (ASoccerCharacterBase* Transport=GetBallAuditTransportUC64(W.Kicker.Get()))
    {
        const auto* KickerUC65=W.Kicker.Get();
        SOCCER_TRACE_EVENT83(Transport,0,INDEX_NONE,TEXT("BALL_UC65_FOLLOW"),
            FString::Printf(TEXT("reason=%s selfS=%.6f sinceHitS=%.6f nextKnown=%d nextKicker=%s nextSame=%d nextTeam=%d ballPosBeforeNext=%s ballVelBeforeNext=%s kickerDistanceCm=%.6f %s"),
                Reason,S.SelfTime,GetWorld()->GetTimeSeconds()-W.Timeline.Start-S.SelfTime,NextKickerUC65?1:0,
                *GetNameSafe(NextKickerUC65),NextKickerUC65&&KickerUC65?(NextKickerUC65==KickerUC65?1:0):-1,
                NextKickerUC65?static_cast<int32>(NextKickerUC65->GetTeam()):-1,*PositionUC65.ToString(),*VelocityUC65.ToString(),
                KickerUC65?FVector::Dist2D(KickerUC65->GetActorLocation(),PositionUC65):-1.f,*BallAuditContextUC64(Transport,PositionUC65)));
    }
}

void ASoccerBall::EndBallAuditUC64(const TCHAR* Reason,const FVector& PositionUC64,const FVector& VelocityUC64,int32 RevisionUC64,
    const ASoccerCharacterBase* NextKickerUC65)
{
    auto& W=WindowUC64;
    if (!W.Timeline.bActive) return;
    FinishSelfAuditUC65(TEXT("CENSORED"),Reason);
    FollowSelfAuditUC65(Reason,PositionUC64,VelocityUC64,NextKickerUC65);
    if (CanAuditBallUC64())
        if (ASoccerCharacterBase* Transport=GetBallAuditTransportUC64(W.Kicker.Get()))
        {
            const FString Context=BallAuditContextUC64(Transport,PositionUC64);
            SOCCER_TRACE_EVENT83(Transport,0,INDEX_NONE,TEXT("BALL_UC64_END"),
                FString::Printf(TEXT("reason=%s endFrame=%llu revision=%d samples=%d body=%d engine=%d ground=%d groundOmitted=%d otherOmitted=%d lastImpact=%s lastImpactKind=%s launchVelocity=%s ballPos=%s velocity=%s travelCm=%.6f %s"),
                    Reason,static_cast<unsigned long long>(GFrameCounter),RevisionUC64,W.Timeline.Samples,W.Timeline.Body,W.Timeline.Engine,
                    W.Timeline.Ground,W.Timeline.GroundOmitted,W.Timeline.OtherOmitted,*W.LastImpact,*W.LastImpactKind,
                    *W.LaunchVelocity.ToString(),*PositionUC64.ToString(),*VelocityUC64.ToString(),
                    FVector::Dist2D(W.Origin,PositionUC64),*Context));
        }
    W=FBallWindowUC64();
}

void ASoccerBall::InterruptBallAuditUC64(const TCHAR* Reason)
{
    if (WindowUC64.Timeline.bActive)
        EndBallAuditUC64(Reason,GetActorLocation(),GetBallPhysicsVelocity(),GetTrajectoryRevision());
}

void ASoccerBall::RecordBallLaunchUC64(const ASoccerCharacterBase* ExplicitKicker,const TCHAR* IntentUC64,
    const TCHAR* RouteUC64,const TCHAR* MethodUC64,float RequestedUC64,const FVector& Before,
    const FVector& Origin,int32 RevisionBefore,uint32 SerialBefore,const FVector& ExecTargetUC68,const FVector& CalculatedUC68,float FlightUC68,const TArray<FSoccerBallTrajectorySample>& NoKick681)
{
    if (!CanAuditBallUC64()) return;
    SamplePassAuditUC662(true,ExplicitKicker);
    // For the previous trajectory, use the snapshot captured BEFORE the new
    // launch; not the new launch velocity already installed in the body.
    EndBallAuditUC64(TEXT("NEXT_LAUNCH"),Origin,Before,RevisionBefore,ExplicitKicker);
    auto& W=WindowUC64;
    if (++LaunchSequenceUC64==0) ++LaunchSequenceUC64;
    W.Timeline.Begin(LaunchSequenceUC64,GetWorld()->GetTimeSeconds());
    W.Frame=GFrameCounter;
    W.Serial=GetTargetKickLaunchSerial();
    W.Revision=GetTrajectoryRevision();
    W.Origin=GetActorLocation();
    W.LaunchVelocity=GetBallPhysicsVelocity();
    W.Intent=IntentUC64;
    W.Route=RouteUC64;
    W.Method=MethodUC64;
    if (IsValid(ExplicitKicker) && ExplicitKicker->GetWorld()==GetWorld())
    {
        W.Kicker=const_cast<ASoccerCharacterBase*>(ExplicitKicker);
        W.KickerPath=ExplicitKicker->GetPathName();
        W.bKickerKnown=true;
    }
    if (ASoccerCharacterBase* Transport=GetBallAuditTransportUC64(W.Kicker.Get()))
    {
        const FString Context=BallAuditContextUC64(Transport,W.Origin);
        SOCCER_TRACE_EVENT83(Transport,0,INDEX_NONE,TEXT("BALL_UC64_LAUNCH"),
            FString::Printf(TEXT("serialBefore=%u revisionBefore=%d input=%.6f before=%s originBefore=%s ballPos=%s after=%s speedXY=%.6f speed3D=%.6f %s"),
                SerialBefore,RevisionBefore,RequestedUC64,*Before.ToString(),*Origin.ToString(),*W.Origin.ToString(),
                *W.LaunchVelocity.ToString(),W.LaunchVelocity.Size2D(),W.LaunchVelocity.Size(),*Context));
    }
    if (ReachUC681.Id) EndReachUC681(TEXT("NEXT_LAUNCH"));
    if (CVarShotAuditUC68.GetValueOnGameThread()!=0)
    {
        if (W.Intent==TEXT("SHOT") && W.Kicker.IsValid())
        {
            ShotLaunchUC68(ExecTargetUC68,CalculatedUC68,FlightUC68,RequestedUC64);
            if (CVarReachUC681.GetValueOnGameThread()) BeginReachUC681(Before,Origin,NoKick681);
        }
        CloseOrdersUC68(true);
    }
    if (W.Intent==TEXT("CLEAR")&&W.Kicker.IsValid())
    {
        const float DelayUC67=GetWorld()->GetTimeSeconds()-ClearOrderTimeUC67;
        const bool bMatchedUC67=ClearActorUC67.Get()==ExplicitKicker&&ClearSerialUC67==SerialBefore&&
            DelayUC67>=0.f&&DelayUC67<=1.5f;
        SOCCER_TRACE_EVENT83(W.Kicker.Get(),0,INDEX_NONE,TEXT("BALL_UC67_CLEAR"),
            FString::Printf(TEXT("launchId=%u launchSerial=%u bot=%s keeper=%d route=%s matched=%d orderDelayS=%.6f"),
                W.Timeline.Id,W.Serial,*W.Kicker->GetName(),W.Kicker->GetPlayerRole()==ESoccerPlayerRole::Goalkeeper?1:0,
                bMatchedUC67?*ClearRouteUC67:TEXT("UNKNOWN"),bMatchedUC67?1:0,bMatchedUC67?DelayUC67:-1.f));
    }
    ClearActorUC67.Reset();
    if (PendingPassUC662.bActive)
    {
        const float WaitUC662=GetWorld()->GetTimeSeconds()-PendingPassUC662.Start;
        if (W.bKickerKnown&&PendingPassUC662.Passer.Get()==ExplicitKicker&&W.Intent==TEXT("PASS")&&
            PendingPassUC662.Serial==SerialBefore&&WaitUC662>=0.f&&WaitUC662<=1.5f)
        {
            LivePassUC662=PendingPassUC662;
            LivePassUC662.Start=GetWorld()->GetTimeSeconds();
            LivePassUC662.Frame=GFrameCounter;
            LivePassUC662.Serial=W.Serial;
            LivePassUC662.Id=W.Timeline.Id;
            SamplePassAuditUC662(false,nullptr);
        }
        PendingPassUC662=FPassAuditUC662();
    }
    BeginSelfAuditUC65();
    ObserveBallUC64(TEXT("LAUNCH"));
}

void ASoccerBall::SampleBallUC64(const TCHAR* Basis)
{
    ObserveBallUC64(Basis);
    auto& W=WindowUC64;
    if (!CanAuditBallUC64() || !W.Timeline.bActive) return;
    if (!BallMesh || !BallMesh->IsSimulatingPhysics())
    {
        InterruptBallAuditUC64(TEXT("NO_PHYSICS"));
        return;
    }
    SampleSelfAuditUC65();
    const float Elapsed=GetWorld()->GetTimeSeconds()-W.Timeline.Start;
    const float Due=W.Timeline.TakeSample(Elapsed);
    if (Due>=0.f)
        if (ASoccerCharacterBase* Transport=GetBallAuditTransportUC64(W.Kicker.Get()))
        {
            const FVector PositionUC64=GetActorLocation(), VelocityUC64=GetBallPhysicsVelocity();
            const FString Context=BallAuditContextUC64(Transport,PositionUC64);
            SOCCER_TRACE_EVENT83(Transport,0,INDEX_NONE,TEXT("BALL_UC64_SAMPLE"),
                FString::Printf(TEXT("dueS=%.3f observedS=%.6f phase=%s revision=%d ballPos=%s velocity=%s speedXY=%.6f speed3D=%.6f travelCm=%.6f body=%d engine=%d ground=%d lastImpact=%s %s"),
                    Due,Elapsed,Basis,GetTrajectoryRevision(),*PositionUC64.ToString(),*VelocityUC64.ToString(),VelocityUC64.Size2D(),VelocityUC64.Size(),
                    FVector::Dist2D(W.Origin,PositionUC64),W.Timeline.Body,W.Timeline.Engine,W.Timeline.Ground,*W.LastImpact,*Context));
        }
    if (Elapsed>=3.f) InterruptBallAuditUC64(TEXT("WINDOW_COMPLETE"));
    else if (Elapsed<0.f) InterruptBallAuditUC64(TEXT("CLOCK_RESET"));
}

void ASoccerBall::TraceBallImpactUC64(const TCHAR* Source,const AActor* OtherActorUC64,const UPrimitiveComponent* OtherCompUC64,
    bool bGround,bool bMeaningful,bool bExactIncoming,const FVector& Incoming,const FVector& Outgoing,
    const FVector& Contact,const FVector& Normal,const FVector& Impulse,bool bImpulseProvided,
    int32 RevisionBefore,bool bBeforeValid,const FBallObservationUC64& Previous,
    float Fraction,bool bPenetrating,const FVector& SweepStart,const FVector& SweepEnd,
    float SweepRadius,bool bRelativeSweep,const FVector& CapsuleDelta,const FVector& EngineResolved)
{
    if (!CanAuditBallUC64()) return;
    if (!IsValid(OtherActorUC64)) OtherActorUC64=nullptr;
    if (!IsValid(OtherCompUC64)) OtherCompUC64=nullptr;
    auto& W=WindowUC64;
    const float Now=GetWorld()->GetTimeSeconds();
    const bool bBody=bExactIncoming;
    // Observe before the UC64 detail budget: a suppressed row cannot look like a miss.
    ImpactSelfAuditUC65(Source,OtherActorUC64,bGround,bExactIncoming,bBeforeValid,Incoming,Outgoing);
    HitBudgetUC64.Advance(GFrameCounter);
    const uint32 Id=W.Timeline.bActive?W.Timeline.Id:0;
    const bool bReport=HitBudgetUC64.Allow(bGround,Id,Now);
    W.Timeline.Contact(bBody,bGround,bReport);
    const TCHAR* Kind=BallAuditKindUC64(OtherActorUC64,bGround,IsGoalNetComponent(OtherCompUC64));
    if (W.Timeline.bActive && !bGround)
    {
        W.LastImpact=GetNameSafe(OtherActorUC64);
        W.LastImpactKind=Kind;
    }
    ASoccerCharacterBase* Transport=GetBallAuditTransportUC64(W.Kicker.IsValid()?static_cast<const AActor*>(W.Kicker.Get()):OtherActorUC64);
    if (!bReport)
    {
        if (!bGround && HitBudgetUC64.OtherOmitted==1 && Transport)
            SOCCER_TRACE_EVENT83(Transport,0,INDEX_NONE,TEXT("BALL_UC64_HIT_LIMIT"),
                FString::Printf(TEXT("ballActor=%s launchId=%u frame=%llu otherActor=%s"),*GetName(),Id,
                    static_cast<unsigned long long>(GFrameCounter),*GetNameSafe(OtherActorUC64)));
        ObserveBallUC64(TEXT("IMPACT_OMITTED"));
        return;
    }
    if (Transport)
    {
        const ASoccerCharacterBase* HitPlayerUC64=Cast<ASoccerCharacterBase>(OtherActorUC64);
        const ASoccerCharacterBase* KickerUC64=W.Kicker.Get();
        const FVector PositionUC64=GetActorLocation();
        const FString Context=BallAuditContextUC64(Transport,PositionUC64);
        const FVector OtherPosition=OtherActorUC64?OtherActorUC64->GetActorLocation():FVector::ZeroVector;
        const FVector OtherVelocity=OtherActorUC64?OtherActorUC64->GetVelocity():FVector::ZeroVector;
        const UCapsuleComponent* OtherCapsuleUC64=HitPlayerUC64?HitPlayerUC64->GetCapsuleComponent():nullptr;
        SOCCER_TRACE_EVENT83(Transport,0,INDEX_NONE,TEXT("BALL_UC64_HIT"),
            FString::Printf(TEXT("source=%s hitFrame=%llu revisionBefore=%d revisionAfter=%d meaningful=%d beforeExact=%d beforeValid=%d beforeBasis=%s previousFrame=%llu previousAgeS=%.6f previousRevision=%d previousPos=%s before=%s engineResolved=%s after=%s speedBeforeXY=%.6f speedAfterXY=%.6f outgoingDot=%.6f ballPos=%s contact=%s normal=%s impulseProvided=%d impulse=%s fraction=%.6f penetrating=%d sweepStart=%s sweepEnd=%s sweepRadius=%.6f relativeSweep=%d capsuleDelta=%s otherKind=%s otherActor=%s otherClass=%s otherPath=%s otherComp=%s otherCompClass=%s otherChannel=%d otherProfile=%s otherTeam=%d sameTeamAsKicker=%d selfHit=%d otherPos=%s otherVel=%s otherCapsuleRadius=%.6f otherCapsuleHalfHeight=%.6f %s"),
                Source,static_cast<unsigned long long>(GFrameCounter),RevisionBefore,GetTrajectoryRevision(),bMeaningful?1:0,
                bExactIncoming?1:0,bBeforeValid?1:0,bExactIncoming?TEXT("CONTACT_SOLVER"):(bBeforeValid?*Previous.Basis:TEXT("NONE")),
                static_cast<unsigned long long>(Previous.Frame),Previous.bValid?Now-Previous.Time:-1.f,Previous.bValid?Previous.Revision:-1,*Previous.Position.ToString(),
                *Incoming.ToString(),*EngineResolved.ToString(),*Outgoing.ToString(),bBeforeValid?Incoming.Size2D():-1.f,Outgoing.Size2D(),
                bBeforeValid?FVector::DotProduct(Incoming.GetSafeNormal2D(),Outgoing.GetSafeNormal2D()):0.f,
                *PositionUC64.ToString(),*Contact.ToString(),*Normal.ToString(),bImpulseProvided?1:0,*Impulse.ToString(),
                Fraction,bPenetrating?1:0,*SweepStart.ToString(),*SweepEnd.ToString(),SweepRadius,bRelativeSweep?1:0,*CapsuleDelta.ToString(),
                Kind,*GetNameSafe(OtherActorUC64),*GetNameSafe(OtherActorUC64?OtherActorUC64->GetClass():nullptr),
                *(OtherActorUC64?OtherActorUC64->GetPathName():FString(TEXT("None"))),*GetNameSafe(OtherCompUC64),
                *GetNameSafe(OtherCompUC64?OtherCompUC64->GetClass():nullptr),
                OtherCompUC64?static_cast<int32>(OtherCompUC64->GetCollisionObjectType()):-1,
                *(OtherCompUC64?OtherCompUC64->GetCollisionProfileName().ToString():FString(TEXT("None"))),
                HitPlayerUC64?static_cast<int32>(HitPlayerUC64->GetTeam()):-1,
                HitPlayerUC64 && KickerUC64?(HitPlayerUC64->GetTeam()==KickerUC64->GetTeam()?1:0):-1,
                KickerUC64 && OtherActorUC64?(KickerUC64==OtherActorUC64?1:0):-1,
                *OtherPosition.ToString(),*OtherVelocity.ToString(),
                IsValid(OtherCapsuleUC64)?OtherCapsuleUC64->GetScaledCapsuleRadius():-1.f,
                IsValid(OtherCapsuleUC64)?OtherCapsuleUC64->GetScaledCapsuleHalfHeight():-1.f,*Context));
    }
    ObserveBallUC64(TEXT("IMPACT"));
}

void ASoccerBall::TraceBallActionUC64(const TCHAR* Action,const ASoccerCharacterBase* ContactPlayerUC64,
    const FVector& Before,const FVector& PreviousPosition,int32 RevisionBefore)
{
    if (!CanAuditBallUC64()) return;
    if (!IsValid(ContactPlayerUC64) || ContactPlayerUC64->GetWorld()!=GetWorld()) ContactPlayerUC64=nullptr;
    if (ASoccerCharacterBase* Transport=GetBallAuditTransportUC64(ContactPlayerUC64?ContactPlayerUC64:WindowUC64.Kicker.Get()))
    {
        const FVector PositionUC64=GetActorLocation();
        const FString Context=BallAuditContextUC64(Transport,PositionUC64);
        SOCCER_TRACE_EVENT83(Transport,0,INDEX_NONE,TEXT("BALL_UC64_ACTION"),
            FString::Printf(TEXT("action=%s actorKnown=%d contactActor=%s contactPath=%s contactTeam=%d contactPos=%s contactVel=%s contactReach=%.6f revisionBefore=%d revisionAfter=%d before=%s after=%s previousPos=%s ballPos=%s %s"),
                Action,ContactPlayerUC64?1:0,*GetNameSafe(ContactPlayerUC64),
                *(ContactPlayerUC64?ContactPlayerUC64->GetPathName():FString(TEXT("None"))),
                ContactPlayerUC64?static_cast<int32>(ContactPlayerUC64->GetTeam()):-1,
                *(ContactPlayerUC64?ContactPlayerUC64->GetActorLocation().ToString():FVector::ZeroVector.ToString()),
                *(ContactPlayerUC64?ContactPlayerUC64->GetVelocity().ToString():FVector::ZeroVector.ToString()),
                ContactPlayerUC64?FVector::Dist2D(ContactPlayerUC64->GetActorLocation(),PositionUC64):-1.f,
                RevisionBefore,GetTrajectoryRevision(),*Before.ToString(),*GetBallPhysicsVelocity().ToString(),
                *PreviousPosition.ToString(),*PositionUC64.ToString(),*Context));
    }
    // An intentional aerial/tackle or reset changes the launch lineage.
    // End with the pre-action ball state; never attribute the new flight to
    // the previous kicker. A rolling stop, however, is part of the same
    // trajectory: keep observing the chase of the now stationary ball.
    if (FCString::Strcmp(Action,TEXT("ROLLING_STOP"))!=0)
        EndBallAuditUC64(Action,PreviousPosition,Before,RevisionBefore);
    ObserveBallUC64(TEXT("ACTION"));
}
#endif

void ASoccerBall::TickPassiveContactPostPhysics24(float DeltaTime)
{
    if (!bKickDiag24PostPhysicsActive) return;
    KickDiag24LastPostFrame = GFrameCounter;
    if (!IsActorTickEnabled())
    {
        // If the owner is explicitly suspended, do not accumulate a stale chord.
        ResetPassiveCharacterBodyContactTracking(false);
        return;
    }
    if (!BallMesh || !BallMesh->IsSimulatingPhysics())
        ResetPassiveCharacterBodyContactTracking(false);
    else if (GetWorld())
        UpdatePassiveCharacterBodyContact(DeltaTime);

    // Both the contact counters and 0.2-s sample now see resolved physics.
    UpdateKickSamplesDiag1();
    UpdateHumanKickSamples34222();
    SampleTurnBallTrace34221(TEXT("POST"), true);
    SampleRollingCalibration343105381(TEXT("POST"));
#if WITH_EDITOR && WITH_EDITORONLY_DATA
    SampleBallUC64(TEXT("POST_PHYSICS"));
    SampleReachUC681(TEXT("POST"));
#endif
}

void ASoccerBall::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);
    if (FootKeeperUC67.IsValid()&&(!GetWorld()||!SoccerClearanceUC67::NearStrike(
        GetWorld()->GetTimeSeconds()-FootStartUC67,FVector::Dist(GetActorLocation(),FootOriginUC67))))
        FootKeeperUC67.Reset();
#if WITH_EDITOR && WITH_EDITORONLY_DATA
    ObserveBallUC64(TEXT("PRIMARY_ENTRY"));
    TickShotsUC68();
    if (!bKickDiag24PostPhysicsActive) SampleReachUC681(TEXT("PRIMARY"));
    if (PendingPassUC662.bActive&&(!CanAuditBallUC64()||!PendingPassUC662.Passer.IsValid()||
        !PendingPassUC662.Passer->IsAIKickMontageActive()||GetWorld()->GetTimeSeconds()-PendingPassUC662.Start>1.5f))
        PendingPassUC662=FPassAuditUC662();
    if (LivePassUC662.bActive&&LivePassUC662.Frame!=GFrameCounter)
        SamplePassAuditUC662(false,nullptr);
#endif
    KickDiag24LastPrimaryFrame = GFrameCounter;
    if (!bKickDiag24PostPhysicsActive)
    {
        UpdateKickSamplesDiag1();
        UpdateHumanKickSamples34222();
    }

    if (BallMesh == nullptr)
    {
        ResetPassiveCharacterBodyContactTracking(false);
        return;
    }

    if (!BallMesh->IsSimulatingPhysics())
    {
        ResetPassiveCharacterBodyContactTracking(false);
        EndRollingCalibration343105381(TEXT("NO_PHYSICS"));
#if WITH_EDITOR && WITH_EDITORONLY_DATA
        InterruptBallAuditUC64(TEXT("NO_PHYSICS"));
#endif
        if (!bKickDiag24PostPhysicsActive) SampleTurnBallTrace34221(TEXT("PRIMARY"), true);
        return;
    }

    UWorld* World =
        GetWorld();

    if (World == nullptr)
    {
        return;
    }

    if (!bKickDiag24PostPhysicsActive)
        UpdatePassiveCharacterBodyContact(DeltaTime);

    const FVector BallLocation =
        GetActorLocation();

    FCollisionQueryParams QueryParams;
    QueryParams.AddIgnoredActor(this);

    FHitResult NearGroundHit;

    const bool bIsNearGround =
        World->LineTraceSingleByChannel(
            NearGroundHit,
            BallLocation,
            BallLocation -
            FVector::UpVector *
            GroundCheckDistance,
            ECC_Visibility,
            QueryParams
        );

    bCachedBallIsNearGround =
        bIsNearGround;

    /*
     * Guardamos el nivel aproximado del suelo para que
     * el predictor no necesite hacer una traza por cada
     * mano y muestra de animaci�n.
     */
    bHasCachedPredictionGround =
        false;

    if (bIsNearGround)
    {
        bHasCachedPredictionGround =
            true;

        CachedPredictionGroundZ =
            NearGroundHit.ImpactPoint.Z;
    }
    else
    {
        FHitResult PredictionGroundHit;

        const float SafeGroundProbeDistance =
            FMath::Max(
                GroundCheckDistance,
                PredictionGroundProbeDistance
            );

        bHasCachedPredictionGround =
            World->LineTraceSingleByChannel(
                PredictionGroundHit,
                BallLocation,
                BallLocation -
                FVector::UpVector *
                SafeGroundProbeDistance,
                ECC_Visibility,
                QueryParams
            );

        if (bHasCachedPredictionGround)
        {
            CachedPredictionGroundZ =
                PredictionGroundHit.
                ImpactPoint.Z;
        }
    }

    const FVector LinearVelocity =
        BallMesh->
        GetPhysicsLinearVelocity();

    const FVector AngularVelocity =
        BallMesh->
        GetPhysicsAngularVelocityInDegrees();

    /*
     * Un pase aéreo comienza cerca del césped, pero con una velocidad vertical
     * elevada. En ese caso debe utilizar inmediatamente el damping del aire;
     * de lo contrario el primer Tick puede sustituir AirLinearDamping por el
     * GroundLinearDamping mucho más fuerte y romper la trayectoria calculada.
     */
    const bool bUseGroundDamping =
        bIsNearGround &&
        FMath::Abs(LinearVelocity.Z) <=
        FMath::Max(
            0.0f,
            GroundTrajectoryMaxVerticalSpeed
        );

    if (bUseGroundDamping)
    {
        BallMesh->SetLinearDamping(
            GroundLinearDamping
        );

        BallMesh->SetAngularDamping(
            GroundAngularDamping
        );
    }
    else
    {
        BallMesh->SetLinearDamping(
            AirLinearDamping
        );

        BallMesh->SetAngularDamping(
            AirAngularDamping
        );
    }

    const float Speed2D =
        LinearVelocity.Size2D();

    const float SpinSpeed =
        AngularVelocity.Size();

    if (
        Speed2D > 0.0f &&
        Speed2D <=
        StopRollingSpeedThreshold &&
        SpinSpeed <=
        StopSpinningSpeedThreshold
        )
    {
        BallMesh->SetPhysicsLinearVelocity(
            FVector::ZeroVector
        );

        BallMesh->
            SetPhysicsAngularVelocityInDegrees(
                FVector::ZeroVector
            );

        BallMesh->WakeAllRigidBodies();
        if (TurnBallTrace34221.bActive)
            TraceTurnBallEvent34221(TEXT("STOP"), nullptr, LinearVelocity, FVector::ZeroVector);
#if WITH_EDITOR && WITH_EDITORONLY_DATA
        if (CanAuditBallUC64() && WindowUC64.Timeline.bActive)
            TraceBallActionUC64(TEXT("ROLLING_STOP"),nullptr,LinearVelocity,BallLocation,GetTrajectoryRevision());
#endif
    }
    if (!bKickDiag24PostPhysicsActive)
    {
        SampleTurnBallTrace34221(TEXT("PRIMARY"), true);
        SampleRollingCalibration343105381(TEXT("PRIMARY"));
#if WITH_EDITOR && WITH_EDITORONLY_DATA
        SampleBallUC64(TEXT("PRIMARY_FALLBACK"));
#endif
    }
}

bool ASoccerBall::
PredictCrossingOfHorizontalPlane(
    const FVector& PlaneLocation,
    float MaxPredictionTime,
    float& OutCrossingTime,
    FVector& OutCrossingLocation,
    const FVector& PlaneNormalOverride
) const
{
    OutCrossingTime =
        0.0f;

    OutCrossingLocation =
        FVector::ZeroVector;

    if (
        BallMesh == nullptr ||
        !BallMesh->IsSimulatingPhysics()
        )
    {
        return false;
    }

    const UWorld* World =
        GetWorld();

    if (World == nullptr)
    {
        return false;
    }

    const float SafeMaxPredictionTime =
        FMath::Max(
            0.0f,
            MaxPredictionTime
        );

    if (
        SafeMaxPredictionTime <=
        KINDA_SMALL_NUMBER
        )
    {
        return false;
    }

    const float SafeSimulationStep =
        FMath::Clamp(
            PredictionSimulationStep,
            0.002f,
            0.050f
        );

    FVector SimulatedLocation =
        GetActorLocation();

    FVector SimulatedVelocity =
        BallMesh->
        GetPhysicsLinearVelocity();

    FVector InitialHorizontalVelocity =
        SimulatedVelocity;

    InitialHorizontalVelocity.Z =
        0.0f;

    const float InitialHorizontalSpeed =
        InitialHorizontalVelocity.Size();

    if (
        InitialHorizontalSpeed <=
        KINDA_SMALL_NUMBER
        )
    {
        return false;
    }

    FVector PlaneNormal =
        PlaneNormalOverride;

    PlaneNormal.Z = 0.0f;
    PlaneNormal = PlaneNormal.GetSafeNormal();

    /*
     * Sin normal expl�cita conservamos el comportamiento
     * anterior: el plano es perpendicular a la direcci�n
     * horizontal inicial de la pelota.
     */
    if (PlaneNormal.IsNearlyZero())
    {
        PlaneNormal =
            InitialHorizontalVelocity /
            InitialHorizontalSpeed;
    }

    /*
     * La pelota debe estar avanzando hacia el lado positivo
     * del plano. Esto evita aceptar un cruce ubicado detr�s
     * de su trayectoria actual.
     */
    if (
        FVector::DotProduct(
            InitialHorizontalVelocity,
            PlaneNormal
        ) <= KINDA_SMALL_NUMBER
        )
    {
        return false;
    }

    float PreviousSignedDistance =
        FVector::DotProduct(
            SimulatedLocation -
            PlaneLocation,
            PlaneNormal
        );

    /*
     * Valor positivo:
     * la pelota ya cruz� el plano.
     */
    if (PreviousSignedDistance > 0.0f)
    {
        return false;
    }

    if (
        FMath::IsNearlyZero(
            PreviousSignedDistance,
            0.5f
        )
        )
    {
        OutCrossingTime =
            0.0f;

        OutCrossingLocation =
            SimulatedLocation;

        return true;
    }

    float SimulatedAngularSpeed =
        BallMesh->
        GetPhysicsAngularVelocityInDegrees().
        Size();

    const float GravityZ =
        World->GetGravityZ();

    const float BallRadius =
        FMath::Max(
            1.0f,
            BallMesh->Bounds.SphereRadius
        );

    const float GroundContactZ =
        CachedPredictionGroundZ +
        BallRadius;

    float SimulatedTime =
        0.0f;

    while (
        SimulatedTime <
        SafeMaxPredictionTime
        )
    {
        const float StepTime =
            FMath::Min(
                SafeSimulationStep,
                SafeMaxPredictionTime -
                SimulatedTime
            );

        const float PreviousTime =
            SimulatedTime;

        const FVector PreviousLocation =
            SimulatedLocation;

        PreviousSignedDistance =
            FVector::DotProduct(
                PreviousLocation -
                PlaneLocation,
                PlaneNormal
            );

        /*
         * Imitamos la misma condici�n utilizada por el
         * Tick real: cuando el suelo est� dentro de
         * GroundCheckDistance, se usa el damping de c�sped.
         */
        const bool bPredictedNearGround =
            bHasCachedPredictionGround &&
            (
                SimulatedLocation.Z -
                CachedPredictionGroundZ
                ) <=
            GroundCheckDistance;

        const bool bUseGroundDamping =
            bPredictedNearGround &&
            FMath::Abs(SimulatedVelocity.Z) <=
            FMath::Max(
                0.0f,
                GroundTrajectoryMaxVerticalSpeed
            );

        const float LinearDamping =
            bUseGroundDamping
            ? GroundLinearDamping
            : AirLinearDamping;

        const float AngularDamping =
            bUseGroundDamping
            ? GroundAngularDamping
            : AirAngularDamping;

        /*
         * Aplicamos gravedad y una aproximaci�n estable
         * del amortiguamiento lineal.
         *
         * Esta f�rmula evita que una velocidad cambie de
         * signo cuando el damping o el paso son grandes.
         */
        SimulatedVelocity.Z +=
            GravityZ *
            StepTime;

        const float LinearDampingFactor =
            FMath::Exp(
                -FMath::Max(
                    0.0f,
                    LinearDamping
                ) *
                StepTime
            );

        const float AngularDampingFactor =
            FMath::Exp(
                -FMath::Max(
                    0.0f,
                    AngularDamping
                ) *
                StepTime
            );

        SimulatedVelocity *=
            LinearDampingFactor;

        SimulatedAngularSpeed *=
            AngularDampingFactor;

        SimulatedLocation +=
            SimulatedVelocity *
            StepTime;

        /*
         * Aproximaci�n sencilla de contacto con el suelo.
         *
         * Todav�a no reproduce fricci�n y restituci�n del
         * Physical Material; evita que la predicci�n
         * atraviese el c�sped.
         */
        if (
            bHasCachedPredictionGround &&
            SimulatedLocation.Z <
            GroundContactZ
            )
        {
            SimulatedLocation.Z =
                GroundContactZ;

            if (SimulatedVelocity.Z < 0.0f)
            {
                SimulatedVelocity.Z =
                    -SimulatedVelocity.Z *
                    FMath::Clamp(
                        PredictionGroundBounceVelocityRetention,
                        0.0f,
                        1.0f
                    );
            }
        }

        const bool bNowNearGround =
            bHasCachedPredictionGround &&
            (
                SimulatedLocation.Z -
                CachedPredictionGroundZ
                ) <=
            GroundCheckDistance;

        /*
         * Reproducimos tambi�n la detenci�n forzada que
         * hace el Tick real de la pelota.
         */
        const float SimulatedSpeed2D =
            SimulatedVelocity.Size2D();

        if (
            bNowNearGround &&
            SimulatedSpeed2D > 0.0f &&
            SimulatedSpeed2D <=
            StopRollingSpeedThreshold &&
            SimulatedAngularSpeed <=
            StopSpinningSpeedThreshold
            )
        {
            SimulatedVelocity.X =
                0.0f;

            SimulatedVelocity.Y =
                0.0f;

            SimulatedAngularSpeed =
                0.0f;
        }

        SimulatedTime +=
            StepTime;

        const float CurrentSignedDistance =
            FVector::DotProduct(
                SimulatedLocation -
                PlaneLocation,
                PlaneNormal
            );

        /*
         * La posici�n anterior estaba antes del plano y
         * la nueva est� en �l o despu�s de �l.
         */
        if (
            PreviousSignedDistance <= 0.0f &&
            CurrentSignedDistance >= 0.0f
            )
        {
            const float SignedDistanceChange =
                CurrentSignedDistance -
                PreviousSignedDistance;

            const float CrossingAlpha =
                SignedDistanceChange >
                KINDA_SMALL_NUMBER
                ? FMath::Clamp(
                    -PreviousSignedDistance /
                    SignedDistanceChange,
                    0.0f,
                    1.0f
                )
                : 1.0f;

            OutCrossingTime =
                PreviousTime +
                StepTime *
                CrossingAlpha;

            OutCrossingLocation =
                FMath::Lerp(
                    PreviousLocation,
                    SimulatedLocation,
                    CrossingAlpha
                );

            return true;
        }

        /*
         * La pelota dej� de avanzar horizontalmente antes
         * de alcanzar el plano.
         */
        if (
            SimulatedVelocity.Size2D() <=
            KINDA_SMALL_NUMBER
            )
        {
            return false;
        }
    }

    return false;
}

void ASoccerBall::Kick(
    const FVector& Direction,
    float ForwardStrength,
    float UpwardStrength,
    bool bPlayKickSound
)
{
    FScopedBallLaunchDiag1 KickDiagLaunch(*this, ForwardStrength, TEXT("IMP"));
    if (BallMesh == nullptr)
    {
        return;
    }

    const FVector KickDirection =
        Direction.GetSafeNormal();

    if (KickDirection.IsNearlyZero())
    {
        return;
    }

    FVector Impulse =
        KickDirection *
        ForwardStrength
        +
        FVector::UpVector *
        UpwardStrength;

    /*
     * Reducimos exclusivamente X e Y.
     *
     * La componente vertical conserva el valor que
     * ten�a antes.
     */
    const float SafeHorizontalScale =
        FMath::Max(
            0.0f,
            HorizontalLaunchSpeedScale
        );

    Impulse.X *=
        SafeHorizontalScale;

    Impulse.Y *=
        SafeHorizontalScale;

    ResetPassiveCharacterBodyContactTracking(true);
    BallMesh->AddImpulse(
        Impulse,
        NAME_None,
        true
    );
    KickDiagLaunch.MarkLaunch();
    if (bPlayKickSound)
    {
        PlayKickAudio(Impulse.Size());
    }

    MarkTrajectoryChanged();

    if (GEngine)
    {
        GEngine->AddOnScreenDebugMessage(
            -1,
            1.0f,
            FColor::Cyan,
            FString::Printf(
                TEXT(
                    "Pelota pateada | escala horizontal %.2f"
                ),
                SafeHorizontalScale
            )
        );
    }
}

void ASoccerBall::OnBallHit(
    UPrimitiveComponent* HitComponent,
    AActor* OtherActor,
    UPrimitiveComponent* OtherComp,
    FVector NormalImpulse,
    const FHitResult& Hit
)
{
    // Distinguish actual engine physics hits (e.g. Blueprint collision overrides)
    // from the analytic passive body contacts handled separately.
    if (const AThirdPersonCppCharacter* Human = Cast<AThirdPersonCppCharacter>(OtherActor))
    {
        if (Human->HasActiveHumanBallClaim() && (Human->IsChasingBall() || Human->IsKicking()))
        {
            UE_LOG(LogTemp, Display, TEXT("[HumanShot6AO2] PHYSICS HIT component=%s impulse=%.1f"),
                *GetNameSafe(OtherComp), NormalImpulse.Size());
        }
    }
    if (bDebugBallHitEvents)
    {
        UE_LOG(
            LogTemp,
            Warning,
            TEXT("Ball hit: %s"),
            *GetNameSafe(OtherActor)
        );
    }

    const FVector CurrentVelocity =
        BallMesh != nullptr
        ? BallMesh->GetPhysicsLinearVelocity()
        : FVector::ZeroVector;

    const FVector SafeImpactNormal =
        Hit.ImpactNormal.GetSafeNormal();

    const float HitNormalSpeed = FMath::Abs(
        FVector::DotProduct(
            CurrentVelocity,
            SafeImpactNormal
        )
    );

#if WITH_EDITOR && WITH_EDITORONLY_DATA
    const bool bAuditEngineUC64=CanAuditBallUC64();
    const int32 EngineRevisionUC64=bAuditEngineUC64?GetTrajectoryRevision():0;
    FBallObservationUC64 PriorUC64;
    if (bAuditEngineUC64) PriorUC64=ObservationUC64;
#endif
    // Ground impulses are part of the phenomenon being measured. Other
    // contacts contaminate the window and must not feed a damping estimate.
    const bool bCalibrationGround343105381 = SafeImpactNormal.Z >= .55f &&
        !Cast<ASoccerCharacterBase>(OtherActor) && !IsGoalNetComponent(OtherComp);
    if (RollingCalibration343105381.bActive)
    {
        if (bCalibrationGround343105381) ++RollingCalibration343105381.GroundHits;
        else EndRollingCalibration343105381(TEXT("ENGINE_CONTACT"));
    }
    const bool bMeaningfulTrajectoryChange =
        IsGoalNetComponent(OtherComp) ||
        NormalImpulse.Size() >=
            TrajectoryRevisionMinimumHitImpulse ||
        HitNormalSpeed >=
            TrajectoryRevisionMinimumHitNormalSpeed;

    if (TurnBallTrace34221.bActive && (bMeaningfulTrajectoryChange || Cast<ASoccerCharacterBase>(OtherActor)))
    {
        ++TurnBallTrace34221.EngineHits;
        // OnBallHit is a resolved event: pre-contact velocity is not provided by UE.
        TraceTurnBallEvent34221(TEXT("ENGINE"), OtherActor, TurnBallTrace34221.LastVelocity, CurrentVelocity);
        UE_LOG(LogTemp, Display, TEXT("[TurnBall34221] HIT id=%u impulse=%.1f nz=%.2f"),
            TurnBallTrace34221.Id, NormalImpulse.Size(), SafeImpactNormal.Z);
    }
    if (bMeaningfulTrajectoryChange&&FootKeeperUC67.IsValid()&&OtherActor!=FootKeeperUC67.Get()&&
        (SafeImpactNormal.Z<0.55f||IsGoalNetComponent(OtherComp))) FootKeeperUC67.Reset();
    if (bMeaningfulTrajectoryChange)
    {
        if (auto* Character = Cast<ASoccerCharacterBase>(OtherActor))
            NotifyKickContactDiag1(Character, true, true);
        else if (bLogKickDiag1 && (SafeImpactNormal.Z < 0.55f || IsGoalNetComponent(OtherComp)))
            for (auto& Sample : KickSamplesDiag1) ++Sample.Obstacle;
    }
    if (bMeaningfulTrajectoryChange)
    {
        const bool bOnlyGroundRevision343105381 = RollingCalibration343105381.bActive &&
            bCalibrationGround343105381 && RollingCalibration343105381.Revision==GetTrajectoryRevision();
        MarkTrajectoryChanged();
        if (bOnlyGroundRevision343105381) RollingCalibration343105381.Revision=GetTrajectoryRevision();
        if (auto* Character = Cast<ASoccerCharacterBase>(OtherActor))
        {
            KickDiag2Kicker.Reset();
            bKickDiag24FirstSamplePending = false;
            ASoccerRondoGameMode::Report(Character, this, ERondoContact::Body, GetActorLocation());
        }
    }

    if (IsGoalNetComponent(OtherComp))
    {
        ApplyGoalNetSoftCollision(Hit);
    }

    /*
     * A post/wall collision bends the travelled path inside the physics step.
     * Seed from that resolved location so the next sweep does not draw a false
     * chord through a nearby player. Ground contacts are deliberately excluded:
     * a rolling ball can report them continuously and must retain its horizontal
     * frame-to-frame segment for character detection.
     */
    if (SafeImpactNormal.Z < 0.55f)
    {
        KickDiag2Kicker.Reset();
        bKickDiag24FirstSamplePending = false;
        PreviousPassiveCharacterBodyBallLocation = GetActorLocation();
        bHasPreviousPassiveCharacterBodyBallLocation = true;
    }
#if WITH_EDITOR && WITH_EDITORONLY_DATA
    if (bAuditEngineUC64 && CanAuditBallUC64())
    {
        // UE's hit callback supplies the already-resolved velocity. The
        // preceding observation is explicitly NOT an exact pre-impact value.
        const float AgeUC64=GetWorld()->GetTimeSeconds()-PriorUC64.Time;
        const bool bBeforeUC64=PriorUC64.bValid && AgeUC64>=0.f && AgeUC64<=.15f;
        TraceBallImpactUC64(TEXT("ENGINE_HIT"),IsValid(OtherActor)?OtherActor:Hit.GetActor(),
            IsValid(OtherComp)?OtherComp:Hit.GetComponent(),bCalibrationGround343105381,
            bMeaningfulTrajectoryChange,false,bBeforeUC64?PriorUC64.Velocity:FVector::ZeroVector,GetBallPhysicsVelocity(),
            Hit.ImpactPoint,SafeImpactNormal,NormalImpulse,true,EngineRevisionUC64,bBeforeUC64,PriorUC64,
            Hit.Time,Hit.bStartPenetrating,Hit.TraceStart,Hit.TraceEnd,-1.f,false,FVector::ZeroVector,CurrentVelocity);
    }
#endif
}

bool ASoccerBall::IsGoalNetComponent(
    const UPrimitiveComponent* OtherComp
) const
{
    if (OtherComp == nullptr)
    {
        return false;
    }

    return OtherComp->ComponentTags.Contains(
        FName(TEXT("GoalNet"))
    );
}

void ASoccerBall::ApplyGoalNetSoftCollision(
    const FHitResult& Hit
)
{
    if (
        !bUseGoalNetSoftCollision ||
        BallMesh == nullptr ||
        !BallMesh->IsSimulatingPhysics()
        )
    {
        return;
    }

    const FVector CurrentVelocity =
        BallMesh->GetPhysicsLinearVelocity();

    const float CurrentSpeed =
        CurrentVelocity.Size();

    if (CurrentSpeed < GoalNetMinimumHitSpeed)
    {
        return;
    }

    // Normal de impacto. La usamos para separar velocidad "contra la red"
    // de velocidad tangencial. Eso evita que rebote como pared.
    FVector NetNormal =
        Hit.ImpactNormal.GetSafeNormal();

    if (NetNormal.IsNearlyZero())
    {
        NetNormal = -CurrentVelocity.GetSafeNormal();
    }

    const float VelocityAlongNormal =
        FVector::DotProduct(
            CurrentVelocity,
            NetNormal
        );

    const FVector NormalVelocity =
        NetNormal * VelocityAlongNormal;

    const FVector TangentialVelocity =
        CurrentVelocity - NormalVelocity;

    FVector NewVelocity =
        TangentialVelocity * GoalNetSideVelocityRetention +
        NormalVelocity * GoalNetForwardVelocityRetention;

    // Bajamos tambi�n el componente vertical para que no rebote hacia arriba
    // como si hubiera pegado en una pared r�gida.
    NewVelocity.Z =
        CurrentVelocity.Z * GoalNetUpVelocityRetention;

    if (NewVelocity.Size() > GoalNetMaxSpeedAfterHit)
    {
        NewVelocity =
            NewVelocity.GetSafeNormal() * GoalNetMaxSpeedAfterHit;
    }

    BallMesh->SetPhysicsLinearVelocity(
        NewVelocity,
        false
    );

    BallMesh->SetPhysicsAngularVelocityInDegrees(
        BallMesh->GetPhysicsAngularVelocityInDegrees() *
        GoalNetAngularVelocityRetention,
        false
    );

    BallMesh->WakeAllRigidBodies();

    if (GEngine)
    {
        GEngine->AddOnScreenDebugMessage(
            -1,
            0.6f,
            FColor::Cyan,
            TEXT("Pelota amortiguada por red")
        );
    }
}

void ASoccerBall::ApplyAerialContactVelocity(
    const FVector& NewVelocity,
    float AngularVelocityRetention,
    const ASoccerCharacterBase* ContactPlayerUC64
)
{
    if (BallMesh == nullptr)
    {
        return;
    }

#if WITH_EDITOR && WITH_EDITORONLY_DATA
    const bool bAuditActionUC64=CanAuditBallUC64();
    const FVector BeforeUC64=bAuditActionUC64?GetBallPhysicsVelocity():FVector::ZeroVector;
    const FVector PositionUC64=bAuditActionUC64?GetActorLocation():FVector::ZeroVector;
    const int32 RevisionUC64=bAuditActionUC64?GetTrajectoryRevision():0;
#else
    static_cast<void>(ContactPlayerUC64);
#endif
    if (bLogKickDiag1)
        for (auto& Sample : KickSamplesDiag1) ++Sample.Redirect;
    bPredictionPossessed = false;

    BallMesh->SetSimulatePhysics(true);

    /*
     * A launch may happen immediately after teleporting the ball from the
     * grass to an aerial start point. Tick() has not run yet, so Chaos can
     * still retain GroundLinearDamping/GroundAngularDamping from the old
     * position while BuildPredictedTrajectory() correctly simulates with the
     * aerial damping selected from the new position. That made the first F7
     * attempt diverge and the second one work only because the previous run
     * had already switched the body to air damping.
     *
     * Aerial contact/launch velocity is always applied above the ground.
     * Synchronize the real rigid body before assigning the velocity so the
     * first physics step uses exactly the same damping as the predictor.
     */
    ClearAccumulatedPhysicsForcesUE427(BallMesh);
    BallMesh->SetLinearDamping(AirLinearDamping);
    BallMesh->SetAngularDamping(AirAngularDamping);
    BallMesh->WakeAllRigidBodies();

    BallMesh->SetPhysicsLinearVelocity(
        NewVelocity,
        false
    );

    const float SafeAngularRetention =
        FMath::Clamp(AngularVelocityRetention, 0.0f, 1.0f);

    BallMesh->SetPhysicsAngularVelocityInDegrees(
        BallMesh->GetPhysicsAngularVelocityInDegrees() *
            SafeAngularRetention,
        false
    );

    ResetPassiveCharacterBodyContactTracking(true);
    MarkTrajectoryChanged();
#if WITH_EDITOR && WITH_EDITORONLY_DATA
    if (bAuditActionUC64)
        TraceBallActionUC64(TEXT("AERIAL_VELOCITY"),ContactPlayerUC64,BeforeUC64,PositionUC64,RevisionUC64);
#endif
}

void ASoccerBall::ApplyAerialContactAtLocation(
    const FVector& ContactBallLocation,
    const FVector& NewVelocity,
    float AngularVelocityRetention,
    const ASoccerCharacterBase* ContactPlayerUC64
)
{
    if (BallMesh == nullptr)
    {
        return;
    }

#if WITH_EDITOR && WITH_EDITORONLY_DATA
    const bool bAuditActionUC64=CanAuditBallUC64();
    const FVector BeforeUC64=bAuditActionUC64?GetBallPhysicsVelocity():FVector::ZeroVector;
    const FVector PositionUC64=bAuditActionUC64?GetActorLocation():FVector::ZeroVector;
    const int32 RevisionUC64=bAuditActionUC64?GetTrajectoryRevision():0;
#else
    static_cast<void>(ContactPlayerUC64);
#endif
    if (bLogKickDiag1)
        for (auto& Sample : KickSamplesDiag1) ++Sample.Redirect;
    bPredictionPossessed = false;

    BallMesh->SetSimulatePhysics(true);
    ClearAccumulatedPhysicsForcesUE427(BallMesh);
    BallMesh->SetLinearDamping(AirLinearDamping);
    BallMesh->SetAngularDamping(AirAngularDamping);
    BallMesh->WakeAllRigidBodies();

    /*
     * The character and mesh ignore the PhysicsBody channel by design.
     * Therefore the gameplay detector, not Chaos, owns the contact point.
     * Teleporting to the swept point prevents the ball from appearing on the
     * far side of the torso before its outgoing velocity is applied.
     */
    SetActorLocation(
        ContactBallLocation,
        false,
        nullptr,
        ETeleportType::TeleportPhysics
    );

    BallMesh->SetPhysicsLinearVelocity(
        NewVelocity,
        false
    );

    const float SafeAngularRetention =
        FMath::Clamp(AngularVelocityRetention, 0.0f, 1.0f);

    BallMesh->SetPhysicsAngularVelocityInDegrees(
        BallMesh->GetPhysicsAngularVelocityInDegrees() *
            SafeAngularRetention,
        false
    );

    BallMesh->WakeAllRigidBodies();
    ResetPassiveCharacterBodyContactTracking(true);
    MarkTrajectoryChanged();
#if WITH_EDITOR && WITH_EDITORONLY_DATA
    if (bAuditActionUC64)
        TraceBallActionUC64(TEXT("AERIAL_CONTACT"),ContactPlayerUC64,BeforeUC64,PositionUC64,RevisionUC64);
#endif
}

void ASoccerBall::ApplyTackleContactAtLocation(
    const FVector& ContactBallLocation,
    const FVector& NewVelocity,
    float AngularVelocityRetention,
    const ASoccerCharacterBase* ContactPlayerUC64
)
{
    if (BallMesh == nullptr)
    {
        return;
    }

#if WITH_EDITOR && WITH_EDITORONLY_DATA
    const bool bAuditActionUC64=CanAuditBallUC64();
    const FVector BeforeUC64=bAuditActionUC64?GetBallPhysicsVelocity():FVector::ZeroVector;
    const FVector PositionUC64=bAuditActionUC64?GetActorLocation():FVector::ZeroVector;
    const int32 RevisionUC64=bAuditActionUC64?GetTrajectoryRevision():0;
#else
    static_cast<void>(ContactPlayerUC64);
#endif
    if (bLogKickDiag1)
        for (auto& Sample : KickSamplesDiag1) ++Sample.Redirect;
    bPredictionPossessed = false;
    BallMesh->SetSimulatePhysics(true);
    ClearAccumulatedPhysicsForcesUE427(BallMesh);

    SetActorLocation(
        ContactBallLocation,
        false,
        nullptr,
        ETeleportType::TeleportPhysics
    );

    UWorld* World = GetWorld();
    bool bNearGround = false;

    if (World != nullptr)
    {
        FCollisionQueryParams QueryParams(
            SCENE_QUERY_STAT(TackleBallGroundProbe),
            false,
            this
        );
        QueryParams.AddIgnoredActor(this);

        FHitResult GroundHit;
        bNearGround = World->LineTraceSingleByChannel(
            GroundHit,
            ContactBallLocation,
            ContactBallLocation -
                FVector::UpVector * FMath::Max(5.0f, GroundCheckDistance),
            ECC_Visibility,
            QueryParams
        );
    }

    const bool bUseGroundDamping =
        bNearGround &&
        FMath::Abs(NewVelocity.Z) <=
            FMath::Max(0.0f, GroundTrajectoryMaxVerticalSpeed);

    BallMesh->SetLinearDamping(
        bUseGroundDamping ? GroundLinearDamping : AirLinearDamping
    );
    BallMesh->SetAngularDamping(
        bUseGroundDamping ? GroundAngularDamping : AirAngularDamping
    );

    BallMesh->WakeAllRigidBodies();
    BallMesh->SetPhysicsLinearVelocity(NewVelocity, false);

    const float SafeAngularRetention =
        FMath::Clamp(AngularVelocityRetention, 0.0f, 1.0f);

    BallMesh->SetPhysicsAngularVelocityInDegrees(
        BallMesh->GetPhysicsAngularVelocityInDegrees() * SafeAngularRetention,
        false
    );

    BallMesh->WakeAllRigidBodies();
    ResetPassiveCharacterBodyContactTracking(true);
    MarkTrajectoryChanged();
#if WITH_EDITOR && WITH_EDITORONLY_DATA
    if (bAuditActionUC64)
        TraceBallActionUC64(TEXT("TACKLE_CONTACT"),ContactPlayerUC64,BeforeUC64,PositionUC64,RevisionUC64);
#endif
}

void ASoccerBall::ApplyTrainingBallParity6G(float InHorizontalLaunchScale, float InAirLinearDamping)
{
    HorizontalLaunchSpeedScale = FMath::Clamp(InHorizontalLaunchScale, 0.1f, 2.0f);
    AirLinearDamping = FMath::Max(0.0f, InAirLinearDamping);

    // Tick already switches between ground and air damping. Do not force an
    // airborne damping value onto a grounded ball at startup.
    UE_LOG(LogTemp, Display, TEXT("[Training6G] Ball runtime tuning: HorizontalLaunchSpeedScale=%.3f, AirLinearDamping=%.3f"),
        HorizontalLaunchSpeedScale, AirLinearDamping);
}

void ASoccerBall::SetSessionDribbleHorizontalScale(float InScale)
{
    SessionDribbleHorizontalScale = FMath::Clamp(InScale, 0.1f, 2.f);
    UE_LOG(LogTemp, Display, TEXT("[Rondo7] DRIBBLE scale=%.2f normalLaunchScale=%.2f airDamping=%.2f"),
        SessionDribbleHorizontalScale, HorizontalLaunchSpeedScale, AirLinearDamping);
}

void ASoccerBall::ConfigureSessionKickAudio(USoundBase* InShortSound, USoundBase* InStrongSound,
    TSubclassOf<ASoccerBall> ReferenceBallClass)
{
    // Prefer explicit mode overrides, then the placed actor, then the selected
    // Blueprint's defaults. Never write into the class default object/assets.
    const ASoccerBall* OwnDefaults = GetClass()->GetDefaultObject<ASoccerBall>();
    const ASoccerBall* ReferenceDefaults = ReferenceBallClass
        ? ReferenceBallClass->GetDefaultObject<ASoccerBall>() : nullptr;
    if (IsValid(InShortSound)) ShortKickSound = InShortSound;
    if (IsValid(InStrongSound)) StrongKickSound = InStrongSound;
    if (!IsValid(ShortKickSound) && OwnDefaults) ShortKickSound = OwnDefaults->ShortKickSound;
    if (!IsValid(StrongKickSound) && OwnDefaults) StrongKickSound = OwnDefaults->StrongKickSound;
    if (!IsValid(ShortKickSound) && ReferenceDefaults) ShortKickSound = ReferenceDefaults->ShortKickSound;
    if (!IsValid(StrongKickSound) && ReferenceDefaults) StrongKickSound = ReferenceDefaults->StrongKickSound;
    bEnableKickAudio = true;
    if (KickAudioVolume <= 0.f) KickAudioVolume = 0.85f;
    if (KickAudioMaxDistanceCm <= KickAudioNearDistanceCm) KickAudioMaxDistanceCm = FMath::Max(9000.f, KickAudioNearDistanceCm + 1.f);
    UE_LOG(LogTemp, Display, TEXT("[Rondo7] AUDIO ball=%s short=%s strong=%s enabled=%d volume=%.2f maxDistance=%.1f"),
        *GetName(), *GetNameSafe(ShortKickSound), *GetNameSafe(StrongKickSound), bEnableKickAudio ? 1 : 0,
        KickAudioVolume, KickAudioMaxDistanceCm);
    if (!IsValid(ShortKickSound) && !IsValid(StrongKickSound))
        UE_LOG(LogTemp, Warning, TEXT("[Rondo7] AUDIO missing assets: assign Rondo kick sounds or BP_SoccerBall Ball|Audio settings."));
}

void ASoccerBall::SetPossessed(bool bNewPossessed)
{
    if (bNewPossessed) FootKeeperUC67.Reset();
    if (BallMesh == nullptr)
    {
        return;
    }

#if WITH_EDITOR && WITH_EDITORONLY_DATA
    const bool bAuditActionUC64=bNewPossessed && CanAuditBallUC64() && WindowUC64.Timeline.bActive;
    const FVector BeforeUC64=bAuditActionUC64?GetBallPhysicsVelocity():FVector::ZeroVector;
    const FVector PositionUC64=bAuditActionUC64?GetActorLocation():FVector::ZeroVector;
    const int32 RevisionUC64=bAuditActionUC64?GetTrajectoryRevision():0;
#endif
    if (bNewPossessed && bLogKickDiag1)
        for (auto& Sample : KickSamplesDiag1) ++Sample.Hold;
    bPredictionPossessed = bNewPossessed;
    if (TurnBallTrace34221.bActive)
        TraceTurnBallEvent34221(bNewPossessed ? TEXT("HOLD") : TEXT("FREE"), nullptr,
            GetBallPhysicsVelocity(), GetBallPhysicsVelocity());

    if (bNewPossessed)
    {
        BallMesh->SetPhysicsLinearVelocity(FVector::ZeroVector);
        BallMesh->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector);
        BallMesh->SetSimulatePhysics(false);
    }
    else
    {
        BallMesh->SetSimulatePhysics(true);
        BallMesh->WakeAllRigidBodies();
    }

    ResetPassiveCharacterBodyContactTracking(!bNewPossessed);
    MarkTrajectoryChanged();
#if WITH_EDITOR && WITH_EDITORONLY_DATA
    if (bAuditActionUC64)
        TraceBallActionUC64(TEXT("POSSESSION_HOLD"),nullptr,BeforeUC64,PositionUC64,RevisionUC64);
#endif
}

float ASoccerBall::GetPreLaunchSeparationDistance(float LaunchSpeed) const
{
    const float SafeSlowSpeed = FMath::Max(1.0f, PreLaunchSeparationSlowSpeed);
    const float SafeFastSpeed = FMath::Max(SafeSlowSpeed + 1.0f, PreLaunchSeparationFastSpeed);

    const float SpeedAlpha = FMath::Clamp(
        (LaunchSpeed - SafeSlowSpeed) / (SafeFastSpeed - SafeSlowSpeed),
        0.0f,
        1.0f
    );

    return FMath::Lerp(
        PreLaunchSeparationAtSlowSpeed,
        PreLaunchSeparationAtFastSpeed,
        SpeedAlpha
    );
}

float ASoccerBall::
GetScaledHorizontalLaunchSpeed(
    float UnscaledHorizontalSpeed,
    float MinimumSpeed,
    float ScaleOverride
) const
{
    const float SafeScale =
        FMath::Max(
            0.0f,
            ScaleOverride >= 0.f ? ScaleOverride : HorizontalLaunchSpeedScale
        );

    const float ScaledSpeed =
        FMath::Max(
            0.0f,
            UnscaledHorizontalSpeed
        ) *
        SafeScale;

    return FMath::Max(
        MinimumSpeed,
        ScaledSpeed
    );
}

bool ASoccerBall::CalculateDampingAwareLaunchVelocity(
    const FVector& StartLocation,
    const FVector& TargetLocation,
    float TravelTime,
    float LinearDamping,
    FVector& OutLaunchVelocity
) const
{
    OutLaunchVelocity = FVector::ZeroVector;

    const UWorld* World = GetWorld();

    if (World == nullptr || TravelTime <= KINDA_SMALL_NUMBER)
    {
        return false;
    }

    const FVector Displacement =
        TargetLocation - StartLocation;

    const FVector GravityAcceleration(
        0.0f,
        0.0f,
        World->GetGravityZ()
    );

    const float SafeLinearDamping =
        FMath::Max(0.0f, LinearDamping);

    /*
     * Sin damping conservamos la ecuación balística clásica. Esta rama evita
     * pérdida de precisión numérica cuando el valor se aproxima a cero.
     */
    if (SafeLinearDamping <= 0.0001f)
    {
        OutLaunchVelocity =
            (
                Displacement -
                0.5f * GravityAcceleration *
                TravelTime * TravelTime
            ) /
            TravelTime;

        return !OutLaunchVelocity.ContainsNaN();
    }

    /*
     * Modelo continuo usado también por el predictor:
     *
     *     dV/dt = Gravity - Damping * V
     *
     * Integrando velocidad y posición se obtiene el factor de desplazamiento
     * producido por la velocidad inicial. Resolver la ecuación para V0 permite
     * que la pelota llegue al destino pese a perder velocidad en el aire.
     */
    const float DampingDecay =
        FMath::Exp(-SafeLinearDamping * TravelTime);

    const float InitialVelocityDisplacementFactor =
        (1.0f - DampingDecay) / SafeLinearDamping;

    if (InitialVelocityDisplacementFactor <= KINDA_SMALL_NUMBER)
    {
        return false;
    }

    const float GravityDisplacementFactor =
        TravelTime / SafeLinearDamping -
        (1.0f - DampingDecay) /
        (SafeLinearDamping * SafeLinearDamping);

    OutLaunchVelocity =
        (
            Displacement -
            GravityAcceleration * GravityDisplacementFactor
        ) /
        InitialVelocityDisplacementFactor;

    return !OutLaunchVelocity.ContainsNaN();
}

void ASoccerBall::ApplyPreLaunchSeparation(
    const FVector& /*Direction*/,
    float /*LaunchSpeed*/,
    float /*MaxSeparationDistance*/
)
{
	/*
	 * Kept as a compatibility no-op because existing Blueprint instances may
	 * still serialize the legacy pre-launch settings. Open-play kicks now start
	 * at the ball's real contact location and change velocity only.
	 */
}

bool ASoccerBall::CalculateTargetKickLaunch(
    const FVector& TargetLocation, float HorizontalSpeed, float MinTravelTime,
    float MaxTravelTime, bool bAirTarget, FVector& OutLaunchVelocity,
    float& OutTravelTime, float& OutBaseHorizontalSpeed, bool& bOutShortGround,
    const FVector* PredictedStartUC433) const
{
    OutLaunchVelocity = FVector::ZeroVector;
    OutTravelTime = 0.0f;
    OutBaseHorizontalSpeed = 0.0f;
    bOutShortGround = false;
    if (BallMesh == nullptr || GetWorld() == nullptr)
    {
        return false;
    }
    const FVector Start = PredictedStartUC433 ? *PredictedStartUC433 : GetActorLocation();
    FVector End = TargetLocation;
    if (!bAirTarget)
    {
        End.Z = Start.Z;
    }
    const FVector Displacement = End - Start;
    const FVector HorizontalDisplacement(Displacement.X, Displacement.Y, 0.0f);
    const float Distance2D = HorizontalDisplacement.Size();
    if (Distance2D < 10.0f)
    {
        return false;
    }
    bOutShortGround = !bAirTarget && Distance2D <= GroundPassDistanceThreshold;
    if (bOutShortGround)
    {
        const float Speed = GetScaledHorizontalLaunchSpeed(GroundPassSpeed, 1.0f);
        OutLaunchVelocity = HorizontalDisplacement.GetSafeNormal() * Speed;
        OutBaseHorizontalSpeed = GroundPassSpeed;
        OutTravelTime = Distance2D / Speed; // nominal only; preview simulates ground damping
        return true;
    }
    // Identical nominal horizontal timing/scale for normal and aerial kicks.
    const float BaseTravelTime = FMath::Clamp(Distance2D / FMath::Max(100.0f, HorizontalSpeed),
        MinTravelTime, MaxTravelTime);
    if (BaseTravelTime <= KINDA_SMALL_NUMBER)
    {
        return false;
    }
    const FVector BaseVelocityXY = HorizontalDisplacement / BaseTravelTime;
    const FVector VelocityXY = BaseVelocityXY * FMath::Max(0.01f, HorizontalLaunchSpeedScale);
    OutBaseHorizontalSpeed = BaseVelocityXY.Size();
    OutTravelTime = Distance2D / FMath::Max(1.0f, VelocityXY.Size());
    if (bAirTarget)
    {
        return CalculateDampingAwareLaunchVelocity(Start, End, OutTravelTime, AirLinearDamping, OutLaunchVelocity);
    }
    // Preserve the original normal kick (including the existing long-pass arc).
    const float GravityZ = GetWorld()->GetGravityZ();
    const float VelocityZ = (Displacement.Z - 0.5f * GravityZ * OutTravelTime * OutTravelTime) / OutTravelTime;
    OutLaunchVelocity = VelocityXY + FVector::UpVector * VelocityZ;
    return true;
}

void ASoccerBall::RememberFootClearanceUC67(ASoccerAICharacter* KeeperUC67,uint32 BeforeUC67)
{
    if (!GetWorld()||!IsValid(KeeperUC67)||TargetKickLaunchSerial==BeforeUC67||
        KeeperUC67->GetPlayerRole()!=ESoccerPlayerRole::Goalkeeper) return;
    FootKeeperUC67=KeeperUC67;
    FootStartUC67=GetWorld()->GetTimeSeconds();
    FootOriginUC67=GetActorLocation();
    FootSerialUC67=TargetKickLaunchSerial;
}

bool ASoccerBall::ContinueFootClearanceUC67(ASoccerAICharacter* KeeperUC67,
    const FVector& OutfieldUC67,const TCHAR* RouteUC67)
{
    if (!GetWorld()||!IsValid(KeeperUC67)||FootKeeperUC67.Get()!=KeeperUC67) return false;
    const float AgeUC67=GetWorld()->GetTimeSeconds()-FootStartUC67;
    const float TravelUC67=FVector::Dist(GetActorLocation(),FootOriginUC67);
    const FVector VelocityUC67=GetBallPhysicsVelocity();
    const FVector RadialUC67=(GetActorLocation()-KeeperUC67->GetActorLocation()).GetSafeNormal2D();
    const float AwayUC67=FVector::DotProduct(VelocityUC67,OutfieldUC67.GetSafeNormal2D());
    const float SeparationUC67=FVector::DotProduct(VelocityUC67-KeeperUC67->GetVelocity(),RadialUC67);
    const bool bCandidateUC67=FootSerialUC67==TargetKickLaunchSerial&&!KeeperUC67->IsAIPossessingBall()&&
        !RadialUC67.IsNearlyZero()&&SoccerClearanceUC67::IsContinuation(AgeUC67,TravelUC67,AwayUC67,SeparationUC67);
    const bool bSkipUC67=bCandidateUC67&&CVarClearUC67.GetValueOnGameThread()!=0;
    SOCCER_TRACE_EVENT83(KeeperUC67,0,INDEX_NONE,TEXT("AI_UC67_REPEAT"),
        FString::Printf(TEXT("bot=%s route=%s priorSerial=%u ageS=%.6f travelCm=%.3f outfieldSpeed=%.3f radialSpeed=%.3f candidate=%d skipped=%d ball=%s velocity=%s"),
            *KeeperUC67->GetName(),RouteUC67,FootSerialUC67,AgeUC67,TravelUC67,AwayUC67,SeparationUC67,
            bCandidateUC67?1:0,bSkipUC67?1:0,*GetActorLocation().ToString(),*VelocityUC67.ToString()));
    if (!bSkipUC67) FootKeeperUC67.Reset();
    return bSkipUC67;
}

void ASoccerBall::TraceClearanceOrderUC67(ASoccerAICharacter* BotUC67,const TCHAR* RouteUC67,
    const FVector& TargetUC67,float SpeedUC67,float MinUC67,float MaxUC67)
{
#if WITH_EDITOR && WITH_EDITORONLY_DATA
    if (!CanAuditBallUC64()||!IsValid(BotUC67)) return;
    ClearActorUC67=BotUC67;
    ClearRouteUC67=RouteUC67;
    ClearOrderTimeUC67=GetWorld()->GetTimeSeconds();
    ClearSerialUC67=TargetKickLaunchSerial;
    const UCapsuleComponent* CapUC67=BotUC67->GetCapsuleComponent();
    const FVector OffsetUC67=GetActorLocation()-BotUC67->GetActorLocation();
    const float HeightUC67=OffsetUC67.Z+(CapUC67?CapUC67->GetScaledCapsuleHalfHeight():0.f);
    const auto ExitUC67=MaxUC67>0.f?
        PreviewPassExitUC66(BotUC67,TargetUC67,SpeedUC67,MinUC67,MaxUC67,nullptr,0.f,true):
        SoccerPassExitUC66::FExit();
    SOCCER_TRACE_EVENT83(BotUC67,0,INDEX_NONE,TEXT("AI_UC67_ORDER"),
        FString::Printf(TEXT("route=%s bot=%s keeper=%d serialBefore=%u ball=%s player=%s heightCm=%.3f rangeCm=%.3f forwardCm=%.3f lateralCm=%.3f velocity=%s target=%s speed=%.3f valid=%d fixedGap=%.4f movingGap=%.4f movingHitS=%.6f"),
            RouteUC67,*BotUC67->GetName(),BotUC67->GetPlayerRole()==ESoccerPlayerRole::Goalkeeper?1:0,
            ClearSerialUC67,*GetActorLocation().ToString(),*BotUC67->GetActorLocation().ToString(),HeightUC67,
            OffsetUC67.Size2D(),FVector::DotProduct(OffsetUC67,BotUC67->GetActorForwardVector()),
            FVector::DotProduct(OffsetUC67,BotUC67->GetActorRightVector()),*GetBallPhysicsVelocity().ToString(),
            *TargetUC67.ToString(),SpeedUC67,ExitUC67.bValid?1:0,ExitUC67.FixedGap,ExitUC67.MovingGap,ExitUC67.HitTime));
#else
    (void)BotUC67;(void)RouteUC67;(void)TargetUC67;(void)SpeedUC67;(void)MinUC67;(void)MaxUC67;
#endif
}

SoccerSelfContactAuditUC65::FInput ASoccerBall::BuildExitInputUC671(
    const ASoccerAICharacter* Bot,const FVector& Launch) const
{
    const UCapsuleComponent* Cap=Bot->GetCapsuleComponent();
    FVector A,B;
    GetCapsuleAxisSegment(Cap,A,B);
    const auto Convert=[](const FVector& P){return SoccerSelfContactAuditUC65::V(P.X,P.Y,P.Z);};
    SoccerSelfContactAuditUC65::FInput I;
    I.Ball=Convert(GetActorLocation()); I.Velocity=Convert(Launch);
    I.AxisA=Convert(A); I.AxisB=Convert(B); I.PlayerVelocity=Convert(Bot->GetVelocity());
    const float R=GetBallRadiusCm();
    I.Radius=Cap->GetScaledCapsuleRadius()+FMath::Max(1.f,R*FMath::Clamp(PassiveCharacterBodyBallRadiusScale,.5f,1.25f));
    I.GroundZ=CachedPredictionGroundZ+R;
    I.bGroundKnown=bHasCachedPredictionGround&&FMath::IsFinite(I.GroundZ)&&I.GroundZ<=I.Ball.Z+3.f;
    if (!I.bGroundKnown) I.GroundZ=0.f;
    I.Gravity=GetWorld()->GetGravityZ();
    I.GroundDrag=GroundLinearDamping; I.AirDrag=AirLinearDamping;
    I.GroundDistance=FMath::Max(0.f,GroundCheckDistance-R);
    I.GroundVerticalSpeed=GroundTrajectoryMaxVerticalSpeed; I.GroundBounce=PredictionGroundBounceVelocityRetention;
    I.MinSpeed=PassiveCharacterBodyMinimumBallSpeed; I.MinApproach=PassiveCharacterBodyMinimumApproachSpeed;
    return I;
}

void ASoccerBall::AdjustFieldClearanceUC671(ASoccerAICharacter* BotUC671,FVector& LaunchUC671)
{
    using namespace SoccerClearanceUC671;
    if (!IsValid(BotUC671)||BotUC671->GetPlayerRole()==ESoccerPlayerRole::Goalkeeper) return;
    const FVector OriginalUC671=LaunchUC671;
    FChoice ChoiceUC671;
    const bool bExtendedUC672=CVarFieldClearUC672.GetValueOnGameThread()!=0;
    const auto ReportUC671=[&](const TCHAR* ReasonUC671)
    {
        SOCCER_TRACE_EVENT83(BotUC671,0,INDEX_NONE,TEXT("BALL_UC671_EXIT"),
            FString::Printf(TEXT("bot=%s serialBefore=%u reason=%s risk=%d fixedGap=%.4f movingGap=%.4f hitS=%.6f candidateDeg=%.2f gapCm=%.4f blocked=%d original=%s final=%s extended=%d dynamicOnly=%d adaptive=%d emergency=%d initialCm=%.4f gap40Cm=%.4f forwardDot=%.5f awayDot=%.5f"),
                *BotUC671->GetName(),TargetKickLaunchSerial,ReasonUC671,ChoiceUC671.bRisk?1:0,
                ChoiceUC671.Fixed,ChoiceUC671.Moving,ChoiceUC671.Hit,ChoiceUC671.Angle,ChoiceUC671.Gap,
                ChoiceUC671.Blocked,*OriginalUC671.ToString(),*LaunchUC671.ToString(),
                bExtendedUC672?1:0,ChoiceUC671.bDynamic?1:0,ChoiceUC671.bAdaptive?1:0,ChoiceUC671.bEmergency?1:0,
                ChoiceUC671.Initial,ChoiceUC671.Gap40,ChoiceUC671.ForwardDot,ChoiceUC671.AwayDot));
        (void)ReasonUC671;
    };
    if (BotUC671->IsAIKickMontageActive()) { ReportUC671(TEXT("MONTAGE")); return; }
    const UCapsuleComponent* CapUC671=BotUC671->GetCapsuleComponent();
    ASoccerMatchManager* MatchUC671=ResolveMatchManager();
    if (!GetWorld()||!IsValid(MatchUC671)||MatchUC671->GetSoccerBall()!=this||
        MatchUC671->GetMatchPlayState()!=ESoccerMatchPlayState::Playing||
        !MatchUC671->IsMatchPeriodGameplayActive()||MatchUC671->IsHalfTimeFieldTransitionActive()||
        IsValid(MatchUC671->GetPossessingCharacter())||!MatchUC671->CanCharacterTouchBallNow(BotUC671)||
        GetNetMode()==NM_Client||!bEnablePassiveCharacterBodyContact||!GetActorEnableCollision()||
        !BallMesh->IsSimulatingPhysics()||!BotUC671->GetActorEnableCollision()||
        !IsValid(CapUC671)||CapUC671->GetCollisionEnabled()==ECollisionEnabled::NoCollision||
        BotUC671->IsTackleActive()||BotUC671->IsAerialActionQueuedOrPlaying()||
        BotUC671->IsGoalkeeperActionActive()||
        (LastPassiveCharacterBodyContact==BotUC671&&
            GetWorld()->GetTimeSeconds()-LastPassiveCharacterBodyContactWorldTime<PassiveCharacterBodySamePlayerCooldown))
    { ReportUC671(TEXT("INELIGIBLE")); return; }

    const auto VecUC671=[](const FVector& PointUC671){return V(PointUC671.X,PointUC671.Y,PointUC671.Z);};
    const auto TeamUC671=BotUC671->GetTeam();
    const V AttackUC671=VecUC671(MatchUC671->GetFieldAttackDirectionForTeam(TeamUC671));
    const V AwayUC671=VecUC671(GetActorLocation()-MatchUC671->GetOwnGoalCenterLocation(TeamUC671));
    FInput InputUC671=BuildExitInputUC671(BotUC671,LaunchUC671);
    if (!BallMesh->IsGravityEnabled()) InputUC671.Gravity=0.f;
    TArray<FInput> OthersUC671;
    bool bScannedUC671=false;
    const auto LaneUC671=[&](const V& VelocityUC671)
    {
        if (!bScannedUC671)
        {
            bScannedUC671=true;
            for (TActorIterator<ASoccerCharacterBase> ItUC671(GetWorld());ItUC671;++ItUC671)
            {
                const ASoccerCharacterBase* OtherUC671=*ItUC671;
                if (!IsValid(OtherUC671)||OtherUC671==BotUC671||!OtherUC671->GetActorEnableCollision()) continue;
                const UCapsuleComponent* OtherCapUC671=OtherUC671->GetCapsuleComponent();
                if (!IsValid(OtherCapUC671)||OtherCapUC671->GetCollisionEnabled()==ECollisionEnabled::NoCollision) continue;
                const float RadiusUC671=InputUC671.Radius-CapUC671->GetScaledCapsuleRadius()+OtherCapUC671->GetScaledCapsuleRadius();
                const float LimitUC671=RadiusUC671+5.f+(OriginalUC671.Size2D()+OtherUC671->GetVelocity().Size2D())*
                    SoccerSelfContactAuditUC65::Horizon();
                if (FVector::Dist2D(GetActorLocation(),OtherCapUC671->GetComponentLocation())>LimitUC671) continue;
                FVector StartUC671,EndUC671;
                GetCapsuleAxisSegment(OtherCapUC671,StartUC671,EndUC671);
                FInput ObstacleUC671=InputUC671;
                ObstacleUC671.Radius=RadiusUC671;
                ObstacleUC671.AxisA=VecUC671(StartUC671);
                ObstacleUC671.AxisB=VecUC671(EndUC671);
                ObstacleUC671.PlayerVelocity=VecUC671(OtherUC671->GetVelocity());
                OthersUC671.Add(ObstacleUC671);
            }
        }
        for (const FInput& OtherInputUC671 : OthersUC671)
            if (Obstructs(OtherInputUC671,VelocityUC671)) return false;
        return true;
    };
    ChoiceUC671=Choose(InputUC671,AttackUC671,AwayUC671,LaneUC671,bExtendedUC672);
    if (!ChoiceUC671.bRisk) { ReportUC671(TEXT("BELOW_THRESHOLD")); return; }
    if (ChoiceUC671.Angle==0.f) { ReportUC671(TEXT("NO_SAFE_EXIT")); return; }
    if (CVarFieldClearUC671.GetValueOnGameThread()==0) { ReportUC671(TEXT("AUDIT_ONLY")); return; }
    LaunchUC671=FVector(ChoiceUC671.Velocity.X,ChoiceUC671.Velocity.Y,OriginalUC671.Z);
    ReportUC671(TEXT("ADJUSTED"));
}

SoccerPassExitUC66::FExit ASoccerBall::PreviewPassExitUC66(const ASoccerAICharacter* Bot,
    const FVector& Target,float Speed,float MinTime,float MaxTime,
    SoccerPassExitUC66::FPlan* PlanUC661,float RemainingUC661,bool bClearanceUC67) const
{
    if (PlanUC661) *PlanUC661=SoccerPassExitUC66::FPlan();
    if (!IsValid(Bot)||!BallMesh||!GetWorld()||!bEnablePassiveCharacterBodyContact||
        !Bot->GetActorEnableCollision()||(!bClearanceUC67&&(Bot->IsAIKickMontageActive()||Bot->IsTackleActive()||
        Bot->IsAerialActionQueuedOrPlaying()||Bot->IsGoalkeeperActionActive()||
        Bot->GetPlayerRole()==ESoccerPlayerRole::Goalkeeper))||Target.ContainsNaN()||
        !FMath::IsFinite(Speed)||Speed<=0.f||MinTime<0.f||MaxTime<MinTime) return {};
    const UCapsuleComponent* Cap=Bot->GetCapsuleComponent();
    if (!IsValid(Cap)||Cap->GetCollisionEnabled()==ECollisionEnabled::NoCollision) return {};
    FVector Launch;
    float Time=0.f,Base=0.f;
    bool bShort=false;
    if (!CalculateTargetKickLaunch(Target,Speed,MinTime,MaxTime,false,Launch,Time,Base,bShort)) return {};
    SoccerSelfContactAuditUC65::FInput I=BuildExitInputUC671(Bot,Launch);
    const auto Convert=[](const FVector& P){return SoccerSelfContactAuditUC65::V(P.X,P.Y,P.Z);};
    const auto ResultUC661=SoccerPassExitUC66::Evaluate(I,!bClearanceUC67);
    const UCharacterMovementComponent* MotionUC661=Bot->GetCharacterMovement();
    if (PlanUC661&&MotionUC661&&ResultUC661.bValid&&
        (!ResultUC661.bClear||!Bot->IsReadyForOpenPlayPass52(this)))
    {
        I.Velocity=Convert(GetBallPhysicsVelocity());
        const auto LaunchAtUC661=[&](const SoccerSelfContactAuditUC65::V& PointUC661,
            SoccerSelfContactAuditUC65::V& OutUC661)
        {
            const FVector StartUC661(PointUC661.X,PointUC661.Y,PointUC661.Z);
            FVector KickUC661;
            float TravelUC661=0.f,BaseUC661=0.f;
            bool bLowUC661=false;
            if (!CalculateTargetKickLaunch(Target,Speed,MinTime,MaxTime,false,KickUC661,
                TravelUC661,BaseUC661,bLowUC661,&StartUC661)) return false;
            OutUC661=Convert(KickUC661);
            return true;
        };
        *PlanUC661=SoccerPassExitUC66::Plan(I,Convert(Bot->GetActorLocation()),Convert(Target),
            MotionUC661->GetMaxAcceleration(),MotionUC661->GetMaxSpeed(),MotionUC661->GroundFriction,
            Bot->GetAIKickPhysicalContactRadius52()-4.f,RemainingUC661,ResultUC661.Shift,LaunchAtUC661);
    }
    return ResultUC661;
}

bool ASoccerBall::EstimateTargetKickTravelTime(
    const FVector& TargetLocation, float HorizontalSpeed, float MinTravelTime,
    float MaxTravelTime, bool bAirTarget, float& OutTravelTime) const
{
    FVector LaunchVelocity;
    float BaseSpeed = 0.0f;
    bool bShort = false;
    return CalculateTargetKickLaunch(TargetLocation, HorizontalSpeed, MinTravelTime, MaxTravelTime,
        bAirTarget, LaunchVelocity, OutTravelTime, BaseSpeed, bShort);
}

bool ASoccerBall::BuildPredictedTargetKickTrajectory(
    const FVector& TargetLocation, float HorizontalSpeed, float MinTravelTime,
    float MaxTravelTime, bool bAirTarget, float MaxPredictionTime,
    float SampleInterval, TArray<FSoccerBallTrajectorySample>& OutSamples) const
{
    OutSamples.Reset();
    FVector LaunchVelocity;
    float NominalTime = 0.0f;
    float BaseSpeed = 0.0f;
    bool bShort = false;
    if (!CalculateTargetKickLaunch(TargetLocation, HorizontalSpeed, MinTravelTime, MaxTravelTime,
        bAirTarget, LaunchVelocity, NominalTime, BaseSpeed, bShort))
    {
        return false;
    }
    return BuildPredictedTrajectoryInternal(MaxPredictionTime, SampleInterval, OutSamples, &LaunchVelocity);
}

ASoccerBall::FOwnBodyPreview23 ASoccerBall::EvaluateOwnBodyPath23(
    const ASoccerCharacterBase* Kicker, const FVector& LaunchVelocity,
    const FVector& PlayerVelocity, bool bShortGround,
    const FVector* StartInLiveCapsuleFrameUC433) const
{
    FOwnBodyPreview23 Result;
    if (!IsValid(Kicker) || Kicker->GetPlayerRole() == ESoccerPlayerRole::Goalkeeper ||
        !GetWorld() || LaunchVelocity.ContainsNaN() || PlayerVelocity.ContainsNaN()) return Result;
    const UCapsuleComponent* Capsule = Kicker->GetCapsuleComponent();
    if (!IsValid(Capsule)) return Result;

    const FVector Start = StartInLiveCapsuleFrameUC433 ? *StartInLiveCapsuleFrameUC433 : GetActorLocation();
    const FVector Center = Capsule->GetComponentLocation();
    if (Start.ContainsNaN() || Center.ContainsNaN()) return Result;
    const FVector Direction = LaunchVelocity.GetSafeNormal2D();
    if (Direction.IsNearlyZero()) return Result;
    const FVector Outward = (Start - Center).GetSafeNormal2D();
    // Same conservative margin as 2.2, not a change to physical collision size.
    const float Radius = FMath::Max(1.f, GetBallRadiusCm() *
        FMath::Clamp(PassiveCharacterBodyBallRadiusScale, 0.50f, 1.25f) - 2.f);
    const float ExpandedRadius = Capsule->GetScaledCapsuleRadius() + Radius;
    FVector AxisStart, AxisEnd;
    GetCapsuleAxisSegment(Capsule, AxisStart, AxisEnd);
    const auto AxisDistance = [&](const FVector& Point)
    {
        return FVector::Dist(Point, ClosestPointOnSegment(Point, AxisStart, AxisEnd));
    };
    const float StartDistance = AxisDistance(Start);
    Result.bValid = true;
    Result.StartGap = StartDistance - ExpandedRadius;
    Result.MinRelativeGap = Result.StartGap;
    Result.bStartsInside = IsPointInsideExpandedCapsule(Start, Capsule, Radius);
    const float GravityZ = bShortGround ? 0.f : GetWorld()->GetGravityZ();

    // Preserve the 2.2 static decision, including the outward/tangential
    // exemption and initially overlapping exit. Same three 40 ms samples.
    if (Outward.IsNearlyZero() || FVector::DotProduct(Outward, Direction) < -0.10f)
    {
        FVector Previous = Start;
        for (int32 Step = 1; Step <= 3; ++Step)
        {
            const float T = 0.04f * Step;
            FVector Next = Start + LaunchVelocity * T;
            Next.Z += 0.5f * GravityZ * T * T;
            if (Result.bStartsInside)
            {
                if (AxisDistance(Next) + 2.f < StartDistance)
                {
                    Result.bStaticBlocked = true;
                    break;
                }
            }
            else
            {
                float Alpha = 0.f;
                FVector Location, Normal;
                if (FindFirstSegmentCapsuleContact(Previous, Next, Capsule, Radius,
                    Alpha, Location, Normal))
                {
                    Result.bStaticBlocked = true;
                    break;
                }
            }
            Previous = Next;
        }
    }

    // 2.3: all samples in the CURRENT capsule frame. Subtract the predicted
    // capsule displacement, not the velocity from a world-space hit normal.
    // Constant current player velocity is a short-horizon approximation;
    // no guessed turn, acceleration, navigation result or future contact.
    // The existing physical detector still handles real impacts independently.
    constexpr float Dt = 0.02f;
    constexpr int32 Steps = 6;
    const float MinimumApproach = FMath::Max(80.f, PassiveCharacterBodyMinimumApproachSpeed);
    const float Damping = FMath::Max(0.f, bShortGround ? GroundLinearDamping : AirLinearDamping);
    const float Decay = FMath::Exp(-Damping * Dt);
    FVector BallPosition = Start;
    FVector BallVelocity = LaunchVelocity;
    FVector Previous = Start;
    bool bInitialOverlap = Result.bStartsInside;
    bool bInside = bInitialOverlap;
    // Keep the reference for an initial overlap until it has actually exited.
    // A normal outward touch must not be cancelled merely for starting inside.
    for (int32 Step = 1; Step <= Steps; ++Step)
    {
        const float T = Dt * Step;
        FVector NextVelocity = BallVelocity;
        NextVelocity.Z += GravityZ * Dt;
        NextVelocity *= Decay;
        BallPosition += (BallVelocity + NextVelocity) * (0.5f * Dt);
        BallVelocity = NextVelocity;
        const FVector Next = BallPosition - PlayerVelocity * T;
        const FVector RelativeStep = Next - Previous;
        const float PrevDistance = AxisDistance(Previous);
        const float NextDistance = AxisDistance(Next);
        // A cheap Lipschitz bound avoids expensive sweeps far from the body.
        if (PrevDistance - RelativeStep.Size() > ExpandedRadius)
        {
            Result.MinRelativeGap = FMath::Min(Result.MinRelativeGap, NextDistance - ExpandedRadius);
            bInside = false;
            bInitialOverlap = false;
            Previous = Next;
            continue;
        }

        // Distance to the capsule axis along a segment is convex. Find the
        // minimum even when both endpoints lie outside (no tunnelling).
        float Lo = 0.f, Hi = 1.f;
        for (int32 Iter = 0; Iter < 12; ++Iter)
        {
            const float A = (2.f * Lo + Hi) / 3.f;
            const float B = (Lo + 2.f * Hi) / 3.f;
            if (AxisDistance(FMath::Lerp(Previous, Next, A)) <
                AxisDistance(FMath::Lerp(Previous, Next, B))) Hi = B;
            else Lo = A;
        }
        const float MinAlpha = (Lo + Hi) * 0.5f;
        const float MinDistance = FMath::Min(FMath::Min(PrevDistance, NextDistance),
            AxisDistance(FMath::Lerp(Previous, Next, MinAlpha)));
        Result.MinRelativeGap = FMath::Min(Result.MinRelativeGap, MinDistance - ExpandedRadius);
        const FVector ObservedRelativeVelocity = RelativeStep / Dt;
        if (bInside)
        {
            const FVector Normal = (Previous - ClosestPointOnSegment(Previous, AxisStart, AxisEnd)).GetSafeNormal();
            const float Approach = -FVector::DotProduct(ObservedRelativeVelocity, Normal);
            // Initial penetration alone isn't a hit. Reject only meaningful
            // deeper entry, with real inward relative motion. If the ball
            // exits, a later re-entry is treated just like any outside sweep.
            const FVector Radial = (Previous - Center).GetSafeNormal2D();
            const float HorizontalInward = -FVector::DotProduct(ObservedRelativeVelocity, Radial);
            if (bInitialOverlap && MinDistance + 2.f < StartDistance &&
                Approach >= MinimumApproach && HorizontalInward >= MinimumApproach)
            {
                Result.bRelativeBlocked = true;
                Result.RelativeHitMs = (T - Dt + Dt * MinAlpha) * 1000.f;
                Result.RelativeApproach = Approach;
                break;
            }
        }
        else if (MinDistance <= ExpandedRadius)
        {
            float Alpha = 0.f;
            FVector Location, Normal;
            if (FindFirstSegmentCapsuleContact(Previous, Next, Capsule, Radius,
                Alpha, Location, Normal))
            {
                const float Approach = -FVector::DotProduct(ObservedRelativeVelocity, Normal);
                if (Approach >= MinimumApproach)
                {
                    Result.bRelativeBlocked = true;
                    Result.RelativeHitMs = (T - Dt + Dt * Alpha) * 1000.f;
                    Result.RelativeApproach = Approach;
                    break;
                }
            }
        }
        bInside = NextDistance <= ExpandedRadius;
        if (!bInside) bInitialOverlap = false;
        Previous = Next;
    }
    return Result;
}

bool ASoccerBall::WouldTargetKickCrossOwnBody22(const ASoccerCharacterBase* Kicker,
    const FVector& TargetLocation, float HorizontalSpeed,
    float MinTravelTime, float MaxTravelTime, bool* bOutPredictiveOnly) const
{
    if (bOutPredictiveOnly) *bOutPredictiveOnly = false;
    if (!IsValid(Kicker) || Kicker->GetPlayerRole() == ESoccerPlayerRole::Goalkeeper ||
        TargetLocation.ContainsNaN() || !GetWorld()) return false;
    FVector LaunchVelocity;
    float TravelTime = 0.f, BaseSpeed = 0.f;
    bool bShortGround = false;
    if (!CalculateTargetKickLaunch(TargetLocation, HorizontalSpeed, MinTravelTime,
        MaxTravelTime, false, LaunchVelocity, TravelTime, BaseSpeed, bShortGround)) return false;
    const FOwnBodyPreview23 Preview = EvaluateOwnBodyPath23(Kicker, LaunchVelocity,
        Kicker->GetVelocity(), bShortGround);
    const bool bPredictiveOnly = bUseKickDiag23PredictiveGuard &&
        Preview.bRelativeBlocked && !Preview.bStaticBlocked;
    if (bOutPredictiveOnly) *bOutPredictiveOnly = bPredictiveOnly;
    return Preview.bStaticBlocked || bPredictiveOnly;
}

// Same nominal target-kick model and the same static/moving capsule guard
// as the live decision. A translation into the unchanged live capsule frame
// lets us reuse the exact capsule geometry without moving either actor.
bool ASoccerBall::IsPredictedTargetKickExitClearUC433(const ASoccerCharacterBase* Kicker,
    const FVector& PredictedBall, const FVector& PredictedPlayer,
    const FVector& PredictedVelocity, const FVector& TargetLocation,
    float HorizontalSpeed, float MinTravelTime, float MaxTravelTime) const
{
    if (!IsValid(Kicker) || Kicker->GetPlayerRole()==ESoccerPlayerRole::Goalkeeper ||
        !GetWorld() || PredictedBall.ContainsNaN() || PredictedPlayer.ContainsNaN() ||
        PredictedVelocity.ContainsNaN() || TargetLocation.ContainsNaN() ||
        !FMath::IsFinite(HorizontalSpeed) || HorizontalSpeed<=0.f ||
        !FMath::IsFinite(MinTravelTime) || !FMath::IsFinite(MaxTravelTime) ||
        MinTravelTime<=0.f || MaxTravelTime<MinTravelTime) return false;
    const UCapsuleComponent* Capsule=Kicker->GetCapsuleComponent();
    if (!IsValid(Capsule)) return false;
    FVector LaunchVelocity;
    float TravelTime=0.f, BaseSpeed=0.f;
    bool bShortGround=false;
    if (!CalculateTargetKickLaunch(TargetLocation,HorizontalSpeed,MinTravelTime,MaxTravelTime,
        false,LaunchVelocity,TravelTime,BaseSpeed,bShortGround,&PredictedBall)) return false;
    // The character capsule is upright and translates with the actor. Its
    // relative position is invariant under this world-space translation.
    const FVector StartInLiveCapsuleFrame=PredictedBall+(Kicker->GetActorLocation()-PredictedPlayer);
    const FOwnBodyPreview23 Preview=EvaluateOwnBodyPath23(Kicker,LaunchVelocity,
        PredictedVelocity,bShortGround,&StartInLiveCapsuleFrame);
    return Preview.bValid && !Preview.bStaticBlocked &&
        !(bUseKickDiag23PredictiveGuard && Preview.bRelativeBlocked);
}

// Use the exact horizontal scaling of the corresponding live launch. Read-only.
bool ASoccerBall::WouldDribbleTouchCrossOwnBody341(const ASoccerCharacterBase* Kicker,
    const FVector& Direction, float TouchSpeed, float UpwardSpeed) const
{
    if (!IsValid(Kicker) || !GetWorld()) return true;
    FVector Launch = Direction.GetSafeNormal2D() * GetScaledHorizontalLaunchSpeed(TouchSpeed, 0.f, SessionDribbleHorizontalScale);
    Launch.Z = UpwardSpeed;
    const FOwnBodyPreview23 Preview = EvaluateOwnBodyPath23(Kicker, Launch, Kicker->GetVelocity(), false);
    return !Preview.bValid || Preview.bStaticBlocked || (bUseKickDiag23PredictiveGuard && Preview.bRelativeBlocked);
}

bool ASoccerBall::WouldChargedKickCrossOwnBody341(const ASoccerCharacterBase* Kicker,
    const FVector& Target, float HorizontalSpeed) const
{
    if (!IsValid(Kicker) || !GetWorld() || Target.ContainsNaN()) return true;
    const FVector Delta = Target - GetActorLocation();
    const float Distance = Delta.Size2D();
    if (Distance < 10.f) return true;
    const float Speed = GetScaledHorizontalLaunchSpeed(HorizontalSpeed, 100.f);
    const float Time = Distance / Speed;
    FVector Launch = Delta.GetSafeNormal2D() * Speed;
    Launch.Z = -.5f * GetWorld()->GetGravityZ() * Time;
    const FOwnBodyPreview23 Preview = EvaluateOwnBodyPath23(Kicker, Launch, Kicker->GetVelocity(), false);
    return !Preview.bValid || Preview.bStaticBlocked || (bUseKickDiag23PredictiveGuard && Preview.bRelativeBlocked);
}

bool ASoccerBall::CaptureTwoPhaseModel343105383(const FVector& Direction, bool bResetSpin,
    SoccerRollingPrediction343105382::FModel& Model, double& Spin) const
{
    const FVector Dir=Direction.GetSafeNormal2D();
    const float Radius=GetBallRadiusCm();
    if (!BallMesh || !GetWorld() || !IsNearGroundForPrediction() || Dir.ContainsNaN() || Dir.IsNearlyZero() ||
        !FMath::IsFinite(Radius) || Radius<5.f || Radius>30.f ||
        FMath::Abs(GetActorLocation().Z-CachedPredictionGroundZ-Radius)>5.f ||
        FMath::Abs(GetBallPhysicsVelocity().Z)>10.f) return false;
    // The calibration was obtained with the configured ground damping. If
    // physical settings are changed, opt out rather than extrapolate blindly.
    if (!FMath::IsNearlyEqual(GroundLinearDamping,1.8f,.05f) ||
        !FMath::IsNearlyEqual(GroundAngularDamping,3.f,.05f)) return false;
    Model.LinearDamping=GroundLinearDamping;
    Model.AngularDamping=GroundAngularDamping;
    Model.SlideAcceleration=RollingShadowSlideAcceleration343105382;
    Model.SpinGain=RollingShadowSpinGain343105382;
    Model.RollDamping=RollingShadowDamping343105382;
    Model.StopSpeed=GetRollingStopSpeed34393();
    Spin=0.0;
    if (!bResetSpin)
    {
        const FVector Omega=BallMesh->GetPhysicsAngularVelocityInDegrees()*FMath::DegreesToRadians(1.f);
        const FVector Tangent=FVector::CrossProduct(Omega,FVector::UpVector)*Radius;
        Spin=FVector::DotProduct(Tangent,Dir);
        const float Side=(Tangent-Dir*static_cast<float>(Spin)).Size2D();
        if (Omega.ContainsNaN() || !FMath::IsFinite(Side) || Side>FMath::Max(15.f,.10f*GetBallPhysicsVelocity().Size2D()) ||
            FMath::Abs(Omega.Z)*Radius>15.f || Spin < -5.0) return false;
    }
    return SoccerRollingPrediction343105382::IsModelValid(Model);
}

bool ASoccerBall::FindTwoPhaseAutoPassInput343105383(const FVector& Direction, float Distance, float MaxInput,
    bool bResetSpin, float& OutInput) const
{
    OutInput=0.f;
    float Scale=0.f,Damping=0.f;
    SoccerRollingPrediction343105382::FModel Model;
    double Spin=0.0,Speed=0.0;
    if (!FMath::IsFinite(MaxInput) || MaxInput<=0.f || !GetRollingDribbleModel34391(Scale,Damping) ||
        !CaptureTwoPhaseModel343105383(Direction,bResetSpin,Model,Spin) ||
        !SoccerRollingPrediction343105382::SolveSpeed(Model,Distance,Spin,
            FMath::Min(1800.f,MaxInput*Scale),Speed)) return false;
    OutInput=static_cast<float>(Speed)/Scale;
    return FMath::IsFinite(OutInput) && OutInput>0.f;
}

bool ASoccerBall::BuildTwoPhaseGroundPath343105383(const FVector& Direction, float Speed, bool bResetSpin,
    float Horizon, float Step, TArray<FSoccerBallTrajectorySample>& OutSamples) const
{
    OutSamples.Reset();
    using namespace SoccerRollingPrediction343105382;
    FModel Model; FState State; double Spin=0.0;
    const FVector Dir=Direction.GetSafeNormal2D(), Start=GetActorLocation();
    if (Start.ContainsNaN() || !FMath::IsFinite(Speed) || Speed>1800.f ||
        !FMath::IsFinite(Horizon) || Horizon<=0.f || !FMath::IsFinite(Step) || Step<=0.f ||
        !CaptureTwoPhaseModel343105383(Dir,bResetSpin,Model,Spin) || !Initialize(Model,Speed,Spin,State)) return false;
    const float Radius=GetBallRadiusCm();
    const float Limit=FMath::Min(4.f,Horizon), Interval=FMath::Clamp(Step,.02f,.10f);
    const float Ground=CachedPredictionGroundZ;
    UWorld* World=GetWorld();
    FCollisionQueryParams Query(SCENE_QUERY_STAT(SoccerBallTrajectoryPrediction),false,this);
    Query.AddIgnoredActor(this);
    FCollisionObjectQueryParams Objects;
    Objects.AddObjectTypesToQuery(ECC_WorldStatic);
    Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
    Objects.AddObjectTypesToQuery(ECC_PhysicsBody);
    const FCollisionShape Shape=FCollisionShape::MakeSphere(FMath::Max(1.f,Radius*.90f));
    FVector Previous=Start;
    const auto Add=[&](float T,const FVector& P)
    {
        FSoccerBallTrajectorySample Sample;
        Sample.TimeFromNow=T; Sample.Location=P;
        Sample.Velocity=Dir*static_cast<float>(State.Speed);
        Sample.bBallStopped=State.Speed==0.0; Sample.bNearGround=true;
        OutSamples.Add(Sample);
    };
    Add(0.f,Start);
    // The scalar model is only for a flat, clear path. A collision or changed
    // floor invalidates the entire preview, never a fabricated clean prefix.
    // No ball/player transform or physics setting is changed here.
    double Time=0.0;
    while (Time<Limit-1.e-6 && State.Speed>0.0)
    {
        const double Dt=std::fmin(static_cast<double>(Interval),Limit-Time);
        if (!Advance(Model,State,Dt)) { OutSamples.Reset(); return false; }
        Time+=Dt;
        const FVector Next=Start+Dir*static_cast<float>(State.Distance);
        FHitResult Hit, Floor;
        const bool bBlocked=World->SweepSingleByObjectType(Hit,Previous,Next,FQuat::Identity,Objects,Shape,Query) && Hit.bBlockingHit;
        const bool bFloor=World->LineTraceSingleByChannel(Floor,Next+FVector::UpVector*2.f,
            Next-FVector::UpVector*(Radius+8.f),ECC_Visibility,Query) && Floor.bBlockingHit &&
            Floor.ImpactNormal.Z>=.98f && FMath::Abs(Floor.ImpactPoint.Z-Ground)<=3.f;
        if (bBlocked || !bFloor || Next.ContainsNaN()) { OutSamples.Reset(); return false; }
        Add(static_cast<float>(Time),Next); Previous=Next;
    }
    return OutSamples.Num()>1;
}

bool ASoccerBall::BuildPredictedTwoPhaseAutoPass343105383(const FVector& Direction, float Input, bool bResetSpin,
    float Horizon, float Step, TArray<FSoccerBallTrajectorySample>& OutSamples) const
{
    OutSamples.Reset();
    if (!FMath::IsFinite(Input) || Input<=0.f) return false;
    return BuildTwoPhaseGroundPath343105383(Direction,
        GetScaledHorizontalLaunchSpeed(Input,0.f,SessionDribbleHorizontalScale),bResetSpin,Horizon,Step,OutSamples);
}

bool ASoccerBall::BuildPredictedTwoPhaseLive343105383(float Horizon, float Step,
    TArray<FSoccerBallTrajectorySample>& OutSamples) const
{
    OutSamples.Reset();
    if (!IsAvailableForTrajectoryPrediction()) return false;
    const FVector V=GetBallPhysicsVelocity();
    return BuildTwoPhaseGroundPath343105383(V.GetSafeNormal2D(),V.Size2D(),false,Horizon,Step,OutSamples);
}

bool ASoccerBall::KickRollingAutoPass34310538(const FVector& Direction, float Input)
{
    const FVector SafeDirection=Direction.GetSafeNormal2D();
    float Scale=0.f,Damping=0.f;
    if (!BallMesh || !GetWorld() || !GetRollingDribbleModel34391(Scale,Damping) ||
        SafeDirection.ContainsNaN() || SafeDirection.IsNearlyZero() || !FMath::IsFinite(Input) || Input<=0.f)
        return false;
    const float Speed=GetScaledHorizontalLaunchSpeed(Input,0.f,SessionDribbleHorizontalScale);
    if (!FMath::IsFinite(Speed) || Speed<=0.f) return false;
    FScopedBallLaunchDiag1 KickDiagLaunch(*this,Input,TEXT("TARGET_ROLL"));
    SetPossessed(false);
    ClearAccumulatedPhysicsForcesUE427(BallMesh);
    BallMesh->SetLinearDamping(GroundLinearDamping);
    BallMesh->SetAngularDamping(GroundAngularDamping);
    BallMesh->SetPhysicsLinearVelocity(SafeDirection*Speed,false);
    BallMesh->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector,false);
    BallMesh->WakeAllRigidBodies();
    KickDiagLaunch.MarkLaunch();
    ++TargetKickLaunchSerial;
    MarkTrajectoryChanged();
    PlayKickAudio(Speed);
    return true;
}

void ASoccerBall::KickToTarget(
    const FVector& TargetLocation, float HorizontalSpeed, float MinTravelTime, float MaxTravelTime)
{
    FScopedBallLaunchDiag1 KickDiagLaunch(*this, HorizontalSpeed, TEXT("TARGET"));
    if (BallMesh == nullptr)
    {
        return;
    }
    SetPossessed(false);
    FVector LaunchVelocity;
    float TravelTime = 0.0f;
    float BaseSpeed = 0.0f;
    bool bShortGround = false;
    if (!CalculateTargetKickLaunch(TargetLocation, HorizontalSpeed, MinTravelTime, MaxTravelTime,
        false, LaunchVelocity, TravelTime, BaseSpeed, bShortGround))
    {
        return;
    }
    // The technical profile and montage selection are resolved at this point.
    const auto* ScopeUC671=FSoccerKickDiagScope1::Get();
    if (ScopeUC671&&ScopeUC671->Intent==ESoccerKickIntentDiag1::Clear&&
        IsValid(ScopeUC671->Actor)&&ScopeUC671->Actor->GetWorld()==GetWorld())
        AdjustFieldClearanceUC671(ScopeUC671->Actor,LaunchVelocity);
    BallMesh->SetPhysicsLinearVelocity(LaunchVelocity, false);
#if WITH_EDITOR && WITH_EDITORONLY_DATA
    KickDiagLaunch.SetShotUC68(TargetLocation,LaunchVelocity,TravelTime);
#endif
    KickDiagLaunch.MarkLaunch();
    ++TargetKickLaunchSerial;
    BallMesh->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector);
    BallMesh->WakeAllRigidBodies();
    PlayKickAudio(LaunchVelocity.Size());
    if (GEngine)
    {
        const FString Message = bShortGround
            ? FString::Printf(TEXT("Pase rasante: %.0f cm/s"), LaunchVelocity.Size2D())
            : FString::Printf(TEXT("Pase/tiro: horizontal %.0f cm/s"), LaunchVelocity.Size2D());
        GEngine->AddOnScreenDebugMessage(-1, 1.2f, bShortGround ? FColor::Green : FColor::Cyan, Message);
    }
}

float ASoccerBall::CalculateGroundPassInput6AN(float DistanceCm, bool* bWithinCalibration) const
{
    // Plan the rolling phase using the configured grass damping, not a
    // possibly stale airborne rigid-body setting during possession.
    const float Damping = FMath::Clamp(GroundLinearDamping, 0.1f, 3.f);
    const float Required = SoccerPassShared::GroundPassRequiredInput6AN(DistanceCm, Damping, HorizontalLaunchSpeedScale);
    if (bWithinCalibration) *bWithinCalibration = Required <= 4400.f;
    return SoccerPassShared::GroundPassInput6AN(DistanceCm, Damping, HorizontalLaunchSpeedScale);
}

void ASoccerBall::KickGroundToTarget(
    const FVector& TargetLocation,
    float HorizontalSpeed
)
{
    FScopedBallLaunchDiag1 KickDiagLaunch(*this, HorizontalSpeed, TEXT("GROUND"));
    if (BallMesh == nullptr)
    {
        return;
    }

    SetPossessed(false);

    FVector Direction =
        TargetLocation -
        GetActorLocation();

    Direction.Z =
        0.0f;

    Direction =
        Direction.GetSafeNormal();

    if (Direction.IsNearlyZero())
    {
        return;
    }

    const float ScaledHorizontalSpeed =
        GetScaledHorizontalLaunchSpeed(
            HorizontalSpeed,
            100.0f
        );

    BallMesh->SetPhysicsLinearVelocity(
        Direction *
        ScaledHorizontalSpeed,
        false
    );

    BallMesh->
        SetPhysicsAngularVelocityInDegrees(
            FVector::ZeroVector,
            false
        );

    KickDiagLaunch.MarkLaunch();
    BallMesh->WakeAllRigidBodies();
    PlayKickAudio(ScaledHorizontalSpeed);

    if (GEngine)
    {
        GEngine->AddOnScreenDebugMessage(
            -1,
            1.0f,
            FColor::Green,
            FString::Printf(
                TEXT(
                    "Pase rasante forzado: %.0f cm/s"
                ),
                ScaledHorizontalSpeed
            )
        );
    }
}

void ASoccerBall::KickToAirTarget(
    const FVector& TargetLocation,
    float HorizontalSpeed,
    float MinTravelTime,
    float MaxTravelTime,
    bool bPlayKickSound
)
{
    FScopedBallLaunchDiag1 KickDiagLaunch(*this, HorizontalSpeed, TEXT("AIR"));
    if (BallMesh == nullptr)
    {
        return;
    }

    SetPossessed(false);

    FVector LaunchVelocity;
    float TravelTime = 0.0f;
    float BaseHorizontalSpeed = 0.0f;
    bool bShortGround = false;
    if (!CalculateTargetKickLaunch(TargetLocation, HorizontalSpeed, MinTravelTime, MaxTravelTime,
        true, LaunchVelocity, TravelTime, BaseHorizontalSpeed, bShortGround))
    {
        return;
    }

    /*
     * La pelota puede haber estado poseída cerca del césped y conservar el
     * damping terrestre hasta el próximo Tick. Sincronizamos el rigid body
     * antes de asignar la velocidad, igual que en los contactos aéreos.
     */
    ClearAccumulatedPhysicsForcesUE427(BallMesh);
    BallMesh->SetLinearDamping(AirLinearDamping);
    BallMesh->SetAngularDamping(AirAngularDamping);
    BallMesh->WakeAllRigidBodies();

    BallMesh->SetPhysicsLinearVelocity(
        LaunchVelocity,
        false
    );
#if WITH_EDITOR && WITH_EDITORONLY_DATA
    KickDiagLaunch.SetShotUC68(TargetLocation,LaunchVelocity,TravelTime);
#endif
    KickDiagLaunch.MarkLaunch();
    ++TargetKickLaunchSerial;

    BallMesh->
        SetPhysicsAngularVelocityInDegrees(
            FVector::ZeroVector
        );

    BallMesh->WakeAllRigidBodies();
    MarkTrajectoryChanged();
    if (bPlayKickSound)
    {
        PlayKickAudio(LaunchVelocity.Size());
    }

    if (GEngine)
    {
        GEngine->AddOnScreenDebugMessage(
            -1,
            1.5f,
            FColor::Yellow,
            FString::Printf(
                TEXT(
                    "AirTarget | solicitada %.0f | "
                    "base final %.0f | inicial damping %.0f | "
                    "scale %.2f"
                ),
                HorizontalSpeed,
                BaseHorizontalSpeed,
                LaunchVelocity.Size2D(),
                FMath::Max(0.01f, HorizontalLaunchSpeedScale)
            )
        );
    }
}

void ASoccerBall::ChargedKickToTarget(
    const FVector& TargetLocation,
    float HorizontalSpeed
)
{
    FScopedBallLaunchDiag1 KickDiagLaunch(*this, HorizontalSpeed, TEXT("CHARGE"));
    if (BallMesh == nullptr)
    {
        return;
    }

    SetPossessed(false);

    const float ScaledHorizontalSpeed =
        GetScaledHorizontalLaunchSpeed(
            HorizontalSpeed,
            100.0f
        );

    const FVector Start =
        GetActorLocation();

    FVector End =
        TargetLocation;

    End.Z =
        Start.Z;

    const FVector Displacement =
        End -
        Start;

    FVector HorizontalDisplacement =
        Displacement;

    HorizontalDisplacement.Z =
        0.0f;

    const float Distance2D =
        HorizontalDisplacement.Size();

    if (Distance2D < 10.0f)
    {
        return;
    }

    /*
     * En el disparo cargado no usamos los l�mites de
     * tiempo de KickToTarget.
     */
    const float TravelTime =
        Distance2D /
        ScaledHorizontalSpeed;

    const FVector DirectionXY =
        HorizontalDisplacement.
        GetSafeNormal();

    const FVector VelocityXY =
        DirectionXY *
        ScaledHorizontalSpeed;

    const float GravityZ =
        GetWorld()->GetGravityZ();

    const float VelocityZ =
        (
            Displacement.Z -
            0.5f *
            GravityZ *
            TravelTime *
            TravelTime
            ) /
        TravelTime;

    const FVector LaunchVelocity =
        VelocityXY +
        FVector::UpVector *
        VelocityZ;

    BallMesh->SetPhysicsLinearVelocity(
        LaunchVelocity,
        false
    );

    BallMesh->
        SetPhysicsAngularVelocityInDegrees(
            FVector::ZeroVector
        );

#if WITH_EDITOR && WITH_EDITORONLY_DATA
    KickDiagLaunch.SetShotUC68(TargetLocation,LaunchVelocity,TravelTime);
#endif
    KickDiagLaunch.MarkLaunch();
#if WITH_EDITOR && WITH_EDITORONLY_DATA
    // Separate from the gameplay serial used by KickToTarget and autopasses.
    ++ChargedLaunchCountUC6861;
#endif
    BallMesh->WakeAllRigidBodies();
    PlayKickAudio(LaunchVelocity.Size());

    if (GEngine)
    {
        GEngine->AddOnScreenDebugMessage(
            -1,
            1.2f,
            FColor::Purple,
            FString::Printf(
                TEXT(
                    "Disparo cargado: %.0f cm/s"
                ),
                ScaledHorizontalSpeed
            )
        );
    }
}

void ASoccerBall::StopBallKeepingPhysics()
{
    if (BallMesh == nullptr)
    {
        return;
    }

#if WITH_EDITOR && WITH_EDITORONLY_DATA
    const bool bAuditActionUC64=CanAuditBallUC64();
    const FVector BeforeUC64=bAuditActionUC64?GetBallPhysicsVelocity():FVector::ZeroVector;
    const FVector PositionUC64=bAuditActionUC64?GetActorLocation():FVector::ZeroVector;
    const int32 RevisionUC64=bAuditActionUC64?GetTrajectoryRevision():0;
#endif
    if (bLogKickDiag1)
        for (auto& Sample : KickSamplesDiag1) ++Sample.Reset;
    BallMesh->SetSimulatePhysics(true);
    ClearAccumulatedPhysicsForcesUE427(BallMesh);
    BallMesh->WakeAllRigidBodies();

    BallMesh->SetPhysicsLinearVelocity(FVector::ZeroVector);
    BallMesh->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector);
    ResetPassiveCharacterBodyContactTracking(true);
    MarkTrajectoryChanged();
#if WITH_EDITOR && WITH_EDITORONLY_DATA
    if (bAuditActionUC64)
        TraceBallActionUC64(TEXT("EXPLICIT_RESET"),nullptr,BeforeUC64,PositionUC64,RevisionUC64);
#endif
}

void ASoccerBall::DribbleTouch(
    const FVector& Direction,
    float TouchSpeed,
    float UpwardSpeed,
    bool /*bUsePreLaunchSeparation*/
)
{
    FScopedBallLaunchDiag1 KickDiagLaunch(*this, TouchSpeed, TEXT("TOUCH"));
    if (BallMesh == nullptr)
    {
        return;
    }

    FVector SafeDirection =
        Direction;

    SafeDirection.Z =
        0.0f;

    SafeDirection =
        SafeDirection.GetSafeNormal();

    if (SafeDirection.IsNearlyZero())
    {
        return;
    }

    const float ScaledTouchSpeed =
        GetScaledHorizontalLaunchSpeed(
            TouchSpeed,
            0.0f,
            SessionDribbleHorizontalScale
        );

    BallMesh->SetSimulatePhysics(
        true
    );

    BallMesh->WakeAllRigidBodies();

    FVector NewVelocity =
        SafeDirection *
        ScaledTouchSpeed;

    /*
     * El impulso vertical de conducci�n no pasa por el
     * multiplicador horizontal.
     */
    NewVelocity.Z =
        UpwardSpeed;

    BallMesh->SetPhysicsLinearVelocity(
        NewVelocity,
        false
    );

    KickDiagLaunch.MarkLaunch();
    MarkTrajectoryChanged();
    LastDribbleTime34221 = GetWorld() ? GetWorld()->GetTimeSeconds() : -1000.f;
    LastDribbleInput34221 = TouchSpeed;
    LastDribbleScale34221 = FMath::Max(0.f, SessionDribbleHorizontalScale >= 0.f
        ? SessionDribbleHorizontalScale : HorizontalLaunchSpeedScale);
    LastDribbleActual34221 = GetBallPhysicsVelocity().Size2D();
    LastDribbleRevision34221 = GetTrajectoryRevision();
    if (TurnBallTrace34221.bActive)
        TraceTurnBallEvent34221(TEXT("DRIB_TOUCH"), nullptr, TurnBallTrace34221.LastVelocity, GetBallPhysicsVelocity());
    if (const auto* Rondo = ASoccerRondoGameMode::Find(this))
    {
        if (Rondo->IsOurBall(this))
            UE_LOG(LogTemp, Display, TEXT("[Rondo7] DRIBBLE TOUCH requested=%.1f actualXY=%.1f actualZ=%.1f"),
                TouchSpeed, GetBallPhysicsVelocity().Size2D(), GetBallPhysicsVelocity().Z);
    }
}


// KickDiag1 -----------------------------------------------------------------
void ASoccerBall::LogKickMissDiag1(const ASoccerAICharacter* Kicker,
    ESoccerKickIntentDiag1 Intent, const TCHAR* Reason)
{
    if (!bLogKickDiag1 || !IsValid(Kicker)) return;
    const uint32 Id = ++KickSerialDiag1;
    UE_LOG(LogTemp, Display, TEXT("[KickDiag] MISS id=%u t=%d type=%s"),
        Id, static_cast<int32>(Kicker->GetTeam()), SoccerKickIntentNameDiag1(Intent));
    UE_LOG(LogTemp, Display, TEXT("[KickDiag] WHY id=%u %s"), Id, Reason);
    UE_LOG(LogTemp, Display, TEXT("[KickDiag] BOT id=%u %s"), Id, *Kicker->GetName());
}

void ASoccerBall::RecordKickDiag1(ASoccerAICharacter* Kicker,
    ESoccerKickIntentDiag1 Intent, float RequestedSpeed, const FVector& PlayerLocation,
    const FVector& PlayerVelocity, bool bLaunchCalled, const TCHAR* Method)
{
    if (!bLogKickDiag1) return;
    // Every later launch (including human or hand release) contaminates
    // existing samples, even when it has no explicit bot foot-kick scope.
    if (bLaunchCalled)
        for (auto& Sample : KickSamplesDiag1) ++Sample.NextLaunch;
    if (!GetWorld()) return;
    if (!IsValid(Kicker))
    {
        // In an all-bot match no anonymous foot launch should be silently
        // attributed to the last registered touch (which can be stale).
        if (bLaunchCalled)
            for (TActorIterator<ASoccerMatchManager> It(GetWorld()); It; ++It)
                if (IsValid(*It) && (*It)->GetSoccerBall() == this && (*It)->IsSimulationModeSIM1())
                {
                    UE_LOG(LogTemp, Display, TEXT("[KickDiag] UNSCOPED via=%s time=%.2f"), Method, GetWorld()->GetTimeSeconds());
                    break;
                }
        return;
    }
    if (Intent == ESoccerKickIntentDiag1::Hand || Intent == ESoccerKickIntentDiag1::Deflect)
    {
        if (bLaunchCalled)
            UE_LOG(LogTemp, Display, TEXT("[KickDiag] NONKICK type=%s t=%d"),
                SoccerKickIntentNameDiag1(Intent), static_cast<int32>(Kicker->GetTeam()));
        return;
    }
    if (!bLaunchCalled || !BallMesh || !BallMesh->IsSimulatingPhysics())
    {
        LogKickMissDiag1(Kicker, Intent, bLaunchCalled ? TEXT("NO_PHYSICS") : TEXT("NO_LAUNCH"));
        return;
    }
    FKickSampleDiag1 Sample;
    Sample.Id = ++KickSerialDiag1;
    Sample.Kicker = Kicker;
    Sample.StartTime = GetWorld()->GetTimeSeconds();
    Sample.BallStart = GetActorLocation();
    Sample.PlayerStart = PlayerLocation;
    Sample.Diag24LaunchFrame = Sample.Diag24PreviousFrame = Sample.Diag24CurrentFrame = GFrameCounter;
    const FVector BallVelocity = GetBallPhysicsVelocity();
    if (bLogKickDiag21 || bLogKickDiag24)
    {
        if (const UCapsuleComponent* Capsule = Kicker->GetCapsuleComponent())
        {
            Sample.bDiag21History = true;
            Sample.Diag21LaunchCapsule = Capsule->GetComponentLocation();
            Sample.Diag21LaunchBallVelocity = BallVelocity;
            Sample.Diag21LaunchPlayerVelocity = PlayerVelocity;
            Sample.Diag21PreviousCapsule = Sample.Diag21CurrentCapsule = Sample.Diag21LaunchCapsule;
            Sample.Diag21PreviousBall = Sample.Diag21CurrentBall = Sample.BallStart;
            Sample.Diag21PreviousTime = Sample.Diag21CurrentTime = Sample.StartTime;
        }
    }
    KickSamplesDiag1.Add(Sample);
    UE_LOG(LogTemp, Display, TEXT("[KickDiag] KICK id=%u t=%d type=%s"), Sample.Id,
        static_cast<int32>(Kicker->GetTeam()), SoccerKickIntentNameDiag1(Intent));
    UE_LOG(LogTemp, Display, TEXT("[KickDiag] BOT id=%u %s"), Sample.Id, *Kicker->GetName());
    UE_LOG(LogTemp, Display, TEXT("[KickDiag] V0 id=%u p=%.0f b=%.0f z=%.0f"),
        Sample.Id, PlayerVelocity.Size2D(), BallVelocity.Size2D(), BallVelocity.Z);
    UE_LOG(LogTemp, Display, TEXT("[KickDiag] REQ id=%u v=%.0f via=%s time=%.2f"),
        Sample.Id, RequestedSpeed, Method, Sample.StartTime);
    if (bLogKickDiag24)
    {
        const UCharacterMovementComponent* Movement = Kicker->GetCharacterMovement();
        UE_LOG(LogTemp, Display, TEXT("[KickDiag24] FRAME id=%u f=%llu post=%d rel=%d"),
            Sample.Id, static_cast<unsigned long long>(Sample.Diag24LaunchFrame),
            bKickDiag24PostPhysicsActive ? 1 : 0, KickDiag2Kicker.Get() == Kicker ? 1 : 0);
        UE_LOG(LogTemp, Display, TEXT("[KickDiag24] PHASE id=%u main=%d post=%d"),
            Sample.Id, KickDiag24LastPrimaryFrame == GFrameCounter ? 1 : 0,
            KickDiag24LastPostFrame == GFrameCounter ? 1 : 0);
        UE_LOG(LogTemp, Display, TEXT("[KickDiag24] GROUP id=%u ball=%d bot=%d move=%d"),
            Sample.Id, static_cast<int32>(PrimaryActorTick.TickGroup),
            static_cast<int32>(Kicker->PrimaryActorTick.TickGroup),
            Movement ? static_cast<int32>(Movement->PrimaryComponentTick.TickGroup) : -1);
    }
    if (bLogKickDiag23 && (Intent == ESoccerKickIntentDiag1::Drib || Intent == ESoccerKickIntentDiag1::Auto))
    {
        // Post-launch audit using applied velocity and current capsule. It is
        // intentionally read-only: don't cancel after possession/rules changed.
        const bool bShortGround = FMath::IsNearlyZero(BallVelocity.Z, 1.f);
        const FOwnBodyPreview23 Preview = EvaluateOwnBodyPath23(Kicker, BallVelocity,
            PlayerVelocity, bShortGround);
        UE_LOG(LogTemp, Display, TEXT("[KickDiag23] CHECK id=%u ok=%d st=%d rel=%d"),
            Sample.Id, Preview.bValid ? 1 : 0, Preview.bStaticBlocked ? 1 : 0,
            Preview.bRelativeBlocked ? 1 : 0);
        UE_LOG(LogTemp, Display, TEXT("[KickDiag23] MODE id=%u guard=%d pred=%d via=%s"),
            Sample.Id, Kicker->IsAutoPassOwnBodyGuard22Enabled() ? 1 : 0,
            bUseKickDiag23PredictiveGuard ? 1 : 0, Method);
        UE_LOG(LogTemp, Display, TEXT("[KickDiag23] GAP id=%u in=%d s=%.1f min=%.1f"),
            Sample.Id, Preview.bStartsInside ? 1 : 0, Preview.StartGap, Preview.MinRelativeGap);
        if (Preview.bRelativeBlocked)
            UE_LOG(LogTemp, Display, TEXT("[KickDiag23] RISK id=%u ms=%.0f app=%.0f"),
                Sample.Id, Preview.RelativeHitMs, Preview.RelativeApproach);
    }
}

void ASoccerBall::NotifyKickContactDiag1(ASoccerCharacterBase* Character, bool bPhysical, bool bEngineHit)
{
    if (bPhysical&&IsValid(Character)&&FootKeeperUC67.Get()!=Character) FootKeeperUC67.Reset();
    if (bPhysical && IsValid(Character)) EndRollingCalibration343105381(TEXT("PLAYER_CONTACT"));
    if (bLogHumanKickDiag34222 && bPhysical && IsValid(Character))
        for (auto& Sample : HumanKickSamples34222)
        {
            if (Sample.Kicker.Get() == Character) ++Sample.Self;
            else ++Sample.Other;
        }
    if (!bLogKickDiag1 || !IsValid(Character)) return;
    for (auto& Sample : KickSamplesDiag1)
    {
        const ASoccerAICharacter* Kicker = Sample.Kicker.Get();
        const bool bSelf = Kicker == Character;
        if (!bSelf)
        {
            Sample.LastOther = Character;
            if (IsValid(Kicker) && Kicker->GetTeam() != Character->GetTeam())
            {
                if (bPhysical) ++Sample.RivalPhysical;
                else ++Sample.RivalRule;
            }
        }
        if (bPhysical)
        {
            if (bSelf)
            {
                ++Sample.PhysicalSelf;
                if (bEngineHit) ++Sample.EngineSelf; else ++Sample.SweepSelf;
            }
            else ++Sample.PhysicalOther;
        }
        else
        {
            if (bSelf) ++Sample.RuleSelf; else ++Sample.RuleOther;
        }
    }
}

// KickDiag2.1 ---------------------------------------------------------------
void ASoccerBall::UpdateKickDiag21History(const FVector& BallLocation)
{
    if (!bLogKickDiag1 || (!bLogKickDiag21 && !bLogKickDiag24) || !GetWorld()) return;
    const float Now = GetWorld()->GetTimeSeconds();
    for (auto& Sample : KickSamplesDiag1)
    {
        const ASoccerAICharacter* Kicker = Sample.Kicker.Get();
        if (!Sample.bDiag21History || !IsValid(Kicker)) continue;
        const UCapsuleComponent* Capsule = Kicker->GetCapsuleComponent();
        if (!IsValid(Capsule))
        {
            Sample.bDiag21History = false;
            continue;
        }
        Sample.Diag21PreviousCapsule = Sample.Diag21CurrentCapsule;
        Sample.Diag21PreviousBall = Sample.Diag21CurrentBall;
        Sample.Diag21PreviousTime = Sample.Diag21CurrentTime;
        Sample.Diag24PreviousFrame = Sample.Diag24CurrentFrame;
        Sample.Diag21CurrentCapsule = Capsule->GetComponentLocation();
        Sample.Diag21CurrentBall = BallLocation;
        Sample.Diag21CurrentTime = Now;
        Sample.Diag24CurrentFrame = GFrameCounter;
        if (bLogKickDiag24 && !Sample.bDiag24FirstSampleLogged)
        {
            Sample.bDiag24FirstSampleLogged = true;
            UE_LOG(LogTemp, Display, TEXT("[KickDiag24] FIRST id=%u f=%llu ms=%.1f"),
                Sample.Id, static_cast<unsigned long long>(GFrameCounter), (Now - Sample.StartTime) * 1000.f);
            UE_LOG(LogTemp, Display, TEXT("[KickDiag24] DELTA id=%u p=%.1f b=%.1f next=%u"),
                Sample.Id, FVector::Dist(Sample.Diag21CurrentCapsule, Sample.Diag21LaunchCapsule),
                FVector::Dist(BallLocation, Sample.BallStart), Sample.NextLaunch);
        }
    }
}

void ASoccerBall::LogKickDiag21SelfSweep(ASoccerCharacterBase* Character,
    const FVector& SweepStart, const FVector& SweepEnd,
    const FVector& UsedCapsuleDelta, bool bRelativeSweep,
    float SweepRadius, float HitAlpha, float DeltaTime,
    const FVector& Normal, const FVector& ContactLocation,
    const FVector& IncomingVelocity, const FVector& PlayerVelocity,
    const FVector& OutgoingVelocity) const
{
    if (!bLogKickDiag1 || (!bLogKickDiag21 && !bLogKickDiag24) || !IsValid(Character) || !GetWorld()) return;
    const UCapsuleComponent* Capsule = Character->GetCapsuleComponent();
    if (!IsValid(Capsule)) return;

    // All geometry is in world axes. Positions are printed as offsets from
    // the current capsule center, except LPOS (launch-relative offset).
    const FVector Center = Capsule->GetComponentLocation();
    FVector AxisStart, AxisEnd;
    GetCapsuleAxisSegment(Capsule, AxisStart, AxisEnd);
    const float ExpandedRadius = Capsule->GetScaledCapsuleRadius() + SweepRadius;
    const auto Gap = [&](const FVector& Point)
    {
        return FVector::Dist(Point, ClosestPointOnSegment(Point, AxisStart, AxisEnd)) - ExpandedRadius;
    };
    const FVector UsedStart = SweepStart + UsedCapsuleDelta;
    const FVector UsedContact = FMath::Lerp(UsedStart, SweepEnd, HitAlpha);
    const float VelocityApproach = -FVector::DotProduct(IncomingVelocity - PlayerVelocity, Normal);
    const float Now = GetWorld()->GetTimeSeconds();

    for (const auto& Sample : KickSamplesDiag1)
    {
        if (Sample.Kicker.Get() != Character) continue;
        // Same id/n on each line; n matches the upcoming SweepSelf increment.
        // Keep contaminated samples visible but explicitly mark their status.
        const uint32 Id = Sample.Id, N = Sample.SweepSelf + 1;
        const float HistoryDt = Sample.Diag21CurrentTime - Sample.Diag21PreviousTime;
        const float StartError = Sample.bDiag21History
            ? FVector::Dist(SweepStart, Sample.Diag21PreviousBall) : -1.f;
        const float EndError = Sample.bDiag21History
            ? FVector::Dist(SweepEnd, Sample.Diag21CurrentBall) : -1.f;
        const bool bSameFramePair = bKickDiag24PostPhysicsActive &&
            Sample.Diag24PreviousFrame == Sample.Diag24CurrentFrame;
        const float GeometryDt = HistoryDt > KINDA_SMALL_NUMBER ? HistoryDt :
            (bSameFramePair ? DeltaTime : 0.f);
        const bool bAligned = Sample.bDiag21History && GeometryDt > KINDA_SMALL_NUMBER &&
            StartError <= 1.f && EndError <= 1.f;
        const FVector ObservedDelta = Sample.Diag21CurrentCapsule - Sample.Diag21PreviousCapsule;
        if (bLogKickDiag24)
        {
            UE_LOG(LogTemp, Display, TEXT("[KickDiag24] HIT id=%u f=%llu rel=%d"),
                Id, static_cast<unsigned long long>(GFrameCounter), bRelativeSweep ? 1 : 0);
            UE_LOG(LogTemp, Display, TEXT("[KickDiag24] PAIR id=%u from=%llu to=%llu"),
                Id, static_cast<unsigned long long>(Sample.Diag24PreviousFrame),
                static_cast<unsigned long long>(Sample.Diag24CurrentFrame));
            UE_LOG(LogTemp, Display, TEXT("[KickDiag24] DT id=%u ms=%.1f approx=%d"),
                Id, GeometryDt * 1000.f, HistoryDt <= KINDA_SMALL_NUMBER && bSameFramePair ? 1 : 0);
            UE_LOG(LogTemp, Display, TEXT("[KickDiag24] MOT id=%u p=%.1f b=%.1f used=%.1f"),
                Id, ObservedDelta.Size(), FVector::Dist(SweepStart, SweepEnd), UsedCapsuleDelta.Size());
        }
        if (!bLogKickDiag21) continue;

        const auto LogVector = [&](const TCHAR* Key, const FVector& Value)
        {
            UE_LOG(LogTemp, Display, TEXT("[KickDiag21] %s id=%u n=%u x=%.1f y=%.1f z=%.1f"),
                Key, Id, N, Value.X, Value.Y, Value.Z);
        };
        UE_LOG(LogTemp, Display, TEXT("[KickDiag21] HIT id=%u n=%u ms=%.0f rel=%d a=%.3f"),
            Id, N, (Now - Sample.StartTime) * 1000.f, bRelativeSweep ? 1 : 0, HitAlpha);
        UE_LOG(LogTemp, Display, TEXT("[KickDiag21] MOD id=%u n=%u next=%u hold=%u reset=%u"),
            Id, N, Sample.NextLaunch, Sample.Hold, Sample.Reset);
        UE_LOG(LogTemp, Display, TEXT("[KickDiag21] ENV id=%u n=%u red=%u wall=%u phy=%u"),
            Id, N, Sample.Redirect, Sample.Obstacle, Sample.PhysicalOther);
        UE_LOG(LogTemp, Display, TEXT("[KickDiag21] TIME id=%u n=%u tick=%.1f hist=%.1f ok=%d"),
            Id, N, DeltaTime * 1000.f, HistoryDt * 1000.f, bAligned ? 1 : 0);
        UE_LOG(LogTemp, Display, TEXT("[KickDiag21] ERR id=%u n=%u start=%.1f end=%.1f"),
            Id, N, StartError, EndError);
        UE_LOG(LogTemp, Display, TEXT("[KickDiag21] RAD id=%u n=%u cap=%.1f hh=%.1f b=%.1f"),
            Id, N, Capsule->GetScaledCapsuleRadius(), Capsule->GetScaledCapsuleHalfHeight(), SweepRadius);
        UE_LOG(LogTemp, Display, TEXT("[KickDiag21] GAP id=%u n=%u s=%.1f e=%.1f hit=%.1f"),
            Id, N, Gap(UsedStart), Gap(SweepEnd), Gap(UsedContact));
        UE_LOG(LogTemp, Display, TEXT("[KickDiag21] APP id=%u n=%u vel=%.1f min=%.1f"),
            Id, N, VelocityApproach, FMath::Max(0.f, PassiveCharacterBodyMinimumApproachSpeed));
        if (bAligned)
        {
            const float MeasuredApproach = -FVector::DotProduct(
                (SweepEnd - SweepStart - ObservedDelta) / GeometryDt, Normal);
            const float UsedApproach = -FVector::DotProduct(
                (SweepEnd - UsedStart) / GeometryDt, Normal);
            UE_LOG(LogTemp, Display, TEXT("[KickDiag21] GEO id=%u n=%u obs=%.1f used=%.1f"),
                Id, N, MeasuredApproach, UsedApproach);
            UE_LOG(LogTemp, Display, TEXT("[KickDiag21] REAL id=%u n=%u s=%.1f e=%.1f"),
                Id, N, Gap(SweepStart + ObservedDelta), Gap(SweepEnd));
            // Counterfactual only: would the independently sampled translation
            // still produce an entry? Never feed it into collision selection.
            const FVector ObservedStart = SweepStart + ObservedDelta;
            const bool bInitialOverlap = IsPointInsideExpandedCapsule(ObservedStart, Capsule, SweepRadius);
            float AltAlpha = -1.f;
            FVector AltLocation = FVector::ZeroVector, AltNormal = FVector::ZeroVector;
            const bool bAltHit = !bInitialOverlap && FindFirstSegmentCapsuleContact(
                ObservedStart, SweepEnd, Capsule, SweepRadius, AltAlpha, AltLocation, AltNormal);
            UE_LOG(LogTemp, Display, TEXT("[KickDiag21] ALT id=%u n=%u in=%d hit=%d a=%.3f"),
                Id, N, bInitialOverlap ? 1 : 0, bAltHit ? 1 : 0, bAltHit ? AltAlpha : -1.f);
            if (bAltHit)
            {
                if (AltNormal.IsNearlyZero()) AltNormal = -IncomingVelocity.GetSafeNormal();
                const float AltApproach = -FVector::DotProduct(IncomingVelocity - PlayerVelocity, AltNormal);
                const float AltGeomApproach = -FVector::DotProduct(
                    (SweepEnd - ObservedStart) / GeometryDt, AltNormal);
                UE_LOG(LogTemp, Display, TEXT("[KickDiag21] ALTV id=%u n=%u vel=%.1f geo=%.1f"),
                    Id, N, AltApproach, AltGeomApproach);
            }
        }
        LogVector(TEXT("BPRE"), SweepStart - Center);
        LogVector(TEXT("BEND"), SweepEnd - Center);
        LogVector(TEXT("HLOC"), ContactLocation - Center);
        LogVector(TEXT("DUSE"), UsedCapsuleDelta);
        if (Sample.bDiag21History)
        {
            LogVector(TEXT("DOBS"), ObservedDelta);
            if (bLogKickDiag23)
            {
                const FVector PreShift = Sample.Diag21PreviousCapsule - Sample.Diag21LaunchCapsule;
                UE_LOG(LogTemp, Display, TEXT("[KickDiag23] HIST id=%u prems=%.1f pd=%.1f bd=%.1f"),
                    Id, (Sample.Diag21PreviousTime - Sample.StartTime) * 1000.f,
                    PreShift.Size(), FVector::Dist(Sample.Diag21PreviousBall, Sample.BallStart));
                const FVector PreRelative = Sample.Diag21PreviousBall - Sample.Diag21PreviousCapsule;
                UE_LOG(LogTemp, Display, TEXT("[KickDiag23] PREL id=%u x=%.1f y=%.1f z=%.1f"),
                    Id, PreRelative.X, PreRelative.Y, PreRelative.Z);
            }
            LogVector(TEXT("LPOS"), Sample.BallStart - Sample.Diag21LaunchCapsule);
            LogVector(TEXT("LBV"), Sample.Diag21LaunchBallVelocity);
            LogVector(TEXT("LPV"), Sample.Diag21LaunchPlayerVelocity);
        }
        LogVector(TEXT("BIN"), IncomingVelocity);
        LogVector(TEXT("PV"), PlayerVelocity);
        LogVector(TEXT("BOUT"), OutgoingVelocity);
        UE_LOG(LogTemp, Display, TEXT("[KickDiag21] NORM id=%u n=%u x=%.3f y=%.3f z=%.3f"),
            Id, N, Normal.X, Normal.Y, Normal.Z);
    }
}

void ASoccerBall::UpdateKickSamplesDiag1(bool bClosing)
{
    if (!bLogKickDiag1 || !GetWorld())
    {
        KickSamplesDiag1.Reset();
        return;
    }
    const float Now = GetWorld()->GetTimeSeconds();
    for (int32 Index = KickSamplesDiag1.Num() - 1; Index >= 0; --Index)
    {
        const FKickSampleDiag1& Sample = KickSamplesDiag1[Index];
        const float Age = Now - Sample.StartTime;
        if (!bClosing && Age < 0.2f) continue;
        const ASoccerAICharacter* Kicker = Sample.Kicker.Get();
        const bool bComplete = Age >= 0.2f && IsValid(Kicker);
        const FVector BallVelocity = GetBallPhysicsVelocity();
        const float PlayerSpeed = IsValid(Kicker) ? Kicker->GetVelocity().Size2D() : -1.f;
        const float PlayerDistance = IsValid(Kicker) ? FVector::Dist2D(Kicker->GetActorLocation(), Sample.PlayerStart) : -1.f;
        const float BallDistance = FVector::Dist2D(GetActorLocation(), Sample.BallStart);
        UE_LOG(LogTemp, Display, TEXT("[KickDiag] V2 id=%u dt=%.3f p=%.0f b=%.0f z=%.0f"),
            Sample.Id, Age, PlayerSpeed, BallVelocity.Size2D(), BallVelocity.Z);
        UE_LOG(LogTemp, Display, TEXT("[KickDiag] D2 id=%u p=%.0f b=%.0f ok=%d"),
            Sample.Id, PlayerDistance, BallDistance, bComplete ? 1 : 0);
        UE_LOG(LogTemp, Display, TEXT("[KickDiag] CT id=%u phy=%u self=%u rule=%u rs=%u"),
            Sample.Id, Sample.PhysicalOther, Sample.PhysicalSelf, Sample.RuleOther, Sample.RuleSelf);
        if (Sample.PhysicalSelf || Sample.SweepRejected)
        {
            UE_LOG(LogTemp, Display, TEXT("[KickDiag] CT2 id=%u eng=%u swp=%u skip=%u"),
                Sample.Id, Sample.EngineSelf, Sample.SweepSelf, Sample.SweepRejected);
        }
        if (Sample.PhysicalOther || Sample.RuleOther)
        {
            UE_LOG(LogTemp, Display, TEXT("[KickDiag] RIV id=%u phy=%u rule=%u"),
                Sample.Id, Sample.RivalPhysical, Sample.RivalRule);
            UE_LOG(LogTemp, Display, TEXT("[KickDiag] LAST id=%u %s"),
                Sample.Id, *GetNameSafe(Sample.LastOther.Get()));
        }
        UE_LOG(LogTemp, Display, TEXT("[KickDiag] MOD id=%u next=%u hold=%u reset=%u"),
            Sample.Id, Sample.NextLaunch, Sample.Hold, Sample.Reset);
        UE_LOG(LogTemp, Display, TEXT("[KickDiag] ENV id=%u redirect=%u wall=%u sim=%d"),
            Sample.Id, Sample.Redirect, Sample.Obstacle, BallMesh && BallMesh->IsSimulatingPhysics() ? 1 : 0);
        KickSamplesDiag1.RemoveAtSwap(Index, 1, false);
    }
}

void ASoccerBall::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
#if WITH_EDITOR && WITH_EDITORONLY_DATA
    InterruptBallAuditUC64(TEXT("END_PLAY"));
#endif
    EndRollingCalibration343105381(TEXT("END_PLAY"));
    TurnBallTrace34221 = FTurnBallTrace34221();
    if (PostPhysicsContactTick24.IsTickFunctionRegistered())
        PostPhysicsContactTick24.UnRegisterTickFunction();
    PostPhysicsContactTick24.RemovePrerequisite(this, PrimaryActorTick);
    PostPhysicsContactTick24.Target = nullptr;
    bKickDiag24PostPhysicsActive = false;
    UpdateKickSamplesDiag1(true);
    UpdateHumanKickSamples34222(true);
    Super::EndPlay(EndPlayReason);
}

// HumanTurn34.2.2.1: observational comparison of the shared ball predictor
// against the resolved live trajectory. Never writes ball/character movement.
namespace
{
    bool SampleTurnTrajectory34221(const TArray<FSoccerBallTrajectorySample>& Path,
        float Time, FVector& Position, FVector& Speed, bool& bObstacle, bool& bBounce)
    {
        if (Path.Num() == 0 || !FMath::IsFinite(Time) || Time < -.0001f ||
            Time > Path.Last().TimeFromNow + .0001f) return false;
        for (int32 I = 0; I < Path.Num(); ++I)
        {
            const auto& B = Path[I];
            if (Time > B.TimeFromNow + .0001f) continue;
            if (I == 0)
            {
                Position = B.Location;
                Speed = B.Velocity;
            }
            else
            {
                const auto& A = Path[I-1];
                const float Span = B.TimeFromNow - A.TimeFromNow;
                if (Span <= KINDA_SMALL_NUMBER) return false;
                const float Alpha = FMath::Clamp((Time-A.TimeFromNow)/Span,0.f,1.f);
                Position = FMath::Lerp(A.Location,B.Location,Alpha);
                Speed = FMath::Lerp(A.Velocity,B.Velocity,Alpha);
            }
            bObstacle = B.bHitObstacle;
            bBounce = B.bAfterBounce;
            return !Position.ContainsNaN() && !Speed.ContainsNaN();
        }
        return false;
    }
}

#if WITH_EDITOR && WITH_EDITORONLY_DATA
// The trajectory is captured before the kick. The skeleton is only read, never advanced.
void ASoccerBall::CancelShotUC681(const ASoccerCharacterBase* Shooter681,const TCHAR* Why681)
{
    if (!OrdersUC68.Num() || !IsValid(Shooter681) || !CanAuditBallUC64() ||
        !CVarShotAuditUC68.GetValueOnGameThread() || !CVarReachUC681.GetValueOnGameThread()) return;
    for (int32 I681=OrdersUC68.Num()-1;I681>=0;--I681)
    {
        const auto& O681=OrdersUC68[I681];
        if (O681.Shooter.Get()!=Shooter681) continue;
        if (ASoccerCharacterBase* T681=GetBallAuditTransportUC64(Shooter681))
        {
            SOCCER_TRACE_EVENT83(T681,0,INDEX_NONE,TEXT("BALL_UC681_CANCEL"),
                FString::Printf(TEXT("orderId=%u shooter=%s path=%s reason=%s elapsedS=%.6f distanceXY=%.3f player=%s ball=%s ballVel=%s"),
                O681.Id,*Shooter681->GetName(),*O681.Path,Why681?Why681:TEXT("UNKNOWN"),
                GetWorld()->GetTimeSeconds()-O681.Start,FVector::Dist2D(Shooter681->GetActorLocation(),GetActorLocation()),
                *Shooter681->GetActorLocation().ToString(),*GetActorLocation().ToString(),*GetBallPhysicsVelocity().ToString()));
        }
        OrdersUC68.RemoveAtSwap(I681,1,false);
        break;
    }
}

void ASoccerBall::BeginReachUC681(const FVector& Incoming681,const FVector& Origin681,
    const TArray<FSoccerBallTrajectorySample>& Path681)
{
    ASoccerCharacterBase* K681=WindowUC64.Kicker.Get();
    ASoccerCharacterBase* T681=GetBallAuditTransportUC64(K681);
    if (!K681 || !T681) return;
    auto& R681=ReachUC681;
    R681.Id=WindowUC64.Timeline.Id;
    R681.Start=GetWorld()->GetTimeSeconds();
    R681.Shooter=K681;
    R681.Origin=Origin681;
    R681.Radius=GetBallRadiusCm();
    R681.Path=Path681;
    const TCHAR* Source681=TEXT("LIVE");
    if (!R681.Path.Num())
    {
        Source681=TEXT("PREVIEW_ZERO_SPIN");
        if (FVector::Dist(GetActorLocation(),Origin681)>0.5f ||
            !BuildPredictedTrajectoryInternal(.62f,.02f,R681.Path,&Incoming681,false))
        {
            R681.Path.Reset();
            Source681=TEXT("UNAVAILABLE");
        }
    }
    USkeletalMeshComponent* M681=K681->GetMesh();
    UAnimInstance* A681=M681?M681->GetAnimInstance():nullptr;
    UAnimMontage* Montage681=A681?A681->GetCurrentActiveMontage():nullptr;
    const FAnimMontageInstance* Inst681=Montage681?A681->GetActiveInstanceForMontage(Montage681):nullptr;
    R681.bMontage=Montage681!=nullptr;
    R681.Instance=Inst681?Inst681->GetInstanceID():INDEX_NONE;
    int32 LM681=0,RM681=0;
    const float L681=FootCenterUC68(M681,true,Origin681,LM681);
    const float H681=FootCenterUC68(M681,false,Origin681,RM681);
    if (LM681==2 && RM681==2) R681.Initial=FMath::Min(L681,H681)-R681.Radius;
    SOCCER_TRACE_EVENT83(T681,0,INDEX_NONE,TEXT("BALL_UC681_BEGIN"),
        FString::Printf(TEXT("launchId=%u shooter=%s montage=%s instance=%d source=%s samples=%d origin=%s incoming=%s initialGap=%.3f radius=%.3f"),
        R681.Id,*K681->GetName(),*GetNameSafe(Montage681),R681.Instance,Source681,R681.Path.Num(),
        *Origin681.ToString(),*Incoming681.ToString(),R681.Initial,R681.Radius));
}

void ASoccerBall::SampleReachUC681(const TCHAR* Phase681)
{
    auto& R681=ReachUC681;
    if (!R681.Id) return;
    if (!CanAuditBallUC64() || !CVarShotAuditUC68.GetValueOnGameThread() || !CVarReachUC681.GetValueOnGameThread())
    {
        R681=FWindowUC681();
        return;
    }
    const float Age681=GetWorld()->GetTimeSeconds()-R681.Start;
    if (Age681<0.f || Age681>.6001f) { EndReachUC681(TEXT("HORIZON")); return; }
    if (Age681<=R681.Last) return;
    ASoccerCharacterBase* K681=R681.Shooter.Get();
    USkeletalMeshComponent* M681=K681?K681->GetMesh():nullptr;
    if (!M681) { EndReachUC681(TEXT("MESH_LOST")); return; }
    UAnimInstance* A681=M681->GetAnimInstance();
    UAnimMontage* Montage681=A681?A681->GetCurrentActiveMontage():nullptr;
    const FAnimMontageInstance* Inst681=Montage681?A681->GetActiveInstanceForMontage(Montage681):nullptr;
    if (R681.bMontage && (!Inst681 || Inst681->GetInstanceID()!=R681.Instance))
    { EndReachUC681(TEXT("INSTANCE_END_OR_CHANGE")); return; }
    if (!R681.bMontage && Montage681) { EndReachUC681(TEXT("NEW_MONTAGE")); return; }
    ASoccerCharacterBase* T681=GetBallAuditTransportUC64(K681);
    if (!T681) return;
    FVector Pred681=FVector::ZeroVector, Speed681=FVector::ZeroVector;
    bool bObstacle681=false,bBounce681=false;
    const bool bValid681=SampleTurnTrajectory34221(R681.Path,Age681,Pred681,Speed681,bObstacle681,bBounce681);
    for (const auto& P681:R681.Path)
        if (P681.TimeFromNow<=Age681 && P681.bHitObstacle) R681.bObstacle=true;
    R681.bObstacle|=bObstacle681;
    float F681[2]={-999.f,-999.f}, D681[2]={-999.f,-999.f};
    for (int32 Side681=0;Side681<2;++Side681)
    {
        int32 Mode681=0;
        const float Center681=FootCenterUC68(M681,Side681==0,R681.Origin,Mode681);
        if (Mode681!=2) continue;
        F681[Side681]=Center681-R681.Radius;
        if (Age681>0.f) R681.Fixed[Side681].Observe(Age681,F681[Side681]);
        if (!bValid681) continue;
        D681[Side681]=FootCenterUC68(M681,Side681==0,Pred681,Mode681)-R681.Radius;
        if (Age681>0.f && !R681.bObstacle) R681.Moving[Side681].Observe(Age681,D681[Side681]);
    }
    R681.Last=Age681;
    SOCCER_TRACE_EVENT83(T681,0,INDEX_NONE,TEXT("BALL_UC681_POSE"),
        FString::Printf(TEXT("launchId=%u phase=%s ageS=%.6f cursorS=%.6f weight=%.4f fixedL=%.3f fixedR=%.3f predValid=%d predicted=%s predL=%.3f predR=%.3f obstacle=%d bounce=%d player=%s actualBall=%s"),
        R681.Id,Phase681,Age681,Montage681?A681->Montage_GetPosition(Montage681):-1.f,Inst681?Inst681->GetWeight():-1.f,
        F681[0],F681[1],bValid681?1:0,*Pred681.ToString(),D681[0],D681[1],R681.bObstacle?1:0,bBounce681?1:0,
        *K681->GetActorLocation().ToString(),*GetActorLocation().ToString()));
}

void ASoccerBall::EndReachUC681(const TCHAR* Why681)
{
    auto& R681=ReachUC681;
    ASoccerCharacterBase* T681=GetBallAuditTransportUC64(R681.Shooter.Get());
    if (T681 && CanAuditBallUC64() && CVarShotAuditUC68.GetValueOnGameThread() && CVarReachUC681.GetValueOnGameThread())
    {
        for (int32 Model681=0;Model681<2;++Model681)
        {
            const FReachUC681* Feet681=Model681?R681.Moving:R681.Fixed;
            const auto& L681=Feet681[0];
            const auto& H681=Feet681[1];
            const bool bPair681=L681.EarlyAt>=0.f && H681.EarlyAt>=0.f;
            const float Min681=bPair681?FMath::Min(L681.EarlyGap,H681.EarlyGap):-999.f;
            const bool bCompare681=bPair681 && R681.Initial!=-999.f;
            const TCHAR* Side681=!bPair681?TEXT("UNKNOWN"):(FMath::Abs(L681.EarlyGap-H681.EarlyGap)<1.f?
                TEXT("TIE"):(L681.EarlyGap<H681.EarlyGap?TEXT("L"):TEXT("R")));
            SOCCER_TRACE_EVENT83(T681,0,INDEX_NONE,TEXT("BALL_UC681_END"),
                FString::Printf(TEXT("launchId=%u model=%s stop=%s lastS=%.6f nL=%d nR=%d firstLS=%.6f firstRS=%.6f minL=%.3f minLS=%.6f minR=%.3f minRS=%.6f earlyFoot=%s earlyGap=%.3f earlyLS=%.6f earlyRS=%.6f gain120=%.3f"),
                R681.Id,Model681?TEXT("PRED"):TEXT("FIXED"),Why681,R681.Last,L681.Count,H681.Count,L681.First,H681.First,
                L681.Count?L681.Gap:-999.f,L681.BestAt,H681.Count?H681.Gap:-999.f,H681.BestAt,Side681,Min681,
                L681.EarlyAt,H681.EarlyAt,bCompare681?FMath::Max(0.f,R681.Initial)-FMath::Max(0.f,Min681):-999.f));
        }
    }
    R681=FWindowUC681();
}

#endif
void ASoccerBall::BeginTurnBallTrace34221(AActor* TraceOwner34221, uint32 Id, const TCHAR* Intent,
    float StartTime, float ExpectedHit, const TArray<FSoccerBallTrajectorySample>& Baseline)
{
    if (!IsValid(TraceOwner34221) || !GetWorld() || !BallMesh || Baseline.Num() == 0) return;
    if (TurnBallTrace34221.bActive)
        EndTurnBallTrace34221(TurnBallTrace34221.Owner.Get(),TurnBallTrace34221.Id,TEXT("REPLACED"));
    TurnBallTrace34221 = FTurnBallTrace34221();
    auto& S = TurnBallTrace34221;
    S.bActive = true;
    S.Owner = TraceOwner34221;
    S.Id = Id;
    S.Start = StartTime;
    S.Hit = ExpectedHit;
    S.LastTime = S.RefreshTime = GetWorld()->GetTimeSeconds();
    S.LastPosition = GetActorLocation();
    S.LastVelocity = GetBallPhysicsVelocity();
    S.LastRevision = GetTrajectoryRevision();
    S.Baseline = Baseline;
    S.Refreshed = Baseline;
    UE_LOG(LogTemp,Display,TEXT("[TurnBall34221] ROLL id=%u fix=%d step=%.2f"),
        Id,bUsePredictionRollingContact34222?1:0,PredictionSimulationStep*1000.f);
    UE_LOG(LogTemp,Display,TEXT("[TurnBall34221] START id=%u type=%s hit=%.1f post=%d"),
        Id,Intent,ExpectedHit*1000.f,bKickDiag24PostPhysicsActive?1:0);
    UE_LOG(LogTemp,Display,TEXT("[TurnBall34221] SCALE id=%u launch=%.3f session=%.3f drib=%.3f"),Id,
        HorizontalLaunchSpeedScale,SessionDribbleHorizontalScale,FMath::Max(0.f,
            SessionDribbleHorizontalScale>=0.f?SessionDribbleHorizontalScale:HorizontalLaunchSpeedScale));
    UE_LOG(LogTemp,Display,TEXT("[TurnBall34221] DAMP id=%u real=%.2f ground=%.2f air=%.2f"),
        Id,BallMesh->GetLinearDamping(),GroundLinearDamping,AirLinearDamping);
    if (LastDribbleTime34221 >= 0.f && LastDribbleTime34221 <= S.LastTime)
    {
        UE_LOG(LogTemp,Display,TEXT("[TurnBall34221] LAST id=%u age=%.1f req=%.1f scale=%.3f actual=%.1f"),
            Id,(S.LastTime-LastDribbleTime34221)*1000.f,LastDribbleInput34221,
            LastDribbleScale34221,LastDribbleActual34221);
        UE_LOG(LogTemp,Display,TEXT("[TurnBall34221] LAST_REV id=%u touch=%d now=%d"),
            Id,LastDribbleRevision34221,S.LastRevision);
    }
    UE_LOG(LogTemp,Display,TEXT("[TurnBall34221] V0 id=%u x=%.1f y=%.1f z=%.1f"),
        Id,S.LastVelocity.X,S.LastVelocity.Y,S.LastVelocity.Z);
    UE_LOG(LogTemp,Display,TEXT("[TurnBall34221] P0 id=%u x=%.1f y=%.1f z=%.1f"),
        Id,S.LastPosition.X,S.LastPosition.Y,S.LastPosition.Z);
    UE_LOG(LogTemp,Display,TEXT("[TurnBall34221] PV0 id=%u x=%.1f y=%.1f z=%.1f"),Id,
        Baseline[0].Velocity.X,Baseline[0].Velocity.Y,Baseline[0].Velocity.Z);
    UE_LOG(LogTemp,Display,TEXT("[TurnBall34221] PP0 id=%u x=%.1f y=%.1f z=%.1f"),Id,
        Baseline[0].Location.X,Baseline[0].Location.Y,Baseline[0].Location.Z);
}

void ASoccerBall::TraceTurnBallEvent34221(const TCHAR* Kind, const AActor* Other,
    const FVector& Before, const FVector& After)
{
    const auto& S = TurnBallTrace34221;
    if (!S.bActive || !GetWorld()) return;
    UE_LOG(LogTemp,Display,TEXT("[TurnBall34221] EVENT id=%u %s ms=%.1f self=%d rev=%d"),
        S.Id,Kind,(GetWorld()->GetTimeSeconds()-S.Start)*1000.f,
        Other && Other==S.Owner.Get()?1:0,GetTrajectoryRevision());
    if (Other)
        UE_LOG(LogTemp,Display,TEXT("[TurnBall34221] ACTOR id=%u %s"),S.Id,*GetNameSafe(Other));
    UE_LOG(LogTemp,Display,TEXT("[TurnBall34221] CHANGE id=%u v0=%.1f v1=%.1f dv=%.1f"),
        S.Id,Before.Size2D(),After.Size2D(),(After-Before).Size());
}

void ASoccerBall::SampleTurnBallTrace34221(const TCHAR* Phase, bool bRefresh)
{
    auto& S = TurnBallTrace34221;
    if (!S.bActive || !BallMesh || !GetWorld()) return;
    const float Now = GetWorld()->GetTimeSeconds();
    const float Elapsed = Now-S.Start;
    if (bRefresh && (!S.Owner.IsValid() || Elapsed>1.5f || Elapsed<0.f))
    {
        UE_LOG(LogTemp,Display,TEXT("[TurnBall34221] END id=%u why=EXPIRED n=%d"),S.Id,S.Samples);
        S = FTurnBallTrace34221();
        return;
    }
    const float Dt = Now-S.LastTime;
    // One sample per resolved tick. START may share the same game timestamp
    // with the first POST; record the displacement, but do not divide by zero.
    if (bRefresh && S.LastFrame == GFrameCounter) return;
    if (bRefresh) S.LastFrame = GFrameCounter;
    const FVector Position = GetActorLocation();
    const FVector Velocity = GetBallPhysicsVelocity();
    FVector PredPosition, PredVelocity;
    bool bObstacle=false, bBounce=false;
    const bool bPred = SampleTurnTrajectory34221(S.Baseline,Elapsed,PredPosition,PredVelocity,bObstacle,bBounce);
    const float Error = bPred ? FVector::Dist(Position,PredPosition) : -1.f;
    FVector RefreshPosition, RefreshVelocity;
    bool bRefreshObstacle=false, bRefreshBounce=false;
    const bool bRef = SampleTurnTrajectory34221(S.Refreshed,Now-S.RefreshTime,
        RefreshPosition,RefreshVelocity,bRefreshObstacle,bRefreshBounce);
    const float RefError = bRef ? FVector::Dist(Position,RefreshPosition) : -1.f;
    const FVector Displacement = Position-S.LastPosition;
    const float Effective = Dt>KINDA_SMALL_NUMBER ? Displacement.Size2D()/Dt : -1.f;
    const float MeanSpeed = (S.LastVelocity.Size2D()+Velocity.Size2D())*.5f;
    const float Ratio = Effective>=0.f && MeanSpeed>1.f ? Effective/MeanSpeed : -1.f;
    ++S.Samples;
    UE_LOG(LogTemp,Display,TEXT("[TurnBall34221] FRAME id=%u %s ms=%.1f dt=%.1f"),
        S.Id,Phase,Elapsed*1000.f,Dt*1000.f);
    UE_LOG(LogTemp,Display,TEXT("[TurnBall34221] CLOCK id=%u f=%llu worlddt=%.1f"),
        S.Id,static_cast<unsigned long long>(GFrameCounter),GetWorld()->GetDeltaSeconds()*1000.f);
    UE_LOG(LogTemp,Display,TEXT("[TurnBall34221] V id=%u x=%.1f y=%.1f z=%.1f"),S.Id,Velocity.X,Velocity.Y,Velocity.Z);
    UE_LOG(LogTemp,Display,TEXT("[TurnBall34221] MOVE id=%u d=%.1f eff=%.1f ratio=%.2f"),
        S.Id,Displacement.Size2D(),Effective,Ratio);
    UE_LOG(LogTemp,Display,TEXT("[TurnBall34221] P id=%u x=%.1f y=%.1f z=%.1f"),S.Id,Position.X,Position.Y,Position.Z);
    if (bPred)
    {
        UE_LOG(LogTemp,Display,TEXT("[TurnBall34221] PV id=%u x=%.1f y=%.1f z=%.1f"),S.Id,PredVelocity.X,PredVelocity.Y,PredVelocity.Z);
        UE_LOG(LogTemp,Display,TEXT("[TurnBall34221] PP id=%u x=%.1f y=%.1f z=%.1f"),S.Id,PredPosition.X,PredPosition.Y,PredPosition.Z);
    }
    UE_LOG(LogTemp,Display,TEXT("[TurnBall34221] ERR id=%u base=%.1f ref=%.1f dv=%.1f"),
        S.Id,Error,RefError,bPred?(Velocity-PredVelocity).Size():-1.f);
    UE_LOG(LogTemp,Display,TEXT("[TurnBall34221] STATE id=%u damp=%.2f sim=%d rev=%d delta=%d"),
        S.Id,BallMesh->GetLinearDamping(),BallMesh->IsSimulatingPhysics()?1:0,
        GetTrajectoryRevision(),GetTrajectoryRevision()!=S.LastRevision?1:0);
    UE_LOG(LogTemp,Display,TEXT("[TurnBall34221] FLAGS id=%u obs=%d bounce=%d ground=%d"),
        S.Id,bObstacle?1:0,bBounce?1:0,bCachedBallIsNearGround?1:0);
    S.LastTime=Now; S.LastPosition=Position; S.LastVelocity=Velocity; S.LastRevision=GetTrajectoryRevision();
    // Fresh prediction from the current resolved state, not fed back to gameplay.
    // Include the nominal hit plus margin for discrete Notify delivery.
    if (bRefresh && Dt > KINDA_SMALL_NUMBER)
    {
        TArray<FSoccerBallTrajectorySample> Fresh;
        const float Horizon=FMath::Clamp(S.Hit-Elapsed+.15f,.15f,1.5f);
        if (BuildPredictedTrajectoryInternal(Horizon,.02f,Fresh,nullptr,false))
        {
            S.Refreshed=MoveTemp(Fresh); S.RefreshTime=Now;
            FVector UpdatedAtHit, UpdatedVelocity, OriginalAtHit, OriginalVelocity;
            bool bObs=false,bBnc=false;
            const float Remaining=S.Hit-Elapsed;
            if (Remaining>=0.f && SampleTurnTrajectory34221(S.Refreshed,Remaining,UpdatedAtHit,UpdatedVelocity,bObs,bBnc) &&
                SampleTurnTrajectory34221(S.Baseline,S.Hit,OriginalAtHit,OriginalVelocity,bObs,bBnc))
                UE_LOG(LogTemp,Display,TEXT("[TurnBall34221] REF id=%u remain=%.1f shift=%.1f"),
                    S.Id,Remaining*1000.f,FVector::Dist(UpdatedAtHit,OriginalAtHit));
        }
    }
}

void ASoccerBall::EndTurnBallTrace34221(const AActor* TraceOwner34221, uint32 Id, const TCHAR* Reason)
{
    auto& S=TurnBallTrace34221;
    if (!S.bActive || S.Id!=Id || S.Owner.Get()!=TraceOwner34221) return;
    SampleTurnBallTrace34221(TEXT("END"),false);
    UE_LOG(LogTemp,Display,TEXT("[TurnBall34221] END id=%u why=%s n=%d"),Id,Reason,S.Samples);
    UE_LOG(LogTemp,Display,TEXT("[TurnBall34221] TOTAL id=%u body=%d engine=%d rev=%d"),
        Id,S.BodyHits,S.EngineHits,S.Revisions);
    S=FTurnBallTrace34221();
}


// HumanKickDiag34222 -- explicit attribution and geometry BEFORE the launch.
FHumanKickSnapshot34222 ASoccerBall::CaptureHumanKick34222() const
{
    FHumanKickSnapshot34222 S;
    const auto* Context = FSoccerHumanKickScope34222::Get();
    if (!bLogHumanKickDiag34222 || !Context || Context->Ball != this ||
        !IsValid(Context->Kicker) || Context->Kicker->GetWorld() != GetWorld()) return S;
    AThirdPersonCppCharacter* Human34222 = Context->Kicker;
    S.Kicker = Human34222;
    S.Intent = Context->Intent;
    S.Route = Context->Route;
    S.Reach = Context->Reach;
    S.SelectedSpeed = Context->SelectedSpeed;
    S.bFoot = FCString::Strcmp(S.Intent, TEXT("HAND")) != 0;
    if (S.bFoot)
    {
        S.LocoFrame34223 = GFrameCounter;
        const auto* Loco34223 = Human34222->FindComponentByClass<USoccerLocomotionContact34223Component>();
        if (Loco34223 && Loco34223->bLogLocomotionContact34223)
            Loco34223->ReadWindowEvidence34223(S.LocoLeftAge34223, S.LocoRightAge34223);
    }
    S.BallPosition = GetActorLocation();
    S.BallVelocity = GetBallPhysicsVelocity();
    S.PlayerPosition = Human34222->GetActorLocation();
    S.PlayerVelocity = Human34222->GetVelocity();
    S.Forward = Human34222->GetActorForwardVector();
    S.Center = FVector::Dist2D(S.BallPosition, S.PlayerPosition);
    if (const UCapsuleComponent* HumanCapsule34222 = Human34222->GetCapsuleComponent())
        S.Height = S.BallPosition.Z - (HumanCapsule34222->GetComponentLocation().Z - HumanCapsule34222->GetScaledCapsuleHalfHeight());
    if (USkeletalMeshComponent* HumanMesh34222 = Human34222->GetMesh())
    {
        UAnimInstance* HumanAnim34222 = HumanMesh34222->GetAnimInstance();
        S.MontageName = GetNameSafe(HumanAnim34222 ? HumanAnim34222->GetCurrentActiveMontage() : nullptr);
        auto DistanceToFoot = [&](const TCHAR* Foot, const TCHAR* Toe, const TCHAR* FootAlt, const TCHAR* ToeAlt)
        {
            FName FootName(Foot), ToeName(Toe);
            if (HumanMesh34222->GetBoneIndex(FootName) == INDEX_NONE) FootName = FName(FootAlt);
            if (HumanMesh34222->GetBoneIndex(ToeName) == INDEX_NONE) ToeName = FName(ToeAlt);
            if (HumanMesh34222->GetBoneIndex(FootName) == INDEX_NONE || HumanMesh34222->GetBoneIndex(ToeName) == INDEX_NONE) return -1.f;
            return FVector::Dist(S.BallPosition, ClosestPointOnSegment(S.BallPosition,
                HumanMesh34222->GetBoneLocation(FootName), HumanMesh34222->GetBoneLocation(ToeName)));
        };
        if (S.bFoot)
        {
            S.Left = DistanceToFoot(TEXT("LeftFoot"), TEXT("LeftToeBase"), TEXT("foot_l"), TEXT("ball_l"));
            S.Right = DistanceToFoot(TEXT("RightFoot"), TEXT("RightToeBase"), TEXT("foot_r"), TEXT("ball_r"));
        }
    }
    return S;
}

void ASoccerBall::RecordHumanKick34222(const FHumanKickSnapshot34222& S,
    float RequestedSpeed, bool bLaunchCalled, const TCHAR* Method)
{
    if (!bLogHumanKickDiag34222 || !GetWorld()) return;
    if (bLaunchCalled)
        for (auto& Pending : HumanKickSamples34222) ++Pending.Next;
    if (!S.Kicker.IsValid()) return;
    const uint32 Id = ++HumanKickSerial34222;
    const bool bApplied = bLaunchCalled && BallMesh && BallMesh->IsSimulatingPhysics();
    UE_LOG(LogTemp, Display, TEXT("[HumanKick34222] %s id=%u type=%s via=%s"),
        bApplied ? TEXT("KICK") : TEXT("MISS"), Id, S.Intent, S.Route);
    UE_LOG(LogTemp, Display, TEXT("[HumanKick34222] MONT id=%u %s"), Id, *S.MontageName);
    UE_LOG(LogTemp, Display, TEXT("[HumanKick34222] GEO id=%u d=%.1f h=%.1f max=%.1f"), Id,S.Center,S.Height,S.Reach);
    UE_LOG(LogTemp, Display, TEXT("[HumanKick34222] FOOT id=%u L=%.1f R=%.1f rad=%.1f"), Id,S.Left,S.Right,GetBallRadiusCm());
    if (S.bFoot)
        UE_LOG(LogTemp, Display, TEXT("[HumanKick34222] LOCO id=%u L=%d R=%d f=%llu"), Id, S.LocoLeftAge34223, S.LocoRightAge34223, static_cast<unsigned long long>(S.LocoFrame34223));
    const FVector BallOut34222 = GetBallPhysicsVelocity();
    const FVector Direction34222 = BallOut34222.GetSafeNormal2D();
    const float Angle34222 = Direction34222.IsNearlyZero() ? -1.f : FMath::RadiansToDegrees(FMath::Acos(
        FMath::Clamp(FVector::DotProduct(Direction34222,S.Forward.GetSafeNormal2D()),-1.f,1.f)));
    UE_LOG(LogTemp, Display, TEXT("[HumanKick34222] V0 id=%u p=%.1f in=%.1f b=%.1f z=%.1f"),
        Id,S.PlayerVelocity.Size2D(),S.BallVelocity.Size2D(),BallOut34222.Size2D(),BallOut34222.Z);
    UE_LOG(LogTemp, Display, TEXT("[HumanKick34222] REQ id=%u v=%.1f mode=%.0f ang=%.1f"),
        Id,RequestedSpeed,S.SelectedSpeed,Angle34222);
    const float TravelAngle34222 = Direction34222.IsNearlyZero() || S.PlayerVelocity.Size2D() < 1.f
        ? -1.f : FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(
            FVector::DotProduct(Direction34222,S.PlayerVelocity.GetSafeNormal2D()),-1.f,1.f)));
    UE_LOG(LogTemp, Display, TEXT("[HumanKick34222] DIR id=%u moveAng=%.1f"), Id, TravelAngle34222);
    UE_LOG(LogTemp, Display, TEXT("[HumanKick34222] METHOD id=%u %s t=%.3f"), Id,Method,GetWorld()->GetTimeSeconds());
    if (!bApplied) return;
    FHumanKickSample34222 Sample;
    Sample.Id=Id; Sample.Kicker=S.Kicker; Sample.Start=GetWorld()->GetTimeSeconds();
    Sample.BallStart=GetActorLocation(); Sample.PlayerStart=S.PlayerPosition;
    Sample.Revision=GetTrajectoryRevision();
    HumanKickSamples34222.Add(Sample);
}

void ASoccerBall::UpdateHumanKickSamples34222(bool bClosing)
{
    if (!bLogHumanKickDiag34222 || !GetWorld()) { HumanKickSamples34222.Reset(); return; }
    const float Now34222=GetWorld()->GetTimeSeconds();
    for (int32 I=HumanKickSamples34222.Num()-1; I>=0; --I)
    {
        const auto& S=HumanKickSamples34222[I];
        const float Age=Now34222-S.Start;
        if (!bClosing && Age<.2f) continue;
        const auto* Human34222=S.Kicker.Get();
        const FVector BallV34222=GetBallPhysicsVelocity();
        UE_LOG(LogTemp, Display, TEXT("[HumanKick34222] V2 id=%u dt=%.3f p=%.1f b=%.1f z=%.1f"),
            S.Id,Age,IsValid(Human34222)?Human34222->GetVelocity().Size2D():-1.f,BallV34222.Size2D(),BallV34222.Z);
        UE_LOG(LogTemp, Display, TEXT("[HumanKick34222] D2 id=%u p=%.1f b=%.1f ok=%d"),
            S.Id,IsValid(Human34222)?FVector::Dist2D(Human34222->GetActorLocation(),S.PlayerStart):-1.f,
            FVector::Dist2D(GetActorLocation(),S.BallStart),Age>=.2f&&IsValid(Human34222)?1:0);
        UE_LOG(LogTemp, Display, TEXT("[HumanKick34222] MOD id=%u next=%u rev=%d sim=%d"),
            S.Id,S.Next,GetTrajectoryRevision()!=S.Revision?1:0,BallMesh&&BallMesh->IsSimulatingPhysics()?1:0);
        UE_LOG(LogTemp, Display, TEXT("[HumanKick34222] CT id=%u self=%u other=%u post=%d"),
            S.Id,S.Self,S.Other,bKickDiag24PostPhysicsActive?1:0);
        HumanKickSamples34222.RemoveAtSwap(I,1,false);
    }
}

// 343105381: read-only, one bounded calibration window per rolling launch.
void ASoccerBall::BeginRollingCalibration343105381(ASoccerCharacterBase* Kicker, uint32 Turn, const FVector& Mark)
{
    EndRollingCalibration343105381(TEXT("REPLACED"));
    if (!IsValid(Kicker) || !GetWorld() || !BallMesh || !IsNearGroundForPrediction() || Mark.ContainsNaN()) return;
    const FVector V=GetBallPhysicsVelocity(), P=GetActorLocation();
    if (V.ContainsNaN() || P.ContainsNaN() || V.Size2D()<100.f) return;
    auto& S=RollingCalibration343105381;
    S.bActive=true; S.Kicker=Kicker; S.Turn=Turn; S.Serial=GetTargetKickLaunchSerial();
    S.Revision=GetTrajectoryRevision(); S.Mark=Mark;
    S.LaunchFrame=GFrameCounter; S.LaunchTime=GetWorld()->GetTimeSeconds();
    S.LaunchLocation=P; S.LaunchVelocity=V;
    if (bLogRollingShadow343105382)
    {
        S.LaunchFrameDelta343105383=GetWorld()->GetDeltaSeconds();
        double Spin=0.0;
        S.bOriginValid343105383=CaptureTwoPhaseModel343105383(V.GetSafeNormal2D(),false,S.OriginModel343105383,Spin) &&
            SoccerRollingPrediction343105382::Initialize(S.OriginModel343105383,V.Size2D(),Spin,S.OriginState343105383);
        UE_LOG(LogTemp,Display,TEXT("[AIRoll343105383] ORIGIN turn=%u ok=%d v=%.1f u=%.1f"),Turn,
            S.bOriginValid343105383?1:0,V.Size2D(),Spin);
    }
    UE_LOG(LogTemp,Display,TEXT("[AIRoll343105381] START turn=%u s=%u b=%.1f"),Turn,S.Serial,V.Size2D());
    UE_LOG(LogTemp,Display,TEXT("[AIRoll343105381] CONFIG turn=%u damp=%.2f post=%d"),Turn,
        BallMesh->GetLinearDamping(),bKickDiag24PostPhysicsActive?1:0);
}

void ASoccerBall::EndRollingCalibration343105381(const TCHAR* Reason)
{
    auto& S=RollingCalibration343105381;
    if (!S.bActive) return;
    UE_LOG(LogTemp,Display,TEXT("[AIRoll343105381] END turn=%u why=%s n=%d"),S.Turn,Reason,S.Samples);
    S=FRollingCalibration343105381();
}

void ASoccerBall::SampleRollingCalibration343105381(const TCHAR* Phase)
{
    auto& S=RollingCalibration343105381;
    if (!S.bActive) return;
    if (!GetWorld() || !BallMesh || !BallMesh->IsSimulatingPhysics() || !S.Kicker.IsValid())
    { EndRollingCalibration343105381(TEXT("CONTEXT")); return; }
    if (GetTargetKickLaunchSerial()!=S.Serial || GetTrajectoryRevision()!=S.Revision)
    { EndRollingCalibration343105381(TEXT("CHANGED")); return; }
    auto* M=ResolveMatchManager();
    if (!IsValid(M) || M->GetSoccerBall()!=this || M->GetMatchPlayState()!=ESoccerMatchPlayState::Playing ||
        !M->IsMatchPeriodGameplayActive() || IsValid(M->GetPossessingCharacter()) ||
        (IsValid(M->GetLastTouchCharacter()) && M->GetLastTouchCharacter()!=S.Kicker.Get()))
    { EndRollingCalibration343105381(TEXT("RULE_OR_TOUCH")); return; }
    const float Now=GetWorld()->GetTimeSeconds(), Age=Now-S.LaunchTime;
    if (Age<0.f || Age>.85f) { EndRollingCalibration343105381(TEXT("TIME")); return; }
    // Compare from the actual launch state as well, but the frame clock is
    // only an estimate of elapsed PhysX time. Never use this for decisions.
    const auto LogOrigin343105383=[&](float EstimatedTime,int32 Ref)
    {
        if (!S.bOriginValid343105383 || !bKickDiag24PostPhysicsActive || EstimatedTime<=0.f || EstimatedTime>.20f) return;
        auto State=S.OriginState343105383;
        if (!SoccerRollingPrediction343105382::Advance(S.OriginModel343105383,State,EstimatedTime)) return;
        UE_LOG(LogTemp,Display,TEXT("[AIRoll343105383] CLOCK turn=%u ref=%d est=%.1f"),S.Turn,Ref,EstimatedTime*1000.f);
        UE_LOG(LogTemp,Display,TEXT("[AIRoll343105383] V turn=%u real=%.1f pred=%.1f"),S.Turn,GetBallPhysicsVelocity().Size2D(),State.Speed);
        UE_LOG(LogTemp,Display,TEXT("[AIRoll343105383] X turn=%u real=%.1f pred=%.1f"),S.Turn,FVector::Dist2D(GetActorLocation(),S.LaunchLocation),State.Distance);
    };
    // Same-frame post-physics observation: do not infer elapsed physics time
    // from the game clock. Retain the existing next-frame fit reference.
    if (GFrameCounter==S.LaunchFrame)
    {
        if (bLogRollingShadow343105382 && bKickDiag24PostPhysicsActive && !S.bSameFrameLogged)
        {
            S.bSameFrameLogged=true;
            UE_LOG(LogTemp,Display,TEXT("[AIRoll343105382] SAME turn=%u b=%.1f dx=%.1f"),S.Turn,
                GetBallPhysicsVelocity().Size2D(),FVector::Dist2D(GetActorLocation(),S.LaunchLocation));
            LogOrigin343105383(S.LaunchFrameDelta343105383,0);
        }
        return;
    }
    if (GFrameCounter==S.LastFrame) return;
    const FVector P=GetActorLocation(), V=GetBallPhysicsVelocity();
    if (P.ContainsNaN() || V.ContainsNaN() || !IsNearGroundForPrediction())
    { EndRollingCalibration343105381(TEXT("GROUND")); return; }
    if (!S.bReferenced)
    {
        // The launch can occur mid-frame. Fit from the first resolved sample,
        // not from an assumed full physics step at the Notify timestamp.
        S.bReferenced=true; S.ReferenceTime=Now; S.LastTime=Now; S.LastFrame=GFrameCounter;
        S.ReferenceLocation=P; S.LastVelocity=V;
        LogOrigin343105383(Age+S.LaunchFrameDelta343105383,1);
        UE_LOG(LogTemp,Display,TEXT("[AIRoll343105381] FIRST turn=%u %s ms=%.1f"),S.Turn,Phase,Age*1000.f);
        UE_LOG(LogTemp,Display,TEXT("[AIRoll343105381] FIRST_V turn=%u b=%.1f dx=%.1f"),S.Turn,V.Size2D(),FVector::Dist2D(P,S.LaunchLocation));
        UE_LOG(LogTemp,Display,TEXT("[AIRoll343105381] FIRST_SPIN turn=%u z=%.1f w=%.1f hits=%d"),S.Turn,
            V.Z,BallMesh->GetPhysicsAngularVelocityInDegrees().Size(),S.GroundHits);
        if (bLogRollingShadow343105382)
        {
            S.ShadowDirection=V.GetSafeNormal2D();
            S.ShadowRadius=GetBallRadiusCm();
            const FVector Omega=BallMesh->GetPhysicsAngularVelocityInDegrees()*FMath::DegreesToRadians(1.f);
            const FVector Tangent=FVector::CrossProduct(Omega,FVector::UpVector)*S.ShadowRadius;
            const float Spin=FVector::DotProduct(Tangent,S.ShadowDirection);
            const float Side=(Tangent-S.ShadowDirection*Spin).Size2D();
            auto& Model=S.ShadowModel;
            Model.LinearDamping=BallMesh->GetLinearDamping();
            Model.AngularDamping=BallMesh->GetAngularDamping();
            Model.SlideAcceleration=RollingShadowSlideAcceleration343105382;
            Model.SpinGain=RollingShadowSpinGain343105382;
            Model.RollDamping=RollingShadowDamping343105382;
            Model.StopSpeed=GetRollingStopSpeed34393();
            S.bShadowValid=bKickDiag24PostPhysicsActive && S.GroundHits>0 && !Omega.ContainsNaN() &&
                FMath::IsFinite(S.ShadowRadius) && S.ShadowRadius>=5.f && S.ShadowRadius<=30.f &&
                FMath::Abs(V.Z)<=10.f && Side<=FMath::Max(15.f,.10f*V.Size2D()) &&
                SoccerRollingPrediction343105382::Initialize(Model,V.Size2D(),Spin,S.ShadowState);
            if (S.bShadowValid && FMath::Abs(V.Size2D()-Spin)<=FMath::Max(5.f,.03f*V.Size2D()))
                S.ShadowObservedTransition=0.f;
            UE_LOG(LogTemp,Display,TEXT("[AIRoll343105382] REF turn=%u ok=%d r=%.2f"),S.Turn,S.bShadowValid?1:0,S.ShadowRadius);
            UE_LOG(LogTemp,Display,TEXT("[AIRoll343105382] INIT turn=%u v=%.1f u=%.1f side=%.1f"),S.Turn,V.Size2D(),Spin,Side);
            UE_LOG(LogTemp,Display,TEXT("[AIRoll343105382] MODEL turn=%u k=%.2f kw=%.2f"),S.Turn,Model.LinearDamping,Model.AngularDamping);
            UE_LOG(LogTemp,Display,TEXT("[AIRoll343105382] PARAM turn=%u a=%.0f g=%.2f kr=%.2f"),S.Turn,Model.SlideAcceleration,Model.SpinGain,Model.RollDamping);
            UE_LOG(LogTemp,Display,TEXT("[AIRoll343105382] CLOCK turn=%u frames=%llu dt=%.1f"),S.Turn,
                static_cast<unsigned long long>(GFrameCounter-S.LaunchFrame),GetWorld()->GetDeltaSeconds()*1000.f);
        }
        // Live predictor keeps the measured angular velocity; do not use an
        // override launch which would reset the simulated spin to zero.
        if (!BuildPredictedTrajectoryInternal(.75f,.02f,S.Baseline,nullptr,false) || S.Baseline.Num()<2)
            EndRollingCalibration343105381(TEXT("NO_PREVIEW"));
        return;
    }
    const float Dt=Now-S.LastTime, T=Now-S.ReferenceTime;
    if (Dt<.095f) return;
    S.LastFrame=GFrameCounter;
    FVector PP,PV,PrevPP,PrevPV;
    bool Obstacle=false,Bounce=false,PrevObstacle=false,PrevBounce=false;
    if (!SampleTurnTrajectory34221(S.Baseline,T,PP,PV,Obstacle,Bounce) ||
        !SampleTurnTrajectory34221(S.Baseline,S.LastTime-S.ReferenceTime,PrevPP,PrevPV,PrevObstacle,PrevBounce))
    { EndRollingCalibration343105381(TEXT("PREVIEW_END")); return; }
    bool bCleanPrediction=true;
    for (const auto& Sample:S.Baseline)
    {
        if (Sample.TimeFromNow<S.LastTime-S.ReferenceTime-.02f) continue;
        if (Sample.TimeFromNow>T+.02f) break;
        if (!Sample.bNearGround || Sample.bHitObstacle || Sample.bAfterBounce || Sample.bTrajectoryTerminated)
        { bCleanPrediction=false; break; }
    }
    const float B=V.Size2D(), Old=S.LastVelocity.Size2D(), Pred=PV.Size2D(), PredOld=PrevPV.Size2D();
    const bool bFit=bCleanPrediction && Dt<=.18f && B>40.f && Old>40.f && Pred>40.f && PredOld>40.f &&
        FVector::DotProduct(V.GetSafeNormal2D(),S.LastVelocity.GetSafeNormal2D())>.98f &&
        !Obstacle && !PrevObstacle && !Bounce && !PrevBounce;
    const float K=bFit?FMath::Loge(Old/B)/Dt:0.f, KP=bFit?FMath::Loge(PredOld/Pred)/Dt:0.f;
    ++S.Samples;
    UE_LOG(LogTemp,Display,TEXT("[AIRoll343105381] SAMPLE turn=%u ms=%.0f dt=%.1f"),S.Turn,T*1000.f,Dt*1000.f);
    UE_LOG(LogTemp,Display,TEXT("[AIRoll343105381] SPEED turn=%u real=%.1f pred=%.1f"),S.Turn,B,Pred);
    UE_LOG(LogTemp,Display,TEXT("[AIRoll343105381] MOVE turn=%u real=%.1f pred=%.1f"),S.Turn,
        FVector::Dist2D(P,S.ReferenceLocation),FVector::Dist2D(PP,S.ReferenceLocation));
    UE_LOG(LogTemp,Display,TEXT("[AIRoll343105381] FIT turn=%u k=%.2f kp=%.2f ok=%d"),S.Turn,K,KP,bFit?1:0);
    UE_LOG(LogTemp,Display,TEXT("[AIRoll343105381] STATE turn=%u damp=%.2f hits=%d"),S.Turn,BallMesh->GetLinearDamping(),S.GroundHits);
    UE_LOG(LogTemp,Display,TEXT("[AIRoll343105381] SPIN turn=%u z=%.1f w=%.1f"),S.Turn,V.Z,BallMesh->GetPhysicsAngularVelocityInDegrees().Size());
    UE_LOG(LogTemp,Display,TEXT("[AIRoll343105381] MARK turn=%u real=%.1f pred=%.1f"),S.Turn,FVector::Dist2D(P,S.Mark),FVector::Dist2D(PP,S.Mark));
    if (S.bShadowValid)
    {
        const FVector Omega=BallMesh->GetPhysicsAngularVelocityInDegrees()*FMath::DegreesToRadians(1.f);
        const FVector Tangent=FVector::CrossProduct(Omega,FVector::UpVector)*S.ShadowRadius;
        const float Spin=FVector::DotProduct(Tangent,S.ShadowDirection);
        const float Side=(Tangent-S.ShadowDirection*Spin).Size2D();
        const bool bClean=bFit && !Omega.ContainsNaN() && FMath::Abs(V.Z)<=10.f &&
            FVector::DotProduct(V.GetSafeNormal2D(),S.ShadowDirection)>.98f &&
            Side<=FMath::Max(15.f,.10f*B) &&
            FMath::IsNearlyEqual(BallMesh->GetLinearDamping(),static_cast<float>(S.ShadowModel.LinearDamping),.01f) &&
            FMath::IsNearlyEqual(BallMesh->GetAngularDamping(),static_cast<float>(S.ShadowModel.AngularDamping),.01f);
        S.bShadowValid=bClean && SoccerRollingPrediction343105382::Advance(S.ShadowModel,S.ShadowState,Dt);
        if (S.bShadowValid)
        {
            const float Along=FVector::DotProduct(P-S.ReferenceLocation,S.ShadowDirection);
            const float OldAlong=FVector::DotProduct(PP-S.ReferenceLocation,S.ShadowDirection);
            if (S.ShadowObservedTransition<0.f && FMath::Abs(B-Spin)<=FMath::Max(5.f,.03f*B))
                S.ShadowObservedTransition=T;
            UE_LOG(LogTemp,Display,TEXT("[AIRoll343105382] CMP turn=%u ms=%.0f"),S.Turn,T*1000.f);
            UE_LOG(LogTemp,Display,TEXT("[AIRoll343105382] SPEED turn=%u r=%.1f p=%.1f s=%.1f"),S.Turn,B,Pred,S.ShadowState.Speed);
            UE_LOG(LogTemp,Display,TEXT("[AIRoll343105382] MOVE turn=%u r=%.1f p=%.1f s=%.1f"),S.Turn,Along,OldAlong,S.ShadowState.Distance);
            UE_LOG(LogTemp,Display,TEXT("[AIRoll343105382] SPIN turn=%u r=%.1f s=%.1f slip=%.1f"),S.Turn,Spin,S.ShadowState.Spin,B-Spin);
            UE_LOG(LogTemp,Display,TEXT("[AIRoll343105382] PHASE turn=%u roll=%d obs=%.0f pred=%.0f"),S.Turn,
                S.ShadowState.bRolling?1:0,S.ShadowObservedTransition*1000.f,S.ShadowState.TransitionTime*1000.0);
        }
        else
        {
            UE_LOG(LogTemp,Display,TEXT("[AIRoll343105382] SKIP turn=%u why=DIRTY_PREFIX"),S.Turn);
        }
    }
    S.LastTime=Now; S.LastVelocity=V;
    if (T>=.60f || B<=40.f) EndRollingCalibration343105381(TEXT("COMPLETE"));
}
