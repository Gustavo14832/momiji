#include <cstdio>
#include <cmath>
#include <vector>
#include <string>
#include <algorithm>
#include <cstdint>
using B=unsigned char;
constexpr int W=1920,H=1080,N=W*H,F=48;
uint32_t hash32(uint32_t n){n^=n>>16;n*=0x7feb352dU;n^=n>>15;n*=0x846ca68bU;return n^(n>>16);}
int main(int ac,char** av){
 if(ac!=3)return 2;
 std::string op=av[1];std::vector<B> a(N),b(N),prev(N),ref(N),uv(N/2,128);
 if(op=="gen"){
 int mode=std::stoi(av[2]);std::vector<B> tex(2048*1024);
 for(int y=0;y<1024;y++) for(int x=0;x<2048;x++){
 unsigned cell=hash32((x/5)+419u*(y/7));int leaf=((x%5)+(y%7)+(cell&7))%9;
 tex[y*2048+x]=55+((cell>>8)%60)+(leaf<3?75:0);
 }
 for(int t=0;t<F;t++){
 for(int y=0;y<H;y++){int wind=mode>=2?int(12*std::sin(t*.30+y*.032)):0;
 for(int x=0;x<W;x++){int u=x+(mode?5*t:0)+wind,v=y;
 int g=tex[((v&1023)*2048)+(u&2047)];
 if(y<H/3){g=175+y/18;
 int xx=(x+3*t)%67, yy=(y-4*t+800)%53;
 if(mode>=2 && xx+yy<7)g=65;}
 a[y*W+x]=g;}}
 if(mode==3 && t) for(int i=0;i<N;i++) b[i]=(3*a[i]+prev[i]+2)/4;
 else b=a;
 fwrite(b.data(),1,N,stdout);fwrite(uv.data(),1,uv.size(),stdout);prev=a;
 }
 }else{
 FILE* src=fopen("src.yuv","rb");FILE* rec=fopen(av[2],"rb");if(!src||!rec)return 3;
 double l1=0,edge=0;long long pixels=0, edges=0;
 for(int t=0;t<F;t++){if(fread(ref.data(),1,N,src)!=N || fread(b.data(),1,N,rec)!=N)return 4;
 fseek(src,N/2,SEEK_CUR);fseek(rec,N/2,SEEK_CUR);if(t<8)continue;
 for(int y=H/3;y<H;y++)for(int x=1;x<W;x++){int i=y*W+x;l1+=std::abs(int(ref[i])-b[i]);pixels++;
 int dx=int(ref[i])-ref[i-1];if(std::abs(dx)>=32){edge+=std::abs((int(b[i])-b[i-1])-dx);edges++;}}
 }
 printf("%.3f,%.3f\n",l1/pixels,edge/edges);
 }
}
