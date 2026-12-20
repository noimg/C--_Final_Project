#pragma once
#include <cstdint>
#include <memory>
#include <string>
#include <vector>
#include <stdexcept>
#include <utility>

namespace cards {
using Text = std::wstring;
using std::to_wstring;

// Standard pack, suits S H D C. Only the view may use -1 for a hidden card.
class Card {
    int id_;
public:
    explicit Card(int id) : id_(id) {
        if (id < 0 || id >= 52) throw std::out_of_range("Card");
    }
    int id() const { return id_; }
    int suit() const { return id_/13; }
    int rank() const { return id_%13 + 1; }
    int high() const { return rank() == 1 ? 14 : rank(); }
    Text name() const;
};
using Hand = std::vector<Card>;
class Deck {
    Hand pack_;
public:
    explicit Deck(uint32_t seed);
    Card draw();
    int size() const { return int(pack_.size()); }
};

enum Outcome { Playing, Won, Draw, Lost };
struct Action { int code; Text label; };
struct View {
    Text opponent, topScore, bottomScore, banner, hint, stock, status;
    std::vector<int> top, bottom;
    std::vector<bool> canPlay;
    std::vector<Action> buttons;
    int left = -1, right = -1, trump = -1;
};
// Action IDs 0..51 select a card by identity. Other IDs belong to the rule set.
class Game {
protected:
    Deck deck;
    Hand player, cpu;
    std::vector<Text> events;
    Outcome outcome = Playing;
    explicit Game(uint32_t seed) : deck(seed) {}
    void compare(int mine, int theirs);
    View hands(bool conceal, bool showFirst) const;
public:
    virtual ~Game() {}
    virtual bool act(int code) = 0;
    virtual View view() const = 0;
    Outcome result() const { return outcome; }
    const std::vector<Text>& log() const { return events; }
};
using Factory = std::unique_ptr<Game>(*)(uint32_t);
struct Rules {
    std::string key;
    Text title, english, summary, emblem;
    std::vector<Text> help;
    Factory create;
};
const std::vector<Rules>& catalog();
int points(const Hand& hand);
bool beats(Card reply, Card lead, int trump);
enum Move { Hit = 52, Stand, Next };

struct Stats {
    int win = 0, draw = 0, loss = 0;
    int total() const { return win + draw + loss; }
};
class Session {
    size_t index_;
    uint32_t seed_;
    Stats previous;
    std::vector<int> moves;
    std::unique_ptr<Game> current;
public:
    Session(size_t index, uint32_t seed);
    size_t index() const { return index_; }
    const Rules& rules() const { return catalog().at(index_); }
    const Game& game() const { return *current; }
    Stats stats() const;
    bool act(int code);
    void deal(uint32_t seed);
    std::string encode() const;
    bool restore(const std::string& line);
};

class Workshop {
    std::vector<Session> tables;
    size_t selected = 0;
public:
    explicit Workshop(uint32_t seed);
    Session& active() { return tables[selected]; }
    const Session& at(size_t i) const { return tables.at(i); }
    bool select(size_t index);
    std::string snapshot() const;
    bool restore(const std::string& data);
    bool save(const Text& path) const;
    bool load(const Text& path);
};
}
