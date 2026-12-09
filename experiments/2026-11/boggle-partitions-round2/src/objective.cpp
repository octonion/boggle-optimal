// Exact Boggle optimization by assigning physical tiles and rejecting nonedges.
// Build: c++ -O3 -march=native -std=c++20 adjacency.cpp -o adjacency
// Fixed inventory (tile placement order is the supplied string):
//   ./adjacency fixed DICTIONARY ROWS COLS ORDER [--no-prune]
// Search all inventories in a census file, including all threshold ties:
//   ./adjacency census DICTIONARY ROWS COLS SORTED_INVENTORY_FILE THRESHOLD [SHARD SHARDS]
// The census file has one sorted, lowercase tile string and its exact
// inventory-only score bound per line. SHARD is zero-based. A q tile means Qu.
#include <algorithm>
#include <array>
#include <bit>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <functional>
#include <iostream>
#include <limits>
#include <map>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

using Bits = std::uint64_t;
using Clock = std::chrono::steady_clock;
using std::string;
using std::vector;

struct Word {
    string tiles;
    int score;
};
using Dictionary = std::unordered_map<string, vector<Word>>;

int boggle_score(std::size_t n) {
    if (n < 3) {
        return 0;
    }
    if (n <= 4) {
        return 1;
    }
    if (n == 5) {
        return 2;
    }
    if (n == 6) {
        return 3;
    }
    if (n == 7) {
        return 5;
    }
    return 11;
}

Dictionary load_dictionary(const string& file, std::size_t area) {
    std::ifstream in(file);
    if (!in) {
        throw std::runtime_error("cannot open dictionary: " + file);
    }
    Dictionary result;
    string word;
    while (in >> word) {
        if (word.size() < 3) {
            continue;
        }
        string tiles;
        bool valid = true;
        for (std::size_t i = 0; i < word.size(); ++i) {
            char c = word[i];
            if (c < 'a' || c > 'z') {
                throw std::runtime_error("expected lowercase dictionary: " + word);
            }
            if (c == 'q' && (++i == word.size() || word[i] != 'u')) {
                valid = false;
                break;
            }
            tiles.push_back(c);
        }
        if (!valid || tiles.size() > area) {
            continue;
        }
        string sorted = tiles;
        std::sort(sorted.begin(), sorted.end());
        result[sorted].push_back({tiles, boggle_score(word.size())});
    }
    // ENABLE2K is unique, but a duplicate line in another input must not score.
    for (auto& [key, entries] : result) {
        std::sort(entries.begin(), entries.end(),
        [](const Word & a, const Word & b) {
            return a.tiles < b.tiles;
        });
        entries.erase(std::unique(entries.begin(), entries.end(),
        [](const Word & a, const Word & b) {
            return a.tiles == b.tiles;
        }),
        entries.end());
    }
    return result;
}

// The geometry and its symmetries are independent of the letter inventory.
struct Geometry {
    int size;
    vector<unsigned> adjacent;
    vector<vector<int>> orbit_min;
    vector<vector<unsigned>> stabilizer;

    Geometry(int rows, int cols) : size(rows * cols), adjacent(size) {
        for (int p = 0; p < size; ++p)
            for (int q = 0; q < size; ++q)
                if (p != q && std::abs(p / cols - q / cols) <= 1
                        && std::abs(p % cols - q % cols) <= 1) {
                    adjacent[p] |= 1u << q;
                }

        vector<vector<int>> maps;
        for (int flips = 0; flips < 4; ++flips) {
            for (int transpose = 0; transpose <= (rows == cols); ++transpose) {
                vector<int> map;
                for (int p = 0; p < size; ++p) {
                    int r = p / cols, c = p % cols;
                    if (transpose) {
                        std::swap(r, c);
                    }
                    if (flips & 1) {
                        r = rows - 1 - r;
                    }
                    if (flips & 2) {
                        c = cols - 1 - c;
                    }
                    map.push_back(r * cols + c);
                }
                maps.push_back(std::move(map));
            }
        }
        unsigned subsets = 1u << maps.size();
        orbit_min.assign(subsets, vector<int>(size));
        stabilizer.assign(subsets, vector<unsigned>(size));
        for (unsigned s = 0; s < subsets; ++s) {
            for (int p = 0; p < size; ++p) {
                orbit_min[s][p] = p;
                for (std::size_t j = 0; j < maps.size(); ++j) {
                    if (!(s & (1u << j))) {
                        continue;
                    }
                    orbit_min[s][p] = std::min(orbit_min[s][p], maps[j][p]);
                    if (maps[j][p] == p) {
                        stabilizer[s][p] |= 1u << j;
                    }
                }
            }
        }
    }
};

