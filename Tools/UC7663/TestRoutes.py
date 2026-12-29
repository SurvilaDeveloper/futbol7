"""Compile the real selector against small stand-ins. Optional input: distance, signed angle, body speed, effective speed, clip."""
from pathlib import Path
from tempfile import TemporaryDirectory
import subprocess,sys
d=Path(__file__).resolve().parents[2]/'Source/ThirdPersonCpp'
s=(d/'ThirdPersonCppCharacter.cpp').read_text(encoding='utf-8-sig')
def section(a,b):
 i=s.index(a)
 return s[i:s.index(b,i)]
src=r'''
#include "SoccerContactUC7662.h"
#include "SoccerShotUC7614.h"
#include <algorithm>
#include <cassert>
#include <string>
#include <iostream>
#define INDEX_NONE -1
using int32=int;
struct FVector{
 float X=0,Y=0,Z=0;
 FVector operator-(FVector b)const{return {X-b.X,Y-b.Y,0};}
 FVector GetSafeNormal2D()const{float n=std::hypot(X,Y);return n>0?FVector{X/n,Y/n,0}:FVector{};}
 static float DotProduct(FVector a,FVector b){return a.X*b.X+a.Y*b.Y;}
 static FVector CrossProduct(FVector a,FVector b){return {0,0,a.X*b.Y-a.Y*b.X};}
 static float Dist2D(FVector a,FVector b){return std::hypot(a.X-b.X,a.Y-b.Y);}
};
namespace FMath{
 float Clamp(float x,float a,float b){return std::max(a,std::min(x,b));}
 float Acos(float x){return std::acos(x);}
 float RadiansToDegrees(float x){return x*57.295779513f;}
}
struct UAnimMontage{bool root=false;bool HasRootMotion(){return root;}float GetPlayLength(){return 1;}};
template<class T>bool IsValid(T* p){return p;}
struct Flag{int value=1;int GetValueOnGameThread()const{return value;}}CVarUnifiedUC7663,CVarSixUC7662;
bool EnabledUC7617(int m){return m==3;}
enum class ESoccerPendingKickMode{KickAndFollow,KickAndRelease};
struct AThirdPersonCppCharacter{
 UAnimMontage a[10],*RunningLeftLegPassMontage=a,*RunningRightLegPassMontage=a+1,
 *RunningLeftLegSidePassMontage=a+2,*RunningRightLegSidePassMontage=a+3,
 *StrikeLeftLegForwardJogMontage=a+4,*StrikeRightLegForwardJogMontage=a+5,
 *StandLeftLegPassMontage=a+6,*StandRightLegPassMontage=a+7,
 *StandLeftLegSidePassMontage=a+8,*StandRightLegSidePassMontage=a+9;
 float ShortKickMaxDistance=2000,SideKickMinAngleDegrees=45,KickChargeMaxHorizontalSpeed=4000;
 float PendingKickHorizontalSpeedOverride=4000;
 float GetDistanceAdjustedChargedKickSpeed(float s,FVector)const{return s;}
 float GetProfileAdjustedTechnicalKickSpeed(float s,bool)const{return s;}
 struct {int Mode=3;}Stride75;
 bool bImmediateChargedFootShot6AO54=true,bIsChargingKickRelease=false,bHasPendingKickHorizontalSpeedOverride=true,
 bHumanJumpHeaderRequestActive=false,bIsHumanStealAttemptActive=false,restart=false,penalty=false,aerial=false;
 ESoccerPendingKickMode PendingKickMode=ESoccerPendingKickMode::KickAndRelease;
 AThirdPersonCppCharacter *ControlledBall=this,*MatchManager=this;
 bool IsAerialActionQueuedOrPlaying()const{return aerial;}
 bool CanHumanFootRestartTakerExecuteNow(const AThirdPersonCppCharacter*){return restart;}
 bool IsPenaltyKickRestartActive(){return penalty;}
 int RunningProfileUC7662(UAnimMontage*)const;
 bool UnifiedShotUC7663()const;
 bool UsePowerVisualUC7614()const;
 UAnimMontage* PowerVisualUC7614(const FVector&,const FVector&,const FVector&,bool,float,bool)const;
 UAnimMontage* SelectKickMontageForPose6AO5(const FVector&,const FVector&,const FVector&,bool,float&)const;
 int pick(float dist,float angle,float speed,float power){
  PendingKickHorizontalSpeedOverride=power;
  const float r=angle*.01745329252f;
  float tmp=123;
  auto* m=SelectKickMontageForPose6AO5({dist*std::cos(r),dist*std::sin(r),0},{},{1,0,0},speed>=120,tmp);
  assert(tmp==123 && PendingKickHorizontalSpeedOverride==power);
  return RunningProfileUC7662(m);
 }
};
''' +section('int32 AThirdPersonCppCharacter::RunningProfileUC7662','void AThirdPersonCppCharacter::RememberShotUC7616')+section('bool AThirdPersonCppCharacter::UnifiedShotUC7663()','UAnimMontage* AThirdPersonCppCharacter::SelectKickMontageForTarget(')+section('UAnimMontage* AThirdPersonCppCharacter::SelectKickMontageForPose6AO5(', '	FVector PlayerForward = Forward;')+r'''
 (void)OutHorizontalSpeed;
 return nullptr;
}
int main(){
 AThirdPersonCppCharacter c;
 for(float len:{125.f,1999.f,2001.f,4500.f}){
  assert(c.pick(len,10,500,1000)==0 && c.pick(len,-10,500,1000)==1);
  assert(c.pick(len,65,500,4800)==2 && c.pick(len,-65,500,4800)==3);
  assert(c.pick(len,10,500,4800)==4 && c.pick(len,-10,500,4800)==5);
  assert(c.pick(len,10,0,4800)==4);
 }
 assert(c.pick(2000,0,500,3000)==4 && c.pick(2000,0,500,2999)==0);
 assert(c.pick(150,0,0,1000)==-1);
 for(int i=0;i<10;i++){
  AThirdPersonCppCharacter t;
  if(!i)t.bIsChargingKickRelease=true;
  if(i==1)t.PendingKickMode=ESoccerPendingKickMode::KickAndFollow;
  if(i==2)t.restart=true;
  if(i==3)t.penalty=true;
  if(i==4)t.aerial=true;
  if(i==5)t.bIsHumanStealAttemptActive=true;
  if(i==6)t.Stride75.Mode=2;
  if(i==7)CVarUnifiedUC7663.value=0;
  if(i==8)CVarSixUC7662.value=0;
  if(i==9)t.bHasPendingKickHorizontalSpeedOverride=false;
  assert(t.pick(2000,0,500,4800)==-1);
  CVarUnifiedUC7663.value=CVarSixUC7662.value=1;
 }
 int n=0,run=0,stand=0;
 float d,a,v,p;std::string clip;
 while(std::cin>>d>>a>>v>>p>>clip){
  const int i=c.pick(d,a,v,p);
  if(i>=0){assert(clip==SoccerInverseUC763::Profiles[i].Asset);++run;}
  else {assert(clip.find("Stand")!=std::string::npos);++stand;}
  ++n;
 }
 std::cout<<"Route checks passed, replayed "<<n<<", running "<<run<<", standing "<<stand<<std::endl;
}
'''
with TemporaryDirectory() as t:
 path=Path(t)/'route.cpp'
 path.write_text(src)
 exe=path.with_suffix('')
 subprocess.run(['g++','-std=c++14','-Wall','-Wextra','-Werror','-I',str(d),str(path),'-o',str(exe)],check=True)
 subprocess.run([str(exe)],input=Path(sys.argv[1]).read_bytes() if len(sys.argv)>1 else b'',check=True)
