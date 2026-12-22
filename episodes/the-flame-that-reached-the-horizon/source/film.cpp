// The Flame That Reached the Horizon. Original 45 s vertical film, 24 fps.
// Usage: film WIDTH HEIGHT FIRST COUNT SUPERSAMPLE THREADS  -> packed RGB24 on stdout.
// base.hpp (vectors, noise) comes from petergpt/cpp-3d-styles, MIT.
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

// One gold light for the whole film. Never animate these two.
const V GOLD(1.f,.56f,.17f);
const float FLAME_POWER=1.f;

struct Cam{V p,n,u,v;float f;int w,h;
 void aim(int W,int H,V eye,V at,float hfov){w=W;h=H;p=eye;n=unit(at-eye);u=unit(cross(n,Y));v=cross(u,n);f=.5f*W/tanf(hfov*PI/360);}
 V ray(float i,float j)const{return unit(n+u*((i-w*.5f)/f)-v*((j-h*.5f)/f));}
 V scan(V q)const{q=q-p;float z=dot(n,q),s=f/max(z,1e-3f);return V(w*.5f+dot(q,u)*s,h*.5f-dot(q,v)*s,z);}
};
float capsule(V p,V a,V b,float r){V q=p-a,d=b-a;return length(q-d*sat(dot(q,d)/dot(d,d)))-r;}
float cylY(V p,float y0,float y1,float r,float rnd=.01f){float a=len(p.x,p.z)-r+rnd,b=abs(p.y-(y0+y1)*.5f)-(y1-y0)*.5f+rnd;return min(max(a,b),0.f)+len(max(a,0.f),max(b,0.f))-rnd;}
float ell(V p,V r){float k=length(p/r);return (k-1)*min({r.x,r.y,r.z})*(k<1?1.f:1.f);}
float smin(float a,float b,float k){float h=sat(.5f+.5f*(b-a)/k);return mix(b,a,h)-k*h*(1-h);}

