#ifndef MODE
#define MODE 0
#endif
#ifndef CHUNK
#define CHUNK 4
#endif
#include <ctime>
#include <cstdint>
#include <cstdlib>
#include <stdexcept>
#include <map>
#include <array>
#include <algorithm>
#include <bit>
#include <chrono>
#include <fstream>
#include <iostream>
#include <set>
#include <string>
#include <vector>
using namespace std;
struct Word {
    int pts;
    vector<vector<int>> witnesses;
};
using U = uint64_t;

// A bit in a lane mask represents one full within-column ordering.
struct Prefix {
    array<int, 26> child{};
    int word = -1;
    int options = 0;
};
template<int C, int R = 3> struct ColumnVerifier {
    static constexpr int N = R * C, L = R == 4 ? 6912 : (C == 3 ? 108 : 648), B = (L + 63) / 64;
    using Lane = array<U, B>;
    const string &bag;
    const vector<Word> &words;
    vector<Prefix> trie{{}};
    vector<Lane> found;
    inline static Lane edge[N][N] {};
    inline static vector<array<int, N>> pos;
    int neighbors[N] {};
    inline static array<array<array<uint16_t, 8>, 256>, 12> table{};
    int best = 0;
    set<string> hits;
    int classes = 0;
    ColumnVerifier(const string &b, const vector<Word> &w): bag(b), words(w), found(w.size()) {
        for (int k = 0; k < w.size(); k++) {
            int node = 0;
            for (int j : w[k].witnesses[0]) {
                int c = b[j] - 'a';
                int &dest = trie[node].child[c];
                if (!dest) {
                    int fresh = trie.size();
                    dest = fresh;
                    trie.push_back(Prefix{});
                    node = fresh;
                } else {
                    node = dest;
                }
            }
            trie[node].word = k;
        }
        for (auto &nd : trie)
            for (int i = 0; i < N; i++)
                if (nd.child[b[i] - 'a']) {
                    nd.options |= 1 << i;
                }
        if (!pos.empty()) {
            return;
        }
        // The two reflected vertical orders always score equally. Keep one representative.
        vector<array<int, R>> perms;
        array<int, R> a{};
        for (int i = 0; i < R; i++) {
            a[i] = i;
        }
        do {
            perms.push_back(a);
        } while (next_permutation(a.begin(), a.end()));
        array<array<int, R>, C> colPerm;
        auto enumerate = [&](auto &&self, int col) -> void {
            if (col < C) {
                for (auto &perm : perms) {
                    if (col == 0 && perm[0] > perm.back()) {
                        continue;
                    }
                    colPerm[col] = perm;
                    self(self, col + 1);
                }
                return;
            }
            int lane = pos.size();
            array<int, N> p{};
            for (int i = 0; i < N; i++) {
                p[i] = C * colPerm[i / R][i % R] + i / R;
            }
            pos.push_back(p);
            for (int i = 0; i < N; i++)
                for (int j = 0; j < N; j++)
                    if (i != j && abs(i / R - j / R) <= 1 && abs(p[i] / C - p[j] / C) <= 1) {
                        edge[i][j][lane / 64] |= U(1) << (lane % 64);
                    }
        };
        enumerate(enumerate, 0);
        for (int z : {
                    1, 2, 3, 5, 11
                })
            for (int mask = 0; mask < 256; mask++)
                for (int bit = 0; bit < 8; bit++) {
                    table[z][mask][bit] = (mask >> bit & 1) ? z : 0;
                }
    }
    void run(const array<int, N> &region, int threshold) {
        int ordinal[C] {}, slot[N];
        for (int i = 0; i < N; i++) {
            int c = region[i];
            slot[i] = R * c + ordinal[c]++;
        }
        // Score all remaining permutations together. OR at terminals counts each word once.
        classes++;
        fill(found.begin(), found.end(), Lane{});
        for (int i = 0; i < N; i++) {
            neighbors[i] = 0;
            for (int j = 0; j < N; j++)
                if (i != j && abs(region[i] - region[j]) <= 1) {
                    neighbors[i] |= 1 << j;
                }
        }
        Lane all;
        all.fill(~U(0));
        if constexpr(L % 64) {
            all.back() = (U(1) << (L % 64)) - 1;
        }
        auto visit = [&](auto &&self, int node, int last, int used, const Lane & valid) -> void {

            int w = trie[node].word;
            if (w >= 0)
                for (int k = 0; k < B; k++) {
                    found[w][k] |= valid[k];
                }
            for (unsigned opts = trie[node].options & neighbors[last] & ~used; opts; opts &= opts - 1) {
                int j = countr_zero(opts);
                auto &e = edge[slot[last]][slot[j]];
                Lane next;
                U any = 0;
                for (int k = 0; k < B; k++) {
                    any |= next[k] = valid[k] & e[k];
                }
                if (any) {
                    self(self, trie[node].child[bag[j] - 'a'], j, used | 1 << j, next);
                }
            }
        };
        for (int i = 0; i < N; i++)
            if (trie[0].child[bag[i] - 'a']) {
                visit(visit, trie[0].child[bag[i] - 'a'], i, 1 << i, all);
            }
        alignas(16) uint16_t scores[B * 64] {};
        for (int w = 0; w < words.size(); w++) {
            auto &tab = table[words[w].pts];
            for (int k = 0; k < B; k++) {
                U v = found[w][k];
                if (!v) {
                    continue;
                }
                for (int byte = 0; byte < 8; byte++, v >>= 8) {
                    auto &add = tab[v & 255];
                    for (int j = 0; j < 8; j++) {
                        scores[k * 64 + 8 * byte + j] += add[j];
                    }
                }
            }
        }
        for (int l = 0; l < L; l++) {
            best = max(best, int(scores[l]));
            if (scores[l] >= threshold) {
                string board(N, ' ');
                for (int j = 0; j < N; j++) {
                    board[pos[l][slot[j]]] = bag[j];
                }
                if constexpr(R == 4) {
                    string t = board;
                    for (int r = 0; r < 4; r++)
                        for (int c = 0; c < 3; c++) {
                            t[c * 4 + r] = board[r * 3 + c];
                        }
                    board = t;
                }
                hits.insert(board);
            }
        }
    }
};

