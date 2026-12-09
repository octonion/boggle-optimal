// Independent exhaustive ordinary trie solver for the designated Q-free 3x3 bag.
#include <algorithm>
#include <array>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>
using namespace std;
struct Node { array<int,26> next{}; int part=0, weight=0, seen=-1; };
vector<Node> trie(1);
string board="adeelprst";
array<int,9> neighbors{};
int score[2]{},epoch=0;
void dfs(int i,int used,int root){
    int k=trie[root].next[board[i]-'a']; if(!k)return;
    auto &t=trie[k];if(t.weight&&t.seen!=epoch){t.seen=epoch;score[t.part]+=t.weight;}
    int possible=neighbors[i]&~(used|=1<<i);
    while(possible){int j=__builtin_ctz((unsigned)possible);possible&=possible-1;dfs(j,used,k);}
}
int main(int argc,char**argv){
    if(argc!=2)return 2;ifstream dict(argv[1]);string w;
    while(dict>>w){string sorted=w;sort(sorted.begin(),sorted.end());if(w.size()<3||!includes(board.begin(),board.end(),sorted.begin(),sorted.end()))continue;
        int k=0,parity=0;bool previous=false;
        for(char c:w){bool current=string("del").find(c)!=string::npos;parity^=previous&&current;previous=current;
            int &next=trie[k].next[c-'a'];if(!next){next=trie.size();k=next;trie.emplace_back();}else k=next;
        }
        trie[k].part=parity;trie[k].weight=w.size()<=4?1:w.size()==5?2:w.size()==6?3:w.size()==7?5:11;
    }
    for(int i=0;i<9;i++)for(int j=0;j<9;j++)if(i!=j && abs(i/3-j/3)<=1 && abs(i%3-j%3)<=1)neighbors[i]|=1<<j;
    int best[3]={},count[3]={};string winner[3];long long checksum=0;
    do{epoch++;score[0]=score[1]=0;for(int i=0;i<9;i++)dfs(i,0,0);
        int s[]={score[0],score[1],score[0]+score[1]};checksum+=s[2];
        for(int j=0;j<3;j++){if(s[j]>best[j]){best[j]=s[j];count[j]=0;winner[j]=board;}if(s[j]==best[j])++count[j];}
    }while(next_permutation(board.begin(),board.end()));
    cout<<"boards "<<epoch<<" checksum "<<checksum<<"\n";
    for(int j=0;j<3;j++)cout<<j<<" score "<<best[j]<<" maximizing_oriented_boards "<<count[j]<<" first "<<winner[j]<<"\n";
}
