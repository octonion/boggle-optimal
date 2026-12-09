#include <algorithm>
#include <bit>
#include <chrono>
#include <fstream>
#include <iostream>
#include <set>
#include <string>
#include <vector>
using namespace std;
struct Word {int pts; vector<vector<int>> witnesses;};
int main(int argc,char**argv){
 string bag=argv[2];int n=bag.size(),cols=n/3,lim=1<<n,th=stoi(argv[3]);vector<Word> words;string w;ifstream dict(argv[1]);
 while(dict>>w){if(w.size()<3)continue;string t;for(int i=0;i<w.size();i++){t+=w[i];if(w[i]=='q' && (++i==w.size() || w[i]!='u')){t.clear();break;}}if(t.empty()||t.size()>n)continue;
 vector<int> path;Word word{w.size()<5?1:w.size()==5?2:w.size()==6?3:w.size()==7?5:11,{}};
 auto gen=[&](auto&& self,int used)->void{int i=path.size();if(i==t.size()){word.witnesses.push_back(path);return;}for(int j=0;j<n;j++) if(bag[j]==t[i]&&!(used>>j&1)){path.push_back(j);self(self,used|1<<j);path.pop_back();}};gen(gen,0);if(!word.witnesses.empty())words.push_back(move(word)); }
 vector<int> adj(n);for(int p=0;p<n;p++)for(int q=0;q<n;q++) if(p!=q && max(abs(p/cols-q/cols),abs(p%cols-q%cols))<=1)adj[p]|=1<<q;
 vector<vector<unsigned short>> bits(lim); vector<int> offsets{0};for(auto &w:words)offsets.push_back(offsets.back()+w.witnesses.size());for(int m=0;m<lim;m++){if(popcount(unsigned(m))>n/2)continue;for(auto &w:words)for(auto &a:w.witnesses){int v=1;for(int i:a)v=2*v+((m>>i)&1);bits[m].push_back(v);}}
 vector<int> shapes;if(argc>4)for(int i=4;i<argc;i++)shapes.push_back(stoi(argv[i]));else for(int s=1;s<lim;s++){int k=popcount(unsigned(s));if(k>n/2)continue; bool ok=true;for(int i=0;i<4;i++)for(int tr=0;tr<1+(cols==3);tr++){int m=0;for(int p=0;p<n;p++){int r=p/cols,c=p%cols;if(tr)swap(r,c);if(i&1)r=2-r;if(i&2)c=cols-1-c;m|=((s>>p)&1)<<(r*cols+c);}if(m<s || (2*k==n && (m^(lim-1))<s))ok=false;}if(ok)shapes.push_back(s);}
 cout<<"shape size classes surviving_classes surviving_named total_named low high mean seconds\n";for(int s:shapes){int k=popcount(unsigned(s));if(k>n/2)return 2;auto now=chrono::steady_clock::now();vector<bool> good(2*lim);auto dfs=[&](auto&& self,int p,int mask,int seq)->void{seq=seq*2+((s>>p)&1);good[seq]=true;for(unsigned a=adj[p]&~mask;a;a&=a-1){int q=countr_zero(a);self(self,q,mask|1<<q,seq);}};for(int i=0;i<n;i++)dfs(dfs,i,1<<i,1);
 int survive=0,total=0,low=1e8,high=-1,distinct=0,sdist=0;long long sum=0;
 for(int m=0;m<lim;m++){if(popcount(unsigned(m))!=k)continue;int val=0;auto &a=bits[m];for(int j=0;j<words.size();j++){for(int h=offsets[j];h<offsets[j+1];h++)if(good[a[h]]){val+=words[j].pts;break;}}bool canon=true;for(int i=1;i<n;i++)if(bag[i]==bag[i-1]&& (m>>i&1)&&!(m>>(i-1)&1))canon=false;distinct+=canon;sdist+=canon&&val>=th;survive+=val>=th;total++;sum+=val;low=min(low,val);high=max(high,val);}
 cout<<s<<' '<<k<<' '<<distinct<<' '<<sdist<<' '<<survive<<' '<<total<<' '<<low<<' '<<high<<' '<<(double)sum/total<<' '<<chrono::duration<double>(chrono::steady_clock::now()-now).count()<<endl; }
}
