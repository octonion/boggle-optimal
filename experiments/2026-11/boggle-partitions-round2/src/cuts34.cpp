// Named-tile adjacency certificate for a fixed 3 x 4 inventory. q represents the Qu tile.
// Args: dictionary inventory-file shard-index shard-count mode [--maximize]
// Mode 0: direct edges. 1: also distance-two endpoints. 2: also check for an unoccupied middle square.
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
bool maximize_score = false;
int no_bridge[1 << 12][12] {};
// Which occupied endpoints have no available square between them and p?
void init_bridge() {
    int near[12] {};
    for (int p = 0; p < 12; p++)
        for (int q = 0; q < 12; q++)
            if (p != q && max(abs(p / 4 - q / 4), abs(p % 4 - q % 4)) <= 1) {
                near[p] |= 1 << q;
            }
    for (int used = 0; used < 1 << 12; used++)
        for (int p = 0; p < 12; p++)
            for (int q = 0; q < 12; q++)
                if (!(near[p]&near[q] & ~used)) {
                    no_bridge[used][p] |= 1 << q;
                }
}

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
        if (!ok || t.size() > 12) {
            continue;
        }
        string sorted = t;
        sort(sorted.begin(), sorted.end());
        dict[sorted].push_back({t, w.size() < 5 ? 1 : w.size() == 5 ? 2 : w.size() == 6 ? 3 : w.size() == 7 ? 5 : 11});
    }
}
template<int Mode> array<long long, 6> one(string sorted, int expected) {
    int rows = 3, cols = 4, N = 12;
    string bag = sorted;
    const string priority = "esatirnoldugchmpbyfkwvxzjq";
    stable_sort(bag.begin(), bag.end(), [&](char x, char y) {
        return priority.find(x) < priority.find(y);
    });
    int best = maximize_score ? 0 : 1650;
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
    if (total != expected) {
        cerr << "inventory upper bound mismatch " << bag << " " << total << " != " << expected << "\n";
        exit(1);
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
    vector<vector<U>> triples;
    if constexpr(Mode) {
        triples.assign(N * N, vector<U>(K));
    }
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
                    if constexpr(Mode)
                        for (size_t t = 2; t < path.size(); t++) {
                            int i = path[t - 2], m = path[t - 1], n = path[t];
                            int hi = max(i, n);
                            // If m was placed before the later endpoint, both direct edges suffice.
                            if (m > hi) {
                                triples[hi * N + min(i, n)][off] |= U(1) << j;
                            }
                        }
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
    vector<vector<U>> triple_masks(N);
    if constexpr(Mode) {
        for (int d = 0; d < N; d++) {
            auto& tm = triple_masks[d];
            tm.resize((1 << d)*K);
            for (int mask = 1; mask < 1 << d; mask++) {
                int prev = mask & (mask - 1), j = countr_zero((unsigned)mask);
                for (int k = 0; k < K; k++) {
                    tm[mask * K + k] = tm[prev * K + k] | triples[d * N + j][k];
                }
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
    function<void(int, int, int)> solve = [&](int d, int used, int st) {
        if (d == N) {
            return;
        }
        for (int p = 0; p < N; p++) {
            if ((used >> p & 1) || (forced[d] >= 0 && forced[d] != p) || (prevTwin[d] >= 0 && p <= pos[prevTwin[d]]) || small[st][p] != p) {
                continue;
            }
            pos[d] = p;
            unsigned mask = 0, other = 0;
            const unsigned forbidden = Mode == 0 ? 0 : no_bridge[Mode == 2 ? used : 0][p];
            for (int j = 0; j < d; j++) {
                if (!(near[p] >> pos[j] & 1)) {
                    mask |= 1 << j;
                }
                if constexpr(Mode)
                    if (forbidden >> pos[j] & 1) {
                        other |= 1 << j;
                    }
            }
            const U*kill = &masks[d][mask * K];
            auto&src = stk[d];
            auto&dst = stk[d + 1];
            if constexpr(Mode) {
                const U *kill2 = &triple_masks[d][other * K];
                for (int k = 0; k < K; k++) {
                    dst[k] = src[k] & ~(kill[k] | kill2[k]);
                }
            } else {
                for (int k = 0; k < K; k++) {
                    dst[k] = src[k] & ~kill[k];
                }
            }
            nodes++;
            int val = 0;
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
                if (val >= 1651) {
                    string wordboard(N, ' ');
                    for (int j = 0; j < N; j++) {
                        wordboard[pos[j]] = bag[j];
                    }
                    cout << "hit " << sorted << " " << wordboard << " " << val << "\n";
                }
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
            } else if (prune && (maximize_score ? val <= best : val < 1651)) {
                cuts++;
            } else {
                solve(d + 1, used | (1 << p), stabil[st][p]);
            }
        }
    };
    solve(0, 0, sym ? (1 << perms.size()) - 1 : 0);
    if (maximize_score) {
        cout << "best " << sorted << " " << best << " " << answer << "\n";
    }
    return {1, nodes, leaves, cuts, best >= 1651, best};
}
int main(int argc, char**argv) {
    if (argc < 6 || argc > 7) {
        return 1;
    }
    int mode = stoi(argv[5]);
    if (mode < 0 || mode > 2) {
        return 1;
    }
    maximize_score = argc == 7 && string(argv[6]) == "--maximize";
    auto start = Clock::now();
    if (mode) {
        init_bridge();
    }
    load(argv[1]);
    ifstream f(argv[2]);
    if (!f) {
        return 2;
    }
    int id = stoi(argv[3]), stride = stoi(argv[4]), n = 0, expected;
    string bag;
    array<long long, 6> agg{};
    while (f >> bag >> expected) {
        if (n++ % stride != id) {
            continue;
        }
        auto stat = mode == 0 ? one<0>(bag, expected) : mode == 1 ? one<1>(bag, expected) : one<2>(bag, expected);
        for (int i = 0; i < 5; i++) {
            agg[i] += stat[i];
        }
        agg[5] = max(agg[5], stat[5]);
        cout << "bag " << bag << " " << stat[1] << " " << stat[2] << " " << stat[4] << " " << chrono::duration<double>(Clock::now() - start).count() << endl;
        if (agg[0] % 100 == 0) {
            cerr << agg[0] << " bags; seconds=" << chrono::duration<double>(Clock::now() - start).count() << "\n";
        }
    }
    cout << "total " << id;
    for (auto v : agg) {
        cout << " " << v;
    }
    cout << " seconds=" << chrono::duration<double>(Clock::now() - start).count() << "\n";
}
