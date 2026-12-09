// Group an inclusive inventory census by its shared stem. Every input row has one owner.
#include <algorithm>
#include <array>
#include <fstream>
#include <iostream>
#include <map>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>
using namespace std;

int main(int argc, char** argv) {
    if (argc < 4 || argc > 5) {
        cerr << "group SORTED_INVENTORY_FILE OUTPUT MAX_GROUP_SIZE [REQUIRED_LETTER]\n";
        return 2;
    }
    ifstream input(argv[1]); ofstream output(argv[2]);
    int cap = stoi(argv[3]);
    if (!input || !output || cap < 1) return 2;
    char required = argc == 5 ? argv[4][0] : '\0';
    constexpr string_view order = "esatirnoldugchmpbyfkwvxzjq";
    array<int, 26> rank{};
    for (int i = 0; i < int(order.size()); ++i) rank[order[i]-'a'] = i;
    map<string, vector<pair<char,int>>> families;
    string bag; int bound, count=0, trees=0;
    while(input >> bag >> bound) {
        if (required && bag.find(required) == string::npos) continue;
        int pick=-1;
        for(int i=0;i<int(bag.size());++i) {
            char a=bag[i];
            if (a==required || (i && bag[i-1]==a) || (i+1<int(bag.size()) && bag[i+1]==a)) continue;
            if (pick<0 || rank[a-'a']>rank[bag[pick]-'a']) pick=i;
        }
        char a='-';
        if (pick>=0) { a=bag[pick]; bag.erase(pick,1); }
        families[bag].push_back({a,bound});
        ++count;
    }
    for(auto& [stem, choices]:families) {
        sort(choices.begin(),choices.end(),[](auto x,auto y){return x.second!=y.second ? x.second>y.second : x.first<y.first;});
        for(int i=0;i<int(choices.size());i+=cap) {
            ++trees;
            output << stem;
            for(int j=i;j<min(i+cap,int(choices.size()));++j) output << ' ' << choices[j].first << ':' << choices[j].second;
            output << '\n';
        }
    }
    if(!output)return 1;
    cout << "families " << families.size() << " trees " << trees << " bags " << count << '\n';
}
