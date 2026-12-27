#pragma once
#include <cmath>
#include <algorithm>
#include <vector>

enum P { kPattern,kScale,kKey,kRate,kOct,kLength,kSwing,kSound,kCutoff,kEnv,kReso,kDecay,kDetune,kEcho,kSpace,kWidth,kVolume,NumP };

struct SkyBuf { std::vector<float> d; size_t i=0; float z=0;
    void init(float n){ d.assign((size_t)n+1,0.f); i=0; z=0; } };
struct SkyVoice { float a=0,b=0,m=0,hz=0,env=0,amp=0,pan=0,l1=0,l2=0; bool gate=false; long left=0; };

struct SkyEngine {
    float p[NumP]={}, sr=48000; double beat=0; long last=-1000000;
    std::vector<int> held; SkyVoice v[8]; int next=0;
    SkyBuf echo[2], comb[2][4], all[2];

    static int pick(float x,int n){ return (int)std::lround(x*(n-1)); }
    void prepare(double r){ sr=(float)r; reset(); }
    void reset(){ held.clear(); held.reserve(128); for(auto&x:v)x={}; last=-1000000; beat=0;
        const float c[]={0.0297f,0.0371f,0.0411f,0.0437f};
        for(int s=0;s<2;++s){ echo[s].init(sr*2); all[s].init(sr*(0.005f+s*0.0007f)); for(int k=0;k<4;++k)comb[s][k].init(sr*c[k]*(1.4f+s*0.08f)); } }
    void noteOn(int n){ if(held.empty()) last=-1000000; noteOff(n); held.push_back(n); }
    void noteOff(int n){ held.erase(std::remove(held.begin(),held.end(),n),held.end()); }

