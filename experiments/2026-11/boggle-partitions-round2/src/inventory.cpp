// Enumerate all fixed-size tile inventories and their geometry-free Boggle upper bounds.
// Emit each inventory meeting the inclusive threshold once, in sorted-letter notation.
#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <map>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
constexpr int max_tiles = 12;
using Score = std::uint32_t;
using Count = std::uint64_t;
using Slabs = std::array<Score*, max_tiles + 1>;
Count binom[40][max_tiles + 1]{};

Count multiset_count(int types, int size) {
    return size == 0 ? 1 : binom[types + size - 1][size];
}

// Within one degree, colex order puts all bags with the same number
// of copies of the greatest letter next to each other. A prefix sum
// along that coordinate adds all smaller multiplicities of that letter.
void subbag_sums(int types, int remaining, const Slabs& input) {
    if (remaining == 0) return;
    if (types == 1) {
        for (int d = 1; d <= remaining; ++d) *input[d] += *input[d - 1];
        return;
    }
    std::array<Slabs, max_tiles + 1> child;
    for (int d = 0; d <= remaining; ++d) {
        auto start = input[d];
        for (int copies = 0; copies <= d; ++copies) {
            child[copies][d - copies] = start;
            start += multiset_count(types - 1, d - copies);
        }
    }
    for (int copies = 1; copies <= remaining; ++copies) {
        for (int d = 0; d <= remaining - copies; ++d) {
            auto length = multiset_count(types - 1, d);
            auto dst = child[copies][d];
            auto src = child[copies - 1][d];
            for (Count j = 0; j < length; ++j) dst[j] += src[j];
        }
    }
    for (int copies = 0; copies < remaining; ++copies) {
        subbag_sums(types - 1, remaining - copies, child[copies]);
    }
}

struct AnagramGroup {
    Score weight{};
    std::array<int, 27> degree{}, multiplicity{};
    std::array<Count, 27> rank{};
};

int word_score(std::size_t length) {
    if (length <= 4) return 1;
    if (length == 5) return 2;
    if (length == 6) return 3;
    if (length == 7) return 5;
    return 11;
}

std::string inventory_of(const std::string& word) {
    std::string tiles;
    for (std::size_t i = 0; i < word.size(); ++i) {
        char a = word[i];
        if (a < 'a' || a > 'z') throw std::runtime_error("unexpected dictionary symbol");
        if (a == 'q' && (++i == word.size() || word[i] != 'u')) return {};
        tiles += a;
    }
    std::sort(tiles.begin(), tiles.end());
    return tiles;
}

std::vector<AnagramGroup> load(const char* filename, int size) {
    std::ifstream input(filename);
    if (!input) throw std::runtime_error("cannot open dictionary");
    std::map<std::string, Score> weights;
    std::string word;
    while (input >> word) {
        if (word.size() < 3) continue;
        auto tiles = inventory_of(word);
        if (!tiles.empty() && int(tiles.size()) <= size) weights[tiles] += word_score(word.size());
    }
    std::vector<AnagramGroup> groups;
    for (const auto& [tiles, weight] : weights) {
        AnagramGroup group;
        group.weight = weight;
        int d = 0;
        Count rank = 0;
        for (int k = 1; k <= 26; ++k) {
            int start = d;
            while (d < int(tiles.size()) && tiles[d] == 'a' + k - 1) {
                rank += binom[k - 1 + d][d + 1];
                ++d;
            }
            group.degree[k] = d;
            group.multiplicity[k] = d - start;
            group.rank[k] = rank;
        }
        groups.push_back(group);
    }
    return groups;
}

std::string unrank(Count rank, int size, int types) {
    std::string result(size, ' ');
    int top = types + size - 2;
    for (int d = size; d > 0; --d) {
        while (binom[top][d] > rank) --top;
        rank -= binom[top][d];
        result[d - 1] = char('a' + top - d + 1);
        --top;
    }
    return result;
}

struct Census {
    const std::vector<AnagramGroup>& groups;
    Score cutoff;
    std::ostream& out;
    Count scanned = 0, kept = 0;
    Score highest = 0;
    std::string example;

    void visit(int types, int n, const std::string& fixed, const std::vector<int>& eligible) {
        // Split large slabs before allocation. The fixed high letters restrict each
        // dictionary group once. The low letters are handled by the zeta transform.
        if (multiset_count(types + 1, n) > 18000000 && types > 1) {
            for (int c = 0; c <= n; ++c) {
                std::vector<int> child;
                for (int index : eligible) {
                    const auto& g = groups[index];
                    if (g.multiplicity[types] <= c && g.degree[types - 1] <= n - c) {
                        child.push_back(index);
                    }
                }
                visit(types - 1, n - c, std::string(c, char('a' + types - 1)) + fixed, child);
            }
            return;
        }
        std::vector<std::vector<Score>> data(n + 1);
        Slabs slabs{};
        for (int d = 0; d <= n; ++d) {
            data[d].resize(multiset_count(types, d));
            slabs[d] = data[d].data();
        }
        for (int index : eligible) {
            const auto& g = groups[index];
            data[g.degree[types]][g.rank[types]] += g.weight;
        }
        subbag_sums(types, n, slabs);
        const auto& layer = data[n];
        scanned += layer.size();
        for (std::size_t i = 0; i < layer.size(); ++i) {
            if (layer[i] < cutoff) continue;
            ++kept;
            auto bag = unrank(i, n, types) + fixed;
            if (layer[i] > highest) {
                highest = layer[i];
                example = bag;
            }
            out << bag << ' ' << layer[i] << '\n';
        }
    }
};
} // namespace

int main(int argc, char** argv) {
    if (argc != 5) {
        std::cerr << "inventory DICTIONARY TILE_COUNT INCLUSIVE_THRESHOLD OUTPUT\n";
        return 2;
    }
    auto start = std::chrono::steady_clock::now();
    int size = std::stoi(argv[2]), cutoff = std::stoi(argv[3]);
    if (size < 2 || size > max_tiles || cutoff < 1) return 2;
    for (int i = 0; i < 40; ++i) {
        binom[i][0] = 1;
        for (int j = 1; j <= std::min(i, max_tiles); ++j) {
            binom[i][j] = binom[i - 1][j - 1] + binom[i - 1][j];
        }
    }
    auto groups = load(argv[1], size);
    std::vector<int> eligible;
    for (int i = 0; i < int(groups.size()); ++i) eligible.push_back(i);
    std::ofstream output(argv[4]);
    if (!output) throw std::runtime_error("cannot create survivor file");
    Census census{groups, Score(cutoff), output, 0, 0, 0, {}};
    census.visit(26, size, "", eligible);
    output.close();
    if (!output || census.scanned != multiset_count(26, size)) return 1;
    std::cout << "tiles " << size << " scanned " << census.scanned << " cutoff " << cutoff
              << " survived " << census.kept << " max " << census.highest
              << " example " << census.example << " seconds "
              << std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count()
              << '\n';
}
