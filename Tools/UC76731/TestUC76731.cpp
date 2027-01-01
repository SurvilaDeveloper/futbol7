#include "../../Source/ThirdPersonCpp/SoccerMeetingUC767.h"
#include <cassert>
#include <cstdio>
using namespace SoccerMeetingUC767;
struct V {
    float X=0,Y=0,Z=0;
    V operator-(V b)const{return {X-b.X,Y-b.Y,Z-b.Z};}
    V operator+(V b)const{return {X+b.X,Y+b.Y,Z+b.Z};}
    V operator*(float k)const{return {X*k,Y*k,Z*k};}
    float Size()const{return std::sqrt(X*X+Y*Y+Z*Z);}
};
struct Sample {
    float TimeFromNow=0;
    V Location{},Velocity{},LastImpactNormal{0,0,1};
    bool bAfterBounce=false,bBallStopped=false,bHitObstacle=false,bTrajectoryTerminated=false;
    int BounceCount=0;
};
// Consecutive PRE samples for the 33 DEVIATION events in export 214233.
// XY origin translated to previous ball position. No stored predictor paths.
struct Row {int frame;float dt,z0,u,v,w,x,y,z,a,b,c;};
const Row rows[]={
    {2920, 0.015515f, 11.930584f, -1089.692139f, 171.484344f, -424.686279f, -11.080322f, 1.743713f, 14.758374f, -808.058960f, 127.163864f, 206.671600f},
    {3222, 0.014359f, 12.356677f, -1088.172974f, -181.652222f, -423.900879f, -13.839112f, -2.310188f, 15.720401f, -819.736755f, -136.841278f, 195.334564f},
    {4528, 0.016739f, 14.806938f, -1088.958984f, -297.784210f, -419.511200f, -10.715332f, -2.930207f, 17.263706f, -886.968445f, -242.548340f, 203.647614f},
    {6386, 0.016006f, 11.854808f, -1092.647461f, -103.307220f, -425.078644f, -12.093994f, -1.143448f, 14.954351f, -807.111816f, -76.310501f, 207.310608f},
    {6689, 0.017814f, 13.066311f, -1088.852173f, 168.980209f, -422.782135f, -13.610107f, 2.112152f, 16.401009f, -841.889282f, 130.653763f, 206.652252f},
    {9814, 0.014587f, 11.635458f, -1117.361938f, 93.266487f, -527.288757f, -12.141846f, 1.013489f, 15.421076f, -817.470032f, 68.234421f, 255.453552f},
    {11038, 0.015213f, 12.986334f, -1099.642944f, 217.531082f, -526.757690f, -13.261963f, 2.623474f, 16.973591f, -848.149292f, 167.780640f, 255.466003f},
    {13822, 0.015594f, 14.291990f, -1097.370728f, 108.283165f, -420.787384f, -13.618286f, 1.343781f, 17.464458f, -880.641968f, 86.897430f, 205.463043f},
    {14182, 0.015030f, 14.545978f, -1091.822754f, -158.564850f, -420.345551f, -16.530762f, -2.400763f, 18.251984f, -880.591492f, -127.887856f, 192.988113f},
    {14282, 0.017441f, 15.242339f, -1095.330078f, 89.911148f, -431.141602f, -17.860352f, 1.466064f, 13.076480f, -777.597778f, 63.829826f, 211.670471f},
    {14571, 0.014785f, 12.806445f, -1092.838623f, 42.895370f, -423.292969f, -14.589844f, 0.572678f, 16.274170f, -836.895874f, 32.849266f, 194.851990f},
    {19416, 0.016968f, 11.918656f, 1087.985840f, 18.904348f, -425.726685f, 12.262695f, 0.213070f, 15.072659f, 805.774475f, 14.000766f, 207.699921f},
    {20603, 0.014774f, 11.565345f, -1091.360474f, -35.957485f, -425.596161f, -9.918946f, -0.326813f, 14.131653f, -796.866150f, -26.254692f, 206.647888f},
    {21482, 0.017128f, 13.163342f, -1089.790649f, 190.367538f, -422.736694f, -12.941651f, 2.260696f, 16.314987f, -845.718506f, 147.732315f, 206.322632f},
    {22347, 0.016670f, 13.395864f, -1083.440796f, 46.535587f, -430.592773f, -11.133789f, 0.478211f, 16.138248f, -848.069397f, 36.425976f, 209.252045f},
    {23596, 0.046387f, 72.683571f, -1186.915771f, 147.044785f, -293.058228f, -20.748047f, 2.570438f, 67.334480f, -1176.495972f, 145.753891f, -307.616516f},
    {24356, 0.014984f, 11.030699f, -1085.574219f, 97.097580f, -426.750305f, -10.789063f, 0.965011f, 13.927636f, -771.719360f, 69.025230f, 207.739197f},
    {25381, 0.018189f, 15.258879f, -1094.555054f, 21.292835f, -419.234924f, -17.669434f, 0.343727f, 13.182076f, -784.493958f, 15.261105f, 205.973053f},
    {26027, 0.016327f, 12.973831f, -1091.303345f, 76.851707f, -423.724640f, -17.945801f, 1.263771f, 17.223562f, -838.960571f, 59.081238f, 193.650040f},
    {26703, 0.016709f, 14.059144f, -1089.412598f, -50.842148f, -421.143433f, -13.929199f, -0.650070f, 17.355415f, -868.457520f, -40.530334f, 205.836243f},
    {27305, 0.012085f, 41.180824f, -1130.366211f, -291.702637f, -369.574860f, -31.101807f, -8.026153f, 30.449076f, -1114.706421f, -287.661438f, -391.419403f},
    {28399, 0.014221f, 10.508331f, -1084.734863f, 35.807537f, -427.822571f, -10.865479f, 0.358673f, 13.522499f, -749.247009f, 24.732941f, 208.429413f},
    {28665, 0.015381f, 10.888700f, -1086.360962f, -80.284431f, -426.581909f, -10.222900f, -0.755493f, 13.646826f, -766.814819f, -56.669281f, 207.427765f},
    {29523, 0.014785f, 18.354120f, -1101.730835f, 96.411568f, -412.747406f, -17.362061f, 1.519348f, 16.461184f, -892.514648f, 78.103233f, 202.415558f},
    {29789, 0.013336f, 13.564092f, -1088.632935f, 164.282822f, -421.698700f, -12.712647f, 1.918426f, 16.613914f, -855.867065f, 129.156769f, 205.673187f},
    {30054, 0.016952f, 14.767803f, -1089.992554f, 27.647625f, -420.334320f, -14.062011f, 0.356683f, 18.025866f, -885.266357f, 22.454723f, 205.400482f},
    {30393, 0.015243f, 11.582790f, -1086.340820f, 190.751541f, -425.855957f, -12.172851f, 2.137436f, 14.766699f, -792.675049f, 139.186554f, 207.809387f},
    {32518, 0.013993f, 14.376114f, -1095.376587f, -129.547012f, -421.403137f, -12.585937f, -1.488506f, 17.303280f, -881.533020f, -104.256317f, 205.328613f},
    {37475, 0.022179f, 21.289192f, 672.516907f, -636.291687f, -122.301773f, 25.130371f, -23.776672f, 15.793244f, 659.871948f, -624.327820f, -156.622437f},
    {39205, 0.021393f, 12.870732f, -136.516617f, 763.384460f, -422.672729f, -1.894287f, 10.593628f, 16.461693f, -104.747726f, 585.736633f, 194.328140f},
    {43887, 0.020797f, 15.385361f, 779.882385f, -219.376495f, -344.740112f, 16.150940f, -4.543167f, 13.180338f, 552.901794f, -155.528122f, 172.975769f},
    {68142, 0.019722f, 19.820356f, -999.121155f, -375.823364f, -535.336853f, -17.301026f, -6.507812f, 17.119448f, -807.085083f, -303.588287f, 260.721558f},
    {77276, 0.031540f, 42.706493f, -708.282959f, -859.760986f, -128.197189f, -11.986084f, -14.549561f, 40.325047f, -702.264282f, -852.455078f, -143.692169f},
};
int main()
{
    Sample s[3]{};
    s[0].Location={0,0,14};s[0].Velocity={1100,0,-420};
    s[1].TimeFromNow=.02f;s[1].Location={19,0,14};s[1].Velocity={900,0,176};
    s[1].BounceCount=1;s[1].bAfterBounce=true;
    s[2]=s[1];s[2].TimeFromNow=.04f;s[2].Location={37,0,17};s[2].bAfterBounce=false;
    V pos{15,0,15},vel{830,0,201};
    auto check=[&](float age){return CheckBounce731(s,3,age,s[0].Location,s[0].Velocity,pos,vel,2).Result;};
    using R=EBounce731;
    assert(check(.016f)==R::Keep);
    assert(check(.041f)==R::Missing && check(0)==R::Missing);
    pos.X=24;assert(check(.026f)==R::Keep);
    pos.X=15;s[1].bHitObstacle=true;assert(check(.016f)==R::Blocked);
    s[1].bHitObstacle=false;s[1].bTrajectoryTerminated=true;assert(check(.016f)==R::Blocked);
    s[1].bTrajectoryTerminated=false;s[1].LastImpactNormal.Z=.4f;assert(check(.016f)==R::Blocked);
    s[1].LastImpactNormal.Z=1;s[1].bAfterBounce=false;s[1].BounceCount=0;
    assert(check(.016f)==R::NotPredicted);
    s[1].bAfterBounce=true;s[1].BounceCount=1;
    vel.Z=-100;assert(check(.016f)==R::NotObserved);
    vel.Z=201;pos.X=29;assert(check(.016f)==R::Position);
    pos.X=15;pos.Z=23;assert(check(.016f)==R::Position);
    pos.Z=15;vel.X=-830;assert(check(.016f)==R::Direction);
    vel.X=590;assert(check(.016f)==R::Velocity);
    vel.X=830;vel.Z=290;assert(check(.016f)==R::Velocity);
    vel.Z=201;pos.X=NAN;assert(check(.016f)!=R::Keep);
    int observed=0,accepted=0;
    for(const auto& r:rows)
    {
        // Approximate flat ground only, no Unreal sweep, spin or damping.
        // Compute a reference forecast using only the initial sample.
        Sample p[4]{};
        p[0].Location={0,0,r.z0};p[0].Velocity={r.u,r.v,r.w};
        for(int k=1;k<=3;++k)
        {
            p[k]=p[k-1]; p[k].TimeFromNow=k*.02f;p[k].bAfterBounce=false;
            for(int m=0;m<4;++m)
            {
                auto& v=p[k].Velocity;auto& x=p[k].Location;
                v.Z-=980*.005f; x=x+v*.005f;
                if(x.Z<11 && v.Z< -85)
                {
                    x.Z=11;v.X*=.82f;v.Y*=.82f;v.Z*=-.42f;
                    p[k].bAfterBounce=true;++p[k].BounceCount;
                }
            }
        }
        V now{r.x,r.y,r.z},after{r.a,r.b,r.c};
        auto out=CheckBounce731(p,4,r.dt,p[0].Location,p[0].Velocity,now,after,2.15f);
        if(r.w<0 && r.c>0) ++observed; else assert(out.Result!=R::Keep);
        if(out.Result==R::Keep) ++accepted;
        else std::printf("frame %d status %d XY %.2f Z %.2f\n",r.frame,int(out.Result),out.XY,out.Z);
    }
    assert(observed==29 && accepted==29);
    std::printf("33 deviations, %d observed rebounds, %d compatible with flat-ground approximation\n",observed,accepted);
}
