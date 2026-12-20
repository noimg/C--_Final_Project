#pragma once
#include <cstdint>
#include <memory>
#include <string>
#include <vector>
#include <stdexcept>
#include <utility>
#include <algorithm>
#include <random>

namespace cards {
using Text = std::wstring;
using std::to_wstring;

// Common contract for every card kind. Concrete cards own their own identity and face.
class Card {
public:
    virtual ~Card() {}
    virtual std::string typeKey() const = 0;
    virtual Text name() const = 0;
};

// Standard 52-card pack, suits S H D C. Only the view may use -1 for a hidden card.
class PokerCard final : public Card {
    int id_;
public:
    explicit PokerCard(int id) : id_(id) {
        if (id < 0 || id >= 52) throw std::out_of_range("PokerCard");
    }
    int id() const { return id_; }
    int suit() const { return id_/13; }
    int rank() const { return id_%13 + 1; }
    int high() const { return rank() == 1 ? 14 : rank(); }
    std::string typeKey() const override { return "poker"; }
    Text name() const override;
    static std::vector<PokerCard> standardPack();
};
using PokerHand = std::vector<PokerCard>;

enum class TarotArcana { Major, Minor };
enum class TarotSuit { None, Wands, Cups, Swords, Pentacles };

// Major Arcana are available now; the fields leave room for the Minor Arcana.
class TarotCard final : public Card {
    TarotArcana arcana_;
    TarotSuit suit_;
    int number_;
public:
    explicit TarotCard(int number);
    int number() const { return number_; }
    TarotArcana arcana() const { return arcana_; }
    TarotSuit suit() const { return suit_; }
    std::string typeKey() const override { return "tarot"; }
    Text name() const override;
    Text english() const;
    Text motto() const;
    Text reversedMotto() const;
    static std::vector<TarotCard> majorPack();
};

template<class CardT>
class Deck {
    std::vector<CardT> pack_;
public:
    Deck(std::vector<CardT> cards,uint32_t seed) : pack_(std::move(cards)) {
        // Explicit Fisher-Yates and rejection sampling keep replays portable.
        std::mt19937 rng(seed);
        for(uint32_t n=uint32_t(pack_.size());n>1;--n) {
            uint32_t x;
            do { x=rng(); } while(x < uint32_t(-n)%n);
            std::swap(pack_[n-1],pack_[x%n]);
        }
    }
    CardT draw() {
        if(pack_.empty()) throw std::out_of_range("empty deck");
        CardT c=pack_.back();
        pack_.pop_back();
        return c;
    }
    int size() const { return int(pack_.size()); }
};

enum Outcome { Playing, Won, Draw, Lost, Completed };
struct Action { int code; Text label; };
struct TarotPlacementView {
    int card; bool faceUp; bool reversed;
    // reversed is the card's actual dealt orientation; faceUp controls whether
    // that orientation is currently shown.
    TarotPlacementView(int c=-1,bool up=false,bool rev=false) : card(c),faceUp(up),reversed(rev) {}
};
struct View {
    Text opponent, topScore, bottomScore, banner, hint, stock, status;
    std::vector<int> top, bottom;
    std::vector<bool> canPlay;
    std::vector<Action> buttons;
    std::vector<TarotPlacementView> tarot;
    int left = -1, right = -1, trump = -1;
    bool awaitingDeal = false;
};
// Action IDs 0..51 select a card by identity. Other IDs belong to the rule set.
class Game {
protected:
    std::vector<Text> events;
    Outcome outcome = Playing;
    void compare(int mine, int theirs);
public:
    virtual ~Game() {}
    virtual bool act(int code) = 0;
    virtual View view() const = 0;
    Outcome result() const { return outcome; }
    const std::vector<Text>& log() const { return events; }
};

// Shared state for games played with the standard poker pack.
class PokerGame : public Game {
protected:
    Deck<PokerCard> deck;
    PokerHand player, cpu;
    explicit PokerGame(uint32_t seed) : deck(PokerCard::standardPack(),seed) {}
    View hands(bool conceal, bool showFirst) const;
};
using Factory = std::unique_ptr<Game>(*)(uint32_t,int);
struct Rules {
    std::string key;
    Text title, english, summary, emblem;
    std::vector<Text> help;
    int modes;
    Factory create;
};
const std::vector<Rules>& catalog();
int points(const PokerHand& hand);
bool beats(PokerCard reply, PokerCard lead, int trump);
enum Move { Hit = 52, Stand, Next, TarotDraw = 55, TarotReveal, StartDeal = 57 };

struct Stats {
    int win = 0, draw = 0, loss = 0;
    int total() const { return win + draw + loss; }
};
class Session {
    size_t index_;
    uint32_t seed_;
    int mode_ = 0;
    Stats previous;
    std::vector<int> moves;
    std::unique_ptr<Game> current;
public:
    Session(size_t index, uint32_t seed);
    size_t index() const { return index_; }
    int mode() const { return mode_; }
    const Rules& rules() const { return catalog().at(index_); }
    const Game& game() const { return *current; }
    Stats stats() const;
    bool act(int code);
    bool deal(uint32_t seed, int mode = -1);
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
