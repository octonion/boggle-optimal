// Exact Boggle board-class evaluator. Build with g++ -O3 -std=c++20 lanes.cpp -o lanes.
// Usage: lanes dict rows cols movable_letters fixed_prefix lanes|serial [tail_size=4] [hint=-1] [anchor_index=0]
// Prefix cells are row-major. Last few free cells form a subproblem solved in 64-board bitsets.
#include <algorithm>
#include <array>
#include <bit>
#include <chrono>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <map>
#include <string>
#include <vector>
using namespace std;
using Mask = uint64_t;
using Clock = chrono::steady_clock;
struct Node {
    array<int, 26> next{};
    unsigned children = 0;
    int word = -1;
};
struct Solver  {
    vector<Node> trie{1};
    vector<int> scores;
    vector<int> seen;
    vector<Mask> found;
    vector<int> touched;
    vector<int> neighbors, board;
    vector<array<Mask, 26>> supports;
    vector<unsigned> letters;
    map<string, vector<array<Mask, 26>>> cache;
    int rows, cols, best = -1, nwords = 0;
    string bestboard;
    long long boards = 0, checksum = 0, domains = 0, pruned = 0;
    bool lanes;
    Solver(int r, int c): neighbors(r * c), board(r * c), supports(r * c), letters(r * c), rows(r), cols(c) {
        for (int i = 0; i < r * c; i++)
            for (int j = 0; j < r * c; j++)
                if (i != j && abs(i / c - j / c) <= 1 && abs(i % c - j % c) <= 1) {
                    neighbors[i] |= 1 << j;
                }
    }
    void dictionary(const char* path, const string& pool) {
        ifstream in(path);
        if (!in) {
            throw runtime_error("dictionary");
        }
        string w;
        int cap[26] = {};
        for (char c : pool) {
            cap[c - 'a']++;
        }
        while (in >> w) {
            int freq[26] = {};
            bool ok = w.size() >= 3;
            for (char c : w) {
                if (c < 'a' || c > 'z' || ++freq[c - 'a'] > cap[c - 'a']) {
                    ok = false;
                    break;
                }
            }
            if (!ok) {
                continue;
            }
            int t = 0;
            for (char c : w) {
                int a = c - 'a';
                if (!trie[t].next[a]) {
                    trie[t].next[a] = trie.size();
                    trie[t].children |= 1u << a;
                    trie.emplace_back();
                }
                t = trie[t].next[a];
            }
            if (trie[t].word >= 0) {
                continue;
            }
            trie[t].word = nwords++;
            scores.push_back(w.size() < 5 ? 1 : w.size() == 5 ? 2 : w.size() == 6 ? 3 : w.size() == 7 ? 5 : 11);
        }
        seen.assign(nwords, -1);
        found.resize(nwords);
    }
    int dfs(int v, int t, int used) {
        int w = trie[t].word, sum = 0;
        if (w >= 0 && seen[w] != boards) {
            seen[w] = boards;
            sum = scores[w];
        }
        unsigned n = neighbors[v] & ~used;
        while (n) {
            int k = countr_zero(n);
            n &= n - 1;
            int child = trie[t].next[board[k]];
            if (child) {
                sum += dfs(k, child, used | 1 << k);
            }
        }
        return sum;
    }
    // Walk a trie shared by all completion lanes. The path mask tracks self-avoidance.
    void dfs64(int v, int t, unsigned used, Mask alive) {
        int w = trie[t].word;
        if (w >= 0) {
            // Union all paths realizing a word before scoring it.
            if (!found[w]) {
                touched.push_back(w);
            }
            found[w] |= alive;
        }
        unsigned n = neighbors[v] & ~used;
        while (n) {
            int k = countr_zero(n);
            n &= n - 1;
            unsigned viable = trie[t].children & letters[k];
            while (viable) {
                int a = countr_zero(viable);
                viable &= viable - 1;
                Mask m = alive & supports[k][a];
                if (m) {
                    dfs64(k, trie[t].next[a], used | 1 << k, m);
                }
            }
        }
    }
    void save(int score, const string& b) {
        if (score > best) {
            best = score;
            bestboard = b;
        }
    }
    void run(string pool, const string& prefix, int cutoff, int hint) {
        int n = board.size(), start = prefix.size();
        for (int i = 0; i < start; i++) {
            board[i] = prefix[i] - 'a';
        }
        sort(pool.begin(), pool.end());
        string b = prefix + pool;
        for (;;) {
            if (!lanes) {
                for (int i = start; i < n; i++) {
                    board[i] = b[i] - 'a';
                }
                int s = 0;
                for (int i = 0; i < n; i++) {
                    int t = trie[0].next[board[i]];
                    if (t) {
                        s += dfs(i, t, 1 << i);
                    }
                }
                save(s, b);
                boards++;
                checksum += s;
                if (!next_permutation(b.begin() + start, b.end())) {
                    break;
                }
                continue;
            }
            int cut = n - cutoff;
            string tail = b.substr(cut);
            auto& masks = cache[tail];
            int count = 0;
            if (masks.empty()) {
                masks.resize(cutoff);
                string u = tail;
                do {
                    if (count >= 64) {
                        throw runtime_error("too many lanes");
                    }
                    for (int i = 0; i < cutoff; i++) {
                        masks[i][u[i] - 'a'] |= Mask(1) << count;
                    }
                    ++count;
                } while (next_permutation(u.begin(), u.end()));
            }
            Mask all = 0;
            for (Mask x : masks[0]) {
                all |= x;
            }
            count = popcount(all);
            domains++;
            for (int i = 0; i < n; i++) {
                if (i < cut) {
                    supports[i].fill(0);
                    supports[i][b[i] - 'a'] = all;
                    letters[i] = 1u << (b[i] - 'a');
                } else {
                    supports[i] = masks[i - cut];
                    letters[i] = 0;
                    for (int a = 0; a < 26; a++)
                        if (supports[i][a]) {
                            letters[i] |= 1u << a;
                        }
                }
            }
            for (int i = 0; i < n; i++) {
                unsigned choices = trie[0].children & letters[i];
                while (choices) {
                    int a = countr_zero(choices);
                    choices &= choices - 1;
                    dfs64(i, trie[0].next[a], 1 << i, supports[i][a]);
                }
            }
            // The union of words over completion lanes upper-bounds the whole class.
            int upper = 0;
            for (int w : touched) {
                upper += scores[w];
            }
            if (hint >= 0 && upper <= max(best, hint)) {
                pruned++;
                for (int w : touched) {
                    found[w] = 0;
                }
            } else {
                // Add each word score simultaneously to the selected lanes via bit-sliced counters.
                array<Mask, 16> planes{};
                for (int w : touched) {
                    unsigned value = scores[w];
                    while (value) {
                        int k = countr_zero(value);
                        value &= value - 1;
                        Mask carry = found[w];
                        while (carry) {
                            Mask c = carry & planes[k];
                            planes[k] ^= carry;
                            carry = c;
                            k++;
                        }
                    }
                    found[w] = 0;
                }
                int mx = -1, idx = -1;
                for (int j = 0; j < count; j++) {
                    int value = 0;
                    for (int k = 0; k < 16; k++) {
                        value |= ((planes[k] >> j) & 1) << k;
                    }
                    checksum += value;
                    if (value > mx) {
                        mx = value;
                        idx = j;
                    }
                }
                if (mx > best) {
                    string u = tail;
                    for (int j = 0; j < idx; j++) {
                        next_permutation(u.begin(), u.end());
                    }
                    save(mx, b.substr(0, cut) + u);
                }
            }
            touched.clear();
            boards += count;
            reverse(b.begin() + cut, b.end());
            if (!next_permutation(b.begin() + start, b.end())) {
                break;
            }
        }
    }
};
int main(int argc, char** argv) {
    if (argc < 7) {
        throw runtime_error("usage: lanes dict rows cols movable_letters fixed_prefix lanes|serial [tail_size] [hint] [anchor]");
    }
    int r = stoi(argv[2]), c = stoi(argv[3]);
    string pool = argv[4], prefix = argv[5];
    if (r < 1 || c < 1 || r * c > 16) {
        throw runtime_error("supported board size is 1..16 squares");
    }
    if ((pool + prefix).find_first_not_of("abcdefghijklmnoprstuvwxyz") != string::npos) {
        throw runtime_error("benchmark boards require lowercase tiles other than Qu");
    }
    auto t = Clock::now();
    Solver s(r, c);
    if (pool.size() + prefix.size() != r * c) {
        throw runtime_error("board length");
    }
    int anchor = argc > 9 ? stoi(argv[9]) : 0;
    if (anchor < 0 || anchor >= r * c) {
        throw runtime_error("anchor outside grid");
    }
    if (anchor) {
        int n = r * c;
        auto old = s.neighbors;
        auto remap = [&](int v) {
            return v == 0 ? anchor : v == anchor ? 0 : v;
        };
        for (int i = 0; i < n; i++) {
            s.neighbors[i] = 0;
            for (int j = 0; j < n; j++)
                if (old[remap(i)] & (1 << remap(j))) {
                    s.neighbors[i] |= 1 << j;
                }
        }
    }
    s.lanes = string(argv[6]) == "lanes";
    s.dictionary(argv[1], pool + prefix);
    int cut = argc > 7 ? stoi(argv[7]) : 4, hint = argc > 8 ? stoi(argv[8]) : -1;
    if (s.lanes && (cut < 1 || cut > (int)pool.size())) {
        throw runtime_error("invalid tail size");
    }
    s.run(pool, prefix, cut, hint);
    if (!s.bestboard.empty()) {
        swap(s.bestboard[0], s.bestboard[anchor]);
    }
    cout << "eligible=" << s.nwords << " boards=" << s.boards << " checksum=" << s.checksum << " best=" << s.best << " board=" << s.bestboard << " groups=" << s.domains << " pruned=" << s.pruned << " seconds=" << chrono::duration<double>(Clock::now() - t).count() << "\n";
}
