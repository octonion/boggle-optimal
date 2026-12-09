// g++ -std=c++17 -O3 verify_dual.cpp -o verify_dual
// ./verify_dual WORDLIST [bag ...]   e.g. adeelprst abeelprst
// Enumerate each dihedral orbit of a three-by-three letter inventory.
// These experimental inventories have no Qu tile.
#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <string>
#include <tuple>
#include <vector>
using namespace std;

struct TrieNode {
    array<int, 26> child{};
    int word_id = -1;
};

int points(size_t letters) {
    if (letters <= 4) return 1;
    if (letters == 5) return 2;
    if (letters == 6) return 3;
    if (letters == 7) return 5;
    return 11;
}

bool adjacent(int i, int j) {
    return max(abs(i/3 - j/3), abs(i%3 - j%3)) == 1;
}

bool canonical(const string& b) {
    for (int transpose = 0; transpose < 2; ++transpose) {
        for (int flips = 0; flips < 4; ++flips) {
            for (int i = 0; i < 9; ++i) {
                int r = i/3, c = i%3;
                if (transpose) swap(r, c);
                if (flips & 1) r = 2-r;
                if (flips & 2) c = 2-c;
                char transformed = b[3*r+c];
                if (transformed < b[i]) return false;
                if (transformed > b[i]) break;
            }
        }
    }
    return true;
}

int main(int argc, char** argv) {
    if (argc < 2) return 1;
    ifstream input(argv[1]);
    if (!input) return 1;
    vector<string> dictionary;
    string word;
    while (input >> word) if (word.size() >= 3 && word.size() <= 9) dictionary.push_back(word);
    sort(dictionary.begin(),dictionary.end());
    dictionary.erase(unique(dictionary.begin(),dictionary.end()),dictionary.end());

    const string vowels = "aeiou";
    int edge[26][26]{};
    for (auto [a,b,w] : vector<tuple<char,char,int>>{
            {'p','r',6}, {'d','e',-3}, {'r','s',-11}, {'r','t',-3}}) {
        edge[a-'a'][b-'a'] = edge[b-'a'][a-'a'] = w;
    }
    array<vector<int>,9> neighbors;
    for(int i=0;i<9;++i) for(int j=0;j<9;++j) if(adjacent(i,j)) neighbors[i].push_back(j);

    vector<string> bags;
    for(int i=2;i<argc;++i) bags.emplace_back(argv[i]);
    if(bags.empty()) bags.push_back("adeelprst");
    cout << "bag orbits words optimum maxV maxC maxVp maxCm witnessVplus witnessCminus winner elapsed_s\n";
    for (string bag : bags) {
        auto start=chrono::steady_clock::now();
        if (bag.size()!=9 || bag.find('q')!=string::npos) return 2;
        sort(bag.begin(),bag.end());
        array<int,26> stock{};
        for(char c: bag) ++stock[c-'a'];
        vector<TrieNode> trie(1);
        vector<int> vpoints, cpoints;
        for (const auto& w : dictionary) {
            auto left=stock;
            bool valid=true;
            for(char c:w) if(--left[c-'a']<0) {valid=false;break;}
            if(!valid) continue;
            int t=0;
            for(char c:w) {
                int a=c-'a';
                if(!trie[t].child[a]) {
                    trie[t].child[a]=trie.size();
                    trie.emplace_back();
                }
                t=trie[t].child[a];
            }
            trie[t].word_id=vpoints.size();
            bool v=vowels.find(w[0])!=string::npos;
            vpoints.push_back(v ? points(w.size()) : 0);
            cpoints.push_back(v ? 0 : points(w.size()));
        }
        vector<int> seen(vpoints.size(),-1);
        int epoch=0;
        array<int,5> maxima{{-10000,-10000,-10000,-10000,-10000}};
        array<string,5> witness;
        string b=bag;
        do {
            if(!canonical(b))continue;
            ++epoch;
            int V=0,C=0,phi=0;
            auto visit=[&](auto&& self,int i,int node,unsigned used)->void{
                node = trie[node].child[b[i]-'a'];
                if(!node)return;
                int id=trie[node].word_id;
                if(id>=0 && seen[id]!=epoch){
                    seen[id]=epoch;V+=vpoints[id];C+=cpoints[id];
                }
                used |= 1U<<i;
                for(int j:neighbors[i]) if(!(used>>j&1U)) self(self,j,node,used);
            };
            for(int i=0;i<9;++i) {
                visit(visit,i,0,0);
                for(int j:neighbors[i]) if(i<j) phi+=edge[b[i]-'a'][b[j]-'a'];
            }
            array<int,5> vals{{V+C,V,C,V+phi,C-phi}};
            for(int i=0;i<5;++i) if(vals[i]>maxima[i]){maxima[i]=vals[i];witness[i]=b;}
        }while(next_permutation(b.begin(),b.end()));
        cout << bag << ' ' << epoch << ' ' << vpoints.size();
        for(int v:maxima)cout << ' ' << v;
        cout << ' ' << witness[3] << ' ' << witness[4] << ' ' << witness[0] << ' '
            << chrono::duration<double>(chrono::steady_clock::now()-start).count() << '\n';
    }
}
