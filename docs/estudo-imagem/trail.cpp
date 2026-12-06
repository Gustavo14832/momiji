#include <vector>
#include <cstdio>
#include <cstdlib>
#include <cmath>
constexpr int w=1920,h=1080,n=w*h;
int main(int ac,char** av){
 if(ac!=4)return 1;
 FILE *a=fopen(av[1],"rb"),*b=fopen(av[2],"rb"),*c=fopen(av[3],"rb");
 if(!a||!b||!c)return 2;
 std::vector<unsigned char> old(n),truth(n),input(n),out(n);
 long long count=0;double before=0,after=0;
 for(int t=0;t<48;t++){
 if(fread(truth.data(),1,n,a)!=n||fread(input.data(),1,n,b)!=n||fread(out.data(),1,n,c)!=n)return 3;
 fseek(a,n/2,SEEK_CUR);fseek(b,n/2,SEEK_CUR);fseek(c,n/2,SEEK_CUR);
 if(t>=8)for(int i=0;i<n/3;i++)if(old[i]==65 && truth[i]>160){
 before+=std::abs(int(truth[i])-input[i]);after+=std::abs(int(truth[i])-out[i]);count++;}
 old.swap(truth);
 }
 if(!count)return 4;
 printf("pixels,%lld\nerro_rastro_origem,%.3f\nerro_rastro_reconstruido,%.3f\n",count,before/count,after/count);
}
