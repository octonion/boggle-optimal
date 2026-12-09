#include <sstream>
#include <memory>
#include <unordered_map>
#include <map>
#include <array>
#include <tuple>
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

struct Prefix {
    array<int, 26> child{};
    int word = -1;
    int options = 0;
};
template<int C> struct ColumnVerifier {
    static constexpr int N = 3 * C, L = C == 3 ? 108 : 648, B = (L + 63) / 64;
    using Lane = array<U, B>;
    const string &bag;
    const vector<Word>&words;
    vector<Prefix> trie{{}};
    vector<Lane> found;
    inline static Lane edge[N][N] {};
    inline static vector<array<int, N>> pos;
    int neighbors[N] {};
    inline static array<array<array<uint16_t, 8>, 256>, 12> table{};
    int best = 0;
    map<string, int> hits;
    int classes = 0;
    ColumnVerifier(const string &b, const vector<Word>&w): bag(b), words(w), found(w.size()) {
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
        vector<array<int, 3>> perms;
        array<int, 3> a = {0, 1, 2};
        do {
            perms.push_back(a);
        } while (next_permutation(a.begin(), a.end()));
        array<array<int, 3>, C> colPerm;
        auto enumerate = [&](auto&& self, int col)->void{if (col < C) {
        for (auto &perm : perms) {
                if (col == 0 && perm[0] > perm[2]) {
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
        p[i] = C * colPerm[i / 3][i % 3] + i / 3;
        }
        pos.push_back(p);
        for (int i = 0; i < N; i++)
        for (int j = 0; j < N; j++)
            if (i != j && abs(i / 3 - j / 3) <= 1 && abs(p[i] / C - p[j] / C) <= 1) {
                edge[i][j][lane / 64] |= U(1) << (lane % 64);
                }};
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
        array<string, C> cols;
        int ordinal[C] {}, slot[N];
        for (int i = 0; i < N; i++) {
            int c = region[i];
            cols[c] += bag[i];
            slot[i] = 3 * c + ordinal[c]++;
        }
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
        all.back() = (U(1) << (L % 64)) - 1;
        auto visit = [&](auto&& self, int node, int last, int used, const Lane & valid)->void{
            int w = trie[node].word;
            if (w >= 0)
                for (int k = 0; k < B; k++) {
                    found[w][k] |= valid[k];
                }
            for (unsigned opts = trie[node].options&neighbors[last] & ~used; opts; opts &= opts - 1) {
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
                hits[board] = scores[l];
            }
        }
    }
};

using Key = __uint128_t;
constexpr unsigned primes[] = {2, 3, 5, 7, 11, 13, 17, 19, 23, 29, 31, 37, 41, 43, 47, 53, 59, 61, 67, 71, 73, 79, 83, 89, 97, 101};
struct Hash {
    size_t operator()(Key k) const {
        uint64_t x = (uint64_t)k ^ ((uint64_t)(k >> 64) * 0x9e3779b97f4a7c15ULL);
        x ^= x >> 30;
        x *= 0xbf58476d1ce4e5b9ULL;
        return x ^ (x >> 31);
    }
};
unordered_map<Key, vector<pair<string, int>>, Hash> dict;
struct Stats {
    long long nodes = 0, terminal = 0, passed = 0, exact = 0, hits = 0;
};
const string priority = "esatirnoldugchmpbyfkwvxzjq";
struct Option {
    char ch;
    int expected;
};
struct Layer {
    vector<U> lo, hi;
    int split, mask;
};
struct Block {
    int offset, copies, points, owner;
};
struct Run {
    long long nodes = 0, terminal = 0, pass = 0, boards = 0, bags = 0, families = 0;
};
bool factor = true, shared = true, late = true, mirror = true;
template<int C> void family(const string&stem, const vector<Option>& options, int cutoff, Run& run) {
    constexpr int N = C * 3;
    const int P = options.size();
    string bag = stem;
    const bool variable = options[0].ch != '-';
    if (variable) {
        bag += '*';
    }
    auto rank = [&](char a) {
        if (a == '*' && P == 1 && !late) {
            return priority.find(options[0].ch);
        }
        return priority.find(a);
    };
    stable_sort(bag.begin(), bag.end(), [&](char a, char b) {
        return rank(a) < rank(b);
    });
    array<unsigned, 26> letters{};
    int joker = -1;
    for (int i = 0; i < N; ++i) {
        if (bag[i] == '*') {
            joker = i;
        } else {
            letters[bag[i] - 'a'] |= 1u << i;
        }
    }
    vector<Key> keys{1};
    for (int i = 0; i < int(stem.size());) {
        int j = i + 1;
        while (j < int(stem.size()) && stem[i] == stem[j]) {
            ++j;
        }
        int prior = keys.size();
        Key power = 1;
        for (int t = 0; t < j - i; ++t) {
            power *= primes[stem[i] - 'a'];
            for (int z = 0; z < prior; ++z) {
                keys.push_back(keys[z]*power);
            }
        }
        i = j;
    }
    vector<vector<Word>> words(P + 1);
    vector<int> total(P + 1);
    auto add = [&](Key key, int g) {
        auto it = dict.find(key);
        if (it == dict.end()) {
            return;
        }
        for (auto &[w, point] : it->second) {
            Word a{point, {}};
            vector<int> path;
            auto gen = [&](auto&&self, unsigned used)->void{
                int i = path.size();
                if (i == w.size()) {
                    a.witnesses.push_back(path);
                    return;
                }
                char c = w[i];
                unsigned avail = letters[c - 'a'];
                if (g && c == options[g - 1].ch) {
                    avail |= 1u << joker;
                }
                for (avail &= ~used; avail; avail &= avail - 1) {
                    int j = countr_zero(avail);
                    path.push_back(j);
                    self(self, used | (1u << j));
                    path.pop_back();
                }
            };
            gen(gen, 0);
            if (a.witnesses.empty()) {
                throw runtime_error("empty witnesses");
            }
            words[g].push_back(move(a));
            total[g] += point;
        }
    };
    for (auto &key : keys) {
        add(key, 0);
        if (variable)
            for (int t = 0; t < P; ++t) {
                add(key * primes[options[t].ch - 'a'], t + 1);
            }
    }
    for (int t = 0; t < P; ++t)
        if (total[0] + total[t + 1] != options[t].expected) {
            throw runtime_error("inventory mismatch " + stem);
        }
    vector<Block> blocks;
    int K = 0;
    map<tuple<int, int, int>, vector<const Word*>> buckets;
    for (int g = 0; g <= P; ++g)
        for (auto& w : words[g])
            buckets[ {g, w.pts, w.witnesses.size()}].push_back(&w);
    for (auto &[key, ws] : buckets) {
        auto [g, sc, k] = key;
        for (int z = 0; z < ws.size(); z += 64) {
            blocks.push_back({K, k, sc, g});
            K += k;
        }
    }
    vector<vector<U>> edges(N * N, vector<U>(K)), live(N + 1, vector<U>(K));
    int b = 0;
    for (auto &[key, ws] : buckets)
        for (int z = 0; z < ws.size(); z += 64) {
            auto &blk = blocks[b++];
            for (int j = 0; j + z < ws.size() && j < 64; ++j) {
                U bit = U(1) << j;
                for (int h = 0; h < blk.copies; ++h) {
                    const auto &p = ws[z + j]->witnesses[h];
                    int off = blk.offset + h;
                    live[0][off] |= bit;
                    for (int i = 1; i < p.size(); ++i) {
                        int x = p[i - 1], y = p[i];
                        edges[max(x, y)*N + min(x, y)][off] |= bit;
                    }
                }
            }
        }
    vector<Layer> layers(N);
    for (int d = 0; d < N; ++d) {
        auto &layer = layers[d];
        layer.split = factor ? (d + 1) / 2 : d;
        layer.mask = (1 << layer.split) - 1;
        auto tab = [&](vector<U>&v, int shift, int count) {
            v.resize((1 << count)*K);
            for (int m = 1; m < (1 << count); ++m) {
                auto& edge = edges[d * N + shift + countr_zero((unsigned)m)];
                for (int k = 0; k < K; ++k) {
                    v[m * K + k] = v[(m & (m - 1)) * K + k] | edge[k];
                }
            }
        };
        tab(layer.lo, 0, layer.split);
        tab(layer.hi, layer.split, d - layer.split);
    }
    vector<string> labels(P);
    vector<vector<Word>> vwords(P);
    vector<unique_ptr<ColumnVerifier<C>>> verifier(P);
    for (int t = 0; t < P; ++t) {
        labels[t] = bag;
        if (variable) {
            replace(labels[t].begin(), labels[t].end(), '*', options[t].ch);
        }
    }
    vector<int> caps(P + 1);
    array<int, C> sizes{}, colmask{};
    array<int, N> region{};
    auto search = [&](auto&&self, int d, bool tied)->void{
        for (int c = 0; c < C; ++c) {
            if (sizes[c] == 3 || (d && bag[d - 1] == bag[d] && c < region[d - 1])) {
                continue;
            }
            region[d] = c;
            bool child_tie = tied;
            if (tied && (d + 1 == N || bag[d] != bag[d + 1])) {
                int first = d;
                while (first > 0 && bag[first - 1] == bag[d]) {
                    --first;
                }
                int k = first;
                while (k <= d && region[k] == C - 1 - region[d + first - k]) {
                    ++k;
                }
                if (k <= d) {
                    if (region[k] > C - 1 - region[d + first - k]) {
                        continue;
                    }
                    child_tie = false;
                }
            }
            ++run.nodes;
            int far = 0;
            for (int i = 0; i < C; ++i)
                if (abs(i - c) > 1) {
                    far |= colmask[i];
                }
            auto &l = layers[d];
            const U *a = &l.lo[(far & l.mask) * K], *b = &l.hi[(far >> l.split) * K];
            auto &src = live[d], &dst = live[d + 1];
            for (int k = 0; k < K; ++k) {
                dst[k] = src[k] & ~(a[k] | b[k]);
            }
            fill(caps.begin(), caps.end(), 0);
            for (auto &blk : blocks) {
                U u = dst[blk.offset];
                for (int h = 1; h < blk.copies; ++h) {
                    u |= dst[blk.offset + h];
                }
                caps[blk.owner] += blk.points * popcount(u);
            }
            if (d + 1 == N) {
                ++run.terminal;
            }
            if (caps[0] + *max_element(caps.begin() + 1, caps.end()) < cutoff) {
                continue;
            }
            if (d + 1 < N) {
                ++sizes[c];
                colmask[c] |= 1 << d;
                self(self, d + 1, child_tie);
                --sizes[c];
                colmask[c] ^= 1 << d;
                continue;
            }
            for (int t = 0; t < P; ++t)
                if (caps[0] + caps[t + 1] >= cutoff) {
                    ++run.pass;
                    if (!verifier[t]) {
                        vwords[t] = words[0];
                        vwords[t].insert(vwords[t].end(), words[t + 1].begin(), words[t + 1].end());
                        verifier[t] = make_unique<ColumnVerifier<C>>(labels[t], vwords[t]);
                    }
                    verifier[t]->run(region, cutoff);
                }
        }
    };
    search(search, 0, mirror);
    for (auto &v : verifier)
        if (v)
            for (auto &[board, score] : v->hits) {
                ++run.boards;
                cout << "hit " << score << " " << board << "\n";
            }
    run.bags += P;
    ++run.families;
}
int main(int argc, char**argv) {
    if (argc < 5) {
        return 2;
    }
    auto start = chrono::steady_clock::now();
    int th = stoi(argv[3]);
    string mode = argv[4];
    shared = mode.find("single") == string::npos;
    factor = mode.find("full") == string::npos;
    late = mode.find("early") == string::npos;
    mirror = mode.find("nomirror") == string::npos;
    ifstream f(argv[1]);
    if (!f) {
        return 2;
    }
    string w;
    while (f >> w) {
        if (w.size() < 3) {
            continue;
        }
        string t;
        for (int i = 0; i < w.size(); ++i) {
            t += w[i];
            if (w[i] == 'q' && (++i == w.size() || w[i] != 'u')) {
                t.clear();
                break;
            }
        }
        if (t.empty() || t.size() > 12) {
            continue;
        }
        Key k = 1;
        for (char a : t) {
            k *= primes[a - 'a'];
        }
        dict[k].push_back({t, w.size() < 5 ? 1 : w.size() == 5 ? 2 : w.size() == 6 ? 3 : w.size() == 7 ? 5 : 11});
    }
    ifstream in(argv[2]);
    if (!in) {
        return 2;
    }
    string line;
    Run run;
    while (getline(in, line)) {
        istringstream row(line);
        string stem, opt;
        row >> stem;
        vector<Option> options;
        while (row >> opt) {
            char ch = opt[0];
            if (opt.size() < 3 || opt[1] != ':') {
                return 4;
            }
            if (ch != '-' && stem.find(ch) != string::npos) {
                throw runtime_error("repeated variable letter");
            }
            options.push_back({ch, stoi(opt.substr(2))});
        }
        if (options.empty()) {
            return 3;
        }
        int n = stem.size() + (options[0].ch != '-');
        auto solve = [&](vector<Option> opts) {
            if (n == 12) {
                family<4>(stem, opts, th, run);
            } else if (n == 9) {
                family<3>(stem, opts, th, run);
            } else {
                throw runtime_error("geometry");
            }
        };
        if (shared) {
            solve(options);
        } else
            for (auto o : options)
                solve({o});
    }
    cout << "families " << run.families << " bags " << run.bags << " nodes " << run.nodes << " terminal " << run.terminal << " verified " << run.pass << " hits " << run.boards << " seconds " << chrono::duration<double>(chrono::steady_clock::now() - start).count() << "\n";
}
