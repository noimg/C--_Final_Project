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
    // pack_.front() is the bottom, pack_.back() is the top (next card drawn).
    std::vector<CardT> pack_;
    std::mt19937 rng_;
    bool faceUp_=false;
    void shuffleEngine() {
        // Explicit Fisher-Yates and rejection sampling keep replays portable.
        for(uint32_t n=uint32_t(pack_.size());n>1;--n) {
            uint32_t x;
            do { x=rng_(); } while(x < uint32_t(-n)%n);
            std::swap(pack_[n-1],pack_[x%n]);
        }
    }
public:
    Deck(std::vector<CardT> cards,uint32_t seed) : pack_(std::move(cards)),rng_(seed) {
        shuffleEngine();
    }
    Deck() : rng_(0) {}
    // Re-shuffles the remaining cards deterministically from the deck's RNG
    // state. The constructor already performs the initial shuffle.
    void shuffle() { shuffleEngine(); }
    CardT draw() {
        if(pack_.empty()) throw std::out_of_range("empty deck");
        CardT c=pack_.back();
        pack_.pop_back();
        return c;
    }
    int size() const { return int(pack_.size()); }
    bool empty() const { return pack_.empty(); }
    // depth=0 is the top card. Does not remove it.
    const CardT& peek(int depth=0) const {
        if(depth<0 || depth>=size()) throw std::out_of_range("deck peek");
        return pack_[size_t(size()-1-depth)];
    }
    // Copies of the next count cards, top first. Does not remove them.
    std::vector<CardT> top(int count) const {
        count=std::max(0,std::min(count,size()));
        std::vector<CardT> out;
        out.reserve(size_t(count));
        for(int i=0;i<count;++i) out.push_back(peek(i));
        return out;
    }
    void putOnTop(const CardT& card) { pack_.push_back(card); }
    void putOnBottom(const CardT& card) { pack_.insert(pack_.begin(),card); }
    // Read-only search. Returns the offset of the first matching card from
    // the top (0 = top), or -1. It never reorders the deck.
    template<class Pred>
    int find(Pred pred) const {
        for(int pos=0;pos<size();++pos)
            if(pred(peek(pos))) return pos;
        return -1;
    }
    template<class Pred>
    bool contains(Pred pred) const { return find(pred)>=0; }
    // Removes and returns the card at a given offset from the top.
    CardT takeAt(int offsetFromTop) {
        if(offsetFromTop<0 || offsetFromTop>=size()) throw std::out_of_range("deck takeAt");
        auto it=pack_.begin()+std::ptrdiff_t(size()-1-offsetFromTop);
        CardT c=*it;
        pack_.erase(it);
        return c;
    }
    template<class Pred>
    bool takeFirst(Pred pred,CardT& out) {
        int pos=find(pred);
        if(pos<0) return false;
        out=takeAt(pos);
        return true;
    }
    // Ordered view, top first. Intended for debugging or rules that explicitly
    // grant ordered inspection; ordinary views must use unorderedSnapshot().
    std::vector<CardT> orderedSnapshot() const {
        std::vector<CardT> out;
        out.reserve(pack_.size());
        for(int pos=0;pos<size();++pos) out.push_back(peek(pos));
        return out;
    }
    // Canonical content view independent of draw order. Cards are sorted by
    // name() so this does not reveal which card is on top.
    std::vector<CardT> unorderedSnapshot() const {
        return unorderedSnapshot([](const CardT& a,const CardT& b) { return a.name()<b.name(); });
    }
    template<class Less>
    std::vector<CardT> unorderedSnapshot(Less less) const {
        std::vector<CardT> out=pack_;
        std::sort(out.begin(),out.end(),less);
        return out;
    }
    // Pile-level visibility flag. Flipping it does not move cards and does not
    // touch semantic orientation (e.g. Tarot reversed placement).
    bool faceUp() const { return faceUp_; }
    void flip() { faceUp_=!faceUp_; }
    void setFaceUp(bool up) { faceUp_=up; }
};

// Optional deck-inspection/search rule. All flags default to off so the
// existing games keep their hidden-stock behaviour and exact seed streams.
struct DeckRuleOptions {
    bool allowUnorderedView=false;   // show content without order
    bool allowSearch=false;          // take one card found via unordered view
    bool allowOrderedView=false;     // debug/explicit rule only
    bool shuffleAfterSearch=true;    // hide order information after taking
    bool shuffleOnSearchMiss=false;
    bool consumeActionOnMiss=false;  // a failed attempt may still cost an action
};
enum class DeckSearchOutcome { NotAllowed, NotFound, Found };
struct DeckSearchResolution {
    DeckSearchOutcome outcome=DeckSearchOutcome::NotAllowed;
    bool actionConsumed=false;
    bool shuffled=false;
};
// The rule engine decides visibility; Deck itself never prints or exposes
// hidden order to players. Returns {} when not allowed.
template<class CardT>
std::vector<CardT> visibleDeckCards(const Deck<CardT>& deck,const DeckRuleOptions& options) {
    if(options.allowOrderedView) return deck.orderedSnapshot();
    if(options.allowUnorderedView) return deck.unorderedSnapshot();
    return {};
}
// Optional search action. It requires both allowUnorderedView and allowSearch.
// Available public conditions decide whether a player may attempt it;
// whether the target actually exists is only discovered here, never by
// greying out a button based on hidden deck content. On success the card is
// removed; on failure nothing is removed and actionConsumed follows the rule.
template<class CardT,class Pred>
DeckSearchResolution searchDeck(Deck<CardT>& deck,const DeckRuleOptions& options,
                                Pred predicate,CardT* found=nullptr,
                                std::vector<Text>* log=nullptr) {
    DeckSearchResolution result;
    if(!options.allowUnorderedView || !options.allowSearch) return result;
    int pos=deck.find(predicate);
    if(pos<0) {
        result.outcome=DeckSearchOutcome::NotFound;
        result.actionConsumed=options.consumeActionOnMiss;
        if(options.shuffleOnSearchMiss) { deck.shuffle(); result.shuffled=true; }
        if(log) log->push_back(L"检索：未找到目标牌");
        return result;
    }
    CardT card=deck.takeAt(pos);
    if(found) *found=card;
    result.outcome=DeckSearchOutcome::Found;
    result.actionConsumed=true;
    if(options.shuffleAfterSearch) { deck.shuffle(); result.shuffled=true; }
    if(log) log->push_back(L"检索：取得 "+card.name());
    return result;
}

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
    // Only Game::debugView() fills this. Aligned with top: for each position
    // that top hides behind -1, this carries the real card id; public or
    // already revealed slots stay -1. Normal view() never populates it.
    std::vector<int> debugTopIds;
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
    // Debug-only inspection view. Normal rules, saves and UI must keep using
    // view(); this may expose identities that view() deliberately masks.
    virtual View debugView() const { return view(); }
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
    View debugHands(const View& base) const;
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
