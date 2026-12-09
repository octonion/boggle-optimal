#include <algorithm>
#include <array>
#include <bit>
#include <chrono>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <map>
#include <set>
#include <string>
#include <vector>
using namespace std;
using U = uint64_t;
using Clock = chrono::steady_clock;
double elapsed(Clock::time_point t) {
    return chrono::duration<double>(Clock::now() - t).count();
}
struct Node {
    array<int, 26> child{};
    int id = -1;
    unsigned alphabet = 0;
};
vector<Node> trie(1);
vector<int> value, seen;
string board(16, ' ');
array<unsigned, 16> adj{};
string bags[4] = {"lpst", "aeei", "nrrt", "egss"};
array<vector<string>, 4> cols;
int epoch = 0, total = 0, maximum = 0, nmax = 0, cut = 0, hits = 0;
long long checksum = 0, boards = 0, scored = 0, classes = 0, cutclasses = 0, skipped = 0;
string winner;
void load(const char* file) {
    string inventory = bags[0] + bags[1] + bags[2] + bags[3];
    sort(inventory.begin(), inventory.end());
    ifstream f(file);
    string w;
    while (f >> w) {
        if (w.size() < 3 || w.size() > 16) {
            continue;
        }
        string key = w;
        sort(key.begin(), key.end());
        if (!includes(inventory.begin(), inventory.end(), key.begin(), key.end())) {
            continue;
        }
        int k = 0;
        for (char a : w) {
            int x = a - 'a';
            int t = trie[k].child[x];
            if (!t) {
                t = trie.size();
                trie[k].child[x] = t;
                trie[k].alphabet |= 1u << x;
                trie.emplace_back();
            }
            k = t;
        }
        if (trie[k].id >= 0) {
            continue;
        }
        trie[k].id = value.size();
        value.push_back(w.size() <= 4 ? 1 : w.size() == 5 ? 2 : w.size() == 6 ? 3 : w.size() == 7 ? 5 : 11);
    }
    seen.assign(value.size(), -1);
    for (int i = 0; i < 16; i++)
        for (int j = 0; j < 16; j++)
            if (i != j && abs(i / 4 - j / 4) <= 1 && abs(i % 4 - j % 4) <= 1) {
                adj[i] |= 1u << j;
            }
    for (int c = 0; c < 4; c++) {
        string s = bags[c];
        do {
            cols[c].push_back(s);
        } while (next_permutation(s.begin(), s.end()));
    }
}
void dfs(int p, unsigned used, int k) {
    k = trie[k].child[board[p] - 'a'];
    if (!k) {
        return;
    }
    auto&t = trie[k];
    if (t.id >= 0 && seen[t.id] != epoch) {
        seen[t.id] = epoch;
        total += value[t.id];
    }
    if (!t.alphabet) {
        return;
    }
    auto n = adj[p] & ~(used |= 1u << p);
    while (n) {
        int q = countr_zero(n);
        n &= n - 1;
        dfs(q, used, k);
    }
}
unsigned letterCells[26] {};
bool smart = false;
void fastdfs(int p, unsigned used, int k) {
    auto &t = trie[k];
    if (t.id >= 0 && seen[t.id] != epoch) {
        seen[t.id] = epoch;
        total += value[t.id];
    }
    unsigned nbrs = adj[p] & ~(used |= 1u << p);
    if (!nbrs || !t.alphabet) {
        return;
    }
    unsigned alph = t.alphabet;
    if (popcount(alph) <= 3) {
        while (alph) {
            int x = countr_zero(alph);
            alph &= alph - 1;
            unsigned cells = letterCells[x] & nbrs;
            while (cells) {
                int q = countr_zero(cells);
                cells &= cells - 1;
                fastdfs(q, used, t.child[x]);
            }
        }
    } else
        while (nbrs) {
            int q = countr_zero(nbrs);
            nbrs &= nbrs - 1;
            int next = t.child[board[q] - 'a'];
            if (next) {
                fastdfs(q, used, next);
            }
        }
}
void record(int score, const string& b) {
    scored++;
    checksum += score;
    hits += score >= cut;
    if (score > maximum) {
        maximum = score;
        nmax = 0;
        winner = b;
    }
    if (score == maximum) {
        nmax++;
    }
}
void serial(int col) {
    if (col == 4) {
        boards++;
        epoch++;
        total = 0;
        if (smart) {
            fill(letterCells, letterCells + 26, 0u);
            for (int p = 0; p < 16; p++) {
                letterCells[board[p] - 'a'] |= 1u << p;
            }
            for (int p = 0; p < 16; p++) {
                int t = trie[0].child[board[p] - 'a'];
                if (t) {
                    fastdfs(p, 0, t);
                }
            }
        } else
            for (int p = 0; p < 16; p++) {
                dfs(p, 0, 0);
            }
        record(total, board);
        return;
    }
    for (auto&s : cols[col]) {
        for (int r = 0; r < 4; r++) {
            board[4 * r + col] = s[r];
        }
        serial(col + 1);
    }
}
array<map<string, vector<string>>, 4> splits;
array<const vector<string>*, 4> chosen;
using M = array<U, 5>;
array<array<M, 26>, 16> cell{};
array<unsigned, 16> alph{};
vector<M> found;
vector<int> touched;
vector<string> layouts;
#ifdef COUNTS
long long path_calls = 0, live_prefixes = 0;
#endif
template<int K>void lanes(int p, unsigned visited, int k, M viable) {

#ifdef COUNTS
    ++path_calls;
#endif
    unsigned possible = alph[p] & trie[k].alphabet;
    visited |= 1u << p;
    while (possible) {
        int x = countr_zero(possible);
        possible &= possible - 1;
        M v{};
        U combined = 0;
        for (int i = 0; i < K; i++) {
            v[i] = viable[i] & cell[p][x][i];
            combined |= v[i];
        }
        if (!combined) {
            continue;
        }
#ifdef COUNTS
        ++live_prefixes;
#endif

        const auto& t = trie[trie[k].child[x]];
        if (t.id >= 0) {
            if (seen[t.id] != epoch) {
                touched.push_back(t.id);
                seen[t.id] = epoch;
                found[t.id] = {};
            }
            for (int i = 0; i < K; i++) {
                found[t.id][i] |= v[i];
            }
        }
        if (t.alphabet) {
            unsigned nbrs = adj[p] & ~visited;
            int child = trie[k].child[x];
            while (nbrs) {
                int q = countr_zero(nbrs);
                nbrs &= nbrs - 1;
                lanes<K>(q, visited, child, v);
            }
        }
    }
}
void make_layouts(int col) {
    if (col == 4) {
        int j = layouts.size();
        layouts.push_back(board);
        for (int p = 0; p < 16; p++) {
            int x = board[p] - 'a';
            cell[p][x][j / 64] |= U(1) << (j % 64);
            alph[p] |= 1u << x;
        }
        return;
    }
    for (auto&s : *chosen[col]) {
        for (int r = 0; r < 4; r++) {
            board[4 * r + col] = s[r];
        }
        make_layouts(col + 1);
    }
}
int maxunion = 0, minunion = 100000;
void eval(bool screen) {
    ++classes;
    epoch++;
    touched.clear();
    layouts.clear();
    alph = {};
    cell = {};
    make_layouts(0);
    boards += layouts.size();
    M full{};
    full.fill(~U(0));
    int blocks = (layouts.size() + 63) / 64;
    for (int p = 0; p < 16; p++) {
        if (blocks == 1) {
            lanes<1>(p, 0, 0, full);
        } else if (blocks == 2) {
            lanes<2>(p, 0, 0, full);
        } else if (blocks == 3) {
            lanes<3>(p, 0, 0, full);
        } else if (blocks == 5) {
            lanes<5>(p, 0, 0, full);
        } else if (blocks == 4) {
            lanes<4>(p, 0, 0, full);
        } else {
            abort();
        }
    }
    int bound = 0;
    for (int id : touched) {
        bound += value[id];
    }
    minunion = min(minunion, bound);
    maxunion = max(maxunion, bound);
    if (screen && bound < cut) {
        cutclasses++;
        skipped += layouts.size();
        return;
    }
    array<int, 320> scores{};
    for (int id : touched)
        for (int j = 0; j < blocks; j++) {
            auto m = found[id][j];
            while (m) {
                int q = countr_zero(m);
                scores[64 * j + q] += value[id];
                m &= m - 1;
            }
        }
    for (int i = 0; i < layouts.size(); i++) {
        record(scores[i], layouts[i]);
    }
}
void grouped(int c, bool screen) {
    if (c == 4) {
        eval(screen);
        return;
    }
    for (auto&[key, set] : splits[c]) {
        chosen[c] = &set;
        grouped(c + 1, screen);
    }
}
int main(int argc, char**argv) {
    if (argc < 3) {
        return 2;
    }
    auto start = Clock::now();
    string mode = argv[2];
    cut = argc > 3 ? stoi(argv[3]) : 0;
    load(argv[1]);
    found.resize(value.size());
    int a = 0, b = mode.starts_with("outer") ? 3 : mode.starts_with("alt") ? 2 : 1;
    for (int c = 0; c < 4; c++)
        for (auto&s : cols[c]) {
            string key;
            key += s[a];
            key += s[b];
            sort(key.begin(), key.end());
            if (mode.starts_with("cols")) {
                key = mode.substr(4).find(char('0' + c)) != string::npos ? s : "";
            }
            splits[c][key].push_back(s);
        }
    double setup = elapsed(start);
    smart = mode == "directfast";
    if (smart || mode == "direct") {
        serial(0);
    } else {
        grouped(0, cut > 0);
    }

#ifdef COUNTS
    cout << "calls " << path_calls << " live " << live_prefixes << " ";
#endif
    cout << "mode " << mode << " threshold " << cut << " words " << value.size() << " boards " << boards << " scored " << scored << " classes " << classes << " cutclasses " << cutclasses << " skipped " << skipped << " union_min " << minunion << " union_max " << maxunion << " best_scored " << maximum << " winner " << winner << " ties " << nmax << " hits " << hits << " checksum_scored " << checksum << " setup_s " << setup << " total_s " << elapsed(start) << "\n";
}
