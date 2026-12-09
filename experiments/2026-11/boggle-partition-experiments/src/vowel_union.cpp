#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>
using namespace std;
using Clock = chrono::steady_clock;
struct T {
    int next[28] {}, weight{}, seen{};
};
struct Layer {
    vector<T> trie{1};
    int id = 0, total = 0;
    long long tested = 0, live = 0, represented = 0, passing = 0;
    int maxbound = 0;
};
int N, W, H, threshold, alpha[16], adj[16], epoch = 0;
vector<Layer> layers;
int lettertype(char a) {
    return string("aeiou").find(a) == string::npos ? 26 : 27;
}
void dfs(Layer &l, int pos, int used, int node) {
    auto&tr = l.trie;
    int child = tr[node].next[alpha[pos]];
    if (!child) {
        return;
    }
    auto &t = tr[child];
    if (t.weight && t.seen != epoch) {
        t.seen = epoch;
        l.total += t.weight;
    }
    int next = adj[pos] & ~(used |= 1 << pos);
    while (next) {
        int p = __builtin_ctz(next);
        next &= next - 1;
        dfs(l, p, used, child);
    }
}
string bag, order, prefix;
int factorial(int x) {
    int v = 1;
    for (int i = 2; i <= x; i++) {
        v *= i;
    }
    return v;
}
long long completions(Layer &l) {
    array<int, 28>fre{}, lo{}, hi{};
    for (int i = 0; i < N; i++) {
        fre[alpha[i]]++;
    }
    for (char a : bag) {
        (lettertype(a) == 26 ? lo : hi)[a - 'a']++;
    }
    auto v = 1LL * factorial(fre[26]) * factorial(fre[27]);
    for (int c = 0; c < 26; c++)
        if (order.substr(0, l.id).find(c + 'a') == string::npos) {
            v /= factorial(lo[c] + hi[c]);
        }
    return v;
}
void explore(int level) {
    auto&l = layers[level];
    l.tested++;
    long long n = 0;
    if (prefix.empty()) {
        n = completions(l);
    }
    l.represented += n;
    epoch++;
    l.total = 0;
    for (int i = 0; i < N; i++) {
        dfs(l, i, 0, 0);
    }
    int total = l.total;
    l.maxbound = max(l.maxbound, total);
    if (total <= threshold) {
        return;
    }
    l.live++;
    l.passing += n;
    if (level == order.size()) {
        threshold = total;
        return;
    }
    char a = order[level];
    int c = lettertype(a), cnt = count(bag.begin(), bag.end(), a);
    int fixed = 0, group = 0;
    for (int i = 0; i < N; i++)
        if (alpha[i] == c) {
            if (i < (int)prefix.size()) {
                if (prefix[i] == a) {
                    fixed |= 1 << i;
                }
            } else {
                group |= 1 << i;
            }
        }
    cnt -= __builtin_popcount((unsigned)fixed);
    auto descend = [&](int s) {
        for (int j = s; j; j &= j - 1) {
            alpha[__builtin_ctz(j)] = a - 'a';
        }
        explore(level + 1);
        for (int j = s; j; j &= j - 1) {
            alpha[__builtin_ctz(j)] = c;
        }
    };
    if (cnt == 0) {
        descend(fixed);
    } else if (cnt == 1)
        for (int j = group; j; j &= j - 1) {
            descend(fixed | (j & -j));
        } else
        for (int s = group; s; s = (s - 1)&group)
            if (__builtin_popcount((unsigned)s) == cnt) {
                descend(fixed | s);
            }
}
int main(int argc, char**argv) {
    if (argc < 6 || argc > 7) {
        cerr << "vowel_union DICTIONARY WIDTH INVENTORY THRESHOLD TYPE_ORDER [PREFIX]\n";
        return 2;
    }
    auto start = Clock::now();
    W = stoi(argv[2]);
    bag = argv[3];
    N = bag.size();
    H = N / W;
    threshold = stoi(argv[4]);
    order = argv[5];
    if (argc > 6) {
        prefix = argv[6];
    }
    vector<int>rem(26);
    for (char a : bag) {
        rem[a - 'a']++;
    }
    int v = 0;
    for (char a : bag) {
        v += lettertype(a) == 27;
    }
    layers.resize(order.size() + 1);
    for (int i = 0; i < (int)layers.size(); i++) {
        layers[i].id = i;
    }
    for (int i = 0; i < N; i++)
        for (int j = 0; j < N; j++)
            if (i != j && abs(i % W - j % W) <= 1 && abs(i / W - j / W) <= 1) {
                adj[i] |= 1 << j;
            }
    ifstream f(argv[1]);
    string s;
    while (f >> s) {
        if (s.size() < 3 || s.size() > N) {
            continue;
        }
        auto tmp = rem;
        bool ok = true;
        for (char a : s)
            if (--tmp[a - 'a'] < 0) {
                ok = false;
            }
        if (!ok) {
            continue;
        }
        int score = s.size() <= 4 ? 1 : s.size() == 5 ? 2 : s.size() == 6 ? 3 : s.size() == 7 ? 5 : 11;
        for (auto&l : layers) {
            auto&tr = l.trie;
            int n = 0;
            for (char a : s) {
                int c = order.substr(0, l.id).find(a) != string::npos ? a - 'a' : lettertype(a);
                if (!tr[n].next[c]) {
                    tr[n].next[c] = tr.size();
                    tr.emplace_back();
                }
                n = tr[n].next[c];
            }
            tr[n].weight += score;
        }
    }
    auto ready = Clock::now();
    for (int m = 0; m < 1 << N; m++)
        if (__builtin_popcount((unsigned)m) == v) {
            bool ok = true;
            for (int i = 0; i < N; i++) {
                alpha[i] = (m >> i & 1) + 26;
                if (i < prefix.size() && alpha[i] != lettertype(prefix[i])) {
                    ok = false;
                }
            }
            if (ok) {
                explore(0);
            }
        }
    for (auto&l : layers) {
        cout << l.id << " fixed_types=" << order.substr(0, l.id) << " tested=" << l.tested << " passed=" << l.live << " maxbound=" << l.maxbound << " boards_tested=" << l.represented << " boards_passed=" << l.passing << "\n";
    }
    cerr << "best_or_threshold=" << threshold << " build=" << chrono::duration<double>(ready - start).count() << " total=" << chrono::duration<double>(Clock::now() - start).count() << "\n";
}
