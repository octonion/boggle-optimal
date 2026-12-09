#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>
#include <omp.h>
using namespace std;
using u64 = uint64_t;
using u32 = uint32_t;
using Board = array<int, 9>;
using Clock = chrono::steady_clock;
constexpr int CHUNKS = 12;
array<int, 10> off, per;
vector<Board> boards;
array<array<int, 9>, 9> transforms;
array<int, 9> neigh;
vector<array<u64, 36>> edge;
array<vector<u64>, CHUNKS> table;
vector<u64> required;
int eid[9][9];
int value(int n) {
    return n < 5 ? 1 : n == 5 ? 2 : n == 6 ? 3 : n == 7 ? 5 : 11;
}
double seconds(Clock::time_point t) {
    return chrono::duration<double>(Clock::now() - t).count();
}
void walk(int chunk, u64 flag, int pos, int cells, int tokens, int depth, int code, const Board& b) {
    if (depth >= 2) {
        table[chunk][off[depth] + code] |= flag;
    }
    unsigned avail = neigh[pos] & ~cells;
    while (avail) {
        int p = __builtin_ctz(avail);
        avail &= avail - 1;
        int bit = 1 << b[p];
        walk(chunk, flag, p, cells | (1 << p), tokens | bit, depth + 1, code * (9 - depth) + __builtin_popcount((bit - 1) & ~tokens), b);
    }
}
void build() {
    per[0] = 1;
    for (int i = 1; i <= 9; ++i) {
        off[i] = off[i - 1] + per[i - 1];
        per[i] = per[i - 1] * (10 - i);
    }
    int count = 0;
    for (int a = 0; a < 9; ++a)
        for (int b = 0; b < a; ++b) {
            eid[a][b] = eid[b][a] = count++;
        }
    for (int p = 0; p < 9; ++p) {
        int r = p / 3, c = p % 3;
        for (int j = 0; j < 8; ++j) {
            int x = j & 1 ? c : r, y = j & 1 ? r : c;
            if (j & 2) {
                x = 2 - x;
            }
            if (j & 4) {
                y = 2 - y;
            }
            transforms[j][p] = 3 * x + y;
        }
        for (int q = 0; q < 9; ++q)
            if (q != p && abs(r - q / 3) <= 1 && abs(c - q % 3) <= 1) {
                neigh[p] |= 1 << q;
            }
    }
    Board pos{0, 1, 2, 3, 4, 5, 6, 7, 8};
    do {
        bool canonical = true;
        for (int j = 1; j < 8 && canonical; ++j) {
            for (int a = 0; a < 9; ++a) {
                int y = transforms[j][pos[a]];
                if (pos[a] != y) {
                    canonical = pos[a] < y;
                    break;
                }
            }
        }
        if (canonical) {
            Board b;
            for (int a = 0; a < 9; ++a) {
                b[pos[a]] = a;
            }
            boards.push_back(b);
        }
    } while (next_permutation(pos.begin(), pos.end()));
    int sz = off[9] + per[9];
    required.assign(sz, 0);
    for (auto& v : table) {
        v.assign(sz, 0);
    }
    edge.resize((boards.size() + 63) / 64);
    // Precompute each abstract path's set of required unordered edges.
    auto paths = [&](auto&& self, int depth, int code, int used, int last, u64 mask)->void{
        if (depth >= 2) {
            required[off[depth] + code] = mask;
        }
        for (int a = 0; a < 9; ++a)
            if (!(used & (1 << a))) {
                int bit = 1 << a, next = code * (9 - depth) + __builtin_popcount((bit - 1) & ~used);
                self(self, depth + 1, next, used | bit, a, depth ? mask | (u64(1) << eid[last][a]) : 0);
            }
    };
    paths(paths, 0, 0, 0, 0, 0);
    #pragma omp parallel for schedule(dynamic,1)
    for (int c = 0; c < CHUNKS; ++c)
        for (int i = 4096 * c; i < min(int(boards.size()), 4096 * (c + 1)); ++i) {
            auto& b = boards[i];
            u64 bit = u64(1) << (i % 64), group = u64(1) << (i / 64 % 64);
            for (int p = 0; p < 9; ++p) {
                for (int q = 0; q < p; ++q)
                    if (neigh[p] & (1 << q)) {
                        edge[i / 64][eid[b[p]][b[q]]] |= bit;
                    }
                walk(c, group, p, 1 << p, 1 << b[p], 1, b[p], b);
            }
        }
}
struct Word {
    string tiles;
    int val;
};
unordered_map<u64, vector<Word>> words;
u64 bagkey(const string& b) {
    u64 k = 0;
    for (char a : b) {
        k = (k << 5) | (a - 'a' + 1);
    }
    return k;
}
void load(const char* filename) {
    ifstream f(filename);
    if (!f) {
        throw runtime_error("dictionary");
    }
    string w;
    while (f >> w) {
        if (w.size() < 3) {
            continue;
        }
        string b;
        bool ok = true;
        for (size_t i = 0; i < w.size(); ++i) {
            char a = w[i];
            if (a == 'q' && (++i == w.size() || w[i] != 'u')) {
                ok = false;
                break;
            }
            b += a;
        }
        if (!ok || b.size() > 9) {
            continue;
        }
        string sorted = b;
        sort(sorted.begin(), sorted.end());
        words[bagkey(sorted)].push_back({b, value(w.size())});
    }
}
struct Term {
    int start, end, val;
};
struct Bag {
    vector<int> ids;
    vector<Term> terms;
    string labels;
    int total = 0;
    explicit Bag(const string& b) {
        vector<const Word*> list;
        int freq[26] = {};
        auto subsets = [&](auto&& self, int start, u64 key)->void{
            auto it = words.find(key);
            if (it != words.end())
                for (auto& w : it->second) {
                    list.push_back(&w);
                    for (char a : w.tiles) {
                        freq[a - 'a'] += w.val;
                    }
                }
            for (int i = start; i < 9; ++i)
                if (i == start || b[i] != b[i - 1]) {
                    self(self, i + 1, (key << 5) | (b[i] - 'a' + 1));
                }};
        subsets(subsets, 0, 0);
        labels = b;
        stable_sort(labels.begin(), labels.end(), [&](char a, char c) {
            return freq[a - 'a'] > freq[c - 'a'];
        });
        array<int, 26> matches{};
        for (int a = 0; a < 9; ++a) {
            matches[labels[a] - 'a'] |= 1 << a;
        }
        for (auto w : list) {
            int start = ids.size();
            auto witness = [&](auto&& self, int d, int code, int used)->void{
                if (d == int(w->tiles.size())) {
                    ids.push_back(off[d] + code);
                    return;
                }
                int cand = matches[w->tiles[d] - 'a'] & ~used;
                while (cand) {
                    int a = __builtin_ctz(cand);
                    cand &= cand - 1;
                    int bit = 1 << a;
                    self(self, d + 1, code * (9 - d) + __builtin_popcount((bit - 1) & ~used), used | bit);
                }
            };
            witness(witness, 0, 0, 0);
            terms.push_back({start, int(ids.size()), w->val});
            total += w->val;
        }
    }
};
struct Hits {
    long long coarse = 0, blocks = 0, hit = 0;
};
void addmask(array<u64, 16>& acc, u64 x, int v) {
    while (v) {
        int i = __builtin_ctz(static_cast<unsigned>(v));
        v &= v - 1;
        u64 carry = x;
        while (carry) {
            u64 tmp = acc[i] & carry;
            acc[i++] ^= carry;
            carry = tmp;
        }
    }
}
u64 at_least(const array<u64, 16>& acc, int cutoff) {
    u64 ok = ~u64(0);
    for (int k = 0; k < 16; ++k) {
        ok = (cutoff & (1 << k)) ? (ok & acc[k]) : (ok | acc[k]);
    }
    return ok;
}
Hits solve(const string& letters, int expected, int cutoff, ostream& out) {
    Bag b(letters);
    if (b.total != expected) {
        throw runtime_error("inventory mismatch " + letters);
    }
    Hits h;
    for (int c = 0; c < CHUNKS; ++c) {
        int upper = 0;
        array<u64, 16> scores{};
        vector<pair<int, u64>> valid;
        valid.reserve(b.terms.size());
        for (int i = 0; i < int(b.terms.size()); ++i) {
            auto& t = b.terms[i];
            u64 m = 0;
            for (int j = t.start; j < t.end; ++j) {
                m |= table[c][b.ids[j]];
            }
            if (m) {
                upper += t.val;
                valid.emplace_back(i, m);
            }
        }
        if (upper < cutoff) {
            continue;
        }
        ++h.coarse;
        for (auto [i, m] : valid) {
            addmask(scores, m, b.terms[i].val);
        }
        u64 groups = at_least(scores, cutoff);
        while (groups) {
            int g = __builtin_ctzll(groups);
            groups &= groups - 1;
            int block = c * 64 + g;
            auto& e = edge.at(block);
            array<u64, 16> leaf{};
            ++h.blocks;
            for (auto [i, m] : valid)
                if ((m >> g) & 1) {
                    auto& t = b.terms[i];
                    u64 lanes = 0;
                    for (int j = t.start; j < t.end; ++j) {
                        u64 req = required[b.ids[j]], cur = ~u64(0);
                        while (cur && req) {
                            int k = __builtin_ctzll(req);
                            req &= req - 1;
                            cur &= e[k];
                        }
                        lanes |= cur;
                    }
                    addmask(leaf, lanes, t.val);
                }
            u64 hits = at_least(leaf, cutoff);
            while (hits) {
                int z = __builtin_ctzll(hits);
                hits &= hits - 1;
                int idx = block * 64 + z, score = 0;
                for (int k = 0; k < 16; ++k) {
                    score += int((leaf[k] >> z) & 1) << k;
                }
                string result;
                for (int token : boards.at(idx)) {
                    result += b.labels[token];
                }
                out << letters << " " << result << " " << score << "\n";
                ++h.hit;
            }
        }
    }
    return h;
}
int main(int argc, char**argv) {
    if (argc < 3 || argc > 5) {
        cerr << "geometry dictionary census_survivors [minimum_score [letter_substring]]\n";
        return 1;
    }
    int cutoff = argc > 3 ? stoi(argv[3]) : 545;
    auto t = Clock::now();
    load(argv[1]);
    build();
    cerr << "setup_seconds " << seconds(t) << " board_orbits " << boards.size() << "\n";
    vector<pair<string, int>> bags;
    ifstream f(argv[2]);
    if (!f) {
        return 1;
    }
    string b;
    int s;
    while (f >> b >> s)
        if (s >= cutoff && (argc < 5 || b.find(argv[4]) != string::npos)) {
            bags.emplace_back(b, s);
        }
    long long coarse = 0, blocks = 0, hits = 0;
    #pragma omp parallel for schedule(dynamic,16) reduction(+:coarse,blocks,hits)
    for (int i = 0; i < int(bags.size()); ++i) {
        ostringstream out;
        auto h = solve(bags[i].first, bags[i].second, cutoff, out);
        coarse += h.coarse;
        blocks += h.blocks;
        hits += h.hit;
        if (h.hit) {
            #pragma omp critical
            cout << out.str();
        }
    }
    cerr << "bags " << bags.size() << " coarse " << coarse << " blocks " << blocks << " hits " << hits << " total_seconds " << seconds(t) << " threads " << omp_get_max_threads() << "\n";
}
