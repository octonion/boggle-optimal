// Exact search over a fixed inventory or a family with one variable, previously absent tile.
#include <algorithm>
#include <array>
#include <bit>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <map>
#include <numeric>
#include <sstream>
#include <stdexcept>
#include <string>
#include <tuple>
#include <unordered_map>
#include <vector>
using namespace std;
using Bits = uint64_t;
using Clock = chrono::steady_clock;
constexpr int maxn = 12;
constexpr char priority[] = "esatirnoldugchmpbyfkwvxzjq";
struct Entry {
    string word;
    int value;
};
using Dictionary = unordered_map<string, vector<Entry>>;
Dictionary dictionary(const char* filename, int n) {
    ifstream f(filename);
    if (!f) {
        throw runtime_error("dictionary");
    }
    Dictionary d;
    string w;
    while (f >> w) {
        if (w.size() < 3) {
            continue;
        }
        string t;
        bool ok = true;
        for (size_t j = 0; j < w.size(); ++j) {
            char a = w[j];
            if (a == 'q' && (++j == w.size() || w[j] != 'u')) {
                ok = false;
                break;
            }
            t += a;
        }
        if (!ok || t.size() > size_t(n)) {
            continue;
        }
        string key = t;
        sort(key.begin(), key.end());
        d[key].push_back({t, w.size() < 5 ? 1 : w.size() == 5 ? 2 : w.size() == 6 ? 3 : w.size() == 7 ? 5 : 11});
    }
    return d;
}
bool adaptive_order = false, pack_words = false, forward_degree = false, saved_pivot = false;
struct Geometry {
    int n, nsym;
    array<unsigned, maxn> near{};
    vector<array<unsigned, maxn>> blocked;
    array<array<unsigned, maxn>, 256> stabilizer{}, least{};
    Geometry(int rows, int cols): n(rows * cols), nsym(rows == cols ? 8 : 4), blocked(1 << n) {
        array<array<int, maxn>, 8> maps{};
        for (int p = 0; p < n; ++p) {
            for (int q = 0; q < n; ++q)
                if (max(abs(p / cols - q / cols), abs(p % cols - q % cols)) == 1) {
                    near[p] |= 1u << q;
                }
            for (int s = 0; s < nsym; ++s) {
                int r = p / cols, c = p % cols;
                if (s & 4) {
                    swap(r, c);
                }
                if (s & 2) {
                    r = rows - 1 - r;
                }
                if (s & 1) {
                    c = cols - 1 - c;
                }
                maps[s][p] = r * cols + c;
            }
        }
        for (int s = 0; s < (1 << nsym); ++s)
            for (int p = 0; p < n; ++p) {
                least[s][p] = p;
                for (int i = 0; i < nsym; ++i)
                    if (s & (1 << i)) {
                        least[s][p] = min(least[s][p], unsigned(maps[i][p]));
                        if (maps[i][p] == p) {
                            stabilizer[s][p] |= 1u << i;
                        }
                    }
            }
        for (int used = 0; used < (1 << n); ++used)
            for (int p = 0; p < n; ++p)
                for (int q = 0; q < n; ++q)
                    if (!(near[p]&near[q] & ~used)) {
                        blocked[used][p] |= 1u << q;
                    }
    }
};
struct Option {
    char letter;
    int expected;
};
struct Block {
    int offset, multiplicity, score, group;
};
struct Stats {
    long long nodes = 0, leaves = 0, hits = 0;
};
struct Depth {
    vector<Bits> edge1, edge2, bridge1, bridge2;
    int split = 0, mask = 0;
    void build(vector<Bits>& table, const vector<vector<Bits>>& req, int d, int from, int count, int width, int n) {
        table.resize((1 << count)*width);
        for (unsigned m = 1; m < (1u << count); ++m) {
            auto prev = &table[(m & (m - 1)) * width];
            auto out = &table[m * width];
            auto& row = req[d * n + from + countr_zero(m)];
            for (int k = 0; k < width; ++k) {
                out[k] = prev[k] | row[k];
            }
        }
    }
};
struct FamilySolver {
    const Geometry& g;
    const Dictionary& dict;
    string stem, bag;
    vector<Option> opt;
    int cutoff, factor_at, width = 0;
    bool combined;
    bool lazy;
    int wild_id = -1;
    array<int, maxn> prev{}, pos{};
    array<unsigned, 26> matches{};
    vector<Block> blocks;
    vector<int> begin, end, private_cap;
    vector<vector<pair<int, Bits>>> owned;
    array<Depth, maxn> layers;
    vector<vector<Bits>> degree_limit, pivot_limit;
    array < vector<Bits>, maxn + 1 > live;
    Stats stats;
    using Paths = vector<vector<int>>;
    int priority_of(char a) {
        return int(string(priority).find(a));
    }
    FamilySolver(const Geometry& geom, const Dictionary& d, string s, vector<Option> o, int threshold, int factor, bool grouped, bool late):
        g(geom), dict(d), stem(move(s)), opt(move(o)), cutoff(threshold), factor_at(factor), combined(grouped), lazy(late) {
        if (!is_sorted(stem.begin(), stem.end()) || stem.find_first_not_of("abcdefghijklmnopqrstuvwxyz") != string::npos) {
            throw runtime_error("expected a sorted lowercase inventory stem");
        }
        unsigned seen = 0;
        for (auto o : opt) {
            if (o.letter == '-') {
                if (opt.size() != 1) {
                    throw runtime_error("invalid fixed inventory");
                }
                continue;
            }
            if (o.letter < 'a' || o.letter > 'z' || stem.find(o.letter) != string::npos) {
                throw runtime_error("invalid singleton choice");
            }
            unsigned bit = 1u << (o.letter - 'a');
            if (seen & bit) {
                throw runtime_error("duplicate choice");
            }
            seen |= bit;
        }
        bag = stem;
        sort(bag.begin(), bag.end(), [&](char a, char b) {
            return priority_of(a) < priority_of(b);
        });
        if (!opt.empty() && opt[0].letter != '-') {
            if (combined || lazy) {
                wild_id = bag.size();
                bag += '*';
            } else {
                bag += opt[0].letter;
                stable_sort(bag.begin(), bag.end(), [&](char a, char b) {
                    return priority_of(a) < priority_of(b);
                });
            }
        }
        if (int(bag.size()) != g.n) {
            throw runtime_error("size");
        }
        if (adaptive_order) {
            reorder();
        }
        if (wild_id >= 0) {
            wild_id = bag.find('*');
        }
        prev.fill(-1);
        for (int i = 0; i < g.n; ++i) {
            for (int j = 0; j < i; ++j)
                if (bag[j] == bag[i]) {
                    prev[i] = j;
                }
            if (bag[i] != '*') {
                matches[bag[i] - 'a'] |= 1u << i;
            }
        }
        make_tables();
    }
    vector<string> subbags() const {
        vector<string> keys{""};
        for (int i = 0; i < int(stem.size());) {
            int j = i + 1;
            while (j < int(stem.size()) && stem[j] == stem[i]) {
                ++j;
            }
            int count = keys.size();
            for (int m = 1; m <= j - i; ++m)
                for (int k = 0; k < count; ++k) {
                    keys.push_back(keys[k] + string(m, stem[i]));
                }
            i = j;
        }
        return keys;
    }
    void reorder() {
        array<array<double, 27>, 27> weight{};
        array<double, 27> degree{};
        array<int, 27> copies{};
        for (char a : bag) {
            ++copies[a == '*' ? 26 : a - 'a'];
        }
        auto count = [&](const string& key, int candidate) {
            auto it = dict.find(key);
            if (it == dict.end()) {
                return;
            }
            for (const auto& w : it->second) {
                auto symbol = [&](int i) {
                    char a = w.word[i];
                    return candidate >= 0 && wild_id >= 0 && a == opt[candidate].letter ? 26 : a - 'a';
                };
                double score = candidate < 0 ? w.value : double(w.value) / opt.size();
                for (int i = 1; i < int(w.word.size()); ++i)
                    for (int offset = 1; offset <= 2 && offset <= i; ++offset) {
                        int a = symbol(i), b = symbol(i - offset);
                        double v = score * (offset == 1 ? 1 : .2);
                        weight[a][b] += v;
                        weight[b][a] += v;
                        degree[a] += v;
                        degree[b] += v;
                    }
            }
        };
        for (const auto& key : subbags()) {
            count(key, -1);
            for (int k = 0; k < int(opt.size()); ++k) {
                char a = opt[k].letter;
                if (a == '-') {
                    continue;
                }
                auto sub = key;
                sub.insert(lower_bound(sub.begin(), sub.end(), a), a);
                count(sub, k);
            }
        }
        string order;
        unsigned assigned = 0;
        while (order.size() < bag.size()) {
            int best = -1;
            double highest = -1;
            for (int a = 0; a < 27; ++a)
                if (copies[a] && !(assigned >> a & 1)) {
                    double v = 0.5 * weight[a][a] + 0.4 * degree[a];
                    for (int b = 0; b < 27; ++b)
                        if (assigned >> b & 1) {
                            v += weight[a][b];
                        }
                    v /= copies[a] * sqrt(double(copies[a]));
                    if (v > highest) {
                        best = a;
                        highest = v;
                    }
                }
            order.append(copies[best], best == 26 ? '*' : char('a' + best));
            assigned |= 1u << best;
        }
        bag = order;
    }
    void make_tables() {
        struct Unit {
            Paths paths;
            vector<int> owners;
        };
        map<tuple<int, int, int>, vector<Unit>> bins;
        unordered_map<string, int> pattern_id;
        int groups = opt.size() + 1;
        private_cap.assign(groups, 0);
        begin.assign(groups, 0);
        end.assign(groups, 0);
        int common = 0;
        auto add = [&](const string& key, int group) {
            auto it = dict.find(key);
            if (it == dict.end()) {
                return;
            }
            for (auto& w : it->second) {
                vector<int> path;
                Paths paths;
                auto gen = [&](auto&&self, int i, unsigned used)->void{
                    if (i == int(w.word.size())) {
                        paths.push_back(path);
                        return;
                    }
                    char a = w.word[i];
                    unsigned available = matches[a - 'a'] & ~used;
                    if (group && wild_id >= 0 && a == opt[group - 1].letter) {
                        available |= (1u << wild_id) & ~used;
                    }
                    while (available) {
                        int t = countr_zero(available);
                        available &= available - 1;
                        path.push_back(t);
                        self(self, i + 1, used | 1u << t);
                        path.pop_back();
                    }
                };
                gen(gen, 0, 0);
                if (paths.empty()) {
                    throw runtime_error("missing witness");
                }
                int bin = (pack_words && group) ? 1 : group;
                auto& units = bins[ {bin, w.value, int(paths.size())}];
                if (pack_words && group && wild_id >= 0) {
                    string pattern = w.word;
                    replace(pattern.begin(), pattern.end(), opt[group - 1].letter, '*');
                    pattern += char('A' + w.value);
                    auto [it, inserted] = pattern_id.emplace(pattern, int(units.size()));
                    if (inserted)
                        units.push_back({move(paths), {group}});
                    else {
                        units[it->second].owners.push_back(group);
                    }
                } else
                    units.push_back({move(paths), {group}});
                if (group) {
                    private_cap[group] += w.value;
                } else {
                    common += w.value;
                }
            }
        };
        auto keys = subbags();
        for (const auto& key : keys) {
            add(key, 0);
            for (int i = 0; i < int(opt.size()); ++i) {
                char a = opt[i].letter;
                if (a == '-') {
                    continue;
                }
                string sub = key;
                sub.insert(lower_bound(sub.begin(), sub.end(), a), a);
                add(sub, i + 1);
            }
        }
        for (int i = 0; i < int(opt.size()); ++i)
            if (common + private_cap[i + 1] != opt[i].expected) {
                throw runtime_error("inventory mismatch " + stem);
            }
        for (auto&[key, words] : bins) {
            auto[gr, sc, k] = key;
            for (int i = 0; i < int(words.size()); i += 64) {
                blocks.push_back({width, k, sc, gr});
                width += k;
            }
        }
        if (width == 0) {
            return;
        }
        for (int gr = 0, k = 0; gr < groups; ++gr) {
            begin[gr] = k;
            while (k < int(blocks.size()) && blocks[k].group == gr) {
                ++k;
            }
            end[gr] = k;
        }
        owned.resize(groups);
        if (forward_degree) {
            degree_limit.assign(3 * g.n, vector<Bits>(width));
        }
        if (saved_pivot) {
            pivot_limit.assign(3 * g.n, vector<Bits>(width));
        }
        auto edge = vector(g.n * g.n, vector<Bits>(width));
        auto bridge = edge;
        for (int d = 0; d <= g.n; ++d) {
            live[d].resize(width);
        }
        int bi = 0;
        for (auto&[key, words] : bins) {
            for (int first = 0; first < int(words.size()); first += 64) {
                auto b = blocks[bi++];
                vector<Bits> owner_mask(groups);
                for (int j = first; j < min(first + 64, int(words.size())); ++j) {
                    Bits bit = Bits(1) << (j - first);
                    for (int group : words[j].owners) {
                        owner_mask[group] |= bit;
                    }
                    for (int h = 0; h < b.multiplicity; ++h) {
                        auto& path = words[j].paths[h];
                        int lane = b.offset + h;
                        live[0][lane] |= bit;
                        if (forward_degree)
                            for (int i = 0; i < int(path.size()); ++i) {
                                int a = path[i];
                                if (saved_pivot && a == 0)
                                    for (int d = 1; d < g.n; ++d) {
                                        int needed = (i > 0 && path[i - 1] > d) + (i + 1 < int(path.size()) && path[i + 1] > d);
                                        for (int vacant = 0; vacant < needed; ++vacant) {
                                            pivot_limit[3 * d + vacant][lane] |= bit;
                                        }
                                    }
                                int needs = (i > 0 && path[i - 1] > a) + (i + 1 < int(path.size()) && path[i + 1] > a);
                                for (int available = 0; available < needs; ++available) {
                                    degree_limit[3 * a + available][lane] |= bit;
                                }
                            }
                        for (int i = 1; i < int(path.size()); ++i) {
                            int u = path[i - 1], v = path[i];
                            edge[max(u, v)*g.n + min(u, v)][lane] |= bit;
                            if (i >= 2) {
                                int z = path[i - 2];
                                if (u > max(z, v)) {
                                    bridge[max(z, v)*g.n + min(z, v)][lane] |= bit;
                                }
                            }
                        }
                    }
                }
                for (int group = 0; group < groups; ++group)
                    if (owner_mask[group])
                        owned[group].push_back({bi - 1, owner_mask[group]});
            }
        }
        for (int d = 0; d < g.n; ++d) {
            auto& t = layers[d];
            t.split = (d >= factor_at ? (d + 1) / 2 : d);
            t.mask = (1 << t.split) - 1;
            t.build(t.edge1, edge, d, 0, t.split, width, g.n);
            t.build(t.bridge1, bridge, d, 0, t.split, width, g.n);
            if (t.split < d) {
                t.build(t.edge2, edge, d, t.split, d - t.split, width, g.n);
                t.build(t.bridge2, bridge, d, t.split, d - t.split, width, g.n);
            }
        }
    }
    int score(const vector<Bits>& state, int group)const {
        int s = 0;
        if (pack_words && group) {
            for (auto [i, mask] : owned[group]) {
                auto& b = blocks[i];
                Bits w = state[b.offset];
                for (int h = 1; h < b.multiplicity; ++h) {
                    w |= state[b.offset + h];
                }
                s += b.score * popcount(w & mask);
            }
            return s;
        }
        for (int i = begin[group]; i < end[group]; ++i) {
            auto& b = blocks[i];
            Bits w = state[b.offset];
            for (int h = 1; h < b.multiplicity; ++h) {
                w |= state[b.offset + h];
            }
            s += b.score * popcount(w);
        }
        return s;
    }
    void visit(int d, unsigned used, unsigned sym) {
        unsigned free = ((1u << g.n) - 1) & ~used;
        if (prev[d] >= 0) {
            free &= ~((1u << (pos[prev[d]] + 1)) - 1);
        }
        while (free) {
            int p = countr_zero(free);
            free &= free - 1;
            if (g.least[sym][p] != unsigned(p)) {
                continue;
            }
            pos[d] = p;
            unsigned miss = 0, broken = 0;
            for (int i = 0; i < d; ++i) {
                unsigned bit = 1u << pos[i];
                miss |= unsigned(!(g.near[p] & bit)) << i;
                broken |= unsigned(bool(g.blocked[used][p] & bit)) << i;
            }
            auto& L = layers[d];
            auto e = &L.edge1[(miss & L.mask) * width], b = &L.bridge1[(broken & L.mask) * width];
            auto& child = live[d + 1];
            auto& parent = live[d];
            const Bits* extra = forward_degree ? degree_limit[3 * d + min(2, popcount(g.near[p] & ~used))].data() : nullptr;
            const Bits* pivot = saved_pivot ? pivot_limit[3 * d + min(2, popcount(g.near[pos[0]] & ~(used | (1u << p))))].data() : nullptr;
            if (L.split == d) {
                if (pivot)
                    for (int k = 0; k < width; ++k) {
                        child[k] = parent[k] & ~(e[k] | b[k] | extra[k] | pivot[k]);
                    } else if (extra)
                    for (int k = 0; k < width; ++k) {
                        child[k] = parent[k] & ~(e[k] | b[k] | extra[k]);
                    } else
                    for (int k = 0; k < width; ++k) {
                        child[k] = parent[k] & ~(e[k] | b[k]);
                    }
            } else {
                auto e2 = &L.edge2[(miss >> L.split) * width], b2 = &L.bridge2[(broken >> L.split) * width];
                if (pivot)
                    for (int k = 0; k < width; ++k) {
                        child[k] = parent[k] & ~(e[k] | b[k] | e2[k] | b2[k] | extra[k] | pivot[k]);
                    } else if (extra)
                    for (int k = 0; k < width; ++k) {
                        child[k] = parent[k] & ~(e[k] | b[k] | e2[k] | b2[k] | extra[k]);
                    } else
                    for (int k = 0; k < width; ++k) {
                        child[k] = parent[k] & ~(e[k] | b[k] | e2[k] | b2[k]);
                    }
            }
            ++stats.nodes;
            int base = score(child, 0);
            if (d + 1 == g.n) {
                ++stats.leaves;
                for (int i = 0; i < int(opt.size()); ++i) {
                    int val = base + score(child, i + 1);
                    if (val >= cutoff) {
                        string result(g.n, ' ');
                        for (int j = 0; j < g.n; ++j) {
                            result[pos[j]] = bag[j] == '*' ? opt[i].letter : bag[j];
                        }
                        cout << "hit " << val << " " << result << "\n";
                        ++stats.hits;
                    }
                }
            } else {
                bool viable = base >= cutoff;
                for (int i = 1; i <= int(opt.size()) && !viable; ++i) {
                    viable = base + private_cap[i] >= cutoff && base + score(child, i) >= cutoff;
                }
                if (viable) {
                    visit(d + 1, used | 1u << p, g.stabilizer[sym][p]);
                }
            }
        }
    }
    Stats run() {
        if (width) {
            visit(0, 0, (1u << g.nsym) - 1);
        }
        return stats;
    }
};
int main(int argc, char**argv) {
    if (argc != 7) {
        cerr << "family DICT ROWS COLS FAMILY_FILE CUTOFF MODE\n"
             << "MODE is merged, singles or last, optionally followed by :D to factor masks starting at depth D.\n";
        return 2;
    }
    saved_pivot = getenv("FAMILY_PIVOT") != nullptr;
    forward_degree = saved_pivot || getenv("FAMILY_DEGREE") != nullptr;
    pack_words = getenv("FAMILY_PACKED") != nullptr;
    adaptive_order = getenv("FAMILY_ADAPTIVE") != nullptr;
    auto start = Clock::now();
    int rows = stoi(argv[2]), cols = stoi(argv[3]), cut = stoi(argv[5]);
    string mode = argv[6];
    auto colon = mode.find(':');
    int factor = colon == string::npos ? 20 : stoi(mode.substr(colon + 1));
    mode = mode.substr(0, colon);
    if (rows != 3 || (cols != 3 && cols != 4) || cut < 1 || factor < 0) {
        return 2;
    }
    if (mode != "merged" && mode != "singles" && mode != "last") {
        return 2;
    }
    Geometry g(rows, cols);
    auto dict = dictionary(argv[1], g.n);
    ifstream f(argv[4]);
    if (!f) {
        return 2;
    }
    string line;
    long long bags = 0, families = 0, trees = 0;
    Stats total;
    while (getline(f, line)) {
        istringstream row(line);
        string stem, part;
        row >> stem;
        vector<Option> alternatives;
        while (row >> part) {
            if (part.size() < 3 || part[1] != ':') {
                throw runtime_error("bad choice");
            }
            alternatives.push_back({part[0], stoi(part.substr(2))});
        }
        if (alternatives.empty()) {
            throw runtime_error("empty family");
        }
        auto run = [&](vector<Option> o) {
            auto s = FamilySolver(g, dict, stem, move(o), cut, factor, mode == "merged", mode == "last").run();
            total.nodes += s.nodes;
            total.leaves += s.leaves;
            total.hits += s.hits;
            ++trees;
        };
        ++families;
        bags += alternatives.size();
        if (mode == "merged") {
            run(alternatives);
        } else
            for (auto o : alternatives)
                run({o});
    }
    cout << "families " << families << " bags " << bags << " trees " << trees << " nodes " << total.nodes << " leaves " << total.leaves << " hits " << total.hits << " seconds " << chrono::duration<double>(Clock::now() - start).count() << "\n";
}
