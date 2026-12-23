// Generator + grader for sudoku. Grades by the hardest technique a human needs.
#include <bits/stdc++.h>
using namespace std; typedef unsigned short u16;
static int U[27][9], uo[81][3]; static vector<int> P[81]; static bool S[81][81];
static mt19937 R;
#define pc __builtin_popcount
static void init(){for(int i=0;i<81;i++){int r=i/9,c=i%9,b=r/3*3+c/3;U[r][c]=i;U[9+c][r]=i;U[18+b][r%3*3+c%3]=i;uo[i][0]=r;uo[i][1]=9+c;uo[i][2]=18+b;}
 for(int i=0;i<81;i++)for(int j=0;j<81;j++)if(i!=j&&(uo[i][0]==uo[j][0]||uo[i][1]==uo[j][1]||uo[i][2]==uo[j][2]))S[i][j]=1,P[i].push_back(j);}
struct BT{u16 u[27];int g[81];int sol[81];int n,lim;bool rnd;
 void go(){int bi=-1,bc=10;u16 bm=0;for(int i=0;i<81;i++)if(!g[i]){u16 m=511&~(u[uo[i][0]]|u[uo[i][1]]|u[uo[i][2]]);int k=pc(m);if(k<bc){bc=k;bi=i;bm=m;if(k<2)break;}}
  if(bi<0){if(!n++)memcpy(sol,g,sizeof g);return;}
  int v[9],k=0;for(int d=0;d<9;d++)if(bm>>d&1)v[k++]=d;if(rnd)shuffle(v,v+k,R);
  for(int q=0;q<k&&n<lim;q++){u16 b=1<<v[q];g[bi]=v[q]+1;for(int t:uo[bi])u[t]|=b;go();g[bi]=0;for(int t:uo[bi])u[t]&=~b;}}
 int run(const int*p,int l,bool r=0){memset(u,0,sizeof u);memcpy(g,p,sizeof g);n=0;lim=l;rnd=r;for(int i=0;i<81;i++)if(g[i])for(int t:uo[i])u[t]|=1<<(g[i]-1);go();return n;}};