// ---------------------------------------------------------------- lamp room
// Flame at the origin. The optical axis is +X, towards the sea.
const int RINGS=6;                       // 0 is the bull's-eye
const float NG=1.52f,FOCUS=1.f,EDGE=.03f,BAND=.012f;
const float BOUND[RINGS+1]={0,.22f,.42f,.60f,.76f,.90f,1.03f};
// Rings nest from the frame inwards. The bull's-eye closes the lens.
const float LOCK[RINGS]={30.95f,29.3f,27.5f,25.6f,23.7f,21.9f};
struct Ring{float r0,r1,s,h0,rc;V o;float ca,sa;bool on;};
struct Room{
 float t;Ring ring[RINGS];bool frame;float rays,bent,beam,soft;
 Room(float time):t(time){
  frame=t>=20;
  for(int i=0;i<RINGS;i++){
   Ring&g=ring[i];g.r0=i?BOUND[i]+BAND:0;g.r1=BOUND[i+1]-.002f;
   float th=atanf(.5f*(g.r0+g.r1)/FOCUS),t1=asinf(sin(th)/NG);
   g.s=sin(th)/(NG*cos(t1)-1);              // exact prism slope for a parallel exit
   g.rc=(NG-1)*FOCUS*1.05f;
   g.h0=i?EDGE+g.s*(g.r1-g.r0):EDGE+g.rc-sqrt(sq(g.rc)-sq(g.r1));
   float a=LOCK[i]-1.45f;g.on=t>a;
   float m=ss(a,LOCK[i]-.25f,t),n=ss(LOCK[i]-.5f,LOCK[i],t);
   float side=i&1?1.f:-1.f;
   g.o=V(FOCUS+.62f*(1-n),side*3.1f*(1-m),0);
   float tilt=side*.75f*(1-m);g.ca=cos(tilt);g.sa=sin(tilt);
  }
  rays=max(ss(10.1f,11.f,t)*ss(17.6f,16.8f,t),ss(20.3f,21.2f,t)*ss(31.3f,30.9f,t));
  beam=ss(30.95f,31.25f,t);soft=.012f;
 }
 float locked(int i)const{return ss(LOCK[i]-.02f,LOCK[i]+.22f,t);}
 static V toLocal(const Ring&g,V p){return V(p.x*g.ca+p.y*g.sa,-p.x*g.sa+p.y*g.ca,p.z);}
 static V toWorld(const Ring&g,V p){return V(p.x*g.ca-p.y*g.sa,p.x*g.sa+p.y*g.ca,p.z);}
 // Nearest boundary of every ring. kind 1 is glass, 2 is brass.
 int glass(V o,V d,float&best,V&N)const{
  int kind=0;
  for(int i=0;i<RINGS;i++){const Ring&g=ring[i];if(!g.on)continue;
   V c=o-g.o;float R=g.r1+.33f;float b=dot(c,d),q=dot(c,c)-R*R;if(b*b<q||(q>0&&b>0))continue;
   V p=toLocal(g,c),e=toLocal(g,d);
   auto hit=[&](float k,V n,int kd){if(k>2e-4f&&k<best){best=k;N=toWorld(g,n);kind=kd;}};
   auto rad=[&](float k){return len(p.y+e.y*k,p.z+e.z*k);};
   if(abs(e.x)>1e-6f){
    float k=-p.x/e.x,r=rad(k);
    if(r>=g.r0&&r<=g.r1)hit(k,V(-1,0,0),1);else if(r>g.r1&&r<g.r1+BAND)hit(k,V(-1,0,0),2);
    k=(EDGE+.004f-p.x)/e.x;r=rad(k);if(r>g.r1&&r<g.r1+BAND)hit(k,X,2);
   }
   float A=e.y*e.y+e.z*e.z,B=p.y*e.y+p.z*e.z,C=p.y*p.y+p.z*p.z;
   auto wall=[&](float r,float h,int kd,float sg){
    float D=B*B-A*(C-r*r);if(D<0||A<1e-9f)return;D=sqrt(D);
    for(float k:{(-B-D)/A,(-B+D)/A}){float x=p.x+e.x*k;if(x>=0&&x<=h)hit(k,V(0,p.y+e.y*k,p.z+e.z*k)*(sg/r),kd);}
   };
   if(i)wall(g.r0,g.h0,1,-1);
   wall(g.r1,EDGE,2,1);wall(g.r1+BAND,EDGE+.004f,2,1);
   if(i){ // cone r = m - x/s
    float m=g.r0+g.h0/g.s,n=-1/g.s,mm=m+n*p.x,nn=n*e.x;
    float a=A-nn*nn,b2=B-mm*nn,c2=C-mm*mm,D=b2*b2-a*c2;
    if(D>=0&&abs(a)>1e-9f){D=sqrt(D);for(float k:{(-b2-D)/a,(-b2+D)/a}){
      V q(p.x+e.x*k,p.y+e.y*k,p.z+e.z*k);float r=len(q.y,q.z);
      if(r>=g.r0&&r<=g.r1&&q.x>0&&q.x<=g.h0+1e-4f)hit(k,unit(V(1,g.s*q.y/r,g.s*q.z/r)),1);}}
   }else{ // bull's-eye cap
    V q=p-V(g.h0-g.rc,0,0);float b2=dot(q,e),c2=dot(q,q)-sq(g.rc),D=b2*b2-c2;
    if(D>=0){D=sqrt(D);for(float k:{-b2-D,-b2+D}){V s=q+e*k;if(s.x>0&&len(s.y,s.z)<=g.r1&&s.x+g.h0-g.rc>=EDGE-1e-4f)hit(k,s/g.rc,1);}}
   }
  }
  return kind;
 }
 float map(V p,int&m)const{
  float brass=min({cylY(p,-.93f,-.86f,.2f,.02f),cylY(p,-.9f,-.6f,.05f),ell(p+V(0,.54f,0),V(.25f,.15f,.25f)),
    cylY(p,-.42f,-.25f,.075f,.015f),cylY(p,-.32f,-.29f,.105f,.012f),capsule(p,V(0,-.33f,0),V(.13f,-.33f,.09f),.011f),
    capsule(p,V(.13f,-.33f,.09f),V(.15f,-.33f,.104f),.03f)});
  float iron=min(cylY(p,-2.4f,-.93f,.17f,.02f),cylY(p,-1.05f,-.93f,.3f,.03f));
  float wick=cylY(p,-.3f,-.165f,.024f,.01f);
  if(frame){V q=p-V(FOCUS+.015f,0,0);
   float hoop=len(len(q.y,q.z)-BOUND[RINGS]-.045f,q.x)-.03f;
   float post=min(capsule(q,V(0,-1.08f,0),V(0,-2.4f,0),.045f),capsule(q,V(0,-1.18f,0),V(0,-1.09f,0),.075f));
   brass=min({brass,hoop,post});
  }
  m=brass<iron?1:2;float d=min(brass,iron);if(wick<d){d=wick;m=3;}
  return d;
 }
 float march(V o,V d,float far,int&m)const{
  // Two bounds: the lamp column and the empty lens frame.
  float A=d.x*d.x+d.z*d.z,B=o.x*d.x+o.z*d.z,C=o.x*o.x+o.z*o.z-.115f;
  bool lamp=B*B-A*C>0;
  V c=o-V(1,0,0);float b=dot(c,d);
  bool fr=frame&&b*b>dot(c,c)-1.32f;
  if(frame&&!fr){V q=o-V(1,0,0);float a=d.x*d.x+d.z*d.z,bb=q.x*d.x+q.z*d.z;fr=bb*bb>a*(q.x*q.x+q.z*q.z-.01f);}
  if(!lamp&&!fr)return INF;
  float k=.001f;
  for(int i=0;i<90&&k<far;i++){float h=map(o+d*k,m);if(h<.0006f*(1+k))return k;k+=h;}
  return INF;
 }
 V normal(V p)const{int m;const float e=.0012f;return unit(V(map(p+X*e,m)-map(p-X*e,m),map(p+Y*e,m)-map(p-Y*e,m),map(p+Z*e,m)-map(p-Z*e,m)));}
 static V night(V d){
  float c=fbm(3.1f*d.x+1.7f*d.z,9*d.y,4);
  V s=mix(hex(0x27455c),hex(0x0a1626),ss(-.02f,.45f,d.y))*(.62f+.3f*c);
  V sea=hex(0x07131f)*(.8f+.4f*noise(60*d.x,300*d.y));
  return mix(sea,s,ss(-.075f,-.06f,d.y));
 }
 // Analytic iron lantern around the lamp. soft widens every edge for defocus.
 V env(V o,V d)const{
  const float R=5.6f,top=3.4f,bot=-2.4f;
  float A=d.x*d.x+d.z*d.z,B=o.x*d.x+o.z*d.z,C=o.x*o.x+o.z*o.z-R*R;
  float k=(-B+sqrt(max(0.f,B*B-A*C)))/max(A,1e-6f);V p=o+d*k;
  float ky=d.y>0?(top-o.y)/d.y:d.y<0?(bot-o.y)/d.y:INF;
  if(ky<k){p=o+d*ky;
   float r=len(p.x,p.z);V c=d.y>0?hex(0x39322c):hex(0x3a3834);
   if(d.y<0)c*=.75f+.35f*fbm(2.2f*p.x,2.2f*p.z,3)-.4f*ss(soft+.02f,0,abs(frac(p.x*1.4f)-.5f)-.02f);
   float nl=abs(p.y)/length(p);
   return c*(GOLD*(FLAME_POWER*3.1f*nl/(.4f+dot(p,p)))+V(.012f,.024f,.036f))*ss(R+1,R-2.2f,r*.8f);
  }
  float a=(atan2f(p.z,p.x)/TAU+.5f+1.f/24)*12,y=p.y,sw=.028f+0*R;
  float e=soft*3+.01f;
  float bar=1-ss(sw,sw+e,abs(frac(a)-.5f)<.5f?min(frac(a),1-frac(a)):1.f);
  float hz=min({abs(y+1.15f),abs(y-.55f),abs(y-2.25f)});
  bar=max(bar,1-ss(.045f,.045f+e*2.5f,hz));
  bar=max(bar,ss(-1.15f,-1.15f-e,y));bar=max(bar,ss(2.3f,2.3f+e,y));
  V iron=hex(0x4a4640)*(.85f+.25f*fbm(3*a,2*y,3));
  V lit=iron*(GOLD*(FLAME_POWER*3.1f/(.4f+dot(p,p)))+V(.012f,.024f,.034f));
  // The pane carries a faint mirror image of the same flame.
  V view=night(d)*.85f;
  return mix(view,lit,bar);
 }
 V lobe(V o,V d,float k)const{V f=unit(-o);float c=sat(dot(d,f));return GOLD*(FLAME_POWER*k*(pow(c,260.f)*2.2f+pow(c,38.f)*.28f)/(.35f+.3f*dot(o,o)));}
 V flame(V o,V d,float far)const{
  V c=o-V(0,.03f,0);float b=dot(c,d),q=dot(c,c)-.052f,D=b*b-q;if(D<=0)return 0;D=sqrt(D);
  float a=max(0.f,-b-D),e=min(far,-b+D);if(e<=a)return 0;
  const int n=22;float h=(e-a)/n;V sum=0;
  for(int i=0;i<n;i++){V p=o+d*(a+(i+.5f)*h);
   float u=(p.y+.165f)/.35f;if(u<=0||u>=1)continue;
   float sway=u*u*(.019f*sin(2.3f*t)+.011f*sin(5.9f*t+1.f)),sz=u*u*.012f*sin(3.7f*t+2);
   float r=len(p.x-sway,p.z-sz),R=.064f*pow(u+.02f,.42f)*pow(1-u,.72f)*1.62f;
   float k=ss(R,R*.35f,r);if(k<=0)continue;
   V col=mix(V(1.f,.42f,.08f),V(1.f,.80f,.42f),ss(.15f,.95f,k));
   float blue=ss(.2f,.03f,u);col=mix(col,V(.10f,.22f,.62f)*.55f,blue);
   float dark=1-.62f*ss(.36f,.1f,u)*ss(R*.8f,0,r);
   sum+=col*(k*dark*(1-.35f*blue));
  }
  return sum*(h*76*FLAME_POWER);
 }
 // Closed form of inverse-square light scattered by thin air along the ray.
 V air(V o,V d,float far)const{float b=dot(o,d),h=sqrt(max(1e-4f,dot(o,o)-b*b)+.0045f);return GOLD*(.0095f*FLAME_POWER*(atanf((far+b)/h)-atanf(b/h))/h);}
 V shaft(V o,V d,float far)const{
  if(beam<=0)return 0;const float R=.97f;
  float A=d.y*d.y+d.z*d.z,B=o.y*d.y+o.z*d.z,C=o.y*o.y+o.z*o.z-R*R,D=B*B-A*C;if(D<=0)return 0;D=sqrt(D);
  float a=max(0.f,(-B-D)/A),e=min(far,(-B+D)/A);
  float kx=(1.2f-o.x)/(abs(d.x)<1e-5f?1e-5f:d.x);if(d.x>0)a=max(a,kx);else e=min(e,kx);
  if(e<=a)return 0;float s=0;const int n=10;
  for(int i=0;i<n;i++){V p=o+d*mix(a,e,(i+.5f)/n);float r=len(p.y,p.z);
   s+=ss(1.f,.75f,r)*(.78f+.42f*noise3(p*V(1.1f,3.1f,3.1f)-V(1.4f*t,0,0)));}
  return GOLD*(beam*s/n*min(e-a,3.f)*.34f*(.7f+.5f*sat(-d.x)));
 }
 V radiance(V o,V d)const{
  V sum=0,T=1;bool in=false;bool first=true;
  for(int b=0;b<11;b++){
   float k=INF;V N;int kind=glass(o,d,k,N);
   int m=0;float s=in?INF:march(o,d,min(k,14.f),m);
   if(s<k){kind=10+m;k=s;}
   if(!in){sum+=T*flame(o,d,k);if(first){sum+=air(o,d,min(k,9.f))+shaft(o,d,min(k,9.f));}}
   if(!kind){sum+=T*(env(o,d)+(first?V(0):lobe(o,d,1.f)));break;}
   V p=o+d*k;
   if(kind==2||kind>=10){
    if(kind>=10)N=normal(p);if(dot(N,d)>0)N=-N;
    V L=unit(-p);float nl=sat(dot(L,N)),i=FLAME_POWER*1.5f/(.03f+dot(p,p));
    V alb=kind==12?hex(0x34322f):kind==13?hex(0x181412):hex(0xb98a3c);
    V R=reflect(d,N);float gl=pow(sat(dot(R,L)),kind==12?14.f:46.f);
    V c=alb*(GOLD*(i*(nl*.32f+(kind==12?.12f:1.1f)*gl))+V(.026f,.03f,.034f));
    if(kind!=13&&kind!=12)c+=alb*env(p,R)*.75f;
    if(kind==13)c+=GOLD*.6f*ss(-.2f,-.165f,p.y);
    sum+=T*c;break;
   }
   bool enter=dot(d,N)<0;V n=enter?N:-N,r;
   if(!enter)T*=vecexp(V(-.42f,-.16f,-.24f)*k);
   float F=fresnel(-dot(d,n));
   if(!refract(d,n,enter?1/NG:NG,r)){d=reflect(d,n);o=p+d*3e-4f;continue;}
   if(enter||b<3){V R=reflect(d,n);sum+=T*(env(p,R)*1.6f+lobe(p,R,1.6f))*F;}
   T*=1-F;d=r;o=p+d*3e-4f;in=enter;first=false;
  }
  return sum;
 }
 // Explanatory rays. Segments are projected and drawn as thin additive light.
 void drawRays(vector<V>&px,const Cam&cam)const{
  if(rays<=0)return;
  auto seg=[&](V a,V b,float s0,float pw){
   // clip to the camera plane
   float za=dot(cam.n,a-cam.p),zb=dot(cam.n,b-cam.p);if(za<.15f&&zb<.15f)return;
   if(za<.15f)a=mix(b,a,(zb-.15f)/(zb-za));if(zb<.15f)b=mix(a,b,(za-.15f)/(za-zb));
   V A=cam.scan(a),B=cam.scan(b);float L=length(b-a);
   float wd=cam.w*.0021f,pad=wd*7;V D=B-A;D.z=0;float q=max(1e-4f,norm2(D));
   int y0=max(0.f,min(A.y,B.y)-pad),y1=min(cam.h-1.f,max(A.y,B.y)+pad);
   for(int y=y0;y<=y1;y++){
    float lo=min(A.x,B.x)-pad,hi=max(A.x,B.x)+pad;
    if(abs(D.y)>1){float u0=clip((y-pad-A.y)/D.y),u1=clip((y+pad-A.y)/D.y);lo=max(lo,min(A.x+u0*D.x,A.x+u1*D.x)-pad);hi=min(hi,max(A.x+u0*D.x,A.x+u1*D.x)+pad);}
    for(int x=max(0.f,lo);x<=min(cam.w-1.f,hi);x++){
     float u=sat(((x-A.x)*D.x+(y-A.y)*D.y)/q),e=len(x-A.x-D.x*u,y-A.y-D.y*u);if(e>pad)continue;
     float w=u*A.z/max(.01f,mix(B.z,A.z,u)),s=s0+L*w;        // perspective-correct length
     float pulse=.55f+.75f*pow(.5f+.5f*cos(TAU*(s*1.15f-t*1.1f)),6.f);
     float fade=ss(.12f,.34f,s)*ss(4.6f,2.2f,s);
     px[y*cam.w+x]+=GOLD*(rays*pw*pulse*fade*(gauss(e/wd)*1.05f+.13f*gauss(e/(wd*3.4f))));
    }}
  };
  bool lens=t>=20;
  // Meridian fans through each ring.
  for(int az=0;az<(lens?2:3);az++){
   float ph=lens?PI*az/2:PI*az/3+.26f,main=az==0?1.f:.3f;
   V U(0,cos(ph),sin(ph));
   if(lens){
    for(int i=0;i<RINGS;i++)for(int side=-1;side<=1;side+=2)for(int j=0;j<1;j++){
     float r=i?mix(ring[i].r0,ring[i].r1,(void(j),.5f)):.085f;
     V hitp(FOCUS,side*r*U.y,side*r*U.z);float L=length(hitp),k=locked(i);
     seg(V(0),hitp,0,main*.8f);
     V dir=unit(mix(unit(hitp),X,k));seg(hitp,hitp+dir*3.4f,L,main*(.55f+.65f*k));
    }
    if(az==0)for(int j=0;j<9;j++){float a=PI*(.36f+1.28f*j/8);seg(V(0),V(cos(a),sin(a),0)*3.2f,0,.3f);}
   }else for(int j=0;j<9;j++){float a=TAU*j/9+az*.23f;V dir=X*cos(a)+U*sin(a);seg(V(0),dir*4.6f,0,.9f);}
  }
 }
};

