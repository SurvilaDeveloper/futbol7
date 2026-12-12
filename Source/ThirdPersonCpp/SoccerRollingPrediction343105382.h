#pragma once

#include <cmath>

// Read-only scalar model for straight ground motion. Units: cm, s, cm/s.
// Spin is expressed as the signed tangential speed r*omega in the travel axis.
// This model deliberately does not handle bounces, obstacles or side spin.
namespace SoccerRollingPrediction343105382
{
    struct FModel
    {
        double LinearDamping = 1.8;
        double AngularDamping = 3.0;
        double SlideAcceleration = 520.0;
        double SpinGain = 2.5; // uniform solid sphere I/(m*r*r)=0.4; hypothesis
        double RollDamping = 2.17;
        double StopSpeed = 20.0;
    };

    struct FState
    {
        double Speed = 0.0, Spin = 0.0, Distance = 0.0;
        double Time = 0.0, TransitionTime = -1.0;
        bool bRolling = false;
    };

    inline bool IsModelValid(const FModel& M)
    {
        return std::isfinite(M.LinearDamping) && M.LinearDamping >= 0.0 && M.LinearDamping <= 10.0 &&
            std::isfinite(M.AngularDamping) && M.AngularDamping >= 0.0 && M.AngularDamping <= 20.0 &&
            std::isfinite(M.SlideAcceleration) && M.SlideAcceleration > 0.0 && M.SlideAcceleration <= 2000.0 &&
            std::isfinite(M.SpinGain) && M.SpinGain > 0.0 && M.SpinGain <= 10.0 &&
            std::isfinite(M.RollDamping) && M.RollDamping > 0.0 && M.RollDamping <= 10.0 &&
            std::isfinite(M.StopSpeed) && M.StopSpeed >= 0.0 && M.StopSpeed <= 100.0;
    }

    // Exact integration of dv/dt = -k*v + a over one phase.
    inline double Evolve(double V, double K, double A, double Dt)
    {
        if (K < 1.e-6) return V + A * Dt;
        const double E = -std::expm1(-K * Dt);
        return V * (1.0 - E) + A / K * E;
    }
    inline double Integral(double V, double K, double A, double Dt)
    {
        if (K < 1.e-6) return V * Dt + .5 * A * Dt * Dt;
        const double Q = -std::expm1(-K * Dt) / K;
        return V * Q + A / K * (Dt - Q);
    }
    inline bool Initialize(const FModel& M, double Speed, double Spin, FState& Out)
    {
        Out = FState();
        if (!IsModelValid(M) || !std::isfinite(Speed) || !std::isfinite(Spin) ||
            Speed <= M.StopSpeed || Speed > 5000.0 || Spin < -5.0 || Spin > Speed + 5.0)
            return false;
        Out.Speed = Speed; Out.Spin = Spin;
        if (Speed - Spin <= 5.0)
        {
            Out.bRolling = true; Out.Spin = Speed; Out.TransitionTime = 0.0;
        }
        return true;
    }
    inline bool Advance(const FModel& M, FState& S, double Dt)
    {
        if (!IsModelValid(M) || !std::isfinite(Dt) || Dt < 0.0 || Dt > .20 ||
            !std::isfinite(S.Speed) || !std::isfinite(S.Spin) || !std::isfinite(S.Distance) ||
            !std::isfinite(S.Time) || S.Speed < 0.0 || S.Speed > 5000.0 || S.Time < 0.0 || S.Time + Dt > 4.001)
            return false;
        double Left = Dt;
        while (Left > 1.e-9)
        {
            const double H = Left < .002 ? Left : .002;
            double Rem = H;
            if (!S.bRolling && S.Speed > M.StopSpeed)
            {
                const auto Slip = [&](double T) {
                    return Evolve(S.Speed,M.LinearDamping,-M.SlideAcceleration,T) -
                        Evolve(S.Spin,M.AngularDamping,M.SlideAcceleration*M.SpinGain,T);
                };
                double SlideTime = H;
                const bool bCross = Slip(H) <= 0.0;
                if (bCross)
                {
                    double Lo=0.0, Hi=H;
                    for (int I=0; I<14; ++I)
                    {
                        const double Mid=.5*(Lo+Hi);
                        if (Slip(Mid)>0.0) Lo=Mid; else Hi=Mid;
                    }
                    SlideTime=Hi;
                }
                S.Distance += Integral(S.Speed,M.LinearDamping,-M.SlideAcceleration,SlideTime);
                S.Speed = Evolve(S.Speed,M.LinearDamping,-M.SlideAcceleration,SlideTime);
                S.Spin = Evolve(S.Spin,M.AngularDamping,M.SlideAcceleration*M.SpinGain,SlideTime);
                Rem -= SlideTime;
                if (bCross)
                {
                    S.bRolling=true; S.Spin=S.Speed; S.TransitionTime=S.Time+SlideTime;
                }
            }
            if (S.bRolling && Rem>0.0 && S.Speed>M.StopSpeed)
            {
                S.Distance += Integral(S.Speed,M.RollDamping,0.0,Rem);
                S.Speed = Evolve(S.Speed,M.RollDamping,0.0,Rem);
                S.Spin = S.Speed;
            }
            if (S.Speed<=M.StopSpeed) { S.Speed=0.0; S.Spin=0.0; }
            S.Time += H; Left -= H;
        }
        return std::isfinite(S.Distance) && std::isfinite(S.Speed) && std::isfinite(S.Spin);
    }

    inline bool Range(const FModel& M, double Speed, double Spin, double& OutDistance)
    {
        FState S;
        if (!Initialize(M, Speed, Spin, S)) return false;
        for (int I=0; I<40 && S.Speed>0.0; ++I)
            if (!Advance(M,S,.1)) return false;
        OutDistance=S.Distance;
        return S.Speed==0.0 && std::isfinite(OutDistance);
    }

    // Invert the same model used to forecast the chosen launch. The spin is
    // retained by DribbleTouch but zero for KickRollingAutoPass34310538.
    inline bool SolveSpeed(const FModel& M, double Distance, double Spin,
        double MaxSpeed, double& OutSpeed)
    {
        OutSpeed=0.0;
        if (!IsModelValid(M) || !std::isfinite(Distance) || Distance<=0.0 ||
            !std::isfinite(Spin) || Spin < -5.0 || !std::isfinite(MaxSpeed) || MaxSpeed>5000.0) return false;
        double Lo=std::fmax(M.StopSpeed+1.0,Spin), Hi=MaxSpeed, D=0.0;
        if (Lo>Hi || !Range(M,Hi,Spin,D)) return false;
        // A capped seed may still settle inside the accepted arrival zone.
        if (D<=Distance) { OutSpeed=Hi; return true; }
        if (!Range(M,Lo,Spin,D)) return false;
        if (D>=Distance) { OutSpeed=Lo; return true; }
        for (int I=0; I<14; ++I)
        {
            const double Mid=.5*(Lo+Hi);
            if (!Range(M,Mid,Spin,D)) return false;
            if (D<Distance) Lo=Mid; else Hi=Mid;
        }
        OutSpeed=.5*(Lo+Hi);
        return true;
    }
}