    // the played note is snapped to the chosen key and scale, then the pattern walks that scale
    int noteFor(int root,int step) const {
        static const std::vector<int> sc[8]={{0,2,3,5,7,8,10},{0,2,4,5,7,9,11},{0,1,3,5,7,8,10},{0,2,3,5,7,8,11},
            {0,2,4,6,7,9,11},{0,2,3,5,7,9,10},{0,1,4,5,7,8,10},{0,3,5,7,10}};
        static const int R=99;
        static const int pat[16][16]={
          {0,2,4,7,9,7,4,2,0,2,4,7,11,9,7,4},{0,4,7,11,14,11,7,4,1,4,8,11,15,11,8,4},
          {0,7,4,9,2,11,4,14,0,7,4,9,5,11,7,14},{7,6,4,2,4,2,1,0,9,7,6,4,6,4,2,1},
          {0,0,7,0,4,0,9,0,0,0,11,0,7,0,4,2},{0,R,4,7,R,9,7,R,11,R,9,7,R,4,2,R},
          {0,1,2,4,2,3,4,6,4,5,6,8,7,9,11,14},{14,11,9,7,11,9,7,4,9,7,4,2,7,4,2,0},
          {0,4,2,6,4,8,6,10,8,6,7,4,5,2,3,1},{0,7,14,7,2,9,16,9,4,11,18,11,2,9,14,9},
          {4,R,4,7,6,R,4,2,4,R,9,7,6,4,2,R},{0,2,7,9,0,2,7,11,0,2,7,9,4,7,11,14},
          {9,7,9,11,7,4,7,9,4,2,4,7,2,0,2,4},{0,9,4,11,7,14,9,16,7,14,4,11,2,9,0,7},
          {0,4,7,4,0,4,7,9,3,7,10,7,4,8,11,8},{0,11,7,4,9,R,14,11,7,R,16,14,11,7,9,4}};
        const auto& s=sc[pick(p[kScale],8)]; int key=pick(p[kKey],12), n=(int)s.size();
        int rel=root-key, oct=(int)std::floor(rel/12.0), pc=rel-oct*12, deg=0;
        for(int i=0;i<n;++i) if(s[i]<=pc) deg=i;
        int o=pat[pick(p[kPattern],16)][step&15]; if(o==R) return -1;
        int range=pick(p[kOct],4)+1;
        int d=deg+o%(n*range) + n*((step/16)%2==1 && range>2 ? 1 : 0);
        return key+12*(oct+d/n)+s[d%n];
    }
    static float blep(float t,float dt){ if(t<dt){t/=dt; return t+t-t*t-1;} if(t>1-dt){t=(t-1)/dt; return t*t+t+t+1;} return 0; }
    float tone(float ph,float dt,float mph,float env) const {
        const float T=6.2831853f;
        switch(pick(p[kSound],5)){
            case 0: return 2*ph-1-blep(ph,dt);
            case 1: return std::sin(T*ph+1.8f*env*std::sin(T*mph*2));
            case 2: return std::sin(T*ph+2.2f*env*std::sin(T*mph*3.5f));
            case 3: return (ph<0.5f?1.f:-1.f)*0.7f+0.7f*(blep(ph,dt)-blep(std::fmod(ph+0.5f,1.f),dt));
            default: return std::sin(T*ph)+0.2f*std::sin(T*ph*2);
        }
    }
    void process(float bpm,float& L,float& R){
        static const float perBeat[]={2,3,4,6,8};
        float spb=perBeat[pick(p[kRate],5)];
        if(!held.empty()){
            double s=beat*spb; long pair=(long)std::floor(s/2);
            long idx=pair*2+((s-pair*2)>=1+p[kSwing]*0.33?1:0);
            if(idx!=last){ last=idx; int st=(int)(((idx%32)+32)%32); int n=noteFor(held.back(),st);
                if(n>=0){ auto&x=v[next]; next=(next+1)%8; x.hz=440*std::pow(2.f,(n-69)/12.f); x.env=1; x.gate=true;
                    x.left=(long)(sr*60/bpm/spb*(0.15f+p[kLength]*1.6f)); x.pan=(st&1)?0.6f:-0.6f; } }
        }
        beat+=bpm/(60.0*sr);
        float dec=std::exp(-1/(sr*(0.02f+p[kDecay]*p[kDecay]*1.5f)));
        float q=1.7f-p[kReso]*1.5f, det=p[kDetune]*0.012f, dry[2]={0,0};
        for(auto&x:v){
            if(x.gate){ if(--x.left<=0) x.gate=false; }
            x.amp+=((x.gate?0.35f+0.65f*x.env:0.f)-x.amp)*(x.gate?0.01f:0.002f);
            x.env*=dec; if(x.amp<0.0001f&&!x.gate) continue;
            float d1=x.hz*(1-det)/sr, d2=x.hz*(1+det)/sr;
            x.a+=d1; x.a-=std::floor(x.a); x.b+=d2; x.b-=std::floor(x.b); x.m+=x.hz/sr; x.m-=std::floor(x.m/2)*2;
            float in=(tone(x.a,d1,x.m,x.env)+tone(x.b,d2,x.m,x.env))*0.5f*x.amp;
            float fc=std::min(sr*0.16f,100*std::pow(100.f,p[kCutoff])*(1+p[kEnv]*x.env*6));
            float g=2*std::sin(3.14159265f*fc/sr);
            x.l2+=g*x.l1; x.l1+=g*(in-x.l2-q*x.l1);
            float pan=x.pan*p[kWidth];
            dry[0]+=x.l2*(1-pan)*0.4f; dry[1]+=x.l2*(1+pan)*0.4f;
        }
        size_t len=echo[0].d.size(), dl=std::min(len-1,(size_t)(sr*45/bpm));
        float e[2]; for(int s=0;s<2;++s) e[s]=echo[s].d[(echo[s].i+len-dl)%len];
        for(int s=0;s<2;++s){ echo[s].d[echo[s].i]=(s==0?dry[0]+dry[1]*0.5f:0)+e[1-s]*0.55f; echo[s].i=(echo[s].i+1)%len; }
        float out[2];
        for(int s=0;s<2;++s){
            float in=dry[s]+e[s]*p[kEcho], wet=0;
            for(auto&c:comb[s]){ float y=c.d[c.i]; c.z+=0.6f*(y-c.z); c.d[c.i]=in+c.z*0.85f; c.i=(c.i+1)%c.d.size(); wet+=y; }
            wet*=0.2f; auto&a=all[s]; float y=a.d[a.i]; a.d[a.i]=wet+y*0.5f; a.i=(a.i+1)%a.d.size(); wet=y-wet;
            out[s]=std::tanh(in*(1-p[kSpace]*0.4f)+wet*p[kSpace])*p[kVolume];
        }
        L=out[0]; R=out[1];
    }
};