// ---------------------------------------------------------------- the sea
const V LAMP(-6.4f,12.f,-26.f);
const V REEF(-.9f,0,-7.6f);
struct Sea{
 float t;float power;V axis,boat;float yaw,heel;Cam*cam=nullptr;
 float cy,sy;
 Sea(float time):t(time){
  power=t>30?ss(32.2f,32.55f,t):0;
  // Boat: straight for the reef, then away once the rocks are lit.
  float s0=4,run;V a(2.05f,0,5.6f),dir=unit(REEF-a);
  if(t<20){run=.62f*(t-s0);boat=a+dir*run;yaw=atan2f(dir.z,dir.x);}
  else{
   boat=a+dir*3.4f;yaw=atan2f(dir.z,dir.x);
   int n=max(0.f,(t-35)*48);
   for(int i=0;i<n;i++){float q=35+i/48.f;yaw+=ss(37.9f,38.7f,q)*ss(41.6f,40.f,q)*1.02f/48;boat+=V(cos(yaw),0,sin(yaw))*(.78f/48);}
  }
  heel=t>30?.17f*ss(37.9f,39.f,t):0;
  boat.y=swell(boat.x,boat.z)+.03f;cy=cos(yaw);sy=sin(yaw);
  V aim;
  if(t<35)aim=V(12.f,7.6f,-17.f)+V(0,0,1.3f*(t-32.2f));
  else{V r=REEF+V(.3f,.9f,0);aim=mix(V(-11,0,-4),r,ss(35.f,36.5f,t));aim=mix(aim,mix(r,boat+V(0,.9f,0),.8f),ss(38.f,39.6f,t));}
  axis=unit(aim-LAMP);
 }
 float swell(float x,float z)const{return .13f*sin(.62f*x+.35f*z+1.1f*t)+.09f*sin(-.4f*x+.83f*z+1.45f*t)+.05f*sin(1.5f*x+1.1f*z-1.9f*t);}
 float ripple(float x,float z,float k)const{return swell(x,z)+k*(.07f*noise(1.7f*x+.5f*t,2.3f*z+.8f*t)+.032f*noise(4.1f*x-.9f*t,5.3f*z+1.1f*t)+.013f*noise(10.f*x+1.7f*t,12.f*z-1.2f*t));}
 static float rocks(V p){
  if(p.y>5||len(p.x-REEF.x,p.z-REEF.z)>7)return max(.8f,len(p.x-REEF.x,p.z-REEF.z)-6);
  V q=p-REEF;
  auto spike=[&](V c,float h,float r,float lean){V a=q-c;a.x-=lean*a.y;float y=sat(a.y/h);float d=len(a.x,a.z*1.15f)-r*(1-.82f*y);return max(d*.72f,a.y-h);};
  float d=spike(V(0,-.5f,0),3.1f,1.25f,.12f);
  d=smin(d,spike(V(-1.75f,-.5f,.5f),2.2f,1.0f,-.1f),.25f);
  d=smin(d,spike(V(1.55f,-.5f,-.3f),2.35f,.85f,.18f),.2f);
  d=smin(d,spike(V(.7f,-.5f,1.35f),1.25f,.8f,.05f),.2f);
  d=smin(d,spike(V(-2.9f,-.5f,-.4f),1.3f,.7f,-.2f),.2f);
  if(d<.6f){float n=fbm3(p*V(1.5f,1.1f,1.5f),4);d+=.24f*n-.1f*abs(noise3(p*V(3.7f,1.5f,3.7f)));}
  return d*.72f;
 }
 V local(V p)const{V q=p-boat;V r(q.x*cy+q.z*sy,q.y,-q.x*sy+q.z*cy);float a=heel+.045f*sin(1.3f*t),b=.05f*sin(1.7f*t+.6f);
  r=V(r.x,r.y*cos(a)-r.z*sin(a),r.y*sin(a)+r.z*cos(a));return V(r.x*cos(b)+r.y*sin(b),-r.x*sin(b)+r.y*cos(b),r.z);}
 float boatMap(V w,int&m)const{
  V p=local(w);float bd=length(p-V(0,1.1f,0));if(bd>2.4f)return bd-2.f;
  float sheer=.36f+.2f*sq(p.x/1.3f);
  float hull=ell(p-V(0,.34f,0),V(1.45f,.52f,.46f))*.9f,inn=ell(p-V(0,.4f,0),V(1.34f,.46f,.39f))*.9f;
  float h=max(max(hull,p.y-sheer),-inn);
  h=min(h,max(abs(p.x)-.06f,max(abs(p.y-.3f)-.02f,abs(p.z)-.36f)));
  float mast=min(capsule(p,V(.3f,.1f,0),V(.22f,2.15f,0),.026f),capsule(p,V(1.05f,.75f,.03f),V(-.62f,2.75f,.03f),.02f));
  // Lateen sail
  V a(1.02f,.8f,0),b(-.58f,2.7f,0),c(-.72f,.72f,0);float bil=.2f*ss(0,.7f,1-abs((p.y-1.4f)))*ss(1.1f,.1f,abs(p.x));
  auto side=[&](V u,V v){V d=v-u;return ((p.x-u.x)*d.y-(p.y-u.y)*d.x)/len(d.x,d.y);};
  float tri=max({-side(a,b),-side(b,c),-side(c,a)});float tr2=max({side(a,b),side(b,c),side(c,a)});tri=min(tri,tr2);
  float sail=max(tri,abs(p.z-.06f-bil)-.014f)*.8f;
  float man=min({capsule(p,V(-.86f,.45f,0),V(-.8f,.88f,0),.115f),length(p-V(-.77f,1.12f,0))-.095f,
    capsule(p,V(-.8f,.82f,.09f),V(-1.02f,.62f,.17f),.04f),capsule(p,V(-1.02f,.62f,.17f),V(-1.22f,.6f,.08f),.034f),
    capsule(p,V(-.84f,.42f,.06f),V(-.5f,.42f,.08f),.06f)});
  float till=capsule(p,V(-1.42f,.52f,0),V(-1.15f,.61f,.07f),.018f);
  float d=h;m=4;if(mast<d){d=mast;m=5;}if(till<d){d=till;m=5;}if(sail<d){d=sail;m=6;}if(man<d){d=man;m=7;}
  return d;
 }
 static float tower(V p,int&m){
  V q=p-V(LAMP.x,0,LAMP.z);float r=len(q.x,q.z);
  if(r>9)return m=8,(r-8)*.8f;
  float cliff=max(r-(5.6f-.55f*p.y+.9f*fbm3(p*.55f,4)),p.y-4.4f-.5f*noise(p.x*.8f,p.z*.8f))*.55f;
  if(p.y>14.6f)return m=9,p.y-14.2f;
  float body=max(r-mix(1.55f,.98f,sat((p.y-4)/6.6f)),max(p.y-10.5f,3.5f-p.y))*.95f;
  float gal=cylY(q,10.4f,10.72f,1.5f,.04f);
  float rail=len(r-1.42f,p.y-11.35f)-.03f;
  float a=atan2f(q.z,q.x);
  {float n=14,k=(floorf(a/TAU*n)+.5f)/n*TAU;rail=min(rail,capsule(q,V(1.42f*cos(k),10.7f,1.42f*sin(k)),V(1.42f*cos(k),11.35f,1.42f*sin(k)),.022f));}
  float low=cylY(q,10.7f,11.2f,.95f,.02f);
  float dome=max(ell(q-V(0,12.85f,0),V(1.02f,.85f,1.02f)),12.85f-p.y);
  float bars;{float n=8,k=(floorf(a/TAU*n)+.5f)/n*TAU;bars=capsule(q,V(.93f*cos(k),11.1f,.93f*sin(k)),V(.93f*cos(k),12.9f,.93f*sin(k)),.032f);}
  float tip=capsule(q,V(0,13.6f,0),V(0,14.2f,0),.04f);
  float d=cliff;m=8;if(body<d){d=body;m=9;}float ir=min({gal,rail,low,dome,bars,tip});if(ir<d){d=ir;m=10;}
  return d;
 }
 float map(V p,int&m)const{int a,b;float d=rocks(p);m=3;float e=boatMap(p,a);if(e<d){d=e;m=a;}e=tower(p,b);if(e<d){d=e;m=b;}return d;}
 float march(V o,V d,float far,int&m,float k=.02f,int n=110)const{
  for(int i=0;i<n&&k<far;i++){float h=map(o+d*k,m);if(h<.0011f*k+.0008f)return k;k+=h;}return INF;}
 V normal(V p,float e)const{int m;return unit(V(map(p+X*e,m)-map(p-X*e,m),map(p+Y*e,m)-map(p-Y*e,m),map(p+Z*e,m)-map(p-Z*e,m)));}
 float cone(V p)const{V d=p-LAMP;float l=dot(d,axis);if(l<.2f)return 0;float r=sqrt(max(0.f,dot(d,d)-l*l)),R=.42f+.074f*l;return (1-ss(.45f,1.05f,r/R))*ss(.2f,1.2f,l);}
 float open(V p)const{V d=LAMP-p;float far=length(d)-2.2f;d=unit(d);int m;float k=.12f,s=1;for(int i=0;i<34&&k<far;i++){V q=p+d*k;float h=min(rocks(q),boatMap(q,m));s=min(s,14*h/k+.0f);if(s<.02f)return 0;k+=max(h,.05f);if(q.y>5)break;}return sat(s);}
 // Direct gold light. Without the lens it is spread over the full sphere.
 V gold(V p,bool sh=true)const{V d=LAMP-p;float w=FLAME_POWER*1.6f/(1+dot(d,d)),c=power*cone(p);float b=c*3.4f/(1+dot(d,d)*.0006f);if(b<.003f)sh=false;return GOLD*(w+(b>0&&sh?b*open(p):b));}
 V sky(V d)const{
  float c=fbm(2.6f*d.x+.012f*t,8*d.y,5)*.8f;
  V s=mix(hex(0x2b4a60),hex(0x091422),ss(-.03f,.5f,d.y));
  V moon=unit(V(.33f,.42f,-1));float g=sat(dot(d,moon));
  s+=hex(0x56788c)*(.34f*pow(g,16.f)+.7f*pow(g,120.f))*(.7f+.55f*c);
  return s*(.72f+.36f*c);
 }
 V shade(V p,V d,int m,float k)const{
  V N=normal(p,.0015f*k+.001f);if(dot(N,d)>0)N=-N;
  V L=unit(LAMP-p);V moon=unit(V(.33f,.62f,-.7f));
  V alb=m==3?hex(0x4d4a48)*(.75f+.5f*fbm3(p*3.1f,3)):m==4?hex(0x5a4335):m==5?hex(0x4a3a2c):m==6?hex(0x8d8f8c):m==7?hex(0x20242a):m==8?hex(0x34383a):m==9?hex(0xa8aaa6):hex(0x26282b);
  float nl=dot(N,L);nl=m==6?.35f+.65f*abs(nl):sat(nl*.92f+.08f);
  V amb=V(.05f,.085f,.118f)*(.55f+.45f*N.y)+V(.10f,.155f,.19f)*sat(dot(N,moon))*(m==6?1.2f:1.f);
  V c=alb*(amb*(m==3?.7f:1.f)+gold(p+N*.03f,m!=6)*nl*1.5f);
  if(m==3){c+=alb*gold(p+N*.09f)*(4.2f*sat(dot(N,L)*.55f+.45f));float wet=ss(1.4f,.1f,p.y);V R=reflect(d,N);c*=1-.35f*wet;c+=gold(p+N*.03f)*(pow(sat(dot(R,L)),18.f)*(.35f+.5f*wet));c+=sky(R)*(.05f+.12f*wet)*fresnel(-dot(d,N))*3;}
  if(m==10&&p.y>10.7f&&p.y<13)c+=GOLD*(.05f+.5f*power)*alb*3;
  return c;
 }
 // Sample of the flame and lens as seen from outside the lantern.
 V source(V o,V d,float far)const{
  V c=LAMP-o;float D=length(c);if(D>far+2)return 0;float a=length(cross(d,c));
  float facing=pow(sat(dot(-d,axis)),10.f);
  V s=GOLD*(FLAME_POWER*(3.2f*gauss(a/.075f)+.16f/(1+sq(a/.3f))*ss(3.5f,0,a)));
  s+=GOLD*(power*(.5f+2.6f*facing)*(1.5f*gauss(a/.5f)+.22f/(1+sq(a/.8f))*ss(7.f,0,a)));
  return s;
 }
 V trace(V o,V d,float&depth)const{
  int m;float k=march(o,d,75,m),w=INF;
  if(d.y<-.002f){
   float q=max(0.f,(.35f-o.y)/d.y);
   if(q<90){for(int i=0;i<9;i++){V p=o+d*q;q+=(p.y-swell(p.x,p.z))/(-d.y+.16f);}w=q;}else w=q;
  }
  V c;
  if(k<w){depth=k;V p=o+d*k;c=shade(p,d,m,k);}
  else if(w<400){depth=w;V p=o+d*w;
   float det=1/(1+.0016f*w*w),e=.012f+.0028f*w;
   float h=ripple(p.x,p.z,det);V N=unit(V(h-ripple(p.x+e,p.z,det),e,h-ripple(p.x,p.z+e,det)));
   V R=reflect(d,N);if(R.y<.02f)R=unit(V(R.x,.02f,R.z));
   float F=.02f+.98f*pow(1-sat(-dot(d,N)),5.f);F=min(F,.75f);
   V ref=sky(R);int mm;
   if(w<45){float r=march(p+N*.03f,R,12,mm,.05f,38);if(r<INF)ref=shade(p+R*r,R,mm,r)*.8f;}
   V L=unit(LAMP-p);float a=sat(dot(R,L));V g=gold(p+V(0,.08f,0));
   c=hex(0x061420)*.9f+hex(0x123247)*(.24f*sat(h*2+.4f))+ref*F;
   V dl=LAMP-p;
   c+=GOLD*(pow(a,240.f)*.07f+pow(a,40.f)*.004f)*FLAME_POWER;
   c+=g*(.055f+pow(a,60.f)*1.1f+pow(a,9.f)*.07f);
   float rd=w<60?rocks(V(p.x,.05f,p.z)):9,n=fbm(2.1f*p.x+.3f*t,2.4f*p.z-.35f*t,4);
   float foam=ss(.62f+.16f*sin(1.4f*t+p.x),-.05f,rd+.42f*n)*ss(-.35f,.45f,noise(5.2f*p.x+.5f*t,6.1f*p.z)+n+.4f);
   V b=local(p);float wake=ss(-4.2f,-1.2f,b.x)*ss(-.9f,-1.4f,b.x)*gauss((abs(b.z)-.16f+.16f*(b.x+1.2f))/.13f)+gauss((ell(V(b.x,0,b.z),V(1.42f,1,.4f)))/.07f)*.7f;
   foam=sat(foam+.55f*wake*ss(-.5f,.5f,n+.25f))+.16f*ss(.2f,.29f,h)*ss(0,.5f,n);
   c=mix(c,hex(0xb9c7cc)*(V(.075f,.12f,.15f)+g*.62f),sat(foam)*.85f);
  }else{depth=400;c=sky(d);}
  float fog=1-expf(-.0088f*min(depth,140.f));
  c=mix(c,hex(0x2b475a)*.62f,fog*ss(.55f,-.02f,d.y)*.9f);
  return c;
 }
 float medium(V o,V d,float far)const{
  if(power<=0)return 0;
  V a=o-LAMP;float al=dot(a,axis),q=dot(d,axis),s2=max(1e-4f,1-q*q);
  float t0=(al*q-dot(a,d))/s2,l=max(0.f,al+t0*q),span=(.5f+.08f*(l+6))/max(.05f,sqrt(s2)-.08f);
  float x0=max(.05f,t0-span),x1=min({far,80.f,t0+span});if(x0>=x1)return 0;
  const int n=30;float h=(x1-x0)/n,s=0;
  for(int i=0;i<n;i++){V p=o+d*(x0+(i+.5f)*h);if(p.y<0)continue;float c=cone(p);if(c<.004f)continue;
   float l=dot(p-LAMP,axis);
   float dn=.74f+.42f*noise3(p*V(.5f,1.1f,.5f)+V(.35f*t,0,-.2f*t))+.16f*noise3(p*V(1.7f,2.9f,1.7f)+V(.6f*t,0,0));
   if(p.y<4.5f&&c>.05f){int m;V L=unit(LAMP-p);float k=.15f;for(int j=0;j<9;j++){float e=min(rocks(p+L*k),boatMap(p+L*k,m));if(e<.03f){c=0;break;}k+=max(e,.12f);}}
   s+=c*dn*h/(1+.0022f*l*l)*expf(-.012f*l);}
  return power*s*(.115f+.10f*pow(sat(-q),4.f));
 }
};