vector<string> subinventories(string bag) {
    std::sort(bag.begin(), bag.end());
    vector<string> result{""};
    for (std::size_t i = 0; i < bag.size();) {
        std::size_t j = i + 1, old_size = result.size();
        while (j < bag.size() && bag[j] == bag[i]) {
            ++j;
        }
        for (std::size_t h = 1; h <= j - i; ++h)
            for (std::size_t k = 0; k < old_size; ++k) {
                result.push_back(result[k] + string(h, bag[i]));
            }
        i = j;
    }
    return result;
}

// Path order is the spelling order. Each entry is an index of a named tile.
// Different occurrences of the same letter may use different named tiles.
using Path = vector<int>;
using Witnesses = vector<Path>;
void make_witnesses(const string& word, const string& bag, unsigned used,
                    Path& path, Witnesses& out) {
    if (path.size() == word.size()) {
        out.push_back(path);
        return;
    }
    for (int k = 0; k < int(bag.size()); ++k) {
        if ((used & (1u << k)) || word[path.size()] != bag[k]) {
            continue;
        }
        path.push_back(k);
        make_witnesses(word, bag, used | (1u << k), path, out);
        path.pop_back();
    }
}

struct Block {
    std::size_t offset;
    std::size_t witness_count;
    int score;
};
struct Stats {
    std::uint64_t nodes = 0, leaves = 0, cuts = 0, hits = 0;
    int best = -1;
    string winner;
};

int mode = 0, side = 0, pivot = 0;
unsigned charmask = 0, maskB = 0;
bool part(const string &s) {
    const auto has = [](char c) {
        return bool(charmask >> (c - 'a') & 1);
    };
    const int m = s.size();
    const char x = s.front(), y = s.back();
    switch (mode) {
    case 1:
        return has(x);
    case 2:
        return has(y);
    case 3:
        return std::any_of(s.begin(), s.end(), has);
    case 4:
        return has(x) || has(y);
    case 5:
        return has(std::min(x, y));
    case 6:
        return has(s[(m - 1) / 2]);
    case 7:
        return has(std::min(s[(m - 1) / 2], s[m / 2]));
    case 8:
        return has(s[1]);
    case 9:
        return has(s[m - 2]);
    case 10:
        return has(x) != has(y);
    case 11:
        return std::count_if(s.begin(), s.end(), has) >= 2;
    case 12:
        return m >= pivot;
    case 29:
        return has(x) != bool(maskB >> (y - 'a') & 1);
    case 30:
        return has(x) || bool(maskB >> (y - 'a') & 1);
    case 31:
        return has(x) != bool(maskB >> (s[(m - 1) / 2] - 'a') & 1);
    case 14:
        return has(std::max(x, y));
    case 15:
        return has(std::max(s[(m - 1) / 2], s[m / 2]));
    case 16:
        return has(x) == (m % 2);
    case 17:
        return has(y) == (m % 2);
    case 18: {
        unsigned n = 0;
        for (int i = 1; i < m; i++) {
            n += has(s[i]) && has(s[i - 1]);
        }
        return n & 1;
    }
    case 19: {
        unsigned n = 0;
        for (int i = 1; i < m; i++) {
            n += has(s[i]) && has(s[i - 1]);
        }
        return n > 0;
    }
    case 20: {
        unsigned n = 0;
        for (int i = 0; i < m; i += 2) {
            n += has(s[i]);
        }
        return n & 1;
    }
    case 21: {
        unsigned n = 0;
        for (int i = 1; i < m - 1; i++) {
            n += has(s[i]);
        }
        return n & 1;
    }
    case 22:
        return has(x) != has(s[(m - 1) / 2]);
    case 23:
        return has(y) != has(s[(m - 1) / 2]);
    case 24:
        return unsigned(charmask) >> (m - 3) & 1;
    case 25:
        return has(s[(m - 1) / 2]) != (m % 2);
    case 26:
        return has(s[1]) != has(s[m - 2]);
    case 27:
        return has(s[1]) != has(y);
    case 28:
        return has(s[m - 2]) != has(x);
    case 13:
        return std::count_if(s.begin(), s.end(), has) % 2;
    default:
        return false;
    }
}
class Solver {
  public:
    Solver(const Geometry& geometry, const Dictionary& dict, string inventory,
           int cutoff, bool allow_prune)
        : geom(geometry), bag(std::move(inventory)), threshold(cutoff), prune(allow_prune),
          position(geom.size), preceding_twin(geom.size, -1) {
        if (bag.size() != std::size_t(geom.size) ||
                bag.find_first_not_of("abcdefghijklmnopqrstuvwxyz") != string::npos) {
            throw std::runtime_error("invalid inventory: " + bag);
        }
        for (int d = 0; d < geom.size; ++d)
            for (int j = 0; j < d; ++j)
                if (bag[j] == bag[d]) {
                    preceding_twin[d] = j;
                }
        build_masks(dict);
    }