struct G{int g[81];u16 c[81];int left;const int*sol;
 void put(int i,int d){if(sol[i]!=d+1){puts("UNSOUND put");exit(1);}g[i]=d+1;c[i]=0;left--;for(int j:P[i])c[j]&=~(1<<d);}
 bool el(int i,u16 m){m&=c[i];if(!m)return 0;if(m>>(sol[i]-1)&1){puts("UNSOUND elim");exit(1);}c[i]&=~m;return 1;}
 void load(const int*p,const int*s){sol=s;left=81;memset(g,0,sizeof g);for(int i=0;i<81;i++)c[i]=511;for(int i=0;i<81;i++)if(p[i])put(i,p[i]-1);}
 bool hid(int a,int b){for(int u=a;u<b;u++)for(int d=0;d<9;d++){int k=0,x=0;for(int i:U[u])if(c[i]>>d&1)k++,x=i;if(k==1){put(x,d);return 1;}}return 0;}
 bool nak(){for(int i=0;i<81;i++)if(pc(c[i])==1){put(i,__builtin_ctz(c[i]));return 1;}return 0;}
 bool locked(){bool h=0;for(int a=0;a<27;a++)for(int b=0;b<27;b++){if((a<18)==(b<18))continue;for(int d=0;d<9;d++){int in=0,out=0;for(int i:U[a])if(c[i]>>d&1){if(uo[i][0]==b||uo[i][1]==b||uo[i][2]==b)in++;else out++;}
   if(in>1&&!out)for(int i:U[b])if(uo[i][0]!=a&&uo[i][1]!=a&&uo[i][2]!=a)h|=el(i,1<<d);if(h)return 1;}}return 0;}
 bool nset(int n){for(auto&u:U)for(int m=1;m<512;m++)if(pc(m)==n){u16 o=0;bool ok=1;for(int k=0;k<9;k++)if(m>>k&1){if(!c[u[k]])ok=0;o|=c[u[k]];}if(!ok||pc(o)!=n)continue;bool h=0;for(int k=0;k<9;k++)if(!(m>>k&1))h|=el(u[k],o);if(h)return 1;}return 0;}
 bool hset(int n){for(auto&u:U){u16 pos[9]={0};for(int d=0;d<9;d++)for(int k=0;k<9;k++)if(c[u[k]]>>d&1)pos[d]|=1<<k;for(int m=1;m<512;m++)if(pc(m)==n){u16 o=0;bool ok=1;for(int d=0;d<9;d++)if(m>>d&1){if(!pos[d])ok=0;o|=pos[d];}if(!ok||pc(o)!=n)continue;bool h=0;for(int k=0;k<9;k++)if(o>>k&1)h|=el(u[k],511&~m);if(h)return 1;}}return 0;}
 bool fish(int n){for(int d=0;d<9;d++)for(int o=0;o<2;o++){u16 l[9]={0};for(int a=0;a<9;a++)for(int b=0;b<9;b++)if(c[o?b*9+a:a*9+b]>>d&1)l[a]|=1<<b;
  for(int m=1;m<512;m++)if(pc(m)==n){u16 q=0;bool ok=1;for(int a=0;a<9;a++)if(m>>a&1){if(pc(l[a])<2)ok=0;q|=l[a];}if(!ok||pc(q)!=n)continue;bool h=0;for(int a=0;a<9;a++)if(!(m>>a&1))for(int b=0;b<9;b++)if(q>>b&1)h|=el(o?b*9+a:a*9+b,1<<d);if(h)return 1;}}return 0;}
 bool wing(bool xyz){for(int p=0;p<81;p++)if(pc(c[p])==(xyz?3:2))for(int a:P[p])if(pc(c[a])==2)for(int b:P[p])if(b>a&&pc(c[b])==2&&c[a]!=c[b]){u16 z=c[a]&c[b];if(pc(z)!=1)continue;u16 all=c[a]|c[b];if(xyz?c[p]!=all:c[p]!=(all&~z))continue;bool h=0;for(int i=0;i<81;i++)if(S[i][a]&&S[i][b]&&(!xyz||S[i][p]))h|=el(i,z);if(h)return 1;}return 0;}
 bool color(){for(int d=0;d<9;d++){vector<int>ad[81];for(auto&u:U){int k=0,x[9];for(int i:u)if(c[i]>>d&1)x[k++]=i;if(k==2)ad[x[0]].push_back(x[1]),ad[x[1]].push_back(x[0]);}
   int col[81]={0};for(int s=0;s<81;s++)if(!col[s]&&ad[s].size()){vector<int>q{s};col[s]=1;for(size_t h=0;h<q.size();h++)for(int j:ad[q[h]])if(!col[j])col[j]=3-col[q[h]],q.push_back(j);
    bool h=0;for(int k=1;k<3;k++){bool bad=0;for(int a:q)for(int b:q)if(col[a]==k&&col[b]==k&&S[a][b])bad=1;if(bad){for(int a:q)if(col[a]==k)h|=el(a,1<<d);if(h)return 1;}}
    for(int i=0;i<81;i++)if((c[i]>>d&1)&&!col[i]){bool x=0,y=0;for(int a:q)if(S[i][a])(col[a]==1?x:y)=1;if(x&&y)h|=el(i,1<<d);}if(h)return 1;for(int a:q)col[a]=3;}}return 0;}
 // tier 1 box-hidden single, 2 line-hidden/naked single, 3 locked+pairs, 4 triples/x-wing/xy-wing, 5 swordfish/xyz/colouring/quads, 6 more
 int grade(int&score){int t=1;score=0;while(left){
  if(hid(18,27)){score+=1;continue;} if(hid(0,18)||nak()){t=max(t,2);score+=2;continue;}
  if(locked()||nset(2)||hset(2)){t=max(t,3);score+=12;continue;}
  if(nset(3)||hset(3)||fish(2)||wing(0)){t=max(t,4);score+=40;continue;}
  if(fish(3)||wing(1)||color()||nset(4)||hset(4)){t=max(t,5);score+=90;continue;}
  score+=300+left*5;return 6;}return t;}};
int main(int ac,char**av){init();BT b;G g;int s[81],p[81];
 if(ac>1&&!strcmp(av[1],"grade")){char l[200];while(scanf("%199s",l)==1){for(int i=0;i<81;i++)p[i]=l[i]-'0';int n=b.run(p,2);memcpy(s,b.sol,sizeof s);g.load(p,s);int sc,t=g.grade(sc);printf("%d %d %d\n",t,sc,n);}return 0;}
 R.seed(atoi(av[1]));int need=atoi(av[2]);int lo[7]={0,38,32,28,26,0,0},hi[7]={0,43,36,31,30,31,28};int have[7]={0};
 int z[81]={0};long tries=0;
 while(1){int want=0;for(int t=1;t<7;t++)if(have[t]<need){want=t;break;}if(!want)break;
  tries++;b.run(z,1,1);memcpy(s,b.sol,sizeof s);memcpy(p,s,sizeof p);int o[81];iota(o,o+81,0);shuffle(o,o+81,R);
  int target=lo[want]?lo[want]+R()%(hi[want]-lo[want]+1):0,k=81;
  for(int i:o){if(k<=target)break;int v=p[i];p[i]=0;bool ok=0;{b.run(p,2);ok=b.n==1;}if(ok)k--;else p[i]=v;}
  int sc;g.load(p,s);int t=g.grade(sc);if(have[t]>=need||k>hi[t]||k<lo[t])continue;
  have[t]++;printf("%d %d %d ",t,sc,k);for(int i=0;i<81;i++)putchar('0'+p[i]);putchar(' ');for(int i=0;i<81;i++)putchar('0'+s[i]);puts("");}
 fprintf(stderr,"tries %ld\n",tries);}
