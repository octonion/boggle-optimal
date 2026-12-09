// Exact 3x4 search with all vowels in the central row (the only feasible
// stripe for the PERS/LATE/SIND inventory). Direct independent trie DFS.
// c++ -O3 -std=c++20 striped34.cpp -o striped34
// ./striped34 enable2k.txt
#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>
#include <fstream>
#include <functional>
#include <iostream>
#include <set>
#include <string>
#include <vector>
using std::string;

struct Node {
    std::array<int,26> next{};
    int weight = 0;
    int last_board = 0;
};

int main(int argc, char** argv) {
    if (argc != 2) return 1;
    std::ifstream dictionary(argv[1]);
    if (!dictionary) return 2;
    const string inventory = "adeeilnprsst";
    std::vector<Node> trie(1);
    string word;
    while (dictionary >> word) {
        if (word.size() < 3 || word.size() > 12) continue;
        string sorted = word;
        std::sort(sorted.begin(), sorted.end());
        if (!std::includes(inventory.begin(), inventory.end(), sorted.begin(), sorted.end()))
            continue;
        int node = 0;
        for (char c : word) {
            int child = trie[node].next[c-'a'];
            if (!child) {
                child = trie.size();
                trie[node].next[c-'a'] = child;
                trie.emplace_back();
            }
            node = child;
        }
        int n = word.size();
        trie[node].weight = n <= 4 ? 1 : n == 5 ? 2 : n == 6 ? 3 : n == 7 ? 5 : 11;
    }

    std::array<unsigned,12> neighbors{};
    for (int p = 0; p < 12; ++p)
        for (int q = 0; q < 12; ++q)
            if (q != p && std::abs(q/4-p/4) <= 1 && std::abs(q%4-p%4) <= 1)
                neighbors[p] |= 1u << q;
    int index = 0, score = 0, best = 0, ties = 0;
    std::uint64_t checksum = 0;
    string board;
    std::set<string> winners;
    auto visit = [&](auto&& self, int pos, int node, unsigned used) -> void {
        int child = trie[node].next[board[pos]-'a'];
        if (!child) return;
        if (trie[child].weight && trie[child].last_board != index) {
            trie[child].last_board = index;
            score += trie[child].weight;
        }
        for (unsigned options = neighbors[pos] & ~used; options; options &= options - 1) {
            int next = std::countr_zero(options);
            self(self, next, child, used | (1u << next));
        }
    };
    string vowels = "aeei", consonants = "dlnprsst";
    do {
        do {
            board = consonants.substr(0,4) + vowels + consonants.substr(4);
            score = 0;
            ++index;
            for (int pos = 0; pos < 12; ++pos)
                visit(visit, pos, 0, 1u << pos);
            checksum += score;
            if (score >= best) {
                if (score > best) { winners.clear(); ties = 0; }
                best = score;
                winners.insert(board);
                ++ties;
            }
        } while (std::next_permutation(consonants.begin(), consonants.end()));
    } while (std::next_permutation(vowels.begin(), vowels.end()));
    std::cout << "boards " << index << " checksum " << checksum << " best " << best
              << " oriented_winners " << ties << '\n';
    for (const string& b : winners) std::cout << b << '\n';
}