    int inventory_bound = 0;
    int eligible = 0;

    Stats run() {
        visit(0, 0, unsigned(geom.orbit_min.size() - 1));
        return stats;
    }

  private:
    const Geometry& geom;
    string bag;
    int threshold;  // -1 maximizes from scratch; otherwise retain every qualifying leaf
    bool prune;
    vector<int> position, preceding_twin;
    vector<Block> blocks;
    vector<vector<Bits>> kill, live;
    Stats stats;

    void build_masks(const Dictionary& dict) {
        // A block packs up to 64 words with the same score and witness count.
        // Bit b in plane h is word b's h-th witness. OR planes before scoring.
        using GroupKey = std::pair<int, std::size_t>;
        std::map<GroupKey, vector<Witnesses>> groups;
        for (const string& key : subinventories(bag)) {
            auto it = dict.find(key);
            if (it == dict.end()) {
                continue;
            }
            for (const Word& w : it->second) {
                if (mode && part(w.tiles) != side) {
                    continue;
                }
                Witnesses all;
                Path path;
                make_witnesses(w.tiles, bag, 0, path, all);
                if (all.empty()) {
                    throw std::logic_error("inventory lookup mismatch");
                }
                groups[ {w.score, all.size()}].push_back(std::move(all));
                inventory_bound += w.score;
                ++eligible;
            }
        }
        std::size_t width = 0;
        for (const auto& [key, words] : groups)
            for (std::size_t i = 0; i < words.size(); i += 64) {
                blocks.push_back({width, key.second, key.first});
                width += key.second;
            }
        live.assign(geom.size + 1, vector<Bits>(width));
        vector<vector<Bits>> edge(geom.size * geom.size, vector<Bits>(width));
        std::size_t block_index = 0;
        for (const auto& [key, words] : groups) {
            for (std::size_t i = 0; i < words.size(); i += 64) {
                const Block& b = blocks[block_index++];
                std::size_t count = std::min(std::size_t(64), words.size() - i);
                for (std::size_t word = 0; word < count; ++word) {
                    Bits bit = Bits(1) << word;
                    for (std::size_t h = 0; h < b.witness_count; ++h) {
                        const Path& path = words[i + word][h];
                        std::size_t plane = b.offset + h;
                        live[0][plane] |= bit;
                        for (std::size_t j = 1; j < path.size(); ++j) {
                            int p = path[j - 1], q = path[j];
                            edge[std::max(p, q) * geom.size + std::min(p, q)][plane] |= bit;
                        }
                    }
                }
            }
        }
        // Nonedge mask S gives exactly the newly forbidden witnesses when
        // tile d is nonadjacent to the previously placed tile IDs in S.
        kill.resize(geom.size);
        for (int d = 0; d < geom.size; ++d) {
            std::size_t count = std::size_t(1) << d;
            if (width > kill[d].max_size() / count) {
                throw std::length_error("inventory table exceeds addressable space");
            }
            kill[d].assign(count * width, 0);
            for (unsigned s = 1; s < count; ++s) {
                std::size_t previous = (s & (s - 1)) * width;
                int id = std::countr_zero(s);
                const auto& next = edge[d * geom.size + id];
                for (std::size_t k = 0; k < width; ++k) {
                    kill[d][s * width + k] = kill[d][previous + k] | next[k];
                }
            }
        }
    }

    int bound(const vector<Bits>& state) const {
        int total = 0;
        for (const Block& b : blocks) {
            Bits words = state[b.offset];
            for (std::size_t h = 1; h < b.witness_count; ++h) {
                words |= state[b.offset + h];
            }
            total += b.score * std::popcount(words);
        }
        return total;
    }

    string board() const {
        string result(geom.size, ' ');
        for (int j = 0; j < geom.size; ++j) {
            result[position[j]] = bag[j];
        }
        return result;
    }

