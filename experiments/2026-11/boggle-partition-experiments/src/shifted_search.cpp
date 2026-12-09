// Exact fixed-inventory Boggle by filtering bit-parallel word witnesses as tiles are placed.
// Lowercase letters. No Q tiles in the benchmark. Arguments: dictionary rows cols inventory-in-placement-order seed cutoff? symmetry? fixed-cell-list?
#include <algorithm>
#include <array>
#include <bit>
#include <chrono>
#include <cstdint>
#include <fstream>
#include <functional>
#include <iostream>
#include <map>
#include <sstream>
#include <string>
#include <vector>
using namespace std;
using U = uint64_t;
using Clock = chrono::steady_clock;
struct Word {
    int weight;
    vector<vector<int>> paths;
};
struct Block {
    int offset, k, score, len;
};
map<string, vector<pair<string, int>>> dict;
void load(const string& file) {
    ifstream f(file);
    if (!f) {
        exit(2);
    }
    string w;
    while (f >> w) {
        if (w.size() < 3) {
            continue;
        }
        string t;
        bool ok = true;
        for (int i = 0; i < w.size(); i++) {
            char c = w[i];
            if (c == 'q' && (++i >= w.size() || w[i] != 'u')) {
                ok = false;
                break;
            }
            t += c;
        }
        if (!ok || t.size() > 9) {
            continue;
        }
        string sorted = t;
        sort(sorted.begin(), sorted.end());
        dict[sorted].push_back({t, w.size() < 5 ? 1 : w.size() == 5 ? 2 : w.size() == 6 ? 3 : w.size() == 7 ? 5 : 11});
    }
}
template<int Group> array<long long, 6> one(string sorted, bool seeded) {
    int rows = 3, cols = 3, N = 9;
    string bag = sorted;
    const string priority = "esatirnoldugchmpbyfkwvxzjq";
    stable_sort(bag.begin(), bag.end(), [&](char x, char y) {
        return priority.find(x) < priority.find(y);
    });
    constexpr int optimum = Group == 0 ? 545 : Group == 1 ? 68 : 477;
    int best = seeded ? optimum : -10000;
    bool prune = true, sym = true;
    vector<int> forced(N, -1);
    map<pair<int, int>, vector<Word>> groups;
    int num = 0, total = 0;
    vector<string> subkeys = {""};
    for (int i = 0; i < sorted.size();) {
        int j = i + 1;
        while (j < sorted.size() && sorted[j] == sorted[i]) {
            j++;
        }
        int m = subkeys.size();
        for (int h = 1; h <= j - i; h++)
            for (int k = 0; k < m; k++) {
                subkeys.push_back(subkeys[k] + string(h, sorted[i]));
            }
        i = j;
    }
    for (auto &key : subkeys) {
        auto it = dict.find(key);
        if (it == dict.end()) {
            continue;
        }
        for (auto&[w, score] : it->second) {
            if constexpr(Group) {
                bool vowel = string("aeiou").find(w[0]) != string::npos;
                if (vowel != (Group == 1)) {
                    continue;
                }
            }
            Word a;
            a.weight = score;
            total += score;
            vector<int> path;
            function<void(int)> gen = [&](int used) {
                if (path.size() == w.size()) {
                    a.paths.push_back(path);
                    return;
                }
                for (int j = 0; j < N; j++)
                    if (!(used >> j & 1) && bag[j] == w[path.size()]) {
                        path.push_back(j);
                        gen(used | (1 << j));
                        path.pop_back();
                    }
            };
            gen(0);
            groups[ {a.weight, a.paths.size()}].push_back(move(a));
            num++;
        }
    }
    vector<Block> bl;
    int K = 0;
    for (auto&[key, ws] : groups) {
        for (size_t i = 0; i < ws.size(); i += 64) {
            int n = min(64, (int)(ws.size() - i));
            bl.push_back({K, key.second, key.first, n});
            K += key.second;
        }
    }
    vector<vector<U>> edges(N * N, vector<U>(K));
    vector<U> initial(K);
    int b = 0;
    for (auto&[key, ws] : groups) {
        for (size_t i = 0; i < ws.size(); i += 64) {
            auto g = bl[b++];
            for (int j = 0; j < g.len; j++)
                for (int h = 0; h < g.k; h++) {
                    int off = g.offset + h;
                    auto &path = ws[i + j].paths[h];
                    initial[off] |= U(1) << j;
                    for (size_t t = 1; t < path.size(); t++) {
                        int p = path[t - 1], q = path[t];
                        edges[max(p, q)*N + min(p, q)][off] |= U(1) << j;
                    }
                }
        }
    }
// Precombine all constraints imposed by the new tile's nonneighbors among earlier tiles.
    vector<vector<U>> masks(N);
    for (int d = 0; d < N; d++) {
        masks[d].resize((1 << d)*K);
        for (int mask = 1; mask < 1 << d; mask++) {
            int prev = mask & (mask - 1), j = countr_zero((unsigned)mask);
            for (int k = 0; k < K; k++) {
                masks[d][mask * K + k] = masks[d][prev * K + k] | edges[d * N + j][k];
            }
        }
    }
    vector<vector<U>> stk(N + 1, vector<U>(K));
    stk[0] = initial;
    vector<int> near(N);
    for (int i = 0; i < N; i++)
        for (int j = 0; j < N; j++)
            if (i != j && max(abs(i / cols - j / cols), abs(i % cols - j % cols)) == 1) {
                near[i] |= 1 << j;
            }
    vector<vector<int>> perms;
    for (int flip = 0; flip < 4; flip++)
        for (int tr = 0; tr < (1 + (rows == cols)); tr++) {
            vector<int> p;
            for (int j = 0; j < N; j++) {
                int r = j / cols, c = j % cols;
                if (tr) {
                    swap(r, c);
                }
                if (flip & 1) {
                    r = rows - 1 - r;
                }
                if (flip & 2) {
                    c = cols - 1 - c;
                }
                p.push_back(r * cols + c);
            }
            perms.push_back(p);
        }
    vector<vector<int>> small(1 << perms.size(), vector<int>(N)), stabil = small;
    for (int s = 0; s < small.size(); s++)
        for (int j = 0; j < N; j++) {
            small[s][j] = j;
            for (int h = 0; h < perms.size(); h++)
                if (s >> h & 1) {
                    small[s][j] = min(small[s][j], perms[h][j]);
                    if (perms[h][j] == j) {
                        stabil[s][j] |= 1 << h;
                    }
                }
        }
    vector<int> pos(N), prevTwin(N, -1);
    for (int i = 0; i < N; i++)
        for (int j = 0; j < i; j++)
            if (bag[i] == bag[j]) {
                prevTwin[i] = j;
            }
    long long nodes = 0, leaves = 0, cuts = 0, ties = 0;
    string answer;
    auto ready = Clock::now();
    vector<vector<int>> charge_change(N);
    int root_charge = 0;
    if constexpr(Group) {
        int charge[26][26] {};
        const string pairs[] = {"pr", "de", "rs", "rt"};
        const int weights[] = {6, -3, -11, -3};
        for (int a = 0; a < 4; a++) {
            int x = pairs[a][0] - 'a', y = pairs[a][1] - 'a';
            charge[x][y] = charge[y][x] = Group == 1 ? weights[a] : -weights[a];
        }
        for (int d = 0; d < N; d++) {
            auto &tab = charge_change[d];
            tab.resize(1 << d);
            for (int j = 0; j < d; j++) {
                int c = charge[bag[j] - 'a'][bag[d] - 'a'];
                root_charge += max(0, c);
                for (int mask = 0; mask < 1 << d; mask++) {
                    tab[mask] += ((mask >> j & 1) ? 0 : c) - max(0, c);
                }
            }
        }
    }
    function<void(int, int, int, int)> solve = [&](int d, int used, int st, int charge_bound) {
        if (d == N) {
            return;
        }
        for (int p = 0; p < N; p++) {
            if ((used >> p & 1) || (forced[d] >= 0 && forced[d] != p) || (prevTwin[d] >= 0 && p <= pos[prevTwin[d]]) || small[st][p] != p) {
                continue;
            }
            pos[d] = p;
            unsigned mask = 0;
            for (int j = 0; j < d; j++)
                if (!(near[p] >> pos[j] & 1)) {
                    mask |= 1 << j;
                }
            const U*kill = &masks[d][mask * K];
            auto&src = stk[d];
            auto&dst = stk[d + 1];
            for (int k = 0; k < K; k++) {
                dst[k] = src[k] & ~kill[k];
            }
            nodes++;
            int cb = 0;
            if constexpr(Group) {
                cb = charge_bound + charge_change[d][mask];
            }
            int val = cb;
            if (d == N - 1 || prune) {
                for (auto&g : bl) {
                    U v = dst[g.offset];
                    for (int h = 1; h < g.k; h++) {
                        v |= dst[g.offset + h];
                    }
                    val += g.score * popcount(v);
                }
            }
            if (d == N - 1) {
                leaves++;
                if (val > best || val == best && answer.empty()) {
                    best = val;
                    answer = string(N, ' ');
                    for (int j = 0; j < N; j++) {
                        answer[pos[j]] = bag[j];
                    }
                    ties = 1;
                } else if (val == best) {
                    ties++;
                }
            } else if (prune && val <= best) {
                cuts++;
            } else {
                solve(d + 1, used | (1 << p), stabil[st][p], cb);
            }
        }
    };
    solve(0, 0, sym ? (1 << perms.size()) - 1 : 0, root_charge);
    return {1, nodes, leaves, cuts, 0, best};
}

