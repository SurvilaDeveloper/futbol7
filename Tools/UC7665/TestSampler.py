from pathlib import Path
import tempfile,subprocess
src=Path(__file__).resolve().parents[2]/'Source/ThirdPersonCpp'
s=(src/'ThirdPersonCppCharacter.cpp').read_text()
code=s[s.index('namespace\n{\n    TAutoConsoleVariable<int32> CVarSampleUC7665'):s.index('void AThirdPersonCppCharacter::PostShotUC684')]
with tempfile.TemporaryDirectory() as tmp:
 f=Path(tmp)/'test.cpp'
 f.write_text(r'''
#include "SoccerInverseUC763.h"
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <string>
#include <vector>
using int32=int;
#define TEXT(s) s
#define SOCCER_TRACE_EVENT83(a,b,c,d,e) records.push_back(e)
std::vector<std::string> records;
struct FString{template<class...Args> static std::string Printf(const char* fmt,Args...a){char b[800];snprintf(b,sizeof b,fmt,a...);return b;}};
template<class T>struct TAutoConsoleVariable{T value;TAutoConsoleVariable(const char*,T x,const char*):value(x){}T GetValueOnGameThread(){return value;}};
struct FVector{float X,Y,Z;static FVector ZeroVector;bool ContainsNaN()const{return false;}};
FVector FVector::ZeroVector{};
namespace FMath{using std::min;float Min(float a,float b){return min(a,b);}}
namespace SoccerTraceBridge83{bool active=true;bool Active(){return active;}}
struct UAnimMontage{float GetPlayLength(){return .251f;}};
const char* name="montage";const char** GetNameSafe(UAnimMontage*){return &name;}
template<class T> bool IsValid(T* t){return t;}
namespace SoccerTurnGeometry3421{template<class T>bool SampleContactLocal(T*,T*,UAnimMontage*,float t,FVector*){assert(t>=0&&t<.251f);return true;}}
struct AThirdPersonCppCharacter{
 UAnimMontage a[6],*RunningLeftLegPassMontage=a,*RunningRightLegPassMontage=a+1,
 *RunningLeftLegSidePassMontage=a+2,*RunningRightLegSidePassMontage=a+3,
 *StrikeLeftLegForwardJogMontage=a+4,*StrikeRightLegForwardJogMontage=a+5;
 int ClipIndex7665=0,SampleIndex7665=0;
 bool IsPlayerControlled(){return true;}
 AThirdPersonCppCharacter* GetMesh(){return this;}
 AThirdPersonCppCharacter* GetCapsuleComponent(){return this;}
 float GetScaledCapsuleHalfHeight(){return 96;}
 int RunningProfileUC7662(UAnimMontage* m){return m-a;}
 void SampleFeetUC7665();
};
'''+code+r'''
int main(){
 AThirdPersonCppCharacter c;c.SampleFeetUC7665();assert(records.empty());
 CVarSampleUC7665.value=1;
 for(int i=0;i<150;i++){auto old=records.size();c.SampleFeetUC7665();assert(records.size()-old<=3);}
 assert(c.ClipIndex7665==6);
 for(int i=0;i<6;i++){
 auto p=SoccerInverseUC763::Profiles[i];
 for(int t:{0,p.BeginMs,p.ContactMs,p.EndMs,250}){
 std::string key="profile="+std::to_string(i+1)+" clip=montage ms="+std::to_string(t)+".000 ";
 assert(std::count_if(records.begin(),records.end(),[&](std::string s){return s.find(key)==0;})==1);}}
 SoccerTraceBridge83::active=false;c.SampleFeetUC7665();assert(!c.ClipIndex7665);
 SoccerTraceBridge83::active=true;c.RunningLeftLegPassMontage=nullptr;c.SampleFeetUC7665();assert(c.ClipIndex7665==1);
 puts("Sampler OK");
}
''')
 exe=Path(tmp)/'test'
 subprocess.run(['g++','-std=c++14','-I',str(src),'-Wall','-Wextra','-Werror',str(f),'-o',str(exe)],check=True)
 subprocess.run([str(exe)],check=True)