    void visit(int d, unsigned occupied, unsigned symmetry) {
        for (int p = 0; p < geom.size; ++p) {
            if (occupied & (1u << p)) {
                continue;
            }
            // A lex-minimal position tuple under both symmetry and equal-tile
            // swaps satisfies both tests. Some geometric copies can survive.
            if (preceding_twin[d] >= 0 && p <= position[preceding_twin[d]]) {
                continue;
            }
            if (geom.orbit_min[symmetry][p] != p) {
                continue;
            }
            position[d] = p;
            unsigned nonneighbors = 0;
            for (int j = 0; j < d; ++j)
                if (!(geom.adjacent[p] & (1u << position[j]))) {
                    nonneighbors |= 1u << j;
                }
            const auto& parent = live[d];
            auto& child = live[d + 1];
            std::size_t offset = nonneighbors * parent.size();
            for (std::size_t k = 0; k < parent.size(); ++k) {
                child[k] = parent[k] & ~kill[d][offset + k];
            }
            ++stats.nodes;
            bool leaf = d + 1 == geom.size;
            int score = (prune || leaf) ? bound(child) : 0;
            if (leaf) {
                ++stats.leaves;
                if (threshold >= 0 && score >= threshold) {
                    ++stats.hits;
                    std::cout << "hit " << bag << ' ' << board() << ' ' << score << '\n';
                }
                if (score > stats.best) {
                    stats.best = score;
                    stats.winner = board();
                }
            } else if (prune && (threshold >= 0 ? score < threshold : score <= stats.best)) {
                ++stats.cuts;
            } else {
                visit(d + 1, occupied | (1u << p), geom.stabilizer[symmetry][p]);
            }
        }
    }
};


#include <iomanip>
#include <set>
using namespace std;
struct Result {
    int best, nword, bagbound;
    long long nodes;
    double us;
};
Result solve(const Geometry&g, const Dictionary&dict, const string&order) {
    auto t = Clock::now();
    Solver search(g, dict, order, -1, true);
    auto r = search.run();
    return {r.best, search.eligible, search.inventory_bound, (long long)r.nodes, chrono::duration<double, micro>(Clock::now() - t).count()};
}
int main(int argc, char**argv) {
    if (argc < 4) {
        cerr << "objective DICT columns bagfile [rule specs file] [repeats] (bagfile has bag [bound])\n";
        return 2;
    }
    int cols = stoi(argv[2]), reps = argc > 5 ? stoi(argv[5]) : 1;
    Geometry g(3, cols);
    auto dict = load_dictionary(argv[1], 3 * cols);
    ifstream in(argv[3]);
    string line;
    while (getline(in, line)) {
        auto bag = line.substr(0, line.find(' '));
        if (bag.empty()) {
            continue;
        }
        string order = bag;
        const string pr = "esatirnoldugchmpbyfkwvxzjq";
        stable_sort(order.begin(), order.end(), [&](char a, char b) {
            return pr.find(a) < pr.find(b);
        });
        vector<pair<int, string>> rules;
        if (argc > 4) {
            ifstream rs(argv[4]);
            string a;
            int m;
            while (rs >> m >> a) {
                rules.emplace_back(m, a);
            }
        } else {
            string alph = bag;
            sort(alph.begin(), alph.end());
            alph.erase(unique(alph.begin(), alph.end()), alph.end());
            for (int m = 1; m <= 13; m++) {
                if (m == 12) {
                    for (int l = 4; l <= 8; l++) {
                        rules.emplace_back(m, to_string(l));
                    }
                    continue;
                }
                for (int j = 1; j < (1 << alph.size()) - 1; j++) {
                    if (__builtin_popcount((unsigned)j) > 3) {
                        continue;
                    }
                    string key;
                    for (int k = 0; k < alph.size(); k++)
                        if (j >> k & 1) {
                            key += alph[k];
                        }
                    rules.emplace_back(m, key);
                }
            }
        }
        for (int rep = 0; rep < reps; rep++) {
            mode = 0;
            auto direct = solve(g, dict, order);
            cout << "direct " << bag << " " << rep << " " << direct.best << " " << direct.nodes << " " << direct.us << "\n";
            for (auto &[m, letters] : rules) {
                mode = m;
                charmask = maskB = 0;
                pivot = 0;
                if (m == 12) {
                    pivot = stoi(letters);
                } else {
                    bool second = false;
                    for (char x : letters) {
                        if (x == '+') {
                            second = true;
                            continue;
                        }
                        (second ? maskB : charmask) |= 1u << (x - 'a');
                    }
                }
                side = 0;
                auto a = solve(g, dict, order);
                side = 1;
                auto b = solve(g, dict, order);
                cout << "split " << bag << " " << rep << " " << m << " " << letters << " " << a.best + b.best - direct.best << " " << a.best << " " << b.best << " " << a.nword << " " << b.nword << " " << a.nodes + b.nodes << " " << a.us + b.us << "\n";
            }
            cout.flush();
        }
    }
}
