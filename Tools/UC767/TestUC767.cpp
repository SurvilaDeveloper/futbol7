#include "../../Source/ThirdPersonCpp/SoccerMeetingUC767.h"
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <initializer_list>
#include <vector>
using namespace SoccerMeetingUC767;
struct Key {float t,x,y;};
int main(int argc,char** argv)
{
    int tested=0;
    for(int id=0;id<6;++id) for(float speed:{90.f,216.f,420.f,720.f,840.f,960.f})
    for(float dt:{.01f,.016f,.025f,.033f}) for(float v:{-300.f,0.f,8.f})
    for(float angle:{-150.f,-75.f,0.f,40.f,90.f,165.f})
    {
        const auto& p=SoccerInverseUC763::Profiles[id];
        const float a=angle*.01745329252f,c=std::cos(a),s=std::sin(a);
        const float aim=(angle+p.Angle)*.01745329252f;
        const float run=.6f,eta=run+dt+.001f*p.ContactMs;
        const FPoint hit={c*(speed*run+p.BallX)-s*p.BallY,s*(speed*run+p.BallX)+c*p.BallY};
        const FInput i={{0,0},{hit.X+2000*std::cos(aim),hit.Y+2000*std::sin(aim)},angle,speed,1,dt,53,1.6f,id};
        auto path=[&](float t,FPoint& b){b={hit.X+c*v*(t-eta),hit.Y+s*v*(t-eta)};return true;};
        FPlan q;
        assert(Find(i,path,q)==EResult::Ready);
        assert(std::fabs(q.Run-run)<.0001f && std::fabs(q.Error)<.02f);
        assert(Length(q.Pose.Center.X-c*speed*run,q.Pose.Center.Y-s*speed*run)<.02f);
        assert(Length(q.Pose.Support.X-c*(speed*run+p.SupportX)+s*p.SupportY,
            q.Pose.Support.Y-s*(speed*run+p.SupportX)-c*p.SupportY)<.02f);
        auto start=i;start.Body=q.Pose.Center;
        auto near=[&](float t,FPoint& b){return path(t+run,b);};
        assert(Find(start,near,q)==EResult::Ready && q.Run==0);
        ++tested;
    }
    // Replan to a fixed contact point with alternate frame lengths, including
    // the observed 14.29 -> 27.35 ms hitch. The last update cannot overshoot.
    for(int id=0;id<6;++id)for(float v:{150.f,420.f,730.f,960.f}){
        const auto& p=SoccerInverseUC763::Profiles[id];
        const float a=p.Angle*.01745329252f,x=1.1f*v+p.BallX,y=p.BallY;
        FInput h={{0,0},{x+1000*std::cos(a),y+1000*std::sin(a)},0,v,1,.016f,53,1.6f,id};
        int k=0;
        for(;k<140;++k){
            FPlan trial;
            assert(Find(h,[&](float,FPoint& b){b={x,y};return true;},trial)==EResult::Ready);
            if(trial.Run==0)break;
            h.Frame=k%2?.01429f:.02735f;
            h.Body.X+=std::min(h.Speed*h.Frame,trial.Pose.Travel);
            assert(h.Body.X<=1.1f*v+.001f);
        }
        assert(k<140 && std::fabs(h.Body.X-1.1f*v)<=3.01f);
    }
    FInput i={{0,0},{3000,0},0,500,1,.016f,53,1.4f,0};
    FPlan result;
    assert(Find(i,[](float t,FPoint& b){b={200+800*t,0};return true;},result)==EResult::NoRoot);
    assert(Find(i,[](float,FPoint&){return false;},result)==EResult::Path);
    assert(Find(i,[](float,FPoint& b){b={40,0};return true;},result)==EResult::Turn);
    i.Profile=1;assert(Find(i,[](float t,FPoint& b){b={200+150*t,0};return true;},result)==EResult::Blocked);
    i.Speed=0;assert(Find(i,[](float,FPoint&){return false;},result)==EResult::Invalid);
    for(int leg=0;leg<2;++leg)for(int k=0;k<2;++k)for(int m=1;m<1500;++m){
        float cut;const float t=m*.001f;
        int n=Shorten(leg,k,.226f,t,cut);
        if(n)assert(n<=4 && (leg^(n&1))==1-k && cut>=0 && cut<=.30f &&
            std::fabs(t-.226f*n*(1-cut))<.0001f);
        else assert(cut==0);
    }
    std::printf("%d known intercepts and arrivals, stride and refusal checks OK\n",tested);
    if(argc<2)return 0;
    FILE* file=std::fopen(argv[1],"r");assert(file);
    int count=0,ok=0,points=0;float worst=0;
    while(std::fscanf(file,"%d %f%f%f%f%f%f%f%d",&i.Profile,&i.Body.X,&i.Body.Y,&i.Target.X,&i.Target.Y,
        &i.Yaw,&i.Speed,&i.Frame,&points)==9){
        std::vector<Key> path(points);
        for(auto& p:path)assert(std::fscanf(file,"%f%f%f",&p.t,&p.x,&p.y)==3);
        i.Horizon=path.back().t;
        const auto read=[&](float t,FPoint& b){
            for(int j=1;j<points;++j)if(t<=path[j].t+.00001f){
                const auto& l=path[j-1];const auto& r=path[j];
                float u=(t-l.t)/(r.t-l.t); b={l.x+u*(r.x-l.x),l.y+u*(r.y-l.y)};return true;
            }
            return false;
        };
        ++count;
        auto code=Find(i,read,result);
        if(code!=EResult::Ready){ i.Profile^=1; code=Find(i,read,result); }
        if(code==EResult::Ready){
            ++ok;
            worst=std::max(worst,std::fabs(result.Error));
            assert(result.Pose.Travel<=i.Speed*result.Run+.05f || result.Run==0);
        }
    }
    std::fclose(file);
    std::printf("Recorded XY segments: %d of %d feasible, worst absolute distance residual %.4f cm\n",ok,count,worst);
}