// ---------------------------------------------------------------- the edit
struct Print{int W,H,aa,threads;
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
 void frame(int fr,vector<unsigned char>&out)const{
  float t=fr/24.f;vector<V>px(W*H);Cam c;
  bool sea=(t>=4&&t<10)||(t>=32.5f&&t<41);
  if(sea){
   Sea s(t);
   if(t<10){float u=(t-4)/6;c.aim(W,H,V(1.3f-.5f*u,4.3f-.35f*u,17.2f-1.8f*u),V(-1.5f,3.9f,-9),33);}
   else if(t<35){float u=(t-32.5f)/2.5f;c.aim(W,H,V(-1.6f+.5f*u,7.6f+.4f*u,-7.6f+1.1f*u),V(-3.7f+.35f*u,10.4f,-26),38);}
   else{float u=ss(35,41,t);c.aim(W,H,V(.8f+.5f*u,4.6f-.3f*u,14.6f-.4f*u),V(-.95f+.75f*u,2.9f-.35f*u,-9),33);}
   vector<float>z(W*H);
   sample(px,&z,[&](float x,float y,float&k){V d=c.ray(x,y);V q=s.trace(c.p,d,k);return q+s.source(c.p,d,k);});
   if(s.power>0){const int S=4;int w=(W+S-1)/S+1,h=(H+S-1)/S+1;vector<float>g(w*h),gz(w*h);
    rows(h,[&](int y){for(int x=0;x<w;x++){int X0=min(W-1,x*S),Y0=min(H-1,y*S);gz[y*w+x]=z[Y0*W+X0];g[y*w+x]=s.medium(c.p,c.ray(X0+.5f,Y0+.5f),gz[y*w+x]);}});
    rows(H,[&](int y){for(int x=0;x<W;x++){int i=x/S,j=y/S;float u=float(x%S)/S,v=float(y%S)/S,zz=z[y*W+x];float*a=&g[j*w+i],*b=&gz[j*w+i];
     auto far=[&](float q){return abs(min(q,60.f)-min(zz,60.f))>1.2f;};
     float m=(far(b[0])||far(b[1])||far(b[w])||far(b[w+1]))?s.medium(c.p,c.ray(x+.5f,y+.5f),zz):mix(mix(a[0],a[1],u),mix(a[w],a[w+1],u),v);
     px[y*W+x]+=GOLD*m;}});}
  }else{
   Room r(t);
   auto open=[&](float u){c.aim(W,H,V(1.0f-.1f*u,.16f,2.05f-.22f*u),V(.02f,-.13f,0),34);};
   if(t<4){r.soft=.05f;open(t/4);}
   else if(t<20){float u=ss(10,16.5f,t),v=ss(17,20,t);float k=mix(3.1f,4.7f,u)-1.7f*v;c.aim(W,H,V(.62f*k,.16f*k,.79f*k),V(.12f,-.1f,0),36);r.soft=.03f;}
   else if(t<32.5f){float u=ss(20,31,t),v=ss(30.8f,32.5f,t);float a=.50f-.06f*u-.02f*v,k=4.85f-.3f*u;c.aim(W,H,V(.72f,.05f,0)+V(sin(a)*k,.62f-.2f*u,cos(a)*k),V(.86f,-.12f,0),35);}
   else{r.soft=.05f;float u=(t-41)/4;c.aim(W,H,V(-2.66f+.3f*ss(0,1,u),.10f,.13f-.05f*u),V(.02f,-.1f,.0f),37);r.beam=.3f;}
   sample(px,nullptr,[&](float x,float y,float&k){k=0;return r.radiance(c.p,c.ray(x,y));});
   r.drawRays(px,c);
  }
  finish(px,fr,out);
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
int main(int argc,char**argv){
 if(argc!=7){fprintf(stderr,"film WIDTH HEIGHT FIRST COUNT SUPERSAMPLE THREADS\n");return 2;}
#ifdef _WIN32
 _setmode(_fileno(stdout),_O_BINARY);
#endif
 initNoise();Print p{atoi(argv[1]),atoi(argv[2]),atoi(argv[5]),atoi(argv[6])};int f=atoi(argv[3]),n=atoi(argv[4]);
 vector<unsigned char>out(size_t(p.W)*p.H*3);
 for(int i=f;i<f+n;i++){p.frame(i,out);if(fwrite(out.data(),1,out.size(),stdout)!=out.size())return 1;}
 return fflush(stdout)!=0;
}
