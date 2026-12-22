// Starter scene. Replace it with your own story. Every film only has to define paint().
#include "kit.hpp"

const V GOLD(1.f,.56f,.17f);
const V LANTERN(0,.75f,0);

float map(V p,int&m){
 float ground=p.y+.04f*noise(p.x*2,p.z*2);
 float base=cylY(p,0,.12f,.42f,.03f),cap=cylY(p,1.35f,1.5f,.4f,.05f);
 float a=(floorf(atan2f(p.z,p.x)/TAU*6)+.5f)/6*TAU;
 float bars=capsule(p,V(.36f*cos(a),.1f,.36f*sin(a)),V(.36f*cos(a),1.4f,.36f*sin(a)),.025f);
 float ring=len(len(p.x,p.y-1.68f)-.18f,p.z)-.022f,d=min({base,cap,bars,ring});
 m=d<ground?2:1;return min(d,ground);
}
V normal(V p){int m;const float e=.0015f;return unit(V(map(p+X*e,m)-map(p-X*e,m),map(p+Y*e,m)-map(p-Y*e,m),map(p+Z*e,m)-map(p-Z*e,m)));}
float march(V o,V d,float far,int&m){float k=.02f;for(int i=0;i<140&&k<far;i++){float h=map(o+d*k,m);if(h<.0008f*(1+k))return k;k+=h*.9f;}return INF;}

V look(V o,V d,float t){
 int m;float k=march(o,d,30,m);
 V c=mix(hex(0x2b4a60),hex(0x07111d),ss(-.05f,.5f,d.y))*(.8f+.3f*fbm(3*d.x+.02f*t,8*d.y,4));
 if(k<INF){
  V p=o+d*k,N=normal(p),L=LANTERN-p;float r2=dot(L,L);L=unit(L);
  int q;float far=sqrt(r2)-.12f,lit=march(p+N*.01f,L,far,q)<far?0.f:1.f;          // the light throws real shadows
  V alb=m==1?hex(0x5a5f63)*(.8f+.4f*fbm(p.x*3,p.z*3,4)):hex(0x4a4037);
  V s=alb*(GOLD*(lit*sat(dot(N,L))*1.1f/(.08f+r2))+V(.035f,.06f,.085f)*(.6f+.4f*N.y));
  c=mix(s,c,ss(8.f,26.f,k));
 }
 V a=o-LANTERN;float b=dot(a,d),h=sqrt(max(1e-4f,dot(a,a)-b*b)+.004f);             // glow in the air
 c+=GOLD*(.022f*(atanf((min(k,20.f)+b)/h)-atanf(b/h))/h);
 if(-b<k)c+=GOLD*(3.f*gauss(h/.1f));
 return c;
}

void paint(const Kit&k,int,float t,vector<V>&px){
 Cam c;float a=.5f+.05f*t;                                                          // a slow orbit
 c.aim(k.W,k.H,V(4.2f*sin(a),1.5f,4.2f*cos(a)),V(0,.85f,0),34);
 k.sample(px,nullptr,[&](float x,float y,float&z){z=0;return look(c.p,c.ray(x,y),t);});
}
