#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

using namespace std;
using Clock = chrono::steady_clock;
const int K = 7;
bool vowel(char c) {
    return string("aeiou").find(c) != string::npos;
}
struct Node {
    int next[26] {}, term = -1;
};
struct Word {
    int score;
    uint8_t b[K];
};
vector<Node> trie(1);
vector<Word> words;
vector<int> adj[16], last;
string board;
int epoch = 0, sumv[K][4] {}, score = 0;
bool pestle = false;
int pestle_id = -1;
void dfs(int cell, int used, int n) {
    int child = trie[n].next[board[cell] - 'a'];
    if (!child) {
        return;
    }
    int w = trie[child].term;
    if (w >= 0 && last[w] != epoch) {
        last[w] = epoch;
        auto &p = words[w];
        score += p.score;
        for (int k = 0; k < K; k++) {
            sumv[k][p.b[k]] += p.score;
        }
        if (w == pestle_id) {
            pestle = true;
        }
    }
    used |= 1 << cell;
    for (int x : adj[cell])
        if (!(used >> x & 1)) {
            dfs(x, used, child);
        }
}
int main(int argc, char**argv) {
    if (argc < 4 || argc > 5) {
        cerr << "blocks DICTIONARY WIDTH INVENTORY [PREFIX]\n";
        return 2;
    }
    auto start = Clock::now();
    int width = stoi(argv[2]);
    string inventory = argv[3], prefix = argc >= 5 ? argv[4] : "";
    string tail = inventory;
    sort(tail.begin(), tail.end());
    for (char c : prefix) {
        tail.erase(tail.find(c), 1);
    }
    int N = inventory.size(), height = N / width;
    vector<int>target(26);
    for (char c : inventory) {
        target[c - 'a']++;
    }
    for (int i = 0; i < N; i++)
        for (int j = 0; j < N; j++)
            if (i != j && abs(i / width - j / width) <= 1 && abs(i % width - j % width) <= 1) {
                adj[i].push_back(j);
            }
    ifstream f(argv[1]);
    string s;
    while (f >> s) {
        if (s.size() < 3 || s.size() > N) {
            continue;
        }
        vector<int>count(26);
        bool good = true;
        for (char a : s)
            if (++count[a - 'a'] > target[a - 'a']) {
                good = false;
            }
        if (!good) {
            continue;
        }
        int n = 0;
        for (char a : s) {
            int idx = a - 'a';
            if (!trie[n].next[idx]) {
                trie[n].next[idx] = trie.size();
                trie.emplace_back();
            }
            n = trie[n].next[idx];
        }
        if (trie[n].term != -1) {
            continue;
        }
        unsigned hash = 2166136261U;
        for (char a : s) {
            hash = (hash ^ (unsigned char)a) * 16777619U;
        }
        hash ^= hash >> 16;
        int val = s.size() <= 4 ? 1 : s.size() == 5 ? 2 : s.size() == 6 ? 3 : s.size() == 7 ? 5 : 11;
        Word w{val, {(uint8_t)!vowel(s.front()), (uint8_t)!vowel(s.back()), (uint8_t)(s.size() > 5), (uint8_t)(hash % 2), (uint8_t)(hash % 4), (uint8_t)(s.front() > 'm'), (uint8_t)(s.find_first_of("dp") != string::npos)}};
        trie[n].term = words.size();
        if (s == "pestle") {
            pestle_id = words.size();
        }
        words.push_back(w);
    }
    last.assign(words.size(), -1);
    array<int, 65536> maskStats{};
    const int conds = 4;
    struct Agg {
        int blocks[K][4] {}, maxScore = 0, count = 0;
    };
    vector<vector<Agg>> table(conds);
    table[0].resize(1);
    table[1].resize(26);
    table[2].resize(1 << N);
    table[3].resize(2);
    int best[16] {}, vcount[16] {};
    string bestBoard[16];
    int nearest = 0;
    long long checksum = 0;
    do {
        board = prefix + tail;
        epoch++;
        score = 0;
        for (auto&r : sumv) {
            fill(r, r + 4, 0);
        }
        pestle = false;
        for (int i = 0; i < N; i++) {
            dfs(i, 0, 0);
        }
        int m = 0;
        for (int i = 0; i < N; i++) {
            m |= int(vowel(board[i])) << i;
        }
        int d = 100;
        for (int axis = 0; axis < 2; axis++)
            for (int p = 0; p < 2; p++) {
                int wrong = 0;
                for (int i = 0; i < N; i++) {
                    wrong += bool((m >> i) & 1) != (((axis ? i % width : i / width) & 1) == p);
                }
                d = min(d, wrong);
            }
        vcount[d]++;
        if (score > best[d]) {
            best[d] = score;
            bestBoard[d] = board;
        }
        checksum += score;
        int middle = (height / 2) * width + (width - 1) / 2;
        int keys[conds] = {0, board[middle] - 'a', m, pestle};
        for (int c = 0; c < conds; c++) {
            auto &t = table[c][keys[c]];
            t.maxScore = max(t.maxScore, score);
            t.count++;
            for (int k = 0; k < K; k++)
                for (int b = 0; b < 4; b++) {
                    t.blocks[k][b] = max(t.blocks[k][b], sumv[k][b]);
                }
        }
    } while (next_permutation(tail.begin(), tail.end()));
    cout << "boards " << epoch << " words " << words.size() << " checksum " << checksum << " runtime " << chrono::duration<double>(Clock::now() - start).count() << "\n";
    for (int d = 0; d < 16; d++)
        if (vcount[d]) {
            cout << "stripe_error " << d << " count " << vcount[d] << " maximum " << best[d] << " board " << bestBoard[d] << "\n";
        }
    for (int c = 0; c < conds; c++) {
        int upper[K] {}, alive[K] {}, classes = 0;
        long long survivingBoards[K] {};
        int optimum = *max_element(best, best + 16);
        for (int key = 0; key < (int)table[c].size(); key++) {
            auto &t = table[c][key];
            if (!t.count) {
                continue;
            }
            classes++;
            for (int k = 0; k < K; k++) {
                int sum = 0;
                for (int x : t.blocks[k]) {
                    sum += x;
                }
                upper[k] = max(upper[k], sum);
                if (sum > optimum) {
                    alive[k]++;
                    survivingBoards[k] += t.count;
                }
            }
            if (c == 0 || c == 3) {
                cout << "condition " << c << " key " << key << " max " << t.maxScore << " initial_parts " << t.blocks[0][0] << " " << t.blocks[0][1] << "\n";
            }
        }
        cout << "condition " << c << " classes " << classes << " bounds";
        for (int u : upper) {
            cout << " " << u;
        }
        cout << "\nexceed_classes";
        for (int n : alive) {
            cout << " " << n;
        }
        cout << "\nexceed_boards";
        for (auto n : survivingBoards) {
            cout << " " << n;
        }
        cout << "\n";
    }
}
