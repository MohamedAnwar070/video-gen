// Shared film kit: camera, shapes, threads, smoothing, colour finish and the command line.
// Your film.cpp includes this and defines one function:
//   void paint(const Kit&k,int frame,float t,vector<V>&px);   // linear light, k.W * k.H pixels
// See references/writing-the-picture.md in the script-to-video skill.
#pragma once
#include "base.hpp"
#include <atomic>
#include <thread>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif
using std::pow;
const V X(1,0,0),Y(0,1,0),Z(0,0,1);
const float INF=1e9f;
inline V hex(unsigned c){V a=rgb(c);return a*a;}
inline float len(float a,float b){return sqrt(a*a+b*b);}
inline V reflect(V d,V n){return d-n*(2*dot(d,n));}
inline bool refract(V d,V n,float eta,V&o){float c=-dot(d,n),k=1-eta*eta*(1-c*c);if(k<0)return false;o=unit(d*eta+n*(eta*c-sqrt(k)));return true;}
inline float fresnel(float c){return .043f+.957f*pow(1-sat(c),5.f);}

struct Cam{V p,n,u,v;float f;int w,h;
 void aim(int W,int H,V eye,V at,float hfov){w=W;h=H;p=eye;n=unit(at-eye);u=unit(cross(n,Y));v=cross(u,n);f=.5f*W/tanf(hfov*PI/360);}
 V ray(float i,float j)const{return unit(n+u*((i-w*.5f)/f)-v*((j-h*.5f)/f));}
 V scan(V q)const{q=q-p;float z=dot(n,q),s=f/max(z,1e-3f);return V(w*.5f+dot(q,u)*s,h*.5f-dot(q,v)*s,z);}
};
float capsule(V p,V a,V b,float r){V q=p-a,d=b-a;return length(q-d*sat(dot(q,d)/dot(d,d)))-r;}
float cylY(V p,float y0,float y1,float r,float rnd=.01f){float a=len(p.x,p.z)-r+rnd,b=abs(p.y-(y0+y1)*.5f)-(y1-y0)*.5f+rnd;return min(max(a,b),0.f)+len(max(a,0.f),max(b,0.f))-rnd;}
float ell(V p,V r){float k=length(p/r);return (k-1)*min({r.x,r.y,r.z})*(k<1?1.f:1.f);}
float smin(float a,float b,float k){float h=sat(.5f+.5f*(b-a)/k);return mix(b,a,h)-k*h*(1-h);}

struct Kit{int W,H,aa,threads;
 template<class F>void rows(int n,F f)const{std::atomic<int>k{0};vector<std::thread>v;for(int i=0;i<threads;i++)v.emplace_back([&]{for(int y;(y=k++)<n;)f(y);});for(auto&a:v)a.join();}
 // SUPERSAMPLE 1 is a draft. 2 adds four rays wherever neighbouring pixels differ.
 template<class F>void sample(vector<V>&px,vector<float>*z,F f)const{
  vector<V>a(W*H);
  rows(H,[&](int y){for(int x=0;x<W;x++){float k;a[y*W+x]=vmin(f(x+.5f,y+.5f,k),V(8.f));if(z)(*z)[y*W+x]=k;}});
  px=a;if(aa<2)return;
  auto g=[&](int x,int y){return sqrt(min(1.4f,lum(a[max(0,min(H-1,y))*W+max(0,min(W-1,x))])));};
  rows(H,[&](int y){for(int x=0;x<W;x++){float m=g(x,y),e=max({abs(m-g(x-1,y)),abs(m-g(x+1,y)),abs(m-g(x,y-1)),abs(m-g(x,y+1))});
   if(e<.022f)continue;V s=a[y*W+x];for(int i=0;i<4;i++){float k;s+=vmin(f(x+(i&1?.875f:.375f)-(i>1?.25f:0.f),y+(i>1?.875f:.375f)-(i&1?.25f:0.f),k),V(8.f));}px[y*W+x]=s/5.f;}});
 }
 void finish(vector<V>&px,int fr,vector<unsigned char>&out)const{
  int w=W/4,h=H/4;Frame b(w,h);
  for(int y=0;y<h;y++)for(int x=0;x<w;x++){V a=0;for(int j=0;j<4;j++)for(int i=0;i<4;i++)a+=vmin(px[(y*4+j)*W+x*4+i],V(5.f));b(x,y)=a/16.f;}
  Frame g=b;g.blur(max(1,W/300),3);Frame g2=g;g2.blur(max(1,W/70),3);
  auto tone=[](float x){x=max(x,0.f);return sqrt(x<.6f?x:1-.4f/(1+(x-.6f)*2.5f));};
  rows(H,[&](int y){for(int x=0;x<W;x++){int k=y*W+x;float u=(x+.5f)/W-.5f,v=(y+.5f)/H-.5f;
   V c=(px[k]+g.sample(x*.25f-.4f,y*.25f-.4f)*.075f+g2.sample(x*.25f-.4f,y*.25f-.4f)*.06f)*(1.04f-.75f*(u*u+v*v));
   c*=1.32f;float n=.016f*(randf(unsigned(k)*7u+unsigned(fr)*91733u)-.5f);
   float q[3]={tone(c.x),tone(c.y),tone(c.z)};for(int i=0;i<3;i++)out[k*3+i]=sat(q[i]+n)*255+.5f;}});
 }
};
void paint(const Kit&,int,float,vector<V>&);
int main(int argc,char**argv){
 if(argc!=7){fprintf(stderr,"film WIDTH HEIGHT FIRST COUNT SUPERSAMPLE THREADS\n");return 2;}
#ifdef _WIN32
 _setmode(_fileno(stdout),_O_BINARY);
#endif
 initNoise();Kit p{atoi(argv[1]),atoi(argv[2]),atoi(argv[5]),atoi(argv[6])};int f=atoi(argv[3]),n=atoi(argv[4]);
 vector<unsigned char>out(size_t(p.W)*p.H*3);
 for(int i=f;i<f+n;i++){{vector<V>px(size_t(p.W)*p.H);paint(p,i,i/24.f,px);p.finish(px,i,out);}if(fwrite(out.data(),1,out.size(),stdout)!=out.size())return 1;}
 return fflush(stdout)!=0;
}