int main(int argc, char**argv) {
    if (argc != 3) {
        return 1;
    }
    auto start = Clock::now();
    load(argv[1]);
    auto ready = Clock::now();
    int reps = stoi(argv[2]);
    cerr << "dictionary_seconds=" << chrono::duration<double>(ready - start).count() << "\n";
    for (bool seeded : {
                false, true
            }) {
        vector<double> direct, split;
        array<long long, 6> a, b, c;
        string bag = "adeelprst";
        auto first = [&]() {
            auto t = Clock::now();
            a = one<0>(bag, seeded);
            direct.push_back(chrono::duration<double, std::micro>(Clock::now() - t).count());
        };
        auto second = [&]() {
            auto t = Clock::now();
            b = one<1>(bag, seeded);
            c = one<2>(bag, seeded);
            split.push_back(chrono::duration<double, std::micro>(Clock::now() - t).count());
        };
        for (int k = 0; k < reps; k++) {
            if (k % 2) {
                second();
                first();
            } else {
                first();
                second();
            }
        }
        sort(direct.begin(), direct.end());
        sort(split.begin(), split.end());
        cout << "seeded " << seeded << " repeats " << reps << " direct_us " << direct[reps / 2] << " split_us " << split[reps / 2] << "\n";
        for (auto&v : {
                    a, b, c
                })
            cout << "nodes " << v[1] << " leaves " << v[2] << " best " << v[5] << "\n";
    }
}
