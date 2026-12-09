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
    if (n < 3) return 0;
    if (n <= 4) return 1;
    if (n == 5) return 2;
    if (n == 6) return 3;
    if (n == 7) return 5;
    return 11;
}

Dictionary load_dictionary(const string& file, std::size_t area) {
    std::ifstream in(file);
    if (!in) throw std::runtime_error("cannot open dictionary: " + file);
    Dictionary result;
    string word;
    while (in >> word) {
        if (word.size() < 3) continue;
        string tiles;
        bool valid = true;
        for (std::size_t i = 0; i < word.size(); ++i) {
            char c = word[i];
            if (c < 'a' || c > 'z')
                throw std::runtime_error("expected lowercase dictionary: " + word);
            if (c == 'q' && (++i == word.size() || word[i] != 'u')) {
                valid = false;
                break;
            }
            tiles.push_back(c);
        }
        if (!valid || tiles.size() > area) continue;
        string sorted = tiles;
        std::sort(sorted.begin(), sorted.end());
        result[sorted].push_back({tiles, boggle_score(word.size())});
    }
    // ENABLE2K is unique, but a duplicate line in another input must not score.
    for (auto& [key, entries] : result) {
        std::sort(entries.begin(), entries.end(),
                  [](const Word& a, const Word& b) { return a.tiles < b.tiles; });
        entries.erase(std::unique(entries.begin(), entries.end(),
                         [](const Word& a, const Word& b) { return a.tiles == b.tiles; }),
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
                           && std::abs(p % cols - q % cols) <= 1)
                    adjacent[p] |= 1u << q;

        vector<vector<int>> maps;
        for (int flips = 0; flips < 4; ++flips) {
            for (int transpose = 0; transpose <= (rows == cols); ++transpose) {
                vector<int> map;
                for (int p = 0; p < size; ++p) {
                    int r = p / cols, c = p % cols;
                    if (transpose) std::swap(r, c);
                    if (flips & 1) r = rows - 1 - r;
                    if (flips & 2) c = cols - 1 - c;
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
                    if (!(s & (1u << j))) continue;
                    orbit_min[s][p] = std::min(orbit_min[s][p], maps[j][p]);
                    if (maps[j][p] == p) stabilizer[s][p] |= 1u << j;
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
        while (j < bag.size() && bag[j] == bag[i]) ++j;
        for (std::size_t h = 1; h <= j-i; ++h)
            for (std::size_t k = 0; k < old_size; ++k)
                result.push_back(result[k] + string(h, bag[i]));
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
        if ((used & (1u << k)) || word[path.size()] != bag[k]) continue;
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

int stageMode=0; long long earlyNodes=0;
class Solver {
public:
    Solver(const Geometry& geometry, const Dictionary& dict, string inventory,
           int cutoff, bool allow_prune)
        : geom(geometry), bag(std::move(inventory)), threshold(cutoff), prune(allow_prune),
          position(geom.size), preceding_twin(geom.size, -1) {
        if (bag.size() != std::size_t(geom.size) ||
            bag.find_first_not_of("abcdefghijklmnopqrstuvwxyz") != string::npos)
            throw std::runtime_error("invalid inventory: " + bag);
        for (int d = 0; d < geom.size; ++d)
            for (int j = 0; j < d; ++j)
                if (bag[j] == bag[d]) preceding_twin[d] = j;
        build_masks(dict);
        if(stageMode){
            for(const Block& b:blocks){ bool useEarly=stageMode==1 || (stageMode==2 ? b.witness_count==1 : stageMode==3 ? b.score>=3 : stageMode==4 ? b.score<=2 : stageMode==5 ? b.witness_count<=2 : b.score==1);
                (useEarly?early:late).push_back(b);}
            lateUpper.resize(geom.size+1);for(auto&b:late)lateUpper[0]+=b.score*std::popcount(live[0][b.offset]);
        }
    }

    int inventory_bound = 0;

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
    Stats stats; vector<Block> early,late; vector<int> lateUpper;

    void build_masks(const Dictionary& dict) {
        // A block packs up to 64 words with the same score and witness count.
        // Bit b in plane h is word b's h-th witness. OR planes before scoring.
        using GroupKey = std::pair<int, std::size_t>;
        std::map<GroupKey, vector<Witnesses>> groups;
        for (const string& key : subinventories(bag)) {
            auto it = dict.find(key);
            if (it == dict.end()) continue;
            for (const Word& w : it->second) {
                Witnesses all;
                Path path;
                make_witnesses(w.tiles, bag, 0, path, all);
                if (all.empty()) throw std::logic_error("inventory lookup mismatch");
                groups[{w.score, all.size()}].push_back(std::move(all));
                inventory_bound += w.score;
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
                            int p = path[j-1], q = path[j];
                            edge[std::max(p,q) * geom.size + std::min(p,q)][plane] |= bit;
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
            if (width > kill[d].max_size() / count)
                throw std::length_error("inventory table exceeds addressable space");
            kill[d].assign(count * width, 0);
            for (unsigned s = 1; s < count; ++s) {
                std::size_t previous = (s & (s - 1)) * width;
                int id = std::countr_zero(s);
                const auto& next = edge[d * geom.size + id];
                for (std::size_t k = 0; k < width; ++k)
                    kill[d][s * width + k] = kill[d][previous + k] | next[k];
            }
        }
    }

    int bound(const vector<Bits>& state) const {
        int total = 0;
        for (const Block& b : blocks) {
            Bits words = state[b.offset];
            for (std::size_t h = 1; h < b.witness_count; ++h)
                words |= state[b.offset + h];
            total += b.score * std::popcount(words);
        }
        return total;
    }

    string board() const {
        string result(geom.size, ' ');
        for (int j = 0; j < geom.size; ++j) result[position[j]] = bag[j];
        return result;
    }

    void visit(int d, unsigned occupied, unsigned symmetry) {
        for (int p = 0; p < geom.size; ++p) {
            if (occupied & (1u << p)) continue;
            // A lex-minimal position tuple under both symmetry and equal-tile
            // swaps satisfies both tests. Some geometric copies can survive.
            if (preceding_twin[d] >= 0 && p <= position[preceding_twin[d]]) continue;
            if (geom.orbit_min[symmetry][p] != p) continue;
            position[d] = p;
            unsigned nonneighbors = 0;
            for (int j = 0; j < d; ++j)
                if (!(geom.adjacent[p] & (1u << position[j])))
                    nonneighbors |= 1u << j;
            const auto& parent = live[d];
            auto& child = live[d+1];
            std::size_t offset = nonneighbors * parent.size();
            ++stats.nodes;
            bool leaf=d+1==geom.size;
            int score=0;
            if(!stageMode){
                for(std::size_t k=0;k<parent.size();++k)child[k]=parent[k]&~kill[d][offset+k];
                score=(prune||leaf)?bound(child):0;
            } else {
                auto calc=[&](const vector<Block>& group){int sum=0;for(auto &b:group){auto i=b.offset;Bits v=child[i]=parent[i]&~kill[d][offset+i];for(unsigned h=1;h<b.witness_count;h++){i++;v|=(child[i]=parent[i]&~kill[d][offset+i]);}sum+=b.score*std::popcount(v);}return sum;};
                score=calc(early);
                if(!leaf && !late.empty() && prune && (threshold>=0 ? score+lateUpper[d]<threshold : score+lateUpper[d]<=stats.best)){++stats.cuts;++earlyNodes;continue;}
                lateUpper[d+1]=calc(late);score+=lateUpper[d+1];
            }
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
                visit(d+1, occupied | (1u << p), geom.stabilizer[symmetry][p]);
            }
        }
    }
};

int main(int argc, char** argv) try {
    if (argc < 6) throw std::runtime_error("see CLI usage at the top of adjacency.cpp");
    if(auto x=std::getenv("STAGE"))stageMode=std::atoi(x);
    auto start = Clock::now();
    string mode = argv[1];
    int rows = std::stoi(argv[3]), cols = std::stoi(argv[4]);
    if (rows != 3 || (cols != 3 && cols != 4)) throw std::runtime_error("expected 3x3 or 3x4");
    Geometry geom(rows, cols);
    Dictionary dict = load_dictionary(argv[2], geom.size);
    if (mode == "fixed") {
        bool prune = argc == 6;
        if (!prune && (argc != 7 || string(argv[6]) != "--no-prune"))
            throw std::runtime_error("invalid fixed arguments");
        Solver solve(geom, dict, argv[5], -1, prune);
        Stats s = solve.run();
        std::cout << "best " << s.best << " board " << s.winner << " nodes " << s.nodes
                  << " leaves " << s.leaves << " cuts " << s.cuts << '\n';
    } else if (mode == "census") {
        if (argc != 7 && argc != 9) throw std::runtime_error("invalid census arguments");
        int cutoff = std::stoi(argv[6]), shard = 0, shards = 1;
        if (argc == 9) { shard = std::stoi(argv[7]); shards = std::stoi(argv[8]); }
        if (cutoff < 0 || shard < 0 || shard >= shards)
            throw std::runtime_error("invalid threshold or shard index");
        std::ifstream in(argv[5]);
        if (!in) throw std::runtime_error("cannot open census file");
        string bag;
        int expected;
        std::uint64_t line = 0, bags = 0;
        Stats total;
        const string priority = "esatirnoldugchmpbyfkwvxzjq";
        while (in >> bag) {
            if (!(in >> expected)) throw std::runtime_error("missing census bound");
            if (line++ % shards != unsigned(shard)) continue;
            std::stable_sort(bag.begin(), bag.end(),
                [&](char x, char y) { return priority.find(x) < priority.find(y); });
            Solver solve(geom, dict, bag, cutoff, true);
            if (expected != solve.inventory_bound)
                throw std::runtime_error("census mismatch: " + bag);
            Stats s = solve.run();
            ++bags;
            total.nodes += s.nodes; total.leaves += s.leaves;
            total.cuts += s.cuts; total.hits += s.hits;
        }
        std::cout << "bags " << bags << " nodes " << total.nodes << " leaves " << total.leaves
                  << " cuts " << total.cuts << " hits " << total.hits << '\n';
    } else {
        throw std::runtime_error("unknown mode: " + mode);
    }
    std::cout << "early " << earlyNodes << "\n";
    std::cout << "seconds " << std::chrono::duration<double>(Clock::now() - start).count() << '\n';
    return 0;
} catch (const std::exception& ex) {
    std::cerr << ex.what() << '\n';
    return 1;
}