map<string, vector<pair<string, int>>> dict;
struct Stats {
    long long nodes = 0, terminal = 0, passed = 0, exact = 0, hits = 0;
};
template<int C, int R = 3> Stats solve(string input, int th, int expected, bool maximize) {
    constexpr int N = C * R;
    string bag = input;
    const string priority = "esatirnoldugchmpbyfkwvxzjq";
    sort(bag.begin(), bag.end(), [&](char a, char b) {
        return priority.find(a) < priority.find(b);
    });
// Generate subinventories and all named-tile witnesses of every feasible word.
    vector<string> keys = {""};
    for (int i = 0; i < N;) {
        int j = i + 1;
        while (j < N && input[i] == input[j]) {
            ++j;
        }
        int prev = keys.size();
        for (int h = 1; h <= j - i; h++)
            for (int z = 0; z < prev; z++) {
                keys.push_back(keys[z] + string(h, input[i]));
            }
        i = j;
    }
    vector<Word> words;
    int total = 0;
    for (auto &key : keys) {
        auto it = dict.find(key);
        if (it == dict.end()) {
            continue;
        }
        for (auto &[t, point] : it->second) {
            total += point;
            vector<int> path;
            Word word{point, {}};
            auto gen = [&](auto &&self, int used) -> void {
                int i = path.size();
                if (i == t.size()) {
                    word.witnesses.push_back(path);
                    return;
                }
                for (int j = 0; j < N; j++)
                    if (bag[j] == t[i] && !(used >> j & 1)) {
                        path.push_back(j);
                        self(self, used | 1 << j);
                        path.pop_back();
                    }
            };
            gen(gen, 0);
            if (!word.witnesses.empty()) {
                words.push_back(move(word));
            }
        }
    }
    if (total > 65535) {
        throw runtime_error("inventory exceeds score-lane width");
    }
    if (total != expected) {
        throw runtime_error("dictionary mismatch");
    }
// Each 64-bit block packs words with a common point value and witness count.
    struct Group {
        int off, k, len, weight;
    };
    map<pair<int, int>, vector<int>> buckets;
    for (int w = 0; w < words.size(); w++)
        buckets[ {words[w].pts, (int)words[w].witnesses.size()}].push_back(w);
    vector<Group> groups;
    int K = 0;
    for (auto &[key, ws] : buckets)
        for (int z = 0; z < ws.size(); z += 64) {
            groups.push_back({K, key.second, min(64, (int)ws.size() - z), key.first});
            K += key.second;
        }
    vector<vector<U>> edges(N * N, vector<U>(K));
    vector<vector<U>> impossible(N * N, vector<U>(K)), future_mid(N * N, vector<U>(K));
    vector<vector<U>> stk(N + 1, vector<U>(K));
    int block = 0;
    for (auto &[key, ws] : buckets)
        for (int z = 0; z < ws.size(); z += 64) {
            auto &g = groups[block++];
            for (int j = 0; j < g.len; j++)
                for (int h = 0; h < g.k; h++) {
                    auto &path = words[ws[z + j]].witnesses[h];
                    int off = g.off + h;
                    U bit = U(1) << j;
                    stk[0][off] |= bit;
                    for (int i = 1; i < path.size(); i++) {
                        int a = path[i], b = path[i - 1];
                        edges[N * max(a, b) + min(a, b)][off] |= bit;
                        if constexpr (MODE >= 1) {
                            if (i >= 2) {
                                int earlier=path[i-2], newer=max(a,earlier),other=min(a,earlier);
                                impossible[N*newer+other][off] |= bit;
                                if (b > newer) future_mid[N*newer + other][off] |= bit;
                            }
                        }
                    }
                }
        }
// Table entry (tile, mask) removes witnesses requiring an edge to any tile in mask.
    vector<vector<U>> masks(N);
    for (int d = 0; d < N; d++) {
        auto &v = masks[d];
        v.resize((1 << d)*K);
        for (int m = 1; m < (1 << d); m++)
            for (int k = 0; k < K; k++) {
                v[m * K + k] = v[(m & (m - 1)) * K + k] | edges[N * d + countr_zero(unsigned(m))][k];
            }
    }
    struct ChunkMasks {
        int bits, words;
        vector<U> data;
        ChunkMasks(int tile, int K, const vector<vector<U>> &edges) : bits(tile), words(K) {
            for (int start=0; start<bits; start+=CHUNK) {
                int n=1<<min(CHUNK,bits-start), off=data.size();
                data.resize(off+n*K);
                for (int m=1; m<n; ++m) {
                    auto &edge=edges[N*tile+start+countr_zero(unsigned(m))];
                    for (int k=0;k<K;k++)data[off+m*K+k]=data[off+(m&(m-1))*K+k] | edge[k];
                }
            }
        }
        void kill(vector<U>&dst,int previous) const {
            int off=0;
            for(int start=0; previous; start+=CHUNK,previous>>=CHUNK) {
                int m=previous&((1<<CHUNK)-1);
                if (m) for (int k=0;k<words;k++)dst[k]&=~data[off+m*words+k];
                off+=words*(1<<min(CHUNK,bits-start));
            }
        }
    };
    vector<ChunkMasks> distance, vacated;
    for (int d=0;d<N;d++) {
        if constexpr(MODE>=1)distance.emplace_back(d,K,impossible);
        if constexpr(MODE>=2)vacated.emplace_back(d,K,future_mid);
    }
    array<int, C> colmask{}, sizes{};
    array<int, N> reg{};
    ColumnVerifier<C, R> verifier(bag, words);
    long long nodes = 0, full = 0, passed = 0;
    auto dfs = [&](auto &&self, int d, bool tied) -> void {
        for (int c = 0; c < C; c++) {
            if (sizes[c] == R || (d > 0 && bag[d - 1] == bag[d] && c < reg[d - 1])) {
                continue;
            }
            reg[d] = c;
            bool child_tie = tied;
// Equal letters have sorted column assignments, including after reflection.
            if (tied && (d + 1 == N || bag[d] != bag[d + 1])) {
                int start = d;
                while (start > 0 && bag[start - 1] == bag[d]) {
                    --start;
                }
                int k = start;
                while (k <= d && reg[k] == C - 1 - reg[d + start - k]) {
                    ++k;
                }
                if (k <= d) {
                    if (reg[k] > C - 1 - reg[d + start - k]) {
                        continue;
                    }
                    child_tie = false;
                }
            }
// Adjacent tiles can differ by at most one column.
            int far = 0;
            for (int b = 0; b < C; b++)
                if (abs(b - c) > 1) {
                    far |= colmask[b];
                }
            ++nodes;
            auto &src = stk[d], &dst = stk[d + 1];
            const U *kill = K ? &masks[d][K * far] : nullptr;
            for (int k = 0; k < K; k++) {
                dst[k] = src[k] & ~kill[k];
            }
            if constexpr (MODE>=1) {
                if constexpr (C==4) {
                    if(c==0 || c==3) distance[d].kill(dst,colmask[3-c]);
                }
            }
            if constexpr (MODE>=2) {
                if(c>=2 && sizes[c-1]==R) vacated[d].kill(dst,colmask[c-2]);
                if(c+2<C && sizes[c+1]==R) vacated[d].kill(dst,colmask[c+2]);
            }
            int val = 0;
            for (auto &g : groups) {
                U v = dst[g.off];
                for (int i = 1; i < g.k; i++) {
                    v |= dst[g.off + i];
                }
                val += g.weight * popcount(v);
            }
            if (d == N - 1) {
                ++full;
            }
            if (val < (maximize ? verifier.best + 1 : th)) {
                continue;
            }
            if (d == N - 1) {
                ++passed;
                verifier.run(reg, th);
            } else {
                sizes[c]++;
                colmask[c] |= 1 << d;
                self(self, d + 1, child_tie);
                colmask[c] ^= 1 << d;
                sizes[c]--;
            }
        }
    };
    dfs(dfs, 0, true);
    for (auto &b : verifier.hits) {
        cout << "hit " << input << " " << b << "\n";
    }
    if (maximize) {
        cout << "best " << input << " " << verifier.best << "\n";
    }
    return {nodes, full, passed, verifier.classes, (int)verifier.hits.size()};
}
int main(int argc, char **argv) {
    if (argc < 4 || argc > 5) {
        return 2;
    }
    auto start = chrono::steady_clock::now(); auto cpu_start=clock();
    int th = stoi(argv[3]);
    bool maximize = argc == 5;
    if (maximize && string(argv[4]) != "max" && string(argv[4]) != "--maximize") {
        return 2;
    }
    ifstream file(argv[1]);
    if (!file) {
        return 2;
    }
    string w;
    while (file >> w) {
        if (w.size() < 3) {
            continue;
        }
        string t;
        for (int i = 0; i < w.size(); i++) {
            t += w[i];
            if (w[i] == 'q' && (++i == w.size() || w[i] != 'u')) {
                t.clear();
                break;
            }
        }
        if (t.empty() || t.size() > 12) {
            continue;
        }
        string key = t;
        sort(key.begin(), key.end());
        dict[key].push_back({t, w.size() < 5 ? 1 : w.size() == 5 ? 2 : w.size() == 6 ? 3 : w.size() == 7 ? 5 : 11});
    }
    ifstream inventory(argv[2]);
    if (!inventory) {
        return 2;
    }
    string bag;
    int expected, bags = 0;
    Stats agg;
    while (inventory >> bag >> expected) {
        if ((bag.size() != 9 && bag.size() != 12) || !is_sorted(bag.begin(), bag.end())) {
            return 3;
        }
        auto x = bag.size() == 9 ? solve<3>(bag, th, expected, maximize) : (getenv("ROW_BANDS") ? solve<3, 4>(bag, th, expected, maximize) : solve<4>(bag, th, expected, maximize));
        agg.nodes += x.nodes;
        agg.terminal += x.terminal;
        agg.passed += x.passed;
        agg.exact += x.exact;
        agg.hits += x.hits;
        ++bags;
    }
    cout << "bags " << bags << " nodes " << agg.nodes << " terminal " << agg.terminal << " passing " << agg.passed << " exactclasses " << agg.exact << " hits " << agg.hits << " seconds " << chrono::duration<double>(chrono::steady_clock::now() - start).count() << " cpu " << double(clock()-cpu_start)/CLOCKS_PER_SEC << endl;
}
