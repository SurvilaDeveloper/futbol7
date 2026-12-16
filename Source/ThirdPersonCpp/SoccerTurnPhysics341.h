#pragma once
#include <algorithm>
#include <cmath>

// Shared scalar geometry for physical foot reach, and the human turn's
// continuous braking curve. No actor/physics state is changed here.
namespace SoccerTurnPhysics341
{
    inline bool WithinEnvelope(float Distance, float Height, float Reach, float Low, float High)
    {
        return Distance <= std::max(1.f, Reach) && Height >= Low && Height <= std::max(Low, High);
    }
    inline float Clamp01(float X) { return std::max(0.f, std::min(1.f, X)); }
    inline float Phase(float Alpha, bool bStrong)
    {
        const float T = Clamp01(Alpha);
        if (bStrong) return T;
        return T < .5f ? 2.f*T*T : 1.f-2.f*(1.f-T)*(1.f-T);
    }
    inline float BrakeDuration(float Configured, float Hit, bool bSyncToContact3431053852 = false)
    {
        // Opt-in human profile: keep decelerating until the predicted marker.
        // Existing AI and legacy callers retain the original brake duration.
        if (bSyncToContact3431053852 && std::isfinite(Hit) && Hit > 0.f)
            return std::max(.01f, Hit);
        return std::max(.01f, std::min(Configured, .70f * Hit));
    }
    // A longer linear brake would add up to a metre of approach travel.
    // The opt-in profile spreads the same stopping distance over the
    // marker interval. Its analytic integral is used by every predictor.
    inline float SyncedBrakeExponent(float Duration, float ReferenceDuration)
    {
        return std::max(1.f, 2.f*Duration/std::max(.01f,ReferenceDuration)-1.f);
    }
    inline float BrakeSpeed(float Initial, float Elapsed, float Duration, bool bStrong, float ReferenceDuration = 0.f)
    {
        if (ReferenceDuration > 0.f)
        {
            const float D=std::max(.01f,Duration);
            const float T=Clamp01(Elapsed/D);
            return std::max(0.f,Initial)*std::pow(1.f-T,SyncedBrakeExponent(D,ReferenceDuration));
        }
        return std::max(0.f, Initial) * (1.f - Phase(Elapsed / std::max(.01f,Duration), bStrong));
    }
    // Integral of the same braking curve, including stationary hold.
    inline float BrakeDistance(float Initial, float Elapsed, float Duration, bool bStrong, float ReferenceDuration = 0.f)
    {
        const float D = std::max(.01f, Duration);
        const float T = Clamp01(Elapsed / D);
        if (ReferenceDuration > 0.f)
        {
            const float N=SyncedBrakeExponent(D,ReferenceDuration)+1.f;
            return std::max(0.f,Initial)*D*(1.f-std::pow(1.f-T,N))/N;
        }
        const float Integral = bStrong ? T - .5f*T*T :
            (T <= .5f ? T - (2.f/3.f)*T*T*T : .5f - (2.f/3.f)*(1.f-T)*(1.f-T)*(1.f-T));
        return std::max(0.f, Initial) * D * Integral;
    }
    // Two-phase rotation shared by the player, AI and prediction. Input is
    // the shortest signed yaw delta; output is the applied signed delta.
    inline float TurnYawDelta(float Delta, float Elapsed, float Total, float QuickTime, float QuickDegrees)
    {
        Total = std::max(.01f, Total);
        const float E = std::max(0.f, Elapsed);
        if (E >= Total) return Delta;
        const float Abs = std::abs(Delta);
        const float First = std::max(0.f, std::min(QuickDegrees, Abs));
        if (Abs <= 1.e-4f || First <= 1.e-4f)
            return Delta*Phase(E/Total,false);
        float Quick = std::max(.01f, std::min(QuickTime, Total));
        // UC4: allocate time to the remaining angle. If the quick phase
        // consumes the entire montage, the old curve jumped to Delta at Total.
        // Bound the duration by its angular share so the second phase has
        // at least its proportional time, even for high-agility players.
        if (Abs-First > 1.e-4f)
            Quick=std::min(Quick,Total*First/Abs);
        float Applied;
        if (E <= Quick || Abs-First <= 1.e-4f)
        {
            const float A = Clamp01(E/std::max(1.e-8f,Quick));
            Applied = First*(1.f-(1.f-A)*(1.f-A));
        }
        else
        {
            const float A = Clamp01((E-Quick)/std::max(1.e-8f,Total-Quick));
            Applied = First+(Abs-First)*Phase(A,false);
        }
        return Delta >= 0.f ? Applied : -Applied;
    }
    // UC4.1: speed envelope for a ground preparation waypoint. The
    // deceleration is a planning estimate, not an override of movement physics.
    inline float PreparationSpeedCap(float Distance, float Reserve, float Terminal,
        float Decel, float Selected)
    {
        if (!std::isfinite(Distance) || !std::isfinite(Reserve) || !std::isfinite(Terminal) ||
            !std::isfinite(Decel) || !std::isfinite(Selected)) return 0.f;
        const float D=std::max(0.f,Distance-std::max(0.f,Reserve));
        const float V=std::max(0.f,Terminal);
        return std::min(std::max(0.f,Selected),std::sqrt(V*V+2.f*std::max(0.f,Decel)*D));
    }
    inline float PreparationSmooth01(float X)
    {
        const float A=Clamp01(X);
        return A*A*(3.f-2.f*A);
    }
    inline float AccelSpeed(float Resume, float SinceHit, float Remaining, bool bStrong)
    {
        const float T=Clamp01(SinceHit/std::max(.01f,Remaining));
        // UC4: normal turns recover more speed immediately after a successful
        // contact without raising the final speed or shortening the montage.
        // Strong turns already use a linear ramp and remain unchanged.
        const float Recovery=bStrong?T:.5f*T+.5f*Phase(T,false);
        return std::max(0.f,Resume)*Recovery;
    }
}
