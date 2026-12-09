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
 ifstream f(argv[4]);string shape; cout<<"shape classes survivors named_alive named_all min max mean seconds\n";
 while(f>>shape){if(shape.size()!=n)return 3; auto now=chrono::steady_clock::now(); int size1=count(shape.begin(),shape.end(),'1'),size2=count(shape.begin(),shape.end(),'2'),size3=count(shape.begin(),shape.end(),'3');
 int pow3=1;for(int i=0;i<n;i++)pow3*=4;vector<unsigned char> good(2*pow3);
 auto dfs=[&](auto&& self,int p,int mask,int seq)->void{seq=seq*4+(shape[p]-'0');good[seq]=1;for(unsigned a=adj[p]&~mask;a;a&=a-1){int q=countr_zero(a);self(self,q,mask|1<<q,seq);}};for(int i=0;i<n;i++)dfs(dfs,i,1<<i,1);
 vector<int> left,right,third,counts,weights;vector<bool> canonical;for(int m=0;m<lim;m++) if(popcount(unsigned(m))==size1) {int rem=(lim-1)^m; for(int b=rem;b;b=(b-1)&rem) if(popcount(unsigned(b))==size2){int rem2=rem^b;for(int c=rem2;c;c=(c-1)&rem2)if(popcount(unsigned(c))==size3){int old=-1,weight=1;bool ok=true;int freq[4]{};for(int i=0;i<n;i++){int col=((m>>i)&1)+2*((b>>i)&1)+3*((c>>i)&1);if(i && bag[i-1]==bag[i] && old>col){ok=false;break;} if(!i || bag[i]!=bag[i-1])fill(freq,freq+4,0);int total=++freq[col];int at=1;while(i-at>=0 && bag[i-at]==bag[i])++at;weight=weight*at/total;old=col;}if(ok){left.push_back(m);right.push_back(b);third.push_back(c);weights.push_back(weight);}}}}

 counts.resize(left.size());vector<unsigned char> live(left.size());vector<int> lookup(lim);
 for(auto &w:words){fill(live.begin(),live.end(),0);for(auto &a:w.witnesses){int mult[12]{},start=1;for(int i=a.size()-1;i>=0;i--){mult[a[i]]=start;start*=4;}
 for(int mask=1;mask<lim;mask++)lookup[mask]=lookup[mask&(mask-1)]+mult[countr_zero(unsigned(mask))];
 for(int z=0;z<live.size();z++) live[z] |= good[start+lookup[left[z]]+2*lookup[right[z]]+3*lookup[third[z]]];}
 for(int z=0;z<live.size();z++) counts[z]+=w.pts*live[z];}
 int low=1e8,high=0,survive=0,classes=0,sdist=0;long long sum=0,total=0;for(int z=0;z<counts.size();z++){int v=counts[z];low=min(low,v);high=max(high,v);survive+=weights[z]*(v>=th);classes++;sdist+=v>=th;sum+=weights[z]*v;total+=weights[z];}
 cout<<shape<<' '<<classes<<' '<<sdist<<' '<<survive<<' '<<total<<' '<<low<<' '<<high<<' '<<(double)sum/total<<' '<<chrono::duration<double>(chrono::steady_clock::now()-now).count()<<endl;}
}
